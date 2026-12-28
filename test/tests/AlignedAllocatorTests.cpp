#include "TestCommon.hpp"

#include <climits>
#include <iostream>
#include <limits>
#include <memory>
#include <vector>

#include "MemorySentinel.hpp"

#ifdef SLB_AMALGATED_HEADER
    #include "HyperBuffer.hpp"
#else
    #include "AlignedAllocator.hpp"
#endif

TEST_CASE("AlignedAllocator (de)allocation tests")
{
    constexpr std::size_t alignment = 128;
    using Allocator = slb::AlignedAllocator<int, alignment>;
    
    SECTION("Success") {
        Allocator allocator;
        size_t allocateSize = GENERATE(2, 4, 16, 2048);
        int* myMem = allocator.allocate(allocateSize);
        REQUIRE(myMem != nullptr);
        REQUIRE(((uintptr_t)myMem % alignment) == 0);
        allocator.deallocate(myMem, allocateSize);
    }
    
    SECTION("Graceful failure") {
        
        REQUIRE(Allocator{}.allocate(0) == nullptr);
        Allocator{}.deallocate(nullptr, INT_MAX);
        Allocator{}.deallocate(nullptr, 0);
        
        Allocator allocator;
        int* p = allocator.allocate(8);
        allocator.deallocate(p, INT_MAX); // size is irrelevant
        
    #ifndef SLB_EXCEPTIONS_DISABLED
        SECTION("Exceed allocation size") {
            // Exception is thrown if the requested allocation size exceeds the maximum size of the allocator
            std::cout << "NOTE: expect one stderr entry: ";
            std::cout.flush();
            REQUIRE_THROWS(Allocator{}.allocate(allocator.max_size() + 1));
        }
    #endif
    }
}

TEST_CASE("AlignedAllocator max_size respects its limits")
{
    using T = int;
    SECTION("Max is either sizeLimit or differenceLimit") {
        constexpr std::size_t alignment = 128;
        using Allocator = slb::AlignedAllocator<T, alignment>;
        
        const std::size_t overhead = sizeof(void*) + alignment - 1;
        const std::size_t sizeLimit =
        (std::numeric_limits<std::size_t>::max() - overhead) / sizeof(T);
        const std::size_t differenceLimit =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(T);
        
        const auto max = Allocator{}.max_size();
        REQUIRE(max <= sizeLimit);
        REQUIRE(max <= differenceLimit);
        REQUIRE((max == sizeLimit || max == differenceLimit));
    }
    SECTION("Ensure there is a sacrifice for alignment") {
        constexpr std::size_t alignment = std::size_t{1} << (std::numeric_limits<std::size_t>::digits - 1);
        using Allocator = slb::AlignedAllocator<unsigned char, alignment>;
        
        const auto overhead = sizeof(void*) + alignment - 1;
        REQUIRE(Allocator{}.max_size() <=
                std::numeric_limits<std::size_t>::max() - overhead);
    }
}

TEST_CASE("AlignedAllocator aligns vector storage")
{
    using Allocator = slb::AlignedAllocator<int, 128>;
    std::vector<int, Allocator> values(51, 7);
    const void* address = values.data();
    void* aligned = values.data();
    std::size_t space = 1;
    REQUIRE(std::align(128, 1, aligned, space) == address);
    REQUIRE(values[4] == 7);  // verify one of that data elements.

    int x, y;
    {
        // Verify that accessing elements does not allocate memory
        ScopedMemorySentinel sentinel;
        x = values[34];
        values[12] = 2;
        
        y = values.at(23);
        values.at(45) = 3;
    }
    REQUIRE(x == 7);
    REQUIRE(y == 7);

    // Ensure a copy of the vector is also aligned and has separate storage
    std::vector<int, Allocator> copy(values);
    aligned = copy.data();
    space = 1;
    REQUIRE(std::align(128, 1, aligned, space) == copy.data());
    REQUIRE(copy[4] == 7);
    REQUIRE(copy.data() != values.data());
}
