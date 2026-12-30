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
#include <cstddef>
#include <type_traits>
#include <utility>

#include "HyperBufferStoragePolicies.hpp"
#include "ElementAccess.hpp"
#include "HyperBufferIterator.hpp"
#include "IntArrayOperations.hpp"
#include "CompiletimeMath.hpp"

// Macros to restrict a function declaration to certain use cases, e.g. 1-dimensional, higher-dimensional, ...
#define SLB_FOR_N1 template<int M=N, std::enable_if_t<(M==1), int> = 0>
#define SLB_FOR_NX template<int M=N, std::enable_if_t<(M>1), int> = 0>
#define SLB_FOR_FLAT_STORAGE template<class P = StoragePolicy, std::enable_if_t<std::is_same<P, StoragePolicy>::value && P::is_flat_storage, int> = 0>
#define SLB_FOR_ALIGNED_STORAGE template<class P = StoragePolicy, std::enable_if_t<std::is_same<P, StoragePolicy>::value && P::is_aligned_storage, int> = 0>

// For N>1 and any number / exactly N-1 variable arguments
#define SLB_FOR_NX_V template<int M=N, typename... I, std::enable_if_t<(M>1 && sizeof...(I)<M-1), int> = 0>
#define SLB_FOR_NX_N template<int M=N, typename... I, std::enable_if_t<(M>1 && sizeof...(I)==M-1), int> = 0>

namespace slb
{

/**
 *  HyperBuffer is a container for dynamically-allocated N-dimensional datasets. The extents of the dimensions have
 *  to be supplied during construction and are not changeable afterwards.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3),
 *    StoragePolicy:
 *      -# 'Owning' (default): uses the native memory model and has full ownership of the multi-dimensional data
 *      -# 'View': same memory model as 'owning', but without ownership: uses an externally-allocated 1-D data block
 *      -# 'External Pointers View': uses externally-allocated pointers and data
 *    Optional aligned owning and view aliases are available as HyperBufferAligned<T,N,Alignment> and
 *    HyperBufferViewAligned<T,N,Alignment>.
 *
 *  - Allocation may occur during construction, assignment, and when calling subView().
 */
template<typename T, int N, class StoragePolicy = StoragePolicyOwning<T, N>>
class HyperBuffer
{
    using multidim_pointer_type       = typename detail::add_pointers_to_element_type<T, N>::type;
    using multidim_const_pointer_type = typename detail::add_const_pointers_to_type<T, N>::type;
    using subdim_pointer_type         = typename detail::remove_pointers_from_type<multidim_pointer_type, 1>::type;
    using subdim_const_pointer_type   = typename detail::remove_pointers_from_type<multidim_const_pointer_type, 1>::type;
    
public:
    using value_type = T;
    using size_type = std::size_t;
    using index_type = int;
    template<bool IsConst> using flat_iterator = detail::FlatIterator<T, N, StoragePolicy, IsConst>;
    using iterator = flat_iterator<false>;
    using const_iterator = flat_iterator<true>;
    
    /** Number of dimensions */
    static constexpr int rank() noexcept { return N; }
    /** Size of one element in bytes */
    static constexpr std::size_t elementSize() noexcept { return sizeof(T); }
    /** Configured data storage alignment in bytes (0 if not speciified) */
    static constexpr int alignment() noexcept { return StoragePolicy::alignment; }

    /** Generic Constructor that forwards all arguments to the storage policy constructor */
    template<typename... I>
    explicit HyperBuffer(I... i) : m_storage(i...) {}
    
    ~HyperBuffer() = default;
    
    // MARK: need explicit default copy/move ctors and assignment operators for this object to be fully copyable/moveable
    HyperBuffer(const HyperBuffer&) = default;
    HyperBuffer& operator=(const HyperBuffer&) = default;
    HyperBuffer(HyperBuffer&&) noexcept = default;
    HyperBuffer& operator= (HyperBuffer&&) noexcept = default;
    
