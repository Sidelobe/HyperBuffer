// NOTE: This file is an amalgamation of individual source files to create a single-header include

//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

extern "C" 
{
}


// MARK: -------- TemplateUtils.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer



#define SLB_UNUSED(x) (void)x

/* Detect if exceptions are disabled (works on GCC, Clang and MSVC) */
#if !defined(__cpp_exceptions) && !defined(__EXCEPTIONS) && !defined(_CPPUNWIND) && !defined(SLB_EXCEPTIONS_DISABLED)
  #define SLB_EXCEPTIONS_DISABLED 1
#endif

/* these functions are coming in C++17, MSVC already defines them */
#if (__cplusplus < 201703) && !defined(_MSC_VER)
namespace std
{
// MARK: - std::as_const
template <class T>
static constexpr std::add_const_t<T>& as_const(T& t) noexcept { return t; }
} // namespace std
#endif

namespace slb
{
namespace detail
{

// MARK: - Assertion handling
namespace Assertions
{
#ifndef SLB_ASSERT
    #define SLB_ASSERT(condition, ...) \
        (static_cast<bool>(condition) ? static_cast<void>(0) \
            : ::slb::detail::Assertions::assertionFailed(#condition, __FILE__, __LINE__, ##__VA_ARGS__))
#endif
#ifndef SLB_ASSERT_ALWAYS
    #define SLB_ASSERT_ALWAYS(...) ::slb::detail::Assertions::assertionFailed("", __FILE__, __LINE__, ##__VA_ARGS__)
#endif

/**
 * Failure handler: never returns (throws, or aborts if exceptions are disabled).
 */
[[noreturn]] static inline void assertionFailed(const char* conditionAsText, const char* file, int line, const char* message = "")
{
#ifdef SLB_EXCEPTIONS_DISABLED
    std::fprintf(stderr, "Assertion failed: %s (%s:%d) %s\n", conditionAsText, file, line, message);
    fflush(stderr);
    std::abort(); // always terminates, regardless of NDEBUG
#else
    throw std::runtime_error(std::string("Assertion failed: ") + conditionAsText + " (" + file + ":" + std::to_string(line) + ") " + message);
#endif
}

} // namespace Assertions

// MARK: - Add pointers to type
// Recursive Template trick to add an arbitrary number of pointers to a type
template<class T, int N>
struct add_pointers_to_type
{
    using type = typename add_pointers_to_type<T*, N-1>::type;
};

template<class T>
struct add_pointers_to_type<T, 0>
{
    using type = T;
};

// MARK: - Add const pointers to type
// Recursive Template trick to add an arbitrary number of const pointers to a type
template<class T, int N>
struct add_const_pointers_to_type
{
    using type = typename add_const_pointers_to_type<const T*, N-1>::type;
};

template<class T>
struct add_const_pointers_to_type<T, 0>
{
    using type = T;
};

// MARK: - Add pointers to element type
// Adds N pointers to T. If T is const, every pointer level is const as well (deep const), so that neither the
// elements nor the pointers can be modified through the resulting type.
template<class T, int N>
struct add_pointers_to_element_type
{
    using type = std::conditional_t<std::is_const<T>::value,
                                    typename add_const_pointers_to_type<T, N>::type,
                                    typename add_pointers_to_type<T, N>::type>;
};

// MARK: - Remove pointers from type
// Recursive Template trick to remove an arbitrary number of pointers from a type

template<class T, int N>
struct remove_pointers_from_type
{
    using type = typename remove_pointers_from_type<typename std::remove_pointer_t<T>, N-1>::type;
};

template<class T>
struct remove_pointers_from_type<T, 0>
{
    using type = T;
};

// Recursive Template trick to remove all pointers from a type
template<class T>
struct remove_all_pointers_from_type
{
    using type = T;
};

template<class T>
struct remove_all_pointers_from_type<T*>
{
    using type = typename remove_all_pointers_from_type<T>::type;
};

/**
 * Returns the size of a static C array in number of elements. Also works for multidimensional arrays.
 */
template<class T> constexpr int getRawArrayLength(const T& a)
{
    return sizeof(a) / sizeof(typename std::remove_all_extents_t<T>);
}


namespace VarArgOperations
{

// MARK: - Tuple creation
// Make Tuple from std::array
template<std::size_t... I, std::size_t N>
constexpr auto makeIntTuple(const std::array<int, N>& arr, std::index_sequence<I...>) noexcept
{
    return std::make_tuple(arr[I]...);
}

template<std::size_t N>
constexpr auto makeIntTuple(const std::array<int, N>& arr) noexcept
{
    return makeIntTuple(arr, std::make_index_sequence<N>{});
}

// Make Tuple from Raw Array
template<std::size_t... I, std::size_t N>
constexpr auto makeIntTuple(const int (&arr)[N], std::index_sequence<I...>) noexcept
{
    return std::make_tuple(arr[I]...);
}

template<std::size_t N>
constexpr auto makeIntTuple(const int (&arr)[N]) noexcept
{
    return makeIntTuple(arr, std::make_index_sequence<N>{});
}


// MARK: std::apply - like implementation
/**
 * Helper to call a function with a std::tuple of arguments (standardized in C++17 as std::apply)
 * source: https://essential-cpp.programming-books.io/iterating-with-stdinteger-sequence-cca589107b7a499e9e7275427a994f97
 */
namespace detail
{
    template <typename F, class Tuple, std::size_t... Is>
    constexpr auto apply_impl(F&& f, Tuple&& tpl, std::index_sequence<Is...> ) noexcept
    {
        return std::forward<F>(f)(std::get<Is>(std::forward<Tuple>(tpl))...);
    }
}

// apply from std::tuple
template <typename F, class Tuple>
constexpr auto apply(F&& f, Tuple&& tpl) noexcept
{
    return detail::apply_impl(std::forward<F>(f),
                              std::forward<Tuple>(tpl),
                              std::make_index_sequence<std::tuple_size<std::decay_t<Tuple>>::value>{});
}

// apply from std::array (directly)
template <typename F, std::size_t N>
constexpr auto apply(F&& f, const std::array<int, N>& arr) noexcept
{
    return detail::apply_impl(std::forward<F>(f), makeIntTuple(arr), std::make_index_sequence<N>{});
}

// apply from int array (directly)
template <typename F, std::size_t N>
constexpr auto apply(F&& f, const int (&array)[N]) noexcept
{
    return detail::apply_impl(std::forward<F>(f), makeIntTuple(array), std::make_index_sequence<N>{});
}


} // namespace VarArgOperations


} // namespace detail
} // namespace slb

// MARK: -------- CompiletimeMath.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer



namespace slb
{
namespace detail
{

// MARK: - Variadic arguments / parameter pack helpers -- [resolved at compile time!]
namespace CompiletimeMath
{

// MARK: - areAllPositive
/** @returns true if every element of the parameter pack is > 0 [base case] */
template<typename T>
constexpr bool areAllPositive(T first) noexcept { return first > T{0}; }

/** @returns true if every element of the parameter pack is > 0 [recursive] */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr bool areAllPositive(T first, Args... args) noexcept
{
    return areAllPositive(first) && areAllPositive(args...);
}

template<typename T, std::size_t N>
constexpr bool areAllPositive(const std::array<T, N>& values) noexcept
{
    for (std::size_t i = 0; i < N; ++i) {
        if (!areAllPositive(values[i])) { return false; } // scalar base case
    }
    return true;
}

template<typename T, typename Alloc>
bool areAllPositive(const std::vector<T, Alloc>& values) noexcept
{
    return std::all_of(values.begin(), values.end(), [](const T& v) { return areAllPositive(v); });
}

/** Returns true if the array contains zero. */
template<typename T, std::size_t N>
constexpr bool containsZero(const std::array<T, N>& values) noexcept
{
    for (std::size_t i = 0; i < N; ++i) {
        if (values[i] == T{0}) {
            return true;
        }
    }
    return false;
}

// MARK: - Sum
/** Calculate the sum of a given number of args in parameter pack - starting from the given firstSummand (1-based) */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T sumOverRange(int firstSummand, int numSummands, Args... args) noexcept
{
    firstSummand = std::max<int>(firstSummand, 1);
    numSummands = std::min<int>(numSummands, static_cast<int>(sizeof...(args)) - firstSummand + 1);
    
    T sum {0};
    const std::array<T, sizeof...(args)> values{{ args... }};
    for (int i=firstSummand; i < firstSummand+numSummands; ++i) {
        sum += values[i-1];
    }
    return sum;
}

/** Calculate the sum of a given number of args in parameter pack (starting with the first one) */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T sumCapped(int numSummands, Args... args) noexcept
{
    return sumOverRange(1, numSummands, args...);
}

/** Calculate the sum of all args in parameter pack */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T sum(Args... args) noexcept
{
    return sumCapped(sizeof...(args), args...);
}

// MARK: - Product

/** Calculate the product of a given number of args in parameter pack - starting from the given firstFactor (1-based) */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T productOverRange(int firstFactor, int numFactors, Args... args) noexcept
{
    T product{1};
    if (numFactors <= 0) { product = {0}; }
    firstFactor = std::max<int>(firstFactor, 1);
    numFactors = std::min<int>(numFactors, static_cast<int>(sizeof...(args)) - firstFactor + 1);
    
    const std::array<T, sizeof...(args)> values{{ args... }};
    for (int i=firstFactor; i < firstFactor+numFactors; ++i) {
        product *= values[i-1];
    }
    return product;
}

/** Calculate the product of a given number of args in parameter pack - starting with the first one */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T productCapped(int numSummands, Args... args) noexcept
{
    return productOverRange(1, numSummands, args...);
}

/** Multiply all args in parameter pack */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T product(Args... args) noexcept
{
    return productCapped(sizeof...(args), args...);
}

// MARK: - Sum of Cumulative Product

/**
 * Calculate the sum of cumulative products of a given number of args in parameter pack
 * -- starting from the given firstElement (1-based)
 */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T sumOfCumulativeProductOverRange(int firstElement, int numElements, Args... args) noexcept
{
    firstElement = std::max<int>(firstElement, 1);
    numElements = std::min<int>(numElements, static_cast<int>(sizeof...(args)) - firstElement + 1);
    
    T sum{0};
    const std::array<T, sizeof...(args)> values{{ args... }};
    for (int i=firstElement; i < firstElement+numElements; ++i) {
        T cumulativeProduct{1};
        for (int j=0; j <= i-1; ++j) {
            cumulativeProduct *= values[j];
        }
        sum += cumulativeProduct;
    }
    return sum;
}

/** Calculate the sum of cumulative products of a given number of args in parameter pack -- starting from the first one */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T sumOfCumulativeProductCapped(int cap, Args... args) noexcept
{
    return sumOfCumulativeProductOverRange(1, cap, args...);
}

/**
 * Calculate the sum of cumulative products of all args in parameter pack.
 *  @note: This is equivalent to this Matlab/octave command: sum(cumprod(...))
 */
template<typename... Args, typename T = typename std::common_type_t<Args...>>
constexpr T sumOfCumulativeProduct(Args... args) noexcept
{
    return sumOfCumulativeProductCapped(sizeof...(Args), args...);
}

} // namespace CompiletimeMath
} // namespace detail
} // namespace slb

// MARK: -------- IntArrayOperations.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer




// ---------------------------------------------------------------------------------------------------------------------
// These are runtime function-wrappers designed to allow the use of the compile-time utility functions in VarArgOperations::
//
// NOTE: I'm sure there's a more elegant way of doing this, but so far I've not managed.
// ---------------------------------------------------------------------------------------------------------------------

namespace slb
{
namespace detail
{

// MARK: - std::array
namespace StdArrayOperations
{

/** @see CompiletimeMath::product */
template<std::size_t N>
constexpr int product(const std::array<int, N>& array) noexcept
{
    return VarArgOperations::apply([](auto&&... args)
    {
        return CompiletimeMath::product(std::forward<decltype(args)>(args)...);
    }, array);
}

/** @see CompiletimeMath::productCapped */
template<std::size_t N>
constexpr int productCapped(int cap, const std::array<int, N>& array) noexcept
{
    return VarArgOperations::apply([cap](auto&&... args)
    {
        return CompiletimeMath::productCapped(cap, std::forward<decltype(args)>(args)...);
    }, array);
}

/** @see CompiletimeMath::sumOfCumulativeProductCapped */
template<std::size_t N>
constexpr int sumOfCumulativeProductCapped(int cap, const std::array<int, N>& array) noexcept
{
    return VarArgOperations::apply([cap](auto&&... args)
    {
        return CompiletimeMath::sumOfCumulativeProductCapped(cap, std::forward<decltype(args)>(args)...);
    }, array);
}

/** @returns the N-1 sub-array : removes / "shaves off" the first element */
template<std::size_t N>
constexpr std::array<int, N-1> shaveOffFirstElement(const std::array<int, N>& array) noexcept
{
    std::array<int, N-1> subarray;
    for (int i=0; i < N-1; ++i) {
        subarray[i] = array[i+1];
    }
    return subarray;
}


} // namespace StdArrayOperations
} // namespace detail
} // namespace slb

// MARK: -------- BufferGeometry.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer




namespace slb
{
namespace detail
{

/**
 * This class performs the 'geometry' calculations for certain set of dimension extents.
 * It allows multi-dimensional access to one-dimensional memory.
 *
 * @tparam N the number of dimensions (e.g. 3 for a 3D buffer)
 * @tparam ElementBytes the size of the element type in bytes (e.g. 4 for float). This is used to calculate padding for alignment.
 * @tparam Alignment optional alignemnt in bytes and only relevant for the lowest-order dimension (data). Note that padding used to reach
 *                   alignment is restricted to multiple of `ElementBytes`.
 *
 * The underlying data model resembles two self-referencing flat (1D) arrays that contain all the pointers (for every
 * dimension except the lowest-order) and all the data (lowest-order dimension).
 */
template<int N, int ElementBytes = 1, int Alignment = 0>
class BufferGeometry
{
    static_assert(N > 0, "A buffer must have at least one dimension");
    static_assert(ElementBytes > 0, "Element size must be positive");
    static_assert(Alignment >= 0, "Alignment must be non-negative");
    static_assert(Alignment == 0 || (Alignment > 0 && (Alignment & (Alignment - 1)) == 0), "Alignment must be zero or a power of two");
    static_assert(Alignment == 0 || (ElementBytes > 0 && Alignment > 0 && (Alignment % ElementBytes == 0 || ElementBytes % Alignment == 0)), "Alignment and element size must be multiples");

public:
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit BufferGeometry(I... i) : m_dimensionExtents{i...}
    {
        static_assert(sizeof...(I) == N, "Incorrect number of arguments");
        SLB_ASSERT(CompiletimeMath::areAllPositive(i...), "Invalid Dimension extents");
        validateGeometry();
    }
    
