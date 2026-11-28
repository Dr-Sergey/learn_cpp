# Know the status of C++ safety efforts: Profiles, Safe C++, Carbon, and cppfront

**Category:** Safety and Security  
**Standard:** C++26 and beyond (status as of late 2026)  
**Reference:** <https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p3081r0.pdf>  

---

## Topic Overview

Memory-safety bugs (out-of-bounds access, use-after-free, uninitialized reads, data races) account for a large share of serious security vulnerabilities in C and C++ code. Since 2022, government agencies including the NSA and CISA have recommended moving to memory-safe languages, and CISA asked software makers to publish memory-safety roadmaps for existing C and C++ products. The C++ community's response has gone in several directions at once:

| Effort | What it is | Status (late 2026) |
| --- | --- | --- |
| **Incremental C++26 features** | Erroneous behaviour for uninitialized reads, standard library hardening, contracts | In C++26 |
| **Profiles** (P3081, P3274 and others) | Opt-in, compiler-enforced subsets of C++ ("no raw pointer arithmetic", "bounds-checked access", "type-safe casts") | Not in C++26. Work continues separately from the C++26 standard |
| **Safe C++** (P3390) | A borrow-checked, Rust-like safe subset with a `safe` keyword and a new safe standard library, prototyped in the Circle compiler | Not adopted. The committee chose to prioritize Profiles, and the proposal is no longer actively pursued |
| **Carbon** | Google's experimental successor language with bidirectional C++ interop | Experimental, pre-1.0 |
| **cppfront / Cpp2** | Herb Sutter's experimental alternative C++ syntax that compiles to today's C++, with safer defaults | Experimental |

None of these makes existing C++ code memory-safe. What you can use today are the C++26 features, compiler and library hardening, sanitizers, and coding guidelines.

---

## Self-Assessment

### Q1: What did C++26 actually change for safety?

Three things you can rely on:

- **Erroneous behaviour (P2795).** Reading an uninitialized automatic variable is no longer undefined behaviour. It is *erroneous*: the variable holds an unspecified but fixed value, implementations are encouraged to diagnose it, and the optimizer may not assume it never happens. `[[indeterminate]]` opts a variable back into the old behaviour where that matters for performance.
- **Standard library hardening (P3471).** A *hardened implementation* checks a defined set of library preconditions, such as `operator[]` on `vector`, `span`, `string_view` and `optional::operator*`, and turns violations into contract violations instead of UB. libc++, libstdc++ and the MSVC STL already had such modes (see the hardening topic), and C++26 standardizes the guarantee.
- **Contracts (P2900).** `pre`, `post` and `contract_assert` give a standard way to state and check preconditions, which hardening itself builds on.

Together they remove some of the most common and most exploited classes of UB, with little or no source change, which is why they were adopted when the larger proposals were not.

### Q2: How are Profiles different from Safe C++?

They answer "how do we get safety into C++?" in opposite ways:

| | Profiles | Safe C++ |
| --- | --- | --- |
| Approach | Restrict existing C++: reject unsafe constructs, add run-time checks | Add a new safe dialect with new semantics |
| Lifetime safety | Heuristic static analysis plus run-time checks | Borrow checking, as in Rust: provable for safe code |
| Existing code | Opt in per file or scope, with suppressions | Unchanged, but must be wrapped by safe interfaces |
| New library | Mostly the existing standard library | A new safe standard library (`std2`) |
| Guarantee | Reduces bugs; not a proof of memory safety | Memory safety for code in the safe subset |

The committee's view was that Profiles fit C++'s incremental evolution and could be applied to the enormous existing codebase, while Safe C++ amounted to a new language inside C++. Critics answered that heuristic lifetime analysis cannot give guarantees comparable to Rust's. That debate is still open. In the meantime, Profile-like checks exist in today's tools: the C++ Core Guidelines checkers in clang-tidy and MSVC (`cppcoreguidelines-*`, `/analyze` with the Core Check rules) enforce bounds, type and lifetime rules similar to what Profiles propose.

### Q3: Should a team consider Carbon, cppfront, or Rust for new code?

It depends on what must interoperate with what:

- **Rust** is production-ready and memory-safe, with a large ecosystem. Interop with C++ goes through a C ABI or tools like `cxx` (see the Rust interop topic). Many organizations now write *new* components in Rust and keep existing C++.
- **Carbon** aims at seamless, bidirectional C++ interop (calling C++ templates and classes directly) with a path to memory safety, which would make gradual migration much easier than with Rust. It is still experimental and not intended for production yet.
- **cppfront (Cpp2)** is a way to experiment with safer defaults (bounds checks on by default, guaranteed initialization, no null dereference) while generating ordinary C++ that any compiler builds. It is a research vehicle more than a production language.

For existing C++ code, the most effective steps today are concrete and incremental: enable library hardening in production builds, treat warnings as errors, run ASan and UBSan in CI, adopt `std::span` and `std::string_view` at interfaces instead of pointer-plus-length, annotate lifetimes (`[[clang::lifetimebound]]`), and isolate parsing of untrusted input, ideally in a memory-safe language or a sandboxed process.

---

## Notes

- Standardization status changes quickly. Check the current WG21 papers (wg21.link) before relying on any statement about Profiles in a future standard.
- Memory safety covers spatial (bounds), temporal (lifetimes), initialization, type and thread safety. Most proposals address the first three first.
- Sanitizers and hardening find or stop bugs at run time. Static guarantees need language rules (Rust, the Safe C++ approach) or restricted subsets checked by tools.
- Writing a short "memory-safety roadmap" for your own codebase (what is hardened, what is tested with sanitizers, where untrusted input is parsed) is a practical step regardless of how the language evolves.
