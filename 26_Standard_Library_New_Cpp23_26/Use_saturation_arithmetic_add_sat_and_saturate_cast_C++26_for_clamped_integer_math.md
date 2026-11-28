# Use saturation arithmetic (add_sat, saturate_cast) C++26 for clamped integer math

**Category:** Standard Library New Cpp23 26  
**Standard:** C++26 (P0543)  
**Reference:** <https://en.cppreference.com/w/cpp/numeric/add_sat>  

---

## Topic Overview

When integer arithmetic overflows, there are three useful behaviours: **wrap** around (what unsigned types do, and what signed types do with `-fwrapv`), **report** the overflow (C23's `ckd_add` and the compiler overflow builtins), or **saturate**: clamp the result to the largest or smallest representable value. Saturation is what you want when a value has a physical range: pixel intensities, audio samples, sensor readings, counters that must not wrap back to zero. Brightening a nearly white pixel should give white, not black.

C++26 adds saturating operations to `<numeric>`:

| Function | Result | Example |
| --- | --- | --- |
| `std::add_sat(x, y)` | `x + y`, clamped to the range of `T` | `add_sat<int8_t>(100, 100)` is `127` |
| `std::sub_sat(x, y)` | `x - y`, clamped | `sub_sat<uint8_t>(10, 20)` is `0` |
| `std::mul_sat(x, y)` | `x * y`, clamped | `mul_sat<int16_t>(300, 300)` is `32767` |
| `std::div_sat(x, y)` | `x / y`; only `min / -1` overflows, and gives `max` | `div_sat(INT_MIN, -1)` is `INT_MAX` |
| `std::saturate_cast<R>(x)` | `x` converted to `R`, clamped to `R`'s range | `saturate_cast<uint8_t>(300)` is `255` |

All are `constexpr` and `noexcept`, and work on the standard and extended integer types, but not on `bool` or the character types. Both arguments must have the **same type** `T`: unlike the built-in operators, they do not promote, which is the point. `div_sat` by zero is undefined, as ordinary division is.

Library support: libstdc++ 14 and libc++ 18 provide them; test `__cpp_lib_saturation_arithmetic >= 202311L`. On older compilers, the reference implementation below has the same behaviour.

---

## Self-Assessment

### Q1: Show the results, and the promotion trap they avoid

With a C++26 library the calls are direct:

<!-- compile: needs C++26 saturation arithmetic in <numeric> (libstdc++ 14, libc++ 18) -->
```cpp
#include <cstdint>
#include <cstdio>
#include <numeric>

int main() {
    std::uint8_t pixel = 250;
    pixel = std::add_sat<std::uint8_t>(pixel, 10);      // 255, not 4
    std::int16_t sample = std::saturate_cast<std::int16_t>(40'000);   // 32767
    std::printf("%d %d\n", pixel, sample);
}
```

To make the semantics concrete on any GCC or Clang, here is a reference implementation built on the compilers' overflow builtins, with the same results as the standard functions:

```cpp
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <type_traits>
#include <utility>

// Reference versions with the semantics of C++26 std::add_sat, std::sub_sat,
// std::mul_sat and std::saturate_cast (GCC/Clang: they use the overflow builtins).
template <std::integral T>
    requires(!std::same_as<T, bool> && !std::same_as<T, char>)
constexpr T add_sat(T x, T y) noexcept {
    T r;
    if (!__builtin_add_overflow(x, y, &r)) return r;
    if constexpr (std::is_signed_v<T>)
        return y < 0 ? std::numeric_limits<T>::min() : std::numeric_limits<T>::max();
    else
        return std::numeric_limits<T>::max();
}
template <std::integral T>
    requires(!std::same_as<T, bool> && !std::same_as<T, char>)
constexpr T sub_sat(T x, T y) noexcept {
    T r;
    if (!__builtin_sub_overflow(x, y, &r)) return r;
    if constexpr (std::is_signed_v<T>)
        return y > 0 ? std::numeric_limits<T>::min() : std::numeric_limits<T>::max();
    else
        return 0;
}
template <std::integral T>
    requires(!std::same_as<T, bool> && !std::same_as<T, char>)
constexpr T mul_sat(T x, T y) noexcept {
    T r;
    if (!__builtin_mul_overflow(x, y, &r)) return r;
    if constexpr (std::is_signed_v<T>)
        return (x < 0) != (y < 0) ? std::numeric_limits<T>::min() : std::numeric_limits<T>::max();
    else
        return std::numeric_limits<T>::max();
}
template <std::integral R, std::integral T>
constexpr R saturate_cast(T x) noexcept {
    if (std::cmp_less(x, std::numeric_limits<R>::min())) return std::numeric_limits<R>::min();
    if (std::cmp_greater(x, std::numeric_limits<R>::max())) return std::numeric_limits<R>::max();
    return static_cast<R>(x);
}

static_assert(add_sat<std::int8_t>(100, 100) == 127);
static_assert(sub_sat<std::uint8_t>(10, 20) == 0);
static_assert(saturate_cast<std::uint8_t>(-5) == 0);

int main() {
    std::int8_t a = 100, b = 100;
    std::uint8_t dark = 10, step = 20;
    std::printf("add_sat<int8_t>(100, 100)     = %d\n", add_sat(a, b));
    std::printf("add_sat<int8_t>(-100, -100)   = %d\n", add_sat<std::int8_t>(-100, -100));
    std::printf("sub_sat<uint8_t>(10, 20)      = %d\n", sub_sat(dark, step));
    std::printf("mul_sat<int16_t>(300, 300)    = %d\n", mul_sat<std::int16_t>(300, 300));
    std::printf("mul_sat<int16_t>(-300, 300)   = %d\n", mul_sat<std::int16_t>(-300, 300));
    std::printf("saturate_cast<uint8_t>(300)   = %d\n", saturate_cast<std::uint8_t>(300));
    std::printf("saturate_cast<int8_t>(-1000)  = %d\n", saturate_cast<std::int8_t>(-1000));
    std::printf("saturate_cast<uint32_t>(-1)   = %u\n", saturate_cast<std::uint32_t>(-1));

    // The trap saturation does not fix: integer promotion
    std::uint8_t p = 200, q = 100;
    auto wrong = p + q;                       // int 300: no overflow happens at all
    std::uint8_t stored = p + q;              // 300 converted to uint8_t: 44
    std::printf("p + q = %d (type int), stored in uint8_t = %d, add_sat(p, q) = %d\n",
                wrong, stored, add_sat(p, q));
}
```

Output (identical with clang 19 and GCC 11):

```text
add_sat<int8_t>(100, 100)     = 127
add_sat<int8_t>(-100, -100)   = -128
sub_sat<uint8_t>(10, 20)      = 0
mul_sat<int16_t>(300, 300)    = 32767
mul_sat<int16_t>(-300, 300)   = -32768
saturate_cast<uint8_t>(300)   = 255
saturate_cast<int8_t>(-1000)  = -128
saturate_cast<uint32_t>(-1)   = 0
p + q = 300 (type int), stored in uint8_t = 44, add_sat(p, q) = 255
```

The last line is why the functions take two arguments of the same type and do not promote. With built-in operators, `uint8_t + uint8_t` is computed in `int`, so the addition itself never overflows; the damage happens silently when the result is stored back into the narrow type (300 becomes 44). `add_sat` works in the operand type and clamps. `saturate_cast<uint32_t>(-1)` is the conversion counterpart: a plain cast gives 4294967295, the saturating one gives 0.

### Q2: When should you saturate, and when should you detect overflow instead?

- **Saturate** when the clamped value is the right answer: image and audio processing, fixed-point DSP, UI coordinates, rate counters. Hardware agrees: SIMD instruction sets have saturating adds (`_mm_adds_epu8`, NEON `vqadd`), and compilers can turn simple saturating loops into them (see Q3).
- **Detect and report** when an overflowed value would be *wrong*, not just clipped: sizes, indices, money, anything that feeds an allocation or a security decision. A saturated allocation size is still a bug, just a different one. Use `ckd_add` (C23 `<stdckdint.h>`) or `__builtin_add_overflow` there, and handle the error.
- **Wrap** only when modular arithmetic is the specification: hashes, checksums, sequence numbers. Use unsigned types for it, where wrapping is defined.

For signed types without saturation or detection, overflow is undefined behaviour, so leaving it to chance is never the right choice.

### Q3: How do you saturate in a loop over pixels, and is it fast?

<!-- compile: needs C++26 saturation arithmetic in <numeric> (libstdc++ 14, libc++ 18) -->
```cpp
#include <cstdint>
#include <numeric>
#include <span>

// Brighten an 8-bit grayscale image without wrapping white pixels to black
void brighten(std::span<std::uint8_t> pixels, std::uint8_t amount) {
    for (auto& p : pixels)
        p = std::add_sat(p, amount);
}
```

Written this way, the loop has no branches in the source, and an optimizing compiler can recognise the pattern: compiled with the reference `add_sat` from Q1, clang 19 at `-O2` turned the loop into `paddusb`, the x86 SSE2 instruction that adds 16 bytes with unsigned saturation at once. GCC 11 at `-O3` did not vectorize it, so check the generated code if the loop is hot. The equivalent hand-written version, `p = (p > 255 - amount) ? 255 : p + amount;`, is easy to get wrong (an off-by-one in the comparison, or a comparison done in `int` with the wrong sign) and is the code this facility replaces.

---

## Notes

- The functions are defined for the signed and unsigned integer types, from `signed char` to `unsigned long long`, but not for `bool`, `char`, `char8_t`, `char16_t`, `char32_t` or `wchar_t`.
- `saturate_cast` is integer-to-integer only. Converting a `double` to an integer type with clamping still needs `std::clamp` first, and a NaN check.
- See also: checked arithmetic with `ckd_add` and the overflow builtins in the Safety and Security section, and why signed overflow is undefined in the Undefined Behavior section.
