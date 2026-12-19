//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include <vector>
#include <random>
#include <numeric>

#include "HyperBuffer.hpp"
#include "MemorySentinel.hpp"

// classic preprocessor hack to stringify -- double expansion is required
// https://gcc.gnu.org/onlinedocs/gcc-4.8.5/cpp/Stringification.html
#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

// Helper to allocate 3D data on stack
#define BUILD_NC_ON_STACK_3_3_8(VARNAME) \
std::vector<int> dataDim0_0 = TestCommon::createRandomVectorInt(8, 333); \
std::vector<int> dataDim0_1 = TestCommon::createRandomVectorInt(8, 666); \
std::vector<int> dataDim0_2 = TestCommon::createRandomVectorInt(8, 999); \
std::vector<int> dataDim1_0 = TestCommon::createRandomVectorInt(8, 1333); \
std::vector<int> dataDim1_1 = TestCommon::createRandomVectorInt(8, 1666); \
std::vector<int> dataDim1_2 = TestCommon::createRandomVectorInt(8, 1999); \
std::vector<int> dataDim2_0 = TestCommon::createRandomVectorInt(8, 2333); \
std::vector<int> dataDim2_1 = TestCommon::createRandomVectorInt(8, 2666); \
std::vector<int> dataDim2_2 = TestCommon::createRandomVectorInt(8, 2999); \
int* pointerDim1_0[] = { dataDim0_0.data(), dataDim0_1.data(), dataDim0_2.data() }; \
int* pointerDim1_1[] = { dataDim1_0.data(), dataDim1_1.data(), dataDim1_2.data() }; \
int* pointerDim1_2[] = { dataDim2_0.data(), dataDim2_1.data(), dataDim2_2.data() }; \
int** VARNAME[] = { pointerDim1_0, pointerDim1_1, pointerDim1_2 }

using namespace slb;

template<typename Buffer>
static void observeBufferAllocation(Buffer& buffer)
{
    TestCommon::observeAllocation(buffer.data());
    TestCommon::observeAllocation(buffer[0][0]);
}

// helper lambda
static auto fillWith3DSequence = [](auto& buffer)
{
    int i = 0;
    for (int k=0; k < buffer.size(0); ++k) {
        for (int l=0; l < buffer.size(1); ++l) {
            for (int m=0; m < buffer.size(2); ++m) {
                buffer[k][l][m] = i++;
            }
        }
    }
};

