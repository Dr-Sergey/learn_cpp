# Deprecate and remove library APIs safely with `[[deprecated]]` and `= delete`

**Category:** API and Library Design  
**Standard:** C++14, C++17, C++26 (`[[deprecated]]` C++14; on enumerators and namespaces C++17; `= delete("reason")` C++26)  
**Reference:** <https://en.cppreference.com/w/cpp/language/attributes/deprecated>  

---

## Topic Overview

Every library eventually needs to change a function it has already published. Removing it in one release breaks every user at once; keeping it forever keeps its bugs and its maintenance cost. The standard way out is a **deprecation cycle**:

1. **Add the replacement** and make the old API forward to it, so both behave identically.
2. **Mark the old API `[[deprecated("message")]]`.** Users' code still compiles and runs, but every use produces a warning that names the replacement.
3. **After an announced period** (a major version, or a number of releases), **turn the old API into an error**. For overloads, prefer `= delete` to removing the declaration, so that old calls cannot silently bind to a different overload.
4. **Finally remove it**, once deleting it has shown that nobody depends on it.

`[[deprecated]]` can be applied to functions, classes, aliases, variables, template specializations, and since C++17 to enumerators and namespaces. GCC and Clang report uses as `-Wdeprecated-declarations`; MSVC reports them as warning C4996.

---

## Self-Assessment

### Q1: Deprecate an overload and an enumerator while keeping old code working

```cpp
#include <cstdio>
#include <string>
#include <string_view>

namespace netlib {

// Version 2 of the API: takes a timeout and reports errors in the return value.
struct Result { bool ok; std::string error; };
inline Result connect(std::string_view host, int port, int timeout_ms) {
    std::printf("connect(%.*s, %d, timeout %d ms)\n",
                static_cast<int>(host.size()), host.data(), port, timeout_ms);
    return {true, {}};
}

// Version 1 is kept for one release, forwarding to the new function.
[[deprecated("use connect(host, port, timeout_ms); removed in netlib 3.0")]]
inline bool connect(std::string_view host, int port) {
    return connect(host, port, 30'000).ok;
}

enum class Mode {
    fast,
    safe,
    legacy [[deprecated("legacy mode is unsafe; use Mode::safe")]] = safe,
};

}  // namespace netlib

int main() {
    netlib::connect("example.com", 443, 5'000);   // new API: no warning
    netlib::connect("example.com", 443);          // old API: still works, but warns
    auto m = netlib::Mode::legacy;                // deprecated enumerator: warns
    (void)m;
}
```

Output:

```text
connect(example.com, 443, timeout 5000 ms)
connect(example.com, 443, timeout 30000 ms)
```

What users see when they compile it (clang 19):

```text
dep.cpp:31:13: warning: 'connect' is deprecated: use connect(host, port, timeout_ms); removed in netlib 3.0 [-Wdeprecated-declarations]
dep.cpp:16:3: note: 'connect' has been explicitly marked deprecated here
dep.cpp:32:28: warning: 'legacy' is deprecated: legacy mode is unsafe; use Mode::safe [-Wdeprecated-declarations]
dep.cpp:24:14: note: 'legacy' has been explicitly marked deprecated here
```

GCC 11 prints the same messages with the full signature (`'bool netlib::connect(std::string_view, int)' is deprecated: ...`). Write the message for the person reading the warning: say what to use instead and when the old API goes away. A bare `[[deprecated]]` leaves them guessing.

The old overload forwards to the new one, so there is a single implementation, and a fix to `connect` reaches both. Keeping the deprecated enumerator as an alias (`legacy = safe`) means old code still means something sensible.

### Q2: Why `= delete` an old overload instead of removing it?

Removing an overload changes overload resolution for every call that used it. If another overload can accept the arguments after a conversion, old calls keep compiling and quietly do something else. Suppose version 3 of a graphics library changes line widths from integer pixels to millimetres as `double`, and simply removes the `int` overload:

```cpp
#include <cstdio>

namespace gfx {
// Version 3: sizes are doubles in millimetres. The int (pixels) overload was removed.
inline void set_line_width(double mm) { std::printf("line width %.2f mm\n", mm); }
}

int main() {
    gfx::set_line_width(0.35);
    gfx::set_line_width(2);      // old code: meant 2 pixels
}
```

Output:

```text
line width 0.35 mm
line width 2.00 mm
```

The old call compiles without a warning and now draws a line 2 mm wide instead of 2 pixels. Deleting the old overload instead keeps it in overload resolution, where it wins for `int` arguments and makes the call an error. Since C++26 the deletion can carry a reason:

<!-- compile: fragment: deliberately ill-formed (the call to the deleted overload is the point) -->
```cpp
namespace gfx {
inline void set_line_width(double mm);
// Deleting keeps old calls an error; removing it would make them convert to double.
void set_line_width(int pixels) = delete("pixels are gone in v3: pass millimetres as a double");
}
```

```text
del.cpp:16:5: error: call to deleted function 'set_line_width': pixels are gone in v3: pass millimetres as a double
del.cpp:10:6: note: candidate function has been explicitly deleted
del.cpp:5:13: note: candidate function
```

That is clang 19 with `-std=c++2c`, compiling a complete file that also contains the two calls from the previous example. Before C++26, write `= delete;` and put the explanation in a comment next to it, which the error's note points to.

### Q3: How do users and maintainers manage deprecation warnings?

**Library users** have three sensible policies, and the library should support all of them:

- Treat deprecations as errors in CI (`-Werror=deprecated-declarations`) to find every use before the removal date.
- Silence them temporarily for one dependency while migrating, ideally only around the includes or calls that need it:

<!-- compile: fragment: pragma syntax -->
```cpp
#if defined(__GNUC__)                 // GCC and Clang
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#  pragma warning(push)
#  pragma warning(disable: 4996)
#endif
    netlib::connect("example.com", 443);   // migration pending, tracked in issue #123
#if defined(__GNUC__)
#  pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#  pragma warning(pop)
#endif
```

- Leave the warnings on and migrate at their own pace until the announced removal.

**Library maintainers** usually wrap the attribute in a macro, so that users can opt out of warnings or opt in to an early removal. This is how Qt's `QT_DEPRECATED_SINCE` and Abseil's `ABSL_DEPRECATED` work:

<!-- compile: fragment: macro pattern -->
```cpp
#if defined(NETLIB_NO_DEPRECATED)                 // user opts in to removal early
#  define NETLIB_DEPRECATED_API 0
#else
#  define NETLIB_DEPRECATED_API 1
#endif

#if defined(NETLIB_SILENCE_DEPRECATIONS)
#  define NETLIB_DEPRECATED(msg)
#else
#  define NETLIB_DEPRECATED(msg) [[deprecated(msg)]]
#endif

#if NETLIB_DEPRECATED_API
NETLIB_DEPRECATED("use connect(host, port, timeout_ms); removed in netlib 3.0")
bool connect(std::string_view host, int port);
#endif
```

Defining `NETLIB_NO_DEPRECATED` makes the build behave as if the removal had already happened, which is the easiest way for a user to check that they are ready for the next major version.

---

## Notes

- Deprecation is an API change, not an ABI change: adding `[[deprecated]]` does not change mangling or layout, so it can go into a minor release. Removing or deleting a function is a breaking change for both source and binaries that use it, so it belongs in a major release.
- Use deprecation for things users can act on. Deprecating something without an available replacement only teaches people to silence the warning.
- The standard library itself follows this cycle: `std::auto_ptr` was deprecated in C++11 and removed in C++17, and the `std::atomic_load`/`atomic_store` overloads for `shared_ptr` were deprecated in C++20 and removed in C++26.
- `[[deprecated]]` on a class warns at each use of the class name, not at uses of its members through an object. Deprecate the members as well if that is what you mean.
