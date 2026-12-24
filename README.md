<div align="center">
  <img src="data/cpp.png" alt="Modern C++ Learning Guide" width="100%"/>
</div>

# Modern C++ Learning Guide

> A structured, deep-dive reference for developers who want to move beyond surface-level C++ and truly understand the language — from raw memory semantics and template metaprogramming to C++26 reflection, coroutines, and GPU computing.

This guide covers **1068 topics** across **49 categories**, spanning every major revision from C++11 through C++26. Each topic is a standalone Markdown file built around a single focused question, giving you the clarity of a textbook with the precision of a reference manual.

Whether you are preparing for a senior engineering interview, auditing your own knowledge gaps, porting a legacy codebase to modern idioms, or simply curious how the standard library works under the hood — this repository provides a direct path through everything that matters.

### What each topic file contains

- **Full explanation** — the _why_ behind the feature, not just the _what_
- **Worked code examples** — realistic snippets with commentary, checked against a real compiler
- **Self-assessment questions** — exactly three per topic, each with a detailed answer and further examples
- **Notes** — the takeaways worth remembering once you have read the rest

### How to use this guide

Start anywhere. Jump to a category that matches your current project or study goal, open any topic file, and read straight through. The files are intentionally self-contained — no numbered sequence to follow, no prerequisites to satisfy first. Use the table below as a map, not a syllabus.

Looking for one specific thing? [**INDEX.md**](INDEX.md) lists every topic on a single page — search it with find-in-page.

Met an unfamiliar term? [**GLOSSARY.md**](GLOSSARY.md) defines more than 160 of them in a few sentences each, and links each one to the topic that explains it.

Want to see what a revision of the standard added? [**BY_STANDARD.md**](BY_STANDARD.md) lists the topics under each C++ revision they rely on, from C++26 back to C++98.

Prefer a guided route? [**READING_PATHS.md**](READING_PATHS.md) offers curated sequences for readers who have finished a first C++ course, interview preparation, programmers coming from C, Rust, Java or C#, performance engineering, concurrency, embedded development, library authors, modernizing a legacy codebase, and a tour of C++26.

Every self-contained code example compiles with Clang in C++23 mode, and each one with a `main` is
also built and run, with its output checked against the output the text claims. Where a snippet is
not meant to build on its own — a fragment, a deliberate error, or a feature no shipping compiler
has yet — the line above it carries an HTML comment saying so, visible only in the raw Markdown:

```markdown
<!-- compile: fragment: not a standalone translation unit -->
<!-- compile: norun: deadlocks on purpose -->
<!-- compile: flags -mavx2 -mfma -->
```

`norun` marks a program that is correct C++ but should not be executed casually (it crashes, deadlocks
or calls `std::terminate` to demonstrate something). `flags` lists the compiler options the example
needs, such as a SIMD target. Printed output that depends on your platform, timing or standard library
is labelled "typical" in the text.

## Categories

