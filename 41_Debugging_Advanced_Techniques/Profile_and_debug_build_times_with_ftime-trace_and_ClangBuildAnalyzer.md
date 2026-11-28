# Profile and debug build times with -ftime-trace and ClangBuildAnalyzer

**Category:** Debugging Advanced Techniques  
**Standard:** C++17  
**Reference:** <https://aras-p.info/blog/2019/01/16/time-trace-timeline-flame-chart-profiler-for-Clang/>  

---

## Topic Overview

Slow builds waste millions of developer hours. If you've ever waited 30 seconds to recompile a single file, or watched a full clean build crawl along for minutes, you probably just accepted it as the cost of C++. You don't have to. Clang's `-ftime-trace` flag generates a detailed flame chart showing exactly where compilation time is being spent - header parsing, template instantiation, code generation, and optimization - so you can fix the actual bottleneck instead of guessing.

### Generating Time Traces

The workflow is straightforward: compile with the extra flag, and Clang writes a `.json` trace file alongside the object file. Then you load that file in Chrome's tracing viewer to see the timeline:

```bash
# Compile with -ftime-trace
clang++ -ftime-trace -std=c++20 -O2 main.cpp -o main

# This creates main.json alongside main.o
# Open in Chrome: chrome://tracing/ -> Load -> main.json
# Or use: https://ui.perfetto.dev/

# Shows:
# - Header parse times (which #includes are expensive)
# - Template instantiation times (which templates are slow)
# - Code generation times
# - Optimization pass times
```

Each bar in the flame chart corresponds to one compilation activity. Wide bars are the expensive ones. You'll often find that a single `#include` - frequently `<iostream>` or a complex Boost header - accounts for a disproportionate share of the time.

### ClangBuildAnalyzer (Aggregate Analysis)

Per-file traces are useful, but a real project has hundreds of translation units. ClangBuildAnalyzer aggregates all of those traces into a single report that ranks the worst offenders across the whole codebase. It tells you which header is the most expensive to parse (summed across every file that includes it) and which template instantiation is costing you the most time overall:

```bash
# Install
git clone https://github.com/ArasP/ClangBuildAnalyzer && cd ClangBuildAnalyzer
cmake -B build && cmake --build build

# Capture all time traces from a full build:
ClangBuildAnalyzer --start build/
cmake --build build/     # Normal build with -ftime-trace
ClangBuildAnalyzer --stop build/ capture.bin

# Analyze:
ClangBuildAnalyzer --analyze capture.bin
```

The report lists the most expensive headers, template instantiations and functions, each summed over every translation unit that paid for them, with the number of files involved. A template that appears with a large total and a large file count is being instantiated independently in many translation units, which is exactly what `extern template` (or moving the code out of the header) fixes.

For a single file, the trace is plain JSON, so a few lines of Python give the same kind of ranking. Header parsing is recorded as begin/end event pairs, and instantiations as complete events with a duration:

```python
"""Summarize a clang -ftime-trace JSON file: slowest headers and template instantiations."""
import collections
import json
import sys

events = json.load(open(sys.argv[1]))["traceEvents"]
totals = collections.defaultdict(collections.Counter)
open_sources = {}                       # header parsing is recorded as begin/end pairs
for e in events:
    name, phase = e.get("name"), e.get("ph")
    if name == "Source" and phase == "b":
        open_sources[e["id"]] = (e["ts"], e["args"]["detail"])
    elif name == "Source" and phase == "e" and e["id"] in open_sources:
        start, header = open_sources.pop(e["id"])
        totals["Source"][header] += (e["ts"] - start) / 1000     # microseconds -> ms
    elif phase == "X" and name in ("InstantiateClass", "InstantiateFunction"):
        totals[name][e["args"]["detail"]] += e["dur"] / 1000

for kind, label in [("Source", "headers (including what they include)"),
                    ("InstantiateFunction", "function template instantiations")]:
    print(f"Top 3 slowest {label}:")
    for name, ms in totals[kind].most_common(3):
        print(f"  {ms:7.1f} ms  {name[-60:]}")
```

Run on one translation unit that includes `<iostream>`, `<map>`, `<regex>`, `<string>` and `<vector>` and calls `std::regex_match` (clang 19 with the MSVC STL, `-std=c++20 -c -ftime-trace`):

