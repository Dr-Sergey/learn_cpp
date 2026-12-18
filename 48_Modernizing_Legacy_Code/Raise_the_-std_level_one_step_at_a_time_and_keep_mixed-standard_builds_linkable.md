# Raise the `-std` level one step at a time and keep mixed-standard builds linkable

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++14, C++17, C++20, C++23, C++26  
**Reference:** <https://clang.llvm.org/docs/DiagnosticsReference.html>  

---

## Topic Overview

The obvious way to modernize a build is to change `-std=c++14` to `-std=c++20` in one commit. On a large codebase that is the wrong way. Every revision of the standard breaks some old code. When three revisions' worth of breakage arrives at once, the errors spread over hundreds of files, and nobody can tell which change caused which failure. Third-party libraries make it harder: some arrive as prebuilt binaries compiled with the old standard, and they stay that way.

Move one revision at a time, in four steps:

1. **Fix in advance.** While the build still uses the old standard, turn on the warnings that predict the next one. Fix what they find in ways that are valid in both standards.
2. **Trial build.** Add a CI job that builds and tests with the next standard, on every compiler you ship with. At first it doesn't block merges. It reports what step 1 missed.
3. **Switch.** Make the new standard the default once the trial job is clean. Keep the old one in CI for as long as releases built with it are supported.
4. **Clean up.** Delete the shims and `#if __cplusplus` branches that existed only for the old standard.

Each revision has its typical breakage. The language changes below make old code stop compiling or change its meaning. The library removals (`auto_ptr`, `bind1st`, `random_shuffle` and others) are listed in the topic on recognizing deprecated and removed features.

| Step | What typically breaks | Early warning in Clang 19, in the old mode |
| --- | --- | --- |
| C++03 to C++11 | New keywords (`char16_t`, `nullptr`, `constexpr`, `noexcept`, `static_assert`, `thread_local`). Narrowing conversions inside braces. `"%"PRId64`: a macro written right after a string literal is now a user-defined-literal suffix. | `-Wc++11-compat` |
| C++11 to C++14 | `constexpr` member functions are no longer implicitly `const`, so calls on `const` objects stop compiling. | `-Wconstexpr-not-const` (on by default) |
| C++14 to C++17 | `register` and dynamic exception specifications (`throw(X)`) are ill-formed. `noexcept` becomes part of the function type, which changes mangled names. | `-Wdeprecated-register` and `-Wc++17-compat-mangling` (both on by default), `-Wdeprecated-dynamic-exception-spec` (in `-Wdeprecated`) |
| C++17 to C++20 | New keywords (`concept`, `requires`, `char8_t`, `co_await`, `co_yield`, `co_return`, `consteval`, `constinit`). `u8"..."` literals become `const char8_t[]`. A class with a user-declared constructor is no longer an aggregate. `==` and `!=` get rewritten and reversed candidates. | `-Wc++20-compat` (keywords and `u8` literals) |
| C++20 to C++23 | A returned rvalue-reference parameter is now an xvalue (P2266), so `int& f(int&& x) { return x; }` stops compiling. | none |
| C++23 to C++26 | Arithmetic between two different enumeration types, and `==` between two arrays, are ill-formed. | `-Wdeprecated-enum-enum-conversion`, `-Wdeprecated-array-compare` (both on by default since C++20 mode) |

Mixed builds are the other half of the problem. During a migration, some targets and prebuilt libraries stay on the old standard while others move on. Linking objects compiled with different `-std` options is common and usually works, but nothing in the language promises it. Q2 and Q3 show the two ways it fails: a symbol whose mangled name depends on the standard, and a header whose contents depend on it.

---

## Self-Assessment

### Q1: How do you find what the next standard will break while the build still uses the old one?

This file is valid C++14. It builds cleanly with `-std=c++14` and prints its result:

<!-- compile: flags -std=c++14 -->
```cpp
#include <cstdio>
#include <stdexcept>

void check(int value) throw(std::invalid_argument) {
    if (value < 0) throw std::invalid_argument("negative");
}

int sum_to(int n) {
    register int total = 0;
    for (register int i = 1; i <= n; ++i) total += i;
    return total;
}

void set_exit_hook(void (*hook)() noexcept) { (void)hook; }

const char* banner = u8"ledger 2.1";
int requires = 2;

int main() {
    check(1);
    std::printf("%s: %d %d\n", banner, sum_to(10), requires);
}
// Output: ledger 2.1: 55 2
```

Clang 19 already reports two of the five problems with no extra flags: `register` and the mangling change. With `-std=c++14 -Wdeprecated -Wc++17-compat -Wc++20-compat` it reports all five:

```text
legacy.cpp:4:23: warning: dynamic exception specifications are deprecated [-Wdeprecated-dynamic-exception-spec]
legacy.cpp:9:5: warning: 'register' storage class specifier is deprecated and incompatible with C++17 [-Wdeprecated-register]
legacy.cpp:10:10: warning: 'register' storage class specifier is deprecated and incompatible with C++17 [-Wdeprecated-register]
legacy.cpp:14:6: warning: mangled name of 'set_exit_hook' will change in C++17 due to non-throwing exception specification in function signature [-Wc++17-compat-mangling]
legacy.cpp:16:22: warning: type of UTF-8 string literal will change from array of const char to array of const char8_t in C++20 [-Wc++20-compat]
legacy.cpp:17:5: warning: 'requires' is a keyword in C++20 [-Wc++20-compat]
```

