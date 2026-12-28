//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <array>
#include <limits>
#include <memory>
#include <vector>

#include "TemplateUtils.hpp"
#include "BufferGeometry.hpp"
#include "AlignedAllocator.hpp"

namespace slb
{

template<typename T, int N, int Alignment> class StoragePolicyView; // forward declaration

/**
 *  Native memory model for HyperBuffer: full ownership of data and pointer memory.
 *  The extents of the dimensions have to be supplied during construction.
 *
 *  Memory for the pointers and the data is allocated separately, but each in a 1-dimensional block of memory, which
 *  results in only two allocations for the entire multi-dimensional data, regardless of the dimensions.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 */
template<typename T, int N, int Alignment = 0>
class StoragePolicyOwning
{
    static_assert(sizeof(T) <= static_cast<std::size_t>(std::numeric_limits<int>::max()), "Element size must fit BufferGeometry's int parameter");
    static_assert(Alignment >= 0, "Alignment must be non-negative");
    static_assert(Alignment == 0 || (Alignment > 0 && static_cast<std::size_t>(Alignment) >= alignof(T)), "Alignment must satisfy alignof(T)");
    static_assert(Alignment == 0 || (Alignment > 0 &&
                  (static_cast<std::size_t>(Alignment) % sizeof(T) == 0 || sizeof(T) % static_cast<std::size_t>(Alignment) == 0)),
                  "Alignment and element size must divide one another");
    using size_type                 = int;
    using pointer_type              = typename add_pointers_to_type<T, N>::type;
    using const_pointer_type        = typename add_const_pointers_to_type<T, N>::type;
    using data_storage_type         = std::conditional_t<Alignment <= 0, std::vector<T>,
                                                                         std::vector<T, AlignedAllocator<T, Alignment>> >;

public:
    static constexpr bool is_flat_storage = Alignment == 0;
    using SubBufferPolicy = StoragePolicyView<T, N-1, Alignment>; // SubBuffers of an 'owning' are always a 'view' !
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyOwning(I... i) :
        m_bufferGeometry(i...),
        m_data(m_bufferGeometry.getRequiredDataArraySize()),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
    }
    
    /** Explicit Copy ctor */
    StoragePolicyOwning(const StoragePolicyOwning& other) :
        m_bufferGeometry(other.m_bufferGeometry),
        m_data(other.m_data),
        m_pointers(other.m_pointers.size())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
    }
    
    /** Explicit Assignment operator */
    StoragePolicyOwning& operator=(const StoragePolicyOwning& other)
    {
        if (this == &other) { return *this; }
        
        if (Alignment == 0) {
            // NOTE: we don't use the copy ctor here to save allocation if size is equal
            m_bufferGeometry = other.m_bufferGeometry;
            m_data = other.m_data;                       // no allocation if size is equal
            m_pointers.resize(other.m_pointers.size());  // no allocation if size is equal
            m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
            
        } else if (m_bufferGeometry.getDimensionExtents() == other.m_bufferGeometry.getDimensionExtents() &&
                   m_data.size() == other.m_data.size()) {
            // Identical geometry, simply copy data
            std::copy(other.m_data.begin(), other.m_data.end(), m_data.begin());
            
        } else {
            StoragePolicyOwning copy(other);
            using std::swap;
            swap(m_bufferGeometry, copy.m_bufferGeometry);
            m_data.swap(copy.m_data);
            m_pointers.swap(copy.m_pointers);
        }
        
        return *this;
    }

    StoragePolicyOwning(StoragePolicyOwning&&) noexcept = default;
    StoragePolicyOwning& operator=(StoragePolicyOwning&&) noexcept = default;
    ~StoragePolicyOwning() = default;
    
    /** @return a modifiable pointer to a subdimension of the data */
    T* getSubDimData(size_type index) const
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return getRawData(offset);
    }

    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_bufferGeometry.getDimensionExtents()[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_bufferGeometry.getDimensionExtents(); }
    const T* getFlatData() const noexcept { return m_data.data(); }
          T* getFlatData()       noexcept { return m_data.data(); }

    const_pointer_type getDataPointer_Nx() const noexcept { return reinterpret_cast<const_pointer_type>(m_pointers.data()); }
          pointer_type getDataPointer_Nx()       noexcept { return reinterpret_cast<pointer_type>(m_pointers.data()); }
              const T* getDataPointer_N1() const noexcept { return static_cast<T*>(*m_pointers.data()); }
                    T* getDataPointer_N1()       noexcept { return static_cast<T*>(*m_pointers.data()); }

