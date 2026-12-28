//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <catch2/catch.hpp>

/* Detect if exceptions are disabled (works on GCC, Clang and MSVC) */
#if !defined(__cpp_exceptions) && !defined(__EXCEPTIONS) && !defined(_CPPUNWIND) && !defined(SLB_EXCEPTIONS_DISABLED)
  #define SLB_EXCEPTIONS_DISABLED 1
#endif

// When exceptions are disbled, we redefine catch2's REQUIRE_THROWS, so we can compile.
// Any REQUIRE_THROWS statements in tests will dissappear / do nothing
#ifdef SLB_EXCEPTIONS_DISABLED
    #define REQUIRE_THROWS_CATCH2 REQUIRE_THROWS
    #undef REQUIRE_THROWS
    #define REQUIRE_THROWS(...)
    #define REQUIRE_THROWS_WITH_CATCH2 REQUIRE_THROWS_WITH
    #undef REQUIRE_THROWS_WITH
    #define REQUIRE_THROWS_WITH(...)
    #define REQUIRE_NOTHROW_CATCH2 REQUIRE_NOTHROW
    #undef REQUIRE_NOTHROW
    #define REQUIRE_NOTHROW(...)
#endif

namespace TestCommon
{

/** @returns true if the given pointer is aligned to the given number of bytes */
static inline bool isAlignedTo(const void* ptr, std::size_t alignment)
{
    return ptr != nullptr && (reinterpret_cast<std::uintptr_t>(ptr) % alignment) == 0;
}

// Defined separately to make storage escape in optimized test builds; allocation elision is still permitted.
void observeAllocation(const void* address);

using stl_size_type = typename std::vector<float>::size_type;
constexpr stl_size_type STL(int i) { return static_cast<stl_size_type>(i); }

static inline std::vector<float> createRandomVector(int length, int seed=0)
{
    std::vector<float> result(STL(length));
    std::mt19937 engine(static_cast<unsigned>(seed));
    std::uniform_real_distribution<> dist(-1, 1); //(inclusive, inclusive)
    for (auto& sample : result) {
        sample = static_cast<float>(dist(engine));
    }
    return result;
}

static inline std::vector<int> createRandomVectorInt(int length, int seed=0)
{
    std::vector<int> result(STL(length));
    std::mt19937 engine(static_cast<unsigned>(seed));
    std::uniform_real_distribution<> dist(-1, 1); //(inclusive, inclusive)
    for (auto& sample : result) {
        sample = static_cast<int>(1000*dist(engine));
    }
    return result;
}



} // namespace TestCommon
