# Build strings efficiently with format_to, reserve, and append

**Category:** Text Strings and Unicode  
**Standard:** C++20, C++23 (C++23 for `views::join_with` and `ranges::to`)  
**Reference:** <https://en.cppreference.com/w/cpp/utility/format/format_to>  

---

## Topic Overview

String building is a common hidden cost: log messages, JSON, SQL, CSV rows and file paths are assembled thousands of times per second in many programs. The cost comes almost entirely from *allocations* and *copies*, and a few habits remove most of both:

| Habit | Why it helps |
| --- | --- |
| `reserve()` when the size is roughly known | One allocation instead of a growth sequence (each growth copies everything so far) |
| `std::format_to(std::back_inserter(s), ...)` | Formats straight into an existing string. `std::format` returns a new one |
| `std::format_to_n` into a stack buffer | No allocation at all for bounded output |
| `append`/`+=` onto one string | Each `a + b + c` creates temporaries (C++11 rvalue overloads reuse some, but not all) |
| Reuse a string across iterations with `clear()` | `clear()` keeps the capacity, so later rounds allocate nothing |
| Avoid `std::ostringstream` in hot code | Locale handling, virtual calls and a final `str()` copy |

Small strings may not allocate at all. Every major standard library uses the small-string optimization (15 characters in libstdc++ and MSVC, 22 in libc++, for 64-bit builds), so allocations only start when a string grows beyond that.

---

## Self-Assessment

### Q1: Count the allocations of three ways to build the same string

Replacing the global `operator new` with a counting version makes the cost visible. The three functions build identical output:

```cpp
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iterator>
#include <new>
#include <sstream>
#include <string>

static std::size_t g_allocs = 0;
void* operator new(std::size_t n) {
    ++g_allocs;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

std::string with_plus(int n) {
    std::string s;
    for (int i = 0; i < n; ++i) s = s + "item-" + std::to_string(i) + ";";
    return s;
}
std::string with_stream(int n) {
    std::ostringstream os;
    for (int i = 0; i < n; ++i) os << "item-" << i << ';';
    return os.str();
}
std::string with_format_to(int n) {
    std::string s;
    s.reserve(static_cast<std::size_t>(n) * 10);
    for (int i = 0; i < n; ++i) std::format_to(std::back_inserter(s), "item-{};", i);
    return s;
}

template <class F> void measure(const char* name, F f) {
    g_allocs = 0;
    std::string r = f(1000);
    std::printf("%-15s %zu chars, %zu allocations\n", name, r.size(), g_allocs);
}

int main() {
    measure("operator+", with_plus);
    measure("ostringstream", with_stream);
    measure("format_to", with_format_to);
}
// Typical output (Clang 19 with the MSVC standard library):
// operator+       8890 chars, 1224 allocations
// ostringstream   8890 chars, 17 allocations
// format_to       8890 chars, 1 allocations
```

The exact counts vary by standard library and build mode, but the ranking does not. `s = s + ...` creates a new string every iteration. The stream grows its internal buffer geometrically and then copies it out in `str()`. `format_to` into a reserved string allocates once.

### Q2: Format into a fixed buffer without any allocation

When output has a known upper bound (a log prefix, a short identifier, a number) use `std::format_to_n` with a stack array. It never writes past the limit and reports how long the full output *would* have been, so truncation is detectable:

```cpp
#include <cstdio>
#include <format>
#include <string_view>

std::string_view make_key(char (&buf)[32], std::string_view user, int session) {
    auto result = std::format_to_n(buf, sizeof buf, "{}:{:06}", user, session);
    if (result.size > static_cast<std::ptrdiff_t>(sizeof buf))
        return {};                                         // would have been truncated
    return {buf, static_cast<std::size_t>(result.size)};
}

int main() {
    char buf[32];
    std::printf("[%.*s]\n", static_cast<int>(make_key(buf, "alice", 42).size()), buf);
    std::string_view too_long = make_key(buf, "a_user_name_that_is_far_too_long_for_it", 1);
    std::printf("truncated -> empty: %d\n", too_long.empty());
}
// Output:
// [alice:000042]
// truncated -> empty: 1
```

`std::to_chars` is the even lower-level tool for single numbers. It writes digits into a buffer and returns a pointer to the end, with no format string to parse.

### Q3: Join a range of strings with a separator

Joining is where hand-written loops often allocate repeatedly or leave a trailing separator. Two good options:

```cpp
#include <iostream>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

// Explicit: compute the size first, reserve once, append.
std::string join(const std::vector<std::string>& parts, std::string_view sep) {
    std::size_t total = 0;
    for (const auto& p : parts) total += p.size();
    if (!parts.empty()) total += sep.size() * (parts.size() - 1);

    std::string out;
    out.reserve(total);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

int main() {
    std::vector<std::string> cols{"id", "name", "email", "created_at"};
    std::cout << join(cols, ", ") << '\n';

    // C++23: lazily join with a separator, then materialize once.
    auto csv = cols | std::views::join_with(',') | std::ranges::to<std::string>();
    std::cout << csv << '\n';
}
// Output:
// id, name, email, created_at
// id,name,email,created_at
```

The ranges version is concise and correct. The explicit version guarantees exactly one allocation, which matters in the hottest code.

---

## Notes

- `std::string::operator+=` and `append` grow capacity geometrically, so building a string by appending is amortized O(n). The slow pattern is creating a new string each time, as in `s = s + x`.
- `shrink_to_fit()` is a non-binding request and usually allocates. Call it only for long-lived strings that grew far beyond their final size.
- When the final size is known exactly and the content is produced by C-style code, C++23 `resize_and_overwrite` avoids zero-filling the buffer first.
- `std::string_view` parameters let callers pass literals, `std::string` and substrings without building temporary strings at all.
