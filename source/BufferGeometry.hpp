//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

#include "CompiletimeMath.hpp"
#include "TemplateUtils.hpp"
#include "IntArrayOperations.hpp"

namespace slb
{
namespace detail
{

/**
 * This class performs the 'geometry' calculations for certain set of dimension extents.
 * It allows multi-dimensional access to one-dimensional memory.
 *
 * @tparam N the number of dimensions (e.g. 3 for a 3D buffer)
 * @tparam ElementBytes the size of the element type in bytes (e.g. 4 for float). This is used to calculate padding for alignment.
 * @tparam Alignment optional alignemnt in bytes and only relevant for the lowest-order dimension (data). Note that padding used to reach
 *                   alignment is restricted to multiple of `ElementBytes`.
 *
 * The underlying data model resembles two self-referencing flat (1D) arrays that contain all the pointers (for every
 * dimension except the lowest-order) and all the data (lowest-order dimension).
 */
template<int N, int ElementBytes = 1, int Alignment = 0>
class BufferGeometry
{
    static_assert(N > 0, "A buffer must have at least one dimension");
    static_assert(ElementBytes > 0, "Element size must be positive");
    static_assert(Alignment >= 0, "Alignment must be non-negative");
    static_assert(Alignment == 0 || (Alignment > 0 && (Alignment & (Alignment - 1)) == 0), "Alignment must be zero or a power of two");
    static_assert(Alignment == 0 || (ElementBytes > 0 && Alignment > 0 && (Alignment % ElementBytes == 0 || ElementBytes % Alignment == 0)), "Alignment and element size must be multiples");

public:
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit BufferGeometry(I... i) : m_dimensionExtents{i...}
    {
        static_assert(sizeof...(I) == N, "Incorrect number of arguments");
        SLB_ASSERT(CompiletimeMath::areAllPositive(i...), "Invalid Dimension extents");
        validateGeometry();
    }
    
    /** Constructor that takes the extents of the dimensions as a std::array */
    explicit BufferGeometry(const std::array<int, N>& dimensionExtents) :
        m_dimensionExtents(dimensionExtents)
    {
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
        validateGeometry();
    }
    
    /** Constructor that takes the extents of the dimensions as a std::vector */
    explicit BufferGeometry(const std::vector<int>& dimensionExtents)
    {
        SLB_ASSERT(dimensionExtents.size() == N, "Incorrect number of dimension extents");
        std::copy(dimensionExtents.begin(), dimensionExtents.end(), m_dimensionExtents.begin());
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
        validateGeometry();
    }

    const std::array<int, N>& getDimensionExtents() const noexcept { return m_dimensionExtents; }
    const int* getDimensionExtentsPointer() const noexcept { return m_dimensionExtents.data(); }
    
    /**
     * @return the total number of required data entries ('rows', lowest-order dimension) required for storage
     * given the configured geometry. This includes padding elements if applicable.
     */
    int getRequiredDataArraySize() const noexcept
    {
        if (Alignment == 0) {
            return StdArrayOperations::product(m_dimensionExtents);
        }
        
        if (N == 1) {
            return m_dimensionExtents[0];
        } else {
            return StdArrayOperations::productCapped(N-1, m_dimensionExtents) * getNumPaddedDataElementsPerRow();
        }
    }
    
    /** @return the number of required pointer entries given the configured geometry */
    int getRequiredPointerArraySize() const noexcept
    {
        return std::max(StdArrayOperations::sumOfCumulativeProductCapped(N-1, m_dimensionExtents), 1); // at least size 1
    }
    
    /**
     * Calculates the offset of where data that belongs to a specific (given index) highest-order sub-dimension starts.
     * e.g. if the highest-order dimension's extent is 2, all data for index=0 is located in the first half of
     * the **data** array and the all data for index=1 in the second half.
     */
    int getDataArrayOffsetForHighestOrderSubDim(int index) const
    {
        const int totalNumDataEntries = getRequiredDataArraySize();
        SLB_ASSERT(index >= 0 && index < m_dimensionExtents[0], "Index out of range");
        SLB_ASSERT(totalNumDataEntries % m_dimensionExtents[0] == 0, "Internal error in buffer geometry!");
        return index * (totalNumDataEntries / m_dimensionExtents[0]);
    }
    
