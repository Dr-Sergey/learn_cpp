# Understand structured concurrency with counting_scope and spawn

**Category:** Std Execution and Senders Receivers  
**Standard:** C++26  
**Reference:** <https://wg21.link/P3149>  

---

## Topic Overview

Structured concurrency is the idea that a child operation must always finish before its parent scope does. It is the async equivalent of the rule you already know for local variables: a local variable lives until the end of its scope, so anything that refers to it must also stop before the scope exits. Structured concurrency enforces the same discipline for async work.

In C++26 the tool for this is an *async scope*. `std::execution` provides two:

| Type | What it adds |
| --- | --- |
| `simple_counting_scope` | Counts associated work; `join()` waits for the count to reach zero |
| `counting_scope` | Everything above, plus `request_stop()` to cancel all associated work |

You never hand work to the scope directly. Instead you ask it for a *token* with `get_token()` and pass the token to one of three algorithms:

| Algorithm | Behaviour |
| --- | --- |
| `spawn(sndr, token)` | Starts `sndr` eagerly, returns `void`. Fire-and-forget, but tracked |
| `spawn_future(sndr, token)` | Starts `sndr` eagerly, returns a sender that yields its result later |
| `associate(sndr, token)` | Returns a lazy sender that is tracked by the scope once started |

`scope.join()` returns a sender that completes once every associated operation has finished. A scope must be joined before it is destroyed. Destroying a scope with work still outstanding calls `std::terminate`, so the rule is enforced rather than merely recommended.

Pre-standard libraries called this facility `async_scope` (libunifex and older stdexec). The standardized design (P3149) split it into the scope types and the token-based algorithms above.

The contrast with `std::thread::detach` is sharp:

```text
Unstructured (dangerous):        Structured (safe):

std::thread t(work);             ex::counting_scope scope;
t.detach();  // fire-and-forget  ex::spawn(work, scope.get_token());
// t might outlive the caller,   sync_wait(scope.join());
// touching destroyed locals!    // every spawned task has finished
```

---

## Self-Assessment

### Q1: Spawn tracked fire-and-forget tasks and join them

Spawn ten tasks onto the system's parallel scheduler, then wait for all of them with `join()`. Nothing after the `sync_wait` line runs until every spawned operation has completed with `set_value`, `set_error` or `set_stopped`:

<!-- compile: needs C++26 <execution> (counting_scope, spawn, get_parallel_scheduler) -->
```cpp
#include <execution>
#include <iostream>
#include <vector>

namespace ex = std::execution;

int main() {
    auto sched = ex::get_parallel_scheduler();
    ex::counting_scope scope;
    std::vector<int> results(10, 0);

    for (int i = 0; i < 10; ++i) {
        ex::spawn(ex::schedule(sched)
                      | ex::then([i, &results] { results[i] = i * i; }),
                  scope.get_token());          // starts now, tracked by scope
    }

    std::this_thread::sync_wait(scope.join()); // waits for all ten

    for (int i = 0; i < 10; ++i)
        std::cout << "results[" << i << "] = " << results[i] << '\n';
}
// Output:
// results[0] = 0
// results[1] = 1
// ...
// results[9] = 81
```

The tasks run concurrently and finish in any order, but the reads of `results` are safe because `join()` completes only after every write has happened. `spawn` requires the sender to complete with `set_value()` or `set_stopped()`. A sender that can fail must handle its error first, for example with `upon_error`, because there is nobody to deliver the error to.

### Q2: Use a scope to keep references to locals valid

Dangling references are a common async bug because the synchronization is something the programmer has to remember. With a scope, it becomes part of the code's structure. Here `local_data` lives on the stack and both tasks capture it by reference. The `join()` before returning is what makes that safe, and if you forget it, the scope's destructor terminates the program instead of letting the tasks read freed memory:

<!-- compile: needs C++26 <execution> (counting_scope, spawn, get_parallel_scheduler) -->
```cpp
#include <execution>
#include <iostream>
#include <string>

namespace ex = std::execution;

void process_request() {
    auto sched = ex::get_parallel_scheduler();
    ex::counting_scope scope;
    std::string local_data = "important data";

    ex::spawn(ex::schedule(sched) | ex::then([&local_data] {
                  std::cout << "Processing: " << local_data << '\n';
              }),
              scope.get_token());

    ex::spawn(ex::schedule(sched) | ex::then([&local_data] {
                  std::cout << "Also using: " << local_data << '\n';
              }),
              scope.get_token());

    std::this_thread::sync_wait(scope.join());
}   // local_data destroyed only after both tasks finished

int main() {
    process_request();
    std::cout << "All done\n";
}
```

That loud failure is a deliberate design choice. A forgotten `join()` is a bug that would otherwise surface as rare memory corruption. Calling `std::terminate` makes it fail on the first run instead.

### Q3: Compare a scope with `std::thread::detach`, and get a result back with `spawn_future`

| Aspect | `std::thread::detach()` | `counting_scope` + `spawn` |
| --- | --- | --- |
| Lifetime tracking | None | Every spawned operation is counted |
| Join guarantee | No | Yes, `join()`; destroying an unjoined scope terminates |
| Access to locals | Dangling references | Safe if you join before returning |
| Cancellation | Manual flags | `scope.request_stop()` signals every task's stop token |
| Errors | Uncaught exception terminates | Must be handled in the sender; `spawn_future` delivers them |
| New work after shutdown | Always accepted | `scope.close()` makes later `spawn` calls no-ops |

When you need the result of eagerly started work, use `spawn_future`. It starts the work immediately and gives you a sender that completes with the result, including errors, when you are ready for it:

<!-- compile: needs C++26 <execution> (counting_scope, spawn_future, get_parallel_scheduler) -->
```cpp
#include <execution>
#include <iostream>

namespace ex = std::execution;

int expensive_lookup() { return 42; }

int main() {
    auto sched = ex::get_parallel_scheduler();
    ex::counting_scope scope;

    // Starts running right away on the parallel scheduler:
    auto future = ex::spawn_future(
        ex::schedule(sched) | ex::then(expensive_lookup), scope.get_token());

    // ... do other work on this thread ...

    auto [value] = std::this_thread::sync_wait(std::move(future)).value();
    std::cout << "Lookup returned " << value << '\n';

    std::this_thread::sync_wait(scope.join());
}
// Output:
// Lookup returned 42
```

The lifetime picture shows why the scope matters. The function's frame cannot end until the scope has drained:

```text
detach():                        counting_scope:
+- function --------------+      +- function ----------------------+
| create data             |      | create data                     |
| thread.detach()         |      | spawn(work, scope.get_token())  |
| return (data destroyed) |      | sync_wait(scope.join())         |
+-------------------------+      | return (data destroyed safely)  |
  thread still running: UB       +---------------------------------+
```

---

## Notes

- C++26 has no `async_scope`. The standardized pieces are `simple_counting_scope`, `counting_scope`, `spawn`, `spawn_future` and `associate` (P3149). Older articles and libraries that use `async_scope::spawn(sndr)` map directly onto `spawn(sndr, scope.get_token())`.
- `join()` returns a sender, so inside a coroutine you can `co_await scope.join()` instead of blocking with `sync_wait`.
- `counting_scope::request_stop()` sends a cooperative stop request to every associated operation. Tasks that check their stop token can complete with `set_stopped`. The rest run to completion.
- `close()` stops the scope from accepting new work. After it, `spawn` silently drops the sender and `spawn_future` returns a sender that completes with `set_stopped`.
- The reference implementation, stdexec, exposes the same model. Check its headers for the exact names your version ships, since they tracked the proposal through several renames.
- Never `detach()` a thread that touches local data. Prefer `std::jthread` for a single background thread and a counting scope for fire-and-forget work inside sender pipelines.
