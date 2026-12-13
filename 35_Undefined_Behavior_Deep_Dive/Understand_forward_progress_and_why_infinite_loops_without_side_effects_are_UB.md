# Understand forward progress and why infinite loops without side effects are UB

**Category:** Undefined Behavior Deep Dive  
**Standard:** C++11, C++26 (forward progress since C++11; P2809 trivial infinite loops in C++26)  
**Reference:** <https://en.cppreference.com/w/cpp/language/multithread>  

---

## Topic Overview

C++ lets the compiler assume that every thread eventually makes *progress*. The forward-progress rule ([intro.progress]) says an implementation may assume that any thread will eventually do one of these things:

- terminate,
- call a library I/O function,
- read or write through a `volatile` glvalue,
- perform a synchronization operation or an atomic operation.

A loop that runs forever while doing none of them, for example a loop that only computes in local variables, therefore has undefined behavior. The rule exists for optimization: it lets the compiler delete a loop whose results are unused without first proving that the loop terminates, which in general is impossible (it is the halting problem). The price is that a side-effect-free loop that *really* never ends can be "proven" to end.

| Loop | C++11-C++23 | C++26 |
| --- | --- | --- |
| `while (true) {}` (constant condition, empty body) | UB | Defined: loops forever (P2809) |
| Loop with no I/O, `volatile`, atomics or synchronization that never ends | UB | Still UB |
| Loop that checks an `std::atomic` flag, does I/O, or locks a mutex | Defined | Defined |
| Any loop that terminates | Defined | Defined |

C differs here: since C11, a loop whose controlling expression is a constant expression, such as `while (1)`, is exempt from the termination assumption. C++26 adopted a similar exemption, but only for *trivial* infinite loops: an empty body and a condition that is a constant expression evaluating to `true`.

In practice the rule bites in three places: compute-only searches that are expected never to finish, spin-waits on a plain (non-atomic) variable, and hand-written "halt" loops in embedded code. The first two are bugs regardless of the rule. The third was technically UB until C++26, although compilers kept such loops.

---

## Self-Assessment

### Q1: Show a compiler "proving" that an infinite loop terminates

This loop searches for a counterexample to Fermat's Last Theorem for cubes (a³ = b³ + c³). No counterexample exists, and with values up to 1,000 the cubes never overflow, so the loop really runs forever. It also has no side effects: it touches only local variables. So the compiler may assume it terminates, and the only way out of the loop is `return true`:

<!-- compile: flags -O2 -->
```cpp
#include <cstdio>

// Searches forever: there is no solution, and the search never overflows
bool fermat() {
    const unsigned MAX = 1000;
    unsigned a = 1, b = 1, c = 1;
    while (true) {
        if (a * a * a == b * b * b + c * c * c) return true;
        ++a;
        if (a > MAX) { a = 1; ++b; }
        if (b > MAX) { b = 1; ++c; }
        if (c > MAX) { c = 1; }
    }
}

int main() {
    if (fermat()) std::puts("Fermat's Last Theorem has been disproved!");
    else          std::puts("Fermat's Last Theorem has not been disproved.");
}
// Output with clang 19 or GCC 11 at -O2:
// Fermat's Last Theorem has been disproved!
```

At `-O0` the same program runs until you kill it. At `-O2` both GCC 11 and clang 19 compile `fermat()` to a single instruction that returns `true`:

```text
_Z6fermatv:            # g++ -O2 -S, x86-64
    movl    $1, %eax
    ret
```

The compiler did not search faster. It reasoned that the loop must terminate, that the `return true` is the only way out, and that the function therefore returns `true`. The program is wrong because it has UB, not because the optimizer is broken. The same reasoning happens when the loop *would* finish but its results are unused: then the whole loop is deleted, which is the optimization the rule was written for.

### Q2: What did C++26 change, and which loops are still UB?

P2809 ("Trivial infinite loops are not undefined behavior") makes one narrow class of loops well defined: a *trivially empty* iteration statement (`while (cond);`, `while (cond) {}`, `for (init; cond;) ;`, `do ; while (cond);`) whose condition is a constant expression that evaluates to `true`. Such a loop now behaves as if it repeatedly called `std::this_thread::yield()`, so it simply runs forever:

<!-- compile: fragment: intentionally never returns -->
```cpp
[[noreturn]] void halt() {
    while (true) {}      // C++26: defined, loops forever. C++23 and earlier: UB,
                         // although GCC and clang keep the loop in practice
}

[[noreturn]] void halt_portable() {
    while (true) {
        asm volatile("");    // GCC/Clang: an empty asm statement the compiler must keep
    }
}
```

Everything else is unchanged. The Fermat loop in Q1 is still UB in C++26, because its body is not empty. The rule is about the *loop*, not about whether it looks infinite: `while (keep_running) {}` on a plain `bool` is not a trivial infinite loop either, because its condition is not a constant expression, and it is also a data race if another thread writes `keep_running`.

Compiled with clang 19, `while (true) {}` became a jump to itself in every language mode checked (`-std=c++20` and `-std=c++2c`), so in practice the change matters less for code generation than for the standard's guarantees.

### Q3: How do you write a loop that legitimately runs until told to stop?

Give the loop an observable step on every iteration. In real code this is natural, because something has to tell the loop to stop, and that something is the progress step: an atomic load, a lock, or I/O:

```cpp
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

std::atomic<bool> stop{false};

void worker(long& iterations) {
    // The atomic load is a progress step: the compiler may not assume this
    // loop terminates on its own, and it must re-read `stop` every time.
    while (!stop.load(std::memory_order_relaxed)) {
        ++iterations;
    }
}

int main() {
    long iterations = 0;
    std::thread t(worker, std::ref(iterations));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    stop.store(true, std::memory_order_relaxed);
    t.join();
    std::printf("worker stopped after %s iterations\n", iterations > 0 ? "some" : "zero");
}
// Output: worker stopped after some iterations
```

With a plain `bool stop`, the same loop has a data race and, worse, the compiler may load `stop` once and spin forever on a register copy; that is the classic bug this rule and the memory model together forbid. `volatile bool` would force the re-read but still be a data race, so use `std::atomic`.

---

## Notes

- The forward-progress assumption is per thread. A thread blocked in a mutex, a condition variable or `std::atomic::wait` is making progress in the standard's sense, because it performs synchronization operations.
- UBSan and ASan do not detect this kind of UB. The symptom is a difference between `-O0` and `-O2` builds: a loop that hangs in debug builds but "finishes" or vanishes in release builds.
- Long-running compute searches (testing a conjecture, brute-forcing a hash) are fine as long as they eventually *use* their result, for example by printing it. The problem only arises when the loop truly never ends and has no observable effects.
- In freestanding and embedded code, `while (true) {}` and `for (;;) {}` halt loops are now well defined (C++26). For older standards, an empty `asm volatile("")` in the body, or a `__WFI()`/`__WFE()` wait-for-interrupt instruction, keeps the loop for GCC and Clang.
