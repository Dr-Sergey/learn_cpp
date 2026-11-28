# Use OpenMP for CPU parallel loops and tasks

**Category:** Concurrency and Parallelism  
**Standard:** Not version-specific (OpenMP 4.5-5.2 via compiler pragmas)  
**Reference:** <https://www.openmp.org/specifications/>  

---

## Topic Overview

OpenMP parallelizes existing loops and regions with `#pragma omp` directives, instead of rewriting code around threads or task objects. The compiler and its runtime library create a thread pool, split the work, and join at the end of each parallel region. It is the standard tool in scientific and numerical computing, and it is supported by GCC (`-fopenmp`), Clang (`-fopenmp`, with libomp) and MSVC (`/openmp` for OpenMP 2.0, `/openmp:llvm` for newer features).

The directives you need most often:

| Directive | Effect |
| --- | --- |
| `#pragma omp parallel for` | Split the iterations of the following `for` loop across threads |
| `reduction(+:sum)` | Give each thread a private `sum`, combine them at the end |
| `schedule(static)` / `schedule(dynamic, 64)` / `schedule(guided)` | Fixed equal chunks, or work handed out on demand for uneven iterations |
| `private(x)`, `firstprivate(x)`, `shared(v)` | Control which variables each thread gets its own copy of |
| `#pragma omp simd` | Ask for vectorization of a loop (no threads) |
| `#pragma omp task` / `taskwait` / `taskloop` | Create tasks for irregular or recursive parallelism |
| `#pragma omp critical` / `atomic` | Mutual exclusion for a block, or one atomic update |

A program written with OpenMP is still a valid serial program: a compiler that does not enable OpenMP ignores the pragmas. That makes it easy to compare parallel and serial behaviour, and it is how the examples below run in this guide's test setup.

---

## Self-Assessment

### Q1: Parallelize a loop with a reduction

The most common OpenMP pattern: independent iterations that each contribute to a sum. Without `reduction`, threads would race on `sum`:

```cpp
#include <cstdio>
#include <vector>
#ifdef _OPENMP
#include <omp.h>
#endif

int main() {
    const long n = 10'000'000;
    std::vector<int> v(n);
    for (long i = 0; i < n; ++i) v[i] = static_cast<int>(i % 7);

    long long sum = 0;
    #pragma omp parallel for reduction(+:sum) schedule(static)
    for (long i = 0; i < n; ++i)
        sum += v[i];

#ifdef _OPENMP
    std::printf("threads available: %d\n", omp_get_max_threads());
#endif
    std::printf("sum = %lld\n", sum);
}
// Output (with or without -fopenmp):
// sum = 29999994
```

Integer addition is associative, so the result is identical however the iterations are split. With floating-point sums, a parallel reduction adds in a different order and can change the last digits from run to run when the thread count changes. That is the same reordering issue as with `-ffast-math`.

### Q2: Choose a schedule for uneven work

`schedule(static)` gives each thread one contiguous block of iterations. That is ideal when every iteration costs the same, and the worst choice when costs vary, because one thread may get all the expensive ones:

```cpp
#include <cmath>
#include <cstdio>

// Iteration i costs O(i): a triangular workload
double work(int i) {
    double s = 0;
    for (int k = 0; k < i; ++k) s += std::sqrt(static_cast<double>(k));
    return s;
}

int main() {
    const int n = 20'000;
    double total = 0;
    // dynamic: threads grab chunks of 64 iterations as they finish, balancing the load
    #pragma omp parallel for reduction(+:total) schedule(dynamic, 64)
    for (int i = 0; i < n; ++i)
        total += work(i);
    std::printf("total = %.6e\n", total);
}
// Typical output (the last digits may vary with the thread count):
// total = 1.508305e+10
```

With `schedule(static)` and 8 threads, the last thread gets iterations 17,500 to 19,999, the most expensive ones, while the first finishes its block almost immediately. `dynamic` has a small overhead per chunk, so choose a chunk size that is large compared with that overhead but small compared with the total. `guided` starts with large chunks and shrinks them, which is often a good default for irregular loops.

### Q3: Use tasks for recursive parallelism

Loops are not the only shape. Recursive divide-and-conquer algorithms use tasks: one thread creates them inside a `single` region, and the team executes them:

```cpp
#include <cstdio>

long fib(int n) {
    if (n < 2) return n;
    if (n < 20) return fib(n - 1) + fib(n - 2);    // cutoff: small problems run serially
    long a = 0, b = 0;
    #pragma omp task shared(a)
    a = fib(n - 1);
    #pragma omp task shared(b)
    b = fib(n - 2);
    #pragma omp taskwait                            // wait for both children
    return a + b;
}

int main() {
    long result = 0;
    #pragma omp parallel
    {
        #pragma omp single                          // one thread starts the recursion
        result = fib(32);
    }
    std::printf("fib(32) = %ld\n", result);
}
// Output:
// fib(32) = 2178309
```

The cutoff matters: creating a task costs far more than computing `fib(10)`. Without it, the program would spend its time on task bookkeeping. `taskloop` gives the same task-based execution for loops whose iterations are very uneven.

---

## Notes

- OpenMP threads and other threading libraries (`std::thread` pools, TBB) do not know about each other. Mixing them can oversubscribe the machine. Set `OMP_NUM_THREADS` or call `omp_set_num_threads`.
- Exceptions must not escape a parallel region or task. Catch them inside and report through shared state.
- `#pragma omp simd` and `#pragma omp declare simd` are useful even without threads: they ask for vectorization and can be enabled with `-fopenmp-simd`, which does not link the threading runtime.
- MSVC's default `/openmp` only implements OpenMP 2.0 (no tasks, no `simd`). Use `/openmp:llvm` or Clang on Windows for modern OpenMP.