private:
    /**
     * @returns a pointer to the raw data at a given offset.
     * @note The const_cast is unfortunately necessary to resolve an ambiguity in the scenario of creating a subBuffer
     * view from an owning buffer (this rabbithole is deep...)
     */
    T* getRawData(int offset = 0) const
    {
        return const_cast<T*>(&m_data[offset]);
    }

private:
    friend class StoragePolicyView<T, N, Alignment>;
    
    /** Handles the geometry (organization) of the data memory, enabling multi-dimensional access to it */
    BufferGeometry<N, static_cast<int>(sizeof(T)), Alignment> m_bufferGeometry;
    
    /** All the data (innermost dimension) is stored in a 1D structure and access with offsets to simulate multi-dimensionality */
    data_storage_type m_data;
    
    /** All but the innermost dimensions consist of pointers only, which are stored in a 1D structure as well */
    std::vector<void*> m_pointers;
};


// ====================================================================================================================
/**
 *  A wrapper for existing HyperBuffer data in its native format, which gives it the same API, but without data ownership.
 *  The extents of the dimensions have to be supplied during construction.
 *
 *  The pre-allocated data is expected to be in a flat (one-dimensional), contiguous memory block. Pointer memory is
 *  allocated during construction and, unlike data memory, is owned by a given instance of this class.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 */
template<typename T, int N, int Alignment = 0>
class StoragePolicyView
{
    static_assert(sizeof(T) <= static_cast<std::size_t>(std::numeric_limits<int>::max()), "Element size must fit BufferGeometry's int parameter");
    static_assert(Alignment >= 0, "Alignment must be non-negative");
    static_assert(Alignment == 0 || (Alignment > 0 && static_cast<std::size_t>(Alignment) >= alignof(T)), "Alignment must satisfy alignof(T)");
    static_assert(Alignment == 0 || (Alignment > 0 &&
                  (static_cast<std::size_t>(Alignment) % sizeof(T) == 0 || sizeof(T) % static_cast<std::size_t>(Alignment) == 0)),
                  "Alignment and element size must divide one another");
    using size_type                 = int;
    using pointer_type              = typename add_pointers_to_type<T, N>::type;
    using const_pointer_type        = typename add_const_pointers_to_type<T, N>::type;
    
public:
    static constexpr bool is_flat_storage = Alignment == 0;
    using SubBufferPolicy = StoragePolicyView<T, N-1, Alignment>;
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyView(T* preAllocatedDataFlat, I... i) :
        m_bufferGeometry(i...),
        m_externalData(preAllocatedDataFlat),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        SLB_ASSERT(m_externalData != nullptr);
        if (Alignment != 0) {
            void* aligned = m_externalData;
            std::size_t space = 1;
            SLB_ASSERT(std::align(static_cast<std::size_t>(Alignment), 1, aligned, space) != nullptr && aligned == m_externalData,
                       "External data pointer does not satisfy requested alignment");
        }
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
    }

    /** Constructor that takes an existing (owning) Buffer and creates a (non-owning) View from it */
    explicit StoragePolicyView(StoragePolicyOwning<T, N, Alignment>& owningBufferPolicy) :
        m_bufferGeometry(owningBufferPolicy.sizes()),
        m_externalData(owningBufferPolicy.getRawData()),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
    }
    
    /** Explicit Copy ctor */
    StoragePolicyView(const StoragePolicyView& other) :
        m_bufferGeometry(other.m_bufferGeometry),
        m_externalData(other.m_externalData),
        m_pointers(other.m_pointers.size())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
    }
    
    /** Explicit Assignment operator */
    StoragePolicyView& operator=(const StoragePolicyView& other)
    {
        if (this == &other) {
            return *this;
        }
        
        if (Alignment == 0) {
            // NOTE: we don't use the copy ctor here to save allocation if size is equal
            m_bufferGeometry = other.m_bufferGeometry;
            m_externalData = other.m_externalData;       // no allocation if size is equal
            m_pointers.resize(other.m_pointers.size());  // no allocation if size is equal
            m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
            
        } else if (m_bufferGeometry.getDimensionExtents() == other.m_bufferGeometry.getDimensionExtents() &&
                   m_pointers.size() == other.m_pointers.size()) {
            // Identical geometry, simply copy data and update pointers
            m_externalData = other.m_externalData;
            m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
        } else {
            StoragePolicyView copy(other);
            using std::swap;
            swap(m_bufferGeometry, copy.m_bufferGeometry);
            swap(m_externalData, copy.m_externalData);
            m_pointers.swap(copy.m_pointers);
        }
        
        return *this;
    }

    StoragePolicyView(StoragePolicyView&&) noexcept = default;
    StoragePolicyView& operator=(StoragePolicyView&&) noexcept = default;
    ~StoragePolicyView() = default;
    
    
    /** @return a modifiable pointer to a subdimension of the data */
    T* getSubDimData(size_type index) const
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return &m_externalData[offset];
    }
    
    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_bufferGeometry.getDimensionExtents()[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_bufferGeometry.getDimensionExtents(); }
    const T* getFlatData() const noexcept { return m_externalData; }
          T* getFlatData()       noexcept { return m_externalData; }

    const_pointer_type getDataPointer_Nx() const noexcept { return reinterpret_cast<const_pointer_type>(m_pointers.data()); }
          pointer_type getDataPointer_Nx()       noexcept { return reinterpret_cast<pointer_type>(m_pointers.data()); }
              const T* getDataPointer_N1() const noexcept { return static_cast<T*>(*m_pointers.data()); }
                    T* getDataPointer_N1()       noexcept { return static_cast<T*>(*m_pointers.data()); }
    
