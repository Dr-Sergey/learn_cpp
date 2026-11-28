# Use the Clang Static Analyzer for path-sensitive bug finding

**Category:** Testing and Verification  
**Standard:** Not version-specific  
**Reference:** <https://clang.llvm.org/docs/ClangStaticAnalyzer.html>  

---

## Topic Overview

Compiler warnings and most clang-tidy checks look at one statement or function at a time and match *patterns*. The Clang Static Analyzer works differently: it *symbolically executes* each function, following every feasible path through the branches with symbolic values, and reports a bug only if it finds a concrete path that leads to one. It explains the result as a numbered sequence of steps: "1. Assuming `p` is null. 2. Taking false branch. 3. Dereference of null pointer".

That path sensitivity lets it find bugs that need specific combinations of conditions:

| Checker group | Examples of what it finds |
| --- | --- |
| `core` | Null dereference, division by zero, use of uninitialized values, undefined shifts |
| `cplusplus` | Use after `delete`, double `delete`, mismatched `new[]`/`delete`, use after move |
| `unix` | `malloc`/`free` misuse, leaks, wrong arguments to POSIX APIs |
| `deadcode` | Stores that are never read |
| `security` | Insecure API use, tainted data reaching sensitive sinks (some checkers optional) |
| `alpha.*` | Experimental checkers, more false positives |

Ways to run it:

```bash
clang++ --analyze -std=c++20 file.cpp                 # one file, text diagnostics
scan-build cmake --build build                         # wrap a build, HTML report per bug
clang-tidy -checks='-*,clang-analyzer-*' file.cpp -p build   # through clang-tidy
CodeChecker analyze compile_commands.json -o reports  # project-wide, with result tracking
```

MSVC's `/analyze` and GCC's `-fanalyzer` are similar path-sensitive analyzers built into those compilers.

---

## Self-Assessment

### Q1: Find a null dereference that only happens on one path

This code is correct on most paths, which is why tests miss it. The analyzer finds the one path where `config` is null *and* `verbose` is true:

<!-- compile: fragment: analyzer input, contains a deliberate bug -->
```cpp
#include <cstdio>

struct Config { int level; };

Config* load_config(bool from_file);   // may return nullptr

int log_level(bool from_file, bool verbose) {
    Config* config = load_config(from_file);
    int level = 1;
    if (config) level = config->level;
    if (verbose) level = config->level + 1;    // bug: config may be null here
    return level;
}
```

```text
$ clang++ --analyze -std=c++20 log.cpp
log.cpp:11:26: warning: Access to field 'level' results in a dereference of a null
               pointer (loaded from variable 'config') [core.NullDereference]
   11 |     if (verbose) level = config->level + 1;    // bug: config may be null here
      |                          ^~~~~~~~~~~~~
```

The analyzer learned from the first `if (config)` that the author considers `config` possibly null, and then found the path where that null value reaches the second dereference. A pattern-based check would have no reason to flag line 11.

### Q2: Catch C++ lifetime bugs: use after move and use after delete

The `cplusplus` checkers track object states across a function:

<!-- compile: fragment: analyzer input, contains deliberate bugs -->
```cpp
#include <memory>
#include <string>
#include <utility>
#include <vector>

void process(std::vector<std::string> items);

void pipeline(std::vector<std::string> names, bool retry) {
    process(std::move(names));
    if (retry)
        process(names);            // analyzer: Moved-from object 'names' of type 'std::vector' is copied
}

void cleanup(bool early) {
    int* buffer = new int[64];
    if (early) {
        delete[] buffer;
    }
    buffer[0] = 0;                 // analyzer: Use of memory after it is freed (when early)
    delete[] buffer;               // also a double free, but see below
}
```

The analyzer reports two warnings here, not three. Once a path reaches a bug, the analyzer stops exploring it, so the double `delete[]` on the same `early == true` path is not reported until the first bug is fixed. Fixing analyzer findings one at a time and re-running is normal.

For moved-from objects the analyzer models standard library types specially. It knows that a moved-from `std::unique_ptr` is null, and that calling most methods on a moved-from `std::vector` is suspicious, though not undefined. Sanitizers catch the `cleanup` bug at run time, but only if a test happens to call `cleanup(true)`. The analyzer finds it without running anything.

### Q3: How do you introduce the analyzer into a large project without drowning in warnings?

The usual adoption path:

1. **Run it in CI on changed files only** (or with CodeChecker's baseline feature), so new code is held to the standard while existing findings are triaged separately.
2. **Triage the existing findings by checker.** Fix the high-value ones (null dereference, use after free, leaks) first. Disable checkers that are noisy for your code base with `-analyzer-disable-checker`.
3. **Teach the analyzer your invariants** instead of silencing it. An `assert(p != nullptr)` or `[[gnu::nonnull]]`/`_Nonnull` annotation tells it a path is impossible, and `[[gnu::noreturn]]` on error handlers prunes paths after them.
4. **Suppress true false positives locally.** Clang 18+ supports `[[clang::suppress]]` on a statement or declaration, and `#ifndef __clang_analyzer__` excludes code from analysis entirely.
5. **Look at the HTML reports.** The step-by-step path is the fastest way to decide whether a finding is real.

Analysis is slower than compilation (often several times), so many teams run it nightly or on pull requests rather than on every local build.

---

## Notes

- The analyzer reasons within a translation unit, with limited inlining across function calls. Cross-translation-unit analysis (CTU) can be enabled with CodeChecker or `scan-build --ctu`, at a higher cost.
- It is complementary to sanitizers. The analyzer explores paths that tests never execute, and sanitizers catch bugs that depend on run-time values the analyzer cannot model.
- `deadcode.DeadStores` findings are often harmless, but they are a good source of real bugs: a computed value that is never used frequently means a typo or a missing line.
- GCC's `-fanalyzer` is strongest on C code. For C++, the Clang Static Analyzer and MSVC `/analyze` are more mature.