TEST_CASE("HyperBuffer Tests - Construction and Data Access")
{
    // test read & write
    auto verify1D = [](auto& buffer)
    {
        REQUIRE(buffer.sizes() == std::array<int, 1>{4});
        REQUIRE(buffer.size(0) == 4);
        buffer[0] = 0;
        buffer[1] = -1;
        buffer[2] = -2;
        buffer[3] = -3;
        REQUIRE(buffer.data() != nullptr);
        int* rawData = buffer.data();
        REQUIRE(rawData[0] == 0);
        REQUIRE(rawData[1] == -1);
        REQUIRE(rawData[2] == -2);
        REQUIRE(rawData[3] == -3);
        
        rawData[1] = -99;
        REQUIRE(rawData[1] == -99);

        REQUIRE(buffer.at(1) == -99);
        buffer.at(2) = -2;
        REQUIRE(buffer[2] == -2);
        
        { // Verify all access operations do not allocate memory
            ScopedMemorySentinel sentinel;
            buffer[2] = -2;
            buffer.at(3) = -888;
            int d0 = buffer.size(0); SLB_UNUSED(d0);
            const int* dims = buffer.sizes().data(); SLB_UNUSED(dims);
            auto dimsArray = buffer.sizes(); SLB_UNUSED(dimsArray);
            int* raw = buffer.data(); SLB_UNUSED(raw);
            const auto& constBuffer = buffer;
            const int* rawConst = constBuffer.data(); SLB_UNUSED(rawConst);
        }
        // const operator[]
        const auto& constBuffer = buffer;
        REQUIRE(constBuffer[1] == -99);
    };
    auto verify2D = [](auto& buffer)
    {
        REQUIRE(buffer.sizes() == std::array<int, 2>{2, 4});
        REQUIRE(buffer.size(1) == 4);
        buffer[0][0] = 0;
        buffer[0][1] = -1;
        buffer[0][2] = -2;
        buffer[0][3] = -3;
        buffer[1][0] = -10;
        buffer[1][1] = -11;
        buffer[1][2] = -22;
        buffer[1][3] = -33;
        REQUIRE(buffer.data() != nullptr);
        int** rawData = buffer.data();
        REQUIRE(rawData[0][0] == 0);
        REQUIRE(rawData[0][1] == -1);
        REQUIRE(rawData[0][2] == -2);
        REQUIRE(rawData[0][3] == -3);
        REQUIRE(rawData[1][0] == -10);
        REQUIRE(rawData[1][1] == -11);
        REQUIRE(rawData[1][2] == -22);
        REQUIRE(rawData[1][3] == -33);
        
        REQUIRE(buffer.at(1, 3) == -33);
        buffer.at(1, 2) = -2;
        REQUIRE(buffer[1][2] == -2);
        
        { // Verify all access operations do not allocate memory
            ScopedMemorySentinel sentinel;
            buffer[0][2] = -2;
            int d0 = buffer.size(0); SLB_UNUSED(d0);
            const int* dims = buffer.sizes().data(); SLB_UNUSED(dims);
            auto dimsArray = buffer.sizes(); SLB_UNUSED(dimsArray);
            int** raw = buffer.data(); SLB_UNUSED(raw);
        }
    };
    auto verify3D = [](auto& buffer)
    {
        REQUIRE(buffer.sizes() == std::array<int, 3>{3, 3, 8});
        buffer[0][1][0] = -1;
        buffer[0][2][0] = -2;
        buffer[1][0][6] = -10;
        buffer[1][1][6] = -11;
        buffer[1][2][6] = -22;
        buffer[2][2][6] = -33;
        REQUIRE(buffer.data() != nullptr);
        int*** rawData = buffer.data();
        REQUIRE(rawData[0][1][0] == -1);
        REQUIRE(rawData[0][2][0] == -2);
        REQUIRE(rawData[1][0][6] == -10);
        REQUIRE(rawData[1][1][6] == -11);
        REQUIRE(rawData[1][2][6] == -22);
        REQUIRE(rawData[2][2][6] == -33);
        
        REQUIRE(buffer.at(2, 2, 6) == -33);
        buffer.at(1, 2, 6) = 666;
        REQUIRE(buffer[1][2][6] == 666);
        { // Verify all access operations do not allocate memory
            ScopedMemorySentinel sentinel;
            buffer[0][2][0] = -2;
            int d0 = buffer.size(0); SLB_UNUSED(d0);
            const int* dimsPtr = buffer.sizes().data(); SLB_UNUSED(dimsPtr);
            auto dimsArray = buffer.sizes(); SLB_UNUSED(dimsArray);
            int*** raw = buffer.data();     SLB_UNUSED(raw);
            const auto& constBuffer = buffer;
            const int* const* const* rawConst = constBuffer.data(); SLB_UNUSED(rawConst);
        }
    };
    
    SECTION("Owning") {
        HyperBuffer<int, 1> buffer1D(4);
        verify1D(buffer1D);
        
        HyperBuffer<int, 2> buffer2D(2, 4);
        verify2D(buffer2D);
        
        HyperBuffer<int, 3> buffer3D(3, 3, 8);
        verify3D(buffer3D);

        // Constructor via std::array
        std::array<int, 3> dims {3, 3, 8};
        HyperBuffer<int, 3> bufferFromStdArray(dims);
        verify3D(bufferFromStdArray);
    }
    
    SECTION("External Memory Allocation (View)") {
        int preAllocData1D[4] {0};
        HyperBufferView<int, 1> buffer1D(preAllocData1D, 4);
        verify1D(buffer1D);

        int preAllocData2D[2*4] {0};
        HyperBufferView<int, 2> buffer2D(preAllocData2D, 2, 4);
        verify2D(buffer2D);

        std::vector<int> preAllocData3D(3*3*8, 0);
        HyperBufferView<int, 3> buffer3D(preAllocData3D.data(), 3, 3, 8);
        verify3D(buffer3D);

        // Constructor via std::array
        std::array<int, 3> dims {3, 3, 8};
        HyperBufferView<int, 3> bufferFromStdArray(preAllocData3D.data(), dims);
        verify3D(bufferFromStdArray);
    }

    SECTION("External Memory Allocation (Non-Contiguous)") {
        std::vector<int> oneD = TestCommon::createRandomVectorInt(4, 123);
        HyperBufferViewNC<int, 1> buffer1D(oneD.data(), oneD.size());
        verify1D(buffer1D);

        std::vector<int> xdataDim0_0 = TestCommon::createRandomVectorInt(4, 333);
        std::vector<int> xdataDim0_1 = TestCommon::createRandomVectorInt(4, 666);
        int* xdataDim1_0[] = { xdataDim0_0.data(), xdataDim0_1.data() };
        HyperBufferViewNC<int, 2> buffer2D(xdataDim1_0, 2, 4);
        verify2D(buffer2D);

        BUILD_NC_ON_STACK_3_3_8(nonContiguousData);
        HyperBufferViewNC<int, 3> buffer3D(nonContiguousData, 3, 3, 8);
        verify3D(buffer3D);

        // Constructor via std::array
        std::array<int, 3> dims  {3, 3, 8};
        HyperBufferViewNC<int, 3> bufferFromStdArray(nonContiguousData, dims);
        verify3D(bufferFromStdArray);
        
        { // Verify .at() operations do not allocate memory for HyperBufferViewNC
            ScopedMemorySentinel sentinel;
            buffer2D.at(1, 2) = -1;
            int a = buffer2D.at(1, 2); SLB_UNUSED(a);
            auto aa = buffer2D.subView(1); SLB_UNUSED(aa);
            buffer3D.at(1, 2, 0) = -888;
            int b = buffer3D.at(1, 2, 0); SLB_UNUSED(b);
            auto bb = buffer3D.subView(1, 2); SLB_UNUSED(bb);
        }
    }
}