    /** Constructor that takes the extents of the dimensions as a std::array */
    explicit BufferGeometry(const std::array<int, N>& dimensionExtents) :
        m_dimensionExtents(dimensionExtents)
    {
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
        validateGeometry();
    }
    
    /** Constructor that takes the extents of the dimensions as a std::vector */
    explicit BufferGeometry(const std::vector<int>& dimensionExtents)
    {
        SLB_ASSERT(dimensionExtents.size() == N, "Incorrect number of dimension extents");
        std::copy(dimensionExtents.begin(), dimensionExtents.end(), m_dimensionExtents.begin());
        SLB_ASSERT(CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
        validateGeometry();
    }

    const std::array<int, N>& getDimensionExtents() const noexcept { return m_dimensionExtents; }
    const int* getDimensionExtentsPointer() const noexcept { return m_dimensionExtents.data(); }
    
    /**
     * @return the total number of required data entries ('rows', lowest-order dimension) required for storage
     * given the configured geometry. This includes padding elements if applicable.
     */
    int getRequiredDataArraySize() const noexcept
    {
        if (Alignment == 0) {
            return StdArrayOperations::product(m_dimensionExtents);
        }
        
        if (N == 1) {
            return m_dimensionExtents[0];
        } else {
            return StdArrayOperations::productCapped(N-1, m_dimensionExtents) * getNumPaddedDataElementsPerRow();
        }
    }
    
    /** @return the number of required pointer entries given the configured geometry */
    int getRequiredPointerArraySize() const noexcept
    {
        return std::max(StdArrayOperations::sumOfCumulativeProductCapped(N-1, m_dimensionExtents), 1); // at least size 1
    }
    
    /**
     * Calculates the offset of where data that belongs to a specific (given index) highest-order sub-dimension starts.
     * e.g. if the highest-order dimension's extent is 2, all data for index=0 is located in the first half of
     * the **data** array and the all data for index=1 in the second half.
     */
    int getDataArrayOffsetForHighestOrderSubDim(int index) const
    {
        const int totalNumDataEntries = getRequiredDataArraySize();
        SLB_ASSERT(index >= 0 && index < m_dimensionExtents[0], "Index out of range");
        SLB_ASSERT(totalNumDataEntries % m_dimensionExtents[0] == 0, "Internal error in buffer geometry!");
        return index * (totalNumDataEntries / m_dimensionExtents[0]);
    }
    
    /**
     * Set up the supplied pointer array as a self-referencing array and point the lowest dimension
     * pointers at the supplied data array.
     *
     * @param dataArray an array of T. Size must match result given by getRequiredDataArraySize()
     * @param pointerArray an array of pointer-sized slots (void*). Size must match result given by getRequiredPointerArraySize()
     */
    template<typename T, typename std::enable_if_t<!std::is_pointer<T>::value>* = nullptr>
    void hookupPointerArrayToData(T* dataArray, T** pointerArray) const
    {
        hookupPointerArrayToData(dataArray, reinterpret_cast<void**>(pointerArray));
    }

    /** Specialization for `void*` pointerArray type */
    template<typename T, typename std::enable_if_t<!std::is_pointer<T>::value>* = nullptr>
    void hookupPointerArrayToData(T* dataArray, void** pointerArray) const
    {
        SLB_ASSERT(dataArray != nullptr, "Data array must not be null");
        SLB_ASSERT(pointerArray != nullptr, "Pointer array must not be null");

        if (N == 1) {
            storeSlot(pointerArray[0], dataArray);
            return;
        }
        
        // Intertwine pointer array: connect all pointers to itself -- skips 2 lowest-order dimensions
        int dataPointerStartOffset = hookupHigherDimPointers(pointerArray, 0, 0);
  
        // Get number of data pointers (length of 2nd-lowest dim)
        int numDataPointers = StdArrayOperations::productCapped(N-1, m_dimensionExtents);

        // Hook up pointer that point to data (second lowest-order dimension)
        for (int i=0; i < numDataPointers; ++i) {
            int offsetInDataArray = i * getNumPaddedDataElementsPerRow();
            storeSlot(pointerArray[dataPointerStartOffset + i], &dataArray[offsetInDataArray]);
        }
    }
    
private:
    /** @returns the amount of data elements in each data dimension, including potential padding ("row stride") */
    int getNumPaddedDataElementsPerRow() const
    {
        const int length = m_dimensionExtents[N-1];
        if (Alignment == 0 || N == 1 || Alignment <= ElementBytes) {
            return length; // No padding
        }
        const int elementsPerAlignment = std::max(1, Alignment / ElementBytes); // at least 1
        const int remainder = length % elementsPerAlignment;
        if (remainder == 0) {
            return length; // already aligned through geometry, no padding required
        } else {
            const int padding = elementsPerAlignment - remainder;
            SLB_ASSERT(length <= std::numeric_limits<int>::max() - padding,
                       "Data length with added padding exceeds supported index range");
            return length + padding;
        }
    }
    
    /** Ensure data and pointer table sizes fit the int-based geometry calculations. Sanity checks, basically */
    void validateGeometry() const
    {
        const int limit = std::numeric_limits<int>::max();
        const int numPaddedDataElementsPerRow = getNumPaddedDataElementsPerRow();
        
        int pointers = 0;
        int dataElements = 1;
        for (int d = 0; d < N-1; ++d) {
            const int extent = m_dimensionExtents[d];
            SLB_ASSERT(dataElements <= limit / extent, "Data buffer exceeds supported index range");
            dataElements *= extent;
            SLB_ASSERT(pointers <= limit - dataElements, "Pointer table exceeds supported index range");
            pointers += dataElements;
        }
        SLB_ASSERT(dataElements <= limit / numPaddedDataElementsPerRow, "Aligned buffer exceeds supported index range");
    }

    /** Stores a pointer into a slot via memcpy (avoids strict-aliasing violations) */
    template<typename P>
    static void storeSlot(void*& slot, P pointer) noexcept
    {
        static_assert(std::is_pointer<P>::value, "Slots can only hold pointers");
        std::memcpy(&slot, &pointer, sizeof(P));
    }
    
    int hookupHigherDimPointers(void** pointerArray, int arrayIndex, int dimIndex) const noexcept
    {
        if (dimIndex >= N-2) {
            return arrayIndex; // end recursion
        }

        int startOfNextDimension = StdArrayOperations::sumOfCumulativeProductCapped(dimIndex+1, m_dimensionExtents);
        int numPointersInThisDimension = StdArrayOperations::productCapped(dimIndex+1, m_dimensionExtents);

        for (int index = 0; index < numPointersInThisDimension; ++index) {
            int nextDimExtent = m_dimensionExtents[dimIndex + 1];
            int offset = startOfNextDimension + nextDimExtent * index;
            // hook up pointer to element of next dimension
            void** target = &pointerArray[offset];
            storeSlot(pointerArray[arrayIndex + index], target);
        }
        
        // recursive call to lower-order dimension
        arrayIndex += numPointersInThisDimension;
        return hookupHigherDimPointers(pointerArray, arrayIndex, dimIndex+1);
    }
                                                     
private:
    std::array<int, N> m_dimensionExtents;
    
};

} // namespace detail
} // namespace slb

// MARK: -------- AlignedAllocator.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer




namespace slb
{
namespace detail
{

template<typename T, std::size_t Alignment>
class AlignedAllocator
{
    // Aligment requirements & sanity checking
    static_assert(Alignment != 0 && (Alignment & (Alignment - 1)) == 0, "Alignment must be a non-zero power of two");
    static_assert(Alignment >= alignof(T), "Alignment must match element type");
    static_assert(Alignment % sizeof(T) == 0 || sizeof(T) % Alignment == 0, "Alignment and element size must be multiples");
    static constexpr std::size_t m_effectiveAlignment = Alignment < alignof(T) ? alignof(T) : Alignment;
    static_assert(m_effectiveAlignment-1 <= std::numeric_limits<std::size_t>::max() - sizeof(void*), "Alignment is too large");

public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using is_always_equal = std::true_type;
    using propagate_on_container_move_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;

