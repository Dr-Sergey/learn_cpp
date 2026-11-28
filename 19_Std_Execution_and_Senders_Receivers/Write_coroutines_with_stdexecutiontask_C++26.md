# Write coroutines with std::execution::task (C++26)

**Category:** Std Execution and Senders Receivers  
**Standard:** C++26 (P3552)  
**Reference:** <https://en.cppreference.com/w/cpp/execution/task>  

---

## Topic Overview

C++20 added coroutines as a language feature but shipped no coroutine *type* for asynchronous work, so every library brought its own `task<T>` (cppcoro, folly, Asio's `awaitable`, libunifex). C++26 standardizes one that integrates with the sender/receiver model:

```cpp
template <class T = void, class Environment = std::execution::env<>>
class std::execution::task;
```

The essentials:

- **A `task` is a sender.** Calling a coroutine that returns `task<T>` creates the coroutine frame but does not run the body. It runs when the task is started: by `co_await` in another task, or by any sender consumer such as `std::this_thread::sync_wait` or `std::execution::spawn`.
- **Inside a task, any sender can be `co_await`ed.** A value completion becomes the result of the `co_await` expression (a `std::tuple` if there are several values), an error completion is thrown as an exception, and a stopped completion cancels the coroutine without resuming it.
- **Results and errors.** `co_return v;` completes with `set_value(v)`. An exception that escapes the body completes with `set_error(std::exception_ptr)`. `co_yield std::execution::with_error(e);` reports an error without throwing.
- **Scheduler affinity.** After every `co_await`, the coroutine resumes on the scheduler it was started on, even if the awaited work finished on another thread. This makes it safe to touch thread-affine state between suspension points. To run part of the work elsewhere, `co_await std::execution::starts_on(other_scheduler, work)`.
- **Cancellation** comes from the receiver's stop token, which awaited senders inherit automatically. `co_await std::execution::read_env(std::get_stop_token)` gives the coroutine the token itself.

---

## Self-Assessment

### Q1: Write a task that awaits other tasks and handles their errors

Tasks compose like ordinary function calls, with exceptions crossing `co_await` boundaries:

<!-- compile: needs C++26 std::execution::task -->
```cpp
#include <execution>
#include <print>
#include <stdexcept>
#include <string>
#include <vector>

namespace ex = std::execution;

ex::task<int> parse(std::string text) {
    if (text.empty()) throw std::invalid_argument("empty input");
    co_return std::stoi(text);
}

ex::task<int> total(std::vector<std::string> items) {
    int sum = 0;
    for (const auto& item : items) {
        try {
            sum += co_await parse(item);         // runs the child task to completion
        } catch (const std::invalid_argument& e) {
            std::println("skipped: {}", e.what());
        }
    }
    co_return sum;
}

int main() {
    auto [sum] = std::this_thread::sync_wait(total({"1", "2", "", "39"})).value();
    std::println("total: {}", sum);
}
// Output:
// skipped: empty input
// total: 42
```

Note that the parameters are taken *by value*. A coroutine's body runs later than the call that created it, so reference parameters to temporaries (like the `std::vector` built from the braced list here) would dangle by the time the body ran.

### Q2: Offload work to another scheduler and come back

Because a task resumes on the scheduler it started on, moving a piece of work to a thread pool is one `co_await`, and the code after it is back on the original context:

<!-- compile: needs C++26 std::execution::task and parallel_scheduler -->
```cpp
#include <execution>
#include <print>
#include <thread>

namespace ex = std::execution;

int crunch(int n) { int s = 0; for (int i = 1; i <= n; ++i) s += i; return s; }

ex::task<void> report(ex::scheduler auto pool) {
    auto home = std::this_thread::get_id();
    int result = co_await ex::starts_on(pool, ex::just(1000) | ex::then(crunch));
    std::println("result {} computed elsewhere, resumed at home: {}",
                 result, std::this_thread::get_id() == home);
}

int main() {
    ex::run_loop loop;                                        // "home" context
    std::jthread driver([&] { loop.run(); });
    std::this_thread::sync_wait(
        ex::starts_on(loop.get_scheduler(), report(ex::get_parallel_scheduler())));
    loop.finish();
}
// Output:
// result 500500 computed elsewhere, resumed at home: true
```

This is the main ergonomic advantage over writing the same pipeline with `then` and `continues_on`: the control flow reads top to bottom, with loops, `try`/`catch` and local variables, while staying a sender that composes with `when_all`, scopes and cancellation.

### Q3: How does `task` compare with C++23's `std::generator`, and with writing senders directly?

| | `std::generator<T>` (C++23) | `std::execution::task<T>` (C++26) | Sender pipelines |
| --- | --- | --- | --- |
| Purpose | Lazily produce a sequence | One asynchronous result | One asynchronous result |
| Synchronous? | Yes, `co_yield` hands values to the consumer | No, can suspend on any sender | No |
| Allocation | Coroutine frame (often elided) | Coroutine frame per task | Usually none: operation states are built in place |
| Readability for branching logic | n/a | Excellent | Becomes nested `let_value` chains |
| Best for | Iteration | Application-level async logic | Reusable algorithms, hot paths, library building blocks |

A reasonable split is to write library primitives as sender algorithms and application logic as tasks, which `co_await` those primitives.

---

## Notes

- The second template parameter, `Environment`, customizes the task: its allocator, the scheduler type it remembers (`task_scheduler`, type-erased, by default), its stop-source type, and the error types it can complete with.
- If an exception escapes the body and `set_error(std::exception_ptr)` is not among the task's declared error completions, `std::terminate` is called. That is why the default error types contain exactly `std::exception_ptr`.
- Implementations were still arriving in 2026. stdexec (NVIDIA's reference implementation) provides `exec::task`, close to the standard design, for experimenting today.
- Keep coroutine parameters by value, or make sure referenced objects outlive the task, since the body runs after the call returns.
