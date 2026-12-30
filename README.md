```
 ╦ ╦┬ ┬┌─┐┌─┐┬─┐  ╔╗ ┬ ┬┌─┐┌─┐┌─┐┬─┐
 ╠═╣└┬┘├─┘├┤ ├┬┘  ╠╩╗│ │├┤ ├┤ ├┤ ├┬┘
 ╩ ╩ ┴ ┴  └─┘┴└─  ╚═╝└─┘└  └  └─┘┴└─

```

### A C++14 container to manage rectangular N-dimensional data efficiently and safely.

![](https://img.shields.io/github/license/Sidelobe/Hyperbuffer)
![](https://img.shields.io/badge/C++14-header--only-blue.svg?style=flat&logo=c%2B%2B)
![](https://img.shields.io/badge/dependencies-STL_only-blue)

This container was designed (specifically for C++14) to hold dynamically-allocated N-dimensional datasets in memory and provide convenient access to it, while minimizing performance/memory overhead as well as using a single allocation for all the data.

![](https://img.shields.io/badge/branch-main-blue)
[![Build & Test HyperBuffer](https://github.com/Sidelobe/HyperBuffer/actions/workflows/workflow.yml/badge.svg)](https://github.com/Sidelobe/HyperBuffer/actions/workflows/workflow.yml)

[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=Sidelobe_HyperBuffer&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=Sidelobe_MemorySentinel)
[![Bugs](https://sonarcloud.io/api/project_badges/measure?project=Sidelobe_HyperBuffer&metric=bugs)](https://sonarcloud.io/summary/new_code?id=Sidelobe_HyperBuffer)
[![Code Smells](https://sonarcloud.io/api/project_badges/measure?project=Sidelobe_HyperBuffer&metric=code_smells)](https://sonarcloud.io/summary/new_code?id=Sidelobe_HyperBuffer)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=Sidelobe_HyperBuffer&metric=coverage)](https://sonarcloud.io/summary/new_code?id=Sidelobe_HyperBuffer)
[![Duplicated Lines (%)](https://sonarcloud.io/api/project_badges/measure?project=Sidelobe_HyperBuffer&metric=duplicated_lines_density)](https://sonarcloud.io/summary/new_code?id=Sidelobe_HyperBuffer)	

### Usage Example
```cpp
HyperBuffer<float, 2> buffer2D (2, 5);

float element01 = buffer2D[0][1];
float element14 = buffer2D.at(1, 4); // alternative to []
float** rawPointer = buffer2D.data();
float* outerDimension0 = buffer2D[0];

HyperBufferView<float, 1> subView = buffer2D.subView(1);
float* outerDimension1 = subView.data();

// Any number of dimensions
HyperBuffer<int, 8> buffer8D (3, 4, 3, 1, 6, 256, 11, 7); 

// Wrapper for existing multi-dimensional data (zero dynamic memory allocation!)
float bufferL[]{ 0.1f, 0.2f, 0.3f };  float bufferR[]{ -0.1f, -0.2f, -0.3f };
float* stereoBuffer[2] = { bufferL, bufferR };
HyperBufferViewExtPointers<float, 2> wrapper(stereoBuffer, 2, 3);
wrapper[0][1] = 0.22f; // access left channel, second sample

wrapper.fill(0.0f);
for (float& sample : wrapper) {
    sample += 0.5f; // row-major, last index fastest
}
auto count = wrapper.elementCount();          // total number elements over all dims
float* contiguous = buffer2D.flatData();      // not available on HyperBufferViewExtPointers
```

### Requirements / Compatibility

 - C++14, STL only
 - Compiled & Tested with:
 	- Linux / macos / Windwos
 	- GCC, Clang and MSVC
 	- `x86_64` and `arm64` architectures

## Design paradigms:

HyperBuffer is designed as a multi-dimensional counterpart to `std::array` and/or `std::vector`. However, it differs from said standard library classes on the 'points of commitment', i.e. the point in time at which certain parameters have to be specified (and cannot be changed afterwards):

|                          | `HyperBuffer`           | `std::array` | `std::vector` |
|--------------------------|:-----------------------:|:------------:|:------------:|
| element data type (T)    | compile-time            | compile-time | compile-time |
| number of dimensions (N) | compile-time            | = 1          | = 1          |
| extent of dimensions     | construction-time       | compile-time | run-time     |

`HyperBuffer` is thus a non-resizable container like `std::array`, however in contrast, the extent of the dimensions **can** be specified at runtime. Assignment can replace the shape and allocate.

>**Note**: For the time being, dimensions are constrained to be uniform, i.e. each 'slice' in a given dimension has equal length and data type.

Design choices were carefully weighed with the following prime directive in mind: avoid dynamic memory allocation as much as possible. This is crucial in realtime environments with a strict need for deterministic behaviour (e.g. audio processing threads). 

Thanks to the chosen memory model, the entire data and pointer memory is each **allocated in a single call** (cf. documentation in [Design Details](docu/HyperBuffer%20Design%20Details.md)), thereby avoiding memory fragmentation / churn. Construction, assignment, and contiguous `subView()` creation can allocate.

> **Portability note:** To keep the pointer table in a single allocation regardless of the number of dimensions, `HyperBuffer`, `HyperBufferView` and the aligned variants deliberately rely on behaviour that standard C++ does not guarantee. Our tests exercise this memory layout across the compilers, architectures and build configurations listed above, helping us detect incompatibilities should they arise. **So please run tests with your toolchain before using ;-)**

### Data Storage & Ownership Variants

`HyperBuffer` comes in 3 incarnations, plus two aligned variants, that use different levels of ownership on the data. In multi-dimensional structures, we can differentiate between the memory required to store the pointers.

|                     | ownership                                | use case                                                                                              |
|---------------------|------------------------------------------|-------------------------------------------------------------------------------------------------------|
| `HyperBuffer`       | owns/allocates pointers & data                     | Storing multi-dimensional data and providing a simple and safe API to it.                                                                                                      |
| `HyperBufferView`   | owns pointers, externally-allocated data | View for existing data in the HyperBuffer memory format (contiguous 1D memory) - e.g. a view to a sub-dimension of `HyperBuffer`                                                                          |
| `HyperBufferViewExtPointers` | externally-allocated pointers & data | Wrapper for existing multi-dimensional data (e.g. `float**`), whether contiguous or not; gives it the same API as `HyperBuffer` |

Furthermore, `HyperBufferAligned` and `HyperBufferViewAligned` are aligned variants of their respective incarnations. There is no aligned variant of the external-pointers view.

>**Note**: Behaviour on copy & move: `HyperBuffer` copies/moves the data like a normal object with data ownership. When copying `HyperBufferViewExtPointers` and `HyperBufferView`, however, the data is not duplicated - the copy references the original data as well.

### API features & Memory Management:

In addition to information about the geometry (dimensions and extent thereof), the API has several ways of accessing data:

| function    | description   | return value       | `HyperBuffer`  | `HyperBufferView` | `HyperBufferViewExtPointers` |
|-------------|---------------|--------------------|----------------|:---------------:|:--------------:|
| `.data()` | access the start of highest dimension of the data | raw pointer (e.g. `float***`) | non-allocating | non-allocating  | non-allocating |
| `.flatData()` | access the first data element in contiguous storage (if available) | pointer to 1D data | non-allocating | non-allocating | unavailable |
| `operator[.]` | access the N-1 sub-dimension at the given index; can be chained: `h[3][0][6]` | raw pointer  (e.g. `float**`); data value reference if `N==1` | non-allocating | non-allocating  | non-allocating |
| `at(...)` | bounds-checked scalar access (N arguments). _Allocation can happen on out-of-bounds_ | data value reference (e.g. `float&`) | non-allocating | non-allocating  | non-allocating |
| `subView(...)` | access data in any dimension (variable-length argument) | N-x view to the data; elements are `const` if called on a `const` buffer | **allocating** | **allocating**  | non-allocating |
| `begin()`, `end()`, `cbegin()`, `cend()` | forward iteration over scalars in row-major order | iterator | non-allocating | non-allocating | non-allocating |
| `elementCount()`, `empty()` | scalar count and whether any extent is zero | count / bool | non-allocating | non-allocating | non-allocating |
| `front()`, `back()`, `fill(value)` | access endpoints or fill all scalars | reference / void | non-allocating | non-allocating | non-allocating |

The iterators are forward iterators, not random-access iterators; use `flatData()` and `elementCount()` for algorithms such as `std::sort` on contiguous storage. `data()` retains its original pointer-table meaning for dimensions greater than one. The product returned by `elementCount()` must fit in an `int`; overflow is not checked. Valid constructed extents are positive, so valid constructed buffers are non-empty; `front()` and `back()` require a non-empty buffer.

`elementCount()` returns an `int`, while `index_type` (`int`) names dimension indices and coordinates, preserving signed bounds checks.

The aligned aliases retain the same API, except that `flatData()` is unavailable because the data may contain inter-row padding.

Further guarantees:

* accessing data, iteration and `fill()` do not themselves allocate (element operations may allocate)
* dynamic allocation-free move() semantics
* optional compile-time alignment of the base data pointer and every innermost row

### Extensibility: Custom storage policies

You can supply your own storage policy as the third template parameter:

```cpp
// MyStoragePolicy is a user-defined policy for int, 2D
slb::HyperBuffer<int, 2, MyStoragePolicy> buffer(3, 5);
```

The construction arguments are passed to the policy constructor. The policy manages the storage (owned or external) and supplies `size(i)`, `sizes()`, and const/non-const pointer access through `getDataPointer_N1()` or `getDataPointer_Nx()`, as appropriate for the dimension. It also defines `SubBufferPolicy` and `getSubDimData(i)` for `subView()`.

The policy's `is_flat_storage` property determines whether `flatData()` is available. If it is `true`, the policy must provide const and non-const `getFlatData()` accessors.

The policy must also define `static constexpr int alignment`, the configured storage alignment in bytes (`0` meaning no configured alignment). `HyperBuffer::alignment()` returns it; policies lacking this member no longer compile when `alignment()` is used.
