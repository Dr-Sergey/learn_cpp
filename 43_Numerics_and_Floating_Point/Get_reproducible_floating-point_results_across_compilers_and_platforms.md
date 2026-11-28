# Get reproducible floating-point results across compilers and platforms

**Category:** Numerics and Floating Point  
**Standard:** Not version-specific  
**Reference:** <https://randomascii.wordpress.com/2013/07/16/floating-point-determinism/>  

---

## Topic Overview

IEEE 754 requires the basic operations (`+ - * /` and `sqrt`) to be correctly rounded, so a single operation gives the same bits on every conforming machine. Yet the same C++ program regularly prints different numbers on different compilers, flags or CPUs. The differences come from a short list of sources:

| Source | Why results differ | Control |
| --- | --- | --- |
| FMA contraction | `a*b + c` fused on one target, rounded twice on another | `-ffp-contract=off`, `/fp:precise` |
| Fast-math reassociation | Additions reordered for vectorization | Don't use `-ffast-math`/`/fp:fast` |
| x87 extended precision | 32-bit x86 keeps intermediates in 80-bit registers | Use SSE2 (`-mfpmath=sse`); the default on x86-64 |
| Math library | `sin`, `exp`, `pow` are not required to be correctly rounded, and glibc, MSVC and macOS differ | Ship your own implementation (e.g. CORE-MATH, crlibm) |
| Parallel reductions | Thread count or SIMD width changes summation order | Fixed-order block reduction |
| Compile-time evaluation | `constexpr` and constant folding may use a different library or precision | Avoid relying on folded results matching run-time ones |
| FTZ/DAZ | Subnormals flushed on some threads or builds | Control MXCSR explicitly, avoid `-ffast-math` at link |
| Uninitialized or UB-dependent code | Different optimizers exploit it differently | Fix the bug |

Deterministic floating point matters for lockstep multiplayer games, replays, distributed simulations that must agree, regression tests with exact expected output, and scientific results that others need to reproduce.

### A reproducible build configuration

```text
GCC/Clang:  -ffp-contract=off -fno-fast-math   (and no -Ofast)
            -msse2 -mfpmath=sse                   on 32-bit x86
MSVC:       /fp:precise   (or /fp:strict, which also honours the FP environment)
Everywhere: no transcendental functions from the platform libm in results that must match;
            fixed-order reductions; the same rounding mode and FTZ/DAZ state on every thread
```

With these settings, the arithmetic itself is deterministic on x86-64 and ARM64. What remains is the math library, which is the hardest part to control.

---

## Self-Assessment

### Q1: Show that the platform math library is a source of differences

The standard only requires `std::sin`, `std::exp`, `std::pow` and friends to be "reasonably accurate", not correctly rounded, so different C libraries may return neighbouring doubles for the same input. This program prints two results with enough digits to distinguish every double:

```cpp
#include <cmath>
#include <cstdio>

int main() {
    volatile double x = 353 * 0.00137;   // 0.48361
    volatile double y = 2 * 0.00137;     // 0.00274
    std::printf("sin(%.5f)  = %.17g\n", x, std::sin(x));
    std::printf("cbrt(%.5f) = %.17g\n", y, std::cbrt(y));
}
// Typical output (Windows UCRT):
// sin(0.48361)  = 0.46497821128488198
// cbrt(0.00274) = 0.13993193970730994
// Typical output (glibc 2.35, x86-64 Linux):
// sin(0.48361)  = 0.46497821128488204
// cbrt(0.00274) = 0.13993193970730991
```

Same source, same IEEE `double` input, different last bits. A sweep of 200,000 inputs between 0.00137 and 274 on these two libraries found:

| Function | Inputs with different results | Largest difference |
| --- | --- | --- |
| `log` | 34 (0.02%) | 1 ULP |
| `pow` | 164 (0.08%) | 1 ULP |
| `exp` | 1,027 (0.5%) | 1 ULP |
| `sin` | 6,298 (3.1%) | 1 ULP |
| `tan` | 8,991 (4.5%) | 1 ULP |
| `cbrt` | 108,970 (54%) | 4 ULP |

Both libraries are accurate. They simply round differently in hard cases. If two machines must agree bit for bit, the transcendental functions must come from the same code: a correctly rounded library (CORE-MATH, crlibm, or LLVM's libc math), which by definition gives the same answer everywhere, or your own implementations built only from `+ - * /` and `sqrt` with contraction disabled.

### Q2: Make a parallel sum deterministic regardless of thread count

`std::reduce` with a parallel policy is fast but its result changes with the number of threads. Fixing the block size, rather than the number of blocks, makes the order independent of the hardware:

```cpp
#include <algorithm>
#include <cstdio>
#include <numeric>
#include <vector>

double deterministic_sum(const std::vector<double>& xs, std::size_t block = 4096) {
    std::size_t nblocks = (xs.size() + block - 1) / block;
    std::vector<double> partial(nblocks);

    // Each block may run on any thread (e.g. std::for_each(std::execution::par, ...));
    // the order *inside* a block is fixed.
    for (std::size_t b = 0; b < nblocks; ++b) {
        auto first = xs.begin() + b * block;
        auto last  = xs.begin() + std::min(xs.size(), (b + 1) * block);
        partial[b] = std::accumulate(first, last, 0.0);
    }
    // Combine partial sums in index order: same result for any thread count.
    return std::accumulate(partial.begin(), partial.end(), 0.0);
}

int main() {
    std::vector<double> v(1'000'000);
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = 1.0 / double(i + 1);
    std::printf("%.17g\n", deterministic_sum(v));
}
// Output:
// 14.392726722865692
```

The answer depends only on the data and the block size, not on scheduling.

### Q3: How do lockstep games keep simulations identical on every client?

Lockstep networking sends only player inputs, and every client simulates the game itself, so the simulations must match exactly or they "desync". Studios use one of two approaches:

- **Fixed-point arithmetic** for gameplay state. Integers are deterministic by construction. Many RTS games do this.
- **Carefully controlled floating point.** One compiler and flag set for all platforms (`/fp:precise` or `-ffp-contract=off`, no fast-math), SSE2 everywhere, no platform `sin`/`cos`/`sqrt`-approximation intrinsics, and custom transcendental functions. A checksum of the game state is exchanged every few frames to detect a desync early.

Rendering, audio and particle effects can use fast floating point freely, because they never feed back into the shared state.

---

## Notes

- On x86-64 with SSE2, `float` and `double` arithmetic is deterministic for a given instruction sequence. The danger is the compiler choosing a different sequence (FMA, reordering) or a different library.
- `long double` is the least portable type: 64, 80 or 128 bits depending on platform. Keep it out of results that must match.
- Printing with `%.17g` (double) or `%.9g` (float), or `std::format("{}")`, gives the shortest text that round-trips to the same bits. Use it in logs when comparing results across machines.
- A test that compares floating-point output exactly is only valid with a pinned toolchain. Otherwise, compare with a tolerance.
