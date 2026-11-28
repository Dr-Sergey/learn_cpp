# Use std::simd (C++26) for portable data-parallel vectorization

**Category:** Performance and CPU Architecture  
**Standard:** C++26  
**Reference:** <https://en.cppreference.com/w/cpp/numeric/simd>  

---

## Topic Overview

`std::simd` is C++'s answer to the problem of writing SIMD code that works everywhere. Without it, you end up with a forest of `#ifdef __AVX2__` / `#elif __ARM_NEON` guards and duplicated logic for every platform. With it, you write the operation once on a vector *type*, and the compiler emits the right native instructions for each target:

```text
Raw intrinsics:                    std::simd (C++26):
  #ifdef __AVX2__                    simd::vec<float> a, b;
  __m256 a, b, c;                    auto c = a + b;   // every target
  c = _mm256_add_ps(a, b);          // AVX2   -> vaddps ymm
  #elif __ARM_NEON                   // NEON   -> fadd v0.4s
  float32x4_t a, b, c;              // SSE    -> addps xmm
  c = vaddq_f32(a, b);              // scalar -> a plain loop
  #endif
```

The library was standardized for C++26 (P1928 plus follow-up papers) in the header `<simd>`, inside its own namespace `std::simd`:

| Name | What it is |
| --- | --- |
| `simd::vec<T>` | Vector of `T` at the target's natural width (4 floats on SSE, 8 on AVX2, 16 on AVX-512) |
| `simd::vec<T, N>` | Vector of exactly `N` elements |
| `simd::mask<T>` | Per-lane booleans, the result of comparing two `vec`s |
| `unchecked_load` / `unchecked_store` | Full-width load/store; the range must hold at least `size()` elements |
| `partial_load` / `partial_store` | Loads/stores only the elements that exist; missing lanes read as zero |
| `select(mask, a, b)` | Per-lane `mask ? a : b`, compiled to a blend instruction |
| `reduce`, `reduce_min`, `reduce_max` | Horizontal reductions across lanes |

It grew out of `std::experimental::simd` from the Parallelism TS 2, which GCC has shipped in `<experimental/simd>` since GCC 11. Standard-library support for the C++26 version is still arriving (libstdc++ has a partial implementation in GCC 16), so the TS version is what most code can use today. Q3 maps its names to the C++26 ones.

---

## Self-Assessment

### Q1: Add two arrays element-wise, including the tail

A SIMD loop processes `size()` elements per iteration, and an array's length is rarely an exact multiple of that. With the TS you needed a scalar loop for the leftovers. In C++26, `partial_load` and `partial_store` handle the tail as one final vector operation:

<!-- compile: needs C++26 <simd> -->
```cpp
#include <simd>
#include <span>
#include <array>
#include <iostream>

namespace simd = std::simd;

void add_arrays(std::span<const float> a, std::span<const float> b, std::span<float> c) {
    using V = simd::vec<float>;              // native width
    constexpr std::size_t W = V::size();
    std::size_t i = 0;

    for (; i + W <= a.size(); i += W) {      // full vectors
        V va = simd::unchecked_load<V>(a.subspan(i, W));
        V vb = simd::unchecked_load<V>(b.subspan(i, W));
        simd::unchecked_store(va + vb, c.subspan(i, W));
    }
    if (i < a.size()) {                      // tail: fewer than W elements left
        V va = simd::partial_load<V>(a.subspan(i));
        V vb = simd::partial_load<V>(b.subspan(i));
        simd::partial_store(va + vb, c.subspan(i));
    }
}

int main() {
    std::array<float, 19> a{}, b{}, c{};
    for (int i = 0; i < 19; ++i) { a[i] = float(i); b[i] = 100.0f; }

    add_arrays(a, b, c);
    for (float v : c) std::cout << v << ' ';
    std::cout << "\nlanes per vec<float>: " << simd::vec<float>::size() << '\n';
}
// Output:
// 100 101 102 103 104 105 106 107 108 109 110 111 112 113 114 115 116 117 118
// lanes per vec<float>: 8      (with -mavx2; 4 with plain SSE2)
```

The `unchecked_` functions have a precondition that the range is long enough, which the loop condition guarantees. The `partial_` functions check the length themselves, so they are the safe choice whenever you are not sure.

### Q2: Replace per-element branches with masks and `select`

Comparing two vectors gives a `mask`, one boolean per lane. `simd::select(mask, x, y)` picks lane-by-lane from `x` where the mask is true and from `y` where it is false. It compiles to a compare plus a blend, with no branch to mispredict. This is the C++26 replacement for the TS's `where(mask, v) = x` assignment syntax, which was not standardized:

<!-- compile: needs C++26 <simd> -->
```cpp
#include <simd>
#include <span>
#include <vector>
#include <algorithm>
#include <iostream>

namespace simd = std::simd;

// Double positive values, negate negative ones, leave zeros alone
void transform(std::span<float> data) {
    using V = simd::vec<float>;
    constexpr std::size_t W = V::size();
    const V zero = 0.0f;                     // broadcast to every lane

    for (std::size_t i = 0; i < data.size(); i += W) {
        auto chunk = data.subspan(i, std::min(W, data.size() - i));
        V v = simd::partial_load<V>(chunk);

        V r = simd::select(v > zero, v * 2.0f, v);   // positives doubled
        r   = simd::select(v < zero, -v, r);         // negatives negated
        //   vcmpltps + vblendvps on AVX2: no branches at all

        simd::partial_store(r, chunk);
    }
}

int main() {
    std::vector<float> data = {-3, 5, -1, 0, 7, -2, 4, -8, 1, -6};
    transform(data);
    for (float v : data) std::cout << v << ' ';
    std::cout << '\n';
}
// Output:
// 3 10 1 0 14 2 8 8 2 6
```

Because every iteration uses `partial_load`/`partial_store`, the same loop body handles both full chunks and the final short one, with no separate tail code.

### Q3: Compare `std::simd` with raw intrinsics and with the TS version

The generated code for `std::simd` and hand-written intrinsics is the same for straightforward arithmetic. `a + b` on `vec<float>` becomes `vaddps` exactly as `_mm256_add_ps` does. What you trade is control: intrinsics can reach every special instruction, while `std::simd` covers the portable common subset.

```cpp
#include <iostream>

int main() {
    std::cout << "+-------------------+-----------------------------+---------------------------+\n";
    std::cout << "| Feature           | std::simd (C++26)           | Raw intrinsics            |\n";
    std::cout << "+-------------------+-----------------------------+---------------------------+\n";
    std::cout << "| Portability       | x86/ARM/RISC-V (one code)   | Platform-specific         |\n";
    std::cout << "| Code readability  | a + b * c                   | _mm256_fmadd_ps(a,b,c)    |\n";
    std::cout << "| Type safety       | Strong (vec<float, N>)      | Weak (all __m256)         |\n";
    std::cout << "| Masking           | select(mask, x, y)          | _mm256_blendv_ps(...)     |\n";
    std::cout << "| Tail handling     | partial_load/partial_store  | Manual scalar loop        |\n";
    std::cout << "| Special opcodes   | Common subset only          | Everything the CPU has    |\n";
    std::cout << "| Availability      | C++26 libraries (arriving)  | All major compilers       |\n";
    std::cout << "+-------------------+-----------------------------+---------------------------+\n";
}
```

If you use the TS version today, the move to C++26 is mostly a rename:

| Parallelism TS 2 (`std::experimental`) | C++26 (`std::simd`) |
| --- | --- |
| `native_simd<T>` | `simd::vec<T>` |
| `fixed_size_simd<T, N>` | `simd::vec<T, N>` |
| `simd_mask<T>` | `simd::mask<T>` |
| `V(ptr, element_aligned)` / `v.copy_to(ptr, ...)` | `unchecked_load<V>(range)` / `unchecked_store(v, range)` |
| `where(m, v) = x;` | `v = simd::select(m, x, v);` |
| `reduce(v)`, `hmin(v)`, `hmax(v)` | `simd::reduce(v)`, `reduce_min(v)`, `reduce_max(v)` |
| `split` / `concat` | `simd::chunk` / `simd::cat` |

Paste both a `std::simd` version and an intrinsics version into Compiler Explorer with `-O2 -mavx2` to see the matching instructions for yourself.

---

## Notes

- `std::simd` is in C++26, in header `<simd>` and namespace `std::simd`. Test for it with `__cpp_lib_simd`.
- `simd::vec<T>` adapts to the target's natural width. `simd::vec<T, N>` fixes it, which is useful when the width is part of your data layout.
- Prefer `partial_load`/`partial_store` for tails and for any range whose length you have not checked. Keep the `unchecked_` versions for the hot loop body.
- Many `<cmath>` functions (`std::sqrt`, `std::sin`, `std::pow`, ...) have `vec` overloads, so math-heavy kernels vectorize without intrinsics.
- Until your standard library ships `<simd>`, use GCC's `<experimental/simd>` or the Highway library, and follow the name map in Q3 when you migrate.
