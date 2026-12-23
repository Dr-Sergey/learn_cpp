# Replace macros with `constexpr`, templates and `enum class`, and know which ones must stay

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++17, C++20  
**Reference:** <https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#res-macros2>  

---

## Topic Overview

The compiler never sees a macro. The preprocessor has already pasted its text, so the name has no type and no scope, and a debugger usually can't show it. Most macros in old code were written because the language had nothing better at the time. Now it has:

| What the macro does | What replaces it |
| --- | --- |
| A number, `#define TIMEOUT_SECONDS 30` | `inline constexpr int timeout_seconds = 30;` |
| A text, `#define GREETING "hello"` | `inline constexpr char greeting[] = "hello";` |
| A group of numbers, `COLOR_RED`, `COLOR_GREEN` | `enum class Color { red, green };` |
| A function, `MAX(a, b)` | A standard function, or a `constexpr` function template |
| The length of an array, `ARRAY_SIZE(a)` | `std::size(a)` (C++17) |
| A stand-in for a missing feature, `OVERRIDE`, `STATIC_ASSERT` | The feature |
| A log call with `__FILE__` and `__LINE__` | A function with a `std::source_location` parameter (C++20) |
| A setting from the build, `-DMAX_USERS=50` | Stays, but is read in one place (Q2) |
| Conditional compilation, `#x`, `a##b`, a hidden `return` | Stays (Q3) |

`clang-tidy` finds the candidates: `cppcoreguidelines-macro-usage` reports constants and function-like macros. Convert them one at a time, in this order:

1. Turn on `-Wundef`, and fix what it reports. Q2 shows why this comes first.
2. Add the new constant, function or enum, and delete the `#define`.
3. Poison the old name (Q2) and compile the whole project. Every use that is left is now an error.
4. Run the tests. A macro and its replacement can behave differently, and Q1 shows how.

---

## Self-Assessment

### Q1: What changes when a macro becomes a real constant, function or enum?

The program below has both versions of everything:

```cpp
#include <algorithm>
#include <iostream>

// ---- before: macros.h, as found ----
#define TIMEOUT_SECONDS 30
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define SQUARE(x) x * x
#define COLOR_RED 0
#define COLOR_GREEN 1
#define STATUS_OK 0
#define STATUS_FAILED 1

// ---- after ----
inline constexpr int timeout_seconds = 30;

template <class T>
constexpr T square(T x) { return x * x; }

enum class Color { red, green };
enum class Status { ok, failed };

int calls = 0;
int read_sensor() { return ++calls * 10; }

int main() {
    std::cout << "SQUARE(2 + 3) = " << SQUARE(2 + 3) << ", square(2 + 3) = " << square(2 + 3) << "\n";

    int highest = MAX(read_sensor(), 5);
    std::cout << "MAX read the sensor " << calls << " times and returned " << highest << "\n";
    calls = 0;
    highest = std::max(read_sensor(), 5);
    std::cout << "std::max read it " << calls << " time and returned " << highest << "\n";

    std::cout << "MAX(-1, 2u) = " << MAX(-1, 2u) << "\n";          // std::max(-1, 2u) doesn't compile
    std::cout << "COLOR_RED == STATUS_OK: " << (COLOR_RED == STATUS_OK) << "\n";
    // Color::red == Status::ok doesn't compile either
}
// Output:
// SQUARE(2 + 3) = 11, square(2 + 3) = 25
// MAX read the sensor 2 times and returned 20
// std::max read it 1 time and returned 10
// MAX(-1, 2u) = 4294967295
// COLOR_RED == STATUS_OK: 1
```

Four old problems disappear:

- **Precedence.** `SQUARE(2 + 3)` expands to `2 + 3 * 2 + 3`. A function gets the value 5.
- **Double evaluation.** `MAX` contains its argument twice, so the sensor is read twice, and the result is the second reading. `std::max` evaluates each argument once.
- **Mixed types.** `MAX(-1, 2u)` converts -1 to `unsigned` and calls it the larger one. With `std::max`, that is an error: `no matching function for call to 'max'`.
- **Mixed groups.** `COLOR_RED == STATUS_OK` is true, because both are 0. With `enum class`, Clang says `invalid operands to binary expression ('Color' and 'Status')`.