    template<typename U> struct rebind {
        using other = AlignedAllocator<U, Alignment>;
    };

    AlignedAllocator() noexcept = default;
    template<typename U>
    explicit AlignedAllocator(const AlignedAllocator<U, Alignment>&) noexcept {}

    T* allocate(std::size_t count)
    {
        if (count == 0) {
            return nullptr;
        }
        if (count > max_size()) {
            std::fprintf(stderr, "Aligned allocation size overflow, cannot allocate %lu bytes!\n", count);
            fflush(stderr);
        #ifdef SLB_EXCEPTIONS_DISABLED
            std::abort();
        #else
            throw std::bad_alloc();
        #endif
        }

        const std::size_t numBytes = count * sizeof(T);
        
        // Allocate additinal room for alignment sacrifice + 1 slot for the original pointer (so we can free the memory later)
        std::size_t memSize = numBytes + (m_effectiveAlignment - 1);
        auto rawMem = static_cast<unsigned char*>(::operator new(memSize + sizeof(void*)));
        
        void* usableMemStart = rawMem + sizeof(void*); // Skip 1 slot (for 'raw' pointer)
        
        void* memArea = usableMemStart; // will be overwritten by std::align to the same as return value
        std::size_t space = memSize;    // will be decreased by std::align by the num of bytes needed to perform alignment
        void* alignedMem = std::align(m_effectiveAlignment, numBytes, memArea, space);
        SLB_ASSERT(alignedMem != nullptr, "Unable to satisfy requested alignment");
        
        unsigned char* oneSlotBeforeAlignedMem = static_cast<unsigned char*>(alignedMem) - sizeof(void*);
        std::memcpy(oneSlotBeforeAlignedMem, &rawMem, sizeof(void*)); // store original pointer
        
        return static_cast<T*>(alignedMem);
    }

