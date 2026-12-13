# Use benchmark-driven development: set and enforce performance budgets

**Category:** Testing and Verification  
**Standard:** C++17  
**Reference:** <https://github.com/google/benchmark/blob/main/docs/tools.md>  

---

## Topic Overview

A *performance budget* is a limit the code must stay within, such as "parsing a message allocates at most once", "a lookup takes under 200 ns on the reference machine", or "startup takes under 300 ms". Checked automatically, a budget turns a slow regression into a failing pull request, before it reaches users.

Budgets come in two kinds, and they need different handling:

| Kind | Examples | Noise | Where to check |
| --- | --- | --- | --- |
| **Deterministic** | allocations per operation, instructions retired, algorithmic complexity, binary size | none or tiny | ordinary unit tests, on every build |
| **Timing** | ns per operation, throughput, latency percentiles | several percent, more on shared runners | benchmark jobs comparing baseline and candidate on the same machine |

Prefer deterministic budgets wherever they capture the property you care about. They never flake, and they fail with a precise reason. Use timing budgets for what only time can measure, with thresholds based on measured noise.

```text
pull request -> build -> unit tests (deterministic budgets) -----------------> pass/fail
                      -> benchmark job: run baseline (main) and candidate (PR)
                         on the same runner, with repetitions -> compare medians
                         -> fail if slower than the threshold
```

---

## Self-Assessment

### Q1: Write a deterministic budget as a unit test

Allocation counts are a good budget for hot paths: allocations cost time, contend on locks in the allocator, and fragment memory. Replacing the global `operator new` lets a test count them exactly:

```cpp
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <string_view>
#include <vector>

// Count every allocation made through the global operator new.
static std::size_t g_allocations = 0;

void* operator new(std::size_t n) {
    ++g_allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

template <class F>
std::size_t allocations_of(F f) {
    std::size_t before = g_allocations;
    f();
    return g_allocations - before;
}

std::size_t count_fields(std::string_view line, char sep) {
    std::size_t n = 1;
    for (char c : line) n += (c == sep);
    return n;
}

// Version 1: copies every field into its own std::string.
std::vector<std::string> split_copy(std::string_view line, char sep) {
    std::vector<std::string> out;
    out.reserve(count_fields(line, sep));
    for (std::size_t start = 0;;) {
        std::size_t end = line.find(sep, start);
        out.emplace_back(line.substr(start, end - start));
        if (end == std::string_view::npos) break;
        start = end + 1;
    }
    return out;
}

// Version 2: views into the caller's buffer.
std::vector<std::string_view> split_view(std::string_view line, char sep) {
    std::vector<std::string_view> out;
    out.reserve(count_fields(line, sep));
    for (std::size_t start = 0;;) {
        std::size_t end = line.find(sep, start);
        out.push_back(line.substr(start, end - start));
        if (end == std::string_view::npos) break;
        start = end + 1;
    }
    return out;
}

int main() {
    // Fields longer than any small-string buffer (15 to 22 characters), so every copy allocates.
    const std::string line =
        "order-id-0000000000000000000001,customer-0000000000000000000042,"
        "product-00000000000000000000007,warehouse-00000000000000000000003";
    constexpr std::size_t budget = 1;   // allocations allowed per parsed line

    std::size_t copy_allocs = allocations_of([&] { auto v = split_copy(line, ','); });
    std::size_t view_allocs = allocations_of([&] { auto v = split_view(line, ','); });

    std::printf("split_copy: %zu allocation(s) -> %s\n", copy_allocs, copy_allocs <= budget ? "within budget" : "OVER BUDGET");
    std::printf("split_view: %zu allocation(s) -> %s\n", view_allocs, view_allocs <= budget ? "within budget" : "OVER BUDGET");
    return view_allocs <= budget ? 0 : 1;
}
// Output:
// split_copy: 5 allocation(s) -> OVER BUDGET
// split_view: 1 allocation(s) -> within budget
```

The result is the same with libstdc++ and the MSVC standard library, at `-O0` and at `-O2`: one allocation for the vector, plus one per copied field. Results like this are deterministic only when the test controls what could vary between implementations. Here `reserve` removes the library-specific growth factor, and fields longer than any small-string buffer remove the SSO difference. A test written this way can run in every CI job and never flakes. When it fails, the message names the function and the count.

Other deterministic budgets in the same spirit: the number of calls to a mock dependency, the number of system calls (counted under a tracer), a complexity check that doubles *n* and asserts the operation count less than triples, and the binary size of a release build.

