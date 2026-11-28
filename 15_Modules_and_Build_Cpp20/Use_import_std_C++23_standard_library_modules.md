# Use import std; (C++23) standard library modules

**Category:** Modules and Build Cpp20  
**Standard:** C++23 (P2465)  
**Reference:** <https://en.cppreference.com/w/cpp/standard_library#Importing_modules>  

---

## Topic Overview

C++23 provides the entire standard library as two named modules:

| Module | Provides |
| --- | --- |
| `std` | Everything in namespace `std` from every standard header, including the C library parts (`std::printf`, `std::size_t`) |
| `std.compat` | Everything in `std`, plus the C library names in the global namespace (`::printf`, `::size_t`) |

```cpp
import std;

int main() {
    std::vector<std::string> words{"modules", "are", "here"};
    std::ranges::sort(words);
    std::println("{}", words);
}
```

One `import std;` replaces every standard `#include`, and it is usually *faster* than including even a single large header such as `<iostream>`. The module is compiled once into a binary module interface (BMI), and importing it loads that pre-parsed form instead of re-parsing tens of thousands of lines of headers in every translation unit. Measurements from implementers show `import std;` taking a fraction of the time of `#include <iostream>`, with the gap growing with the number of headers replaced.

Because a module exports declarations, not preprocessor state, **macros are not available** through `import std;`. That includes `assert`, `errno`, `INT_MAX`, `EXIT_SUCCESS`, `offsetof`, `va_arg`, and the feature-test macros. Include the corresponding header (`<cassert>`, `<climits>`, `<version>`, ...) alongside the import when you need them. Mixing `#include` and `import std;` in one translation unit is allowed.

---

## Self-Assessment

### Q1: Build a program that uses `import std;`

The module's interface source ships with the standard library, but it must be compiled for your exact compiler flags before anything can import it. Each toolchain does this differently:

<!-- compile: needs C++23 `import std` support in the build -->
```cpp
// main.cpp
import std;
#include <cassert>          // macros still come from headers

int main() {
    std::map<std::string, int> counts;
    for (std::string_view w : {"a", "b", "a"}) ++counts[std::string(w)];
    assert(counts["a"] == 2);
    std::println("{}", counts);
}
// Output:
// {"a": 2, "b": 1}
```

```bash
# MSVC (Visual Studio 2022 17.5+): build std.ixx from the VC tools directory once
cl /std:c++latest /EHsc /c "%VCToolsInstallDir%\modules\std.ixx"
cl /std:c++latest /EHsc main.cpp std.obj

# Clang 17+ with libc++: precompile std.cppm shipped with libc++
clang++ -std=c++23 -stdlib=libc++ --precompile -o std.pcm /path/to/libc++/share/libc++/v1/std.cppm
clang++ -std=c++23 -stdlib=libc++ -fmodule-file=std=std.pcm main.cpp std.pcm -o app

# GCC 15+: the bits/std.cc module is built on demand
g++ -std=c++23 -fmodules -fsearch-include-path bits/std.cc main.cpp -o app
```

These commands are fiddly and change between versions. In practice let the build system do it.

### Q2: Let CMake build the standard library module

CMake 3.30 added support for `import std;`. At the time of its introduction it was gated behind an experimental flag, whose value (a UUID) is listed in each CMake release's documentation:

<!-- compile: fragment: CMakeLists.txt -->
```cmake
cmake_minimum_required(VERSION 3.30)
# Experimental gate: copy the value for your CMake version from
# Help/dev/experimental.rst in the CMake source or release notes.
set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD "<uuid-for-your-cmake-version>")

project(hello LANGUAGES CXX)
set(CMAKE_CXX_MODULE_STD ON)          # build the std module for targets that need it

add_executable(app main.cpp)
target_compile_features(app PRIVATE cxx_std_23)
```

CMake then scans the sources, builds `std` (and `std.compat` if used) with the target's flags, and orders the compilation so the module exists before `main.cpp` is compiled. Use a Ninja generator: it has the module dependency scanning this needs, while Unix Makefiles do not. Check your CMake version's documentation for other generators.

### Q3: Should a project switch to `import std;` today?

Weigh it per project:

| For | Against |
| --- | --- |
| Large compile-time wins in header-heavy code | Build-system support is recent and still evolving |
| No more "which header declares `std::ranges::to`?" | Every compiler and standard library combination needs its own module build |
| No macro leakage from standard headers into your code | Tools (older IDEs, some static analyzers) may not understand modules yet |
| A natural first step towards modularizing your own code | Libraries you ship must still offer header-based interfaces for users without module support |

A low-risk pattern is to adopt `import std;` in application code and tests on toolchains that support it, behind a CMake option, while keeping headers as the fallback. You can also wrap `#include`s in a single precompiled header for older toolchains, so that both paths stay fast.

---

## Notes

- Feature-test macro: `__cpp_lib_modules` (202207L), available from `<version>`.
- `import std;` makes *all* standard declarations visible. That cannot change meaning (they are in `std`), but it does mean unqualified names from `std.compat` can collide with your own global functions.
- The module must be built with options compatible with the importing translation unit (language standard, exceptions, RTTI, the same `_GLIBCXX_*` or `_ITERATOR_DEBUG_LEVEL` settings). Mismatches produce errors at import time.
- Standard library header units (`import <vector>;`) are a different, implementation-defined mechanism. `import std;` is the portable choice.