TEST_CASE("HyperBuffer ctor: different dimension variants")
{
    SECTION("owning") {
        HyperBuffer<int, 2> hostClass(3, 5); // calls int ctor
        REQUIRE(hostClass.sizes() == std::array<int, 2>({3, 5}));
        std::array<int, 2> dimArray = {3, 5};
        HyperBuffer<int, 2> hostClass2(dimArray); // calls array ctor
        REQUIRE(hostClass2.sizes() == std::array<int, 2>({3, 5}));
        std::vector<int> dimVector = {3, 5};
        HyperBuffer<int, 2> hostClass3(dimVector); // calls int* ctor
        REQUIRE(hostClass3.sizes() == std::array<int, 2>({3, 5}));
  
        REQUIRE_THROWS(HyperBuffer<int, 2>(std::vector<int>{})); // empty
        REQUIRE_THROWS(HyperBuffer<int, 2>(std::vector<int>{4})); // missing one dimension
        REQUIRE_THROWS(HyperBuffer<int, 2>(std::vector<int>{2, 3, 64})); // one dimension too many

        REQUIRE_THROWS(HyperBuffer<int, 1>(0));
        REQUIRE_THROWS(HyperBuffer<int, 2>(0, 0));
        REQUIRE_THROWS(HyperBuffer<int, 2>(1, -20));
    }
    
    SECTION("flat view") {
        int data [32];
        HyperBufferView<int, 2> hostClass(data, 3, 5); // calls int ctor
        REQUIRE(hostClass.sizes() == std::array<int, 2>({3, 5}));
        std::array<int, 2> dimArray = {3, 5};
        HyperBufferView<int, 2> hostClass2(data, dimArray); // calls array ctor
        REQUIRE(hostClass2.sizes() == std::array<int, 2>({3, 5}));
        std::vector<int> dimVector = {3, 5};
        HyperBufferView<int, 2> hostClass3(data, dimVector); // calls int* ctor
        REQUIRE(hostClass3.sizes() == std::array<int, 2>({3, 5}));
        
        REQUIRE_THROWS(HyperBufferView<int, 2>(data, std::vector<int>{})); // empty
        REQUIRE_THROWS(HyperBufferView<int, 2>(data, std::vector<int>{4})); // missing one dimension
        REQUIRE_THROWS(HyperBufferView<int, 2>(data, std::vector<int>{2, 3, 64})); // one dimension too many

        REQUIRE_THROWS(HyperBufferView<int, 1>(data, 0));
        REQUIRE_THROWS(HyperBufferView<int, 2>(data, 0, 0));
        REQUIRE_THROWS(HyperBufferView<int, 2>(data, 1, -20));
        
        // Build a View from an owning Buffer
        HyperBuffer<int, 2> owner(3, 5);
        HyperBufferView<int, 2> nonOwner(owner);
        REQUIRE(owner.sizes() == nonOwner.sizes());
        REQUIRE(*owner.data() == *nonOwner.data());
        REQUIRE(&owner[1][3] == &nonOwner[1][3]);
    }
    
    SECTION("non-contiguous view") {
        int* data [32];
        HyperBufferViewNC<int, 2> hostClass(data, 3, 5); // calls int ctor
        REQUIRE(hostClass.sizes() == std::array<int, 2>({3, 5}));
        std::array<int, 2> dimArray = {3, 5};
        HyperBufferViewNC<int, 2> hostClass2(data, dimArray); // calls array ctor
        REQUIRE(hostClass2.sizes() == std::array<int, 2>({3, 5}));
        std::vector<int> dimVector = {3, 5};
        HyperBufferViewNC<int, 2> hostClass3(data, dimVector); // calls int* ctor
        REQUIRE(hostClass3.sizes() == std::array<int, 2>({3, 5}));
        
        REQUIRE_THROWS(HyperBufferViewNC<int, 2>(data, std::vector<int>{})); // empty
        REQUIRE_THROWS(HyperBufferViewNC<int, 2>(data, std::vector<int>{4})); // missing one dimension
        REQUIRE_THROWS(HyperBufferViewNC<int, 2>(data, std::vector<int>{2, 3, 64})); // one dimension too many

        REQUIRE_THROWS(HyperBufferViewNC<int, 1>(nullptr, 0));
        REQUIRE_THROWS(HyperBufferViewNC<int, 2>(data, 0, 0));
        REQUIRE_THROWS(HyperBufferViewNC<int, 2>(data, 1, -20));
    }
}