    void deallocate(T* alignedMem, std::size_t) noexcept
    {
        if (alignedMem != nullptr) {
            auto storedPointerLocation = reinterpret_cast<const unsigned char*>(alignedMem) - sizeof(void*);
            unsigned char* rawMem = nullptr;
            std::memcpy(&rawMem, storedPointerLocation, sizeof(rawMem)); // retrieve original pointer
            ::operator delete(rawMem);
        }
    }

    std::size_t max_size() const noexcept
    {
        const std::size_t sacrifice = sizeof(void*) + m_effectiveAlignment - 1; // part that is 'sacrificed' to satisfy alignment
        std::size_t maxRepresentableSize = std::numeric_limits<std::size_t>::max() - sacrifice;
        maxRepresentableSize = std::min(maxRepresentableSize, static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()));
        
        return (maxRepresentableSize / sizeof(T));
    }
    
    // MARK: Hidden friends
    template<typename U, std::size_t AlignmentOther>
    friend bool operator==(const AlignedAllocator<T, Alignment>&, const AlignedAllocator<U, AlignmentOther>&) noexcept
    {
        return true;
    }
    
    template<typename U, std::size_t AlignmentOther>
    friend bool operator!=(const AlignedAllocator<T, Alignment>&, const AlignedAllocator<U, AlignmentOther>&) noexcept
    {
        return false;
    }
    
};


} // namespace detail
} // namespace slb

// MARK: -------- HyperBufferStoragePolicies.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer




namespace slb
{

template<typename T, int N, int Alignment> class StoragePolicyView; // forward declaration

/**
 *  Native memory model for HyperBuffer: full ownership of data and pointer memory.
 *  The extents of the dimensions have to be supplied during construction.
 *
 *  Memory for the pointers and the data is allocated separately, but each in a 1-dimensional block of memory, which
 *  results in only two allocations for the entire multi-dimensional data, regardless of the dimensions.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 */
template<typename T, int N, int Alignment = 0>
class StoragePolicyOwning
{
    static_assert(sizeof(T) <= static_cast<std::size_t>(std::numeric_limits<int>::max()), "Element size must fit BufferGeometry's int parameter");
    static_assert(Alignment >= 0, "Alignment must be non-negative");
    static_assert(Alignment == 0 || (Alignment > 0 && static_cast<std::size_t>(Alignment) >= alignof(T)), "Alignment must satisfy alignof(T)");
    static_assert(Alignment == 0 || (Alignment > 0 &&
                  (static_cast<std::size_t>(Alignment) % sizeof(T) == 0 || sizeof(T) % static_cast<std::size_t>(Alignment) == 0)),
                  "Alignment and element size must divide one another");
    using size_type                 = int;
    using pointer_type              = typename detail::add_pointers_to_type<T, N>::type;
    using const_pointer_type        = typename detail::add_const_pointers_to_type<T, N>::type;
    using data_storage_type         = std::conditional_t<Alignment <= 0, std::vector<T>,
                                                                         std::vector<T, detail::AlignedAllocator<T, Alignment>> >;

public:
    static constexpr bool is_flat_storage = Alignment == 0;
    static constexpr int alignment = Alignment;
    using SubBufferPolicy      = StoragePolicyView<T, N-1, Alignment>; // SubBuffers of an 'owning' are always a 'view' !
    using ConstSubBufferPolicy = StoragePolicyView<const T, N-1, Alignment>; // ... with const elements, if obtained from a const buffer
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyOwning(I... i) :
        m_bufferGeometry(i...),
        m_data(m_bufferGeometry.getRequiredDataArraySize()),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
    }
    
