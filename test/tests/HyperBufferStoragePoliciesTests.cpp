//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴└─┘┴└─  ╚═╝└─┘┴└─  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include <array>
#include <stdexcept>
#include <vector>

#include "HyperBuffer.hpp"
#include "MemorySentinel.hpp"

using namespace slb;

using slb::detail::BufferGeometry;

namespace
{
template<typename Policy>
void observePolicyAllocation(Policy& policy)
{
    TestCommon::observeAllocation(policy.getDataPointer_Nx());
    TestCommon::observeAllocation(policy.getFlatData());
}
} // namespace

TEST_CASE("Storage policies: assignment operators")
{
    SECTION("owning") {
        StoragePolicyOwning<int, 3, 16> policy(3, 3, 8);
        
        StoragePolicyOwning<int, 3, 16>& alias = policy;
        policy = alias; // auto assignment
        REQUIRE(policy.getDataPointer_Nx() == alias.getDataPointer_Nx());
        
        StoragePolicyOwning<int, 3, 16> sameGeometry(3, 3, 8);
        policy = sameGeometry;
        REQUIRE(policy.sizes() == sameGeometry.sizes());
        REQUIRE(policy.getDataPointer_Nx() != sameGeometry.getDataPointer_Nx());
        
        StoragePolicyOwning<int, 3, 16> otherGeometry(2, 5, 8);
        policy = otherGeometry;
        REQUIRE(policy.sizes() == std::array<int, 3>{2, 5, 8});
        REQUIRE(policy.getDataPointer_Nx() != otherGeometry.getDataPointer_Nx());
    }

    SECTION("view") {
        alignas(64) int data[3*3*16] = {0};
        StoragePolicyView<int, 3, 16> policy(data, 3, 3, 8);
        
        StoragePolicyView<int, 3, 16>& alias = policy;
        policy = alias; // auto assignment
        REQUIRE(policy.getDataPointer_Nx() == alias.getDataPointer_Nx());
        
        StoragePolicyView<int, 3, 16> sameGeometry(data, 3, 3, 8);
        policy = sameGeometry;
        REQUIRE(policy.sizes() == sameGeometry.sizes());
        REQUIRE(policy.getDataPointer_Nx() != sameGeometry.getDataPointer_Nx());
        
        StoragePolicyView<int, 3, 16> otherGeometry(data, 3, 2, 8);
        policy = otherGeometry;
        REQUIRE(policy.sizes() == std::array<int, 3>{ 3, 2, 8});
        REQUIRE(policy.getDataPointer_Nx() != otherGeometry.getDataPointer_Nx());
    }
}

TEMPLATE_TEST_CASE_SIG("Storage policies: allocation failures", "",
                       ((int Alignment), Alignment), 0, 64)
{
    constexpr int elementBytes = static_cast<int>(sizeof(int));
    BufferGeometry<3, elementBytes, Alignment> geometry(3, 3, 8);
    int dataBytes = geometry.getRequiredDataArraySize() * sizeof(int);
    int pointerBytes = geometry.getRequiredPointerArraySize() * sizeof(int*);
    if (Alignment != 0) {
        dataBytes += Alignment - 1 + sizeof(void*);
    }
#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
    dataBytes += 16;
    pointerBytes += 16;
#endif
    SLB_UNUSED(dataBytes);
    SLB_UNUSED(pointerBytes);
    
    SECTION("owning data") {
        REQUIRE_THROWS([&] {
            ScopedMemorySentinel sentinel(dataBytes - 1); // Disarm before Catch handles the assertion.
            StoragePolicyOwning<int, 3, Alignment> policy(3, 3, 8);
            observePolicyAllocation(policy);
        }());
    }
    SECTION("owning pointer table") {
        REQUIRE_THROWS([&] {
            ScopedMemorySentinel sentinel(dataBytes + pointerBytes - 1); // Disarm before Catch handles the assertion.
            StoragePolicyOwning<int, 3, Alignment> policy(3, 3, 8);
            observePolicyAllocation(policy);
        }());
    }
    SECTION("view pointer table") {
        alignas(64) int data[3*3*16]{};
        SLB_UNUSED(data);
        REQUIRE_THROWS([&] {
            ScopedMemorySentinel sentinel(pointerBytes - 1); // Disarm before Catch handles the assertion.
            StoragePolicyView<int, 3, Alignment> policy(data, 3, 3, 8);
            observePolicyAllocation(policy);
        }());
    }
}