    /**
     * Set up the supplied pointer array as a self-referencing array and point the lowest dimension
     * pointers at the supplied data array.
     *
     * @param dataArray an array of T. Size must match result given by getRequiredDataArraySize()
     * @param pointerArray an array of pointer-sized slots (void*). Size must match result given by getRequiredPointerArraySize()
     */
    template<typename T, typename std::enable_if_t<!std::is_pointer<T>::value>* = nullptr>
    void hookupPointerArrayToData(T* dataArray, T** pointerArray) const
    {
        hookupPointerArrayToData(dataArray, reinterpret_cast<void**>(pointerArray));
    }

    /** Specialization for `void*` pointerArray type */
    template<typename T, typename std::enable_if_t<!std::is_pointer<T>::value>* = nullptr>
    void hookupPointerArrayToData(T* dataArray, void** pointerArray) const
    {
        SLB_ASSERT(dataArray != nullptr, "Data array must not be null");
        SLB_ASSERT(pointerArray != nullptr, "Pointer array must not be null");

        if (N == 1) {
            storeSlot(pointerArray[0], dataArray);
            return;
        }
        
        // Intertwine pointer array: connect all pointers to itself -- skips 2 lowest-order dimensions
        int dataPointerStartOffset = hookupHigherDimPointers(pointerArray, 0, 0);
  
        // Get number of data pointers (length of 2nd-lowest dim)
        int numDataPointers = StdArrayOperations::productCapped(N-1, m_dimensionExtents);

        // Hook up pointer that point to data (second lowest-order dimension)
        for (int i=0; i < numDataPointers; ++i) {
            int offsetInDataArray = i * getNumPaddedDataElementsPerRow();
            storeSlot(pointerArray[dataPointerStartOffset + i], &dataArray[offsetInDataArray]);
        }
    }
    
private:
    /** @returns the amount of data elements in each data dimension, including potential padding ("row stride") */
    int getNumPaddedDataElementsPerRow() const
    {
        const int length = m_dimensionExtents[N-1];
        if (Alignment == 0 || N == 1 || Alignment <= ElementBytes) {
            return length; // No padding
        }
        const int elementsPerAlignment = std::max(1, Alignment / ElementBytes); // at least 1
        const int remainder = length % elementsPerAlignment;
        if (remainder == 0) {
            return length; // already aligned through geometry, no padding required
        } else {
            const int padding = elementsPerAlignment - remainder;
            SLB_ASSERT(length <= std::numeric_limits<int>::max() - padding,
                       "Data length with added padding exceeds supported index range");
            return length + padding;
        }
    }
    
    /** Ensure data and pointer table sizes fit the int-based geometry calculations. Sanity checks, basically */
    void validateGeometry() const
    {
        const int limit = std::numeric_limits<int>::max();
        const int numPaddedDataElementsPerRow = getNumPaddedDataElementsPerRow();
        
        int pointers = 0;
        int dataElements = 1;
        for (int d = 0; d < N-1; ++d) {
            const int extent = m_dimensionExtents[d];
            SLB_ASSERT(dataElements <= limit / extent, "Data buffer exceeds supported index range");
            dataElements *= extent;
            SLB_ASSERT(pointers <= limit - dataElements, "Pointer table exceeds supported index range");
            pointers += dataElements;
        }
        SLB_ASSERT(dataElements <= limit / numPaddedDataElementsPerRow, "Aligned buffer exceeds supported index range");
    }

    /** Stores a pointer into a slot via memcpy (avoids strict-aliasing violations) */
    template<typename P>
    static void storeSlot(void*& slot, P pointer) noexcept
    {
        static_assert(std::is_pointer<P>::value, "Slots can only hold pointers");
        std::memcpy(&slot, &pointer, sizeof(P));
    }
    
    int hookupHigherDimPointers(void** pointerArray, int arrayIndex, int dimIndex) const noexcept
    {
        if (dimIndex >= N-2) {
            return arrayIndex; // end recursion
        }

        int startOfNextDimension = StdArrayOperations::sumOfCumulativeProductCapped(dimIndex+1, m_dimensionExtents);
        int numPointersInThisDimension = StdArrayOperations::productCapped(dimIndex+1, m_dimensionExtents);

        for (int index = 0; index < numPointersInThisDimension; ++index) {
            int nextDimExtent = m_dimensionExtents[dimIndex + 1];
            int offset = startOfNextDimension + nextDimExtent * index;
            // hook up pointer to element of next dimension
            void** target = &pointerArray[offset];
            storeSlot(pointerArray[arrayIndex + index], target);
        }
        
        // recursive call to lower-order dimension
        arrayIndex += numPointersInThisDimension;
        return hookupHigherDimPointers(pointerArray, arrayIndex, dimIndex+1);
    }
                                                     
private:
    std::array<int, N> m_dimensionExtents;
    
};

} // namespace detail
} // namespace slb
