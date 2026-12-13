# Understand what runs before main and after it returns

**Category:** Compilation Model and Linking  
**Standard:** C++11  
**Reference:** <https://en.cppreference.com/w/cpp/utility/program/exit>  

---

## Topic Overview

`main` is neither the first nor the last code a C++ program runs. Between the operating system starting the process and `main`'s first line, and again after `main` returns, the C++ runtime runs a well-defined (and partly implementation-defined) sequence:

```text
process starts
  OS loader maps the executable and its shared libraries; library initializers run
  C runtime entry point (_start, mainCRTStartup) sets up the heap, stdio, argv
  static initialization: zero-initialization and constant initialization (often already in the binary)
  dynamic initialization of namespace-scope objects: in order within a file, unordered across files
main(argc, argv)
  ... function-local statics are initialized the first time control passes their definition ...
return from main  ==  std::exit(status)
  destroy the main thread's thread_local objects
  destroy static objects and run std::atexit handlers, interleaved in reverse order
  flush and close C streams (stdout, files opened with fopen)
process ends with the exit status
```

`return` from `main` is not the only way out, and the alternatives skip different parts of the shutdown:

| Ending | Locals of active functions | `thread_local` (this thread) | static objects | handlers run | C streams flushed |
| --- | --- | --- | --- | --- | --- |
| `return` from `main` | `main`'s locals | yes | yes | `atexit` | yes |
| `std::exit(status)` | **no** | yes | yes | `atexit` | yes |
| `std::quick_exit(status)` | no | no | **no** | `at_quick_exit` | **no** |
| `std::_Exit(status)` | no | no | no | none | implementation-defined |
| `std::abort()` | no | no | no | none (raises `SIGABRT`) | implementation-defined, usually not |
| `std::terminate()` | no | no | no | terminate handler, then `abort` by default | as for `abort` |

---

## Self-Assessment

### Q1: In what order do static objects, `main`, and `atexit` handlers run?

```cpp
#include <cstdio>
#include <cstdlib>

struct Noisy {
    const char* name;
    explicit Noisy(const char* n) : name(n) { std::printf("construct %s\n", name); }
    ~Noisy() { std::printf("destroy %s\n", name); }
};

Noisy first("global 1");
Noisy second("global 2");

void on_exit() { std::printf("atexit handler\n"); }

Noisy& lazy() {
    static Noisy n("function-local static");
    return n;
}

int main() {
    std::printf("main begins\n");
    std::atexit(on_exit);          // registered after both globals were constructed
    lazy();                        // constructed after the registration
    Noisy local("local in main");
    std::printf("main returns\n");
}
// Output:
// construct global 1
// construct global 2
// main begins
// construct function-local static
// construct local in main
// main returns
// destroy local in main
// destroy function-local static
// atexit handler
// destroy global 2
// destroy global 1
```

The same output appears with g++ on Linux and Clang with the MSVC runtime on Windows. The rules behind it:

- **Within one translation unit**, namespace-scope objects are constructed in definition order. Across translation units the order is unspecified, which is the static initialization order fiasco.
- **Function-local statics** are constructed when control first reaches them, thread-safely since C++11.
- **At exit, static destruction and `atexit` handlers form one list in reverse order.** A handler registered *after* an object finished construction runs *before* that object's destructor, and vice versa. Here the handler was registered after the globals but before the function-local static, so it runs between their destructors.

### Q2: What happens to objects when a program calls `std::exit` or `std::quick_exit`?

`std::exit` does not unwind the stack. Locals of every function still active are simply abandoned, although static objects are still destroyed:

```cpp
#include <cstdio>
#include <cstdlib>

struct Noisy {
    const char* name;
    explicit Noisy(const char* n) : name(n) { std::printf("construct %s\n", name); }
    ~Noisy() { std::printf("destroy %s\n", name); }
};

Noisy global("global");

void fatal_error() {
    Noisy in_function("local in fatal_error");
    std::printf("calling std::exit\n");
    std::exit(0);
}

int main() {
    Noisy local("local in main");
    fatal_error();
}
// Output:
// construct global
// construct local in main
// construct local in fatal_error
// calling std::exit
// destroy global
```