TEST_CASE("HyperBuffer use non-primitive data types")
{
    struct UserType
    {
        int index;
        std::string tag;
        std::vector<float> data;
    };
    
    HyperBuffer<UserType, 3> userTypeCube(3, 2, 6);
    
    userTypeCube.at(0, 0, 1) = { 99, "myTag", {1.2f, 2.3f, 3.3f}};
    UserType myTypeElement =  userTypeCube[0][0][1];
    
    REQUIRE(myTypeElement.index == 99);
    REQUIRE(myTypeElement.tag == "myTag");
    REQUIRE(myTypeElement.data == std::vector<float>{1.2f, 2.3f, 3.3f});
}

TEST_CASE("HyperBuffer function-local trivial type (strict aliasing of pointer table)")
{
    struct LocalStruct { int i; };

    HyperBuffer<LocalStruct, 3> cube(3, 2, 6);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            for (int k = 0; k < 6; ++k)
                cube.at(i, j, k).i = 100*i + 10*j + k;

    REQUIRE(cube.at(0, 0, 1).i == 1);
    REQUIRE(cube.at(2, 1, 5).i == 215);
    REQUIRE(cube[1][1][3].i == 113);
}

TEST_CASE("HyperBuffer const correctness")
{
    auto verify = [](auto& buffer)
    {
        // create a const accessor
        const auto& constBuffer = buffer;
        
        // verify data read access
        REQUIRE(buffer.at(0, 0, 7) == 7);
        REQUIRE(constBuffer.at(0, 0, 7) == 7);

        // static checks: verify we can assign to a const, but not to a non-const
        static_assert(std::is_assignable<const int*&,        decltype(constBuffer.subView(0, 1).data())>::value, "Can assign to a const pointer");
        static_assert(!std::is_assignable<int*&,             decltype(constBuffer.subView(0, 1).data())>::value, "Cannot assign to a non-const pointer");
        static_assert(std::is_assignable<const int* const*&, decltype(constBuffer.subView(2).data())>::value, "Can assign to a const");
        static_assert(!std::is_assignable<int**&,            decltype(constBuffer.subView(2).data())>::value, "Cannot assign to a non-const pointer");
        static_assert(std::is_assignable<const int*&,        decltype(constBuffer[0][0])>::value, "Can assign to a const pointer");
        static_assert(!std::is_assignable<int*&,             decltype(constBuffer[0][0])>::value, "Cannot assign to a non-const pointer");
        static_assert(std::is_assignable<const int* const*&, decltype(constBuffer[0])>::value, "Can assign to a const pointer");
        static_assert(!std::is_assignable<int**&,            decltype(constBuffer[0])>::value, "Cannot assign to a non-const");
        static_assert(!std::is_assignable<int* const*&,      decltype(constBuffer[0])>::value, "Cannot assign to a non-const");
        static_assert(!std::is_assignable<const int**&,      decltype(constBuffer[0])>::value, "Cannot assign to a non-const");

        static_assert(std::is_assignable<const int* const* const*&, decltype(constBuffer.data())>::value, "Can assign to a const pointer");
        static_assert(!std::is_assignable<const int* const**&,      decltype(constBuffer.data())>::value, "Cannot assign to a non-const pointer");
        static_assert(!std::is_assignable<const int** const*&,      decltype(constBuffer.data())>::value, "Cannot assign to a non-const pointer");
        static_assert(!std::is_assignable<int* const* const*&,      decltype(constBuffer.data())>::value, "Cannot assign to a non-const pointer");
        static_assert(!std::is_assignable<int***&,                  decltype(constBuffer.data())>::value, "Cannot assign to a non-const pointer");

        static_assert(!std::is_trivially_assignable<decltype(constBuffer.at(0, 0, 7)), int>::value, "Cannot write to a const");
        static_assert(!std::is_trivially_assignable<decltype(constBuffer[0][0][7]), int>::value, "Cannot write to a const");
        static_assert(!std::is_trivially_assignable<decltype(constBuffer.data()[0][0][7]), int>::value, "Cannot write to a const");
        static_assert(!std::is_trivially_assignable<decltype(constBuffer.subView(0, 1).data()), int*>::value, "Cannot write to a const");
        static_assert(!std::is_trivially_assignable<decltype(constBuffer.subView(1).data()), int*>::value, "Cannot write to a const");
    };

    SECTION("owning") {
        HyperBuffer<int, 3> buffer(3, 3, 8);
        fillWith3DSequence(buffer);
        verify(buffer);
        
        // Explicitly test a 1D owning, because above verify function only checks HyperBufferView after being reduced to subBuffers
        const HyperBuffer<int, 1> constBuffer1D(4);
        int a = constBuffer1D.at(2); (SLB_UNUSED(a));
        static_assert(std::is_trivially_assignable<int&, decltype(constBuffer1D.at(1))>::value, "Can assign to a const");
        static_assert(!std::is_trivially_assignable<decltype(constBuffer1D.at(1)), int*>::value, "Cannot write to a const");
    }
    SECTION("flat view") {
        int dataRaw1 [3*3*8];
        HyperBufferView<int, 3> buffer(dataRaw1, 3, 3, 8);
        fillWith3DSequence(buffer);
        verify(buffer);
    }
    SECTION("non-contiguous view") {
        BUILD_NC_ON_STACK_3_3_8(nonContiguousData);
        HyperBufferViewNC<int, 3> buffer(nonContiguousData, 3, 3, 8);
        fillWith3DSequence(buffer);
        verify(buffer);
    }
}

