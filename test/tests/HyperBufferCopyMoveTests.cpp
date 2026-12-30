//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include "HyperBuffer.hpp"
#include "MemorySentinel.hpp"

#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
#define MSVC_DEBUG 1
#else
#define MSVC_DEBUG 0
#endif

using namespace slb;

template<typename U>
void verifyBuffer(const U& b)
{
    REQUIRE (b.size(0) == 3);
    REQUIRE (b.size(1) == 2);
    REQUIRE (b.size(2) == 8);
    REQUIRE (b[1][0][5] == 333);
    REQUIRE (b[2][1][3] == -666);
}

static_assert(std::is_copy_constructible<HyperBuffer<int, 3>>::value, "should be Copy-Constructible");
static_assert(std::is_copy_assignable<HyperBuffer<int, 3>>::value, "should be Copy-Assignable");
static_assert(std::is_nothrow_move_constructible<HyperBuffer<int, 3>>::value, "should be noexcept Move-Constructible");
static_assert(std::is_nothrow_move_assignable<HyperBuffer<int, 3>>::value, "should be noexcept Move-Assignable");

static_assert(std::is_copy_constructible<HyperBufferView<int, 3>>::value, "should be Copy-Constructible");
static_assert(std::is_copy_assignable<HyperBufferView<int, 3>>::value, "should be Copy-Assignable");
static_assert(std::is_nothrow_move_constructible<HyperBufferView<int, 3>>::value, "should be noexcept Move-Constructible");
static_assert(std::is_nothrow_move_assignable<HyperBufferView<int, 3>>::value, "should be noexcept Move-Assignable");

static_assert(std::is_copy_constructible<HyperBufferViewExtPointers<int, 3>>::value, "should be Copy-Constructible");
static_assert(std::is_copy_assignable<HyperBufferViewExtPointers<int, 3>>::value, "should be Copy-Assignable");
static_assert(std::is_nothrow_move_constructible<HyperBufferViewExtPointers<int, 3>>::value, "should be noexcept Move-Constructible");
static_assert(std::is_nothrow_move_assignable<HyperBufferViewExtPointers<int, 3>>::value, "should be noexcept Move-Assignable");

