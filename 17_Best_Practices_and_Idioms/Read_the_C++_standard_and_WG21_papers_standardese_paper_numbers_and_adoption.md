# Read the C++ standard and WG21 papers: standardese, paper numbers, and adoption

**Category:** Best Practices and Idioms  
**Standard:** Not version-specific  
**Reference:** <https://isocpp.org/std/the-standard>  

---

## Topic Overview

Much of this guide cites the standard by section names like `[basic.life]` and proposals by numbers like P2996R13. Being able to follow those references, and to read the text behind them, settles arguments that blog posts and compiler behavior cannot.

**The standard** is ISO/IEC 14882. Each edition is named by its year of publication: C++23 is ISO/IEC 14882:2024. The ISO document costs money, but the committee's working drafts are free and differ from the published text only editorially:

| Resource | What it is |
| --- | --- |
| [eel.is/c++draft](https://eel.is/c++draft/) | the current working draft, hyperlinked, with a page per stable name |
| [timsong-cpp.github.io/cppwp](https://timsong-cpp.github.io/cppwp/) | the drafts closest to each published standard, for example `n4659` (C++17) and `n4861` (C++20) |
| [github.com/cplusplus/draft](https://github.com/cplusplus/draft) | the LaTeX source of the draft, with its history |
| [cppreference.com](https://en.cppreference.com) | not the standard, but a careful summary that links to the wording |

**Stable names** such as `[dcl.init.aggr]` or `[expr.const]` identify a clause across editions, while section numbers change. Cite stable names.

**Papers** are the committee's documents:

| Prefix | Meaning | Example |
| --- | --- | --- |
| `N` | official numbered documents: working drafts, minutes, agendas | N4861 (the C++20 working draft) |
| `P` + `R` | proposals, with revision numbers | P2996R13 (revision 13 of the reflection proposal) |
| `D` | a draft revision of a P paper, not yet published | D2996R14 |

`https://wg21.link/P2996` redirects to the latest revision of a paper, and `https://wg21.link/P2996R13` to a specific one. Core and library issues work the same way: `wg21.link/cwg2518`, `wg21.link/lwg3170`.

---

## Self-Assessment

### Q1: What do the key terms of standardese mean?

| Term | Meaning for your code |
| --- | --- |
| *ill-formed* | the compiler must diagnose it (an error or at least a warning) |
| *ill-formed, no diagnostic required* (IFNDR) | the program is invalid, but the compiler need not notice. Typical for ODR violations across translation units. Anything may happen |
| *undefined behavior* | no requirements at all on what the program does, also before the point where it occurs |
| *erroneous behavior* (C++26) | wrong, but with a defined result (for example, reading an uninitialized local). Implementations are encouraged to diagnose it |
| *unspecified* | one of several allowed behaviors, not documented. Example: the order of evaluation of function arguments |
| *implementation-defined* | the implementation chooses and must document the choice. Example: `sizeof(long)` |
| *conditionally-supported* | an implementation may refuse it, with a diagnostic |
| *shall*, *shall not* | a requirement on the program, or on the implementation |
| *Recommended practice* | advice to implementations, not a requirement |

The library clauses describe every function with the same headings ([structure.specifications]). Knowing them tells you what happens when you break a rule:

| Heading | Violated means |
| --- | --- |
| *Constraints:* | the overload does not take part in overload resolution, so you get "no matching function" and concept diagnostics |
| *Mandates:* | the program is ill-formed, typically a `static_assert` fires |
| *Preconditions:* | undefined behavior at run time, unless the precondition is also *hardened* (C++26), in which case a hardened implementation checks it |
| *Effects:*, *Returns:*, *Postconditions:* | what a correct call does and guarantees |
| *Throws:*, *Complexity:*, *Remarks:* | exceptions, cost, and anything else |

For example, `std::ranges::sort` on a `std::list` is a *Constraints* failure (a list is not a `random_access_range`), so it is a compile error. `std::get<int>` on a `std::variant<int, int>` violates a *Mandates* element, so it is ill-formed. `std::clamp(v, lo, hi)` with `lo > hi` violates a *Preconditions* element, so it is undefined behavior at run time. The heading tells you which of the three you are dealing with.

### Q2: How does a feature get from a proposal into the standard?

A proposal travels through the committee (ISO/IEC JTC1/SC22/WG21) in stages:

1. **A study group** (SG1 concurrency, SG7 compile-time programming and reflection, SG14 low latency, SG15 tooling, SG21 contracts, SG23 safety and security, and others) explores the problem and the design.
2. **An evolution group** decides whether the design should go in: EWG for the language, LEWG for the library.
3. **A wording group** turns it into exact standard text: CWG for the core language, LWG for the library.
4. **The plenary** votes it into the working draft at one of the three meetings a year.

A new standard ships every three years. After a *feature freeze* and a comment period by national bodies, the draft is sent to ISO. Some features first ship in a *Technical Specification* (TS), an experimental vehicle that may or may not be merged later. Concepts went through a TS into C++20. The Networking TS was never merged, and parts of Concurrency TS 2, such as `synchronized_value`, remain outside the standard.

Large features take many revisions. The reflection proposal P2996 went through more than a dozen revisions before C++26 adopted it in 2025. The revision history and the "Changes since" sections of a paper explain why the final design looks the way it does, often answering exactly the questions a reader has.

To follow a feature, read the latest revision of its paper, check its status in the committee's GitHub issue tracker (`wg21.link/P2996/github`), and see what compilers implement on cppreference's "compiler support" pages.

### Q3: How do you check which standard and features a compiler actually provides?

`__cplusplus` identifies the language mode, and the *feature-test macros* in `<version>` identify individual features. Feature-test macros are the reliable choice, because compilers implement a standard gradually:

```cpp
#include <cstdio>
#include <version>

int main() {
    std::printf("__cplusplus = %ldL\n", static_cast<long>(__cplusplus));
#ifdef __cpp_concepts
    std::printf("__cpp_concepts = %ldL\n", static_cast<long>(__cpp_concepts));
#endif
#ifdef __cpp_lib_expected
    std::printf("__cpp_lib_expected = %ldL\n", static_cast<long>(__cpp_lib_expected));
#else
    std::printf("__cpp_lib_expected not defined\n");
#endif
}
```

What this printed with three compilers:

| Compiler and mode | `__cplusplus` | `__cpp_concepts` | `__cpp_lib_expected` |
| --- | --- | --- | --- |
| Clang 19 (MSVC library), `-std=c++20` | `202002L` | `202002L` | not defined |
| Clang 19 (MSVC library), `-std=c++23` | `202302L` | `202002L` | `202211L` |
| Clang 19 (MSVC library), `-std=c++2c` | `202400L` | `202002L` | `202211L` |
| g++ 11, `-std=c++2b` | `202100L` | `201907L` | not defined |
| MSVC 19.44, `/std:c++latest` | `199711L` | `202002L` | `202211L` |
| MSVC 19.44, `/std:c++latest /Zc:__cplusplus` | `202400L` | `202002L` | `202211L` |

Three lessons from that table:

- **MSVC reports `199711L` unless you pass `/Zc:__cplusplus`**, a compatibility default kept for old code. A check like `#if __cplusplus >= 201703L` silently takes the "old compiler" branch on MSVC without that switch.
- **Draft modes report placeholder values** (`202100L` from g++ 11 for C++2b, `202400L` for C++2c). Compare with `>` against the previous standard's value, not `==` against a future one.
- **A language mode does not imply the library feature.** `std::expected` is C++23, and g++ 11's libstdc++ does not provide it even in C++2b mode. Test `__cpp_lib_expected`, not `__cplusplus`.

The macro values are dates of the papers that defined the features (`202211L` is November 2022). A larger value means a newer, usually more complete, version of the feature.

---

## Notes

- Cite clauses by stable name (`[expr.const]`), not by number. Numbers change between editions.
- `wg21.link/Pnnnn` always reaches the latest revision of a paper. Read the "Changes" and "Motivation" sections first.
- In library wording, *Constraints* means a compile error through overload resolution, *Mandates* means a compile error through `static_assert`, and *Preconditions* means undefined behavior at run time.
- Use `<version>` feature-test macros rather than `__cplusplus` to detect features, and set `/Zc:__cplusplus` for MSVC builds.
- cppreference is the practical day-to-day reference. Go to the draft when cppreference's summary leaves a question open.