    /**
     * Copy constructor from an object with a different storage policy. Enabled only Policy differs from current one
     * (to avoid hijacking the 'normal' copy constructor).
     * @attention This is dangerous. It's meant to allow a 'view' to be constructed from an 'owning' buffer only and is
     * implemented using a special ctor in the corresponding StoragePolicy.
     */
    template<typename U, int M, class AnotherStoragePolicy, typename std::enable_if_t<!std::is_same<AnotherStoragePolicy, StoragePolicy>::value, int> = 0>
    explicit HyperBuffer(HyperBuffer<U, M, AnotherStoragePolicy>& other) : m_storage(other.m_storage) {}
    
    // MARK: dimension extents -- by design, HyperBuffer uses signed types for this
    int size(index_type i) const { SLB_ASSERT(i>=0, "Index is < 0"); return m_storage.size(i); }
    const std::array<int, N>& sizes() const noexcept { return m_storage.sizes(); }
    int elementCount() const
    {
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(sizes()), "Invalid dimension extent");
        return detail::StdArrayOperations::product(sizes());
    }

    bool empty() const noexcept { return detail::CompiletimeMath::containsZero(sizes()); }
    
    // MARK: iterators
    const_iterator begin()  const noexcept { return const_iterator(this, false); }
    const_iterator cbegin() const noexcept { return begin(); }
          iterator begin()        noexcept { return iterator(this, false); }
    const_iterator end()    const noexcept { return const_iterator(this, true); }
    const_iterator cend()   const noexcept { return end(); }
          iterator end()          noexcept { return iterator(this, true); }
    
    const T& front() const { return *begin(); }
          T& front()       { return *begin(); }
    const T& back()  const { return detail::elementAtIndices(*this, lastIndices(), std::make_index_sequence<N>{}); }
          T& back()        { return detail::elementAtIndices(*this, lastIndices(), std::make_index_sequence<N>{}); }
    
    void fill(const T& value) { std::fill(begin(), end(), value); }
    
    // MARK: flatData() -- allows accessing multidimensional data as one would a contiguous array
    SLB_FOR_FLAT_STORAGE const T* flatData() const noexcept { return m_storage.getFlatData(); }
    SLB_FOR_FLAT_STORAGE       T* flatData()       noexcept { return m_storage.getFlatData(); }
    
    // MARK: data() -- raw pointer to beginning of underlying storage (pointers or data, depending on dimension)
    SLB_FOR_NX multidim_const_pointer_type data() const noexcept { return m_storage.getDataPointer_Nx(); }
    SLB_FOR_NX       multidim_pointer_type data()       noexcept { return m_storage.getDataPointer_Nx(); }
    SLB_FOR_N1           const T* data() const noexcept { return m_storage.getDataPointer_N1(); }
    SLB_FOR_N1                 T* data()       noexcept { return m_storage.getDataPointer_N1(); }
    
    // MARK: operator[] -- raw data/pointer access; returns pointer N>1, reference for N=1
    SLB_FOR_NX subdim_const_pointer_type operator[] (index_type i) const { return m_storage.getDataPointer_Nx()[i]; }
    SLB_FOR_NX       subdim_pointer_type operator[] (index_type i)       { return m_storage.getDataPointer_Nx()[i]; }
    SLB_FOR_N1                  const T& operator[] (index_type i) const { return m_storage.getDataPointer_N1()[i]; }
    SLB_FOR_N1                        T& operator[] (index_type i)       { return m_storage.getDataPointer_N1()[i]; }

    // MARK: at(...) -- Exists only for call with N parameters, returns data. Bounds-checked; allocation-free on success.
    SLB_FOR_NX_N const T& at(index_type dn, I... i) const
    {
        detail::checkIndices(sizes(), dn, i...);
        return detail::elementAt(m_storage.getDataPointer_Nx(), dn, static_cast<int>(i)...);
    }
    SLB_FOR_NX_N T& at(index_type dn, I... i)
    {
        detail::checkIndices(sizes(), dn, i...);
        return detail::elementAt(m_storage.getDataPointer_Nx(), dn, static_cast<int>(i)...);
    }
    SLB_FOR_N1 const T& at(index_type i) const
    {
        detail::checkIndices(sizes(), i);
        return m_storage.getDataPointer_N1()[i];
    }
    SLB_FOR_N1 T& at(index_type i)
    {
        detail::checkIndices(sizes(), i);
        return m_storage.getDataPointer_N1()[i];
    }
    