TEMPLATE_TEST_CASE_SIG("Copy/Move a HyperBuffer with internal allocation", "",
                       ((int Alignment), Alignment), 0, 64)
{
    constexpr int N = 3;
    using Buffer = HyperBuffer<int, N, StoragePolicyOwning<int, N, Alignment>>;
    constexpr auto intElementBytes = static_cast<int>(sizeof(int));
    constexpr int elementsPerAlignment = Alignment > intElementBytes ? Alignment / intElementBytes : 1;
    constexpr int rowStride = ((8 - 1) / elementsPerAlignment + 1) * elementsPerAlignment;
    std::array<int, N> dims {3, 2, 8};
    Buffer buffer(dims);
    buffer[1][0][5] = 333;
    buffer[2][1][3] = -666;

    // Copy initialization
    Buffer bufferCopy = buffer;
    verifyBuffer(bufferCopy);
    verifyBuffer(buffer); // original remains untouched
    REQUIRE(bufferCopy.data() != buffer.data());
    REQUIRE(bufferCopy[0][0] != buffer[0][0]);
    
    // Copy Ctor
    Buffer bufferCopyCtor(buffer);
    verifyBuffer(bufferCopyCtor);
    verifyBuffer(buffer); // original remains untouched
    
    // verify no memory is allocated during copy to buffer with same size
    Buffer bufferCopySameSize(dims);
    auto* const pointerTable = bufferCopySameSize.data();
    int* const data = bufferCopySameSize[0][0];
    {
        ScopedMemorySentinel sentinel;
        bufferCopySameSize = buffer;
    }
    verifyBuffer(bufferCopySameSize);
    verifyBuffer(buffer);
    REQUIRE(bufferCopySameSize.data() == pointerTable);
    REQUIRE(bufferCopySameSize[0][0] == data);
    REQUIRE(bufferCopySameSize[0][0] != buffer[0][0]);
    REQUIRE(bufferCopySameSize[0][1] == data + rowStride);
    REQUIRE(bufferCopySameSize[2][1] == data + 5 * rowStride);
    bufferCopySameSize[1][0][5] = 7;
    REQUIRE(buffer[1][0][5] == 333);
    
    // this will work, but will allocate memory
    std::array<int, 3> dimsSmaller {2, 2, 6};
    Buffer bufferCopySmallerSize(dimsSmaller);
    bufferCopySmallerSize = buffer;
    verifyBuffer(bufferCopySmallerSize);
    verifyBuffer(buffer); // original remains untouched
    
    // Move assignment operator
    {
        Buffer bufferMovedFrom = buffer; // working copy
        auto* const movedPointerTable = bufferMovedFrom.data();
        int* const movedData = bufferMovedFrom[0][0];
        Buffer bufferMovedTo(1, 1, 1);
#if MSVC_DEBUG == 0
        auto& sentinel = MemorySentinel::getInstance();
        const bool wasArmed = MemorySentinel::isArmed();
        const int previousQuota = MemorySentinel::getRemainingAllocationQuota();
        const bool previousDeallocationPermission = MemorySentinel::getAllowDeallocations();
        MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::SILENT);
        MemorySentinel::setAllocationQuota(0);
        MemorySentinel::setAllowDeallocations(true);
        sentinel.clearTransgressions();
        MemorySentinel::setArmed(true);
#endif

        bufferMovedTo = std::move(bufferMovedFrom);

#if MSVC_DEBUG == 0
        MemorySentinel::setArmed(false);
        const bool allocated = sentinel.getAndClearTransgressionsOccured();
        MemorySentinel::setAllowDeallocations(previousDeallocationPermission);
        MemorySentinel::setAllocationQuota(previousQuota);
        MemorySentinel::setArmed(wasArmed);
        REQUIRE_FALSE(allocated);
#endif
        
        verifyBuffer(bufferMovedTo);
        REQUIRE(bufferMovedTo.data() == movedPointerTable);
        REQUIRE(bufferMovedTo[0][0] == movedData);
        REQUIRE(bufferMovedTo[0][1] == movedData + rowStride);
        REQUIRE(bufferMovedTo[2][1] == movedData + 5 * rowStride);
    }
    
    // Move Ctor
    {
        Buffer bufferMovedFrom = buffer; // working copy
        auto* const movedPointerTable = bufferMovedFrom.data();
        int* const movedData = bufferMovedFrom[0][0];
        
#if MSVC_DEBUG == 0
        // Can't use Scoped Sentinel, since we need to do declaration and move on same line.
        auto& sentinel = MemorySentinel::getInstance();
        const auto previousBehaviour = MemorySentinel::getTransgressionBehaviour();
        MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::SILENT);
        sentinel.clearTransgressions();
        MemorySentinel::setArmed(true);
#endif
        
        Buffer bufferMovedCtor(std::move(bufferMovedFrom));
        
#if MSVC_DEBUG == 0
        MemorySentinel::setArmed(false);
        const bool allocated = sentinel.getAndClearTransgressionsOccured();
        MemorySentinel::setTransgressionBehaviour(previousBehaviour);
        REQUIRE_FALSE(allocated);
#endif

        verifyBuffer(bufferMovedCtor);
        REQUIRE(bufferMovedCtor.data() == movedPointerTable);
        REQUIRE(bufferMovedCtor[0][0] == movedData);
        REQUIRE(bufferMovedCtor[0][1] == movedData + rowStride);
        REQUIRE(bufferMovedCtor[2][1] == movedData + 5 * rowStride);
    }
}