GCC 11 with `-std=c++14 -Wall -Wextra -Wdeprecated -Wc++17-compat -Wc++20-compat` reports only two of them:

```text
legacy.cpp:4:23: warning: dynamic exception specifications are deprecated in C++11 [-Wdeprecated]
legacy.cpp:14:6: warning: mangled name for 'void set_exit_hook(void (*)() noexcept)' will change in C++17 because the exception specification is part of a function type [-Wnoexcept-type]
```

The compatibility warnings are incomplete, and each compiler covers a different subset. That is why step 2, the trial build, is not optional. In the trial build the compilers also disagree on severity: `register` is an error in Clang 19 with `-std=c++17` but only a warning in GCC 11. The same code can pass one compiler's trial and fail another's, so the trial job runs every compiler you ship with.

The fixes have to be valid in both standards, because the code keeps building with the old one until step 3. This version compiles with `-std=c++14` and with `-std=c++20`, and prints the same line:

```cpp
#include <cstdio>
#include <stdexcept>

// Throws std::invalid_argument when value is negative.
void check(int value) {
    if (value < 0) throw std::invalid_argument("negative");
}

int sum_to(int n) {
    int total = 0;
    for (int i = 1; i <= n; ++i) total += i;
    return total;
}

void set_exit_hook(void (*hook)()) { (void)hook; }   // Q2 explains the missing noexcept

const char* banner = "ledger 2.1";                    // plain literal: no char8_t in C++20
int required_count = 2;

int main() {
    check(1);
    std::printf("%s: %d %d\n", banner, sum_to(10), required_count);
}
// Output: ledger 2.1: 55 2
```

Most fixes are mechanical, but two deserve a second look:

- **Removing `throw(X)` can change behavior.** A dynamic exception specification is checked at run time. If the function throws a type it didn't list, the program calls `std::unexpected`, which terminates by default. Without the specification, the exception propagates. That matters only if the function can throw something unlisted, but check before you delete it. An empty `throw()` becomes `noexcept`, which is valid since C++11.
- **Dropping `u8` keeps the same bytes only if the compiler treats source and string literals as UTF-8.** Clang and GCC do by default. MSVC needs `/utf-8`. The alternative is to keep the `u8` and change the type to `const char8_t*`, which changes every function the string is passed to.

MSVC cannot help with the earliest steps: its oldest mode is `/std:c++14`, and `cl /std:c++11` reports `warning D9002: ignoring unknown option '/std:c++11'`. A codebase that must still build as C++03 or C++11 needs GCC or Clang for those steps.

### Q2: Why can a library built as C++17 fail to link with code built as C++14?

The header below is shared by a library and an application. Nothing in it is version-specific:

<!-- compile: fragment: hooks.h, one of three files built separately -->
```cpp
// hooks.h
void set_exit_hook(void (*hook)() noexcept);
```

<!-- compile: fragment: hooks.cpp includes hooks.h -->
```cpp
// hooks.cpp, compiled into the library with -std=c++17
#include "hooks.h"
#include <cstdio>

void set_exit_hook(void (*hook)() noexcept) {
    std::puts("hook registered");
    hook();
}
```

<!-- compile: fragment: app.cpp includes hooks.h -->
```cpp
// app.cpp, compiled with -std=c++14
#include "hooks.h"
#include <cstdio>

void goodbye() noexcept { std::puts("goodbye"); }

int main() { set_exit_hook(goodbye); }
```

Built with GCC 11 on Linux, the link fails:

```text
$ g++ -std=c++17 -c hooks.cpp && g++ -std=c++14 -c app.cpp && g++ app.o hooks.o -o app
/usr/bin/ld: app.o: in function `main':
app.cpp:(.text+0x2d): undefined reference to `set_exit_hook(void (*)())'
collect2: error: ld returned 1 exit status
$ nm hooks.o app.o | grep exit_hook
0000000000000000 T _Z13set_exit_hookPDoFvvE
                 U _Z13set_exit_hookPFvvE
```

Since C++17, `noexcept` is part of a function's type, so "pointer to `noexcept` function" and "pointer to function" are different parameter types. The Itanium ABI encodes the difference as `Do` in the mangled name. In C++14 mode the `noexcept` on the parameter is not part of the type, so the application asks for the old name. The Microsoft ABI changed the same way. Clang 19 targeting MSVC gives:

```text
app.obj : error LNK2019: unresolved external symbol "void __cdecl set_exit_hook(void (__cdecl*)(void))" (?set_exit_hook@@YAXP6AXXZ@Z) referenced in function main
  Hint on symbols that are defined and could potentially match:
    "void __cdecl set_exit_hook(void (__cdecl*)(void) noexcept)" (?set_exit_hook@@YAXP6AXX_E@Z)
```

