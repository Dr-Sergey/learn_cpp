# Use std::constant_wrapper (C++26) to pass compile-time constants as values

**Category:** Standard Library New Cpp23 26  
**Standard:** C++26 (P2781)  
**Reference:** <https://wg21.link/P2781>  

---

## Topic Overview

A function parameter is never a constant expression. Even if you call `f(16)` with a literal, inside `f` the parameter is a run-time value, so it cannot be a template argument, an array size, or the condition of `if constexpr`. The traditional way to pass a constant *through* a function is to encode it in a type, most often `std::integral_constant<int, 16>`, and let the function read `T::value`.

C++26's `std::constant_wrapper` is a better version of that idea, with two improvements:

- **A short spelling.** `std::cw<16>` is a variable template whose value is a `std::constant_wrapper<16>`. Since its template parameter is a value of any structural type, it works for `int`, `double`, enums and literal class types alike. Compare `std::integral_constant<std::size_t, 16>{}`.
- **Operators that stay constant.** Arithmetic, comparison and other operators on constant wrappers return constant wrappers. `std::cw<2> + std::cw<3>` has type `std::constant_wrapper<5>`, so computations on constants keep their compile-time nature through generic code. A `constant_wrapper` also converts implicitly to its value when a plain value is needed.

The main users are library APIs that want to accept "a value, or a value known at compile time" through the same parameter and specialize on the latter. C++26's `std::submdspan`, for example, accepts `std::cw<N>` slice arguments to produce static extents.

---

## Self-Assessment

### Q1: Write a function that behaves differently for compile-time and run-time sizes

One generic function can return a `std::array` when the size is a compile-time constant, and a `std::vector` otherwise:

<!-- compile: needs C++26 std::constant_wrapper (libstdc++ 16, libc++ 23) -->
```cpp
#include <array>
#include <cstddef>
#include <iostream>
#include <type_traits>
#include <utility>
#include <vector>

template <class Size>
auto make_buffer(Size n) {
    if constexpr (requires { Size::value; })
        return std::array<int, Size::value>{};          // size known at compile time
    else
        return std::vector<int>(n);                       // size only known at run time
}

int main() {
    auto fixed   = make_buffer(std::cw<16>);              // std::array<int, 16>
    auto dynamic = make_buffer(std::size_t{16});          // std::vector<int>

    std::cout << std::is_same_v<decltype(fixed), std::array<int, 16>> << ' '
              << std::is_same_v<decltype(dynamic), std::vector<int>> << '\n';
    std::cout << sizeof(fixed) << " bytes inline\n";
}
// Output:
// 1 1
// 64 bytes inline
```

The same pattern worked with `std::integral_constant`, but callers had to write `std::integral_constant<std::size_t, 16>{}`. The short `std::cw<16>` is what makes it pleasant enough for public APIs.

### Q2: Show that arithmetic on constant wrappers stays at compile time

The operators are defined so that combining wrappers produces another wrapper holding the result:

<!-- compile: needs C++26 std::constant_wrapper (libstdc++ 16, libc++ 23) -->
```cpp
#include <type_traits>
#include <utility>

constexpr auto rows = std::cw<4>;
constexpr auto cols = std::cw<8>;
constexpr auto cells = rows * cols;                       // still a constant_wrapper

static_assert(std::is_same_v<decltype(cells), const std::constant_wrapper<32>>);
static_assert(cells == 32);                               // converts to its value
static_assert(std::is_same_v<decltype(std::cw<42> - std::cw<13u>),
                             std::constant_wrapper<29u>>); // usual arithmetic conversions apply

int buffer[cells];                                        // usable as an array bound

int main() { return sizeof(buffer) / sizeof(int) == 32 ? 0 : 1; }
```

With `std::integral_constant`, `rows * cols` converts both operands to `int` and produces a plain run-time `int` (a constant only if the context happens to be `constexpr`). Code receiving it as a function parameter would have lost the compile-time value.

### Q3: How is this different from a non-type template parameter?

A template parameter gives the function a constant directly, but forces a different calling syntax and cannot be deduced from an ordinary argument:

| Approach | Call | Inside the function | Works with run-time values too |
| --- | --- | --- | --- |
| NTTP: `template <int N> void f()` | `f<16>()` | `N` is constant | No, separate function needed |
| `std::integral_constant` parameter | `f(std::integral_constant<int, 16>{})` | `decltype(n)::value` | Yes, one generic parameter |
| `std::constant_wrapper` parameter | `f(std::cw<16>)` | `n.value`, or use `n` directly | Yes, one generic parameter |

`constant_wrapper` lets one function template accept both `f(std::cw<16>)` and `f(n)` and specialize with `if constexpr`. That is the design library authors want for APIs like `mdspan` extents, SIMD widths and fixed-size buffers.

---

## Notes

- `std::cw<V>` requires `V` to be usable as a non-type template argument: integers, enumerators, pointers to static objects, floating-point values and literal class types with public members.
- A `constant_wrapper` converts implicitly to its value type, so it can be passed to functions that expect a plain `int` or `double`.
- The design changed late in the C++26 cycle (string support was adjusted by a follow-up defect report), so check your standard library's documentation for the exact set of supported value types.
- Feature-test macro: `__cpp_lib_constant_wrapper`.