    /** Explicit Copy ctor */
    StoragePolicyOwning(const StoragePolicyOwning& other) :
        m_bufferGeometry(other.m_bufferGeometry),
        m_data(other.m_data),
        m_pointers(other.m_pointers.size())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
    }
    
    /** Explicit Assignment operator */
    StoragePolicyOwning& operator=(const StoragePolicyOwning& other)
    {
        if (this == &other) { return *this; }
        
        if (m_data.size() == other.m_data.size() && m_pointers.size() == other.m_pointers.size()) {
            // If both data & pointer sizes are identical, reuse storage;
            std::copy(other.m_data.begin(), other.m_data.end(), m_data.begin()); // if this throws, the original geometry remains valid
            m_bufferGeometry = other.m_bufferGeometry;
            m_bufferGeometry.hookupPointerArrayToData(m_data.data(), m_pointers.data());
            
        } else {
            StoragePolicyOwning copy(other);
            using std::swap;
            swap(m_bufferGeometry, copy.m_bufferGeometry);
            m_data.swap(copy.m_data);
            m_pointers.swap(copy.m_pointers);
        }
        
        return *this;
    }

    StoragePolicyOwning(StoragePolicyOwning&&) noexcept = default;
    StoragePolicyOwning& operator=(StoragePolicyOwning&&) noexcept = default;
    ~StoragePolicyOwning() = default;
    
    /** @return a modifiable pointer to a subdimension of the data. Since storage is flat, this is just at an offset.  */
    T* getSubDimData(size_type index)
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return getRawData(offset);
    }
    
    /** @return a read-only pointer to a subdimension of the data. Since storage is flat, this is just at an offset. */
    const T* getConstSubDimData(size_type index) const
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return &m_data[offset];
    }

    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_bufferGeometry.getDimensionExtents()[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_bufferGeometry.getDimensionExtents(); }
    const T* getFlatData() const noexcept { return m_data.data(); }
          T* getFlatData()       noexcept { return m_data.data(); }

    const_pointer_type getDataPointer_Nx() const noexcept { return reinterpret_cast<const_pointer_type>(m_pointers.data()); }
          pointer_type getDataPointer_Nx()       noexcept { return reinterpret_cast<pointer_type>(m_pointers.data()); }
              const T* getDataPointer_N1() const noexcept { return static_cast<T*>(*m_pointers.data()); }
                    T* getDataPointer_N1()       noexcept { return static_cast<T*>(*m_pointers.data()); }

private:
    /** @returns a pointer to the raw data at a given offset. */
    T* getRawData(int offset = 0)
    {
        return &m_data[offset];
    }

private:
    friend class StoragePolicyView<T, N, Alignment>;
    
    /** Handles the geometry (organization) of the data memory, enabling multi-dimensional access to it */
    detail::BufferGeometry<N, static_cast<int>(sizeof(T)), Alignment> m_bufferGeometry;
    
    /** All the data (innermost dimension) is stored in a 1D structure and access with offsets to simulate multi-dimensionality */
    data_storage_type m_data;
    
    /** All but the innermost dimensions consist of pointers only, which are stored in a 1D structure as well */
    std::vector<void*> m_pointers;
};


// ====================================================================================================================
/**
 *  A wrapper for existing HyperBuffer data in its native format, which gives it the same API, but without data ownership.
 *  The extents of the dimensions have to be supplied during construction.
 *
 *  The pre-allocated data is expected to be in a flat (one-dimensional), contiguous memory block. Pointer memory is
 *  allocated during construction and, unlike data memory, is owned by a given instance of this class.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 */
template<typename T, int N, int Alignment = 0>
class StoragePolicyView
{
    static_assert(sizeof(T) <= static_cast<std::size_t>(std::numeric_limits<int>::max()), "Element size must fit BufferGeometry's int parameter");
    static_assert(Alignment >= 0, "Alignment must be non-negative");
    static_assert(Alignment == 0 || (Alignment > 0 && static_cast<std::size_t>(Alignment) >= alignof(T)), "Alignment must satisfy alignof(T)");
    static_assert(Alignment == 0 || (Alignment > 0 &&
                  (static_cast<std::size_t>(Alignment) % sizeof(T) == 0 || sizeof(T) % static_cast<std::size_t>(Alignment) == 0)),
                  "Alignment and element size must divide one another");
    using size_type                 = int;
    using pointer_type              = typename detail::add_pointers_to_element_type<T, N>::type;
    using const_pointer_type        = typename detail::add_const_pointers_to_type<T, N>::type;
    
public:
    static constexpr bool is_flat_storage = Alignment == 0;
    static constexpr int alignment = Alignment;
    using SubBufferPolicy      = StoragePolicyView<T, N-1, Alignment>;
    using ConstSubBufferPolicy = StoragePolicyView<const T, N-1, Alignment>;
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyView(T* preAllocatedDataFlat, I... i) :
        m_bufferGeometry(i...),
        m_externalData(preAllocatedDataFlat),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        SLB_ASSERT(m_externalData != nullptr);
        SLB_ASSERT(Alignment == 0 || reinterpret_cast<std::uintptr_t>(m_externalData) % static_cast<std::uintptr_t>(Alignment) == 0,
                   "External data pointer does not satisfy requested alignment");
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
    }
    
    /** Constructor that takes an existing (owning) Buffer and creates a (non-owning) View from it */
    explicit StoragePolicyView(StoragePolicyOwning<T, N, Alignment>& owningBufferPolicy) :
        m_bufferGeometry(owningBufferPolicy.sizes()),
        m_externalData(owningBufferPolicy.getRawData()),
        m_pointers(m_bufferGeometry.getRequiredPointerArraySize())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
    }
    
    /** Explicit Copy ctor */
    StoragePolicyView(const StoragePolicyView& other) :
        m_bufferGeometry(other.m_bufferGeometry),
        m_externalData(other.m_externalData),
        m_pointers(other.m_pointers.size())
    {
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
    }
    
    /** Explicit Assignment operator */
    StoragePolicyView& operator=(const StoragePolicyView& other)
    {
        if (this == &other) { return *this; }
        
        // Resize before changing the view so a potential allocation failure leaves it unchanged.
        m_pointers.resize(other.m_pointers.size());
        m_bufferGeometry = other.m_bufferGeometry;
        m_externalData = other.m_externalData;
        m_bufferGeometry.hookupPointerArrayToData(m_externalData, m_pointers.data());
        
        return *this;
    }

    StoragePolicyView(StoragePolicyView&&) noexcept = default;
    StoragePolicyView& operator=(StoragePolicyView&&) noexcept = default;
    ~StoragePolicyView() = default;
    
    
    /** @return a modifiable pointer to a subdimension of the data. Since storage is flat, this is just at an offset. */
    T* getSubDimData(size_type index) const
    {
        const int offset = m_bufferGeometry.getDataArrayOffsetForHighestOrderSubDim(index);
        return &m_externalData[offset];
    }
    
    /** @return a read-only pointer to a subdimension of the data. Since storage is flat, this is just at an offset. */
    const T* getConstSubDimData(size_type index) const { return getSubDimData(index); }
    
    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_bufferGeometry.getDimensionExtents()[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_bufferGeometry.getDimensionExtents(); }
    const T* getFlatData() const noexcept { return m_externalData; }
          T* getFlatData()       noexcept { return m_externalData; }

    // NOTE: The pointer table has untyped (void*) storage. We're allowing access to those elements as `int*` and `const int*`
    //       which is strictly-speaking undefined behavior, but it is a practical solution that is tested extensively in CI.
    const_pointer_type getDataPointer_Nx() const noexcept { return static_cast<const_pointer_type>(static_cast<const void*>(m_pointers.data())); }
          pointer_type getDataPointer_Nx()       noexcept { return static_cast<pointer_type>(static_cast<void*>(m_pointers.data())); }
              const T* getDataPointer_N1() const noexcept { return static_cast<T*>(*m_pointers.data()); }
                    T* getDataPointer_N1()       noexcept { return static_cast<T*>(*m_pointers.data()); }
    
