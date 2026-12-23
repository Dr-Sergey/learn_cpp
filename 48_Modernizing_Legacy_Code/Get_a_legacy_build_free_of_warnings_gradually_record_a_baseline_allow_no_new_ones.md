# Get a legacy build free of warnings gradually: record a baseline, allow no new ones

**Category:** Modernizing Legacy Code  
**Standard:** Not version-specific  
**Reference:** <https://clang.llvm.org/docs/DiagnosticsReference.html>  

---

## Topic Overview

Turn on `-Wall -Wextra` in a fifteen-year-old codebase, and the compiler prints thousands of warnings. With `-Werror` nothing builds. Without it, the flood scrolls past and nobody reads it. Both usually end the same way: someone adds `-w`, and the few warnings that pointed at real bugs are gone with the rest.

The way out is a ratchet. Accept the warnings that exist today, and fail the build when a new one appears. The number can then only go down:

1. **Silence what isn't yours.** Third-party headers and generated code are handled separately (Q3), so that the rest of the list is work you can do.
2. **Turn the flags on and record a baseline:** how many warnings of each kind each file has today.
3. **Fail CI when one of those counts goes up** (Q1). From that day on, nobody adds to the pile.
4. **Work the baseline down one kind at a time**, the dangerous kinds first (Q2).
5. **Lock each finished kind with `-Werror=<kind>`**, so that a new one fails on the developer's machine and not later in CI.

When the baseline is empty, delete it and build with `-Werror` in CI.

There are three ratchets, and a migration uses all of them:

| Ratchet | What it locks | When to use it |
| --- | --- | --- |
| A baseline file | Every file and every kind, clean or not | From the first day |
| `-Werror=return-type` | One kind of warning, in the whole codebase | When that kind has reached zero |
| `-Werror` on one target | Every kind, in one library | When that library is clean, and for every new library |

For what the individual flags report, see [the topic on `-Wall`, `-Wextra` and `-Wpedantic`](../18_Tooling_and_Debugging/Use_-Wall_-Wextra_-Wpedantic_and_treat_warnings_as_errors_in_CI.md).

---

## Self-Assessment

### Q1: How do you fail the build on a new warning while thousands of old ones remain?

Count the warnings by file and by kind, keep the counts in version control, and compare the log of every build with them. The program below does that. Both logs in it are real output of Clang 19 for a small inventory library, built with `-std=c++17 -Wall -Wextra -fno-caret-diagnostics`. The second one was taken after someone cleaned up `report.cpp` and added a function to `stock.cpp`:

```cpp
// warning_ratchet.cpp: fails a build when a file gains warnings of some kind.
#include <algorithm>
#include <iostream>
#include <map>
#include <print>
#include <regex>
#include <set>
#include <sstream>
#include <string>

using Counts = std::map<std::string, int>;      // "src/stock.cpp -Wsign-compare" -> 2

// Counts the distinct warnings in a compiler log by file and flag.
Counts summarize(std::istream& log) {
    static const std::regex warning(R"((.+):\d+:\d+: warning: .* \[(-W[^\]]+)\])");
    std::set<std::string> seen;
    Counts counts;
    for (std::string line; std::getline(log, line);) {
        std::smatch match;
        if (!std::regex_match(line, match, warning)) continue;
        if (!seen.insert(line).second) continue;     // a header's warning, repeated by another file
        std::string file = match[1];
        std::ranges::replace(file, '\\', '/');
        ++counts[file + " " + match[2].str()];
    }
    return counts;
}

// Prints every change against the baseline. Returns the number of entries that got worse.
int compare(const Counts& baseline, const Counts& current) {
    const auto count_in = [](const Counts& counts, const std::string& key) {
        const auto it = counts.find(key);
        return it == counts.end() ? 0 : it->second;
    };
    int worse = 0;
    for (const auto& [key, now] : current) {
        const int before = count_in(baseline, key);
        if (now > before) {
            std::println("WORSE  {}: {} -> {}", key, before, now);
            ++worse;
        }
    }
    for (const auto& [key, before] : baseline) {
        const int now = count_in(current, key);
        if (now < before) std::println("better {}: {} -> {}", key, before, now);
    }
    return worse;
}

int main() {
    // Recorded on the day the flags were turned on. A real tool reads both logs from files.
    std::istringstream recorded(R"(
In file included from src/stock.cpp:1:
include\stock.h:16:19: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/stock.cpp:4:23: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/stock.cpp:13:64: warning: unused parameter 'force' [-Wunused-parameter]
src/stock.cpp:14:23: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/stock.cpp:20:1: warning: non-void function does not return a value in all control paths [-Wreturn-type]
src/stock.cpp:23:18: warning: unused variable 'count' [-Wunused-variable]
In file included from src/report.cpp:1:
include\stock.h:16:19: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/report.cpp:5:34: warning: format specifies type 'long' but the argument has type 'int' [-Wformat]
src/report.cpp:4:54: warning: unused parameter 'verbose' [-Wunused-parameter]
)");
    // Today: report.cpp was cleaned up, and stock.cpp gained a function with the usual loop.
    std::istringstream today(R"(
In file included from src/stock.cpp:1:
include\stock.h:17:19: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/stock.cpp:4:23: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/stock.cpp:13:64: warning: unused parameter 'force' [-Wunused-parameter]
src/stock.cpp:14:23: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
src/stock.cpp:20:1: warning: non-void function does not return a value in all control paths [-Wreturn-type]
src/stock.cpp:23:18: warning: unused variable 'count' [-Wunused-variable]
src/stock.cpp:30:23: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
In file included from src/report.cpp:1:
include\stock.h:17:19: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
)");
    const Counts baseline = summarize(recorded);
    std::println("baseline:");
    for (const auto& [key, count] : baseline) std::println("  {} {}", key, count);
    std::println("today:");
    const int worse = compare(baseline, summarize(today));
    std::println("{}", worse == 0 ? "OK" : "FAIL: fix the new warnings");   // CI: return worse != 0
}
// Output:
// baseline:
//   include/stock.h -Wsign-compare 1
//   src/report.cpp -Wformat 1
//   src/report.cpp -Wunused-parameter 1
//   src/stock.cpp -Wreturn-type 1
//   src/stock.cpp -Wsign-compare 2
//   src/stock.cpp -Wunused-parameter 1
//   src/stock.cpp -Wunused-variable 1
// today:
// WORSE  src/stock.cpp -Wsign-compare: 2 -> 3
// better src/report.cpp -Wformat: 1 -> 0
// better src/report.cpp -Wunused-parameter: 1 -> 0
// FAIL: fix the new warnings
```

The details that make a baseline usable:

- **The key has no line number.** Declaring the new function in `stock.h` moved that header's old warning from line 16 to line 17. With line numbers in the baseline, every edit above an old warning would look like a new warning.
- **Repeated lines count once.** The compiler prints a header's warning again for every file that includes the header. Without the `seen` set, one new `#include` would look like a new warning.
- **A count can hide a swap.** Fix one sign comparison in a file and add another, and the count stays the same. That is the price of a baseline that survives edits.
- **Record again when a count drops.** Commit the smaller baseline together with the fix. Otherwise the file can slip back to its old count, and nothing fails.

The logs have to be comparable, too. Take them from a full rebuild, because an incremental build prints only the warnings of the files it recompiles. Pin the compiler version, because each release adds and rewords warnings, and record a new baseline in the commit that upgrades the compiler. MSVC formats its messages differently (`app.cpp(4): warning C4101: ...`), so it needs its own pattern and its own baseline.

Clang 20 and later can do part of this without a tool. The option `--warning-suppression-mappings=baseline.txt` names a file that silences chosen kinds of warning in chosen source files:

```text
[sign-compare]
src:*src/stock.cpp
src:*include/stock.h
```

Everything that isn't listed is still reported, so `-Werror` can be on from the first day. The unit is a whole file, though: a second sign comparison in `stock.cpp` goes unnoticed. The examples in this guide are built with Clang 19, which rejects the option, so this file is taken from Clang's documentation and wasn't tested here.