    // MARK: subView(...) -- returns <T,N-1> instance
    // A subview of a const buffer has const elements (HyperBuffer<const T, ...>)
    SLB_FOR_NX_V decltype(auto) subView(index_type dn, I... i) const { return createConstSubBuffer(dn).subView(i...); } // recursive call
    SLB_FOR_NX   decltype(auto) subView(index_type dn)         const { return createConstSubBuffer(dn); }
    SLB_FOR_NX_V decltype(auto) subView(index_type dn, I... i)       { return createSubBuffer(dn).subView(i...); } // recursive call
    SLB_FOR_NX   decltype(auto) subView(index_type dn)               { return createSubBuffer(dn); }
    
private:
    std::array<index_type, N> lastIndices() const noexcept
    {
        std::array<index_type, N> indices{};
        for (index_type d = 0; d < N; ++d) indices[d] = sizes()[d] - 1;
        return indices;
    }

    HyperBuffer<T, N-1, typename StoragePolicy::SubBufferPolicy> createSubBuffer(index_type index)
    {
        SLB_ASSERT(index >= 0 && index < this->size(0), "Index out of range");
        auto subViewData = m_storage.getSubDimData(index);
        std::array<int, N-1> subViewDims = detail::StdArrayOperations::shaveOffFirstElement(sizes());
        return HyperBuffer<T, N-1, typename StoragePolicy::SubBufferPolicy>(subViewData, subViewDims);
    }
    
    HyperBuffer<const T, N-1, typename StoragePolicy::ConstSubBufferPolicy> createConstSubBuffer(index_type index) const
    {
        SLB_ASSERT(index >= 0 && index < this->size(0), "Index out of range");
        auto subViewData = m_storage.getConstSubDimData(index);
        std::array<int, N-1> subViewDims = detail::StdArrayOperations::shaveOffFirstElement(sizes());
        return HyperBuffer<const T, N-1, typename StoragePolicy::ConstSubBufferPolicy>(subViewData, subViewDims);
    }
    
private:
    // Allow instances with other template arguments to access private members
    template<typename U, int M, class AnotherStoragePolicy> friend class HyperBuffer;
    StoragePolicy m_storage;
    
};

// MARK: Aliases (for convenience)

template<typename T, int N>
using HyperBufferView = HyperBuffer<T, N, StoragePolicyView <T, N>>;

template<typename T, int N>
using HyperBufferViewExtPointers = HyperBuffer<T, N, StoragePolicyViewExtPointers <T, N>>;

namespace detail
{
template<typename T, int N, int Alignment>
struct AlignedStorageSelection
{
    static_assert(Alignment > 0 && (Alignment & (Alignment - 1)) == 0, "Alignment must be a non-zero power of two");
    static_assert(Alignment > 0 && static_cast<std::size_t>(Alignment) >= alignof(T), "Alignment must match element type");
    static_assert(Alignment > 0 && (static_cast<std::size_t>(Alignment) % sizeof(T) == 0 ||
                                   sizeof(T) % static_cast<std::size_t>(Alignment) == 0), "Alignment and element size must be multiples");
    using Owning = StoragePolicyOwning<T, N, Alignment>;
    using View = StoragePolicyView<T, N, Alignment>;
};
} // namespace detail

template<typename T, int N, int Alignment>
using HyperBufferAligned = HyperBuffer<T, N, typename detail::AlignedStorageSelection<T, N, Alignment>::Owning>;

template<typename T, int N, int Alignment>
using HyperBufferViewAligned = HyperBuffer<T, N, typename detail::AlignedStorageSelection<T, N, Alignment>::View>;

} // namespace slb

// These helper macros are only needed within the class definition above
#undef SLB_FOR_N1
#undef SLB_FOR_NX
#undef SLB_FOR_NX_V
#undef SLB_FOR_NX_N
#undef SLB_FOR_ALIGNED_STORAGE