private:
    /** Handles the geometry (organization) of the data memory, enabling multi-dimensional access to it */
    detail::BufferGeometry<N, static_cast<int>(sizeof(T)), Alignment> m_bufferGeometry;
    
    /** Pointer to the externally-allocated data memory */
    T* m_externalData;
    
    /** All but the innermost dimensions consist of pointers only, which are stored in a 1D structure as well */
    std::vector<void*> m_pointers;
};

// ====================================================================================================================
/**
 *  A wrapper for existing multi-dimensional data (e.g. `float**`), giving it the same API as HyperBuffer. The extents
 *  of the dimensions have to be supplied during construction. Both pointer and data memory are stored externally
 *  (this class has no ownership).
 *
 *  The externally-provided pointers may refer to separate or contiguous data blocks.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3)
 *
 */
template<typename T, int N>
class StoragePolicyViewExtPointers
{
    using size_type                 = int;
    using pointer_type              = typename detail::add_pointers_to_element_type<T, N>::type;
    using const_pointer_type        = typename detail::add_const_pointers_to_type<T, N>::type;
    using subdim_pointer_type       = typename detail::remove_pointers_from_type<pointer_type, 1>::type;
    using const_subdim_pointer_type = typename detail::add_const_pointers_to_type<const T, N-1>::type;
    
public:
    static constexpr bool is_flat_storage = false;
    static constexpr int alignment = 0;
    using SubBufferPolicy      = StoragePolicyViewExtPointers<T, N-1>;
    using ConstSubBufferPolicy = StoragePolicyViewExtPointers<const T, N-1>;
    
    /** Constructor that takes the extents of the dimensions as a variable argument list */
    template<typename... I>
    explicit StoragePolicyViewExtPointers(pointer_type preAllocatedData, I... i) :
        m_dimensionExtents{static_cast<int>(i)...},
        m_externalData(preAllocatedData)
    {
        static_assert(sizeof...(I) == N, "Incorrect number of dimension extents");
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(i...), "Invalid Dimension extents");
    }
            
    /** Constructor that takes the extents of the dimensions as a std::array */
    StoragePolicyViewExtPointers(pointer_type preAllocatedData, std::array<int, N> dimensionExtents) :
        m_dimensionExtents(dimensionExtents),
        m_externalData(preAllocatedData)
    {
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** Constructor that takes the extents of the dimensions as a std::vector */
    StoragePolicyViewExtPointers(pointer_type preAllocatedData, std::vector<int> dimensionExtentsVector) :
        m_externalData(preAllocatedData)
    {
        SLB_ASSERT(dimensionExtentsVector.size() == N, "Incorrect number of dimension extents");
        std::copy(dimensionExtentsVector.begin(), dimensionExtentsVector.end(), m_dimensionExtents.begin());
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(m_dimensionExtents), "Invalid Dimension extents");
    }
    
    /** @return a modifiable pointer to a subdimension of the data */
    subdim_pointer_type getSubDimData(size_type index) const
    {
        return m_externalData[index];
    }
    
    /** @return a pointer to a subdimension of the data, with const-qualified elements and pointer levels */
    const_subdim_pointer_type getConstSubDimData(size_type index) const
    {
        return m_externalData[index];
    }

    int size(int i) const { SLB_ASSERT(i >= 0 && i < N, "Dimension index out of range"); return m_dimensionExtents[i]; }
    const std::array<int, N>& sizes() const noexcept { return m_dimensionExtents; }

    const_pointer_type getDataPointer_Nx() const noexcept { return m_externalData; }
          pointer_type getDataPointer_Nx()       noexcept { return m_externalData; }
              const T* getDataPointer_N1() const noexcept { return reinterpret_cast<const T*>(m_externalData); }
                    T* getDataPointer_N1()       noexcept { return reinterpret_cast<T*>(m_externalData); }
    
private:
    std::array<int, N> m_dimensionExtents;
    
    /** Pointer to the externally-allocated multi-dimensional data memory */
    pointer_type m_externalData;
};


} // namespace slb

// MARK: -------- ElementAccess.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer




namespace slb
{
namespace detail
{

/** Lowest level: data access */
template<typename T>
T& elementAt(T* p, int i) noexcept { return p[i]; }

/** Walks down the pointer hierarchy, one index per level. No allocation, no bounds checks (caller must check). */
template<typename P, typename... R>
decltype(auto) elementAt(P* p, int i, int j, R... rest) noexcept { return elementAt(p[i], j, rest...); }


/** Accesses an element using an index array, with bounds checking via at(). */
template<typename Buffer, typename Index, std::size_t N, std::size_t... I>
decltype(auto) elementAtIndices(Buffer& buffer, const std::array<Index, N>& indices, std::index_sequence<I...>)
{
    return buffer.at(indices[I]...);
}

/** Verifies that every index lies within [0, extent) of its dimension. Does not allocate on success. */
template<typename Index, std::size_t N, typename... I>
void checkIndices(const std::array<Index, N>& extents, Index i0, I... rest)
{
    static_assert(sizeof...(I) + 1 == N, "Incorrect number of indices");
    const std::array<Index, N> indices{{ i0, static_cast<Index>(rest)... }};
    for (std::size_t d = 0; d < N; ++d) {
        SLB_ASSERT(indices[d] >= 0 && indices[d] < extents[d], "Index out of range");
    }
}

} // namespace detail
} // namespace slb

// MARK: -------- HyperBufferIterator.hpp --------
//
//  ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
//  ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
//  ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─
//
//  © 2023-2027 Lorenz Bucher - all rights reserved
//  https://github.com/Sidelobe/HyperBuffer




namespace slb
{

template<typename T, int N, class StoragePolicy>
class HyperBuffer;

namespace detail
{

/** Forward iterator over the buffer's data values in row-major order. */
template<typename T, int N, class StoragePolicy, bool IsConst>
class FlatIterator
{
    using buffer_type = std::conditional_t<IsConst, const HyperBuffer<T, N, StoragePolicy>, HyperBuffer<T, N, StoragePolicy>>;
    template<typename, int, class, bool> friend class FlatIterator;
    friend class HyperBuffer<T, N, StoragePolicy>;

