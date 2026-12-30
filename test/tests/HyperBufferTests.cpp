//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#include "TestCommon.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <complex>
#include <cstddef>
#include <iterator>
#include <memory>
#include <random>
#include <numeric>
#include <type_traits>
#include <utility>
#include <vector>

#include "HyperBuffer.hpp"
#include "MemorySentinel.hpp"

// classic preprocessor hack to stringify -- double expansion is required
// https://gcc.gnu.org/onlinedocs/gcc-4.8.5/cpp/Stringification.html
#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

// Macro to verify that a given expression does not allocate memory. Usage example: `VERIFY_NO_ALLOCATION_VOID(buffer, at(1, 0, 2));`
#define VERIFY_NO_ALLOCATION(instance, ...) \
    do {                                    \
        ScopedMemorySentinel sentinel;      \
        (void)((instance).__VA_ARGS__);     \
    } while (false)

// Macro to verify that a given assignable expression does not allocate memory. Usage example: `VERIFY_NO_ALLOCATION_EQ(buffer, -3, at(1, 0, 2) = -3);`
#define VERIFY_NO_ALLOCATION_EQ(instance, expected, ...)          \
    do {                                                          \
        auto&& result = [&]() -> decltype(auto) {                 \
            ScopedMemorySentinel sentinel;                        \
            return (instance).__VA_ARGS__;                        \
        }();                                                      \
        REQUIRE(result == (expected));                            \
    } while (false)


// Helper to allocate 3D data on stack
#define BUILD_EXT_POINTERS_3_3_8(VARNAME) \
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

// MARK: Helper Types and aliases
template<typename Buffer, typename = void>
struct HasFlatData : std::false_type {};

template<typename Buffer>
struct HasFlatData<Buffer, decltype(void(std::declval<Buffer&>().flatData()))> : std::true_type {};

using StorageOwning = HyperBuffer<int, 3>;
using StorageView = HyperBufferView<int, 3>;
using StorageViewExtPointers = HyperBufferViewExtPointers<int, 3>;
template<bool IsFlat>
struct CustomPolicy {
    static constexpr bool is_flat_storage = IsFlat;
    using SubBufferPolicy = CustomPolicy;
    using ConstSubBufferPolicy = CustomPolicy;
};
using CustomFlatPolicy = CustomPolicy<true>;
using CustomNonFlatPolicy = CustomPolicy<false>;

// MARK: static tests to verify Storage Policies
static_assert(HasFlatData<StorageOwning>::value && HasFlatData<StorageView>::value, "Contiguous buffers expose flat data");
static_assert(!HasFlatData<StorageViewExtPointers>::value && !HasFlatData<HyperBufferViewExtPointers<int, 1>>::value, "External-pointers views do not expose flat data");
static_assert(HasFlatData<HyperBuffer<int, 3, CustomFlatPolicy>>::value, "Custom flat policies expose flat data");
static_assert(!HasFlatData<HyperBuffer<int, 3, CustomNonFlatPolicy>>::value, "Custom non-flat policies do not expose flat data");
static_assert(std::is_same<decltype(std::declval<const StorageOwning&>().flatData()), const int*>::value, "Const flat data");
static_assert(std::is_same<decltype(std::declval<StorageOwning&>().begin()), StorageOwning::iterator>::value, "Owner iterator");
static_assert(std::is_same<decltype(std::declval<const StorageView&>().begin()), StorageView::const_iterator>::value, "Const view iterator");
static_assert(std::is_same<StorageOwning::value_type, int>::value, "Scalar value type");
static_assert(std::is_same<StorageOwning::size_type, std::size_t>::value, "Container size type");
static_assert(std::is_same<decltype(std::declval<const StorageOwning&>().elementCount()), int>::value, "Element count type");
static_assert(std::is_same<StorageOwning::index_type, int>::value, "Signed coordinate type");
static_assert(std::is_same<decltype(std::declval<const StorageView&>().front()), const int&>::value, "Const front");
static_assert(std::is_same<decltype(std::declval<const StorageView&>().back()), const int&>::value, "Const back");

// MARK: Helpers
template<typename Buffer>
static void observeBufferAllocation(Buffer& buffer)
{
    TestCommon::observeAllocation(buffer.data());
    TestCommon::observeAllocation(buffer[0][0]);
}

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