TEMPLATE_TEST_CASE_SIG("Copy/Move a HyperBuffer with external, flat allocation", "",
                       ((int Alignment), Alignment), 0, 64)
{
    constexpr int N = 3;
    using View = HyperBuffer<int, N, StoragePolicyView<int, N, Alignment>>;
    constexpr int intElementBytes = static_cast<int>(sizeof(int));
    constexpr int elementsPerAlignment = Alignment > intElementBytes ? Alignment / intElementBytes : 1;
    constexpr int rowStride = ((8 - 1) / elementsPerAlignment + 1) * elementsPerAlignment;
    constexpr int storageAlignment = Alignment == 0 ? static_cast<int>(alignof(int)) : Alignment;
    alignas(storageAlignment) int preAllocData[3*2*rowStride] {0};
    alignas(storageAlignment) int otherData[3*2*rowStride] {0};
    std::array<int, 3> dims {3, 2, 8};
    View buffer(preAllocData, dims);
    buffer[1][0][5] = 333;
    buffer[2][1][3] = -666;

    // Copy initialization
    View bufferCopy = buffer;
    verifyBuffer(bufferCopy);
    verifyBuffer(buffer); // original remains untouched
    REQUIRE(bufferCopy.data() != buffer.data());
    REQUIRE(&bufferCopy[0][0][0] == &buffer[0][0][0]);   // the copy points to the same data
    REQUIRE(bufferCopy[0][1] == buffer[0][1]);
    REQUIRE(bufferCopy[2][0] == buffer[2][0]);

    // Copy assignment - verify no memory is allocated
    View bufferCopySameSize(otherData, dims);
    auto* const pointerTable = bufferCopySameSize.data();
    {
        ScopedMemorySentinel sentinel;
        bufferCopySameSize = buffer;
    }
    verifyBuffer(bufferCopySameSize);
    verifyBuffer(buffer); // original remains untouched
    REQUIRE(bufferCopySameSize.data() == pointerTable);
    REQUIRE(bufferCopySameSize.data() != buffer.data());
    REQUIRE(bufferCopySameSize[0][0] == preAllocData);
    REQUIRE(bufferCopySameSize[0][1] == preAllocData + rowStride);
    REQUIRE(bufferCopySameSize[2][1] == preAllocData + 5 * rowStride);
    bufferCopySameSize[1][0][5] = 7;
    REQUIRE(buffer[1][0][5] == 7);
    REQUIRE(otherData[2 * rowStride + 5] == 0);
    bufferCopySameSize[1][0][5] = 333;

    // Move assignment operator
    {
        View bufferMovedFrom = buffer; // working copy
        auto* const movedPointerTable = bufferMovedFrom.data();
        View bufferMovedTo(otherData, 1, 1, 1);
#if MSVC_DEBUG == 0
        auto& sentinel = MemorySentinel::getInstance();
        const bool wasArmed = MemorySentinel::isArmed();
        const int previousQuota = MemorySentinel::getRemainingAllocationQuota();
        const bool previousDeallocationPermission = MemorySentinel::getAllowDeallocations();
        MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::SILENT);
        MemorySentinel::setAllocationQuota(0);
        MemorySentinel::setAllowDeallocations(true);
        sentinel.clearTransgressions();
        MemorySentinel::setArmed(true);
#endif

        bufferMovedTo = std::move(bufferMovedFrom);

#if MSVC_DEBUG == 0
        MemorySentinel::setArmed(false);
        const bool allocated = sentinel.getAndClearTransgressionsOccured();
        MemorySentinel::setAllowDeallocations(previousDeallocationPermission);
        MemorySentinel::setAllocationQuota(previousQuota);
        MemorySentinel::setArmed(wasArmed);
        REQUIRE_FALSE(allocated);
#endif
        verifyBuffer(bufferMovedTo);
        REQUIRE(bufferMovedTo.data() == movedPointerTable);
        //REQUIRE bufferMovedFrom.data() == nullptr -- this cannot be relied upon
        REQUIRE(&bufferMovedTo[0][0][0] == &buffer[0][0][0]); // moved points to the same data
        REQUIRE(bufferMovedTo[0][1] == buffer[0][1]);
        REQUIRE(bufferMovedTo[2][0] == buffer[2][0]);
        REQUIRE(bufferMovedTo[2][1] == preAllocData + 5 * rowStride);
        bufferMovedTo[2][1][3] = 7;
        REQUIRE(preAllocData[5 * rowStride + 3] == 7);
        REQUIRE(otherData[0] == 0);
        bufferMovedTo[2][1][3] = -666;
    }

    // Move Ctor
    {
        View bufferMovedFrom = buffer; // working copy
        auto* const movedPointerTable = bufferMovedFrom.data();
        
#if MSVC_DEBUG == 0
        // Can't use Scoped Sentinel, since we need to do declaration and move on same line.
        auto& sentinel = MemorySentinel::getInstance();
        const auto previousBehaviour = MemorySentinel::getTransgressionBehaviour();
        MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::SILENT);
        sentinel.clearTransgressions();
        MemorySentinel::setArmed(true);