    /** Creates an iterator at the beginning or end of the buffer. */
    FlatIterator(buffer_type* buffer, bool atEnd) :
        m_buffer(buffer)
    {
        if (atEnd) {
            m_indices[0] = buffer->sizes()[0];
        }
    }

public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using pointer = std::conditional_t<IsConst, const T*, T*>;
    using reference = std::conditional_t<IsConst, const T&, T&>;

    FlatIterator() = default;

    /** Converts a mutable iterator to a const iterator. */
    template<bool B = IsConst, std::enable_if_t<B, int> = 0>
    FlatIterator(const FlatIterator<T, N, StoragePolicy, false>& other) : // NOSONAR: Iterator-to-const-iterator conversion must be implicit.
        m_buffer(other.m_buffer), m_indices(other.m_indices) {}

    // MARK: operators
    reference operator*() const
    {
        return elementAtIndices(*m_buffer, m_indices, std::make_index_sequence<N>{});
    }
    
    pointer operator->() const
    {
        return std::addressof(operator*());
    }

    FlatIterator& operator++()
    {
        for (int d = N-1; d >= 0; --d) {
            ++m_indices[d];
            if (m_indices[d] < m_buffer->sizes()[d]) {
                break;
            }
            if (d != 0) {
                m_indices[d] = 0;
            }
        }
        return *this;
    }

    FlatIterator operator++(int)
    {
        auto previous = *this;
        ++*this;
        return previous;
    }

    // MARK: Hidden friends found by argument-dependent lookup for iterator comparisons.
    template<bool Other>
    friend bool operator==(const FlatIterator& lhs, const FlatIterator<T, N, StoragePolicy, Other>& rhs)
    {
        return lhs.equals(rhs);
    }
    
    template<bool Other>
    friend bool operator!=(const FlatIterator& lhs, const FlatIterator<T, N, StoragePolicy, Other>& rhs)
    {
        return !(lhs == rhs);
    }

private:
    template<bool Other>
    bool equals(const FlatIterator<T, N, StoragePolicy, Other>& other) const
    {
        return m_buffer == other.m_buffer && m_indices == other.m_indices;
    }

    buffer_type* m_buffer = nullptr;
    std::array<int, N> m_indices{};
};

} // namespace detail
} // namespace slb

// Macros to restrict a function declaration to certain use cases, e.g. 1-dimensional, higher-dimensional, ...
#define SLB_FOR_N1 template<int M=N, std::enable_if_t<(M==1), int> = 0>
#define SLB_FOR_NX template<int M=N, std::enable_if_t<(M>1), int> = 0>
#define SLB_FOR_FLAT_STORAGE template<class P = StoragePolicy, std::enable_if_t<std::is_same<P, StoragePolicy>::value && P::is_flat_storage, int> = 0>
#define SLB_FOR_ALIGNED_STORAGE template<class P = StoragePolicy, std::enable_if_t<std::is_same<P, StoragePolicy>::value && P::is_aligned_storage, int> = 0>

// For N>1 and any number / exactly N-1 variable arguments
#define SLB_FOR_NX_V template<int M=N, typename... I, std::enable_if_t<(M>1 && sizeof...(I)<M-1), int> = 0>
#define SLB_FOR_NX_N template<int M=N, typename... I, std::enable_if_t<(M>1 && sizeof...(I)==M-1), int> = 0>

namespace slb
{

/**
 *  HyperBuffer is a container for dynamically-allocated N-dimensional datasets. The extents of the dimensions have
 *  to be supplied during construction and are not changeable afterwards.
 *
 *  - Template parameters: T=data type (e.g. float),  N=dimension (e.g. 3),
 *    StoragePolicy:
 *      -# 'Owning' (default): uses the native memory model and has full ownership of the multi-dimensional data
 *      -# 'View': same memory model as 'owning', but without ownership: uses an externally-allocated 1-D data block
 *      -# 'External Pointers View': uses externally-allocated pointers and data
 *    Optional aligned owning and view aliases are available as HyperBufferAligned<T,N,Alignment> and
 *    HyperBufferViewAligned<T,N,Alignment>.
 *
 *  - Allocation may occur during construction, assignment, and when calling subView().
 */
template<typename T, int N, class StoragePolicy = StoragePolicyOwning<T, N>>
class HyperBuffer
{
    using multidim_pointer_type       = typename detail::add_pointers_to_element_type<T, N>::type;
    using multidim_const_pointer_type = typename detail::add_const_pointers_to_type<T, N>::type;
    using subdim_pointer_type         = typename detail::remove_pointers_from_type<multidim_pointer_type, 1>::type;
    using subdim_const_pointer_type   = typename detail::remove_pointers_from_type<multidim_const_pointer_type, 1>::type;
    
public:
    using value_type = T;
    using size_type = std::size_t;
    using index_type = int;
    template<bool IsConst> using flat_iterator = detail::FlatIterator<T, N, StoragePolicy, IsConst>;
    using iterator = flat_iterator<false>;
    using const_iterator = flat_iterator<true>;
    
    /** Number of dimensions */
    static constexpr int rank() noexcept { return N; }
    /** Size of one element in bytes */
    static constexpr std::size_t elementSize() noexcept { return sizeof(T); }
    /** Configured data storage alignment in bytes (0 if not speciified) */
    static constexpr int alignment() noexcept { return StoragePolicy::alignment; }

    /** Generic Constructor that forwards all arguments to the storage policy constructor */
    template<typename... I>
    explicit HyperBuffer(I... i) : m_storage(i...) {}
    
    ~HyperBuffer() = default;
    
    // MARK: need explicit default copy/move ctors and assignment operators for this object to be fully copyable/moveable
    HyperBuffer(const HyperBuffer&) = default;
    HyperBuffer& operator=(const HyperBuffer&) = default;
    HyperBuffer(HyperBuffer&&) noexcept = default;
    HyperBuffer& operator= (HyperBuffer&&) noexcept = default;
    
    /**
     * Copy constructor from an object with a different storage policy. Enabled only Policy differs from current one
     * (to avoid hijacking the 'normal' copy constructor).
     * @attention This is dangerous. It's meant to allow a 'view' to be constructed from an 'owning' buffer only and is
     * implemented using a special ctor in the corresponding StoragePolicy.
     */
    template<typename U, int M, class AnotherStoragePolicy, typename std::enable_if_t<!std::is_same<AnotherStoragePolicy, StoragePolicy>::value, int> = 0>
    explicit HyperBuffer(HyperBuffer<U, M, AnotherStoragePolicy>& other) : m_storage(other.m_storage) {}
    
    // MARK: dimension extents -- by design, HyperBuffer uses signed types for this
    int size(index_type i) const { SLB_ASSERT(i>=0, "Index is < 0"); return m_storage.size(i); }
    const std::array<int, N>& sizes() const noexcept { return m_storage.sizes(); }
    int elementCount() const
    {
        SLB_ASSERT(detail::CompiletimeMath::areAllPositive(sizes()), "Invalid dimension extent");
        return detail::StdArrayOperations::product(sizes());
    }

    bool empty() const noexcept { return detail::CompiletimeMath::containsZero(sizes()); }
    
