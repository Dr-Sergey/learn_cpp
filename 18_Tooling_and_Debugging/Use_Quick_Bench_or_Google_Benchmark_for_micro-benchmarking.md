# Use Quick Bench or Google Benchmark for micro-benchmarking

**Category:** Tooling and Debugging  
**Standard:** Not version-specific  
**Reference:** <https://github.com/google/benchmark/blob/main/docs/user_guide.md>  

---

## Topic Overview

A micro-benchmark measures one small piece of code: a function, a container operation, a parsing loop. Writing one with `std::chrono` around a loop looks easy and is easy to get wrong. The compiler may delete the measured work, the timer may be too coarse for a single call, and one run says nothing about noise. Google Benchmark handles the mechanics:

- It picks the number of iterations automatically, running until the measurement is stable.
- It reports wall-clock time and CPU time per iteration, plus optional throughput counters.
- It runs repetitions and reports mean, median, standard deviation and coefficient of variation.
- It writes JSON for comparing runs, and ships `compare.py` to compare them statistically.

[Quick Bench](https://quick-bench.com) runs Google Benchmark in the browser and compares two snippets on the same machine. It is useful for a quick question, and for sharing a measurement together with its code and compiler flags.

Getting the library: `vcpkg install benchmark`, `apt install libbenchmark-dev`, or CMake's `FetchContent`:

```cmake
include(FetchContent)
FetchContent_Declare(benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.9.5)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(benchmark)

add_executable(bench bench.cpp)
target_link_libraries(bench PRIVATE benchmark::benchmark_main)   # provides main()
```

Always measure an optimized build (`Release` or `-O2`). Q2 shows why an `-O0` measurement is meaningless.

---

## Self-Assessment

### Q1: Write benchmarks for different kinds of questions

Everything inside `for (auto _ : state)` is timed. Setup before the loop runs once per benchmark run and is not timed:

<!-- compile: needs third-party library header `benchmark/benchmark.h` -->
```cpp
#include <benchmark/benchmark.h>

#include <atomic>
#include <list>
#include <numeric>
#include <string>
#include <vector>

// 1. A plain benchmark: does emplace_back beat push_back for this element type?
static void BM_push_back(benchmark::State& state) {
    for (auto _ : state) {
        std::vector<std::string> v;
        v.reserve(1000);
        for (int i = 0; i < 1000; ++i)
            v.push_back(std::string("a string long enough to allocate"));
        benchmark::DoNotOptimize(v.data());
    }
}
BENCHMARK(BM_push_back);

static void BM_emplace_back(benchmark::State& state) {
    for (auto _ : state) {
        std::vector<std::string> v;
        v.reserve(1000);
        for (int i = 0; i < 1000; ++i)
            v.emplace_back("a string long enough to allocate");
        benchmark::DoNotOptimize(v.data());
    }
}
BENCHMARK(BM_emplace_back);

// 2. A parameterized benchmark: how does the cost grow with n?
static void BM_sum(benchmark::State& state) {
    std::vector<int> v(static_cast<std::size_t>(state.range(0)), 1);
    for (auto _ : state)
        benchmark::DoNotOptimize(std::accumulate(v.begin(), v.end(), 0LL));
    state.SetItemsProcessed(state.iterations() * state.range(0));   // adds items/s to the report
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_sum)->RangeMultiplier(8)->Range(1 << 10, 1 << 22)->Complexity(benchmark::oN);

// 3. A templated benchmark: the same code over several containers.
template <class Container>
static void BM_iterate(benchmark::State& state) {
    Container c(static_cast<std::size_t>(state.range(0)), 1);
    for (auto _ : state) {
        long long s = 0;
        for (int x : c) s += x;
        benchmark::DoNotOptimize(s);
    }
}
BENCHMARK_TEMPLATE(BM_iterate, std::vector<int>)->Arg(1 << 16);
BENCHMARK_TEMPLATE(BM_iterate, std::list<int>)->Arg(1 << 16);

// 4. A multi-threaded benchmark: run the body in 1, 2, 4 and 8 threads at once.
static void BM_shared_counter(benchmark::State& state) {
    static std::atomic<long> counter{0};
    for (auto _ : state)
        counter.fetch_add(1, std::memory_order_relaxed);
}
BENCHMARK(BM_shared_counter)->ThreadRange(1, 8);
```

Expensive setup shared by several benchmarks goes into a *fixture*, a class derived from `benchmark::Fixture` with `SetUp(state)` and `TearDown(state)`, used with `BENCHMARK_DEFINE_F` and `BENCHMARK_REGISTER_F`. When the set of variants is only known at run time (a list of implementations times a list of sizes), register benchmarks from `main` with `benchmark::RegisterBenchmark(name, lambda)`, then call `benchmark::Initialize`, `benchmark::RunSpecifiedBenchmarks` and `benchmark::Shutdown`.

The console report has one row per benchmark: name (with its argument, such as `BM_sum/4096`), `Time` (wall clock per iteration), `CPU` (CPU time per iteration), `Iterations`, and the counters you set. When `Time` and `CPU` differ a lot in a single-threaded benchmark, the thread was waiting (I/O, sleeping, preemption) or the machine was busy.

### Q2: Keep the compiler from deleting the work you measure

The optimizer removes computations whose results are never used, and a benchmark loop that discards its result is exactly that. This program measures the same sum twice with a hand-written `std::chrono` loop. In the first version the result is discarded. In the second it is passed to an *escape* function that generates no instructions but tells the compiler the value is used:

<!-- compile: flags -O2 -->
```cpp
#include <chrono>
#include <cstdio>
#include <numeric>
#include <vector>

// Tell the optimizer that `value` is used, without generating any instruction.
template <class T>
void do_not_optimize(const T& value) {
#if defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "r,m"(value) : "memory");
#else
    volatile T sink = value;   // fallback for compilers without GNU inline asm
    (void)sink;
#endif
}

long long sum(const std::vector<int>& v) {
    return std::accumulate(v.begin(), v.end(), 0LL);
}

template <class F>
double ns_per_pass(F pass, int passes) {
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < passes; ++i) pass();
    std::chrono::duration<double, std::nano> elapsed = std::chrono::steady_clock::now() - start;
    return elapsed.count() / passes;
}

int main() {
    std::vector<int> data(1 << 20, 1);
    const int passes = 200;

    double unused = ns_per_pass([&] { long long s = sum(data); (void)s; }, passes);
    double used   = ns_per_pass([&] { do_not_optimize(sum(data)); }, passes);

    std::printf("result discarded:   %10.0f ns per pass\n", unused);
    std::printf("do_not_optimize:    %10.0f ns per pass\n", used);
}
```

Built with Clang 19 at `-O2`, three runs on one machine printed 0 ns for the discarded result every time, and between 139,260 and 146,269 ns with the escape. The first number is the cost of an empty loop: the compiler deleted the summation. The same program built at `-O0` printed about 1,490,000 ns for *both* versions. It is ten times slower and nothing is deleted, so it measures a program you will never ship.

Google Benchmark provides the same escape hatches:

- `benchmark::DoNotOptimize(value)` forces `value` to be computed and treats it as read by unknown code. Use it on results.
- `benchmark::ClobberMemory()` is a compiler barrier that makes all pending memory writes count as observed. Use it after writing to a buffer whose contents nothing reads, such as `std::fill` into a vector in the loop body.

Neither is a CPU fence. They constrain the compiler, generate no instructions, and cost nothing at run time.

### Q3: Run, filter, repeat and compare results

```bash
./bench --benchmark_filter='BM_sum'                     # regex over benchmark names
./bench --benchmark_repetitions=10 --benchmark_report_aggregates_only=true
./bench --benchmark_min_time=0.5s                       # run each benchmark at least 0.5 s
./bench --benchmark_out=before.json --benchmark_out_format=json
# ... change the code, rebuild ...
./bench --benchmark_out=after.json --benchmark_out_format=json
python3 tools/compare.py benchmarks before.json after.json   # tools/ from the benchmark repository
```

With repetitions, the aggregate rows (`_mean`, `_median`, `_stddev`, `_cv`) say how much the result moves between runs. A coefficient of variation of several percent means a difference of the same size between two versions is noise, not a speedup. `compare.py` prints the relative change of each benchmark as a fraction, so `-0.2000` means 20% less time. Given repetitions, it also runs a Mann-Whitney U test and reports whether the difference is statistically significant.

When the library prints `***WARNING*** CPU scaling is enabled`, the processor changes clock speed during the run, and results move with it. For serious measurements, use the performance power plan or governor, close other programs, and repeat.

---

## Notes

- Benchmark the optimized build you ship. `-O0` numbers are meaningless, and `-O3` versus `-O2` can matter too.
- Put every result through `DoNotOptimize`, or use it in a way the compiler cannot see through. A benchmark that reports almost 0 ns is measuring an empty loop.
- Compare variants in the same binary and the same run, so that they share the machine state.
- Use `SetItemsProcessed` or `SetBytesProcessed`. Items per second compares across sizes better than time per iteration does.
- Quick Bench is ideal for sharing a measurement together with its code and compiler flags. Don't base decisions on a single shared-machine run.
- A micro-benchmark answers "which of these is faster in isolation". Whether it matters in the real program is a question for a profiler.