#endif
        
        View bufferMovedCtor(std::move(bufferMovedFrom));

#if MSVC_DEBUG == 0
        MemorySentinel::setArmed(false);
        const bool allocated = sentinel.getAndClearTransgressionsOccured();
        MemorySentinel::setTransgressionBehaviour(previousBehaviour);
        REQUIRE_FALSE(allocated);
#endif

        verifyBuffer(bufferMovedCtor);
        REQUIRE(bufferMovedCtor.data() == movedPointerTable);
        // REQUIRE bufferMovedFrom.data() == nullptr -- this cannot be relied upon
        REQUIRE(&bufferMovedCtor[0][0][0] == &buffer[0][0][0]); // moved points to the same data
        REQUIRE(bufferMovedCtor[0][1] == buffer[0][1]);
        REQUIRE(bufferMovedCtor[2][0] == buffer[2][0]);
        REQUIRE(bufferMovedCtor[2][1] == preAllocData + 5 * rowStride);
        bufferMovedCtor[2][1][3] = 7;
        REQUIRE(preAllocData[5 * rowStride + 3] == 7);
    }
}

TEST_CASE("Copy/Move a HyperBuffer with external, multi-dimensional allocation")
{
    constexpr int N = 3;
    std::array<int, 3> dims {3, 2, 8};
    int preAllocData1[8] {0};
    int preAllocData2[8] {0};
    int* dim1_0[] { preAllocData1, preAllocData2 };
    int* dim1_1[] { preAllocData1, preAllocData2 };
    int* dim1_2[] { preAllocData1, preAllocData2 };
    int** preallocData[] { dim1_0, dim1_1, dim1_2 };

    // Construction does not allocate memory
    {
        ScopedMemorySentinel sentinel;
        HyperBufferViewExtPointers<int, N> buffer(preallocData, dims);
    }
    HyperBufferViewExtPointers<int, N> buffer(preallocData, dims);
    buffer[1][0][5] = 333;
    buffer[2][1][3] = -666;

    // Copy assignment operator
    {
        ScopedMemorySentinel sentinel;
        HyperBufferViewExtPointers<int, N> bufferCopy = buffer;
        SLB_UNUSED(bufferCopy);
    }
    HyperBufferViewExtPointers<int, N> bufferCopy = buffer;
    verifyBuffer(bufferCopy);
    verifyBuffer(buffer); // original remains untouched
    REQUIRE(bufferCopy[0] == buffer[0]); // copy points to the same data
    REQUIRE(bufferCopy[0][1] == buffer[0][1]);
    REQUIRE(bufferCopy[2][0] == buffer[2][0]);

    // Copy assignment - verify no memory is allocated
    {
        HyperBufferViewExtPointers<int, N> bufferCopyCtor(nullptr, 3, 2, 8);
        {
            ScopedMemorySentinel sentinel;
            bufferCopyCtor = buffer;
        }
        verifyBuffer(bufferCopyCtor);
        verifyBuffer(buffer); // original remains untouched
        REQUIRE(bufferCopy[0] == buffer[0]); // copy points to the same data
        REQUIRE(bufferCopy[0][1] == buffer[0][1]);
        REQUIRE(bufferCopy[2][0] == buffer[2][0]);
    }

    // Move construction
    {
        HyperBufferViewExtPointers<int, N> bufferMovedFrom = buffer; // working copy
        HyperBufferViewExtPointers<int, N> bufferMovedTo = std::move(bufferMovedFrom);
        verifyBuffer(bufferMovedTo);
        //REQUIRE bufferMovedFrom.data() != nullptr -- original remains untouched -- NOTE: this cannot be relied upon
        REQUIRE(bufferMovedTo[0] == buffer[0]); // moved points to the same data
        REQUIRE(bufferMovedTo[0][1] == buffer[0][1]);
        REQUIRE(bufferMovedTo[2][0] == buffer[2][0]);
    }

    // verify no memory is allocated during move assignment
    {
        HyperBufferViewExtPointers<int, N> bufferMovedFrom = buffer; // working copy
        HyperBufferViewExtPointers<int, N> bufferMovedToPreAlloc(nullptr, dims);
        {
            ScopedMemorySentinel sentinel;
            bufferMovedToPreAlloc = std::move(bufferMovedFrom);
        }
        verifyBuffer(bufferMovedToPreAlloc);
        //REQUIRE bufferMovedFrom.data() != nullptr -- original remains untouched -- NOTE: this cannot be relied upon
    }

    // Move Ctor
    {
        HyperBufferViewExtPointers<int, N> bufferMovedFrom = buffer;
        HyperBufferViewExtPointers<int, N> bufferMovedToCtor(std::move(bufferMovedFrom));
        verifyBuffer(bufferMovedToCtor);
        //REQUIRE bufferMovedFrom.data() != nullptr -- original remains untouched -- NOTE: this cannot be relied upon
        REQUIRE(bufferMovedToCtor[0] == buffer[0]); // moved points to the same data
        REQUIRE(bufferMovedToCtor[0][1] == buffer[0][1]);
        REQUIRE(bufferMovedToCtor[2][0] == buffer[2][0]);
    }

    // verify no memory is allocated during move construction
    {
        HyperBufferViewExtPointers<int, N> bufferMovedFrom = buffer; // working copy
        {
            ScopedMemorySentinel sentinel;
            HyperBufferViewExtPointers<int, N> bufferMovedCtor(std::move(bufferMovedFrom));
            SLB_UNUSED(bufferMovedCtor);
        }
        //REQUIRE bufferMovedFrom.data() != nullptr -- original remains untouched -- NOTE: this cannot be relied upon
    }
}

