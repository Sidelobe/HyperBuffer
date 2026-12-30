//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include <algorithm>
#include <array>
#include <numeric>

#include "HyperBuffer.hpp"

using namespace slb;

template<typename Buffer>
static void verifySTLAlgorithms(Buffer& buffer)
{
    const std::array<int, 12> values{{9, 1, 7, 8, 2, 6, 5, 3, 4, 12, 10, 11}};
    int index = 0;
    for (int plane = 0; plane < 2; ++plane) {
        for (int row = 0; row < 2; ++row) {
            for (int column = 0; column < 3; ++column) {
                buffer[plane][row][column] = values[static_cast<std::size_t>(index++)];
            }
        }
    }

    // Flat iterators visit all rows in row-major order, including disjoint rows.
    auto found = std::find(buffer.begin(), buffer.end(), 10);
    REQUIRE(found != buffer.end());
    REQUIRE(&*found == &buffer[1][1][1]);

    const auto& constBuffer = buffer;
    REQUIRE(std::find(constBuffer.begin(), constBuffer.end(), 42) == constBuffer.end());
    REQUIRE(std::equal(constBuffer.cbegin(), constBuffer.cend(), values.cbegin(), values.cend()));
    REQUIRE(std::accumulate(constBuffer.cbegin(), constBuffer.cend(), 0) == 78);

    // Flat iterators are forward iterators; an individual row provides random access.
    int* row = buffer[1][0];
    std::sort(row, row + buffer.size(2));
    const std::array<int, 12> sortedRow{{9, 1, 7, 8, 2, 6, 3, 4, 5, 12, 10, 11}};
    REQUIRE_FALSE(std::equal(constBuffer.cbegin(), constBuffer.cend(), values.cbegin(), values.cend()));
    REQUIRE(std::equal(constBuffer.cbegin(), constBuffer.cend(), sortedRow.cbegin(), sortedRow.cend()));
    REQUIRE(std::accumulate(buffer.begin(), buffer.end(), 10) == 88);
}

TEST_CASE("HyperBuffer STL integration")
{
    SECTION("owning buffer")
    {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        verifySTLAlgorithms(buffer);
    }
    SECTION("contiguous view")
    {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        HyperBufferView<int, 3> view(buffer);
        verifySTLAlgorithms(view);
    }
    SECTION("external-pointers view with disjoint rows")
    {
        int a[3] = {};
        int b[3] = {};
        int c[3] = {};
        int d[3] = {};
        int* plane0[] = {a, b};
        int* plane1[] = {c, d};
        int** planes[] = {plane0, plane1};
        HyperBufferViewExtPointers<int, 3> view(planes, 2, 2, 3);
        verifySTLAlgorithms(view);
    }
}
