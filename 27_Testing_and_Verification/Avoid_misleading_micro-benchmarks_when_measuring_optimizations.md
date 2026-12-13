# Avoid misleading micro-benchmarks when measuring optimizations

**Category:** Testing and Verification  
**Standard:** C++17  
**Reference:** <https://github.com/google/benchmark/blob/main/docs/user_guide.md>  

---

## Topic Overview

An optimization without a measurement is a guess, and a measurement taken carelessly is a guess with a number attached. Benchmark-driven optimization applies the scientific method:

1. Write a benchmark for the code you want to speed up, and check that it computes the right result.
2. Measure a **baseline** several times and note how much the numbers vary.
3. Make **one** change.
4. Measure again under the same conditions. Keep the change if the difference is larger than the noise, and revert it otherwise.
5. Confirm in the real program, with a profiler, that the improvement matters.

Micro-benchmarks mislead in predictable ways:

| Pitfall | What happens | Countermeasure |
| --- | --- | --- |
| Dead-code elimination | the compiler deletes work whose result is unused | escape the result (`benchmark::DoNotOptimize`) |
| Unoptimized build | `-O0` measures a different program | benchmark the optimized build you ship |
| Warm caches | data stays in L1/L2 across iterations, unlike in production | benchmark realistic data sizes, and also a cold variant |
| Perfect branch prediction | the same input every iteration trains the predictor | vary inputs, and use realistic distributions |
| Too-small input | an O(n²) algorithm looks fine at n = 100 | measure across a range of sizes |
| Noise | frequency scaling, other processes, thermal throttling | repetitions and medians, a quiet machine, a fixed power plan |
| Single run | one number hides variance | report a median and the spread |

---

## Self-Assessment

### Q1: Establish a baseline and measure one change at a time

The program below builds a 100,000-item comma-separated string in three ways. Each version differs from the previous one by exactly one change. It first checks that all three produce the same string, then reports the median of 21 runs of each. The median ignores the occasional run interrupted by the operating system:

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

template <class T>
void do_not_optimize(const T& value) {
#if defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "r,m"(value) : "memory");
#else
    volatile auto sink = &value;
    (void)sink;
#endif
}

// Median time of `reps` runs of f, in microseconds.
template <class F>
double median_us(F f, int reps = 21) {
    std::vector<double> times;
    for (int r = 0; r < reps; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        std::chrono::duration<double, std::micro> dt = std::chrono::steady_clock::now() - t0;
        times.push_back(dt.count());
    }
    std::nth_element(times.begin(), times.begin() + reps / 2, times.end());
    return times[reps / 2];
}

std::string build_v1(int n) {                    // baseline: temporaries on every iteration
    std::string out;
    for (int i = 0; i < n; ++i)
        out += "item_" + std::to_string(i) + ",";
    return out;
}

std::string build_v2(int n) {                    // one change: no temporaries
    std::string out;
    char buf[16];
    for (int i = 0; i < n; ++i) {
        out += "item_";
        auto [end, ec] = std::to_chars(buf, buf + sizeof buf, i);
        out.append(buf, end);
        out += ',';
    }
    return out;
}

std::string build_v3(int n) {                    // second change: reserve once
    std::string out;
    out.reserve(static_cast<std::size_t>(n) * 12);
    char buf[16];
    for (int i = 0; i < n; ++i) {
        out += "item_";
        auto [end, ec] = std::to_chars(buf, buf + sizeof buf, i);
        out.append(buf, end);
        out += ',';
    }
    return out;
}