### Q2: Which warnings do you fix first, and can a fix break working code?

Fix by kind, not by file. This command lists the kinds in a build log by frequency. Here is what it prints for the first log above:

```text
$ sort -u build.log | grep -oE '\[-W[a-z-]+\]' | sort | uniq -c | sort -rn
      3 [-Wsign-compare]
      2 [-Wunused-parameter]
      1 [-Wunused-variable]
      1 [-Wreturn-type]
      1 [-Wformat]
```

Frequency tells you how much work a kind is, not how urgent it is. For the order, go by what a hit usually means. Not all of these kinds are in `-Wall -Wextra`; add the others by name.

| Order | Kinds | What a hit usually means |
| --- | --- | --- |
| 1 | `-Wreturn-type`, `-Wformat`, `-Wuninitialized`, `-Wdelete-non-virtual-dtor` | Undefined behavior, waiting for the right input |
| 2 | `-Wsign-compare`, `-Wparentheses`, `-Wimplicit-fallthrough`, `-Wshadow`, `-Woverloaded-virtual` | Sometimes a bug, so every hit needs a look |
| 3 | `-Wunused-variable`, `-Wunused-parameter`, `-Wsuggest-override` | Clutter, often fixable by [clang-tidy](../18_Tooling_and_Debugging/Use_static_analysis_with_clang-tidy_for_modernization_and_readability_checks.md) |
| 4 | `-Wconversion`, `-Wsign-conversion`, `-Wold-style-cast` | Mostly noise in old code. Turn them on last, one target at a time |

The single `-Wreturn-type` is the worst line in the log. `Stock::remove` returns `true` when it finds the item. When it doesn't, control runs off the end of the function:

<!-- compile: fragment: a member function of the inventory library -->
```cpp
bool Stock::remove(const std::string& name, int quantity, bool force) {
    for (int i = 0; i < items.size(); ++i) {
        if (items[i].name == name) {
            items[i].quantity -= quantity;
            return true;
        }
    }
}
```

That is undefined behavior, and removing an item that doesn't exist gives a different result in every build:

| Build | `stock.remove("nut", 1, false)` |
| --- | --- |
| Clang 19, `-O0` | The program stops with an illegal instruction |
| Clang 19, `-O2` | Returns `true`, as if it had worked |
| GCC 11, `-O0` | Returns `false`, the right answer, by luck |
| GCC 11, `-O2` | The program crashes |

The unused parameter in the same function deserves a question, not a quick deletion. `remove` takes a `force` flag and ignores it. That is either a leftover or a feature that nobody finished.

A fix can also break code that works. The most common one adds a cast to silence `-Wsign-compare`. This program compares four versions of the same bounds check:

```cpp
#include <cstddef>
#include <print>
#include <utility>

// Four versions of the same bounds check. Each returns true if the index is rejected.
bool original(int index, std::size_t size) { return index >= size; }                      // warns
bool with_cast(int index, std::size_t size) { return index >= static_cast<int>(size); }   // silent
bool with_cmp(int index, std::size_t size) { return std::cmp_greater_equal(index, size); }
bool complete(int index, std::size_t size) { return index < 0 || std::cmp_greater_equal(index, size); }

int main() {
    std::println("{:>5} {:>9} {:>10} {:>9} {:>9}", "index", "original", "with_cast", "with_cmp", "complete");
    for (int index : {2, 3, -1})
        std::println("{:>5} {:>9} {:>10} {:>9} {:>9}", index, original(index, 3), with_cast(index, 3),
                     with_cmp(index, 3), complete(index, 3));
}
// Output:
// index  original  with_cast  with_cmp  complete
//     2     false      false     false     false
//     3      true       true      true      true
//    -1      true      false     false      true
```

