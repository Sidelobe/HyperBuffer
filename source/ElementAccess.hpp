//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <array>
#include <cstddef>
#include <utility>

#include "TemplateUtils.hpp"

namespace slb
{
namespace detail
{

/** Lowest level: data access */
template<typename T>
T& elementAt(T* p, int i) noexcept { return p[i]; }

/** Walks down the pointer hierarchy, one index per level. No allocation, no bounds checks (caller must check). */
template<typename P, typename... R>
decltype(auto) elementAt(P* p, int i, int j, R... rest) noexcept { return elementAt(p[i], j, rest...); }


/** Accesses an element using an index array, with bounds checking via at(). */
template<typename Buffer, typename Index, std::size_t N, std::size_t... I>
decltype(auto) elementAtIndices(Buffer& buffer, const std::array<Index, N>& indices, std::index_sequence<I...>)
{
    return buffer.at(indices[I]...);
}

/** Verifies that every index lies within [0, extent) of its dimension. Does not allocate on success. */
template<typename Index, std::size_t N, typename... I>
void checkIndices(const std::array<Index, N>& extents, Index i0, I... rest)
{
    static_assert(sizeof...(I) + 1 == N, "Incorrect number of indices");
    const std::array<Index, N> indices{{ i0, static_cast<Index>(rest)... }};
    for (std::size_t d = 0; d < N; ++d) {
        SLB_ASSERT(indices[d] >= 0 && indices[d] < extents[d], "Index out of range");
    }
}

} // namespace detail
} // namespace slb
