# Recognize deprecated and removed features when reading older code

**Category:** Best Practices and Idioms  
**Standard:** C++11, C++17, C++20, C++23, C++26  
**Reference:** <https://en.cppreference.com/w/cpp/language/history>  

---

## Topic Overview

Code written for C++98 and C++03, along with many tutorials and Stack Overflow answers, uses features that later standards deprecated or removed. When you read such code, you need to know what each construct meant and what replaces it. When you compile it with a newer `-std`, you need to know why it breaks. *Deprecated* means still valid but scheduled for removal, and compilers may warn. *Removed* means it no longer compiles, unless the implementation keeps it as an extension.

The core language changes:

| Construct | Status | Write instead |
| --- | --- | --- |
| `register int x;` | removed in C++17 (the keyword stays reserved) | `int x;` (the compiler decides) |
| `void f() throw(E);` | removed in C++17 | nothing, or `noexcept(false)` |
| `void f() throw();` | deprecated in C++11, removed in C++20 | `noexcept` |
| `++flag` on a `bool` | removed in C++17 | `flag = true` |
| trigraphs (`??=`, `??/`) | removed in C++17 | the actual characters |
| `[=]` capturing `this` implicitly | deprecated in C++20 | `[=, this]` or `[=, *this]` |
| `a[x, y]` (comma in a subscript) | deprecated in C++20; C++23 gives it a new meaning (multidimensional subscript) | `a[(x, y)]` if you really meant the comma operator |
| `volatile` in compound assignment, `++`, parameters, return types | deprecated in C++20; C++23 restored `\|=`, `&=`, `^=` | an explicit read and write: `v = v + 1` |
| arithmetic between different enum types, or enum and floating point | deprecated in C++20, ill-formed in C++26 | convert explicitly, or use `enum class` |
| comparing two arrays with `==` | deprecated in C++20, ill-formed in C++26 | `std::ranges::equal(a, b)`, or `+a == +b` to compare addresses |

And the standard library:

| Facility | Status | Replacement |
| --- | --- | --- |
| `std::auto_ptr` | deprecated in C++11, removed in C++17 | `std::unique_ptr` |
| `std::random_shuffle` | deprecated in C++14, removed in C++17 | `std::shuffle` with an explicit engine |
| `std::bind1st`, `bind2nd`, `ptr_fun`, `mem_fun`, `mem_fun_ref` | deprecated in C++11, removed in C++17 | lambdas, `std::bind_front`, `std::mem_fn` |
| `std::unary_function`, `binary_function` | deprecated in C++11, removed in C++17 | nothing (they only provided typedefs) |
| `std::result_of` | deprecated in C++17, removed in C++20 | `std::invoke_result_t` |
| `std::not1`, `not2` | deprecated in C++17, removed in C++20 | `std::not_fn` |
| `std::uncaught_exception()` | deprecated in C++17, removed in C++20 | `std::uncaught_exceptions()` (a count) |
| `std::shared_ptr::unique()` | deprecated in C++17, removed in C++20 | `use_count() == 1` (racy in multithreaded code either way) |
| `std::iterator` (as a base class) | deprecated in C++17 | declare the five member types directly |
| `<codecvt>`, `std::wstring_convert` | deprecated in C++17, removed in C++26 | a Unicode library (ICU, simdutf, utfcpp) or platform APIs |
| `std::is_pod` | deprecated in C++20 | `std::is_trivially_copyable` or `std::is_standard_layout`, whichever you meant |
| `std::rel_ops` | deprecated in C++20 | `operator<=>` |
| `std::atomic_load(&shared_ptr)` and friends | deprecated in C++20, removed in C++26 | `std::atomic<std::shared_ptr<T>>` |
| `std::aligned_storage`, `std::aligned_union` | deprecated in C++23 | `alignas(T) std::byte buf[sizeof(T)];` |
| `<strstream>` | deprecated in C++98, removed in C++26 | `<sstream>`, `<spanstream>` (C++23) |
| `basic_string::reserve()` with no argument | deprecated in C++20, removed in C++26 | `shrink_to_fit()` |
| garbage-collection support (`declare_reachable` and others) | removed in C++23 | nothing (no implementation used it) |

