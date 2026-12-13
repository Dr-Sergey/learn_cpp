# Fuzz C++ code with libFuzzer, AFL++, and sanitizers

**Category:** Tooling and Debugging  
**Standard:** Not version-specific  
**Reference:** <https://llvm.org/docs/LibFuzzer.html>  

---

## Topic Overview

A fuzzer runs a function millions of times with generated inputs, looking for crashes, hangs and sanitizer reports. Modern fuzzers are *coverage-guided*. The target is compiled with instrumentation that records which branches each input executes. An input that reaches new code is saved in the *corpus* and mutated further, so the fuzzer works its way deeper into the code instead of throwing random bytes at the first validation check.

```text
 corpus ──> mutate (bit flips, inserts, splices, dictionary words, values seen in comparisons)
   ^              │
   │              v
   │       LLVMFuzzerTestOneInput(data, size)  ── instrumented code under test
   │              │
   └── new coverage? keep the input      crash or sanitizer report? save it as crash-<sha1>
```

The fuzzer finds the inputs and a sanitizer recognizes the bug. Without AddressSanitizer, a one-byte heap overflow usually does not crash, and the fuzzer never notices it. That is why fuzz targets are always built with ASan, usually together with UBSan.

| Fuzzer | Model | Notes |
| --- | --- | --- |
| libFuzzer | in-process, ships with Clang | `-fsanitize=fuzzer`. Works on Linux, macOS and Windows. In maintenance mode, but still the common target format |
| AFL++ | fork server or persistent mode | Builds and runs libFuzzer-style targets too, with strong mutators and parallel campaigns |
| honggfuzz | in-process or fork | Also accepts the libFuzzer entry point |

All three accept the same entry point, `LLVMFuzzerTestOneInput`. Write the target once and any of them can run it, including continuous services such as OSS-Fuzz.

---

## Self-Assessment

### Q1: Write a fuzz target and build it with sanitizers

A fuzz target is a function that takes bytes, calls the code under test, and returns 0. It must be deterministic and fast, must not keep state between calls, and must not call `exit`. Bugs are signalled by crashing: a sanitizer report, an `assert`, or `__builtin_trap()`. This parser for a small record format has a bug: it trusts the length byte.

```cpp
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Format: "REC1", then records of the form [1-byte length][length bytes of name].
std::vector<std::string> parse_records(const std::uint8_t* data, std::size_t size) {
    std::vector<std::string> names;
    if (size < 4 || std::memcmp(data, "REC1", 4) != 0) return names;
    std::size_t pos = 4;
    while (pos < size) {
        std::size_t len = data[pos++];
        names.emplace_back(reinterpret_cast<const char*>(data + pos), len);   // BUG: len not checked
        pos += len;
    }
    return names;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    parse_records(data, size);
    return 0;
}
```

```bash
clang++ -g -O1 -fsanitize=fuzzer,address,undefined records_fuzz.cpp -o records_fuzz
mkdir corpus
./records_fuzz -seed=1 corpus
```

A run with Clang 19 on Windows (trimmed: the standard-library frames between `__asan_memcpy` and `parse_records` are removed):

```text
INFO: Seed: 1
#2      INITED cov: 5 ft: 5 corp: 1/1b exec/s: 0 rss: 35Mb
#12     NEW    cov: 6 ft: 6 corp: 2/5b lim: 4 exec/s: 0 rss: 35Mb L: 4/4 MS: 5 CrossOver-InsertByte-CopyPart-ChangeBit-CrossOver-
#755    NEW    cov: 7 ft: 7 corp: 3/9b lim: 11 exec/s: 0 rss: 35Mb L: 4/4 MS: 3 ChangeByte-ChangeBit-CMP- DE: "REC1"-
==21648==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x12912cb26ebb ...
READ of size 10 at 0x12912cb26ebb thread T0
    #0 0x7ff79038bf8b in __asan_memcpy
    #9 0x7ff790351166 in parse_records(unsigned char const *, unsigned __int64) records_fuzz.cpp:14
    #10 0x7ff7903512c8 in LLVMFuzzerTestOneInput records_fuzz.cpp:21
0x12912cb26ebb is located 0 bytes after 11-byte region [0x12912cb26eb0,0x12912cb26ebb)
artifact_prefix='./'; Test unit written to ./crash-6cac962e25e22e04ceb7800c1ff13fde171bdb99
```

How to read the log:

- `cov` counts covered code edges, `ft` counts features (edges with hit-count buckets), and `corp` is the corpus size in inputs and bytes.
- Each `NEW` line is an input that reached new code. `MS:` lists the mutations that produced it.
- At execution 755, `CMP- DE: "REC1"` shows libFuzzer learning the magic string from the arguments of the failing `memcmp`. Comparison tracing lets the fuzzer get past magic values and keywords that random mutation would almost never produce.
- Shortly after, an input made the parser read 10 bytes past the end of an 11-byte buffer. libFuzzer saved it as `crash-<sha1 of the input>`.

The empty-corpus start is worth knowing: libFuzzer then begins with a single byte, a newline (`0x0a`). Without the magic check, this parser crashed on that very first input, because it read the newline as a length of 10.

### Q2: Grow coverage with a seed corpus, a dictionary and the build system

The fuzzer reaches deep code much sooner when it starts from valid inputs. A *seed corpus* is a directory of sample files, one input per file. The corpus directory also collects every new input the fuzzer keeps, so it grows across runs:

```bash
mkdir -p corpus seeds
printf 'REC1\003abc\002xy' > seeds/two_records.bin
./records_fuzz corpus seeds -dict=records.dict -max_len=4096 -max_total_time=600 -jobs=8 -workers=8
./records_fuzz -merge=1 corpus_min corpus seeds   # keep only inputs that add coverage
./records_fuzz -runs=0 corpus                     # replay the corpus once, no new mutations
```

