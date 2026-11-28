# Use oneTBB for task-based parallelism

**Category:** Concurrency and Parallelism  
**Standard:** C++17 (oneTBB 2021+)  
**Reference:** <https://oneapi-src.github.io/oneTBB/>  

---

## Topic Overview

oneAPI Threading Building Blocks (oneTBB, formerly Intel TBB) is a C++ library for parallelism based on *tasks* rather than threads. You describe work as ranges, loops and task graphs, and a work-stealing scheduler maps it onto a thread pool sized to the machine. It is mature, portable (Linux, Windows, macOS, Arm) and widely used. It also powers the parallel standard algorithms in libstdc++: `std::for_each(std::execution::par, ...)` with GCC requires linking TBB.

The main building blocks:

| Component | Use |
| --- | --- |
| `tbb::parallel_for(range, body)` | Parallel loops over `blocked_range`, `blocked_range2d`, `blocked_range3d` |
| `tbb::parallel_reduce`, `parallel_deterministic_reduce` | Reductions, the latter giving the same result on every run |
| `tbb::parallel_invoke(f, g, h)` | Run a few functions concurrently |
| `tbb::task_group` | Spawn and wait for arbitrary tasks |
| `tbb::parallel_pipeline` | Stages processing a stream of items with bounded parallelism |
| `tbb::flow::graph` | Dataflow graphs of nodes connected by edges |
| `tbb::concurrent_queue`, `concurrent_hash_map`, `concurrent_vector` | Thread-safe containers |
| `tbb::task_arena`, `tbb::global_control` | Limit or isolate the threads used by a piece of work |

Work stealing is the key idea: each worker has a deque of tasks. It works on its own, and when it runs out, it steals from the other end of another worker's deque. That balances uneven workloads automatically and keeps tasks spawned together on the same core, which is good for caches.

---

## Self-Assessment

### Q1: Write a parallel loop and a parallel reduction

`blocked_range` splits recursively until pieces are small enough. The body receives a sub-range, so per-iteration overhead disappears:

<!-- compile: needs third-party library oneTBB (oneapi/tbb.h) -->
```cpp
#include <oneapi/tbb.h>
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    std::vector<double> v(5'000'000);

    tbb::parallel_for(tbb::blocked_range<std::size_t>(0, v.size()),
        [&](const tbb::blocked_range<std::size_t>& r) {
            for (std::size_t i = r.begin(); i != r.end(); ++i)
                v[i] = std::sqrt(static_cast<double>(i));
        });

    double sum = tbb::parallel_reduce(
        tbb::blocked_range<std::size_t>(0, v.size()), 0.0,
        [&](const tbb::blocked_range<std::size_t>& r, double partial) {   // reduce one piece
            for (std::size_t i = r.begin(); i != r.end(); ++i) partial += v[i];
            return partial;
        },
        [](double a, double b) { return a + b; });                         // combine pieces

    std::cout << sum << '\n';
}
// Typical output:
// 7.45356e+09
```

The floating-point sum can differ in the last bits between runs, because the split points depend on scheduling. Use `tbb::parallel_deterministic_reduce` when results must be reproducible.

### Q2: Run a recursive computation with `task_group`

`task_group` is TBB's general tool for fork-join parallelism. Spawned tasks may run on any worker, and `wait()` both waits and *helps*: the waiting thread executes tasks instead of blocking:

<!-- compile: needs third-party library oneTBB (oneapi/tbb.h) -->
```cpp
#include <oneapi/tbb/task_group.h>
#include <iostream>
#include <vector>

long count_primes(const std::vector<int>& v, std::size_t lo, std::size_t hi) {
    auto is_prime = [](int n) {
        if (n < 2) return false;
        for (int d = 2; d * d <= n; ++d) if (n % d == 0) return false;
        return true;
    };
    if (hi - lo < 10'000) {                               // small enough: do it serially
        long c = 0;
        for (std::size_t i = lo; i < hi; ++i) c += is_prime(v[i]);
        return c;
    }
    long left = 0, right = 0;
    std::size_t mid = lo + (hi - lo) / 2;
    tbb::task_group g;
    g.run([&] { left = count_primes(v, lo, mid); });     // runs concurrently
    right = count_primes(v, mid, hi);                     // this thread does the other half
    g.wait();
    return left + right;
}

int main() {
    std::vector<int> v(1'000'000);
    for (int i = 0; i < 1'000'000; ++i) v[i] = i;
    std::cout << count_primes(v, 0, v.size()) << '\n';
}
// Output:
// 78498
```

Running one half on the current thread instead of spawning both halves halves the number of tasks. It is a small but standard optimization.

### Q3: How do you stop TBB from using every core?

By default TBB uses one worker per hardware thread. In a server that also runs other thread pools, or in a library that should not take over the machine, constrain it:

<!-- compile: needs third-party library oneTBB (oneapi/tbb.h) -->
```cpp
#include <oneapi/tbb.h>

void run_limited() {
    // Process-wide cap: at most 4 threads in total for TBB work
    tbb::global_control limit(tbb::global_control::max_allowed_parallelism, 4);

    // Or an isolated arena: this work uses at most 2 threads, separate from other TBB work
    tbb::task_arena arena(2);
    arena.execute([] {
        tbb::parallel_for(0, 1000, [](int) { /* ... */ });
    });
}
```

`global_control` lasts as long as the object exists, so keep it alive for the duration of the program section it should cover. Task arenas are also how you prevent a latency-sensitive component from waiting behind long-running background work.

---

## Notes

- Link with `-ltbb` (or `find_package(TBB)` and `TBB::tbb` in CMake). The same is required to make GCC's `std::execution::par` algorithms actually run in parallel.
- Prefer TBB's containers over a `std::mutex` around a `std::unordered_map` only when contention is real. `concurrent_hash_map` has its own accessor-based locking API to learn.
- TBB and OpenMP each create their own thread pools. Using both heavily in one process can oversubscribe the CPU.
- `tbb::flow::graph` is TBB's answer to task graphs with dependencies. Taskflow (see the next topic) is a lighter-weight, header-only alternative focused on the same problem.