// MARK: - Test Cases

TEST_CASE("HyperBuffer Tests - Construction and Data Access")
{
    // test allocation (dimension-agnostic)
    auto verifyAllocCommon = [](auto& buffer)
    {
        const auto& constBuffer = buffer;
        VERIFY_NO_ALLOCATION(buffer, size(0));
        VERIFY_NO_ALLOCATION(buffer, sizes());
        VERIFY_NO_ALLOCATION(buffer, sizes().data());
        VERIFY_NO_ALLOCATION(buffer, data());
        VERIFY_NO_ALLOCATION(constBuffer, size(0));
        VERIFY_NO_ALLOCATION(constBuffer, sizes());
        VERIFY_NO_ALLOCATION(constBuffer, sizes().data());
        VERIFY_NO_ALLOCATION(constBuffer, data());
    };
    
    // test read & write
    auto verify1D = [verifyAllocCommon](auto& buffer)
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
        
        // const operator[]
        const auto& constBuffer = buffer;
        REQUIRE(constBuffer[1] == -99);
        
        verifyAllocCommon(buffer);
        VERIFY_NO_ALLOCATION_EQ(buffer, -3, operator[](2) = -3);
        VERIFY_NO_ALLOCATION_EQ(buffer, -888, at(3) = -888);
        VERIFY_NO_ALLOCATION_EQ(constBuffer, -3, operator[](2));
        VERIFY_NO_ALLOCATION_EQ(constBuffer, -888, at(3));
    };
    auto verify2D = [verifyAllocCommon](auto& buffer)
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
        
        const auto& constBuffer = buffer;
        verifyAllocCommon(buffer);
        VERIFY_NO_ALLOCATION_EQ(buffer, -4, operator[](0)[2] = -4);
        VERIFY_NO_ALLOCATION_EQ(buffer, -888, at(1, 3) = -888);        
        VERIFY_NO_ALLOCATION_EQ(constBuffer, -4, operator[](0)[2]);
        VERIFY_NO_ALLOCATION_EQ(constBuffer, -888, at(1, 3));
    };
    auto verify3D = [verifyAllocCommon](auto& buffer)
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
        
        const auto& constBuffer = buffer;
        verifyAllocCommon(buffer);
        VERIFY_NO_ALLOCATION_EQ(buffer, -8, operator[](0)[2][0] = -8);
        VERIFY_NO_ALLOCATION_EQ(buffer, -888, at(1, 2, 5) = -888);
        VERIFY_NO_ALLOCATION_EQ(constBuffer, -8, operator[](0)[2][0]);
        VERIFY_NO_ALLOCATION_EQ(constBuffer, -888, at(1, 2, 5));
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
    
    SECTION("Owning - aligned") {
        HyperBufferAligned<int, 3, 16> buffer3D(3, 3, 8);
        verify3D(buffer3D);

        // Constructor via std::array
        std::array<int, 3> dims {3, 3, 8};
        HyperBufferAligned<int, 3, 16> bufferFromStdArray(dims);
        verify3D(bufferFromStdArray);
    }
    
    SECTION("External Memory Allocation (View) - aligned ") {
        alignas(16) int preAllocData3D[3*3*8] = {0};
        HyperBufferViewAligned<int, 3, 16> buffer3D(preAllocData3D, 3, 3, 8);
        verify3D(buffer3D);

        // Constructor via std::array
        std::array<int, 3> dims {3, 3, 8};
        HyperBufferViewAligned<int, 3, 16> bufferFromStdArray(preAllocData3D, dims);
        verify3D(bufferFromStdArray);
    }

    SECTION("External pointers to contiguous data") {
        int data[2 * 4] = {};
        int* rows[] = {data, data + 4};
        HyperBufferViewExtPointers<int, 2> buffer(rows, 2, 4);
        verify2D(buffer);
        REQUIRE(data[7] == -888);
    }

    SECTION("External pointers and data") {
        std::vector<int> oneD = TestCommon::createRandomVectorInt(4, 123);
        HyperBufferViewExtPointers<int, 1> buffer1D(oneD.data(), oneD.size());
        verify1D(buffer1D);

        std::vector<int> xdataDim0_0 = TestCommon::createRandomVectorInt(4, 333);
        std::vector<int> xdataDim0_1 = TestCommon::createRandomVectorInt(4, 666);
        int* xdataDim1_0[] = { xdataDim0_0.data(), xdataDim0_1.data() };
        HyperBufferViewExtPointers<int, 2> buffer2D(xdataDim1_0, 2, 4);
        verify2D(buffer2D);

        BUILD_EXT_POINTERS_3_3_8(externalPointerData);
        HyperBufferViewExtPointers<int, 3> buffer3D(externalPointerData, 3, 3, 8);
        verify3D(buffer3D);

        // Constructor via std::array
        std::array<int, 3> dims  {3, 3, 8};
        HyperBufferViewExtPointers<int, 3> bufferFromStdArray(externalPointerData, dims);
        verify3D(bufferFromStdArray);
        
        // Verify subview operations do not allocate memory for HyperBufferViewExtPointers
        auto rawData = buffer3D.data();
        VERIFY_NO_ALLOCATION_EQ(buffer3D, rawData[1], subView(1).data());
        VERIFY_NO_ALLOCATION_EQ(buffer3D, rawData[1][2], subView(1, 2).data());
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
    
    SECTION("external-pointers view") {
        int* data [32];
        HyperBufferViewExtPointers<int, 2> hostClass(data, 3, 5); // calls int ctor
        REQUIRE(hostClass.sizes() == std::array<int, 2>({3, 5}));
        std::array<int, 2> dimArray = {3, 5};
        HyperBufferViewExtPointers<int, 2> hostClass2(data, dimArray); // calls array ctor
        REQUIRE(hostClass2.sizes() == std::array<int, 2>({3, 5}));
        std::vector<int> dimVector = {3, 5};
        HyperBufferViewExtPointers<int, 2> hostClass3(data, dimVector); // calls int* ctor
        REQUIRE(hostClass3.sizes() == std::array<int, 2>({3, 5}));
        
        REQUIRE_THROWS(HyperBufferViewExtPointers<int, 2>(data, std::vector<int>{})); // empty
        REQUIRE_THROWS(HyperBufferViewExtPointers<int, 2>(data, std::vector<int>{4})); // missing one dimension
        REQUIRE_THROWS(HyperBufferViewExtPointers<int, 2>(data, std::vector<int>{2, 3, 64})); // one dimension too many

        REQUIRE_THROWS(HyperBufferViewExtPointers<int, 1>(nullptr, 0));
        REQUIRE_THROWS(HyperBufferViewExtPointers<int, 2>(data, 0, 0));
        REQUIRE_THROWS(HyperBufferViewExtPointers<int, 2>(data, 1, -20));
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

TEST_CASE("HyperBuffer default-constructs custom initialized elements")
{
    struct CustomElement {
        CustomElement() : value(42) {}
        int value;
    };
    
    static_assert(std::is_trivially_copyable<CustomElement>::value, "Element must be trivially copyable");
    static_assert(std::is_default_constructible<CustomElement>::value, "Element must be default constructible");
    static_assert(std::is_trivially_destructible<CustomElement>::value, "Element must be trivially destructible");
    
    {
        HyperBuffer<CustomElement, 2> buffer(2, 3);
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                REQUIRE(buffer[i][j].value == 42);
    }
    
    {
        HyperBufferAligned<CustomElement, 2, 16> buffer(2, 3);
        REQUIRE(buffer[1][2].value == 42);
        buffer[1][2].value = 7;
        auto copy = buffer;
        REQUIRE(copy[1][2].value == 7);
    }
    
    {
        HyperBufferAligned<std::complex<float>, 2, 64> complexBuffer(2, 3);
        complexBuffer[1][2] = {1.0f, 2.0f};
        auto complexCopy = complexBuffer;
        REQUIRE(complexCopy[1][2] == std::complex<float>(1.0f, 2.0f));
    }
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

TEST_CASE("HyperBuffer: template metadata accessors")
{
    using Unaligned = HyperBuffer<double, 3>;
    using UnalignedView = HyperBufferView<double, 3>;
    using ExtView = HyperBufferViewExtPointers<short, 2>;
    using Aligned = HyperBufferAligned<int, 3, 64>;
    using AlignedView = HyperBufferViewAligned<int, 3, 64>;
    
    static_assert(Unaligned::rank() == 3 && Unaligned::elementSize() == sizeof(double) && Unaligned::alignment() == 0, "");
    static_assert(UnalignedView::rank() == 3 && UnalignedView::elementSize() == sizeof(double) && UnalignedView::alignment() == 0, "P");
    static_assert(ExtView::rank() == 2 && ExtView::elementSize() == sizeof(short) && ExtView::alignment() == 0, "");
    static_assert(Aligned::rank() == 3 && Aligned::elementSize() == sizeof(int) && Aligned::alignment() == 64, "");
    static_assert(AlignedView::rank() == 3 && AlignedView::elementSize() == sizeof(int) && AlignedView::alignment() == 64, "");
    static_assert(noexcept(Aligned::rank()) && noexcept(Aligned::elementSize()) && noexcept(Aligned::alignment()), "");
    
    // instance calls, also on const instances
    const Aligned buffer(2, 2, 3);
    static_assert(Aligned::rank() == 3 && Aligned::elementSize() == sizeof(int) && Aligned::alignment() == 64, "");
    
    // subviews: reduced rank, retained alignment, const elements from const buffers
    using SubView = decltype(buffer.subView(0));
    using NonConstSubView = decltype(std::declval<Aligned&>().subView(0));
    static_assert(SubView::rank() == 2 && SubView::alignment() == 64 && SubView::elementSize() == sizeof(int), "");
    static_assert(NonConstSubView::rank() == 2 && NonConstSubView::alignment() == 64, "");
    static_assert(decltype(std::declval<Unaligned&>().subView(0))::rank() == 2 &&
                  decltype(std::declval<Unaligned&>().subView(0))::alignment() == 0, "");
    static_assert(decltype(std::declval<ExtView&>().subView(0))::rank() == 1, "");
}

TEST_CASE("HyperBuffer: dimension extents")
{
    auto verify = [](const auto& buffer)
    {
        REQUIRE(buffer.size(0) == 2);
        REQUIRE(buffer.size(1) == 2);
        REQUIRE(buffer.size(2) == 3);
        REQUIRE(buffer.sizes() == std::array<int, 3>{2, 2, 3});
        int count = 0;
        bool isEmpty = true;
        {
            ScopedMemorySentinel sentinel;
            count = buffer.elementCount();
            isEmpty = buffer.empty();
        }
        REQUIRE(count == 12);
        REQUIRE_FALSE(isEmpty);
    };

    SECTION("owning 3D and contiguous view")
    {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        verify(buffer);
        auto sub = buffer.subView(1);
        REQUIRE(sub.elementCount() == 6);
        HyperBufferView<int, 3> view(buffer);
        verify(view);
    }
    SECTION("owning 3D and contiguous view - aligned")
    {
        HyperBufferAligned<int, 3, 64> buffer(2, 2, 3);
        verify(buffer);
        auto sub = buffer.subView(1);
        REQUIRE(sub.elementCount() == 6);
        HyperBufferViewAligned<int, 3, 64> view(buffer);
        verify(view);
    }
    SECTION("external-pointers 3D view")
    {
        int a[3] = {};
        int b[3] = {};
        int c[3] = {};
        int d[3] = {};
        int* plane0[] = {a, b};
        int* plane1[] = {c, d};
        int** planes[] = {plane0, plane1};
        HyperBufferViewExtPointers<int, 3> view(planes, 2, 2, 3);
        verify(view);
        auto sub = view.subView(1);
        REQUIRE(sub.elementCount() == 6);
    }
    SECTION("1D variants")
    {
        HyperBuffer<int, 1> owner(12);
        int values[12] = {};
        HyperBufferView<int, 1> view(values, 12);
        HyperBufferViewExtPointers<int, 1> extPointers(values, 12);
        REQUIRE(owner.elementCount() == 12);
        REQUIRE(view.elementCount() == 12);
        REQUIRE(extPointers.elementCount() == 12);
        REQUIRE_FALSE(owner.empty());
        REQUIRE_FALSE(view.empty());
        REQUIRE_FALSE(extPointers.empty());
        VERIFY_NO_ALLOCATION_EQ(owner, false, empty());
        VERIFY_NO_ALLOCATION_EQ(view, false, empty());
        VERIFY_NO_ALLOCATION_EQ(extPointers, false, empty());
        VERIFY_NO_ALLOCATION_EQ(owner, 12, elementCount());
        VERIFY_NO_ALLOCATION_EQ(view, 12, elementCount());
        VERIFY_NO_ALLOCATION_EQ(extPointers, 12, elementCount());
    }
    SECTION("maximum element count")
    {
        int* unusedRows[] = {nullptr};
        HyperBufferViewExtPointers<int, 2> maximum(unusedRows, INT_MAX, 1);
        REQUIRE(maximum.elementCount() == INT_MAX);
    }
}

TEST_CASE("HyperBuffer: iterators")
{
    auto verify = [](auto& buffer)
    {
        int number = 0;
        for (auto& value : buffer) {
            value = number;
            ++number;
        }
        const auto& constBuffer = buffer;
        REQUIRE(std::distance(buffer.begin(), buffer.end()) == 12);
        REQUIRE(std::distance(constBuffer.begin(), constBuffer.end()) == 12);
        REQUIRE(std::distance(constBuffer.cbegin(), constBuffer.cend()) == 12);
        REQUIRE(constBuffer.front() == 0);
        REQUIRE(constBuffer.back() == 11);
        buffer.front() = -1;
        buffer.back() = -2;
        REQUIRE(constBuffer.front() == -1);
        REQUIRE(constBuffer.back() == -2);

        int sum = 0;
        int mutableSum = 0;
        int explicitConstSum = 0;
        int first = 0;
        int last = 0;
        {
            ScopedMemorySentinel sentinel;
            buffer.fill(42);
            for (auto it = buffer.begin(); it != buffer.end(); ++it) {
                mutableSum += *it;
                ++*it;
            }
            for (const auto& value : constBuffer) {
                sum += value;
            }
            for (auto it = buffer.cbegin(); it != buffer.cend(); it++) {
                explicitConstSum += *it;
            }
            buffer.fill(42);
            first = constBuffer.front();
            last = constBuffer.back();
        }
        REQUIRE(mutableSum == 42 * 12);
        REQUIRE(sum == 43 * 12);
        REQUIRE(explicitConstSum == 43 * 12);
        REQUIRE(first == 42);
        REQUIRE(last == 42);

        auto mutableIt = buffer.begin();
        auto second = mutableIt;
        ++second;
        auto constIt = constBuffer.begin();
        VERIFY_NO_ALLOCATION_EQ(buffer, mutableIt, begin());
        VERIFY_NO_ALLOCATION_EQ(buffer, buffer.end(), end());
        VERIFY_NO_ALLOCATION_EQ(buffer, constIt, cbegin());
        VERIFY_NO_ALLOCATION_EQ(buffer, constBuffer.end(), cend());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, constIt, begin());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, constBuffer.end(), end());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, constIt, cbegin());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, constBuffer.end(), cend());
        VERIFY_NO_ALLOCATION_EQ(mutableIt, &buffer.front(), operator->());
        VERIFY_NO_ALLOCATION_EQ(constIt, &constBuffer.front(), operator->());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, &constBuffer.front(), cbegin().operator->());
        VERIFY_NO_ALLOCATION_EQ(mutableIt, 40, operator*() = 40);
        VERIFY_NO_ALLOCATION_EQ(second, 41, operator*() = 41);
        VERIFY_NO_ALLOCATION_EQ(mutableIt, buffer.begin(), operator++(0));
        VERIFY_NO_ALLOCATION_EQ(mutableIt, 41, operator*());
        VERIFY_NO_ALLOCATION_EQ(constIt, constBuffer.begin(), operator++(0));
        VERIFY_NO_ALLOCATION_EQ(constIt, 41, operator*());
        *buffer.begin() = 42;
        *mutableIt = 42;
    };

    SECTION("owning 3D and contiguous view")
    {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        verify(buffer);
        auto sub = buffer.subView(1);
        sub.fill(8);
        REQUIRE(buffer.at(1, 0, 0) == 8);
        REQUIRE(buffer.at(0, 1, 2) == 42);
        
        HyperBufferView<int, 3> view(buffer);
        verify(view);
    }
    SECTION("owning 3D and contiguous view - aligned")
    {
        HyperBufferAligned<int, 3, 64> buffer(2, 2, 3);
        verify(buffer);
        auto sub = buffer.subView(1);
        sub.fill(8);
        REQUIRE(buffer.at(1, 0, 0) == 8);
        REQUIRE(buffer.at(0, 1, 2) == 42);
        
        HyperBufferViewAligned<int, 3, 64> view(buffer);
        verify(view);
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
        verify(view);
        auto sub = view.subView(1);
        sub.fill(9);
        REQUIRE(a[0] == 42);
        REQUIRE(c[0] == 9);
        REQUIRE(d[2] == 9);
    }
    SECTION("1D variants")
    {
        HyperBuffer<int, 1> owner(12);
        int values[12] = {};
        HyperBufferView<int, 1> view(values, 12);
        HyperBufferViewExtPointers<int, 1> extPointers(values, 12);
        verify(owner);
        verify(view);
        verify(extPointers);
    }
}