- `-dict=` lists tokens the format uses, one per line in quotes (`"REC1"`, `"\x00"`, keywords). It helps with tokens the comparison tracing cannot see, such as values compared after a hash or a table lookup.
- `-max_len` limits input size. Pick a realistic maximum, so time is spent where the bugs are.
- `-jobs`/`-workers` run parallel fuzzing processes that share the corpus directory.
- `-merge=1` minimizes the corpus into the first directory. Commit the minimized seed corpus, or cache it between CI runs.

In CMake, instrument the library with `-fsanitize=fuzzer-no-link` (coverage instrumentation without libFuzzer's `main`) and link only the fuzz executable with `-fsanitize=fuzzer`:

```cmake
option(ENABLE_FUZZING "Build fuzz targets (Clang only)" OFF)

if(ENABLE_FUZZING)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        message(FATAL_ERROR "libFuzzer targets need Clang")
    endif()
    target_compile_options(records PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
    target_link_options(records PUBLIC -fsanitize=address,undefined)

    add_executable(records_fuzz fuzz/records_fuzz.cpp)
    target_link_libraries(records_fuzz PRIVATE records)
    target_compile_options(records_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
    target_link_options(records_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)

    # Every saved input becomes a quick regression test: a file argument runs just that input.
    file(GLOB regression_inputs CONFIGURE_DEPENDS fuzz/regressions/*)
    foreach(input IN LISTS regression_inputs)
        get_filename_component(name "${input}" NAME)
        add_test(NAME fuzz_regression_${name} COMMAND records_fuzz "${input}")
    endforeach()
endif()
```

Fuzzing needs time more than it needs every commit. A common split is a short run on each pull request (a few minutes, with a cached corpus) and a long nightly or continuous run. AFL++ can run the same target: build it with `afl-clang-fast++ -fsanitize=fuzzer` and start `afl-fuzz -i seeds -o findings -- ./records_fuzz`.

### Q3: Reproduce, minimize and triage a crash, then keep it as a regression test

Passing a file instead of a directory runs that one input, so the crash reproduces deterministically:

```bash
./records_fuzz crash-6cac962e25e22e04ceb7800c1ff13fde171bdb99
./records_fuzz -minimize_crash=1 -runs=20000 -exact_artifact_path=minimized.bin crash-6cac962e25e22e04ceb7800c1ff13fde171bdb99
xxd minimized.bin
```

Minimization repeatedly mutates the crashing input to make it smaller while it still crashes. Here it went from 11 bytes to 9, then 7, then 5, and the result explains the bug at a glance:

```text
00000000: 5245 4331 0a                             REC1.
```

That is the magic string followed by a length byte of 10 with no data after it. Triage then follows the ASan report: the faulting line (`records_fuzz.cpp:14`), the access (a read of 10 bytes), and its position (just past the input buffer). The root cause is the unchecked length.

After the fix, the crashing inputs become permanent tests. Fuzz targets are ordinary functions, so a test can call them directly. In a real project the target lives in its own file and the test links it with a small driver. Here both are in one program:

```cpp
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Fixed parser: each length is checked against the bytes that remain.
std::vector<std::string> parse_records(const std::uint8_t* data, std::size_t size) {
    std::vector<std::string> names;
    if (size < 4 || std::memcmp(data, "REC1", 4) != 0) return names;
    std::size_t pos = 4;
    while (pos < size) {
        std::size_t len = data[pos++];
        if (len > size - pos) return {};             // FIX: truncated record
        names.emplace_back(reinterpret_cast<const char*>(data + pos), len);
        pos += len;
    }
    return names;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    parse_records(data, size);
    return 0;
}

int main() {
    // Inputs that once crashed the parser, kept as regression tests.
    const std::vector<std::vector<std::uint8_t>> regressions = {
        {'R', 'E', 'C', '1', 0x0a},                                      // minimized crash
        {'R', 'E', 'C', '1', 0x0a, 0x0a, 0x03, 0x08, 0x03, 0x03, 0x08},  // original crash
    };
    for (const auto& input : regressions)
        LLVMFuzzerTestOneInput(input.data(), input.size());

    const std::uint8_t good[] = {'R', 'E', 'C', '1', 3, 'a', 'b', 'c', 2, 'x', 'y'};
    auto names = parse_records(good, sizeof good);
    std::printf("%zu regression inputs passed; valid input has %zu records: %s %s\n",
                regressions.size(), names.size(), names[0].c_str(), names[1].c_str());
}
// Output: 2 regression inputs passed; valid input has 2 records: abc xy
```

Run the regression tests in the normal ASan+UBSan test job. A regression then fails loudly in CI, not after a night of fuzzing.

---

## Notes

- Build fuzz targets with `-g -O1 -fsanitize=fuzzer,address,undefined`. Run a separate MSan build only if every dependency can be instrumented.
- Keep targets fast and free of global state. Avoid I/O, logging and sleeps, and reset caches, so that each input behaves the same on every run.
- A timeout (`-timeout=N`, default 1200 seconds per input) and an out-of-memory limit (`-rss_limit_mb`) are bugs too: libFuzzer saves those inputs as `timeout-*` and `oom-*`.
- Check invariants inside the target (round-trip equality, comparison against a simpler reference implementation) to catch logic bugs, not only memory errors.
- With ASan on Windows, mixing code compiled with different container-annotation settings can produce `container-overflow` false positives. `ASAN_OPTIONS=detect_container_overflow=0` turns that check off.
- Open-source projects can get free continuous fuzzing from OSS-Fuzz. ClusterFuzzLite brings the same workflow to a project's own CI.
