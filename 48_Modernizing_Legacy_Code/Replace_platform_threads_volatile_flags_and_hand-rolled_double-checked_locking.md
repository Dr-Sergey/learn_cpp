# Replace platform threads, `volatile` flags and hand-rolled double-checked locking

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++20  
**Reference:** <https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rconc-volatile>  

---

## Topic Overview

Before C++11, the language had no threads and no rules for shared memory. Code used the functions of the platform, `volatile` for flags, and tricks to avoid locks. The platform's functions are still correct. The flags and the tricks are data races, and since C++11 a data race is undefined behavior. Such code often works for years on x86, and fails on ARM or after a compiler update.

You can replace the parts one at a time, because the old and the new ones work together. `std::atomic` and `std::mutex` don't care whether a thread was started by `pthread_create`, `CreateThread` or `std::jthread`.

| Old | New |
| --- | --- |
| `volatile` flags and counters, `InterlockedIncrement`, `__sync_fetch_and_add` | `std::atomic` |
| `pthread_once`, double-checked locking | A `static` local variable, or `std::call_once` (Q2) |
| `pthread_mutex_t`, `CRITICAL_SECTION` | `std::mutex`, or `std::recursive_mutex` (Q3) |
| `pthread_rwlock_t`, `SRWLOCK` | `std::shared_mutex` (C++17) |
| `pthread_cond_t`, `CONDITION_VARIABLE` | `std::condition_variable` |
| `CreateEvent`, `SetEvent` | A small class, or `std::binary_semaphore` (Q3) |
| `pthread_create`, `CreateThread` | `std::jthread` (C++20), or `std::thread` |
| `pthread_cancel`, `TerminateThread` | `std::stop_token`, and a thread that cooperates |
| `__thread`, `TlsAlloc` | `thread_local` |

The table is also a good order of work. The first rows are small edits that fix real bugs. The last ones need a look at the design.

Before you start, run your tests with ThreadSanitizer. Its report is the list of races that they already reach. [The topic on ThreadSanitizer](../18_Tooling_and_Debugging/Use_ThreadSanitizer_and_stress_tests_to_find_data_races.md) shows how.

One kind of `volatile` stays: the one for hardware registers and for flags set by a signal handler. That is what the keyword is for. See [how `volatile` differs from `std::atomic`](../01_Core_Language_Fundamentals/Know_how_volatile_differs_from_atomic_and_when_each_is_appropriate.md).

---

## Self-Assessment

### Q1: How do you replace a thread that polls a `volatile` flag?

This class starts a thread that does something every millisecond, until the object is destroyed:

<!-- compile: needs a POSIX system (pthread.h, unistd.h) -->
```cpp
// poller.cpp, as found
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

class Poller {
public:
    Poller() : m_stop(false), m_polls(0) { pthread_create(&m_thread, NULL, &Poller::run, this); }
    ~Poller() { m_stop = true; pthread_join(m_thread, NULL); }
    int polls() const { return m_polls; }
private:
    static void* run(void* self) { static_cast<Poller*>(self)->loop(); return NULL; }
    void loop() { while (!m_stop) { ++m_polls; usleep(1000); } }
    pthread_t m_thread;
    volatile bool m_stop;
    volatile int m_polls;
};

int main() {
    Poller poller;
    usleep(20000);
    printf("%s\n", poller.polls() > 0 ? "polled" : "never ran");
}
```

Code like this has worked for years. ThreadSanitizer (GCC 11, `-fsanitize=thread`) reports both variables. This is the first of the two reports, shortened:

```text
WARNING: ThreadSanitizer: data race
  Read of size 4 at 0x7fffffffdf6c by main thread:
    #0 Poller::polls() const poller.cpp:10
  Previous write of size 4 at 0x7fffffffdf6c by thread T1:
    #0 Poller::loop() poller.cpp:13
```

**The first commit changes two words.** `volatile bool` becomes `std::atomic<bool>`, and `volatile int` becomes `std::atomic<int>`. The rest stays, `pthread_create` included. ThreadSanitizer is silent after that, and the bug is fixed.

**The second commit replaces the thread.** Here the polling interval has become a parameter:

```cpp
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stop_token>
#include <thread>
using namespace std::chrono_literals;

class Poller {
public:
    explicit Poller(std::chrono::milliseconds interval) : m_interval(interval) {}
    int polls() const { return m_polls; }
private:
    void loop(std::stop_token stop) {
        std::mutex mutex;
        std::unique_lock lock(mutex);
        std::condition_variable_any sleeper;
        while (!stop.stop_requested()) {
            ++m_polls;
            sleeper.wait_for(lock, stop, m_interval, [] { return false; });   // a sleep that a stop request ends
        }
    }
    std::chrono::milliseconds m_interval;
    std::atomic<int> m_polls = 0;
    std::jthread m_thread{[this](std::stop_token stop) { loop(stop); }};      // must be the last member
};

int main() {
    const auto start = std::chrono::steady_clock::now();
    {
        Poller poller(10s);
        while (poller.polls() == 0) std::this_thread::sleep_for(1ms);
        std::cout << "polled " << poller.polls() << " time\n";
    }                                                       // asks the thread to stop, and waits for it
    const auto elapsed = std::chrono::steady_clock::now() - start;
    std::cout << "stopped " << (elapsed < 5s ? "at once" : "after the whole interval") << "\n";
}
// Output:
// polled 1 time
// stopped at once
```