TEST_CASE("HyperBuffer: sub-buffer construction & at() access")
{
    // assumes a {3, 3, 8} buffer
    auto verifyConst = [](const auto& buffer)
    {
        // N-1 Sub-buffer -> 2D
        int subBufferIndex = GENERATE(0, 2);
        
        auto subBuffer = buffer.subView(subBufferIndex);
        REQUIRE(subBuffer.sizes() == std::array<int, 2>{buffer.size(1), buffer.size(2)});
        int j = 0;
        for (int l=0; l < subBuffer.size(0); ++l) {
            for (int m=0; m < subBuffer.size(1); ++m) {
                REQUIRE(subBuffer[l][m] == buffer.size(1) * buffer.size(2) * subBufferIndex + j++);
            }
        }

        // N-2 Sub-buffer -> 1D
        int subBufferIndex2 = 1; // just test one value
        auto subBuffer2 = buffer.subView(subBufferIndex, subBufferIndex2);
        REQUIRE(subBuffer2.sizes() == std::array<int, 1>{buffer.size(2)});
        j = 0;
        for (int m=0; m < subBuffer2.size(0); ++m) {
            REQUIRE(subBuffer2[m] == buffer.size(1) * buffer.size(2) * subBufferIndex + buffer.size(2) * subBufferIndex2 + j++);
        }
    };
    
    // assumes a {3, 3, 8} buffer
    auto verify = [verifyConst](auto& buffer)
    {
        verifyConst(buffer);
        
        // Write Access to data via at()
        REQUIRE(buffer.at(0, 1, 5) == 13);
        buffer.at(0, 1, 5) = -13;
        REQUIRE(buffer.at(0, 1, 5) == -13);
        buffer.at(0, 1, 5) = 13; // restore original value
        
        int subBufferIndex = 2;
        int subBufferIndex2 = 1;
        auto subBuffer2 = buffer.subView(subBufferIndex, subBufferIndex2);
        int j = 0;
        for (int m=0; m < subBuffer2.size(0); ++m) {
            REQUIRE(subBuffer2[m] == buffer.size(1) * buffer.size(2) * subBufferIndex + buffer.size(2) * subBufferIndex2 + j++);
        }
    };
    
    SECTION("owning") {
        HyperBuffer<int, 3> buffer(3, 3, 8);
        fillWith3DSequence(buffer);
        // NOTE: A sub-buffer of HyperBuffer is a HyperBufferView pointing to the HyperBuffer's data!
        verify(buffer);
    }
    
    SECTION("view flat") {
        int dataRaw1 [3*3*8];
        HyperBufferView<int, 3> buffer(dataRaw1, 3, 3, 8);
        fillWith3DSequence(buffer);
        verify(buffer);
    }
    SECTION("non-contiguous view") {
        BUILD_NC_ON_STACK_3_3_8(nonContiguousData);
        HyperBufferViewNC<int, 3> buffer(nonContiguousData, 3, 3, 8);
        fillWith3DSequence(buffer);
        verify(buffer);
        
        { // Creating a sub-buffer also does not allocate memory
            ScopedMemorySentinel sentinel;
            auto subBuffer = buffer.subView(1);
            SLB_UNUSED(subBuffer);
        }
    }
}

