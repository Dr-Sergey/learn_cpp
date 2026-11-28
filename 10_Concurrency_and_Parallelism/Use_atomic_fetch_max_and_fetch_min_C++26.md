# Use atomic fetch_max and fetch_min (C++26)

**Category:** Concurrency and Parallelism  
**Standard:** C++26 (P0493)  
**Reference:** <https://en.cppreference.com/w/cpp/atomic/atomic/fetch_max>  

---

## Topic Overview

"Remember the largest value any thread has seen" is a common concurrent operation: peak memory use, maximum request latency, the highest sequence number processed. Before C++26 the standard way was a compare-exchange loop:

```cpp
void update_max(std::atomic<int>& peak, int value) {
    int current = peak.load(std::memory_order_relaxed);
    while (current < value &&
           !peak.compare_exchange_weak(current, value, std::memory_order_relaxed)) {
        // current was reloaded by compare_exchange_weak; try again
    }
}
```

C++26 (P0493) adds the operation directly to `std::atomic<T>` for integers and pointers, and to `std::atomic_ref<T>`:

```cpp
peak.fetch_max(value, std::memory_order_relaxed);   // returns the previous value
low.fetch_min(value);
```

Like `fetch_add`, each performs a read-modify-write atomically and returns the value held *before* the operation. Free-function forms `std::atomic_fetch_max` and `std::atomic_fetch_max_explicit` exist too. Some hardware has native instructions for this (Arm's `LDSMAX`/`LDUMAX` in the Large System Extensions, many GPU architectures), so the library version can be faster than a loop. Where it does not, the implementation uses a compare-exchange loop internally, and the code is still shorter and harder to get wrong.

---

## Self-Assessment

### Q1: Track the peak value across threads with the portable loop

This version works today and is what `fetch_max` replaces. Each thread reports values, and the shared atomic ends up holding the maximum:

```cpp
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

void update_max(std::atomic<int>& peak, int value) {
    int current = peak.load(std::memory_order_relaxed);
    while (current < value &&
           !peak.compare_exchange_weak(current, value, std::memory_order_relaxed)) {
    }
}

int main() {
    std::atomic<int> peak{0};
    std::vector<std::jthread> workers;
    for (int t = 0; t < 4; ++t)
        workers.emplace_back([&peak, t] {
            for (int i = 0; i < 100'000; ++i)
                update_max(peak, (i * 7 + t * 13) % 99'991);   // pseudo-random latencies
        });
    workers.clear();                                            // join all threads
    std::printf("peak = %d\n", peak.load());
}
// Output:
// peak = 99990
```

Two details matter. The loop exits as soon as the stored value is already larger (`current < value` fails), so it does not write needlessly. And on failure `compare_exchange_weak` updates `current` with the value it found, so the loop does not need a separate reload.

### Q2: Rewrite it with C++26 `fetch_max`

<!-- compile: needs C++26 atomic fetch_max (libstdc++ 16, libc++ 24) -->
```cpp
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

int main() {
    std::atomic<int> peak{0};
    std::atomic<int> floor{1'000'000};
    std::vector<std::jthread> workers;
    for (int t = 0; t < 4; ++t)
        workers.emplace_back([&, t] {
            for (int i = 0; i < 100'000; ++i) {
                int sample = (i * 7 + t * 13) % 99'991;
                peak.fetch_max(sample, std::memory_order_relaxed);
                floor.fetch_min(sample, std::memory_order_relaxed);
            }
        });
    workers.clear();
    std::printf("peak = %d, floor = %d\n", peak.load(), floor.load());
}
// Output:
// peak = 99990, floor = 0
```

Relaxed ordering is enough for statistics like these: nobody uses the peak to decide whether other memory is ready. If the value were used to publish data ("the highest index that is fully written"), the writer would need `memory_order_release` and readers `memory_order_acquire`.

### Q3: Is `fetch_max` always a write?

Semantically yes: it is a read-modify-write operation, even when the stored value is already larger and does not change. That has consequences. It takes the cache line in exclusive mode, so it causes the same cache-line contention as a store, and it participates in the modification order of the atomic. If most calls do not change the value, as with a maximum that stabilizes early, checking first with a relaxed load can be much cheaper under contention:

```cpp
if (value > peak.load(std::memory_order_relaxed))
    peak.fetch_max(value, std::memory_order_relaxed);   // only contend when it might change
```

The hand-written loop in Q1 already behaves like this, since it never attempts the compare-exchange when the current value is larger.

---

## Notes

- `fetch_max`/`fetch_min` are provided for integral and pointer specializations of `std::atomic` and `std::atomic_ref`. Floating-point versions came separately in P3008 (also C++26).
- Pointer comparison uses the implementation-defined total order (as with `std::less<T*>`), so `fetch_max` on pointers works even for unrelated objects.
- Feature-test macro: `__cpp_lib_atomic_min_max` (202403L).
- For very hot counters, per-thread local maxima combined at the end avoid contention entirely.
