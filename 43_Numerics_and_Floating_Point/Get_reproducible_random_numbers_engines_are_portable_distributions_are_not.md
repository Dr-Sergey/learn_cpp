# Get reproducible random numbers: engines are portable, distributions are not

**Category:** Numerics and Floating Point  
**Standard:** C++11, C++26 (`<random>` C++11; `std::philox_engine` C++26)  
**Reference:** <https://en.cppreference.com/w/cpp/numeric/random>  

---

## Topic Overview

Simulations, procedural generation, randomized tests and games often need *reproducible* randomness: the same seed must produce the same results, today and next year, on every platform. `<random>` gives that guarantee for some of its parts, but not all of them:

| Component | Specified by the standard? | Same results everywhere? |
| --- | --- | --- |
| engines (`mt19937`, `mt19937_64`, `minstd_rand`, `ranlux24`, ...) | the exact algorithm, with a check value | yes |
| `std::seed_seq` | the exact algorithm | yes |
| distributions (`uniform_int_distribution`, `normal_distribution`, ...) | only the statistical result, not the algorithm | **no** |
| `std::random_device` | implementation-defined (normally a hardware or OS entropy source) | no, by design |

The standard even pins the engines down with a test: the 10,000th value produced by a default-constructed `std::mt19937` must be 4123659995. A distribution, on the other hand, only has to produce the right distribution. How many engine values it consumes, and how it turns them into results, is up to each standard library, and may change between library versions.

---

## Self-Assessment

### Q1: Show that the same seed can give different results with different standard libraries

```cpp
#include <cstdio>
#include <random>

int main() {
    std::mt19937 engine(2026);
    std::printf("engine:   ");
    for (int i = 0; i < 5; ++i) std::printf(" %u", static_cast<unsigned>(engine()));

    engine.seed(2026);
    std::uniform_int_distribution<int> die(1, 6);
    std::printf("\ndie:      ");
    for (int i = 0; i < 10; ++i) std::printf(" %d", die(engine));

    engine.seed(2026);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::printf("\nuniform:  ");
    for (int i = 0; i < 3; ++i) std::printf(" %.6f", unit(engine));

    engine.seed(2026);
    std::normal_distribution<double> normal(0.0, 1.0);
    std::printf("\nnormal:   ");
    for (int i = 0; i < 3; ++i) std::printf(" %.6f", normal(engine));

    std::mt19937 check;                       // default seed 5489
    check.discard(9999);
    std::printf("\n10000th value of a default-seeded mt19937: %u\n", static_cast<unsigned>(check()));
}
```

The same program, built with Clang 19 against the MSVC standard library and with g++ 11 against libstdc++:

| Line | MSVC standard library | libstdc++ |
| --- | --- | --- |
| engine | 942082305 3292560774 1773871898 4128273336 4194617421 | identical |
| die | 2 5 3 6 6 6 1 5 3 1 | identical |
| uniform | 0.766609 0.961189 0.962869 | identical |
| normal | -0.184227 0.046742 0.934280 | **0.046742 -0.184227 -0.671700** |
| check value | 4123659995 | 4123659995 |

The engines agree exactly, as the standard requires. Here the two libraries also happen to agree on the integer and real uniform distributions. `normal_distribution`, however, does not match. Both libraries produce normal values in pairs, but return the two values of a pair in opposite order, so the sequences differ from the first value on. Nothing in the standard requires any distribution to match between libraries, between versions of one library, or between compilers on one machine. A test or a saved game that depends on distribution output is therefore tied to one standard library version, even when it seems to work elsewhere.

### Q2: Write distributions whose results are fully reproducible

Reproducibility needs code you control. Integer and uniform floating-point distributions are short to write correctly:

```cpp
#include <cstdint>
#include <cstdio>
#include <random>

// Uniform integer in [lo, hi] by rejection: unbiased, and every step is specified.
std::uint32_t uniform_u32(std::mt19937& g, std::uint32_t lo, std::uint32_t hi) {
    const std::uint64_t range = std::uint64_t{hi} - lo + 1;                 // 1 .. 2^32
    const std::uint64_t limit = (std::uint64_t{1} << 32) / range * range;  // largest multiple of range
    std::uint64_t x;
    do {
        x = g();
    } while (x >= limit);                                                   // reject the biased tail
    return lo + static_cast<std::uint32_t>(x % range);
}

// Uniform double in [0, 1) from 53 random bits: exact, no rounding involved.
double uniform_01(std::mt19937_64& g) {
    return static_cast<double>(g() >> 11) * 0x1.0p-53;
}

int main() {
    std::mt19937 g(2026);
    std::printf("die: ");
    for (int i = 0; i < 10; ++i) std::printf(" %u", uniform_u32(g, 1, 6));

    std::mt19937_64 g64(2026);
    std::printf("\nunit:");
    for (int i = 0; i < 3; ++i) std::printf(" %.17g", uniform_01(g64));
    std::printf("\n");
}
// Output:
// die:  4 1 3 1 4 6 4 5 1 2
// unit: 0.31749613579856173 0.65435726912118419 0.48459684478509735
```

This prints the same digits with both standard libraries, because every operation is either specified integer arithmetic or an exactly representable floating-point product.

- **Never use `g() % n` without rejection.** Unless `n` divides 2^32, some results are more likely than others. The rejection loop discards the incomplete last block of values.
- **Build doubles from 53 bits** (the significand width of `double`) and multiply by 2^-53. Every result is exact, and every value in [0, 1) on that grid is equally likely.
- **Nonuniform distributions** (normal, exponential) need `std::log`, `std::sqrt` and `std::cos`, which are not required to be correctly rounded. Results can differ in the last bits between math libraries. For bit-exact reproducibility across platforms, use a correctly rounded math library (such as CORE-MATH or crlibm) or table-based methods, or accept tiny differences and compare with a tolerance.

Libraries that need this (Boost.Random, PCG, the C++ ports of NumPy's generators) take the same approach: they ship their own distribution algorithms precisely so that results do not depend on the standard library.

### Q3: How do you seed for reproducibility, and for independent parallel streams?

- **Record the seed.** Take it from the command line or configuration, and log it in every run and every failing test. A failure that prints `seed=1234567` can be replayed exactly.
- **Use `std::random_device` only to choose a seed**, then log that seed. Its quality is implementation-defined. Old MinGW versions even returned a fixed sequence.
- **Seed with more than 32 bits when it matters.** `std::mt19937 g(seed)` with one 32-bit value can reach only 2^32 of the engine's states. `std::seed_seq` mixes several values into the full state: `std::seed_seq seq{run_id, worker_id, attempt}; std::mt19937_64 g(seq);`. Its algorithm is specified, so it stays reproducible.
- **Give each thread its own engine**, seeded from the run seed and the thread's index (`seed_seq{run_seed, thread_index}`). Then results do not depend on scheduling, which a shared engine behind a mutex would. Engines are not thread-safe.
- **Counter-based engines** make parallel reproducibility easier still: the n-th number is a pure function of a key and the counter n, so any thread can jump to any position. C++26 adds `std::philox4x32` and `std::philox4x64` (`std::philox_engine`, P2075, feature-test macro `__cpp_lib_philox_engine`), implemented in libstdc++ for GCC 16.

---

## Notes

- Engines and `seed_seq` are fully specified and portable. Distributions are not, and may differ between libraries and library versions.
- For reproducible results, own the distribution code (or use a library that does), and keep the engine from `<random>`.
- Reject instead of using a bare modulo when mapping to a range, and build doubles from 53 random bits.
- Log every seed, and use one engine per thread, seeded from the run seed and the thread index.
- `std::rand` is neither specified nor good. It has no place in code that needs reproducibility or quality.
