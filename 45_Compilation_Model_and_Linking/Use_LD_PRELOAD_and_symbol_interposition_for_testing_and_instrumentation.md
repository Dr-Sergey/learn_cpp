# Use LD_PRELOAD and symbol interposition for testing and instrumentation

**Category:** Compilation Model and Linking  
**Standard:** Not version-specific (Linux/ELF; macOS and Windows equivalents noted)  
**Reference:** <https://man7.org/linux/man-pages/man8/ld.so.8.html>  

---

## Topic Overview

When the dynamic loader resolves a symbol such as `malloc` or `time`, it searches the loaded objects in order and takes the first definition it finds. Libraries listed in the `LD_PRELOAD` environment variable are loaded before everything else, so their definitions *interpose*: they replace the real ones for the whole process, without recompiling or relinking the program.

```bash
LD_PRELOAD=./libfaketime.so ./app        # app now calls our time() instead of libc's
```

An interposing function usually does its own work and then calls the real implementation, which it finds with `dlsym(RTLD_NEXT, "name")`: "the next definition after mine in the search order".

Typical uses:

| Use | Example |
| --- | --- |
| Testing | Fake `time()` or `clock_gettime()` for deterministic tests; make `write()` fail to test error paths |
| Instrumentation | Count or trace allocations (heaptrack, jemalloc's profiling), log file opens |
| Swapping implementations | Use jemalloc or tcmalloc instead of glibc malloc without relinking |
| Debugging | Catch double frees, record which library calls a function |

### Limits

Interposition only affects calls that go through the dynamic loader. It does *not* catch:

- calls inside a statically linked program, or to functions linked statically into the caller;
- calls the compiler inlined, or calls within a library that binds to its own symbols (`-fvisibility=hidden`, `-Bsymbolic`, `-fno-semantic-interposition`);
- direct system calls (`syscall(SYS_write, ...)`), and Go programs, which bypass libc;
- setuid and setgid programs, for which the loader ignores `LD_PRELOAD` for security.

---

## Self-Assessment

### Q1: Count and log every allocation a program makes

This preload library wraps `malloc` and `free`. The only subtle part is that `dlsym` itself may allocate, and printing with `printf` may allocate too. A thread-local guard prevents infinite recursion, and output goes through `write()`, which never allocates:

<!-- compile: needs Linux (dlfcn.h, LD_PRELOAD) -->
```cpp
// malloc_counter.cpp
// Build: g++ -O2 -fPIC -shared malloc_counter.cpp -o libmalloc_counter.so -ldl
#include <dlfcn.h>
#include <unistd.h>
#include <atomic>
#include <cstddef>
#include <cstdio>

namespace {
std::atomic<std::size_t> g_allocs{0}, g_bytes{0};
thread_local bool t_inside = false;

using malloc_fn = void* (*)(std::size_t);
malloc_fn real_malloc() {
    static malloc_fn fn = reinterpret_cast<malloc_fn>(dlsym(RTLD_NEXT, "malloc"));
    return fn;
}

struct Report {
    ~Report() {                                   // runs at program exit
        char line[96];
        int n = std::snprintf(line, sizeof line, "[malloc_counter] %zu allocations, %zu bytes\n",
                              g_allocs.load(), g_bytes.load());
        if (n > 0) (void)!write(STDERR_FILENO, line, static_cast<std::size_t>(n));
    }
} report;
}

extern "C" void* malloc(std::size_t size) {
    void* p = real_malloc()(size);
    if (!t_inside) {
        t_inside = true;
        ++g_allocs;
        g_bytes += size;
        t_inside = false;
    }
    return p;
}
```

```bash
$ g++ -O2 -fPIC -shared malloc_counter.cpp -o libmalloc_counter.so -ldl
$ LD_PRELOAD=./libmalloc_counter.so python3 -c pass
[malloc_counter] 2772 allocations, 5272969 bytes    # typical (Python 3.10, glibc 2.35)
```

Try it on `ls` and nothing is printed. GNU coreutils close stderr themselves just before exiting, so a report written from a destructor has nowhere to go. Real tools avoid this by writing to a file named in an environment variable.

`free` does not need wrapping here because the pointers still come from the real `malloc`. A full tracker also wraps `free`, `calloc`, `realloc`, `aligned_alloc` and `posix_memalign`, since programs call all of them, and C++'s `operator new` usually ends up in `malloc`.

### Q2: Make tests deterministic by faking the clock

Code that calls `time()` directly is hard to test. A preload library can pin the time to a value from an environment variable without touching the code under test:

<!-- compile: needs Linux (LD_PRELOAD) -->
```cpp
// fake_time.cpp
// Build: g++ -O2 -fPIC -shared fake_time.cpp -o libfake_time.so
#include <cstdlib>
#include <ctime>

extern "C" std::time_t time(std::time_t* out) {
    const char* env = std::getenv("FAKE_TIME");
    std::time_t now = env ? static_cast<std::time_t>(std::atoll(env)) : 0;
    if (out) *out = now;
    return now;
}
```

```bash
$ FAKE_TIME=1700000000 LD_PRELOAD=./libfake_time.so ./report_generator
Report generated at 2023-11-14 22:13:20 UTC
```

This works only for code that really calls the libc `time` symbol. Newer code often uses `clock_gettime` or `std::chrono::system_clock::now()`, which may call `clock_gettime` through the vDSO and never reach your function. In code you control, inject a clock interface instead (a `std::function` or template parameter), and keep `LD_PRELOAD` for binaries you cannot change.

### Q3: How do you interpose functions on macOS and Windows?

The idea exists everywhere, with different mechanisms:

- **macOS**: `DYLD_INSERT_LIBRARIES=./libhook.dylib ./app`. Because macOS uses two-level namespaces (each import records which library it comes from), plain redefinition does not work. Use the `__DATA,__interpose` section to list replacement pairs. System Integrity Protection strips `DYLD_*` variables for protected system binaries.
- **Windows**: there is no loader-level interposition. Tools patch the Import Address Table of a loaded module, or rewrite the first instructions of the target function to jump to the hook ("detours"). Microsoft Detours and MinHook are the usual libraries. Both require injecting a DLL into the process first.
- **Link-time alternative (GNU ld)**: `-Wl,--wrap=malloc` redirects calls to `malloc` into `__wrap_malloc` and makes `__real_malloc` refer to the original. This works for static linking too, but only for calls in the objects being linked.

---

## Notes

- `dlsym(RTLD_NEXT, ...)` requires `_GNU_SOURCE` in C. g++ defines it automatically. Older glibc versions also need `-ldl`.
- Keep interposers minimal and allocation-free: no `std::cout`, no `std::string`, no exceptions. They run inside the allocator, inside signal handlers, and before `main`.
- `ltrace` and `uftrace` use related techniques to trace library calls without writing any code.
- Interposition is also an attack vector. That is why the loader ignores `LD_PRELOAD` for setuid programs, and why hardened binaries use `-z now` and full RELRO.
