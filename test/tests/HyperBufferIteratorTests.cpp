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
#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>

#include "HyperBuffer.hpp"
#include "MemorySentinel.hpp"

using namespace slb;

using FlatIteratorExtPointers = HyperBufferViewExtPointers<int, 3>;
static_assert(std::is_same<decltype(*std::declval<FlatIteratorExtPointers::iterator>()), int&>::value, "Mutable iterator reference");
static_assert(std::is_same<decltype(*std::declval<FlatIteratorExtPointers::const_iterator>()), const int&>::value, "Const iterator reference");
static_assert(std::is_same<std::iterator_traits<FlatIteratorExtPointers::iterator>::iterator_category, std::forward_iterator_tag>::value, "Forward iteration");
static_assert(std::is_convertible<FlatIteratorExtPointers::iterator, FlatIteratorExtPointers::const_iterator>::value, "Iterator converts to const");
static_assert(!std::is_convertible<FlatIteratorExtPointers::const_iterator, FlatIteratorExtPointers::iterator>::value, "Const iterator cannot become mutable");

template<typename Buffer>
static void verifyIterator(Buffer& buffer)
{
    REQUIRE(std::distance(buffer.begin(), buffer.end()) == 12);
    int number = 0;
    for (auto& value : buffer) {
        value = number;
        ++number;
    }

    const auto& constBuffer = buffer;
    REQUIRE(std::equal(constBuffer.cbegin(), constBuffer.cend(),
                       std::array<int, 12>{{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}.begin()));
    REQUIRE(*std::find(buffer.begin(), buffer.end(), 7) == 7);
    REQUIRE(std::find(constBuffer.begin(), constBuffer.end(), 100) == constBuffer.end());

    auto first = buffer.begin();
    *first = -1;
    typename Buffer::const_iterator constFirst = first;
    REQUIRE(first == constFirst);
    REQUIRE(constFirst == first);
    REQUIRE_FALSE(first != constFirst);
    REQUIRE_FALSE(constFirst != first);
    auto previous = first++;
    REQUIRE(first != constFirst);
    REQUIRE(constFirst != first);
    REQUIRE_FALSE(first == constFirst);
    REQUIRE_FALSE(constFirst == first);
    REQUIRE(*previous == -1);
    REQUIRE(*first == 1);
    auto copy = first;
    ++first;
    REQUIRE(*copy == 1);
    REQUIRE(*first == 2);

    int sum = 0;
    {
        ScopedMemorySentinel sentinel;
        for (const auto& value : constBuffer) {
            sum += value;
        }
    }
    REQUIRE(sum == 65);
}

TEST_CASE("HyperBufferIterator: flat iteration")
{
    SECTION("owning 3D and contiguous view")
    {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        verifyIterator(buffer);
        HyperBufferView<int, 3> view(buffer);
        verifyIterator(view);
    }
    SECTION("external pointers with disjoint 3D rows")
    {
        int a[3] = {};
        int b[3] = {};
        int c[3] = {};
        int d[3] = {};
        int* plane0[] = {a, b};
        int* plane1[] = {c, d};
        int** planes[] = {plane0, plane1};
        HyperBufferViewExtPointers<int, 3> view(planes, 2, 2, 3);
        verifyIterator(view);
    }
    SECTION("1D variants")
    {
        HyperBuffer<int, 1> owner(12);
        int values[12] = {};
        HyperBufferView<int, 1> view(values, 12);
        HyperBufferViewExtPointers<int, 1> extPointers(values, 12);
        verifyIterator(owner);
        verifyIterator(view);
        verifyIterator(extPointers);
    }
}