| # | Category | Topics |
| --- | --- | --- |
| 01 | [Core Language Fundamentals](01_Core_Language_Fundamentals/README.md) | 65 |
| 02 | [Type System & Deduction](02_Type_System_and_Deduction/README.md) | 30 |
| 03 | [Memory & Ownership](03_Memory_and_Ownership/README.md) | 34 |
| 04 | [Move Semantics & Value Categories](04_Move_Semantics_and_Value_Categories/README.md) | 20 |
| 05 | [Templates & Generic Programming](05_Templates_and_Generic_Programming/README.md) | 36 |
| 06 | [Compile-Time Programming](06_Compile_Time_Programming/README.md) | 26 |
| 07 | [Standard Library — Containers](07_Standard_Library_Containers/README.md) | 28 |
| 08 | [Standard Library - Algorithms](08_Standard_Library_Algorithms/README.md) | 33 |
| 09 | [Standard Library — Utilities](09_Standard_Library_Utilities/README.md) | 37 |
| 10 | [Concurrency & Parallelism](10_Concurrency_and_Parallelism/README.md) | 47 |
| 11 | [Error Handling](11_Error_Handling/README.md) | 22 |
| 12 | [Modern OOP Patterns](12_Modern_OOP_Patterns/README.md) | 25 |
| 13 | [Lambda & Functional](13_Lambda_and_Functional/README.md) | 21 |
| 14 | [Ranges (C++20)](14_Ranges_Cpp20/README.md) | 23 |
| 15 | [Modules & Build (C++20)](15_Modules_and_Build_Cpp20/README.md) | 12 |
| 16 | [Coroutines (C++20)](16_Coroutines_Cpp20/README.md) | 20 |
| 17 | [Best Practices & Idioms](17_Best_Practices_and_Idioms/README.md) | 47 |
| 18 | [Tooling & Debugging](18_Tooling_and_Debugging/README.md) | 32 |
| 19 | [std::execution & Senders/Receivers](19_Std_Execution_and_Senders_Receivers/README.md) | 19 |
| 20 | [Reflection (C++26)](20_Reflection_Cpp26/README.md) | 16 |
| 21 | [Performance & CPU Architecture](21_Performance_and_CPU_Architecture/README.md) | 25 |
| 22 | [Networking & I/O](22_Networking_and_IO/README.md) | 18 |
| 23 | [Safety & Security](23_Safety_and_Security/README.md) | 20 |
| 24 | [Build Systems & CI](24_Build_Systems_and_CI/README.md) | 17 |
| 25 | [Design Patterns - Modern Takes](25_Design_Patterns_Modern_Takes/README.md) | 13 |
| 26 | [Standard Library — New in C++23/26](26_Standard_Library_New_Cpp23_26/README.md) | 15 |
| 27 | [Testing & Verification](27_Testing_and_Verification/README.md) | 28 |
| 28 | [Interoperability](28_Interoperability/README.md) | 26 |
| 29 | [OOP Design](29_OOP_Design/README.md) | 24 |
| 30 | [Testing Embedded Systems](30_Testing_Embedded_Systems/README.md) | 10 |
| 31 | [Project Architecture](31_Project_Architecture/README.md) | 41 |
| 32 | [AI-Assisted C++ Development](32_AI_Assisted_Development/README.md) | 20 |
| 33 | [Embedded & Constrained Systems](33_Embedded_and_Constrained_Systems/README.md) | 17 |
| 34 | [ABI & Binary Compatibility](34_ABI_and_Binary_Compatibility/README.md) | 12 |
| 35 | [Undefined Behavior Deep Dive](35_Undefined_Behavior_Deep_Dive/README.md) | 13 |
| 36 | [Cross-Platform Development](36_Cross_Platform_Development/README.md) | 16 |
| 37 | [GPU & Heterogeneous Computing](37_GPU_and_Heterogeneous_Computing/README.md) | 14 |
| 38 | [Low Latency & Real-Time C++](38_Low_Latency_and_Real_Time/README.md) | 16 |
| 39 | [Serialization & Data Formats](39_Serialization_and_Data_Formats/README.md) | 14 |
| 40 | [API & Library Design](40_API_and_Library_Design/README.md) | 12 |
| 41 | [Advanced Debugging Techniques](41_Debugging_Advanced_Techniques/README.md) | 12 |
| 42 | [Functional Programming Patterns in C++](42_Functional_Programming_Patterns/README.md) | 10 |
| 43 | [Numerics & Floating Point](43_Numerics_and_Floating_Point/README.md) | 9 |
| 44 | [Text, Strings & Unicode](44_Text_Strings_and_Unicode/README.md) | 7 |
| 45 | [Compilation Model & Linking](45_Compilation_Model_and_Linking/README.md) | 9 |
| 46 | [Build It Yourself](46_Build_It_Yourself/README.md) | 15 |
| 47 | [Projects](47_Projects/README.md) | 15 |
| 48 | [Modernizing Legacy Code](48_Modernizing_Legacy_Code/README.md) | 15 |
| 49 | [Algorithms and Data Structures](49_Algorithms_and_Data_Structures/README.md) | 12 |

**Total: 1068 topics**

## License

Copyright (c) 2026 Drushchits Sergey.

This guide is licensed under [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/) (Creative Commons Attribution-NonCommercial 4.0). You may use, copy, share and adapt it for free, as long as you credit **Drushchits Sergey**, link to the license and indicate any changes. Commercial use, including selling it or any part of it, is not permitted. See [LICENSE](LICENSE) for the full terms.
