# Understand object lifetime and the four storage durations

**Category:** Memory and Ownership  
**Standard:** C++11, C++20 (`thread_local` C++11; implicit object creation and `std::construct_at` C++20)  
**Reference:** <https://en.cppreference.com/w/cpp/language/lifetime>  

---

## Topic Overview

Two different things are easily confused:

- **Storage duration** says how long the *memory* exists.
- **Lifetime** says how long the *object* in that memory exists. It begins when the object's initialization completes and ends when its destructor starts (or when the storage is released or reused).

Storage can exist without an object: memory from `malloc`, a byte buffer before placement `new`, an object after an explicit destructor call. Using an object outside its lifetime is undefined behavior, even though the memory is still there. Most dangling-reference bugs and many `std::launder` and `start_lifetime_as` questions come down to this distinction.

| Storage duration | Objects | Storage exists | Lifetime begins / ends |
| --- | --- | --- | --- |
| **automatic** | local variables, parameters | while the block runs | at the definition / at the end of the block, in reverse order |
| **static** | namespace-scope variables, `static` members and locals | for the whole program | before `main` (namespace scope) or on first pass through the definition (function-local) / after `main` returns, in reverse order of construction |
| **thread** | `thread_local` variables | for the life of the thread | first use (or thread start) / when the thread exits, before static objects for the main thread |
| **dynamic** | objects created by `new`, allocators, `construct_at` | from allocation to deallocation | when constructed / when destroyed: you decide |

Temporaries are a fifth case. They live until the end of the full-expression that created them, unless they are bound directly to a reference, which extends their lifetime to the reference's.

---

## Self-Assessment

### Q1: Trace when objects of each storage duration begin and end

A type that prints in its constructor and destructor makes lifetimes visible:

```cpp
#include <cstdio>
#include <memory>

struct Tracer {
    const char* name;
    explicit Tracer(const char* n) : name(n) { std::printf("  begin %s\n", name); }
    ~Tracer() { std::printf("  end   %s\n", name); }
};

Tracer global("static (namespace scope)");

Tracer& local_static() {
    static Tracer t("static (function-local)");
    return t;
}

Tracer& per_thread() {
    thread_local Tracer t("thread (function-local)");
    return t;
}

int main() {
    std::printf("main starts\n");
    {
        Tracer a("automatic");
        auto d = std::make_unique<Tracer>("dynamic");
        local_static();
        per_thread();
        const Tracer& r = Tracer("temporary bound to a reference");
        Tracer("temporary");
        std::printf("leaving the block\n");
    }
    std::printf("main returns\n");
}
// Output:
//   begin static (namespace scope)
// main starts
//   begin automatic
//   begin dynamic
//   begin static (function-local)
//   begin thread (function-local)
//   begin temporary bound to a reference
//   begin temporary
//   end   temporary
// leaving the block
//   end   temporary bound to a reference
//   end   dynamic
//   end   automatic
// main returns
//   end   thread (function-local)
//   end   static (function-local)
//   end   static (namespace scope)
```

g++ with libstdc++ and Clang with the MSVC runtime print the same sequence. Reading it from top to bottom:

- The namespace-scope static is constructed before `main` runs.
- The plain temporary ends at the semicolon of its full-expression. The temporary bound to `r` lives as long as `r`.
- At the end of the block, locals are destroyed in reverse order of definition: `r`'s temporary, then `d` (whose destructor deletes the dynamic object), then `a`.
- After `main` returns, the main thread's `thread_local` objects are destroyed first, then static objects in reverse order of their construction.

### Q2: Create and destroy objects in raw storage correctly

When code manages storage itself (containers, pools, unions, memory-mapped data), object lifetime has to be managed explicitly. The C++20 tools are `std::construct_at` and `std::destroy_at`. C++20 also made a long-standing practice legal: for *implicit-lifetime* types (scalars, and classes with a trivial destructor and at least one trivial constructor), `malloc` and similar functions create the objects implicitly.