---

## Self-Assessment

### Q1: Why does the same old code compile with one compiler and fail with another?

Removal from the standard does not force implementations to delete a facility. This deliberately old-fashioned function collects most of the classics:

<!-- compile: skip: uses removed features on purpose, to show the diagnostics -->
```cpp
#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

struct Widget {
    int size = 0;
    auto size_getter() { return [=] { return size; }; }      // implicit capture of this
};

enum Color { red, green };
enum Shape { circle, square };

void legacy() throw(int) {                                     // dynamic exception specification
    register int n = 3;                                        // register storage class
    std::auto_ptr<int> p(new int(n));                          // auto_ptr
    std::vector<int> v{3, 1, 2};
    std::random_shuffle(v.begin(), v.end());                   // random_shuffle
    auto plus5 = std::bind1st(std::plus<int>(), 5);            // bind1st
    bool flag = false;
    flag++;                                                    // ++ on bool
    int a[2] = {}, b[2] = {};
    bool same = (a == b);                                      // array comparison
    int mixed = red + circle;                                  // arithmetic between enums
    volatile int vol = 0;
    vol += 1;                                                  // compound assignment to volatile
    (void)plus5; (void)same; (void)mixed;
}
```

Compiled as C++20 with `-Wall -Wextra`, Clang 19 with the MSVC standard library reports (trimmed: follow-on errors, notes and source excerpts removed):

```text
legacy.cpp:8:46: warning: implicit capture of 'this' with a capture default of '=' is deprecated [-Wdeprecated-this-capture]
legacy.cpp:14:15: error: ISO C++17 does not allow dynamic exception specifications [-Wdynamic-exception-spec]
legacy.cpp:15:5: error: ISO C++17 does not allow 'register' storage class specifier [-Wregister]
legacy.cpp:16:10: error: no member named 'auto_ptr' in namespace 'std'
legacy.cpp:18:10: error: no member named 'random_shuffle' in namespace 'std'
legacy.cpp:19:23: error: no member named 'bind1st' in namespace 'std'
legacy.cpp:21:9: error: ISO C++17 does not allow incrementing expression of type bool [-Wincrement-bool]
legacy.cpp:23:20: warning: comparison between two arrays is deprecated; to compare array addresses, use unary '+' to decay operands to pointers [-Wdeprecated-array-compare]
legacy.cpp:24:21: warning: arithmetic between different enumeration types ('Color' and 'Shape') is deprecated [-Wdeprecated-enum-enum-conversion]
```

g++ 11 with libstdc++ on the same file reports:

```text
legacy.cpp:8:33: warning: implicit capture of ‘this’ via ‘[=]’ is deprecated in C++20 [-Wdeprecated]
legacy.cpp:14:15: error: ISO C++17 does not allow dynamic exception specifications
legacy.cpp:15:18: warning: ISO C++17 does not allow ‘register’ storage class specifier [-Wregister]
legacy.cpp:16:10: warning: ‘template<class> class std::auto_ptr’ is deprecated: use 'std::unique_ptr' instead [-Wdeprecated-declarations]
legacy.cpp:21:5: error: use of an operand of type ‘bool’ in ‘operator++’ is forbidden in C++17
legacy.cpp:24:21: warning: arithmetic between different enumeration types ‘Color’ and ‘Shape’ is deprecated [-Wdeprecated-enum-enum-conversion]
legacy.cpp:26:9: warning: compound assignment with ‘volatile’-qualified left operand is deprecated [-Wvolatile]
```

The differences are instructive:

- The MSVC standard library removes `auto_ptr`, `random_shuffle` and `bind1st` in C++17 mode, unless you define `_HAS_AUTO_PTR_ETC=1`. libstdc++ 11 still provides all three, and only `auto_ptr` triggers a warning.
- Clang treats `register` as an error, while g++ only warns.
- Only g++ warned about `volatile` compound assignment with these flags.