private:
    /** Handles the geometry (organization) of the data memory, enabling multi-dimensional access to it */
    BufferGeometry<N, static_cast<int>(sizeof(T)), Alignment> m_bufferGeometry;
    
    /** Pointer to the externally-allocated data memory */
    T* m_externalData;
    
    /** All but the innermost dimensions consist of pointers only, which are stored in a 1D structure as well */
    std::vector<void*> m_pointers;
};

// ====================================================================================================================
/**
 *  A wrapper for existing multi-dimensional data (e.g. float**), giving it the same API as HyperBuffer. The extents
 *  of the dimensions have to be supplied during construction. Both pointer and data memory are stored externally
 *  (this class has no ownership).
 *
 *  The pre-allocated data is expected to be stored in individual, non-contiguous memory blocks. Only the lowest-orderd
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 *
 */
template<typename T, int N>
class StoragePolicyViewNonContiguous
{
    using size_type                 = int;
    using pointer_type              = typename add_pointers_to_type<T, N>::type;
    using const_pointer_type        = typename add_const_pointers_to_type<T, N>::type;
    using subdim_pointer_type       = typename remove_pointers_from_type<pointer_type, 1>::type;
    
public:
    static constexpr bool is_flat_storage = false;
    using SubBufferPolicy = StoragePolicyViewNonContiguous<T, N-1>;
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyViewNonContiguous(pointer_type preAllocatedData, I... i) :
        m_dimensionExtents{static_cast<int>(i)...},
        m_externalData(preAllocatedData)
    {
        static_assert(sizeof...(I) == N, "Incorrect number of dimension extents");
        SLB_ASSERT(CompiletimeMath::areAllPositive(i...), "Invalid Dimension extents");
    }
            
    /** Constructor that takes the extents of the dimensions as a std::array */
    StoragePolicyViewNonContiguous(pointer_type preAllocatedData, std::array<int, N> dimensionExtents) :
        m_dimensionExtents(dimensionExtents),
        m_externalData(preAllocatedData)
    {
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** Constructor that takes the extents of the dimensions as a std::vector */
    StoragePolicyViewNonContiguous(pointer_type preAllocatedData, std::vector<int> dimensionExtentsVector) :
        m_externalData(preAllocatedData)
    {
        SLB_ASSERT(dimensionExtentsVector.size() == N, "Incorrect number of dimension extents");
        std::copy(dimensionExtentsVector.begin(), dimensionExtentsVector.end(), m_dimensionExtents.begin());
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** @return a modifiable pointer to a subdimension of the data */
    subdim_pointer_type getSubDimData(size_type index) const
    {
        return m_externalData[index];
    }

    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_dimensionExtents[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_dimensionExtents; }

    const_pointer_type getDataPointer_Nx() const noexcept { return m_externalData; }
          pointer_type getDataPointer_Nx()       noexcept { return m_externalData; }
              const T* getDataPointer_N1() const noexcept { return reinterpret_cast<const T*>(m_externalData); }
                    T* getDataPointer_N1()       noexcept { return reinterpret_cast<T*>(m_externalData); }
    
private:
    std::array<int, N> m_dimensionExtents;
    
    /** Pointer to the externally-allocated multi-dimensional data memory */
    pointer_type m_externalData;
};


} // namespace slb
