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

namespace
{

template<typename Policy>
void observePolicyAllocation(Policy& policy)
{
    TestCommon::observeAllocation(policy.getDataPointer_Nx());
    TestCommon::observeAllocation(policy.getFlatData());
}
} // namespace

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
    
    SECTION("owning data") {
        ScopedMemorySentinel sentinel(dataBytes - 1);
        REQUIRE_THROWS([&] {
            StoragePolicyOwning<int, 3, Alignment> policy(3, 3, 8);
            observePolicyAllocation(policy);
        }());
    }
    SECTION("owning pointer table") {
        ScopedMemorySentinel sentinel(dataBytes + pointerBytes - 1);
        REQUIRE_THROWS([&] {
            StoragePolicyOwning<int, 3, Alignment> policy(3, 3, 8);
            observePolicyAllocation(policy);
        }());
    }
    SECTION("view pointer table") {
        alignas(64) int data[3*3*16]{};
        ScopedMemorySentinel sentinel(pointerBytes - 1);
        SLB_UNUSED(data);
        REQUIRE_THROWS([&] {
            StoragePolicyView<int, 3, Alignment> policy(data, 3, 3, 8);
            observePolicyAllocation(policy);
        }());
    }
}

TEST_CASE("Storage policies: memory allocation - precise verification")
{
    BufferGeometry<3> bufferGeo(3, 3, 8);
    int dataArraySizeBytes = bufferGeo.getRequiredDataArraySize() * sizeof(int);
    int pointerArraySizeBytes = bufferGeo.getRequiredPointerArraySize() * sizeof(int*);
    
    auto& sentinel = MemorySentinel::getInstance();
    MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::THROW_EXCEPTION);
    
    SECTION("owning") {
#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
        dataArraySizeBytes += 16;
        pointerArraySizeBytes += 16;
#endif
        MemorySentinel::setAllocationQuota(dataArraySizeBytes + pointerArraySizeBytes);
        sentinel.setArmed(true);
        StoragePolicyOwning<int, 3> policy(bufferGeo.getDimensionExtents());
        observePolicyAllocation(policy);
        sentinel.setArmed(false);
        REQUIRE(MemorySentinel::getRemainingAllocationQuota() == 0);
    }
    SECTION("view") {
        std::vector<int> data(bufferGeo.getRequiredDataArraySize());
        
#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
        pointerArraySizeBytes += 16;
#endif
        MemorySentinel::setAllocationQuota(pointerArraySizeBytes);
        sentinel.setArmed(true);
        StoragePolicyView<int, 3> policy(data.data(), bufferGeo.getDimensionExtents());
        observePolicyAllocation(policy);
        sentinel.setArmed(false);
        REQUIRE(MemorySentinel::getRemainingAllocationQuota() == 0);
    }
}
