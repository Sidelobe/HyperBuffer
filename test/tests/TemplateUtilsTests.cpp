//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include <array>
#include <functional>

#ifdef SLB_AMALGATED_HEADER
    #include "HyperBuffer.hpp"
#else
    #include "TemplateUtils.hpp"
    #include "CompiletimeMath.hpp"
#endif

using namespace slb::detail;

static_assert(std::is_same<add_pointers_to_type<int,1>::type, int*>{}, "");
static_assert(std::is_same<add_pointers_to_type<float,3>::type, float***>{}, "");
static_assert(std::is_same<add_pointers_to_type<float,0>::type, float>{}, "");

static_assert(std::is_same<add_const_pointers_to_type<int,1>::type, int const*>{}, "");
static_assert(std::is_same<add_const_pointers_to_type<int,2>::type, int const* const*>{}, "");
static_assert(std::is_same<add_const_pointers_to_type<float,3>::type, float const* const* const*>{}, "");
static_assert(std::is_same<add_const_pointers_to_type<float,0>::type, float>{}, "");

static_assert(std::is_same<add_pointers_to_element_type<int,1>::type, int*>{}, "");
static_assert(std::is_same<add_pointers_to_element_type<float,3>::type, float***>{}, "");
static_assert(std::is_same<add_pointers_to_element_type<float,0>::type, float>{}, "");
static_assert(std::is_same<add_pointers_to_element_type<const int,1>::type, int const*>{}, "");
static_assert(std::is_same<add_pointers_to_element_type<const int,2>::type, int const* const*>{}, "");
static_assert(std::is_same<add_pointers_to_element_type<const float,3>::type, float const* const* const*>{}, "");
static_assert(std::is_same<add_pointers_to_element_type<const float,0>::type, const float>{}, "");

static_assert(std::is_same<remove_pointers_from_type<int*,1>::type, int>{}, "");
static_assert(std::is_same<remove_pointers_from_type<float***,2>::type, float*>{}, "");
static_assert(std::is_same<remove_pointers_from_type<float**,2>::type, float>{}, "");
static_assert(std::is_same<remove_pointers_from_type<float,0>::type, float>{}, "");

static_assert(std::is_same<remove_all_pointers_from_type<float***>::type, float>{}, "");
static_assert(std::is_same<remove_all_pointers_from_type<int**>::type, int>{}, "");
static_assert(std::is_same<remove_all_pointers_from_type<float>::type, float>{}, "");

TEST_CASE("TemplateUtils Assertion Tests")
{
    SLB_ASSERT(true);
    REQUIRE_THROWS(SLB_ASSERT(false));
}

TEST_CASE("TemplateUtils VarArgOperations apply() Tests")
{
    std::array<int, 3> array { 2, 3, 4 };
    
    // first way of using it
    REQUIRE(VarArgOperations::apply(CompiletimeMath::sum<int, int, int>, array) == 9);
    
    // second way of using it
    REQUIRE(VarArgOperations::apply( [](auto&&... args)
    {
        return CompiletimeMath::sum(std::forward<decltype(args)>(args)...);
    }, array) == 9);
}

template<typename... I>
static constexpr int constExprFunction(I... i)
{
    return CompiletimeMath::sumOfCumulativeProduct(i...);
}

TEST_CASE("TemplateUtils VarArgOperations are constexpr")
{
    // this should be assignable to a constexpr
    constexpr int a = CompiletimeMath::sum(1, 2);
    static_assert(a == 3, "");
    constexpr int b = CompiletimeMath::product(1, 2);
    static_assert(b == 2, "");
    constexpr int c = CompiletimeMath::sumCapped(2, 1, 2, 3);
    static_assert(c == 3, "");
    constexpr int d = CompiletimeMath::sumOfCumulativeProduct(1, 2, 3);
    static_assert(d == 9, "");

    constexpr int e = constExprFunction(1, 2, 3);
    static_assert(e == 9, "");
}