Clang warns about this when it compiles `app.cpp` as C++14, with no extra flags (`-Wc++17-compat-mangling`). GCC warns with `-Wnoexcept-type`, which `-Wall`, `-Wc++17-compat` and `-Wabi` turn on, but not by default.

There are two fixes:

- **Build everything that includes the header with the same standard.** This is the real fix, but it may wait for a vendor to ship a new binary.
- **Keep `noexcept` out of function-pointer parameter types in headers that both standards include.** With `void set_exit_hook(void (*hook)());` the mangled name is the same in every mode. C++17 callers can still pass `goodbye`, because a pointer to a `noexcept` function converts implicitly to a plain function pointer. With that change, the library and the application link and print `hook registered` and `goodbye` in all nine combinations of C++14, C++17 and C++20. The cost is that the signature no longer promises that the hook doesn't throw, so document that instead.

The `std::string` ABI of libstdc++ is a separate issue: the `_GLIBCXX_USE_CXX11_ABI` macro selects it, not `-std` (see the ABI chapter).

### Q3: Which header code makes a mixed-standard build unsafe even when it links?

Code whose definition depends on the language version. This header adds a field "only for the C++17 code":

<!-- compile: fragment: settings.h, shared by a C++17 library and a C++14 application -->
```cpp
// settings.h
struct Settings {
    int retries;
#if __cplusplus >= 201703L
    bool strict;            // added for the new parser
#endif
    int timeout_ms;
};

int first_timeout(const Settings* list);   // defined in the library
```

The library, compiled as C++17, defines `int first_timeout(const Settings* list) { return list[0].timeout_ms; }`. The application, compiled as C++14, calls it:

<!-- compile: fragment: needs the library compiled from settings.h as C++17 -->
```cpp
#include "settings.h"
#include <cstdio>

int main() {
    Settings list[2] = {{3, 250}, {5, 500}};
    std::printf("sizeof(Settings) here: %zu\n", sizeof(Settings));
    std::printf("first timeout: %d ms\n", first_timeout(list));
}
```

It links without a warning and prints the wrong value, with Clang 19 on Windows and with GCC 11 on Linux:

```text
sizeof(Settings) here: 8
first timeout: 5 ms
```

In the C++14 translation unit `Settings` is 8 bytes and `timeout_ms` is at offset 4. In the C++17 one it is 12 bytes and `timeout_ms` is at offset 8, where the application stored the `retries` of the second element. This is an ODR violation: one class with two different definitions in the same program. The standard requires no diagnostic, and the linker sees only the function name, which is the same in both. GCC's link-time optimizer compares type definitions across translation units, and `-flto` (with `-Wodr`, which is on by default) catches this case:

```text
settings.h:2:8: warning: type 'struct Settings' violates the C++ One Definition Rule [-Wodr]
settings.h:7:9: note: the first difference of corresponding definitions is field 'timeout_ms'
settings.h:5:10: note: a field with different name is defined in another translation unit
```

On MSVC the version check is wrong even in a build that uses a single standard. MSVC reports `__cplusplus` as `199711L` in every mode unless you pass `/Zc:__cplusplus`. A program printing `__cplusplus` and `_MSVC_LANG`, built with `cl /std:c++17`, shows:

```text
__cplusplus = 199711
_MSVC_LANG  = 201703
pre-C++17 branch
```

With `/Zc:__cplusplus` it prints `201703` and takes the C++17 branch. Clang targeting Windows, including `clang-cl`, reports the real value. So a library built with MSVC and a consumer built with Clang see different versions of the same header, even though both use C++17.

The rules that keep a mixed build safe:

- **Never let a class layout, an inline function body or a default template argument depend on the language version in a header that objects built with different standards include.** If a header needs a newer standard, require that standard for everything that includes it.
- **Test for features with feature-test macros (`__cpp_lib_optional`, `__cpp_concepts`), not `__cplusplus`.** Pass `/Zc:__cplusplus` to every MSVC build anyway, because third-party headers test `__cplusplus`.
- **Declare the requirement on the target, so the build system enforces it.** In CMake, `target_compile_features(hooks PUBLIC cxx_std_17)` makes every target that links `hooks` compile with at least C++17. In a test project, an executable with `CXX_STANDARD 14` that linked `hooks` was compiled with `-std=c++17`. A global `set(CMAKE_CXX_STANDARD ...)` gives no such guarantee to targets in other projects.
- **Run one CI configuration with GCC and `-flto`.** It finds class-definition mismatches across translation units that nothing else reports.

---

## Notes

- Raise the standard one revision at a time: fix in advance, trial-build, switch, clean up. Each step's breakage is then small and has one cause.
- Turn on Clang's `-Wdeprecated -Wc++NN-compat` warnings in the old mode. They are the best early warnings, but no compiler's list is complete, so a trial build on every compiler is still required.
- Make each fix valid in both the old and the new standard, so the default can switch in a one-line commit.
- Mixed-standard builds usually link. Two cases break them: `noexcept` in function-pointer parameter types, whose mangled names changed in C++17, and headers whose contents depend on `__cplusplus`.
- MSVC reports `__cplusplus` as `199711L` unless you pass `/Zc:__cplusplus`, and its oldest mode is `/std:c++14`.