Neither local is destroyed. A `std::lock_guard` would not unlock, a `std::ofstream` would not flush or close its buffer, and a temporary file guard would not remove its file. For a clean shutdown from deep inside a program, throw an exception that `main` catches, or return an error up the call chain. Keep `std::exit` for situations where no cleanup is wanted or possible.

`std::quick_exit` skips even the static destructors. It runs only the handlers registered with `std::at_quick_exit` and then ends the process *without flushing C streams*. Anything still sitting in the `stdout` buffer is lost, which includes all output when `stdout` is a pipe or a file:

```cpp
#include <cstdio>
#include <cstdlib>

struct Noisy {
    const char* name;
    explicit Noisy(const char* n) : name(n) { std::printf("construct %s\n", name); }
    ~Noisy() { std::printf("destroy %s\n", name); }
};

Noisy global("global");

void on_quick_exit() {
    std::printf("at_quick_exit handler\n");
    std::fflush(stdout);           // quick_exit does not flush C streams
}

int main() {
    std::at_quick_exit(on_quick_exit);
    Noisy local("local");
    std::printf("calling std::quick_exit\n");
    std::quick_exit(0);
}
// Output:
// construct global
// construct local
// calling std::quick_exit
// at_quick_exit handler
```

Without the `fflush` in the handler, the same program prints *nothing at all* when its output is piped. That was the case both on Linux (g++ 11) and on Windows (Clang 19). `quick_exit` exists for programs whose static destructors are slow or unsafe to run, for example while other threads are still active. The price is doing all necessary cleanup explicitly in the handlers.

### Q3: What goes wrong during shutdown, and how do you avoid it?

Most shutdown bugs come from code still running while objects are being destroyed:

- **A static destructor uses another static that is already gone.** A logger, registry or allocator constructed *after* its user is destroyed *before* it. Fix the order by construction (call the dependency's accessor in the dependent's constructor), or make long-lived infrastructure immortal: `static Logger& log = *new Logger;`.
- **Threads still running at exit.** A detached thread, or a thread pool that was never stopped, may touch static objects during or after their destruction. That is undefined behavior. Stop and join all threads before `main` returns. A `std::thread` that is still joinable when destroyed calls `std::terminate`, and `std::jthread` requests stop and joins automatically.
- **Unflushed output.** `std::abort`, `std::quick_exit`, crashes and `std::_Exit` may lose buffered C stream output, and iostreams buffers are not flushed either when destructors don't run. Log important messages with an explicit flush, or write diagnostics to unbuffered `stderr`.
- **Work in `atexit` handlers or static destructors that needs a working runtime**: creating threads, loading libraries, or using objects of other translation units. Keep shutdown code minimal. Prefer explicit cleanup in `main`, in RAII objects owned by `main`.

Before `main`, the corresponding rule is to keep dynamic initialization of globals simple and independent of other files. `constinit` (C++20) guarantees compile-time initialization, and a function-local static gives "construct on first use" with a well-defined order.

---

## Notes

- Returning from `main` is equivalent to calling `std::exit` with the return value, after `main`'s own locals have been destroyed.
- Static objects and `atexit` handlers are processed in reverse order of construction completion and registration, as one combined list.
- `std::exit` skips the destructors of locals in active functions, and `std::quick_exit` also skips static destructors and the final stdio flush.
- Uncaught exceptions call `std::terminate`. Whether the stack is unwound first is implementation-defined, so don't rely on destructors running.
- Shared libraries have their own constructors and destructors (`.init_array`/`.fini_array` on ELF, `DllMain` on Windows), which run when the library is loaded and unloaded. Keep them trivial too.
- Join every thread before `main` returns.
