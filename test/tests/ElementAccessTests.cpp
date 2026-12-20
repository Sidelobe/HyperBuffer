//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include <array>
#include <utility>

#ifdef SLB_AMALGATED_HEADER
    #include "HyperBuffer.hpp"
#else
    #include "ElementAccess.hpp"
#endif

using namespace slb;

namespace
{
struct AccessProbe
{
    std::array<std::array<int, 3>, 2> values{{{{0, 1, 2}}, {{3, 4, 5}}}};

    const int& at(int row, int column) const
    {
        return values.at(row).at(column);
    }

    int& at(int row, int column)
    {
        return values.at(row).at(column);
    }
};
}

TEST_CASE("ElementAccess: elementAt")
{
    int row0[] = {0, 1, 2};
    int row1[] = {3, 4, 5};
    int* rows[] = {row0, row1};
    int** planes[] = {rows};
    const int* constRows[] = {row0, row1};

    REQUIRE(detail::elementAt(row0, 2) == 2);
    REQUIRE(detail::elementAt(rows, 1, 2) == 5);
    REQUIRE(detail::elementAt(planes, 0, 1, 2) == 5);
    REQUIRE(detail::elementAt(constRows, 1, 0) == 3);
    detail::elementAt(rows, 1, 1) = 42;
    REQUIRE(row1[1] == 42);
}

TEST_CASE("ElementAccess: elementAtIndices")
{
    AccessProbe probe;
    const std::array<int, 2> indices{{1, 2}};
    const auto& constProbe = probe;

    REQUIRE(detail::elementAtIndices(constProbe, indices, std::make_index_sequence<2>{}) == 5);
    detail::elementAtIndices(probe, indices, std::make_index_sequence<2>{}) = 42;
    REQUIRE(probe.values[1][2] == 42);

    const std::array<int, 2> invalid{{2, 0}};
    SLB_UNUSED(invalid);
    REQUIRE_THROWS(detail::elementAtIndices(probe, invalid, std::make_index_sequence<2>{}));
}

TEST_CASE("ElementAccess: checkIndices")
{
    const std::array<int, 3> extents{{2, 3, 4}};
    SLB_UNUSED(extents);
    REQUIRE_NOTHROW(detail::checkIndices(extents, 0, 2, 3));
    REQUIRE_THROWS(detail::checkIndices(extents, -1, 0, 0));
    REQUIRE_THROWS(detail::checkIndices(extents, 0, -1, 0));
    REQUIRE_THROWS(detail::checkIndices(extents, 0, 0, -1));
    REQUIRE_THROWS(detail::checkIndices(extents, 2, 0, 0));
    REQUIRE_THROWS(detail::checkIndices(extents, 0, 3, 0));
    REQUIRE_THROWS(detail::checkIndices(extents, 0, 0, 4));
}
