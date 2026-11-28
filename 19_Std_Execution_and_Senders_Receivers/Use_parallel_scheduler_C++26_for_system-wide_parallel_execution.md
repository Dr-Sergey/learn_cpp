# Use parallel_scheduler (C++26) for system-wide parallel execution

**Category:** Std Execution and Senders Receivers  
**Standard:** C++26 (P2079)  
**Reference:** <https://wg21.link/P2079>  

---

## Topic Overview

The sender/receiver model separates *what* to run from *where* it runs, but the original P2300 design shipped only one concrete execution context: `run_loop`, a single-threaded queue you drive yourself. Every program that wanted parallelism had to bring its own thread pool. C++26 adds a standard one:

```cpp
std::execution::parallel_scheduler sched = std::execution::get_parallel_scheduler();
```

`get_parallel_scheduler()` returns a handle to a process-wide execution context with these properties:

- **Shared.** Every call returns a scheduler for the same underlying context, so libraries that use it do not each create their own pool and oversubscribe the machine.
- **Parallel forward progress.** Work submitted to it runs on threads that guarantee *parallel forward progress*, so it is suitable for CPU-bound work and `bulk` algorithms. Blocking inside it for long periods (waiting on I/O or locks) defeats its purpose.
- **Bulk-aware.** It customizes `bulk`, `bulk_chunked` and `bulk_unchunked`, so `bulk(sched, n, f)` splits the index range across worker threads instead of running it serially.
- **Replaceable.** The standard leaves the implementation to the platform. By default it can map to the operating system's pool (such as Grand Central Dispatch or the Windows thread pool) or a library-provided one, and an application can substitute its own backend at link time through the `std::execution::system_context_replaceability` namespace.

---

## Self-Assessment

### Q1: Run a parallel loop with `bulk` on the parallel scheduler

`bulk` runs a function for every index in a range after its predecessor completes. On the parallel scheduler the indices are spread across worker threads:

<!-- compile: needs C++26 std::execution::parallel_scheduler -->
```cpp
#include <execution>
#include <iostream>
#include <numeric>
#include <vector>

namespace ex = std::execution;

int main() {
    std::vector<double> data(1'000'000);
    std::iota(data.begin(), data.end(), 0.0);

    auto work = ex::schedule(ex::get_parallel_scheduler())
              | ex::bulk(ex::par, data.size(), [&](std::size_t i) { data[i] = data[i] * 0.5; })
              | ex::then([&] { return std::reduce(data.begin(), data.end()); });

    auto [sum] = std::this_thread::sync_wait(std::move(work)).value();
    std::cout << sum << '\n';
}
// Output:
// 2.5e+11
```

Since C++26, `bulk` takes an execution policy first (`ex::par` here: the calls may run in parallel), then the number of indices, then the function. `bulk_chunked` gives the function a whole index range per call instead of one index, which reduces per-call overhead for very cheap bodies.

### Q2: Why is a shared, system-wide scheduler better than each library creating a pool?

Imagine an application that uses three libraries, each of which creates a thread pool sized to the number of cores. On a 16-core machine there are now 48 busy threads competing for 16 cores, plus the application's own threads. The result is context switching, cache thrashing and unpredictable latency, a problem known as *oversubscription*.

A single process-wide context lets every component share one set of workers that the platform can size correctly, integrate with OS-level scheduling (priorities, energy efficiency on mobile, NUMA placement), and replace in one place if the application has special needs. This is the same reasoning behind Apple's Grand Central Dispatch and Intel's oneTBB global arena.

### Q3: How do you replace the default backend?

An application that already has a carefully tuned pool (for example in a game engine or a database) can make `get_parallel_scheduler()` use it. The hook is a function in the `std::execution::system_context_replaceability` namespace, `query_parallel_scheduler_backend()`, which returns a `std::shared_ptr` to an object implementing the `parallel_scheduler_backend` interface. The implementation provides a weak default, and defining your own version at link time overrides it:

<!-- compile: fragment: sketch of a replacement backend -->
```cpp
namespace std::execution::system_context_replaceability {
    std::shared_ptr<parallel_scheduler_backend> query_parallel_scheduler_backend() {
        static auto backend = std::make_shared<MyEngineBackend>(engine_thread_pool());
        return backend;
    }
}
```

The backend interface receives *schedule* and *bulk* requests in type-erased form, so a backend is a small adapter over an existing pool. Replacement happens once for the whole program, so libraries keep calling `get_parallel_scheduler()` and automatically use the application's choice.

---

## Notes

- The name changed during standardization: early revisions of P2079 called it `system_scheduler` and `system_context`.
- `parallel_scheduler` is for CPU-bound work. For I/O, use an I/O-aware context (an Asio `io_context`, an `io_uring` loop) and move to the parallel scheduler only for computation.
- Before standard library support arrives, stdexec provides `exec::static_thread_pool` and an implementation of the system context for experimentation.
- The scheduler compares equal to other `parallel_scheduler` objects for the same context, so code can detect that it is already running there and skip a transition.