    // MARK: iterators
    const_iterator begin()  const noexcept { return const_iterator(this, false); }
    const_iterator cbegin() const noexcept { return begin(); }
          iterator begin()        noexcept { return iterator(this, false); }
    const_iterator end()    const noexcept { return const_iterator(this, true); }
    const_iterator cend()   const noexcept { return end(); }
          iterator end()          noexcept { return iterator(this, true); }
    
    const T& front() const { return *begin(); }
          T& front()       { return *begin(); }
    const T& back()  const { return detail::elementAtIndices(*this, lastIndices(), std::make_index_sequence<N>{}); }
          T& back()        { return detail::elementAtIndices(*this, lastIndices(), std::make_index_sequence<N>{}); }
    
    void fill(const T& value) { std::fill(begin(), end(), value); }
    
    // MARK: flatData() -- allows accessing multidimensional data as one would a contiguous array
    SLB_FOR_FLAT_STORAGE const T* flatData() const noexcept { return m_storage.getFlatData(); }
    SLB_FOR_FLAT_STORAGE       T* flatData()       noexcept { return m_storage.getFlatData(); }
    
    // MARK: data() -- raw pointer to beginning of underlying storage (pointers or data, depending on dimension)
    SLB_FOR_NX multidim_const_pointer_type data() const noexcept { return m_storage.getDataPointer_Nx(); }
    SLB_FOR_NX       multidim_pointer_type data()       noexcept { return m_storage.getDataPointer_Nx(); }
    SLB_FOR_N1           const T* data() const noexcept { return m_storage.getDataPointer_N1(); }
    SLB_FOR_N1                 T* data()       noexcept { return m_storage.getDataPointer_N1(); }
    
    // MARK: operator[] -- raw data/pointer access; returns pointer N>1, reference for N=1
    SLB_FOR_NX subdim_const_pointer_type operator[] (index_type i) const { return m_storage.getDataPointer_Nx()[i]; }
    SLB_FOR_NX       subdim_pointer_type operator[] (index_type i)       { return m_storage.getDataPointer_Nx()[i]; }
    SLB_FOR_N1                  const T& operator[] (index_type i) const { return m_storage.getDataPointer_N1()[i]; }
    SLB_FOR_N1                        T& operator[] (index_type i)       { return m_storage.getDataPointer_N1()[i]; }

    // MARK: at(...) -- Exists only for call with N parameters, returns data. Bounds-checked; allocation-free on success.
    SLB_FOR_NX_N const T& at(index_type dn, I... i) const
    {
        detail::checkIndices(sizes(), dn, i...);
        return detail::elementAt(m_storage.getDataPointer_Nx(), dn, static_cast<int>(i)...);
    }
    SLB_FOR_NX_N T& at(index_type dn, I... i)
    {
        detail::checkIndices(sizes(), dn, i...);
        return detail::elementAt(m_storage.getDataPointer_Nx(), dn, static_cast<int>(i)...);
    }
    SLB_FOR_N1 const T& at(index_type i) const
    {
        detail::checkIndices(sizes(), i);
        return m_storage.getDataPointer_N1()[i];
    }
    SLB_FOR_N1 T& at(index_type i)
    {
        detail::checkIndices(sizes(), i);
        return m_storage.getDataPointer_N1()[i];
    }
    
    // MARK: subView(...) -- returns <T,N-1> instance
    // A subview of a const buffer has const elements (HyperBuffer<const T, ...>)
    SLB_FOR_NX_V decltype(auto) subView(index_type dn, I... i) const { return createConstSubBuffer(dn).subView(i...); } // recursive call
    SLB_FOR_NX   decltype(auto) subView(index_type dn)         const { return createConstSubBuffer(dn); }
    SLB_FOR_NX_V decltype(auto) subView(index_type dn, I... i)       { return createSubBuffer(dn).subView(i...); } // recursive call
    SLB_FOR_NX   decltype(auto) subView(index_type dn)               { return createSubBuffer(dn); }
    
private:
    std::array<index_type, N> lastIndices() const noexcept
    {
        std::array<index_type, N> indices{};
        for (index_type d = 0; d < N; ++d) indices[d] = sizes()[d] - 1;
        return indices;
    }

    HyperBuffer<T, N-1, typename StoragePolicy::SubBufferPolicy> createSubBuffer(index_type index)
    {
        SLB_ASSERT(index >= 0 && index < this->size(0), "Index out of range");
        auto subViewData = m_storage.getSubDimData(index);
        std::array<int, N-1> subViewDims = detail::StdArrayOperations::shaveOffFirstElement(sizes());
        return HyperBuffer<T, N-1, typename StoragePolicy::SubBufferPolicy>(subViewData, subViewDims);
    }
    
    HyperBuffer<const T, N-1, typename StoragePolicy::ConstSubBufferPolicy> createConstSubBuffer(index_type index) const
    {
        SLB_ASSERT(index >= 0 && index < this->size(0), "Index out of range");
        auto subViewData = m_storage.getConstSubDimData(index);
        std::array<int, N-1> subViewDims = detail::StdArrayOperations::shaveOffFirstElement(sizes());
        return HyperBuffer<const T, N-1, typename StoragePolicy::ConstSubBufferPolicy>(subViewData, subViewDims);
    }
    
private:
    // Allow instances with other template arguments to access private members
    template<typename U, int M, class AnotherStoragePolicy> friend class HyperBuffer;
    StoragePolicy m_storage;
    
};

// MARK: Aliases (for convenience)

template<typename T, int N>
using HyperBufferView = HyperBuffer<T, N, StoragePolicyView <T, N>>;

template<typename T, int N>
using HyperBufferViewExtPointers = HyperBuffer<T, N, StoragePolicyViewExtPointers <T, N>>;

namespace detail
{
template<typename T, int N, int Alignment>
struct AlignedStorageSelection
{
    static_assert(Alignment > 0 && (Alignment & (Alignment - 1)) == 0, "Alignment must be a non-zero power of two");
    static_assert(Alignment > 0 && static_cast<std::size_t>(Alignment) >= alignof(T), "Alignment must match element type");
    static_assert(Alignment > 0 && (static_cast<std::size_t>(Alignment) % sizeof(T) == 0 ||
                                   sizeof(T) % static_cast<std::size_t>(Alignment) == 0), "Alignment and element size must be multiples");
    using Owning = StoragePolicyOwning<T, N, Alignment>;
    using View = StoragePolicyView<T, N, Alignment>;
};
} // namespace detail

template<typename T, int N, int Alignment>
using HyperBufferAligned = HyperBuffer<T, N, typename detail::AlignedStorageSelection<T, N, Alignment>::Owning>;

template<typename T, int N, int Alignment>
using HyperBufferViewAligned = HyperBuffer<T, N, typename detail::AlignedStorageSelection<T, N, Alignment>::View>;

} // namespace slb

// These helper macros are only needed within the class definition above
#undef SLB_FOR_N1
#undef SLB_FOR_NX
#undef SLB_FOR_NX_V
#undef SLB_FOR_NX_N
#undef SLB_FOR_ALIGNED_STORAGE