TEST_CASE("HyperBuffer: at() is bounds-checked and does not allocate")
{
    auto verify = [](auto& buffer)
    {
        // all dimensions: {3, 3, 8}
        fillWith3DSequence(buffer);
        REQUIRE(buffer.at(2, 1, 7) == 2*24 + 1*8 + 7);
        
        REQUIRE_THROWS(buffer.at(3, 0, 0));
        REQUIRE_THROWS(buffer.at(0, 3, 0));
        REQUIRE_THROWS(buffer.at(0, 0, 8));
        REQUIRE_THROWS(buffer.at(-1, 0, 0));
        REQUIRE_THROWS(buffer.at(0, -1, 0));
        REQUIRE_THROWS(buffer.at(0, 0, -1));
        
        const auto& constBuffer = buffer;
        REQUIRE_THROWS(constBuffer.at(0, 0, 8));
        REQUIRE(constBuffer.at(1, 2, 3) == 24 + 16 + 3);
        
        { // successful and failing-free access path must not allocate
            ScopedMemorySentinel sentinel;
            buffer.at(1, 2, 3) = 5;
            int a = constBuffer.at(2, 2, 7); SLB_UNUSED(a);
        }
    };
    
    SECTION("owning") {
        HyperBuffer<int, 3> buffer(3, 3, 8);
        verify(buffer);
    }
    SECTION("view flat") {
        int data[3*3*8];
        HyperBufferView<int, 3> buffer(data, 3, 3, 8);
        verify(buffer);
    }
    SECTION("non-contiguous view") {
        BUILD_NC_ON_STACK_3_3_8(nonContiguousData);
        HyperBufferViewNC<int, 3> buffer(nonContiguousData, 3, 3, 8);
        verify(buffer);
    }
    SECTION("1D") {
        HyperBuffer<int, 1> buffer(4);
        REQUIRE_NOTHROW(buffer.at(3));
        REQUIRE_THROWS(buffer.at(4));
        REQUIRE_THROWS(buffer.at(-1));
    }
    SECTION("2D") {
        HyperBuffer<int, 2> buffer(2, 4);
        REQUIRE_NOTHROW(buffer.at(1, 3));
        REQUIRE_THROWS(buffer.at(2, 0));
        REQUIRE_THROWS(buffer.at(0, 4));
        REQUIRE_THROWS(buffer.at(0, -1));
    }
    SECTION("sub-view index") {
        HyperBuffer<int, 3> buffer(3, 3, 8);
        REQUIRE_THROWS(buffer.subView(-1));
        REQUIRE_THROWS(buffer.subView(3));
        REQUIRE_THROWS(buffer.size(-1));
        REQUIRE_THROWS(buffer.size(3));
    }
}

