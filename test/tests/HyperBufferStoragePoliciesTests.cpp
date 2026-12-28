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
