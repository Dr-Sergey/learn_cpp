# Understand IEEE 754: representation, rounding, NaN, signed zero, and subnormals

**Category:** Numerics and Floating Point  
**Standard:** C++11, C++20 (C++20 for `std::bit_cast`)  
**Reference:** <https://en.cppreference.com/w/cpp/types/numeric_limits>  

---

## Topic Overview

On every mainstream platform, `float` and `double` are IEEE 754 binary32 and binary64 numbers. (`std::numeric_limits<double>::is_iec559` tells you for sure.) Each value is stored as three bit fields:

| Type | Sign | Exponent | Fraction (mantissa) | Exponent bias | Decimal digits |
| --- | --- | --- | --- | --- | --- |
| `float` | 1 bit | 8 bits | 23 bits | 127 | about 7 |
| `double` | 1 bit | 11 bits | 52 bits | 1023 | about 16 |

A normal number is `(-1)^sign * 1.fraction * 2^(exponent - bias)`. The leading `1.` is implicit, so a `double` really has 53 bits of precision. Two exponent values are reserved:

| Exponent bits | Fraction | Meaning |
| --- | --- | --- |
| all zeros | zero | `+0.0` or `-0.0` |
| all zeros | non-zero | Subnormal: `0.fraction * 2^(1 - bias)`, filling the gap between 0 and the smallest normal |
| all ones | zero | `+inf` or `-inf` |
| all ones | non-zero | NaN ("not a number") |

You can look at the fields directly with `std::bit_cast`:

```cpp
#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>

void dump(const char* label, float f) {
    auto bits = std::bit_cast<std::uint32_t>(f);
    unsigned sign = bits >> 31;
    unsigned exponent = (bits >> 23) & 0xFF;
    unsigned fraction = bits & 0x7FFFFF;
    std::printf("%-11s sign=%u exponent=%3u fraction=0x%06X\n",
                label, sign, exponent, fraction);
}

int main() {
    dump("1.0", 1.0f);
    dump("-2.5", -2.5f);
    dump("0.1", 0.1f);
    dump("min", std::numeric_limits<float>::min());         // smallest normal
    dump("denorm_min", std::numeric_limits<float>::denorm_min());
    dump("infinity", std::numeric_limits<float>::infinity());
}
// Output:
// 1.0         sign=0 exponent=127 fraction=0x000000
// -2.5        sign=1 exponent=128 fraction=0x200000
// 0.1         sign=0 exponent=123 fraction=0x4CCCCD
// min         sign=0 exponent=  1 fraction=0x000000
// denorm_min  sign=0 exponent=  0 fraction=0x000001
// infinity    sign=0 exponent=255 fraction=0x000000
```

`0.1f` shows the most important fact about binary floating point: `0.1` has no finite binary expansion (it is `0x4CCCCD` repeating and then rounded), so the stored value is only the closest representable number. The same is true of `0.2`, `0.3` and most decimal fractions.

### Rounding

Every operation (`+`, `-`, `*`, `/`, `sqrt`) computes the exact result and then rounds it to the nearest representable value. The default mode, round-to-nearest-ties-to-even, makes each single operation as accurate as possible, with an error of at most half a unit in the last place (ULP). The errors accumulate across operations, though, which is why `0.1 + 0.2` is not `0.3`.

### The special values

- **Signed zero.** `-0.0 == 0.0` is true, but they are different values: `1.0 / -0.0` is `-inf`, and `std::signbit(-0.0)` is true. A negative zero records that a result underflowed from the negative side.
- **Infinity.** Overflow produces `±inf` instead of wrapping. Arithmetic with infinity follows the limits you would expect (`inf + 1 == inf`), except for undefined forms like `inf - inf`, which give NaN.
- **NaN.** The result of invalid operations (`0.0 / 0.0`, `sqrt(-1)`, `inf - inf`). Every comparison with NaN is false, including `nan == nan`, and `!=` is always true. NaN propagates through arithmetic, so one bad input poisons a whole calculation.
- **Subnormals.** Values below `numeric_limits<T>::min()` lose precision gradually instead of snapping to zero ("gradual underflow"). On many CPUs they are much slower to compute with.

---

## Self-Assessment

### Q1: Why is `0.1 + 0.2 != 0.3`?

Because none of the three decimal values is exactly representable. Each is rounded to the nearest `double` when it is written, and the sum of the two rounded inputs rounds to a different `double` than the rounded literal `0.3`. Printing with 17 significant digits, enough to tell any two doubles apart, shows the difference:

```cpp
#include <cstdio>

int main() {
    double a = 0.1, b = 0.2, c = 0.3;
    std::printf("0.1 + 0.2 = %.17g\n", a + b);
    std::printf("0.3       = %.17g\n", c);
    std::printf("equal?      %s\n", (a + b == c) ? "yes" : "no");
}
// Output:
// 0.1 + 0.2 = 0.30000000000000004
// 0.3       = 0.29999999999999999
// equal?      no
```

The difference is exactly one ULP. Code that compares computed values must allow for errors of this size, as shown in the topic on comparing floating-point values.

### Q2: Demonstrate how NaN, infinity and signed zero behave

Special values follow strict rules, and the most surprising ones are about comparisons. This program prints booleans rather than the values themselves, because how NaN is printed differs between C libraries (`nan`, `-nan`, `-nan(ind)`):

```cpp
#include <cmath>
#include <cstdio>
#include <limits>

int main() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    volatile double zero = 0.0;   // volatile: stop the compiler folding 0.0/0.0
    const double neg_zero = -0.0;

    std::printf("nan == nan        : %d\n", nan == nan);
    std::printf("nan != nan        : %d\n", nan != nan);
    std::printf("nan < 1 || nan >= 1: %d\n", nan < 1 || nan >= 1);
    std::printf("isnan(0.0/0.0)    : %d\n", std::isnan(zero / zero));
    std::printf("isnan(inf - inf)  : %d\n", std::isnan(inf - inf));
    std::printf("-0.0 == 0.0       : %d\n", neg_zero == 0.0);
    std::printf("signbit(-0.0)     : %d\n", std::signbit(neg_zero));
    std::printf("1 / -0.0          : %g\n", 1.0 / (zero * -1.0));
    std::printf("max * 2           : %g\n", std::numeric_limits<double>::max() * 2);
}
// Output:
// nan == nan        : 0
// nan != nan        : 1
// nan < 1 || nan >= 1: 0
// isnan(0.0/0.0)    : 1
// isnan(inf - inf)  : 1
// -0.0 == 0.0       : 1
// signbit(-0.0)     : 1
// 1 / -0.0          : -inf
// max * 2           : inf
```

The third line is the trap that breaks sorting: with NaN in the data, "less than" is no longer a strict weak ordering, and `std::sort` has undefined behaviour. Filter NaNs out first, or sort with `std::strong_order`, which gives every value, NaN included, a place in a total order.

### Q3: What are subnormals, and why do people flush them to zero?

Without subnormals, the gap between 0 and the smallest normal number would be enormous compared with the gap just above it, and `x - y == 0` would not imply `x == y`. Subnormals fill that gap with evenly spaced values, at the cost of precision:

```cpp
#include <cmath>
#include <cstdio>
#include <limits>

const char* kind(double x) {
    switch (std::fpclassify(x)) {
        case FP_ZERO:      return "zero";
        case FP_SUBNORMAL: return "subnormal";
        case FP_NORMAL:    return "normal";
        case FP_INFINITE:  return "infinite";
        default:           return "NaN";
    }
}

int main() {
    double x = std::numeric_limits<double>::min();   // smallest normal
    for (int i = 0; i < 3; ++i, x /= 1e8)
        std::printf("%-12g %s\n", x, kind(x));
}
// Output:
// 2.22507e-308 normal
// 2.22507e-316 subnormal
// 0            zero
```

The catch is speed. On many x86 cores an operation with a subnormal input or output takes tens to hundreds of extra cycles in microcode. Audio filters and physics simulations that decay towards zero can suddenly run many times slower. The usual fix is to set the CPU's flush-to-zero (FTZ) and denormals-are-zero (DAZ) flags, either explicitly (`_mm_setcsr` on x86) or as a side effect of `-ffast-math`. That makes those computations fast again, at the cost of the guarantees subnormals provide. Do it deliberately and for the whole thread, not by accident.

---

## Notes

- `std::numeric_limits<T>::epsilon()` is the gap between 1 and the next value, not the smallest positive value. That one is `denorm_min()`, and the smallest normal is `min()`. The most negative finite value is `lowest()`, not `min()`.
- Integer values up to 2^53 are exact in a `double` (2^24 in a `float`). Beyond that, consecutive integers start to be skipped.
- `std::nextafter(x, y)` gives the neighbouring representable value, which is the easiest way to see the ULP spacing at any magnitude.
- The rounding mode can be changed with `std::fesetround` from `<cfenv>`, but only code compiled with floating-point environment access enabled is guaranteed to respect it (`#pragma STDC FENV_ACCESS ON`, or MSVC's `#pragma fenv_access(on)`).
- Since C++20, `std::bit_cast` is the well-defined way to inspect the bits. Casting a `float*` to `uint32_t*` violates strict aliasing.
