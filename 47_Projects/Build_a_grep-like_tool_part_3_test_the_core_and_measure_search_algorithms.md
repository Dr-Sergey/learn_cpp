# Build a grep-like tool, part 3: test the core and measure search algorithms

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/utility/functional/boyer_moore_horspool_searcher>  

---

## Topic Overview

`mgrep` works after part 2. This part makes it trustworthy and checks whether it is fast:

- **Testing.** The search logic is pulled out into a *functional core*: a pure function from text to a list of matches, with no files, printing or global state. Tests feed it strings and compare results, covering edge cases that are tedious to set up as real files. The thin *imperative shell* (argument parsing, file reading, printing, exit codes) is covered by a few end-to-end tests of the built program.
- **Speed.** The standard library offers several substring-search algorithms: `string_view::find`, `std::search`, and the searchers `std::boyer_moore_searcher` and `std::boyer_moore_horspool_searcher` (C++17). Textbooks say Boyer-Moore wins for longer patterns. A measurement shows that the answer depends on the standard library.

---

## Self-Assessment

### Q1: Separate a testable core, and test the edge cases

```cpp
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

struct Options {
    std::string pattern;
    bool ignore_case = false, invert = false;
};

class Matcher {
public:
    explicit Matcher(const Options& o) : pattern_(o.pattern), ignore_case_(o.ignore_case), invert_(o.invert) {
        if (ignore_case_)
            for (char& c : pattern_) c = lower(c);
    }
    bool matches(std::string_view line) const {
        bool found = ignore_case_
            ? std::search(line.begin(), line.end(), pattern_.begin(), pattern_.end(),
                          [](char a, char b) { return lower(a) == b; }) != line.end()
            : line.find(pattern_) != std::string_view::npos;
        return found != invert_;
    }
private:
    static char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
    std::string pattern_;
    bool ignore_case_, invert_;
};

struct Match {
    std::size_t line_number;
    std::string_view text;                         // a view into the searched buffer
};

// The functional core: no files, no printing, no global state. Easy to test.
std::vector<Match> find_matches(std::string_view text, const Matcher& m) {
    std::vector<Match> result;
    std::size_t line_number = 0;
    while (!text.empty()) {
        std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        ++line_number;
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (m.matches(line)) result.push_back({line_number, line});
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    return result;
}

struct TestCase {
    const char* name;
    std::string_view text;
    Options options;
    std::vector<std::size_t> expected_lines;
};

int main() {
    const std::vector<TestCase> cases = {
        {"simple match", "a\nfoo\nb\n", {"foo"}, {2}},
        {"no trailing newline", "foo\nbar\nfoo", {"foo"}, {1, 3}},
        {"empty input", "", {"foo"}, {}},
        {"CRLF line endings", "x\r\nfoo\r\n", {"foo"}, {2}},
        {"case-insensitive", "FOO\nfoo\nFoO\nbar\n", {"foo", true}, {1, 2, 3}},
        {"inverted", "foo\nbar\nbaz\n", {"foo", false, true}, {2, 3}},
        {"empty lines count", "\n\nfoo\n", {"foo"}, {3}},
        {"pattern at line end", "a foo\nfo\n", {"foo"}, {1}},
        {"invert matches empty line", "foo\n\n", {"foo", false, true}, {2}},
    };

    int failed = 0;
    for (const TestCase& c : cases) {
        std::vector<std::size_t> got;
        for (const Match& m : find_matches(c.text, Matcher(c.options))) got.push_back(m.line_number);
        bool ok = got == c.expected_lines;
        failed += !ok;
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", c.name);
    }
    std::printf("%zu cases, %d failed\n", cases.size(), failed);
    return failed == 0 ? 0 : 1;
}
// Output:
// [PASS] simple match
// [PASS] no trailing newline
// [PASS] empty input
// [PASS] CRLF line endings
// [PASS] case-insensitive
// [PASS] inverted
// [PASS] empty lines count
// [PASS] pattern at line end
// [PASS] invert matches empty line
// 9 cases, 0 failed
```

Each case is one line of data, and the edge cases that most often go wrong in line-oriented tools are now pinned down:

- the last line without a trailing newline is still searched,
- a trailing newline does *not* create an extra empty line (see the last case),
- `\r\n` endings are stripped before matching,
- empty lines are counted, so line numbers stay right.

Returning `Match` objects whose `text` is a `std::string_view` into the input keeps the core allocation-free apart from the result vector. The caller must keep the buffer alive while using the matches, the usual contract for functions that return views.

### Q2: How do you test the parts that do touch files and processes?

Leave I/O in a thin outer layer and test it end to end, by running the real executable with fixture files and checking its output and exit status. CTest makes that part of the normal build:

```cmake
enable_testing()
add_executable(mgrep src/main.cpp src/search.cpp src/args.cpp)

# End-to-end: run the built program on fixture files.
add_test(NAME finds_match COMMAND mgrep -n error ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/app.log)
set_tests_properties(finds_match PROPERTIES PASS_REGULAR_EXPRESSION "^4:error: timeout")

add_test(NAME no_match_exits_1 COMMAND mgrep absent ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/app.log)
set_tests_properties(no_match_exits_1 PROPERTIES WILL_FAIL TRUE)   # exit status 1 counts as failure

add_test(NAME bad_option_exits_2 COMMAND mgrep -x foo)
set_tests_properties(bad_option_exits_2 PROPERTIES WILL_FAIL TRUE)
```

The split determines the balance: dozens of fast unit tests on `parse_args` and `find_matches`, and a handful of end-to-end tests proving that the pieces are wired together and the exit statuses are right. A design where everything goes through `printf` and `std::exit` would need *every* test to be an end-to-end test, which is slower, needs fixture files, and catches fewer edge cases.

### Q3: Which substring-search algorithm is fastest?

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <string_view>

template <class F>
double best_ms(F f) {                              // fastest of five runs: least disturbed by noise
    double best = 1e300;
    for (int i = 0; i < 5; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    return best;
}

int main() {
    std::string text;                              // 32 MB of pseudo-random lowercase "words"
    text.reserve((32u << 20) + 64);
    std::uint32_t x = 12345;
    while (text.size() < (32u << 20)) {
        x = x * 1664525u + 1013904223u;            // a fixed LCG: the same text everywhere
        text += static_cast<char>('a' + (x >> 24) % 26);
        if ((x & 7) == 0) text += ' ';
    }
    const std::string needle = "needle in a haystack of text";
    text += needle;                                // the only occurrence is at the very end

    std::size_t found[4];
    double t_find = best_ms([&] { found[0] = std::string_view(text).find(needle); });
    double t_search = best_ms([&] {
        found[1] = static_cast<std::size_t>(std::search(text.begin(), text.end(), needle.begin(), needle.end()) - text.begin());
    });
    double t_bmh = best_ms([&] {
        found[2] = static_cast<std::size_t>(std::search(text.begin(), text.end(),
            std::boyer_moore_horspool_searcher(needle.begin(), needle.end())) - text.begin());
    });
    double t_bm = best_ms([&] {
        found[3] = static_cast<std::size_t>(std::search(text.begin(), text.end(),
            std::boyer_moore_searcher(needle.begin(), needle.end())) - text.begin());
    });

    bool agree = found[0] == found[1] && found[1] == found[2] && found[2] == found[3];
    std::printf("all four found offset %zu: %s\n", found[0], agree ? "yes" : "no");
    std::printf("string_view::find             %7.2f ms\n", t_find);
    std::printf("std::search (naive)           %7.2f ms\n", t_search);
    std::printf("boyer_moore_horspool_searcher %7.2f ms\n", t_bmh);
    std::printf("boyer_moore_searcher          %7.2f ms\n", t_bm);
}
```

The needle sits at the end of 32 MB of text, so each algorithm scans everything. The fastest of five runs, three program runs each:

| Algorithm | Clang 19 `-O2`, MSVC standard library | g++ 11 `-O2`, libstdc++ |
| --- | --- | --- |
| `string_view::find` | 4.17 to 4.41 ms | 13.00 to 13.47 ms |
| `std::search` | 4.08 to 4.12 ms | 17.23 to 17.68 ms |
| `boyer_moore_horspool_searcher` | 6.08 to 6.31 ms | 7.24 to 7.47 ms |
| `boyer_moore_searcher` | 5.92 to 6.18 ms | 7.84 to 8.26 ms |

All four found the same offset on both platforms. With libstdc++, the textbook holds: Boyer-Moore-Horspool skips ahead by up to the pattern length on a mismatch and beats a scan that looks at every position. With the MSVC library, the "naive" `std::search` and `find` are about 1.5 times *faster* than either Boyer-Moore searcher. This library version dispatches `std::search` on byte ranges to a separately compiled routine (`__std_search_1` in its headers), part of its vectorized algorithms, which compares many bytes per instruction.

So measure on your platforms before choosing. Production tools go further than either: GNU grep combines a Boyer-Moore variant with automaton-based matching, and ripgrep uses SIMD candidate filters (`memchr` on a rare byte, the Teddy algorithm). For `mgrep`, `string_view::find` is a good default. The searchers are worth trying for long patterns on libstdc++ and libc++, and a searcher object can be constructed once and reused for every line or file.

---

## Notes

- Structure tools as a functional core (pure, data in and data out) and an imperative shell (I/O, process). Test the core with tables of cases and the shell with a few end-to-end runs.
- Pin down line-oriented edge cases explicitly: no trailing newline, CRLF, empty input, empty lines.
- CTest's `PASS_REGULAR_EXPRESSION` and `WILL_FAIL` check a program's output and exit status without a test framework.
- The C++17 searchers (`boyer_moore_searcher`, `boyer_moore_horspool_searcher`) plug into `std::search`. Construct them once per pattern.
- The fastest search algorithm differs between standard libraries: libstdc++ favored Boyer-Moore-Horspool, and the MSVC library favored its vectorized `std::search`. Measure, then decide.