int main() {
    const int n = 100000;
    if (build_v1(n) != build_v2(n) || build_v2(n) != build_v3(n)) return 1;   // same result first

    double t1 = median_us([&] { do_not_optimize(build_v1(n)); });
    double t2 = median_us([&] { do_not_optimize(build_v2(n)); });
    double t3 = median_us([&] { do_not_optimize(build_v3(n)); });
    std::printf("v1 temporaries:      %8.0f us\n", t1);
    std::printf("v2 to_chars:         %8.0f us  (%.2fx v1)\n", t2, t1 / t2);
    std::printf("v3 to_chars+reserve: %8.0f us  (%.2fx v2)\n", t3, t2 / t3);
}
```

Three runs of the Clang 19 `-O2` build on one Windows machine gave medians of 3270 to 3349 µs for v1, 1437 to 1613 µs for v2 (2.05x to 2.28x faster), and 989 to 1012 µs for v3 (a further 1.45x to 1.59x). Both changes are clearly larger than the run-to-run variation, so both are real. Measuring one change at a time also shows *where* the gain came from: most of it is avoiding the temporary strings, and less of it is avoiding reallocation. Had both changes been made at once, a later reader could not tell whether `reserve` was worth keeping.

Keep the benchmark and its numbers next to the change, for example in the commit message or the pull request. A future "simplification" that reintroduces the temporaries is then easy to recognize as a regression.

### Q2: Show how cache behavior can make a micro-benchmark lie

A micro-benchmark that touches the same small data in every iteration runs entirely from cache. Production code rarely does. This program sums the same array twice: once in index order and once through a shuffled list of the same indices:

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <numeric>
#include <random>
#include <vector>

template <class T>
void do_not_optimize(const T& value) {
#if defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "r,m"(value) : "memory");
#else
    volatile auto sink = &value;
    (void)sink;
#endif
}

long long gather(const std::vector<int>& data, const std::vector<unsigned>& order) {
    long long s = 0;
    for (unsigned i : order) s += data[i];
    return s;
}

double ms(const std::vector<int>& data, const std::vector<unsigned>& order) {
    auto t0 = std::chrono::steady_clock::now();
    do_not_optimize(gather(data, order));
    std::chrono::duration<double, std::milli> dt = std::chrono::steady_clock::now() - t0;
    return dt.count();
}

int main() {
    for (unsigned n : {1u << 12, 1u << 24}) {             // 16 KB of ints, then 64 MB
        std::vector<int> data(n, 1);
        std::vector<unsigned> order(n);
        std::iota(order.begin(), order.end(), 0u);
        double seq = ms(data, order);
        std::shuffle(order.begin(), order.end(), std::mt19937{42});
        double rnd = ms(data, order);
        std::printf("%9u ints: sequential %8.3f ms, shuffled %8.3f ms, ratio %.1f\n", n, seq, rnd, rnd / seq);
    }
}
```

On the same machine, three runs showed no difference for 4096 ints (ratios 0.9 to 1.0: 16 KB fits in the L1 cache whatever the order). For 16,777,216 ints (64 MB) the shuffled order was 15.6x to 17.2x slower (about 131 ms against about 8 ms). The instructions are identical. Only the memory access pattern changed, and with it the cache misses.

So the same function can look fast or slow depending on the data the benchmark feeds it. Use production-sized data and realistic access patterns. When a function is called once in a while, between unrelated work, measure it with cold caches as well, or at least know that the warm-cache number is a best case.

### Q3: Validate a micro-benchmark result in the real program

A micro-benchmark answers "which version is faster in isolation". Whether that matters is decided by how much of the real program's time the code takes. Amdahl's law makes it concrete: if a function accounts for a fraction *p* of the run time and becomes *s* times faster, the whole program becomes 1 / ((1 - *p*) + *p* / *s*) times faster.

| Share of run time (*p*) | Function speedup (*s*) | Whole-program speedup |
| --- | --- | --- |
| 5% | 2x | 1.026x |
| 5% | 10x | 1.047x |
| 50% | 2x | 1.333x |
| 80% | 2x | 1.667x |

Doubling the speed of a function that takes 5% of the time saves 2.5%. So profile first, to find where the time goes, and profile again after the change, to confirm it:

```bash
perf record -g ./app --real-workload    # Linux: sample where time is spent
perf report                             # is the function hot enough to matter?
perf stat -e cycles,instructions,cache-misses ./app_before
perf stat -e cycles,instructions,cache-misses ./app_after   # same workload, compare the counters
```

On Windows, Visual Studio's profiler or Windows Performance Analyzer plays the same role, and Intel VTune and AMD uProf work on both systems. A micro-benchmark speedup that does not show up in the profile of the real workload usually means the function was not the bottleneck, or that the benchmark's conditions (warm cache, constant input, no contention) do not match production.

---

## Notes

- Verify correctness before timing: compare the outputs of all versions first, as Q1 does.
- Report a median and the spread over several runs. A difference smaller than the run-to-run variation is not a result.
- Change one thing per measurement, and keep the benchmark in the repository with the change it justified.
- Benchmark the optimized build you ship, on data shaped like production data, across several sizes.
- Run timing benchmarks on a quiet machine. On laptops, plug in and select a fixed high-performance power plan, because turbo and thermal limits move the numbers.
- Check the generated assembly (Compiler Explorer, `objdump -d`) when a result looks too good. The compiler may have removed or restructured the code under test.
