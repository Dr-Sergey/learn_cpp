# Use the preprocessor well: X-macros, `__VA_OPT__`, and include guards

**Category:** Compilation Model and Linking  
**Standard:** C++17, C++20 (`__has_include` C++17; `__VA_OPT__` C++20)  
**Reference:** <https://en.cppreference.com/w/cpp/preprocessor/replace>  

---

## Topic Overview

Modern C++ has replaced most uses of macros: `constexpr` for constants, inline functions and templates for code generation, `if constexpr` for many conditional paths, and modules for interfaces. The preprocessor still does a few jobs that nothing else can:

| Job | Tool | Why not something else |
| --- | --- | --- |
| Prevent double inclusion | Include guards or `#pragma once` | Headers are pasted as text in phase 4 |
| Platform and feature selection | `#if`, `#ifdef`, `__has_include`, `__cpp_lib_*` | Code for other platforms may not even parse |
| Stringizing source text | `#x` | Reflection-free way to get an expression's spelling (assert messages) |
| Token pasting | `a##b` | Generate identifiers |
| Repeating one list in several shapes | X-macros | Until C++26 reflection, the only way to keep an enum and its names in sync without duplication |
| Call-site information | `__FILE__`, `__LINE__` | (`std::source_location` now covers most uses) |

Rules that keep macros safe:

- Parenthesize every parameter and the whole expansion: `#define SQUARE(x) ((x) * (x))`.
- Wrap statement-like macros in `do { ... } while (0)` so they behave as one statement after `if`.
- Never pass arguments with side effects (`SQUARE(i++)` evaluates `i++` twice).
- Use long, prefixed, upper-case names (`MYLIB_ASSERT`), since macros ignore namespaces and scopes.
- `#undef` helper macros at the end of the header that defines them.

---

## Self-Assessment

### Q1: Keep an enum and its names in sync with an X-macro

An X-macro defines a list once as calls to a macro named `X` (or any name), then expands the list several times with different definitions of `X`. Adding an entry updates every expansion:

```cpp
#include <cstdio>
#include <string_view>

#define COLOR_LIST(X) \
    X(red,   0xFF0000) \
    X(green, 0x00FF00) \
    X(blue,  0x0000FF)

enum class Color {
#define X(name, rgb) name,
    COLOR_LIST(X)
#undef X
};

constexpr std::string_view to_string(Color c) {
    switch (c) {
#define X(name, rgb) case Color::name: return #name;
        COLOR_LIST(X)
#undef X
    }
    return "unknown";
}

constexpr unsigned rgb_of(Color c) {
    switch (c) {
#define X(name, rgb) case Color::name: return rgb;
        COLOR_LIST(X)
#undef X
    }
    return 0;
}

int main() {
    for (Color c : {Color::red, Color::green, Color::blue})
        std::printf("%-6s #%06X\n", to_string(c).data(), rgb_of(c));
}
// Output:
// red    #FF0000
// green  #00FF00
// blue   #0000FF
```

`#name` turns the identifier into a string literal, so the names cannot drift from the enumerators. In C++26 reflection can generate `to_string` from the enum directly, but X-macros remain useful when the same list must also feed tables, tests, or C code.

### Q2: Write a logging macro that accepts zero or more arguments with `__VA_OPT__`

A variadic macro that forwards `__VA_ARGS__` after a fixed argument used to leave a dangling comma when called with no extra arguments. C++20's `__VA_OPT__(x)` expands to `x` only if there are variadic arguments:

```cpp
#include <cstdio>

#define LOG(level, fmt, ...) \
    std::printf("[%s] %s:%d: " fmt "\n", level, "main.cpp", __LINE__ __VA_OPT__(,) __VA_ARGS__)

int main() {
    LOG("info", "starting");                     // no arguments: no trailing comma
    LOG("warn", "disk %d%% full", 91);
    LOG("error", "%s failed after %d tries", "upload", 3);
}
// Output:
// [info] main.cpp:7: starting
// [warn] main.cpp:8: disk 91% full
// [error] main.cpp:9: upload failed after 3 tries
```

The string literal `fmt` is pasted next to the other literals, so phase 6 concatenates them into one format string. That only works with literal format strings, which is also what lets compilers check `printf` arguments. Before C++20 this needed the GNU extension `, ##__VA_ARGS__`, which MSVC handled differently. `__VA_OPT__` is portable. (In real code, prefer `__FILE__` or `std::source_location` over a hard-coded file name.)

### Q3: Include guards or `#pragma once`?

Both prevent a header's contents from being processed twice in one translation unit:

```cpp
// Standard include guard: works everywhere
#ifndef MYLIB_GEOMETRY_H
#define MYLIB_GEOMETRY_H
// ... declarations ...
#endif // MYLIB_GEOMETRY_H

// Non-standard but universally supported by GCC, Clang, MSVC, Intel and others
#pragma once
```

`#pragma once` is shorter and cannot collide. Guards fail silently if two different headers use the same macro name, a real risk with generic names like `UTILS_H`. Its weakness is that the compiler must decide whether two paths are "the same file". When the same header exists as two copies (in a build directory and a source directory, or through symlinks on some network filesystems), it may be included twice. Guards compare a macro, so they handle copies correctly. Modern compilers also optimize guards so they are as fast as `#pragma once`.

Either is fine for project-internal headers. For widely distributed libraries, a guard with a unique prefix (or both) is the conservative choice.

---

## Notes

- `__has_include(<header>)` (C++17) and the `__cpp_*` / `__cpp_lib_*` feature-test macros are the right way to adapt to the compiler and library, instead of checking compiler version numbers.
- `#if` evaluates integer constant expressions only. It cannot see `constexpr` variables, `sizeof` or types, because those do not exist yet in phase 4.
- Macros are not exported from C++20 named modules. Code that needs a macro from a library must still `#include` a header (or import a header unit).
- `gcc -dM -E - < /dev/null` lists every predefined macro, which is handy for finding platform and compiler macros.