- **The destructor is gone.** [`std::jthread`](../10_Concurrency_and_Parallelism/Use_stdjthread_and_stop_tokens_C++20_for_cooperative_cancellation.md) asks its thread to stop and joins it. If you only have C++11, use `std::thread`, keep the atomic flag, and join in the destructor.
- **The thread is the last member, and that matters.** It starts when the member is initialized, so everything it uses must exist by then. It is also the first member to be destroyed, so the thread has ended before the others go away.
- **Stopping no longer waits for the sleep.** With `usleep`, the old destructor had to wait until the current sleep was over. That is nothing with one millisecond, and very noticeable with ten seconds. `std::condition_variable_any` takes the stop token and wakes up when a stop is requested.

One warning about the tools: for this timed wait, ThreadSanitizer in GCC 11 reports a `double lock of a mutex` that isn't there. It doesn't follow `pthread_cond_clockwait`, which the library uses. With `wait` in place of `wait_for`, the report is gone.

### Q2: What is wrong with double-checked locking, and what replaces it?

The pattern wants to avoid the lock when the object already exists:

<!-- compile: needs a POSIX system (pthread.h) -->
```cpp
// config.cpp, as found
#include <pthread.h>
#include <stdio.h>

class Config {
public:
    static Config* instance() {
        if (s_instance == NULL) {                      // read without the lock
            pthread_mutex_lock(&s_mutex);
            if (s_instance == NULL) s_instance = new Config;
            pthread_mutex_unlock(&s_mutex);
        }
        return s_instance;
    }
    int port() const { return m_port; }
private:
    Config() : m_port(8080) {}
    int m_port;
    static Config* volatile s_instance;
    static pthread_mutex_t s_mutex;
};
Config* volatile Config::s_instance = NULL;
pthread_mutex_t Config::s_mutex = PTHREAD_MUTEX_INITIALIZER;

void* worker(void*) { return Config::instance()->port() == 8080 ? NULL : (void*)1; }

int main() {
    pthread_t threads[4];
    for (int i = 0; i < 4; ++i) pthread_create(&threads[i], NULL, worker, NULL);
    for (int i = 0; i < 4; ++i) pthread_join(threads[i], NULL);
    puts("done");
}
```

The first check reads the pointer without the lock while another thread may be writing it. ThreadSanitizer reports that, and then a second race, which is the dangerous one (shortened again):

```text
WARNING: ThreadSanitizer: data race
  Read of size 4 at 0x7b0400000000 by thread T2:
    #0 Config::port() const config.cpp:15
  Previous write of size 8 at 0x7b0400000000 by thread T1 (mutexes: write M9):
    #0 operator new(unsigned long)
    #1 Config::instance() config.cpp:10
```

Thread T2 uses the object, and nothing guarantees that it sees a finished one. The new pointer may become visible before the contents that T1 wrote. `volatile` doesn't order these two for other threads.

On Windows, this can look different. By default, Microsoft's compiler gives `volatile` extra ordering guarantees on x86 and x64 (`/volatile:ms`), so the pattern works there. For ARM, the default is `/volatile:iso`, without those guarantees. The code compiles for ARM64, and the race is back. Microsoft itself recommends `/volatile:iso` together with explicit synchronization.

The language does the job now:

```cpp
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// For almost every case: a static variable in the function. The language initializes it once.
class Config {
public:
    static const Config& instance() {
        static const Config config;
        return config;
    }
    int port() const { return m_port; }
private:
    Config() { std::cout << "Config created\n"; }
    int m_port = 8080;
};

// For something that belongs to an object, or needs an argument: std::call_once.
class Connection {
public:
    void use(const std::string& server) {
        std::call_once(m_opened, [&] { open(server); });
    }
private:
    void open(const std::string& server) {
        if (++m_attempts == 1) throw std::runtime_error("no answer from " + server);
        std::cout << "connected to " << server << " on attempt " << m_attempts << "\n";
    }
    std::once_flag m_opened;
    int m_attempts = 0;
};

int main() {
    {
        std::vector<std::jthread> threads;
        for (int i = 0; i < 4; ++i) threads.emplace_back([] { (void)Config::instance().port(); });
    }
    Connection connection;
    try {
        connection.use("db1");
    } catch (const std::exception& error) {
        std::cout << error.what() << "\n";              // the flag isn't set: the next call tries again
    }
    connection.use("db1");
    connection.use("db1");
}
// Output:
// Config created
// no answer from db1
// connected to db1 on attempt 2
```