So code that "works" on one toolchain may be using features that are already gone elsewhere. Compile with the newest standard you target on every compiler you support, with warnings enabled.

### Q2: How do you find and fix these constructs in a large codebase?

Let the tools find them, then let the tools fix the mechanical cases:

```bash
# 1. Compile with the target standard and deprecation warnings as errors, one compiler at a time
cmake -B build -DCMAKE_CXX_STANDARD=20 -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wdeprecated -Werror=deprecated-declarations"

# 2. Rewrite the mechanical cases automatically
run-clang-tidy -p build -fix -checks='-*,modernize-replace-auto-ptr,modernize-replace-random-shuffle,modernize-avoid-bind,modernize-use-noexcept,modernize-deprecated-headers,modernize-use-nullptr,modernize-use-override,modernize-use-using'
```

| clang-tidy check | Rewrites |
| --- | --- |
| `modernize-replace-auto-ptr` | `std::auto_ptr` to `std::unique_ptr`, adding `std::move` where ownership is transferred |
| `modernize-replace-random-shuffle` | `std::random_shuffle` to `std::shuffle` with an engine |
| `modernize-avoid-bind` | `std::bind` (and the old binders) to lambdas |
| `modernize-use-noexcept` | `throw()` to `noexcept` |
| `modernize-deprecated-headers` | `<stdio.h>` to `<cstdio>` and similar |
| `modernize-use-nullptr`, `modernize-use-override`, `modernize-use-using` | `NULL` and `0`, missing `override`, `typedef` |

Review the automatic rewrites. `auto_ptr` copies *transferred ownership*, so after the rewrite, places where the old code relied on that become `std::move` calls, which deserve a look. Commit each check's changes separately, so each diff contains one kind of change and is easy to review.

### Q3: Which changes break old code without any deprecation warning?

Some changes alter the meaning of code that still compiles, or make it stop compiling, without a deprecation period:

- **`u8` literals have type `const char8_t[]` since C++20.** `const char* s = u8"text";` no longer compiles. Use `const char8_t*` or `std::u8string`, or plain `"text"` when the source and execution encoding are already UTF-8. MSVC needs `/utf-8` for that.
- **A class with any user-*declared* constructor is no longer an aggregate (C++20).** A struct with `Point() = delete;` or `Point() = default;` used to allow `Point{1, 2}`, and now it doesn't.
- **Comparison operators are rewritten (C++20).** `a != b` may now call `operator==` and `b == a` may call a reversed candidate. Old code with asymmetric or non-`const` `operator==` can become ambiguous, or even call itself recursively.
- **`std::string` copy-on-write was banned in C++11.** Code that relied on cheap copies of large strings, or on `c_str()` pointers staying valid across copies in pre-C++11 libstdc++, behaves differently. The libstdc++ dual ABI (`_GLIBCXX_USE_CXX11_ABI`) exists because of this change.
- **`auto x{1};` became `int` (C++17, applied as a defect report to C++14 compilers).** Before, it was `std::initializer_list<int>`.
- **Lambdas with `[=]` in member functions** still capture `this` in C++20, with a warning. Make the intent explicit with `[=, this]` (a reference to the object) or `[=, *this]` (a copy of it).

---

## Notes

- Deprecated means "still works, plan to change it". Removed means it no longer exists in the standard, though implementations may keep it for a while, as the libstdc++ example shows.
- Build with the newest `-std` you intend to support, on every compiler, with `-Wdeprecated`. A clean build with one compiler proves little about the others.
- clang-tidy's `modernize-*` checks automate most of the mechanical rewrites. Review ownership-related changes by hand.
- Old tutorials are a common source of `random_shuffle`, `bind1st`, `auto_ptr` and `throw()`. When you see them, the surrounding advice may be outdated too.
- cppreference marks every facility with "(deprecated in C++XX)" and "(removed in C++XX)". Check it before copying an unfamiliar idiom.
