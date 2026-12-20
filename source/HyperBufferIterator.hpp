//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <array>
#include <cstddef>
#include <iterator>
#include <memory>
#include <type_traits>
#include <utility>

#include "HyperBufferAccess.hpp"

namespace slb
{

template<typename T, int N, class StoragePolicy>
class HyperBuffer;

namespace detail
{

/** Forward iterator over the buffer's data values in row-major order. */
template<typename T, int N, class StoragePolicy, bool IsConst>
class FlatIterator
{
    using buffer_type = typename std::conditional<IsConst, const HyperBuffer<T, N, StoragePolicy>, HyperBuffer<T, N, StoragePolicy>>::type;
    template<typename, int, class, bool> friend class FlatIterator;
    friend class HyperBuffer<T, N, StoragePolicy>;

    /** Creates an iterator at the beginning or end of the buffer. */
    FlatIterator(buffer_type* buffer, bool atEnd) :
        m_buffer(buffer)
    {
        if (atEnd) {
            m_indices[0] = buffer->sizes()[0];
        }
    }

public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using pointer = typename std::conditional<IsConst, const T*, T*>::type;
    using reference = typename std::conditional<IsConst, const T&, T&>::type;

    FlatIterator() = default;

    /** Converts a mutable iterator to a const iterator. */
    template<bool B = IsConst, typename std::enable_if<B, int>::type = 0>
    FlatIterator(const FlatIterator<T, N, StoragePolicy, false>& other) : m_buffer(other.m_buffer), m_indices(other.m_indices) {}

    // MARK: operators
    reference operator*() const
    {
        return elementAtIndices(*m_buffer, m_indices, std::make_index_sequence<N>{});
    }
    
    pointer operator->() const
    {
        return std::addressof(operator*());
    }

    FlatIterator& operator++()
    {
        for (int d = N-1; d >= 0; --d) {
            ++m_indices[d];
            if (m_indices[d] < m_buffer->sizes()[d]) {
                break;
            }
            if (d != 0) {
                m_indices[d] = 0;
            }
        }
        return *this;
    }

    FlatIterator operator++(int)
    {
        auto previous = *this;
        ++*this;
        return previous;
    }

    template<bool Other>
    bool operator==(const FlatIterator<T, N, StoragePolicy, Other>& other) const
    {
        return m_buffer == other.m_buffer && m_indices == other.m_indices;
    }
    
    template<bool Other>
    bool operator!=(const FlatIterator<T, N, StoragePolicy, Other>& other) const
    {
        return !(*this == other);
    }

private:
    buffer_type* m_buffer = nullptr;
    std::array<int, N> m_indices{};
};

} // namespace detail
} // namespace slb