```text
Top 3 slowest headers (including what they include):
    935.7 ms  io\2022\Community\VC\Tools\MSVC\14.44.35207\include\iostream
    927.2 ms  dio\2022\Community\VC\Tools\MSVC\14.44.35207\include\istream
    921.9 ms  mmunity\VC\Tools\MSVC\14.44.35207\include\__msvc_ostream.hpp
Top 3 slowest function template instantiations:
     57.2 ms  std::regex_match<char, std::regex_traits<char>>
     53.2 ms  const char *>>, char, std::regex_traits<char>, const char *>
     49.5 ms  har *>::_Match<std::allocator<std::sub_match<const char *>>>
```

The header times are inclusive: `<iostream>` was included first, so its 936 ms contains `<istream>`, `<ostream>` and most of the library's common internals. The whole compile took 1.7 s, of which 1.5 s was the frontend, and one call to `std::regex_match` cost about 50 ms per instantiation. In a large code base, the same `<regex>` instantiations in fifty files are 50 x 50 ms of repeated work, which is the pattern ClangBuildAnalyzer's totals make visible.

### CMake Integration

If you're using CMake, you can turn on `-ftime-trace` for all targets in one place using a generator expression so it only applies when compiling with Clang:

```cmake
# Add -ftime-trace to all targets
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-ftime-trace)
endif()

# Or per-target:
target_compile_options(mylib PRIVATE
    $<$<CXX_COMPILER_ID:Clang>:-ftime-trace>
)
```

This way the traces are generated automatically on every build without needing to remember the flag each time.

### Common Build Time Fixes

Once you know what's slow, here's how the findings typically map to fixes. The table is ordered roughly from most common to least common:

```cpp
Finding:                        Fix:
───────────────────────────────────────────────────────
<iostream> takes 200ms          Use <cstdio> or forward-declare
Heavy template instantiation    Extern template, explicit instantiation
Many includes per TU            Precompiled headers (PCH)
Large header-only libraries     Use compiled version
include-what-you-use violations Run iwyu and remove unnecessary includes
```

The `<iostream>` finding surprises people the first time they see it. Including `<iostream>` drags in a large portion of the standard streams infrastructure. If you only need `printf`, use `<cstdio>` instead. If you only need to format numbers, there are lighter options.

---

## Self-Assessment

### Q1: What does a -ftime-trace flame chart show

The X axis is time (milliseconds). The Y axis shows nested activities. Top-level bars are compilation phases (Frontend, Backend). Nested bars show: header parsing (each `#include`), template instantiation (each unique instantiation), code generation, and optimization passes. Wide bars are bottlenecks. A healthy build has many roughly equal-width bars; a problematic build has one or two dominant bars that dwarf everything else.

### Q2: How to find and fix the slowest header include

The process is to measure first, then act. Many people guess that a particular header is slow when a different one is actually the culprit:

```bash
# 1. Build with -ftime-trace
# 2. Open in chrome://tracing
# 3. Look for the widest "Source" bars under "Frontend"
# 4. That header is the bottleneck

# Fix: forward declaration header, precompiled header, or
# include-what-you-use to remove unnecessary includes
```

The `include-what-you-use` tool is particularly effective because it will find headers your code doesn't actually need - they were included transitively and stuck around.

### Q3: What are extern template declarations for build speed

The idea is to stop every translation unit from independently instantiating the same template. You declare the template `extern` in the header (telling each TU "don't instantiate this yourself - it exists elsewhere"), and provide one explicit instantiation in a single `.cpp` file:

```cpp
// widget.hpp - declare extern template
extern template class std::vector<Widget>;
// Prevents every TU from instantiating vector<Widget>

// widget.cpp - explicit instantiation (only once)
template class std::vector<Widget>;
```

The benefit compounds with project size. If 50 translation units all include `widget.hpp` and used to each instantiate `vector<Widget>`, you've replaced 50 instantiations with exactly one.

---

## Notes

- `-ftime-trace` is Clang-only. GCC has `-ftime-report` (less detailed).
- `include-what-you-use` (iwyu) finds unnecessary includes automatically.
- Precompiled headers can save 30-50% of build time for large projects.
- C++20 modules will eventually replace most header optimization techniques.
