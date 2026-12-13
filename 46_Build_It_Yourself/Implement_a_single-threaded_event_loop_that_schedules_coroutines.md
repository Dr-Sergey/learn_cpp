# Implement a single-threaded event loop that schedules coroutines

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/language/coroutines>  

---

## Topic Overview

C++20 coroutines are a language mechanism without a runtime. `co_await` suspends a function and hands its `std::coroutine_handle` to whatever the awaited object decides, but nothing in the standard library ever *resumes* it. Something has to keep track of suspended coroutines and resume them when what they wait for has happened. That something is an *event loop* (or scheduler), and every coroutine library (Asio, cppcoro, folly, libunifex, stdexec) contains one.

A minimal event loop needs:

- **A ready queue** of handles that can run now. The loop pops one and calls `resume()` until the coroutine suspends again.
- **A timer queue**: a min-heap of (deadline, handle). When nothing is ready, the loop advances time to the earliest deadline.
- **Awaitables** that put the current handle into one of those queues: `sleep_for`, `yield`, an event that other tasks can signal, and in a real system, I/O readiness from `epoll`, `kqueue` or IOCP.
- **A task type**, the coroutine's return type, whose `promise_type` decides how a coroutine starts and what happens when it ends.

Everything runs on one thread. Coroutines interleave only at `co_await` points, so the code between two `co_await`s runs without interruption and shared data needs no locks. This is the model of Node.js, Python's asyncio and most GUI toolkits, written here in about 100 lines of C++.

---

## Self-Assessment

### Q1: Implement the loop, a task type, sleep and an event

The loop below uses *virtual time*. When nothing is ready, it jumps straight to the next timer's deadline instead of sleeping. Behavior and output are the same as with real sleeping, but the program runs instantly and deterministically, which is also how such loops are unit-tested:

```cpp
#include <coroutine>
#include <cstdio>
#include <deque>
#include <exception>
#include <functional>
#include <queue>
#include <vector>

// A single-threaded event loop with a ready queue and a timer queue.
// Time is virtual: when nothing is ready, the loop jumps to the next timer instead of sleeping.
class EventLoop {
public:
    using Time = long long;                                 // milliseconds

    void schedule(std::coroutine_handle<> h) { ready_.push_back(h); }
    void schedule_at(Time when, std::coroutine_handle<> h) { timers_.push({when, next_seq_++, h}); }
    Time now() const noexcept { return now_; }

    void run() {
        while (!ready_.empty() || !timers_.empty()) {
            while (!ready_.empty()) {                       // run everything that is ready
                std::coroutine_handle<> h = ready_.front();
                ready_.pop_front();
                h.resume();
            }
            if (!timers_.empty()) {                         // then advance to the earliest timer
                Timer t = timers_.top();
                timers_.pop();
                now_ = t.when;
                ready_.push_back(t.handle);
            }
        }
    }

private:
    struct Timer {
        Time when;
        unsigned long long seq;                             // keeps equal deadlines in FIFO order
        std::coroutine_handle<> handle;
        bool operator>(const Timer& o) const { return when != o.when ? when > o.when : seq > o.seq; }
    };
    std::deque<std::coroutine_handle<>> ready_;
    std::priority_queue<Timer, std::vector<Timer>, std::greater<>> timers_;
    Time now_ = 0;
    unsigned long long next_seq_ = 0;
};

// A fire-and-forget coroutine: it starts when spawned and destroys its own frame when it ends.
struct Task {
    struct promise_type {
        Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; }
        std::suspend_always initial_suspend() noexcept { return {}; }   // wait for spawn()
        std::suspend_never final_suspend() noexcept { return {}; }      // frame frees itself
        void return_void() noexcept {}
        void unhandled_exception() noexcept { std::terminate(); }
    };
    std::coroutine_handle<promise_type> handle;
};

void spawn(EventLoop& loop, Task task) { loop.schedule(task.handle); }

// co_await sleep_for(loop, ms): resume this coroutine ms later.
struct Sleep {
    EventLoop& loop;
    EventLoop::Time delay;
    bool await_ready() const noexcept { return delay <= 0; }
    void await_suspend(std::coroutine_handle<> h) { loop.schedule_at(loop.now() + delay, h); }
    void await_resume() const noexcept {}
};
Sleep sleep_for(EventLoop& loop, EventLoop::Time ms) { return {loop, ms}; }

// A one-shot event: tasks wait for it; set() makes every waiter ready.
class Event {
public:
    explicit Event(EventLoop& loop) : loop_(loop) {}
    void set() {
        is_set_ = true;
        for (std::coroutine_handle<> h : waiters_) loop_.schedule(h);
        waiters_.clear();
    }
    auto wait() {
        struct Awaiter {
            Event& event;
            bool await_ready() const noexcept { return event.is_set_; }
            void await_suspend(std::coroutine_handle<> h) { event.waiters_.push_back(h); }
            void await_resume() const noexcept {}
        };
        return Awaiter{*this};
    }

private:
    EventLoop& loop_;
    bool is_set_ = false;
    std::vector<std::coroutine_handle<>> waiters_;
};

Task ticker(EventLoop& loop, const char* name, int period, int count) {
    for (int i = 1; i <= count; ++i) {
        co_await sleep_for(loop, period);
        std::printf("t=%3lld %s tick %d\n", loop.now(), name, i);
    }
}

Task waiter(EventLoop& loop, Event& ready) {
    std::printf("t=%3lld waiter: waiting for the event\n", loop.now());
    co_await ready.wait();
    std::printf("t=%3lld waiter: event received\n", loop.now());
}

Task setter(EventLoop& loop, Event& ready) {
    co_await sleep_for(loop, 250);
    std::printf("t=%3lld setter: setting the event\n", loop.now());
    ready.set();
}

int main() {
    EventLoop loop;
    Event ready(loop);
    spawn(loop, ticker(loop, "fast", 100, 3));
    spawn(loop, ticker(loop, "slow", 150, 2));
    spawn(loop, waiter(loop, ready));
    spawn(loop, setter(loop, ready));
    loop.run();
    std::printf("t=%3lld all tasks finished\n", loop.now());
}
// Output:
// t=  0 waiter: waiting for the event
// t=100 fast tick 1
// t=150 slow tick 1
// t=200 fast tick 2
// t=250 setter: setting the event
// t=250 waiter: event received
// t=300 slow tick 2
// t=300 fast tick 3
// t=300 all tasks finished
```

