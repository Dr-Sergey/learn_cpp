# Use std::fma and control floating-point contraction

**Category:** Numerics and Floating Point  
**Standard:** C++11  
**Reference:** <https://en.cppreference.com/w/cpp/numeric/math/fma>  

---

## Topic Overview

A fused multiply-add computes `a * b + c` with a *single* rounding at the end, instead of rounding the product and then rounding the sum. Modern CPUs (x86 with FMA3, ARMv8, GPUs) have an instruction for it, so it is both faster and more accurate.

C++ exposes it two ways:

- **Explicitly:** `std::fma(a, b, c)` in `<cmath>`, which is guaranteed to round once. On hardware without FMA it falls back to a slow software emulation that still rounds once.
- **Implicitly:** the compiler may *contract* `a * b + c` into an FMA instruction on its own. Whether it does is controlled by `-ffp-contract`:

| Setting | Behaviour | Default for |
| --- | --- | --- |
| `-ffp-contract=off` | Never fuse | Strict reproducibility |
| `-ffp-contract=on` | Fuse within one expression, as C and C++ allow | Clang |
| `-ffp-contract=fast` | Fuse across statements too | GCC (in GNU mode) |

MSVC fuses only under `/fp:fast` or `/fp:contract`. Clang also offers `#pragma clang fp contract(off|on|fast)` for a single block.

Contraction is the most common reason the same source gives different results on two machines: one target has FMA and fuses, the other does not. On x86-64 the default target lacks FMA, so contraction only happens with `-march=haswell`, `-mfma` or similar.

---

## Self-Assessment

### Q1: Show that `std::fma` rounds once

The product `(1 + 2^-27) * (1 - 2^-27)` is exactly `1 - 2^-54`. Rounded separately, the product becomes exactly `1.0`, and subtracting 1 gives zero. With one rounding, the tiny difference survives:

```cpp
#include <cmath>
#include <cstdio>

int main() {
    volatile double e = 0x1p-27;          // volatile: keep the compiler from folding
    double a = 1.0 + e, b = 1.0 - e;

    double separate = a * b - 1.0;        // product rounded to 1.0 first
    double fused    = std::fma(a, b, -1.0);

    std::printf("separate: %g\n", separate);
    std::printf("fused:    %g\n", fused);
}
// Output (built without contraction, e.g. -ffp-contract=off or default x86-64):
// separate: 0
// fused:    -5.55112e-17
```

`-5.55112e-17` is `-2^-54`, the exact answer. This is why FMA matters for error-free transformations, polynomial evaluation (Horner's method) and accurate dot products.

### Q2: Compute the exact rounding error of a product

A classic use of FMA is splitting a product into the rounded result plus the error, both exactly representable. This is the "TwoProduct" building block of double-double arithmetic and of accurate summation algorithms:

```cpp
#include <cmath>
#include <cstdio>

struct Split { double hi, lo; };   // hi + lo == a * b exactly

Split two_product(double a, double b) {
    double hi = a * b;
    double lo = std::fma(a, b, -hi);   // exact: the error of the rounded product
    return {hi, lo};
}

int main() {
    Split p = two_product(0.1, 0.1);
    std::printf("hi = %.17g\nlo = %.17g\n", p.hi, p.lo);
}
// Output:
// hi = 0.010000000000000002
// lo = -8.3266726846886737e-19
```

`hi + lo` represents `0.1 * 0.1` (of the stored, already-rounded `0.1`) to about 32 digits, using two ordinary doubles.

### Q3: Why can implicit contraction make code *less* correct?

FMA is more accurate for one expression, but contraction changes which intermediate results are rounded, and some algorithms depend on that rounding. A well-known case is computing `a*b - c*d`. If the compiler contracts it to `fma(a, b, -(c*d))`, one product is rounded and the other is not, so for `a == c` and `b == d` the result can be non-zero:

```cpp
#include <cmath>
#include <cstdio>

double diff_of_products(double a, double b, double c, double d) {
    return a * b - c * d;    // may be contracted into fma(a, b, -(c * d))
}

int main() {
    volatile double x = 0.1, y = 10.0 / 3.0;
    std::printf("%g\n", diff_of_products(x, y, x, y));
}
// Output without contraction:
// 0
```

Built with `clang++ -O2 -mfma -ffp-contract=fast` (or `g++ -O2 -mfma`, where `fast` is the default), the same program prints `-3.70074e-18`.

The same effect makes geometric predicates (is this point left of that line?) inconsistent, and turns `x*x - y*y` negative for `x == y`. Code that needs symmetric, sign-correct results should either disable contraction for that function or use FMA *deliberately*, for example Kahan's algorithm for `a*b - c*d`, which uses two FMAs to get an accurate result.

---

## Notes

- `std::fma` is correct everywhere but only fast where the hardware has FMA. Check `FP_FAST_FMA` (defined in `<cmath>` when `fma` is as fast as a multiply and an add).
- If you need identical results across machines, build with `-ffp-contract=off` (GCC/Clang) or `/fp:precise` (MSVC) and call `std::fma` explicitly where you want fusion.
- Contraction is allowed by the C and C++ standards "within an expression", which is why it can happen even without `-ffast-math`.
- GPUs fuse aggressively by default. Results from CUDA code often differ from the CPU version in the last bits for this reason.