TEST_CASE("Copies of owning/view buffers do not alias the source's internal memory")
{
    SECTION("Owning: copy ctor") {
        auto source = std::make_unique<HyperBuffer<int, 3>>(3, 2, 8);
        (*source)[1][0][5] = 333;
        HyperBuffer<int, 3> copy(*source);
        REQUIRE(&copy[1][0][5] != &(*source)[1][0][5]);
        copy[1][0][5] = 1;
        REQUIRE((*source)[1][0][5] == 333);
        source.reset();                    // copy must survive (run with -DASAN=ON)
        REQUIRE(copy[1][0][5] == 1);
        copy[2][1][7] = 5;                 // walks the pointer table
        REQUIRE(copy[2][1][7] == 5);
    }
    SECTION("Owning: copy assignment, same size") {
        auto source = std::make_unique<HyperBuffer<int, 3>>(3, 2, 8);
        (*source)[1][0][5] = 333;
        HyperBuffer<int, 3> copy(3, 2, 8);
        copy = *source;
        REQUIRE(&copy[1][0][5] != &(*source)[1][0][5]);
        source.reset();
        REQUIRE(copy[1][0][5] == 333);
    }
    SECTION("View: copy keeps data but owns its own pointer table") {
        int data[3*2*8] {0};
        auto source = std::make_unique<HyperBufferView<int, 3>>(data, 3, 2, 8);
        HyperBufferView<int, 3> copy(*source);
        REQUIRE(copy.data() != source->data());  // different pointer table
        REQUIRE(&copy[1][0][5] == &(*source)[1][0][5]);  // same data
        source.reset();
        copy[1][0][5] = 7;
        REQUIRE(data[1*2*8 + 5] == 7);
    }
}