TEST_CASE("HyperBuffer: Sub-Buffer Assignmemt")
{
    HyperBuffer<int, 3> buffer(2, 2, 4);
    fillWith3DSequence(buffer);
           
    HyperBuffer<int, 1> bufferData(4);
    bufferData[0] = -1;
    bufferData[1] = -2;
    bufferData[2] = -3;
    bufferData[3] = -4;
    
    //TODO: Sub-Buffer assigment
    //buffer.at(0,0) = bufferData;
}

TEST_CASE("HyperBuffer: out of memory")
{
    // this test is mainly here to improve branch coverage by simulating an out-of-memory condition
    // NOTE: cannot do REQUIRE_THROWS_AS on a constructor
 
    SECTION("owning")
    {
        { // fails allocating data
            ScopedMemorySentinel scopedSentinel(100);
            REQUIRE_THROWS([&] {
                HyperBuffer<int, 3> buffer(3, 3, 8);
                observeBufferAllocation(buffer);
            }());
        }
        { // succeeds allocating data, fails at pointers
            ScopedMemorySentinel scopedSentinel(300);
            REQUIRE_THROWS([&] {
                HyperBuffer<int, 3> buffer(3, 3, 8);
                observeBufferAllocation(buffer);
            }());
        }
    }
    
    SECTION("view flat")
    {
        ScopedMemorySentinel scopedSentinel(32); // allow allocation of 32 bytes only
        std::array<int, 3*3*8> dataRaw1;
        REQUIRE_THROWS([&] {
            HyperBufferView<int, 3> buffer(dataRaw1.data(), 3, 3, 8);
            observeBufferAllocation(buffer);
        }());
    }
    SECTION("view non-contiguous -- does not allocate")
    {
        BUILD_NC_ON_STACK_3_3_8(nonContiguousData); // this allocation shall not be monitored
        {
            ScopedMemorySentinel scopedSentinel;
            HyperBufferViewNC<int, 3> buffer(nonContiguousData, 3, 3, 8);
            observeBufferAllocation(buffer);
        }
    }
}

TEST_CASE("HyperBuffer: memory allocation - precise verification")
{
    BufferGeometry<3> bufferGeo(3, 3, 8);
    int dataArraySizeBytes = bufferGeo.getRequiredDataArraySize() * sizeof(int);
    int pointerArraySizeBytes = bufferGeo.getRequiredPointerArraySize() * sizeof(int*);

    auto& sentinel = MemorySentinel::getInstance();
    MemorySentinel::setTransgressionBehaviour(MemorySentinel::TransgressionBehaviour::THROW_EXCEPTION);
    
    SECTION("owning") {
        sentinel.setArmed(true);
#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
        dataArraySizeBytes += 16; // debug iterator (?)
        pointerArraySizeBytes += 16; // debug iterator (?)
#endif
        MemorySentinel::setAllocationQuota(dataArraySizeBytes + pointerArraySizeBytes);
        HyperBuffer<int, 3> buffer(bufferGeo.getDimensionExtents());
        observeBufferAllocation(buffer);
        
        MemorySentinel::setAllocationQuota(dataArraySizeBytes + pointerArraySizeBytes - 1);
        REQUIRE_THROWS([&] {
            HyperBuffer<int, 3> candidate(bufferGeo.getDimensionExtents());
            observeBufferAllocation(candidate);
        }());
        sentinel.setArmed(false);
    }
    SECTION("view") {
        std::vector<int> data(bufferGeo.getRequiredDataArraySize());
        sentinel.setArmed(true);

#if defined(_MSC_VER) && defined(_DEBUG) &&_ITERATOR_DEBUG_LEVEL > 1
        pointerArraySizeBytes += 16; // debug iterator (?)
#endif
        MemorySentinel::setAllocationQuota(pointerArraySizeBytes);
        HyperBufferView<int, 3> buffer(data.data(), bufferGeo.getDimensionExtents());
        observeBufferAllocation(buffer);
        
        MemorySentinel::setAllocationQuota(pointerArraySizeBytes-1);
        REQUIRE_THROWS([&] {
            HyperBufferView<int, 3> candidate(data.data(), bufferGeo.getDimensionExtents());
            observeBufferAllocation(candidate);
        }());
        sentinel.setArmed(false);
    }
}