TEST_CASE("HyperBuffer: flatData()")
{
    SECTION("owning 3D and contiguous view")
    {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        buffer.fill(42);
        buffer[0][0][0] = 8;
        int* data = buffer.flatData();
        REQUIRE(data == &buffer[0][0][0]);
        const auto& constBuffer = buffer;
        REQUIRE(constBuffer.flatData() == data);
        std::sort(data, data + buffer.elementCount());
        REQUIRE(buffer.front() == 8);
        REQUIRE(buffer.back() == 42);

        HyperBufferView<int, 3> view(buffer);
        REQUIRE(view.flatData() == data);
        const auto& constView = view;
        REQUIRE(constView.flatData() == data);
        view.front() = 70;
        std::sort(view.flatData(), view.flatData() + view.elementCount());
        REQUIRE(view.front() == 42);
        REQUIRE(view.back() == 70);
        
        VERIFY_NO_ALLOCATION_EQ(buffer, data, flatData());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, data, flatData());
        VERIFY_NO_ALLOCATION_EQ(view, data, flatData());
        VERIFY_NO_ALLOCATION_EQ(constView, data, flatData());
    }
    SECTION("1D variants")
    {
        HyperBuffer<int, 1> buffer(12);
        int values[12] = {};
        HyperBufferView<int, 1> view(values, 12);
        REQUIRE(buffer.flatData() == buffer.data());
        REQUIRE(view.flatData() == values);
        
        const auto& constBuffer = buffer;
        const auto& constView = view;
        
        int* data = buffer.data();
        int* dataV = &values[0];
        VERIFY_NO_ALLOCATION_EQ(buffer, data, flatData());
        VERIFY_NO_ALLOCATION_EQ(constBuffer, data, flatData());
        VERIFY_NO_ALLOCATION_EQ(view, dataV, flatData());
        VERIFY_NO_ALLOCATION_EQ(constView, dataV, flatData());
    }
}