The new errors are the profit. The changes in behavior are why this can't be one big search and replace: code that has always worked with the second sensor reading may depend on it, and nobody knows. Numbers can matter outside the program, too. If `COLOR_RED` is written to a file, its value is part of the file format. Then give the enumerators explicit values, and convert them in the functions that read and write the file.

Use `inline constexpr` (C++17) for constants in headers. All source files then share one variable, and an inline function that uses it means the same thing everywhere. [The topic on inline variables](../01_Core_Language_Fundamentals/Understand_inline_variables_C++17_and_their_use_in_headers.md) explains the rule. For flags that are combined with `|`, see [the one on `enum class` bitmasks](../17_Best_Practices_and_Idioms/Use_enum_class_bitmasks_safely_with_a_library_helper.md).

`clang-tidy --fix` can convert groups of numbers with `modernize-macro-to-enum`. It decides by neighborhood: any run of adjacent number macros becomes one unnamed `enum`. In a header where they stood next to each other, `BUFFER_SIZE` and `TIMEOUT_SECONDS` ended up in the same one. Review what it groups, and name the enums yourself.

### Q2: Which uses of a macro break, and which ones break silently?

One kind is silent: the preprocessor itself. It runs before the compiler, so it doesn't know any `constexpr` variable. In an `#if`, a name that isn't a macro counts as 0:

```cpp
#include <iostream>

// Before: #define MAX_USERS 500
constexpr int max_users = 500;

#if max_users > 100
const char* const table = "large table";
#else
const char* const table = "small table";
#endif

int main() {
    std::cout << max_users << " users, " << table << "\n";
}
// Output:
// 500 users, small table
```

There are 500 users, and the table is small. The program compiles without a message, even with `-Wall -Wextra`. The same happens if the constant gets a new name and the `#if MAX_USERS > 100` stays behind.

`-Wundef` reports it: `'max_users' is not defined, evaluates to 0`. That's why the flag comes first. But it says nothing about `#ifdef MAX_USERS`, which just becomes false. To catch that too, poison the old name where you removed the macro:

<!-- compile: fragment: an error on purpose -->
```cpp
// limits.h
inline constexpr int max_users = 500;       // was: #define MAX_USERS 500
#pragma GCC poison MAX_USERS

// server.cpp, further down in the same translation unit
#ifdef MAX_USERS
int user_table[max_users];
#endif
```

```text
leftovers.cpp:6:8: error: attempt to use a poisoned identifier
```

GCC and Clang both have this pragma, and it catches every use that comes after it: in code, in `#if`, in `#ifdef` and in `defined(...)`. Microsoft's compiler has `#pragma deprecated(MAX_USERS)`, which gives warning C4995 for `#if` and `#ifdef` too. Remove the pragma when no open branch uses the old name any more.

The other uses break with an error, or change a detail:

| Old use | What happens | What to do |
| --- | --- | --- |
| `"ledger " VERSION`, pasting string literals | `error: expected ';' after top level declarator` | Keep the macro for this, or build the text at run time with `std::format` |
| Another header still defines `BUFFER_SIZE` | `constexpr int BUFFER_SIZE` expands to `constexpr int 4096`: `error: expected unqualified-id` | Give constants lower-case names, which macros rarely have |
| `sizeof GREETING` is 6 | With `const char*`, it is 8, the size of a pointer | Declare an array, `char greeting[]`. `sizeof` stays 6 |
| `#define LIMIT 3000000000` | `constexpr int limit = ...` changes the value, with a warning | Write `constexpr int limit{...}`, which is an error, or use `auto` |
| A header that C code includes too | C before C23 has no `constexpr` | Keep the macro |

A setting that comes from the build, such as `-DMAX_USERS=50`, has to stay a macro. But only one line has to know that:

```cpp
#include <iostream>

// config.h: the build may pass -DMAX_USERS=..., so the macro stays, but only here
#ifndef MAX_USERS
#define MAX_USERS 500
#endif
inline constexpr int max_users = MAX_USERS;
static_assert(max_users > 0, "MAX_USERS must be positive");

inline constexpr const char* table = max_users > 100 ? "large table" : "small table";

int main() {
    std::cout << max_users << " users, " << table << "\n";
}
// Output:
// 500 users, large table
```

Built with `-DMAX_USERS=50`, it prints `50 users, small table`. With `-DMAX_USERS=0`, it doesn't compile, and the message says why: `MAX_USERS must be positive`. The rest of the program uses `max_users`, which has a type and a checked value. The choice between the two tables is an ordinary expression now, so the compiler sees and checks both sides.

### Q3: Which macros must stay, and how do you keep them small?

Those that do something the language can't:

| Macro | Why it stays |
| --- | --- |
| Include guards | They work on text, before compilation |
| `#if defined(_WIN32)` around platform code | The other platform's code doesn't compile here at all, so `if constexpr` is not enough |
| `#expression` | A function gets the value and not the source text |
| `a##b` | Nothing else makes a new name. Reflection in C++26 covers some uses |
| `RETURN_IF_FAILED(call)` | A function can't return from its caller |
| [X-macros](../45_Compilation_Model_and_Linking/Use_the_preprocessor_well_X-macros___VA_OPT___and_include_guards.md) | One list, several expansions |

For the rest of the body, the rule is: **the macro does what only a macro can, and calls a function for everything else.** The function has types, can be stepped into, and can be overloaded. Two typical cases:

```cpp
#include <iostream>
#include <source_location>
#include <string_view>

// Was: #define LOG(msg) std::cerr << __FILE__ << ":" << __LINE__ << ": " << msg << "\n"
// The default argument is evaluated at the call, so it names the caller's line.
void log(std::string_view message, std::source_location where = std::source_location::current()) {
    std::cout << "line " << where.line() << ": " << message << "\n";
}

// The macro does only what a function can't: it turns the expression into text.
void check(bool ok, std::string_view expression, std::source_location where = std::source_location::current()) {
    if (!ok) std::cout << "line " << where.line() << ": check failed: " << expression << "\n";
}
#define CHECK(...) check(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__)

int main() {
    const int users = 501;
    log("starting");
    CHECK(users > 0);
    CHECK(users <= 500);
}
// Output:
// line 19: starting
// line 21: check failed: users <= 500
```

- **`LOG` doesn't need to be a macro any more.** `std::source_location::current()` as a default argument is evaluated at the call, so it gives the caller's line, as `__LINE__` did. [The topic on `std::source_location`](../09_Standard_Library_Utilities/Use_stdsource_location_C++20_for_zero-overhead_logging_metadata.md) has the details. One thing is lost: the macro accepted `LOG("n = " << n)`. Callers that do this need `std::format`, or have to wait.
- **`CHECK` needs the text of its argument**, so one line stays a macro. It takes `...` instead of one parameter, because the preprocessor splits at commas: with a single parameter, `CHECK(std::is_same_v<T, int>)` would pass two arguments.

If a macro is compiled out in release builds, as `assert` is, keep that in mind before you turn it into a function. The arguments of a function are always evaluated, even if its body is empty.

Macros like `RETURN_IF_FAILED` go away together with the error codes they pass on, for example when you [move to `std::expected`](Migrate_error_codes_and_out-parameters_to_stdexpected_while_old_callers_keep_compiling.md). Give them a unique prefix until then, because a macro ignores namespaces.

---

## Notes

- Constants become `inline constexpr` variables, function-like macros become functions, and groups of numbers become an `enum class`. Expect differences in precedence, in how often arguments are evaluated, and in types.
- `#if` treats an unknown name as 0 without a warning. Turn on `-Wundef` before you start, and poison each name you remove.
- Settings from the build stay macros. Copy each one into a typed constant once, and check it with `static_assert`.
- Include guards, platform checks, `#`, `##` and hidden returns have no replacement. Keep those macros to one line that calls a function.
- `std::source_location` replaces `__FILE__` and `__LINE__` in log functions.