TEST_CASE("Storage policies: aligned row layout")
{
    StoragePolicyOwning<int, 3, 64> owning(2, 3, 5);
    auto rows = owning.getDataPointer_Nx();
    REQUIRE(rows[0][1] == rows[0][0] + 16); // second element is 16 elements spaced (64 bytes)

    alignas(64) int external[32]{};
    StoragePolicyView<int, 2, 64> view(external, 2, 5);
    auto externalRows = view.getDataPointer_Nx();
    REQUIRE(externalRows[0] == external);
    REQUIRE(externalRows[1] == external + 16); // second element is 16 elements spaced (64 bytes)
    externalRows[1][4] = 9;
    REQUIRE(external[20] == 9);
}

TEST_CASE("Storage policies: memory allocation - precise verification")
{
    BufferGeometry<3> bufferGeo(3, 3, 8);
    int dataArraySizeBytes = bufferGeo.getRequiredDataArraySize() * sizeof(int);
    int pointerArraySizeBytes = bufferGeo.getRequiredPointerArraySize() * sizeof(int*);
    
    MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::THROW_EXCEPTION);
    
    SECTION("owning") {
#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
        dataArraySizeBytes += 16;
        pointerArraySizeBytes += 16;
#endif
        MemorySentinel::setAllocationQuota(dataArraySizeBytes + pointerArraySizeBytes);
        MemorySentinel::setArmed(true);
        StoragePolicyOwning<int, 3> policy(bufferGeo.getDimensionExtents());
        observePolicyAllocation(policy);
        MemorySentinel::setArmed(false);
        REQUIRE(MemorySentinel::getRemainingAllocationQuota() == 0);
    }
    SECTION("view") {
        std::vector<int> data(bufferGeo.getRequiredDataArraySize());
        
#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
        pointerArraySizeBytes += 16;
#endif
        MemorySentinel::setAllocationQuota(pointerArraySizeBytes);
        MemorySentinel::setArmed(true);
        StoragePolicyView<int, 3> policy(data.data(), bufferGeo.getDimensionExtents());
        observePolicyAllocation(policy);
        MemorySentinel::setArmed(false);
        REQUIRE(MemorySentinel::getRemainingAllocationQuota() == 0);
    }
}

// some globals
static int g_alignedElementsAlive = 0;
static bool g_failAlignedCopy = false;
TEST_CASE("Storage policies: aligned element lifetime and copy failure")
{
    // NOTE: non-aligned Hyperbuffer types don't throw
    struct CustomElement
    {
        int value;
        CustomElement() : value(7) { ++g_alignedElementsAlive; }
        CustomElement(const CustomElement& other) : value(other.value)
        {
    #ifndef SLB_EXCEPTIONS_DISABLED
            if (g_failAlignedCopy) {
                throw std::runtime_error("copy failure");
            }
    #endif
            ++g_alignedElementsAlive;
        }
        CustomElement& operator=(const CustomElement&) = default;
        ~CustomElement() { --g_alignedElementsAlive; }
    };

    REQUIRE(g_alignedElementsAlive == 0);
    
    { // scope to force earlier destruction
        StoragePolicyOwning<CustomElement, 2, 16> buffer(2, 3);
        REQUIRE(buffer.getDataPointer_Nx()[1][2].value == 7);
        REQUIRE(g_alignedElementsAlive > 0);
        
        g_failAlignedCopy = true; // arm
        StoragePolicyOwning<CustomElement, 2, 16> sameShape(2, 3);
        REQUIRE_NOTHROW(sameShape = buffer);
        
    #ifndef SLB_EXCEPTIONS_DISABLED
        StoragePolicyOwning<CustomElement, 2, 16> differentShape(1, 1);
        REQUIRE_THROWS(differentShape = buffer);
        REQUIRE(differentShape.size(0) == 1); // assignment didn't take place
        REQUIRE(differentShape.getDataPointer_Nx()[0][0].value == 7);
    #endif
    }
    REQUIRE(g_alignedElementsAlive == 0); // all have been destroyed
    g_failAlignedCopy = false;
}
