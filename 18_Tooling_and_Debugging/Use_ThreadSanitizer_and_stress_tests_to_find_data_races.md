# Use ThreadSanitizer and stress tests to find data races

**Category:** Tooling and Debugging  
**Standard:** C++17  
**Reference:** <https://clang.llvm.org/docs/ThreadSanitizer.html>  

---

## Topic Overview

A *data race* is two threads accessing the same memory location at the same time, at least one of them writing, with no synchronization ordering the accesses. In C++ a data race is undefined behavior, and its symptoms depend on timing: wrong results under load, crashes that never reproduce in the debugger, code that "worked a thousand times". A thousand passing runs is not evidence of correctness, only evidence that those runs did not hit the bad interleaving.

Two techniques cover this, and they complement each other:

- **ThreadSanitizer (TSan)** instruments every memory access and every synchronization operation. Whenever two accesses in a run are not ordered by *happens-before*, it reports a race, with both stacks, even if the interleaving that would corrupt data never occurred in that run.
- **Stress tests** run many threads in tight loops to make rare interleavings likely. They find what TSan cannot: lost updates in correctly synchronized but wrongly designed code, deadlocks, starvation and broken invariants.

```bash
clang++ -g -O1 -fsanitize=thread prog.cpp -o prog   # g++ accepts the same flags
./prog
```

| Strategy | Finds | Deterministic? | Cost |
| --- | --- | --- | --- |
| ThreadSanitizer | Data races, lock-order inversions | Yes, for races on executed paths | typically 5-15x slower, 5-10x memory |
| Stress testing | Timing bugs, deadlocks, lost updates | No | as long as you let it run |
| Helgrind (Valgrind) | Races, lock misuse | Yes | much slower than TSan |
| Model checking (CBMC, TLA+) | Bugs in all interleavings of a small model | Yes | exponential in model size |

TSan runs on Linux and macOS with GCC and Clang. It cannot be combined with AddressSanitizer or MemorySanitizer, so it needs its own build and its own CI job.

---

## Self-Assessment

### Q1: Introduce a data race, read the TSan report, and fix it

`++counter` on a plain `int` is a load, an add and a store. Two threads can both load the same value and both store value + 1, losing an increment:

<!-- compile: norun: data race on purpose; run it under TSan -->
```cpp
#include <iostream>
#include <thread>

int shared_counter = 0;

void increment(int n) {
    for (int i = 0; i < n; ++i)
        ++shared_counter;            // BUG: unsynchronized read-modify-write
}

int main() {
    std::thread t1(increment, 100000);
    std::thread t2(increment, 100000);
    t1.join();
    t2.join();
    std::cout << "Counter: " << shared_counter << '\n';
}
```

Built with `g++ -g -O1 -fsanitize=thread` on Linux, the first run reports (trimmed: the libstdc++ frames between `increment` and the thread start are removed):

```text
WARNING: ThreadSanitizer: data race (pid=636)
  Read of size 4 at 0x555555558154 by thread T2:
    #0 increment(int) race.cpp:7 (race+0x13e9)

  Previous write of size 4 at 0x555555558154 by thread T1:
    #0 increment(int) race.cpp:7 (race+0x140a)

  Location is global 'shared_counter' of size 4 at 0x555555558154 (race+0x000000004154)

  Thread T2 (tid=641, running) created by main thread at:
    #0 pthread_create ...
    #2 main race.cpp:13 (race+0x148c)
```

The report names both accesses, the variable, and where each thread was created.

Without TSan, the symptom depends on the optimizer. Five runs of a g++ 11 `-O0` build printed 163389, 100000, 173120, 129275 and 136008. At `-O2` the compiler, entitled to assume no other thread touches `shared_counter`, turns the whole loop into a single `add %edi, shared_counter` instruction. Five runs printed 200000 every time, even though the race is still there. A test that checks the total would pass, while TSan reports the race on every run.

For a counter, the fix is an atomic. `memory_order_relaxed` is enough because only the increment itself must be indivisible. Nothing else is published through the counter:

```cpp
#include <atomic>
#include <iostream>
#include <thread>

std::atomic<int> shared_counter{0};

void increment(int n) {
    for (int i = 0; i < n; ++i)
        shared_counter.fetch_add(1, std::memory_order_relaxed);
}

int main() {
    std::thread t1(increment, 100000);
    std::thread t2(increment, 100000);
    t1.join();
    t2.join();
    std::cout << "Counter: " << shared_counter.load() << '\n';
}
// Output: Counter: 200000
```

When several variables must change together, use a mutex instead. TSan understands `std::mutex`, `std::condition_variable`, atomics and pthreads, and checks that every access to shared data is ordered by them.

### Q2: Design a stress test for a concurrent data structure

A useful stress test is many threads, many operations, no sleeps, and a check that sees every result. Here, four producers push 80000 distinct values through a queue and four consumers pop them. Each value counts how often it arrived, so the test detects both lost and duplicated items:

```cpp
#include <atomic>
#include <cstdio>
#include <mutex>
#include <optional>
#include <queue>
#include <thread>
#include <vector>

template <class T>
class ConcurrentQueue {
public:
    void push(T value) {
        std::lock_guard lock(mtx_);
        queue_.push(std::move(value));
    }
    std::optional<T> try_pop() {
        std::lock_guard lock(mtx_);
        if (queue_.empty()) return std::nullopt;
        T value = std::move(queue_.front());
        queue_.pop();
        return value;
    }
private:
    std::mutex mtx_;
    std::queue<T> queue_;
};

int main() {
    constexpr int producers = 4, consumers = 4, per_producer = 20000;
    constexpr int total = producers * per_producer;

    ConcurrentQueue<int> queue;
    std::vector<std::atomic<int>> arrivals(total);   // how often each value arrived
    std::atomic<int> consumed{0};

    std::vector<std::thread> threads;
    for (int p = 0; p < producers; ++p)
        threads.emplace_back([&, p] {
            for (int i = 0; i < per_producer; ++i)
                queue.push(p * per_producer + i);
        });
    for (int c = 0; c < consumers; ++c)
        threads.emplace_back([&] {
            while (consumed.load() < total)          // tight loop: no sleep
                if (auto v = queue.try_pop()) {
                    arrivals[*v].fetch_add(1);
                    consumed.fetch_add(1);
                }
        });
    for (auto& t : threads) t.join();

    int lost = 0, duplicated = 0;
    for (auto& a : arrivals) {
        lost += a.load() == 0;
        duplicated += a.load() > 1;
    }
    std::printf("consumed %d of %d, lost %d, duplicated %d\n", consumed.load(), total, lost, duplicated);
}
// Output: consumed 80000 of 80000, lost 0, duplicated 0
```

Design rules that make stress tests effective:

- **No sleeps in the hot loop.** Sleeping gives the scheduler room and hides the interleavings you are looking for. `std::this_thread::yield()` at irregular intervals varies timing without slowing the test much.
- **Check invariants that cover every operation**, such as counts per value or sums, not just "no crash".
- **Run with more threads than cores**, so threads are preempted in the middle of operations.
- **Repeat.** `ctest --repeat until-fail:100` reruns a test until it fails, and running the same test under TSan turns a rare corruption into a deterministic report.

### Q3: How do you handle intentional races and third-party noise, and what does TSan's overhead buy?

Code sometimes "accepts" a race, typically an approximate statistics counter. That is still undefined behavior: the compiler may assume no other thread writes the variable and transform the code accordingly. The C++ way to express "approximate is fine" is a relaxed atomic. A separate relaxed load and store compiles to plain moves on mainstream CPUs, can lose concurrent increments, but is not a data race, so there is nothing for TSan to report:

```cpp
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

class RequestStats {
public:
    void record_exact() { exact_.fetch_add(1, std::memory_order_relaxed); }
    void record_approx() {                       // may lose updates, but no UB
        approx_.store(approx_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    }
    long exact() const { return exact_.load(std::memory_order_relaxed); }
    long approx() const { return approx_.load(std::memory_order_relaxed); }
private:
    std::atomic<long> exact_{0};
    std::atomic<long> approx_{0};
};

int main() {
    RequestStats stats;
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 100000; ++i) {
                stats.record_exact();
                stats.record_approx();
            }
        });
    for (auto& t : threads) t.join();
    std::printf("exact: %ld\n", stats.exact());
    std::printf("approx <= exact: %s\n", stats.approx() <= stats.exact() ? "yes" : "no");
}
// Output:
// exact: 400000
// approx <= exact: yes
```

For races inside third-party code you cannot fix, use a suppressions file kept in the repository. Each line is a report type and a pattern matched against the function, file or library names in the report's stacks:

```text
# tsan.supp
race:third_party/legacy_logger/*
called_from_lib:libvendor.so
```

```bash
TSAN_OPTIONS="suppressions=tsan.supp halt_on_error=1 second_deadlock_stack=1" ./tests
```

Suppress only races you have analyzed. A pattern that is too broad hides real bugs in your own code.

The overhead pays for the bookkeeping that makes TSan deterministic. For every 8 bytes of application memory, TSan keeps several *shadow words*, each recording a recent access: which thread, whether it was a write, and that thread's logical clock. Every synchronization operation (mutex lock and unlock, atomic acquire and release, thread start and join) updates *vector clocks* that model happens-before. On each access, TSan compares against the stored accesses from other threads: if one of them is a write and neither access happens before the other, that is a race. This also explains TSan's limits. It only sees races on paths that execute, it keeps a bounded access history (a race between accesses far apart in time can be missed), and it cannot see synchronization done in uninstrumented code or inline assembly.

---

## Notes

- TSan must be its own build: it cannot be combined with ASan or MSan. UBSan can be added to it.
- Build TSan jobs with `-O1` or `-O2` and `-g`. `-O0` makes the heavy instrumentation even slower.
- TSan also reports lock-order inversions (potential deadlocks), use of a destroyed mutex, and unsafe calls in signal handlers.
- `TSAN_OPTIONS=halt_on_error=1` makes CI fail on the first report.
- On some recent Linux kernels with older compilers, TSan aborts at startup with "unexpected memory mapping". Running the program under `setarch $(uname -m) -R` (no address randomization) works around it.
- Prefer `std::atomic` for shared counters and flags, and a mutex for anything that must change together. Both are understood by TSan without annotations.
