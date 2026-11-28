# Know what -ffast-math breaks and enable only the flags you need

**Category:** Numerics and Floating Point  
**Standard:** Not version-specific (compiler options)  
**Reference:** <https://gcc.gnu.org/wiki/FloatingPointMath>  

---

## Topic Overview

By default, GCC and Clang preserve IEEE 754 semantics: they will not reorder `(a + b) + c` into `a + (b + c)`, because floating-point addition is not associative and the result could change. That strictness blocks optimizations, most importantly vectorizing reductions. `-ffast-math` lifts it, but it is not one switch. It is a bundle of separate promises you make to the compiler:

| Flag (GCC/Clang) | You promise that | What can break |
| --- | --- | --- |
| `-fassociative-math` | Reordering and regrouping is fine | Compensated summation (Kahan) is optimized away; results change with vector width |
| `-fno-signed-zeros` | The sign of zero never matters | `1/x` for `x = -0.0`, `copysign`, branch cuts in complex math |
| `-fno-trapping-math` | No code observes floating-point exceptions | `fetestexcept` checks |
| `-freciprocal-math` | `x / y` may become `x * (1/y)` | Last-bit accuracy |
| `-ffinite-math-only` | No NaN or infinity ever appears | `std::isnan(x)` may be compiled to `false`; NaN/inf checks disappear |
| `-fno-math-errno` | Math functions need not set `errno` | Code that reads `errno` after `sqrt(-1)` |
| (linking with `-ffast-math`) | Set FTZ/DAZ for the whole process | Subnormals become zero in *every* library, not just your code |

MSVC's `/fp:fast` is the equivalent bundle, and `/fp:precise` (the default) is the strict mode.

The most dangerous item is `-ffinite-math-only`. Your program may still *produce* a NaN (from bad input, say), but the checks you wrote to catch it can be deleted:

<!-- compile: norun: the interesting result needs -O2 -ffast-math -->
```cpp
#include <cmath>
#include <cstdio>
#include <cstdlib>

bool is_valid(double x) {
    return !std::isnan(x);      // under -ffinite-math-only this may become 'return true'
}

int main(int argc, char**) {
    volatile double zero = argc - 1.0;   // 0 at run time, unknown at compile time
    double x = zero / zero;              // NaN
    std::printf("is_valid(NaN) = %d\n", is_valid(x));
}
```

Built normally, this prints `is_valid(NaN) = 0`. Built with `-O2 -ffast-math`, both GCC 11 and Clang 19 print `is_valid(NaN) = 1`: the check was folded away.

### Enable the parts you actually need

Most of the speed of `-ffast-math` comes from a few flags. A common safe subset is:

```text
-fno-math-errno            # lets sqrt/abs/etc. become single instructions; almost never observable
-fno-trapping-math         # allows if-conversion and speculation around FP code
-fassociative-math -fno-signed-zeros   # only where reductions must vectorize
```

Keep `-ffinite-math-only` off unless you can prove NaN and infinity never reach the code. Prefer applying the aggressive flags to specific hot files rather than the whole build. Clang also has `#pragma clang fp reassociate(on)` to allow reordering inside one block, which is the most targeted option.

---

## Self-Assessment

### Q1: Why does `-ffast-math` change the result of a summation loop?

Because `-fassociative-math` lets the vectorizer keep several partial sums (one per SIMD lane) and add them together at the end. That is a different order of additions, so the rounding errors differ:

```cpp
#include <cstdio>
#include <vector>

float sum(const std::vector<float>& v) {
    float s = 0.0f;
    for (float x : v) s += x;   // strict: one serial chain. fast-math: 8 lanes, then combine
    return s;
}

int main() {
    std::vector<float> v(10'000'000, 0.1f);
    std::printf("%.1f\n", sum(v));
}
// Output (strict IEEE):
// 1087937.0
```

With Clang 19 at `-O2 -ffast-math` the same program printed `1010791.8` (SSE, 4 lanes), and with `-O2 -ffast-math -mavx2` it printed `997297.6` (8 lanes).

The exact answer is 1,000,000. Strict serial summation is badly wrong here because of accumulated rounding. The reordered version happens to be closer, but the real lesson is that the result now depends on vector width, compiler version and flags. If you need accuracy, use a better algorithm (pairwise or Kahan summation) rather than hoping the compiler's reordering helps.

### Q2: How can `-ffast-math` in one library affect a different library?

When GCC links an executable with `-ffast-math` (or `-Ofast`), it adds `crtfastmath.o`, which sets the flush-to-zero and denormals-are-zero bits in the CPU's control register at program start. That register is per-thread hardware state, so every piece of code in the process now treats subnormals as zero, including libraries compiled with strict flags that rely on gradual underflow. The same happens if a shared library compiled with `-ffast-math` was linked this way on some older toolchains. GCC 13 and later no longer do this for shared libraries, but executables still get it.

The fix is to link executables without `-ffast-math`, even if some translation units are compiled with it, or to pass `-mno-daz-ftz` (GCC 13+) to opt out.

### Q3: When is `-ffast-math` the right choice?

When the program's correctness genuinely does not depend on IEEE edge cases, and you have tests that compare results with a tolerance:

- Graphics, games and audio, where a last-bit difference is invisible and the inputs are known to be finite.
- Machine-learning inference, where models already tolerate low precision.
- Hot numeric kernels you have isolated in their own translation unit, with NaN/inf screening done at the boundary in strictly compiled code.

It is the wrong choice for anything that must be reproducible (financial calculations, scientific results that are compared across machines, lockstep multiplayer simulations), for code that uses NaN as a "missing value" marker, and for libraries, whose users did not agree to those assumptions.

---

## Notes

- `-Ofast` implies `-ffast-math`. Check build files for it, since it is easy to miss.
- Under `-ffinite-math-only`, use bit-level checks if you must detect NaN: `(std::bit_cast<std::uint64_t>(x) & 0x7FF0'0000'0000'0000) == 0x7FF0'0000'0000'0000` cannot be optimized away by finite-math assumptions.
- `-fno-math-errno` is the cheapest win. Without it, `std::sqrt` must keep a slow path to set `errno` for negative inputs.
- Clang's `-ffp-model=fast` and `-ffp-model=precise`, and MSVC's `/fp:fast` and `/fp:precise`, set whole groups of these options at once.