`original` is the check in `Stock::label`, `if (index >= items.size()) return "?";`. The comparison converts `index` to an unsigned type, so `-1` becomes a huge number and is rejected. Nobody planned that, but callers may rely on it. The cast removes the accident along with the warning: `label(-1)` now passes the check and reads `items[-1]`. `std::cmp_greater_equal` compares the mathematical values, and `-1` is not greater than 3, so here it lets the same call through. Only the version that names both conditions keeps the behavior. The lasting fix is to make the parameter a `std::size_t`, once the callers allow it.

So treat the cleanup like any other refactoring: [pin the behavior first](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md), change one kind of warning per commit, and run the tests after each. Then lock the kind that reached zero. A new hit is now an error for everyone:

```text
$ clang++ -std=c++17 -Wall -Wextra -Werror=return-type -Iinclude -c src/stock.cpp
src/stock.cpp:20:1: error: non-void function does not return a value in all control paths [-Werror,-Wreturn-type]
```

Near the end it is shorter to turn the list around. `-Wall -Wextra -Werror -Wno-error=sign-compare` makes every kind an error except the ones that are still in the baseline.

### Q3: What do you do about warnings in code that isn't yours?

**Third-party headers: include them as system headers.** The compiler then keeps their warnings to itself. In this example, `legacy_json.h` from a vendor has a sign comparison, and `app.cpp` has an unused variable:

```text
$ clang++ -std=c++17 -Wall -Wextra -Ivendor -c app.cpp
vendor\legacy_json.h:6:23: warning: comparison of integers of different signs: 'int' and 'size_type' (aka 'unsigned long long') [-Wsign-compare]
app.cpp:4:9: warning: unused variable 'unused' [-Wunused-variable]
$ clang++ -std=c++17 -Wall -Wextra -isystem vendor -c app.cpp
app.cpp:4:9: warning: unused variable 'unused' [-Wunused-variable]
```

GCC has the same option. For MSVC, use `/external:I vendor /external:W0` instead of `/I vendor`. In CMake, the headers of a bundled library become system headers with `add_subdirectory(vendor vendor SYSTEM)`, or with `SYSTEM` in `FetchContent_Declare` (both since CMake 3.25). Imported targets, which is what `find_package` usually gives you, are treated that way by default.

**Third-party and generated source files that your build compiles: turn their warnings off, for that target only.** `target_compile_options(generated_parser PRIVATE -w)` is the one good use of `-w`.

**Your own code, where the compiler is wrong: silence the smallest possible region, and write down why.** The usual tool is `#pragma GCC diagnostic`, with `push` before and `pop` after. In a header, both are essential. This one leaves them out:

```cpp
// leaky.h
#pragma GCC diagnostic ignored "-Wunused-variable"
inline int answer() { return 42; }
```

Every file that includes it loses the warning from that point on. Clang 19 and GCC 11 print nothing for `#include "leaky.h"` followed by `void f() { int never_used; }`. With `push` and `pop` in the header, both report the variable again. Old codebases are full of such headers, so search for `diagnostic ignored`, `#pragma warning(disable` and `-Wno-` *before* you record the baseline. Otherwise it counts only the warnings that nobody has hidden yet.

**Other people who build your code: don't impose `-Werror` on them.** A user with a newer compiler gets warnings you have never seen, and with `-Werror` they get a broken build. Keep it in CI and in your team's presets. If the project sets CMake's `COMPILE_WARNING_AS_ERROR` property (since 3.24), users can still turn it off by configuring with `cmake --compile-no-warning-as-error`.

---

## Notes

- Don't choose between "fix everything" and `-w`. Record what exists, fail on anything new, and work the list down.
- Key the baseline by file and kind of warning, not by line, and count a header's warning once. Compare full rebuilds with a pinned compiler version.
- Fix the kinds that mean undefined behavior first, starting with `-Wreturn-type`. Lock each kind with `-Werror=<kind>` when it reaches zero.
- Fixing a warning changes code. A cast that silences `-Wsign-compare` can turn a rejected index into an out-of-bounds read, so run the tests after every batch.
- Include third-party headers with `-isystem` or `/external:I`, and check your own headers for suppressions that leak into every file that includes them.