```cpp
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

struct Point { int x, y; };                      // implicit-lifetime type

int main() {
    // 1. Implicit-lifetime type in malloc'd storage: the object is created implicitly (C++20).
    auto* p = static_cast<Point*>(std::malloc(sizeof(Point)));
    p->x = 3;
    p->y = 4;
    std::printf("point %d,%d\n", p->x, p->y);
    std::free(p);

    // 2. std::string has a non-trivial constructor: create it explicitly.
    alignas(std::string) unsigned char buffer[sizeof(std::string)];
    std::string* s = std::construct_at(reinterpret_cast<std::string*>(buffer), "first object");
    std::printf("%s\n", s->c_str());
    std::destroy_at(s);                          // lifetime ends; the storage stays

    // 3. Reuse the storage: use the pointer that construct_at returns for the new object.
    std::string* t = std::construct_at(reinterpret_cast<std::string*>(buffer), "second object");
    std::printf("%s\n", t->c_str());
    std::destroy_at(t);
}
// Output:
// point 3,4
// first object
// second object
```

Rules that keep such code correct:

- **Every constructed object is destroyed exactly once**, unless its destructor is trivial and nothing depends on it running.
- **After `destroy_at`, the old object is gone.** Using `s` after the first `destroy_at` is undefined behavior, even though `buffer` still holds the bytes.
- **Use the pointer the construction returns.** In most cases a pointer to the old object refers to the new one automatically, if it is the same type and *transparently replaceable*. When that is not guaranteed (for example, objects with `const` or reference members before C++20, or base-class subobjects), pass the old pointer through `std::launder`.
- **Implicit creation covers only implicit-lifetime types.** A `std::string` in `malloc`'d memory still needs `construct_at` or placement `new`. To reinterpret existing bytes (such as a buffer read from a file) as an implicit-lifetime object, use `std::start_lifetime_as` (C++23).

### Q3: Choose a storage duration, and avoid the classic lifetime traps

| Prefer | When | Trap |
| --- | --- | --- |
| automatic | almost always: the size is known and the object is not needed after the scope | returning a pointer or reference to a local; capturing locals by reference in a lambda that outlives them |
| dynamic, owned by a smart pointer | the size or lifetime is decided at run time, polymorphism, large objects | raw `new` without a single clear owner |
| static | program-wide constants (`constexpr`, `constinit`), lazily created singletons | the initialization order fiasco between translation units, destruction order at exit |
| thread | per-thread caches, counters, scratch buffers | objects outlived by the work that uses them, such as a thread pool task holding a pointer into another thread's `thread_local` |

A `thread_local` variable gives each thread its own instance, created on that thread's first use:

```cpp
#include <cstdio>
#include <thread>
#include <vector>

int next_id() {
    thread_local int counter = 0;              // one counter per thread
    return ++counter;
}

int main() {
    int last[3] = {};
    std::vector<std::thread> threads;
    for (int t = 0; t < 3; ++t)
        threads.emplace_back([t, &last] {
            for (int i = 0; i < 1000 * (t + 1); ++i) last[t] = next_id();
        });
    for (auto& th : threads) th.join();
    std::printf("thread 0: %d, thread 1: %d, thread 2: %d, main: %d\n", last[0], last[1], last[2], next_id());
}
// Output: thread 0: 1000, thread 1: 2000, thread 2: 3000, main: 1
```

The static destruction order causes a subtle trap: a static object whose destructor uses another static that was constructed *later* runs after that other object is already destroyed. The usual fix for long-lived infrastructure (loggers, registries) is a function-local static that is never destroyed:

```cpp
Logger& logger() {
    static Logger* instance = new Logger;   // intentionally never deleted: usable during shutdown
    return *instance;
}
```

The operating system reclaims the memory at exit. If the object must flush something, flush explicitly at a known point before `main` returns.

---

## Notes

- Lifetime is about objects and storage duration is about memory. An object can end before its storage does, never after.
- Locals are destroyed in reverse order of definition, and static and thread-local objects in reverse order of construction.
- A temporary lives until the end of its full-expression unless bound directly to a reference. Binding through a function's return value does *not* extend it.
- Pair every `construct_at` with `destroy_at` (or let a container do it), and use the pointer `construct_at` returns.
- `constinit` guarantees that a static is initialized at compile time, which removes it from the initialization order problem entirely.
- Detached threads that still run during program exit can touch static objects that are being destroyed. Join threads before `main` returns.