The output is the same with g++ and with Clang, and under AddressSanitizer with leak checking the program exits cleanly, so every coroutine frame was freed. At t=300 both tickers are due, and `slow` runs first because its timer was created first. The sequence number in `Timer` keeps equal deadlines in FIFO order, which a binary heap alone does not guarantee.

### Q2: What do `initial_suspend` and `final_suspend` decide about a task's lifetime?

The promise type is where coroutine lifetime is decided:

- **`initial_suspend` returns `suspend_always`**: calling `ticker(...)` only creates the frame and returns a `Task`. Nothing runs until `spawn` puts the handle into the ready queue. With `suspend_never`, the body would start immediately inside the caller, before the loop exists or the event is set up. That is convenient but harder to reason about.
- **`final_suspend` returns `suspend_never`**: when the body finishes, the frame destroys itself. That is what makes these tasks *fire-and-forget*, and it is why nobody calls `handle.destroy()`. The price is that nothing can wait for the task or receive its result, because the frame is gone the moment it completes.
- **`unhandled_exception` calls `std::terminate`**: an exception escaping a detached task has nowhere to go. A task type that returns results would store the exception in the promise and rethrow it in the awaiting coroutine.

The lifetime rules have sharp edges:

- **A `Task` that is created but never spawned leaks its frame**, because it is suspended at the start forever. Production task types own the handle and destroy it in the destructor unless it was handed off.
- **Coroutine parameters are copied into the frame, but references stay references.** `ticker` takes `EventLoop&` and `const char*`, which is safe because `main` owns the loop and the names are string literals. Passing a reference to a local of the spawning function would dangle as soon as that function returns, while the task keeps running.
- **A handle must be resumed only while suspended, and only once per suspension.** The ready queue holds each handle exactly once, and `Event::set` moves its waiters to the ready queue instead of resuming them inline, so a coroutine is never resumed from inside another coroutine's code.

### Q3: How do real event loops differ from this one?

| This loop | A production loop |
| --- | --- |
| virtual time | a monotonic clock. The loop sleeps in `epoll_wait`, `kevent` or `GetQueuedCompletionStatus` with a timeout equal to the next timer |
| timers and events only | I/O readiness or completion: a socket awaitable registers interest and its handle, and the OS wakes the loop |
| fire-and-forget tasks | `task<T>` that other coroutines can `co_await`, which propagates results, exceptions and cancellation. This is *structured concurrency*: a parent waits for its children |
| single-threaded | one loop per thread (Asio's `io_context` per thread), or a thread pool with work stealing. Waking a loop from another thread needs a thread-safe queue plus a wake-up mechanism (`eventfd`, a self-pipe, or posting a completion) |
| no cancellation | stop tokens: `sleep_for` and I/O awaitables must be removable from their queues when cancelled |

C++26's `std::execution` standardizes the vocabulary for this (schedulers, senders, `std::execution::task`, `counting_scope` for structured concurrency), so libraries built on it can share event loops. The core is still what this loop shows: suspended handles in queues, resumed by one dispatcher.

---

## Notes

- Coroutines need a scheduler. An event loop is a ready queue plus a timer queue, plus awaitables that enqueue the current handle.
- On one thread, code between two `co_await`s runs without interruption, so loop-local data needs no locks.
- `initial_suspend` decides whether a task starts eagerly or when spawned. `final_suspend` decides whether the frame frees itself (fire-and-forget) or waits to be destroyed by an owner (awaitable tasks).
- Break ties between equal deadlines with a sequence number. A heap is not stable.
- Virtual time makes schedulers testable: same logic, deterministic output, no sleeping.
- Coroutine reference parameters must outlive the coroutine, not just the call.