TEST_CASE("HyperBuffer: subView const correctness")
{
    // const buffers yield subviews with const elements (also after copying to `auto`), mutable buffers yield mutable ones
    auto verify = [](auto& buffer)
    {
        const auto& constBuffer = buffer;
        auto constSub2D = constBuffer.subView(1);
        auto constSub1D = constBuffer.subView(1, 1);
        auto constSub1DNested = constSub2D.subView(1);
        auto sub2D = buffer.subView(1);
        auto sub1D = buffer.subView(1, 1);
        auto sub1DNested = sub2D.subView(1);

        static_assert(std::is_same<typename decltype(constSub2D)::value_type, const int>::value, "Elements must be const");
        static_assert(std::is_same<typename decltype(constSub1D)::value_type, const int>::value, "Elements must be const");
        static_assert(std::is_same<typename decltype(constSub1DNested)::value_type, const int>::value, "Elements must be const");
        static_assert(std::is_same<typename decltype(sub2D)::value_type, int>::value, "Elements must be mutable");
        static_assert(std::is_same<typename decltype(sub1D)::value_type, int>::value, "Elements must be mutable");
        static_assert(std::is_same<typename decltype(sub1DNested)::value_type, int>::value, "Elements must be mutable");
        static_assert(!std::is_assignable<decltype(constSub1D[0]), int>::value, "Cannot write to a const subview");
        static_assert(!std::is_assignable<decltype(constSub1D.at(0)), int>::value, "Cannot write to a const subview");
        static_assert(!std::is_assignable<decltype(constSub2D[0][0]), int>::value, "Cannot write to a const subview");
        static_assert(!std::is_assignable<int*&, decltype(constSub1D.data())>::value, "Cannot obtain mutable pointer");
        static_assert(std::is_assignable<decltype(sub1D[0]), int>::value, "Can write to a mutable subview");
        static_assert(std::is_same<decltype(constSub2D.data()), const int* const*>::value, "Pointer table must retain const elements");
        static_assert(std::is_same<decltype(constSub2D[0]), const int*>::value, "Pointer table must retain const elements");
        static_assert(!std::is_assignable<decltype(constSub2D.data()[0]), const int*>::value, "Cannot reassign pointer table entries");
        static_assert(!std::is_assignable<decltype(constSub2D.data()[0][0]), int>::value, "Cannot write to const elements");
        static_assert(std::is_same<decltype(sub2D.data()), int**>::value, "Mutable subview keeps mutable pointers");
        static_assert(std::is_same<decltype(constSub1DNested.data()), const int*>::value, "Nested subview must retain const elements");
        REQUIRE(constSub2D.data()[1] == constSub2D[1]);
        REQUIRE(constSub2D[1] == constSub1D.data());

        REQUIRE(constSub1D.at(2) == buffer.at(1, 1, 2));
        REQUIRE(constSub1DNested[2] == constSub1D[2]);
        REQUIRE(constSub1D.data() == &buffer.at(1, 1, 0));
        REQUIRE(sub1DNested.data() == sub1D.data());

        const int original = buffer.at(1, 1, 2);
        sub1D[2] = original + 100;
        REQUIRE(buffer.at(1, 1, 2) == original + 100); // views refer to the original data
        REQUIRE(constSub1D.at(2) == original + 100);
        sub1D[2] = original;
    };

    SECTION("owning") {
        HyperBuffer<int, 3> buffer(2, 2, 3);
        fillWith3DSequence(buffer);
        verify(buffer);
    }
    SECTION("owning - aligned") {
        HyperBufferAligned<int, 3, 64> buffer(2, 2, 3);
        fillWith3DSequence(buffer);
        verify(buffer);
    }
    SECTION("view") {
        HyperBuffer<int, 3> owner(2, 2, 3);
        fillWith3DSequence(owner);
        HyperBufferView<int, 3> view(owner);
        verify(view);
    }
    SECTION("view - aligned") {
        HyperBufferAligned<int, 3, 64> owner(2, 2, 3);
        fillWith3DSequence(owner);
        HyperBufferViewAligned<int, 3, 64> view(owner);
        verify(view);
    }
    SECTION("external-pointers view") {
        int a[3] = {0, 1, 2};
        int b[3] = {3, 4, 5};
        int* plane0[] = {a, b};
        int* plane1[] = {a, b};
        int** planes[] = {plane0, plane1};
        HyperBufferViewExtPointers<int, 3> view(planes, 2, 2, 3);
        verify(view);
    }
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
    SECTION("external-pointers view") {
        BUILD_EXT_POINTERS_3_3_8(externalPointerData);
        HyperBufferViewExtPointers<int, 3> buffer(externalPointerData, 3, 3, 8);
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
    SECTION("external-pointers view") {
        BUILD_EXT_POINTERS_3_3_8(externalPointerData);
        HyperBufferViewExtPointers<int, 3> buffer(externalPointerData, 3, 3, 8);
        fillWith3DSequence(buffer);
        verify(buffer);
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
    
    // TODO: Test sub-buffer assignment once it is supported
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
    SECTION("view") {
        int data[3*3*8];
        HyperBufferView<int, 3> buffer(data, 3, 3, 8);
        verify(buffer);
    }
    SECTION("owning - aligned") {
        HyperBufferAligned<int, 3, 32> buffer(3, 3, 8);
        verify(buffer);
    }
    SECTION("view - aligned") {
        alignas(32) int data[3*3*8];
        HyperBufferViewAligned<int, 3, 32> buffer(data, 3, 3, 8);
        verify(buffer);
    }
    SECTION("external-pointers view") {
        BUILD_EXT_POINTERS_3_3_8(externalPointerData);
        HyperBufferViewExtPointers<int, 3> buffer(externalPointerData, 3, 3, 8);
        verify(buffer);
    }
    
    // Invalid access throws
    SECTION("1D") {
        HyperBuffer<int, 1> buffer(4);
        REQUIRE_NOTHROW(buffer.at(3));
        REQUIRE_THROWS(buffer.at(4));
        REQUIRE_THROWS(buffer.at(-1));
        const auto& constBuffer = buffer;
        REQUIRE_THROWS(constBuffer.at(-1));
        SLB_UNUSED(buffer);
        SLB_UNUSED(constBuffer);
    }
    SECTION("2D") {
        HyperBuffer<int, 2> buffer(2, 4);
        REQUIRE_NOTHROW(buffer.at(1, 3));
        REQUIRE_THROWS(buffer.at(2, 0));
        REQUIRE_THROWS(buffer.at(0, 4));
        REQUIRE_THROWS(buffer.at(0, -1));
        const auto& constBuffer = buffer;
        REQUIRE_THROWS(constBuffer.at(2, 0));
        SLB_UNUSED(buffer);
        SLB_UNUSED(constBuffer);
    }
    SECTION("3D, sub-view index") {
        HyperBuffer<int, 3> buffer(3, 3, 8);
        REQUIRE_THROWS(buffer.subView(-1));
        REQUIRE_THROWS(buffer.subView(3));
        REQUIRE_THROWS(buffer.size(-1));
        REQUIRE_THROWS(buffer.size(3));
        const auto& constBuffer = buffer;
        REQUIRE_THROWS(constBuffer.at(2, 0, 8));
        SLB_UNUSED(buffer);
        SLB_UNUSED(constBuffer);
    }
}

TEST_CASE("HyperBuffer: additional checks for aligned variants")
{
    using Buffer = HyperBufferAligned<int, 3, 64>;
    using View = HyperBufferViewAligned<int, 3, 64>;
    static_assert(!HasFlatData<Buffer>::value && !HasFlatData<View>::value, "Aligned types hide flatData");
    static_assert(!HasFlatData<HyperBufferAligned<int, 2, alignof(int)>>::value,
                  "Explicit natural alignment remains an aligned type");
    
    // Verify alignment
    Buffer buffer(2, 3, 5);
    for (int plane = 0; plane < 2; ++plane) {
        for (int row = 0; row < 3; ++row) {
            void* p = buffer[plane][row];
            REQUIRE(TestCommon::isAlignedTo(p, 64));
        }
    }

    alignas(64) int external[64]{};
    HyperBufferViewAligned<int, 3, 64> externalView(external, 2, 3, 5);
    for (int plane = 0; plane < 2; ++plane) {
        for (int row = 0; row < 3; ++row) {
            void* p = externalView[plane][row];
            REQUIRE(TestCommon::isAlignedTo(p, 64));
        }
    }
}

TEST_CASE("HyperBuffer: out of memory behaviour")
{
    // this test is mainly here to improve branch coverage by simulating an out-of-memory condition
    // NOTE: cannot do REQUIRE_THROWS_AS on a constructor
 
    SECTION("owning")
    {
        {
            REQUIRE_THROWS([&] {
                ScopedMemorySentinel scopedSentinel(1); // Disarm before Catch handles the assertion.
                HyperBuffer<int, 3> buffer(3, 3, 8);
                observeBufferAllocation(buffer);
            }());
        }
    }
    
    SECTION("view flat")
    {
        std::array<int, 3*3*8> dataRaw1;
        SLB_UNUSED(dataRaw1);
        REQUIRE_THROWS([&] {
            ScopedMemorySentinel scopedSentinel(1); // Disarm before Catch handles the assertion.
            HyperBufferView<int, 3> buffer(dataRaw1.data(), 3, 3, 8);
            observeBufferAllocation(buffer);
        }());
    }
    SECTION("external-pointers view -- does not allocate")
    {
        BUILD_EXT_POINTERS_3_3_8(externalPointerData); // this allocation shall not be monitored
        {
            ScopedMemorySentinel scopedSentinel;
            HyperBufferViewExtPointers<int, 3> buffer(externalPointerData, 3, 3, 8);
            observeBufferAllocation(buffer);
        }
    }
}
