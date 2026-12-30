//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>

#include "TemplateUtils.hpp"

namespace slb
{
namespace detail
{

template<typename T, std::size_t Alignment>
class AlignedAllocator
{
    // Aligment requirements & sanity checking
    static_assert(Alignment != 0 && (Alignment & (Alignment - 1)) == 0, "Alignment must be a non-zero power of two");
    static_assert(Alignment >= alignof(T), "Alignment must match element type");
    static_assert(Alignment % sizeof(T) == 0 || sizeof(T) % Alignment == 0, "Alignment and element size must be multiples");
    static constexpr std::size_t m_effectiveAlignment = Alignment < alignof(T) ? alignof(T) : Alignment;
    static_assert(m_effectiveAlignment-1 <= std::numeric_limits<std::size_t>::max() - sizeof(void*), "Alignment is too large");

public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using is_always_equal = std::true_type;
    using propagate_on_container_move_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;

    template<typename U> struct rebind {
        using other = AlignedAllocator<U, Alignment>;
    };

    AlignedAllocator() noexcept = default;
    template<typename U>
    explicit AlignedAllocator(const AlignedAllocator<U, Alignment>&) noexcept {}

    T* allocate(std::size_t count)
    {
        if (count == 0) {
            return nullptr;
        }
        if (count > max_size()) {
            std::fprintf(stderr, "Aligned allocation size overflow, cannot allocate %lu bytes!\n", count);
            fflush(stderr);
        #ifdef SLB_EXCEPTIONS_DISABLED
            std::abort();
        #else
            throw std::bad_alloc();
        #endif
        }

        const std::size_t numBytes = count * sizeof(T);
        
        // Allocate additinal room for alignment sacrifice + 1 slot for the original pointer (so we can free the memory later)
        std::size_t memSize = numBytes + (m_effectiveAlignment - 1);
        auto rawMem = static_cast<unsigned char*>(::operator new(memSize + sizeof(void*)));
        
        void* usableMemStart = rawMem + sizeof(void*); // Skip 1 slot (for 'raw' pointer)
        
        void* memArea = usableMemStart; // will be overwritten by std::align to the same as return value
        std::size_t space = memSize;    // will be decreased by std::align by the num of bytes needed to perform alignment
        void* alignedMem = std::align(m_effectiveAlignment, numBytes, memArea, space);
        SLB_ASSERT(alignedMem != nullptr, "Unable to satisfy requested alignment");
        
        unsigned char* oneSlotBeforeAlignedMem = static_cast<unsigned char*>(alignedMem) - sizeof(void*);
        std::memcpy(oneSlotBeforeAlignedMem, &rawMem, sizeof(void*)); // store original pointer
        
        return reinterpret_cast<T*>(alignedMem);
    }

    void deallocate(T* alignedMem, std::size_t) noexcept
    {
        if (alignedMem != nullptr) {
            auto storedPointerLocation = reinterpret_cast<const unsigned char*>(alignedMem) - sizeof(void*);
            unsigned char* rawMem = nullptr;
            std::memcpy(&rawMem, storedPointerLocation, sizeof(rawMem)); // retrieve original pointer
            ::operator delete(rawMem);
        }
    }

    std::size_t max_size() const noexcept
    {
        const std::size_t sacrifice = sizeof(void*) + m_effectiveAlignment - 1; // part that is 'sacrificed' to satisfy alignment
        std::size_t maxRepresentableSize = std::numeric_limits<std::size_t>::max() - sacrifice;
        maxRepresentableSize = std::min(maxRepresentableSize, static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()));
        
        return (maxRepresentableSize / sizeof(T));
    }
    
    // MARK: Hidden friends
    template<typename U, std::size_t AlignmentOther>
    friend bool operator==(const AlignedAllocator<T, Alignment>&, const AlignedAllocator<U, AlignmentOther>&) noexcept
    {
        return true;
    }
    
    template<typename U, std::size_t AlignmentOther>
    friend bool operator!=(const AlignedAllocator<T, Alignment>&, const AlignedAllocator<U, AlignmentOther>&) noexcept
    {
        return false;
    }
    
};


} // namespace detail
} // namespace slb
