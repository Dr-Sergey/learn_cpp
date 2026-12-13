# Use `<stdfloat>` extended floating-point types (C++23)

**Category:** Numerics and Floating Point  
**Standard:** C++23  
**Reference:** <https://en.cppreference.com/w/cpp/types/floating-point>  

---

## Topic Overview

`float`, `double` and `long double` say nothing precise about their format. `long double` in particular is 64-bit on MSVC, 80-bit x87 extended on x86 Linux, and 128-bit on some other platforms. C++23 (P1467) adds *optional* fixed-format types in `<stdfloat>`, each with its own literal suffix:

| Type | Format | Precision (bits) | Literal suffix | Feature-test macro |
| --- | --- | --- | --- | --- |
| `std::float16_t` | IEEE binary16 | 11 | `f16` | `__STDCPP_FLOAT16_T__` |
| `std::float32_t` | IEEE binary32 | 24 | `f32` | `__STDCPP_FLOAT32_T__` |
| `std::float64_t` | IEEE binary64 | 53 | `f64` | `__STDCPP_FLOAT64_T__` |
| `std::float128_t` | IEEE binary128 | 113 | `f128` | `__STDCPP_FLOAT128_T__` |
| `std::bfloat16_t` | "brain float" | 8 | `bf16` | `__STDCPP_BFLOAT16_T__` |

They are distinct types even when they have the same format as a standard type. `std::float32_t` is not `float`, so overloads and templates see them as different. They are optional: an implementation provides each one only if the hardware or software support exists. GCC 13+ (with libstdc++) supports all five on x86-64. MSVC does not provide them yet.

`bfloat16_t` deserves a note. It keeps `float`'s 8-bit exponent (so the same range) but only 8 bits of precision. That makes conversion to and from `float` trivial, which is why machine-learning hardware uses it.

### Conversion rules

The new types change how implicit conversions work. A conversion is implicit only if it cannot lose precision or range, based on each type's *conversion rank*:

```cpp
std::float16_t h = 1.5f16;
float f = h;                 // OK: widening, float can hold every float16 value
std::float16_t h2 = f;       // error: narrowing needs an explicit cast
std::float16_t h3 = static_cast<std::float16_t>(f);   // OK
std::bfloat16_t b = h;       // error: neither type can represent all of the other's values
```

This is stricter than the old rule for `double` to `float`, which is implicit even though it loses precision. Mixed arithmetic also follows ranks: `float16_t + float` is computed in `float`.

---

## Self-Assessment

### Q1: Use the types when the extension is available, and fall back otherwise

Because the types are optional, portable code tests the feature macros:

<!-- compile: needs C++23 <stdfloat> (GCC 13+; not in the MSVC STL) -->
```cpp
#include <cstdio>
#include <limits>
#include <stdfloat>

#if defined(__STDCPP_FLOAT16_T__)
using half = std::float16_t;
#else
using half = float;   // fallback: same API, more precision than needed
#endif

int main() {
    half h = static_cast<half>(1.0f / 3.0f);
    std::printf("digits: %d, epsilon: %g, max: %g\n",
                std::numeric_limits<half>::digits,
                double(std::numeric_limits<half>::epsilon()),
                double(std::numeric_limits<half>::max()));
    std::printf("1/3 stored as half: %.10f\n", double(h));
}
// Output (GCC 13+, x86-64):
// digits: 11, epsilon: 0.000976562, max: 65504
// 1/3 stored as half: 0.3332519531
```

Half precision has only about 3 decimal digits and a maximum of 65504. It is a storage and transfer format for large arrays (textures, model weights, sensor data), not a type for general computation.

### Q2: Why can't `std::float32_t` simply be a typedef for `float`?

Because the language needs to tell them apart. If `std::float32_t` were just `float`, then `f32` literals, the stricter conversion rules and overloads on the new types would all behave exactly like the old ones. As distinct types:

- `void f(float); void f(std::float32_t);` are two different overloads.
- `std::is_same_v<std::float32_t, float>` is `false`, even though their `numeric_limits` are identical.
- Generic code using `std::floating_point` accepts all of them, since the concept covers extended floating-point types too.

This mirrors how `char`, `signed char` and `unsigned char` are three distinct types with overlapping representations.

### Q3: How do `std::format`, `<cmath>` and `std::numeric_limits` treat the new types?

They support all extended floating-point types that the implementation provides:

<!-- compile: needs C++23 <stdfloat> (GCC 13+; not in the MSVC STL) -->
```cpp
#include <cmath>
#include <format>
#include <iostream>
#include <stdfloat>

int main() {
    std::float128_t x = 2.0f128;
    std::float128_t r = std::sqrt(x);           // <cmath> overloads for float128_t
    std::cout << std::format("{:.30f}\n", r);   // formatted at full precision
    std::cout << std::format("{}\n", std::numeric_limits<std::float128_t>::digits);
}
// Output (GCC 13+, x86-64):
// 1.414213562373095048801688724210
// 113
```

`std::float128_t` is the first portable way to get quad precision in standard C++. On x86-64 it is implemented in software, so it is roughly 10-100 times slower than `double`. Use it for the few calculations where `double` runs out of digits, such as verifying a `double` algorithm or accumulating long sums.

---

## Notes

- The types are optional. Always guard with `__STDCPP_FLOAT16_T__` and friends, or `#if __has_include(<stdfloat>)` for the header itself.
- `long double` is not portable: 64, 80 or 128 bits depending on the platform. Use `std::float128_t` when you need a known wider format.
- Converting `float` to `std::float16_t` or `std::bfloat16_t` needs an explicit cast, because it can lose precision or range.
- The `f16`, `bf16`, `f32`, `f64` and `f128` literal suffixes are only available when the matching type exists.
