# Prove properties with CBMC bounded model checking

**Category:** Testing and Verification  
**Standard:** Not version-specific (CBMC 5.x/6.x; best support for C and a C-like subset of C++)  
**Reference:** <https://www.cprover.org/cbmc/>  

---

## Topic Overview

Tests check the inputs you thought of. Fuzzers check many inputs, chosen randomly or by coverage. A *bounded model checker* checks **all** inputs: it translates the program into a logical formula and asks a SAT/SMT solver whether any input can violate an assertion. If one can, it produces a concrete counterexample. If none can, the property is *proven*, up to the bound on loop iterations.

CBMC (the C Bounded Model Checker) is the most widely used tool of this kind. It is used to verify parts of the AWS C Common library, Linux kernel components and embedded firmware. It checks properties you assert, plus built-in checks you can enable:

| Option | Checks for |
| --- | --- |
| `--bounds-check` | Out-of-bounds array accesses |
| `--pointer-check` | Null and invalid pointer dereferences |
| `--signed-overflow-check`, `--unsigned-overflow-check` | Arithmetic overflow |
| `--div-by-zero-check` | Division by zero |
| `--memory-leak-check` | Unfreed heap memory |
| `--unwind N --unwinding-assertions` | Loops are unrolled N times, and CBMC reports whether N was enough |

The key tools in the code are *nondeterministic* values, which stand for "any value", and assumptions that restrict them:

```c
int x = nondet_int();          // declared but never defined: CBMC treats the result as any int
__CPROVER_assume(x >= 0);      // only consider executions where this holds
assert(f(x) > 0);              // proven for every remaining x, or a counterexample is reported
```

The *bound* is what keeps the problem tractable: loops and recursion are unrolled a fixed number of times. Properties are proven for inputs whose processing fits within the bound, which is why verified functions are usually small units with bounded input sizes.

---

## Self-Assessment

### Q1: Find the overflow in a midpoint calculation

The classic binary-search bug `(lo + hi) / 2` overflows for large indices. A test with small arrays never finds it. CBMC finds it in seconds:

<!-- compile: needs CBMC (nondet_int and __CPROVER_assume are provided by the tool) -->
```cpp
// midpoint.c, run with: cbmc midpoint.c --signed-overflow-check
#include <assert.h>

int nondet_int(void);

int midpoint_buggy(int lo, int hi) { return (lo + hi) / 2; }
int midpoint_fixed(int lo, int hi) { return lo + (hi - lo) / 2; }

int main(void) {
    int lo = nondet_int(), hi = nondet_int();
    __CPROVER_assume(0 <= lo && lo <= hi);        // valid index range, any size

    int m = midpoint_fixed(lo, hi);
    assert(lo <= m && m <= hi);                    // proven for every lo, hi

    int b = midpoint_buggy(lo, hi);                // CBMC reports: arithmetic overflow on signed +
    (void)b;
    return 0;
}
```

```text
** Results:
[midpoint_buggy.overflow.1] line 6 arithmetic overflow on signed + in lo + hi: FAILURE
[main.assertion.1] line 14 assertion lo <= m && m <= hi: SUCCESS

Trace for midpoint_buggy.overflow.1:
  lo=1073741824, hi=1073741824 ...
```

(Output abbreviated. The counterexample values come from the solver and can differ between runs.) The `SUCCESS` line is a proof, not a passed test: no pair of non-negative `int`s with `lo <= hi` breaks the fixed version.

### Q2: Write a proof harness for a function with a buffer

Real harnesses follow a pattern: create inputs of nondeterministic size (bounded), constrain them to valid states, call the function, and assert the postconditions:

<!-- compile: needs CBMC -->
```cpp
// harness.c: cbmc harness.c --bounds-check --pointer-check --unwind 9 --unwinding-assertions
#include <assert.h>
#include <stddef.h>

size_t nondet_size_t(void);
char nondet_char(void);

// Function under verification: copy at most cap-1 characters and terminate.
size_t safe_copy(char* dst, size_t cap, const char* src, size_t src_len) {
    if (cap == 0) return 0;
    size_t n = src_len < cap - 1 ? src_len : cap - 1;
    for (size_t i = 0; i < n; ++i) dst[i] = src[i];
    dst[n] = '\0';
    return n;
}

int main(void) {
    size_t cap = nondet_size_t(), len = nondet_size_t();
    __CPROVER_assume(cap <= 8 && len <= 8);       // the bound: buffers up to 8 bytes
    char src[8], dst[8];
    for (size_t i = 0; i < len; ++i) src[i] = nondet_char();

    size_t n = safe_copy(dst, cap, src, len);
    assert(n <= len);
    if (cap > 0) {
        assert(n < cap);
        assert(dst[n] == '\0');
    }
    return 0;
}
```

CBMC explores every combination of `cap`, `len` and contents within the bound, checking every array access. `--unwinding-assertions` confirms that 9 unrollings cover every loop, so the result is not silently incomplete. A bound of 8 sounds small, but most off-by-one and boundary bugs appear with buffers of 0, 1 or 2 bytes.

### Q3: How does model checking fit with tests, fuzzing and static analysis?

| Technique | Inputs covered | Finds | Cost |
| --- | --- | --- | --- |
| Unit tests | The ones you wrote | Wrong results for known cases | Low |
| Property-based testing | Random samples | Violations of general properties | Low |
| Fuzzing | Huge numbers, guided by coverage | Crashes, sanitizer errors | Medium, runs continuously |
| Static analyzers | All paths, approximately | Common bug patterns, some false positives | Low |
| Bounded model checking | *All* inputs within a bound | Any assertion violation, with a counterexample, or a proof | High per function: harness writing and solver time |

Use model checking for small, critical pieces of code where "probably correct" is not enough: parsers of untrusted input, arithmetic in safety-critical systems, lock-free algorithms (with tools that model concurrency), and the core data structures of a security library. CBMC's C++ support covers a C-like subset with classes and simple templates. For heavier C++, ESBMC has broader language support, and the Kani verifier applies the same technique to Rust.

---

## Notes

- Start with small bounds and increase them. Solver time grows quickly with loop bounds and array sizes.
- Every `__CPROVER_assume` narrows what is proven. An overly strong assumption can make a proof vacuous, so review harness assumptions as carefully as the code.
- CBMC also generates test cases from counterexamples (`--cover` and `--show-test-suite` options), which turns found bugs into regression tests.
- AWS publishes many CBMC proof harnesses for its C libraries, which are good examples of the harness style for real code.
