# Use sanitizer-driven testing as part of the CI pipeline

**Category:** Testing and Verification  
**Standard:** Not version-specific  
**Reference:** <https://clang.llvm.org/docs/UsersManual.html#controlling-code-generation>  

---

## Topic Overview

A test suite can pass every assertion while reading past the end of a buffer, overflowing a signed integer or racing on shared data. Those bugs are undefined behavior: the test passes today and the release crashes next month. Sanitizers are compiler instrumentation that turns such bugs into immediate, reported failures. Running the existing tests under them in CI makes every commit pay for that check automatically.

| Sanitizer | Flag | Detects | Typical cost |
| --- | --- | --- | --- |
| AddressSanitizer (ASan) | `-fsanitize=address` | Out-of-bounds access, use-after-free, double free | ~2x slower, 2-3x memory |
| LeakSanitizer (LSan) | included in ASan on Linux, or `-fsanitize=leak` | Memory leaks, checked at exit | small, at exit |
| UndefinedBehaviorSanitizer (UBSan) | `-fsanitize=undefined` | Signed overflow, invalid shifts, misalignment, null dereference | small |
| ThreadSanitizer (TSan) | `-fsanitize=thread` | Data races, lock-order inversions | ~5-15x slower, 5-10x memory |
| MemorySanitizer (MSan, Clang only) | `-fsanitize=memory` | Reads of uninitialized memory | ~3x slower |

ASan, TSan and MSan cannot be combined in one binary, and UBSan combines with any of them. So the usual pipeline has separate jobs:

```text
+-----------------+-----------------------+-----------------+-----------------+
| release         | asan-ubsan            | tsan            | static-analysis |
| -O2 -DNDEBUG    | -O1 -g                | -O1 -g          | clang-tidy      |
| no sanitizers   | -fsanitize=           | -fsanitize=     | --analyze       |
|                 |   address,undefined   |   thread        |                 |
| ctest           | ctest                 | ctest           |                 |
| ships           | blocks merge on error | blocks merge    | blocks merge    |
+-----------------+-----------------------+-----------------+-----------------+
```

---

## Self-Assessment

### Q1: Set up sanitizer builds in CMake and fail CI on any report

Make the sanitizer a cache variable, so CI selects it per job and developers can reproduce a CI failure locally with the same switch:

```cmake
set(SANITIZER "" CACHE STRING "Sanitizers to enable: address,undefined | thread | memory | empty")

if(SANITIZER)
    add_compile_options(-fsanitize=${SANITIZER}
                        -fno-omit-frame-pointer   # complete stack traces
                        -fno-sanitize-recover=all # every report aborts the test
                        -g)
    add_link_options(-fsanitize=${SANITIZER})
endif()
```

`-fno-sanitize-recover=all` matters most for UBSan. By default UBSan prints a report and keeps running, so a test that triggers undefined behavior still passes. With the flag, the first report aborts the process and the test fails.

The workflow runs one job per configuration. Runtime options go in environment variables:

```yaml
# .github/workflows/sanitizers.yml
name: sanitizers
on: [push, pull_request]

jobs:
  test:
    runs-on: ubuntu-24.04
    strategy:
      fail-fast: false
      matrix:
        sanitizer: ["address,undefined", "thread"]
    env:
      ASAN_OPTIONS: "detect_leaks=1:abort_on_error=1:check_initialization_order=1:strict_init_order=1"
      UBSAN_OPTIONS: "print_stacktrace=1"
      TSAN_OPTIONS: "halt_on_error=1:second_deadlock_stack=1"
    steps:
      - uses: actions/checkout@v4
      - run: cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=clang++ "-DSANITIZER=${{ matrix.sanitizer }}"
      - run: cmake --build build
      - run: ctest --test-dir build --output-on-failure
```

| Setting | Effect |
| --- | --- |
| `-fno-sanitize-recover=all` | compile time: make every report fatal |
| `ASAN_OPTIONS=abort_on_error=1` | abort (and dump core where enabled) instead of a plain exit |
| `ASAN_OPTIONS=detect_leaks=1` | run LeakSanitizer at exit |
| `ASAN_OPTIONS=check_initialization_order=1:strict_init_order=1` | catch the static initialization order fiasco |
| `UBSAN_OPTIONS=print_stacktrace=1` | add a stack trace to each UBSan report |
| `TSAN_OPTIONS=halt_on_error=1` | stop at the first race |

The test binary can tell which sanitizer it was built with, which is handy for skipping a test that cannot work under one of them, for example one that measures memory use:

```cpp
#include <cstdio>

#if defined(__SANITIZE_ADDRESS__)            // GCC and MSVC
#  define HAS_ASAN 1
#elif defined(__has_feature)                 // Clang
#  if __has_feature(address_sanitizer)
#    define HAS_ASAN 1
#  endif
#endif

#if defined(__SANITIZE_THREAD__)
#  define HAS_TSAN 1
#elif defined(__has_feature)
#  if __has_feature(thread_sanitizer)
#    define HAS_TSAN 1
#  endif
#endif

int main() {
#ifdef HAS_ASAN
    std::puts("ASan: on");
#else
    std::puts("ASan: off");
#endif
#ifdef HAS_TSAN
    std::puts("TSan: on");
#else
    std::puts("TSan: off");
#endif
}
// Output (normal build):
// ASan: off
// TSan: off
```

### Q2: Why should sanitizer builds be separate CI jobs, and what belongs next to them?

| Reason | Details |
| --- | --- |
| They exclude each other | ASan, TSan and MSan each replace the allocator and map their own shadow memory, so one binary can carry only one of them |
| Speed and memory | TSan is often 5-15x slower and uses 5-10x the memory. Keeping it in its own job keeps the release job fast and avoids running out of memory on the CI runner |
| Different flags | Sanitizer builds want `-O1 -g -fno-omit-frame-pointer`. The release job tests the flags you ship |
| Different dependencies | ASan works with uninstrumented libraries but misses bugs inside them. MSan needs every library, including the C++ standard library, built with MSan, or it reports false positives |
| Separate signals | A failure in the release job means wrong results. A failure in a sanitizer job means undefined behavior. Separate jobs make the failure obvious |

High optimization can also *hide* undefined behavior from UBSan: when the optimizer has already removed code by assuming the UB cannot happen, there is nothing left to check. That is another reason sanitizer jobs build at `-O1` rather than `-O3`.

Static analysis belongs in the same pipeline. It finds bugs on paths the tests never execute, which sanitizers cannot see:

```yaml
  static-analysis:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@v4
      - run: cmake -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
      - run: clang-tidy -p build --checks='-*,bugprone-*,clang-analyzer-*,cert-*' --warnings-as-errors='bugprone-*,clang-analyzer-*' src/*.cpp
```

An MSan job is worth adding for code that parses untrusted input, but only if the whole dependency tree can be built with Clang and MSan.

### Q3: Suppress known issues without hiding real bugs

Fix the bug if it is in your code. Suppressions are for code you cannot change, and each sanitizer has its own rules:

| Sanitizer | Runtime suppressions file supports | Example entry |
| --- | --- | --- |
| LSan | leaks by function, file or library | `leak:libvendor.so` |
| TSan | `race`, `deadlock`, `mutex`, `thread`, `signal`, `called_from_lib` | `race:third_party/logger/*` |
| UBSan | one specific check by file, function or module (not check groups) | `alignment:packed_proto.cc` |
| ASan | only interceptor and ODR reports, not overflows or use-after-free | `odr_violation:^vendor_global$` |

```bash
LSAN_OPTIONS="suppressions=sanitizers/lsan.supp" \
TSAN_OPTIONS="suppressions=sanitizers/tsan.supp:halt_on_error=1" \
UBSAN_OPTIONS="suppressions=sanitizers/ubsan.supp:print_stacktrace=1" \
ctest --test-dir build --output-on-failure
```

Two limits are easy to miss. UBSan can only suppress *recoverable* checks, so a check you want to suppress must be recoverable. Compile with, for example, `-fno-sanitize-recover=all -fsanitize-recover=alignment` instead of making everything fatal. ASan cannot suppress a memory error in third-party code at run time at all. Either don't instrument that code (Clang's `-fsanitize-ignorelist=` file, with `src:` and `fun:` entries), or fix it.

In your own code, a function attribute documents the exception where it applies:

```cpp
// A deliberately unaligned read in a packed wire-format decoder.
// UBSan's alignment check is disabled for this one function only.
__attribute__((no_sanitize("alignment")))
unsigned read_u32_unaligned(const unsigned char* p) {
    return *reinterpret_cast<const unsigned*>(p);   // prefer std::memcpy in new code
}
```

Don't use attributes to silence reports you have not understood. An intentional *unsigned* wraparound needs no suppression: it is well-defined, and `-fsanitize=undefined` does not check it. Only Clang's optional `-fsanitize=unsigned-integer-overflow` reports it, and that check is a style policy, not UB detection.

---

## Notes

- ASan+UBSan in one job and TSan in another is the standard baseline. Add MSan only where the whole build can be instrumented.
- Always use `-fno-sanitize-recover=all` in CI, except for checks you deliberately suppress at run time.
- `-g -fno-omit-frame-pointer` give complete, symbolized stack traces. If traces show `??`, point `ASAN_SYMBOLIZER_PATH` at `llvm-symbolizer`.
- MSVC supports ASan (`/fsanitize=address`) but not UBSan, TSan or MSan. Use Clang or a Linux runner for those.
- Sanitizers only check code that runs. Pair them with coverage reports and fuzzing to reach the code your unit tests miss.
- Keep suppression files in the repository, one reason per entry, and review them like code.