### Q2: Compare timing results between commits without chasing noise

Timing budgets compare a candidate against a baseline. Three rules keep the comparison meaningful:

1. **Same machine, same job.** Build and run the baseline (`main`) and the candidate (the pull request) back to back on one runner. A baseline file recorded last week on different hardware measures the hardware difference.
2. **Repetitions and medians.** Run each benchmark several times (`--benchmark_repetitions=10`) and compare medians. The spread between repetitions tells you the smallest difference you can detect.
3. **Thresholds from measured noise.** If the coefficient of variation on your runners is 3%, a 2% threshold fails at random. Measure the noise, set the threshold above it, and tighten it on dedicated hardware.

Google Benchmark writes JSON (`--benchmark_out=run.json --benchmark_out_format=json`), and its `tools/compare.py` compares two runs, including a Mann-Whitney U test when repetitions are available. For a pass/fail gate, a short script over the median aggregates is enough:

```python
# check_budget.py: fail when any benchmark's median CPU time grew by more than the threshold
import json, sys

def medians(path):
    runs = json.load(open(path))["benchmarks"]
    return {r["run_name"]: r["cpu_time"] for r in runs if r.get("aggregate_name") == "median"}

base, cand = medians(sys.argv[1]), medians(sys.argv[2])
threshold = float(sys.argv[3]) if len(sys.argv) > 3 else 0.05

failed = False
for name, before in sorted(base.items()):
    if name not in cand:
        continue
    change = cand[name] / before - 1.0
    verdict = "FAIL" if change > threshold else "ok"
    failed |= verdict == "FAIL"
    print(f"{verdict:4} {name}: {before:.1f} -> {cand[name]:.1f} ({change:+.1%})")
sys.exit(1 if failed else 0)
```

`run_name` groups the repetitions of one benchmark, and `aggregate_name` marks the `mean`, `median` and `stddev` rows that Google Benchmark adds when repetitions are requested.

### Q3: Wire budgets into CI

The workflow below runs the deterministic budgets with the normal tests and adds a benchmark job for pull requests that measures both commits on the same runner:

```yaml
# .github/workflows/perf.yml
name: performance
on: pull_request

jobs:
  benchmarks:
    runs-on: ubuntu-24.04            # a dedicated, quiet runner is better if you have one
    steps:
      - uses: actions/checkout@v4
        with:
          fetch-depth: 0
      - name: Benchmark the base commit
        run: |
          git worktree add ../base ${{ github.event.pull_request.base.sha }}
          cmake -S ../base -B ../base/build -DCMAKE_BUILD_TYPE=Release
          cmake --build ../base/build --target bench
          ../base/build/bench --benchmark_repetitions=10 --benchmark_out=base.json --benchmark_out_format=json
      - name: Benchmark the pull request
        run: |
          cmake -B build -DCMAKE_BUILD_TYPE=Release
          cmake --build build --target bench
          ./build/bench --benchmark_repetitions=10 --benchmark_out=pr.json --benchmark_out_format=json
      - name: Enforce the budget
        run: python3 tools/check_budget.py base.json pr.json 0.05
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: benchmark-results
          path: "*.json"
```

Practical rules:

- **Keep benchmark jobs short and focused.** Gate only the benchmarks that guard real budgets, and run the full suite nightly.
- **Rerun before blaming.** On a failure, rerun the job once. A real regression reproduces, and a noise spike usually does not. Track the failure rate. If the gate flakes often, its threshold is below the noise floor.
- **Make budget changes explicit.** When a slowdown is accepted on purpose (a correctness fix, a new feature), update the threshold or the recorded baseline in the same pull request, with a reason.
- **Watch trends, not just gates.** Store the JSON of every main-branch run and plot it. A series of 2% regressions passes every 5% gate and still adds up.

---

## Notes

- Deterministic budgets (allocations, operation counts, binary size) belong in unit tests. They are exact and never flake.
- Timing budgets compare baseline and candidate on the same machine in the same job, using medians of repetitions.
- Set thresholds above the measured noise of your runners. Shared cloud runners often vary by several percent.
- `--benchmark_min_time` lengthens each measurement, and `--benchmark_enable_random_interleaving=true` interleaves repetitions of different benchmarks to spread out drift.
- Record why each budget exists and who owns it. A budget nobody understands gets raised the first time it fails.
