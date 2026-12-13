# Know why std::regex is slow and when to use CTRE or RE2

**Category:** Text Strings and Unicode  
**Standard:** C++11, C++20 (`std::regex` C++11; CTRE needs C++20)  
**Reference:** <https://github.com/hanickadot/compile-time-regular-expressions>  

---

## Topic Overview

`std::regex` is correct and convenient, but it has a reputation for being slow, and the reputation is earned. Typical measurements put it anywhere from several times to over a hundred times slower than other engines for the same pattern. The reasons are structural:

- **Backtracking implementations.** All three major standard libraries implement the ECMAScript grammar with recursive backtracking. Some patterns take exponential time, and libstdc++ can overflow the stack on long inputs.
- **Locale-aware matching.** Every character comparison goes through `std::regex_traits`, which consults the imbued locale. That blocks the tight loops other engines use.
- **A frozen ABI.** `std::regex` objects are passed across library boundaries, so implementations cannot change their internal layout or algorithm without breaking binary compatibility. Known slowness cannot be fixed.
- **Run-time compilation.** The pattern is parsed and compiled every time a `std::regex` is constructed. Building one inside a loop is a very common performance bug.

The alternatives each make a different trade-off:

| Library | Pattern known at | Engine | Worst case | Notable |
| --- | --- | --- | --- | --- |
| `std::regex` | Run time | Backtracking | Exponential | Standard, no dependency |
| CTRE | Compile time | Generated code | Exponential (rarely hit) | Header-only C++20; often faster than hand-written code |
| RE2 (Google) | Run time | Automata (DFA/NFA) | Linear in input | No backreferences or lookaround; safe for untrusted patterns |
| PCRE2 (with JIT) | Run time | Backtracking + JIT | Exponential | Most complete Perl syntax, very fast |
| Boost.Regex | Run time | Backtracking | Exponential | Drop-in `std::regex` API, faster |
| Hyperscan / Vectorscan | Run time | SIMD automata | Linear | Thousands of patterns at once |

---

## Self-Assessment

### Q1: If you do use `std::regex`, use it efficiently

Most real-world `std::regex` slowness comes from avoidable mistakes. Compile the pattern once (a `static const` or a member), choose the right function (`regex_match` must match the whole string, `regex_search` finds a substring), and iterate matches with `std::sregex_iterator` instead of copying the remaining string:

```cpp
#include <iostream>
#include <regex>
#include <string>

int main() {
    // Compiled once, reused for every call. regex::optimize trades a slower
    // construction for faster matching.
    static const std::regex kv_re(R"((\w+)=(\d+))",
                                  std::regex::ECMAScript | std::regex::optimize);

    const std::string line = "width=640 height=480 depth=24 name=demo";

    for (std::sregex_iterator it(line.begin(), line.end(), kv_re), end; it != end; ++it) {
        const std::smatch& m = *it;
        std::cout << m[1].str() << " -> " << std::stoi(m[2].str()) << '\n';
    }
    std::cout << std::boolalpha
              << std::regex_match("width=640", kv_re) << ' '     // whole string
              << std::regex_search(line, kv_re) << '\n';         // any substring
}
// Output:
// width -> 640
// height -> 480
// depth -> 24
// true true
```

`name=demo` does not match because the value must be digits. Use raw string literals (`R"(...)"`) for patterns, so that `\w` does not have to be written `\\w`.

### Q2: What is catastrophic backtracking, and which engines are immune?

A backtracking engine tries alternatives one at a time and retreats when one fails. For patterns with nested quantifiers, the number of ways to split the input grows exponentially. The textbook example is `(a+)+b` against a string of `a`s with no `b`:

<!-- compile: norun: takes seconds to hours, or overflows the stack, depending on n -->
```cpp
#include <chrono>
#include <iostream>
#include <regex>
#include <string>

int main() {
    const std::regex evil("(a+)+b");
    for (int n = 16; n <= 26; n += 2) {
        std::string input(n, 'a');
        auto t0 = std::chrono::steady_clock::now();
        bool found = std::regex_search(input, evil);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t0).count();
        std::cout << n << " chars: " << found << " in " << ms << " ms\n";
    }
}
// Each extra pair of characters multiplies the time by roughly 4.
```

When the pattern or the input comes from users, this is a denial-of-service vulnerability (ReDoS). RE2 and Hyperscan are immune by design: they simulate an automaton, so matching time is linear in the input for every pattern. The price is that they cannot support backreferences (`\1`) or lookaround, whose semantics require backtracking.

### Q3: Show CTRE and RE2 for compile-time and run-time patterns

CTRE parses the pattern at compile time and generates matching code directly, so there is no run-time regex object at all. A malformed pattern is a compile error:

<!-- compile: needs third-party library header `ctre.hpp` -->
```cpp
#include <ctre.hpp>
#include <iostream>
#include <optional>
#include <string_view>

std::optional<std::string_view> extract_date(std::string_view s) {
    if (auto m = ctre::search<R"((\d{4})-(\d{2})-(\d{2}))">(s))
        return m.get<0>().to_view();          // whole match
    return std::nullopt;
}

int main() {
    std::cout << extract_date("released 2026-11-14 at noon").value_or("none") << '\n';
    // Typed captures: get<1>() is the year
    if (auto m = ctre::match<R"((\d{4})-(\d{2})-(\d{2}))">("2026-11-14"))
        std::cout << "year " << m.get<1>().to_view() << '\n';
}
// Output:
// 2026-11-14
// year 2026
```

RE2 is the right tool when the pattern arrives at run time, especially from configuration or users:

<!-- compile: needs third-party library header `re2/re2.h` -->
```cpp
#include <re2/re2.h>
#include <iostream>
#include <string>

int main() {
    RE2 re(R"((\w+)@(\w+)\.com)");             // compiled once
    if (!re.ok()) { std::cerr << re.error() << '\n'; return 1; }

    std::string user, domain;
    if (RE2::PartialMatch("contact: alice@example.com", re, &user, &domain))
        std::cout << user << " at " << domain << '\n';
}
// Output:
// alice at example
```

A good default: CTRE for patterns written in your source code, RE2 for patterns you receive, and `std::regex` only where adding a dependency is not worth it and the inputs are small and trusted.

---

## Notes

- Never construct a `std::regex` in a hot loop. Construction parses and compiles the pattern every time.
- `std::regex_match` on long inputs can overflow the stack in libstdc++, because its backtracking is recursive. Limit input length or use another engine for large text.
- Simple fixed searches do not need a regex at all: `std::string_view::find`, `starts_with`/`ends_with`, or `std::boyer_moore_searcher` are faster and clearer.
- RE2's syntax is close to Perl's but deliberately omits backreferences and lookaround. Check patterns ported from other engines.
