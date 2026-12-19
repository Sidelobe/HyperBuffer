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
#include <memory>
#include <vector>

#include "CompiletimeMath.hpp"
#include "TemplateUtils.hpp"
#include "IntArrayOperations.hpp"

namespace slb
{

/**
 * This class performs the 'geometry' calculations for certain set of dimension extents.
 * It allows multi-dimensional access to one-dimensional memory.
 *
 * The underlying data model resembles two self-referencing flat (1D) arrays that contain all the pointers (for every
 * dimension except the lowest-order) and all the data (lowest-order dimension).
 */
template<int N>
class BufferGeometry
{
public:
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit BufferGeometry(I... i) : m_dimensionExtents{i...}
    {
        static_assert(sizeof...(I) == N, "Incorrect number of arguments");
        SLB_ASSERT(CompiletimeMath::areAllPositive(i...), "Invalid Dimension extents");
    }
    
    /** Constructor that takes the extents of the dimensions as a std::array */
    explicit BufferGeometry(const std::array<int, N>& dimensionExtents) :
        m_dimensionExtents(dimensionExtents)
    {
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** Constructor that takes the extents of the dimensions as a std::vector */
    explicit BufferGeometry(const std::vector<int>& dimensionExtents)
    {
        SLB_ASSERT(dimensionExtents.size() == N, "Incorrect number of dimension extents");
        std::copy(dimensionExtents.begin(), dimensionExtents.end(), m_dimensionExtents.begin());
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }

    const std::array<int, N>& getDimensionExtents() const noexcept { return m_dimensionExtents; }
    const int* getDimensionExtentsPointer() const noexcept { return m_dimensionExtents.data(); }
    
    /** @return the number of required data entries (lowest-order dimension) given the configured geometry */
    int getRequiredDataArraySize() const noexcept
    {
        return StdArrayOperations::product(m_dimensionExtents);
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
        return index * totalNumDataEntries / m_dimensionExtents[0];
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
            int offsetInDataArray = i * m_dimensionExtents[N-1];
            storeSlot(pointerArray[dataPointerStartOffset + i], &dataArray[offsetInDataArray]);
        }
    }
    
private:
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

} // namespace slb
