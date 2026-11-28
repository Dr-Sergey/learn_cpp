# Handle POSIX signals safely with async-signal-safe code

**Category:** Cross Platform Development  
**Standard:** C++11 (`std::signal`, `std::sig_atomic_t`); POSIX for `sigaction` and friends  
**Reference:** <https://man7.org/linux/man-pages/man7/signal-safety.7.html>  

---

## Topic Overview

A signal handler can run at *any* instruction of the interrupted thread: in the middle of `malloc`, while `std::cout` holds its internal lock, halfway through updating a container. Code in a handler can therefore only use functions that are safe to call from such a point. POSIX calls them *async-signal-safe*, and the list is short: `write`, `_exit`, `signal`, `sigaction`, `kill`, `read` and a few dozen more. It does **not** include `printf`, `std::cout`, `malloc`/`new`, `std::string`, `std::mutex`, `exit`, or anything that can throw.

The C++ standard is even stricter. A handler may only read and write lock-free atomic objects (or `volatile std::sig_atomic_t`), call `std::signal`, `std::abort`, `std::_Exit` or `std::quick_exit`, and use a few other "plain" operations. So the robust pattern is always the same: **do almost nothing in the handler, and handle the event in normal code**.

| Technique | Platform | How it works |
| --- | --- | --- |
| Set a flag | Everywhere | The handler stores to a `volatile std::sig_atomic_t` or lock-free `std::atomic`; the main loop checks it |
| Self-pipe trick | POSIX | The handler `write`s a byte to a pipe; an event loop (`poll`, `epoll`) wakes up |
| `signalfd` | Linux | Signals are delivered as data on a file descriptor, with no handler at all |
| A dedicated `sigwait` thread | POSIX | Block the signals in all threads; one thread calls `sigwait` and handles them as ordinary code |
| `SetConsoleCtrlHandler` | Windows | Ctrl+C and console close arrive as a callback on a *separate thread*, so normal synchronization works |

---

## Self-Assessment

### Q1: Shut down cleanly on SIGINT with a flag

The handler only records that the signal arrived. The main loop notices, finishes its current unit of work and exits normally, so destructors run, files are flushed and temporary files are removed:

```cpp
#include <atomic>
#include <csignal>
#include <cstdio>

static std::atomic<bool> g_stop{false};
static_assert(std::atomic<bool>::is_always_lock_free);   // required for use in a handler

extern "C" void on_signal(int) { g_stop.store(true, std::memory_order_relaxed); }

int main() {
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    int processed = 0;
    while (!g_stop.load(std::memory_order_relaxed)) {
        ++processed;                          // one unit of work
        if (processed == 3) std::raise(SIGINT);   // simulate Ctrl+C for this example
    }
    std::printf("stopped cleanly after %d items\n", processed);
}
// Output:
// stopped cleanly after 3 items
```

`std::raise` delivers the signal synchronously to the calling thread, which makes the example deterministic. A real Ctrl+C arrives asynchronously, but the flag works the same way. Waiting threads should also be woken, for example by giving blocking calls a timeout so they re-check the flag.

### Q2: Wake an event loop with the self-pipe trick

An event loop blocked in `poll` will not notice a flag until something else wakes it. Writing a byte to a pipe from the handler makes the signal a normal readable event:

<!-- compile: needs POSIX (unistd.h, poll.h) -->
```cpp
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

static int g_pipe[2];

extern "C" void on_signal(int sig) {
    const unsigned char b = static_cast<unsigned char>(sig);
    (void)!write(g_pipe[1], &b, 1);               // write() is async-signal-safe
}

int main() {
    pipe(g_pipe);
    fcntl(g_pipe[1], F_SETFL, O_NONBLOCK);       // never block inside the handler

    struct sigaction sa{};
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;                     // restart interrupted read()/write() calls
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);

    pollfd fds[] = {{g_pipe[0], POLLIN, 0} /*, sockets, timers, ... */};
    for (;;) {
        poll(fds, 1, -1);
        if (fds[0].revents & POLLIN) {
            unsigned char sig;
            read(g_pipe[0], &sig, 1);
            std::printf("got signal %d, shutting down\n", sig);   // normal code: printf is fine here
            break;
        }
    }
}
```

On Linux, `signalfd` does the same without a handler: block the signals with `sigprocmask`, then read `signalfd_siginfo` structs from the descriptor. In multi-threaded programs, block the signals in every thread (`pthread_sigmask` before creating threads) and handle them in one place, so a handler never interrupts a random worker.

### Q3: What goes wrong if a handler calls `printf` or `malloc`?

Suppose the main thread is inside `malloc`, holding the allocator's internal lock, when the signal arrives. If the handler calls `malloc` (directly, or through `printf`, `std::string` or `std::cout`), it tries to take the same lock on the same thread, and the program deadlocks. Or, with a non-recursive data structure update in progress, it corrupts the heap. These bugs are rare and timing-dependent, so they survive testing and appear in production.

Other common mistakes:

- **Calling `exit()`** from a handler runs `atexit` handlers and static destructors at an arbitrary point. Use `_exit()` if the handler must terminate immediately.
- **Not saving `errno`.** A handler that calls `write` may change `errno` under the interrupted code. Save it on entry and restore it on exit.
- **Throwing from a handler** is undefined behaviour.
- **Using `std::signal` in multi-threaded programs on POSIX**: its exact semantics vary between systems. Use `sigaction` there.

---

## Notes

- Signals such as SIGSEGV and SIGFPE that indicate a bug cannot usefully be "handled" and resumed. Crash reporters catch them only to write a minidump using async-signal-safe code, then terminate.
- `SIGPIPE` kills a process that writes to a closed socket by default. Network servers usually ignore it (`signal(SIGPIPE, SIG_IGN)`) and handle the `EPIPE` error instead.
- Windows has no POSIX signals beyond the C library's minimal `signal()`. Console events go through `SetConsoleCtrlHandler`, and services through the Service Control Manager.
- `std::jthread` with `std::stop_token` is a convenient way to propagate the shutdown request from the flag to worker threads.