- **A `static` local variable is initialized once**, by the first thread that gets there. The others wait. That is guaranteed since C++11, unless the build turns it off: search your build files for `-fno-threadsafe-statics` and `/Zc:threadSafeInit-`.
- **`std::call_once` is for the rest:** a member of an object, or an initialization that needs an argument. If the function throws, the flag stays unset, and the next caller tries again. (Test that case without ThreadSanitizer: with GCC 11, the second attempt hangs under it.)
- **The end of the program has changed.** The old object was never destroyed. A `static` object is destroyed at exit, while a detached thread or another static object may still use it. If that can happen, `static const Config& config = *new Config;` keeps the old behavior.

### Q3: Which replacements behave differently from the original?

The most common surprise is a signal that comes before anybody waits for it. A Windows event remembers it. A condition variable doesn't:

```cpp
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <semaphore>
using namespace std::chrono_literals;

// An auto-reset event: CreateEvent(NULL, FALSE, FALSE, NULL), SetEvent, WaitForSingleObject.
class AutoResetEvent {
public:
    void set() {
        { std::lock_guard lock(m_mutex); m_signaled = true; }
        m_changed.notify_one();
    }
    bool wait_for(std::chrono::milliseconds timeout) {
        std::unique_lock lock(m_mutex);
        if (!m_changed.wait_for(lock, timeout, [this] { return m_signaled; })) return false;
        m_signaled = false;
        return true;
    }
private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    bool m_signaled = false;
};

int main() {
    std::mutex mutex;
    std::condition_variable condition;
    condition.notify_one();                              // nobody is waiting yet
    std::unique_lock lock(mutex);
    std::cout << "condition variable: "
              << (condition.wait_for(lock, 50ms) == std::cv_status::timeout ? "the signal is lost\n" : "woken\n");

    AutoResetEvent event;
    event.set();
    event.set();
    std::cout << "event, set twice:   " << (event.wait_for(50ms) ? "first wait returns, " : "lost, ")
              << (event.wait_for(50ms) ? "second one too\n" : "second one times out\n");

    std::binary_semaphore semaphore(0);
    semaphore.release();                                 // a second release() here would be undefined
    std::cout << "semaphore:          " << (semaphore.try_acquire_for(50ms) ? "the signal is kept\n" : "lost\n");
}
// Output:
// condition variable: the signal is lost
// event, set twice:   first wait returns, second one times out
// semaphore:          the signal is kept
```

`AutoResetEvent` behaves like the Windows one, so you can put it in place of `CreateEvent` without studying every use. A flag next to the condition variable does the remembering. [`std::binary_semaphore`](../10_Concurrency_and_Parallelism/Use_stdcounting_semaphore_and_stdbinary_semaphore_C++20.md) is shorter, but it counts: releasing it twice without a wait in between is undefined, while a second `SetEvent` does nothing.

| Old | What is different | What to do |
| --- | --- | --- |
| `CRITICAL_SECTION` | A thread may enter one that it already owns. Locking a `std::mutex` twice is undefined. A test program hung with GCC 11, and got a `std::system_error` with Microsoft's library | Start with `std::recursive_mutex`. Later, split the function into a public one that locks and a private one that doesn't |
| `pthread_cancel`, `TerminateThread` | The standard has nothing that ends a thread from outside | Check the stop token in every loop, and give every blocking call a timeout |
| `WaitForMultipleObjects` | A thread can wait for one condition variable only | Protect all the conditions with one mutex, and wait for "any of them" |
| `pthread_create` returns an error code | The constructor of `std::thread` throws `std::system_error` | Catch it where the old code checked the result |
| `pthread_join` delivers a `void*` | `join` returns nothing | Use `std::async` or a `std::promise` |
| Priority, CPU affinity | Not in the standard library | Pass `native_handle()` to the platform's function |
| Stack size | It must be known when the thread starts, and `std::thread` has no parameter for it | Keep the platform's function for this thread |

Ending a thread by force was never safe, by the way. Microsoft's documentation for `TerminateThread` says that a critical section owned by the thread is not released, and neither is the lock of the heap, if the thread was allocating memory. If the program calls it at shutdown and sometimes hangs there, this is a likely reason.

---

## Notes

- `volatile` doesn't synchronize threads. Replace it with `std::atomic` first. It is a small edit, and it works with the old thread functions.
- Replace double-checked locking with a `static` local variable, or with `std::call_once` for members and for initialization with arguments.
- Make a `std::jthread` the last member of its class, and let it wait on something that a stop request can interrupt.
- A condition variable forgets a signal that nobody waits for. A Windows event keeps it. Use a flag under the mutex.
- `CRITICAL_SECTION` is recursive, `std::mutex` isn't.
- Run ThreadSanitizer before and after each step.
