//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <array>
#include <cstdint>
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
    using pointer_type              = typename detail::add_pointers_to_type<T, N>::type;
    using const_pointer_type        = typename detail::add_const_pointers_to_type<T, N>::type;
    using data_storage_type         = std::conditional_t<Alignment <= 0, std::vector<T>,
                                                                         std::vector<T, detail::AlignedAllocator<T, Alignment>> >;

public:
    static constexpr bool is_flat_storage = Alignment == 0;
    static constexpr int alignment = Alignment;
    using SubBufferPolicy      = StoragePolicyView<T, N-1, Alignment>; // SubBuffers of an 'owning' are always a 'view' !
    using ConstSubBufferPolicy = StoragePolicyView<const T, N-1, Alignment>; // ... with const elements, if obtained from a const buffer
    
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
        
        if (m_data.size() == other.m_data.size() && m_pointers.size() == other.m_pointers.size()) {
            // If both data & pointer sizes are identical, reuse storage;
            std::copy(other.m_data.begin(), other.m_data.end(), m_data.begin()); // if this throws, the original geometry remains valid
            m_bufferGeometry = other.m_bufferGeometry;
            m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
            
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
    
    /** @return a modifiable pointer to a subdimension of the data. Since storage is flat, this is just at an offset.  */
    T* getSubDimData(size_type index)
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return getRawData(offset);
    }
    
    /** @return a read-only pointer to a subdimension of the data. Since storage is flat, this is just at an offset. */
    const T* getConstSubDimData(size_type index) const
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return &m_data[offset];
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
    /** @returns a pointer to the raw data at a given offset. */
    T* getRawData(int offset = 0)
    {
        return &m_data[offset];
    }

private:
    friend class StoragePolicyView<T, N, Alignment>;
    
    /** Handles the geometry (organization) of the data memory, enabling multi-dimensional access to it */
    detail::BufferGeometry<N, static_cast<int>(sizeof(T)), Alignment> m_bufferGeometry;
    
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
    using pointer_type              = typename detail::add_pointers_to_element_type<T, N>::type;
    using const_pointer_type        = typename detail::add_const_pointers_to_type<T, N>::type;
    
public:
    static constexpr bool is_flat_storage = Alignment == 0;
    static constexpr int alignment = Alignment;
    using SubBufferPolicy      = StoragePolicyView<T, N-1, Alignment>;
    using ConstSubBufferPolicy = StoragePolicyView<const T, N-1, Alignment>;
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyView(T* preAllocatedDataFlat, I... i) :
        m_bufferGeometry(i...),
        m_externalData(preAllocatedDataFlat),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        SLB_ASSERT(m_externalData != nullptr);
        SLB_ASSERT(Alignment == 0 || reinterpret_cast<std::uintptr_t>(m_externalData) % static_cast<std::uintptr_t>(Alignment) == 0,
                   "External data pointer does not satisfy requested alignment");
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
        if (this == &other) { return *this; }
        
        // Resize before changing the view so a potential allocation failure leaves it unchanged.
        m_pointers.resize(other.m_pointers.size());
        m_bufferGeometry = other.m_bufferGeometry;
        m_externalData = other.m_externalData;
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
        
        return *this;
    }

    StoragePolicyView(StoragePolicyView&&) noexcept = default;
    StoragePolicyView& operator=(StoragePolicyView&&) noexcept = default;
    ~StoragePolicyView() = default;
    
    
    /** @return a modifiable pointer to a subdimension of the data. Since storage is flat, this is just at an offset. */
    T* getSubDimData(size_type index) const
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return &m_externalData[offset];
    }
    
    /** @return a read-only pointer to a subdimension of the data. Since storage is flat, this is just at an offset. */
    const T* getConstSubDimData(size_type index) const { return getSubDimData(index); }
    
    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_bufferGeometry.getDimensionExtents()[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_bufferGeometry.getDimensionExtents(); }
    const T* getFlatData() const noexcept { return m_externalData; }
          T* getFlatData()       noexcept { return m_externalData; }

    // NOTE: The pointer table has untyped (void*) storage. We're allowing access to those elements as `int*` and `const int*`
    //       which is strictly-speaking undefined behavior, but it is a practical solution that is tested extensively in CI.
    const_pointer_type getDataPointer_Nx() const noexcept { return static_cast<const_pointer_type>(static_cast<const void*>(m_pointers.data())); }
          pointer_type getDataPointer_Nx()       noexcept { return static_cast<pointer_type>(static_cast<void*>(m_pointers.data())); }
              const T* getDataPointer_N1() const noexcept { return static_cast<T*>(*m_pointers.data()); }
                    T* getDataPointer_N1()       noexcept { return static_cast<T*>(*m_pointers.data()); }
    
private:
    /** Handles the geometry (organization) of the data memory, enabling multi-dimensional access to it */
    detail::BufferGeometry<N, static_cast<int>(sizeof(T)), Alignment> m_bufferGeometry;
    
    /** Pointer to the externally-allocated data memory */
    T* m_externalData;
    
    /** All but the innermost dimensions consist of pointers only, which are stored in a 1D structure as well */
    std::vector<void*> m_pointers;
};

// ====================================================================================================================
/**
 *  A wrapper for existing multi-dimensional data (e.g. `float**`), giving it the same API as HyperBuffer. The extents
 *  of the dimensions have to be supplied during construction. Both pointer and data memory are stored externally
 *  (this class has no ownership).
 *
 *  The externally-provided pointers may refer to separate or contiguous data blocks.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 *
 */
template<typename T, int N>
class StoragePolicyViewExtPointers
{
    using size_type                 = int;
    using pointer_type              = typename detail::add_pointers_to_element_type<T, N>::type;
    using const_pointer_type        = typename detail::add_const_pointers_to_type<T, N>::type;
    using subdim_pointer_type       = typename detail::remove_pointers_from_type<pointer_type, 1>::type;
    using const_subdim_pointer_type = typename detail::add_const_pointers_to_type<const T, N-1>::type;
    
public:
    static constexpr bool is_flat_storage = false;
    static constexpr int alignment = 0;
    using SubBufferPolicy      = StoragePolicyViewExtPointers<T, N-1>;
    using ConstSubBufferPolicy = StoragePolicyViewExtPointers<const T, N-1>;
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyViewExtPointers(pointer_type preAllocatedData, I... i) :
        m_dimensionExtents{static_cast<int>(i)...},
        m_externalData(preAllocatedData)
    {
        static_assert(sizeof...(I) == N, "Incorrect number of dimension extents");
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(i...), "Invalid Dimension extents");
    }
            
    /** Constructor that takes the extents of the dimensions as a std::array */
    StoragePolicyViewExtPointers(pointer_type preAllocatedData, std::array<int, N> dimensionExtents) :
        m_dimensionExtents(dimensionExtents),
        m_externalData(preAllocatedData)
    {
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** Constructor that takes the extents of the dimensions as a std::vector */
    StoragePolicyViewExtPointers(pointer_type preAllocatedData, std::vector<int> dimensionExtentsVector) :
        m_externalData(preAllocatedData)
    {
        SLB_ASSERT(dimensionExtentsVector.size() == N, "Incorrect number of dimension extents");
        std::copy(dimensionExtentsVector.begin(), dimensionExtentsVector.end(), m_dimensionExtents.begin());
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** @return a modifiable pointer to a subdimension of the data */
    subdim_pointer_type getSubDimData(size_type index) const
    {
        return m_externalData[index];
    }
    
    /** @return a pointer to a subdimension of the data, with const-qualified elements and pointer levels */
    const_subdim_pointer_type getConstSubDimData(size_type index) const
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
