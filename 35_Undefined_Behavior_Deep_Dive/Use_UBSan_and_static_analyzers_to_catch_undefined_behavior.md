# Use UBSan and static analyzers to catch undefined behavior

**Category:** Undefined Behavior Deep Dive  
**Standard:** Not version-specific  
**Reference:** <https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html>  

---

## Topic Overview

No single tool finds all undefined behavior, because UB comes in very different shapes: an arithmetic overflow, an access to freed memory, a race between threads, a type-punning violation. Each tool sees some of them:

- **UndefinedBehaviorSanitizer (UBSan)** adds cheap checks to individual operations at compile time and reports violations when they execute.
- **AddressSanitizer, MemorySanitizer and ThreadSanitizer** track memory state at run time. They are covered in the Tooling and Debugging topics.
- **Static analyzers** reason about paths through the code without running it, so they also cover paths no test executes.
- **Constant evaluation** is a UB detector built into the language. Code evaluated at compile time must not have UB, and the compiler has to diagnose it.

| UB kind | UBSan | ASan | MSan | TSan | Static analysis | Constant evaluation |
| --- | --- | --- | --- | --- | --- | --- |
| Signed overflow | Yes | No | No | No | Partial | Yes |
| Invalid shift | Yes | No | No | No | Yes | Yes |
| Division by zero | Yes | No | No | No | Yes | Yes |
| Misaligned access | Yes | No | No | No | Partial | n/a (no casts) |
| Null dereference | Yes | Yes | No | No | Yes | Yes |
| Out-of-bounds access | Partial | Yes | No | No | Partial | Yes |
| Use after free or scope | No | Yes | No | No | Partial | Yes |
| Uninitialized read | No | No | Yes | No | Partial | Yes |
| Data race | No | No | No | Yes | Partial | n/a |
| Strict aliasing violation | No | No | No | No | Partial | n/a (no casts) |

The practical baseline: build with `-Wall -Wextra`, run the tests with `-fsanitize=address,undefined`, run them again under TSan if the code uses threads, run clang-tidy and the Clang Static Analyzer in CI, and test core logic in `static_assert`s where it can be `constexpr`.

---

## Self-Assessment

### Q1: Catch UB at run time with UBSan

Each function below has one kind of UB. The values come from `argc` so the compiler cannot see them at compile time and fold the operations away:

<!-- compile: norun: undefined behavior on purpose; run it under UBSan -->
```cpp
#include <climits>
#include <cstdio>

int add_one(int x) { return x + 1; }
int shift(int x, int n) { return x << n; }
int divide(int a, int b) { return a / b; }
int read_int(const char* p) { return *reinterpret_cast<const int*>(p); }
int element(const int (&arr)[4], int i) { return arr[i]; }

int main(int argc, char**) {
    int big = INT_MAX - 1 + argc;            // INT_MAX, but not a constant
    char buf[16] = {};
    int arr[4] = {1, 2, 3, 4};
    std::printf("%d\n", add_one(big));        // signed overflow
    std::printf("%d\n", shift(1, 31 + argc)); // shift exponent too large
    std::printf("%d\n", element(arr, 3 + argc)); // index out of bounds
    std::printf("%d\n", read_int(buf + argc)); // misaligned load
    std::printf("%d\n", divide(argc, argc - 1)); // division by zero
}
```

Built with `g++ -g -fsanitize=undefined` and run without arguments, UBSan reports every violation with its source location and the values involved (the hex dump after the misaligned load is removed here):

```text
ub.cpp:4:33: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
ub.cpp:5:36: runtime error: shift exponent 32 is too large for 32-bit type 'int'
ub.cpp:8:55: runtime error: index 4 out of bounds for type 'int [4]'
ub.cpp:7:69: runtime error: load of misaligned address 0x7fff40ba0d31 for type 'const int', which requires 4 byte alignment
ub.cpp:6:37: runtime error: division by zero
```

By default UBSan *recovers*: it prints the report and lets the operation proceed. That is why all five reports appear, and also why the run then dies of a floating-point exception: on x86 the integer division by zero still traps after it was reported. The `printf` output never appears, because it was still in the stdout buffer when the process was killed. In tests, compile with `-fno-sanitize-recover=all`. The first report then ends the process with a non-zero exit status, so the test fails and the log shows exactly one report.

`-fsanitize=undefined` is a group of checks (`signed-integer-overflow`, `shift`, `integer-divide-by-zero`, `bounds`, `alignment`, `null`, `vptr`, `return` and others). Some useful checks are not in the group and must be named explicitly:

| Check | Compiler | What it adds |
| --- | --- | --- |
| `-fsanitize=float-divide-by-zero` | GCC, Clang | floating-point division by zero (defined in IEEE 754, but often a bug) |
| `-fsanitize=local-bounds` | Clang | out-of-bounds access on local arrays when the bound is known |
| `-fsanitize=implicit-conversion` | Clang | implicit conversions that change a value (not UB, but a frequent bug) |
| `-fsanitize=unsigned-integer-overflow` | Clang | unsigned wraparound (well-defined, so expect reports from hash functions) |

UBSan's checks are cheap enough that some projects keep a subset enabled in production with `-fsanitize-trap=undefined` (Clang) or `-fsanitize-undefined-trap-on-error` (GCC). Instead of printing a report, a failed check executes a trap instruction, and no sanitizer runtime is linked.

### Q2: Find UB without running the code

Sanitizers only check paths that execute. Static analysis reasons about all paths, including error paths no test reaches. The Clang Static Analyzer follows each path through a function, tracking what is known about every value:

<!-- compile: norun: dereferences null on some paths on purpose -->
```cpp
#include <cstdio>

struct Config { int retries; };

int retries(const Config* c, bool verbose) {
    if (!c && verbose)
        std::puts("no config");
    return c->retries;          // still null when !c && !verbose
}

int pick(bool fast) {
    int limit;
    if (fast)
        limit = 10;
    return limit;               // garbage when !fast
}

int main(int argc, char**) {
    Config cfg{3};
    return retries(argc > 1 ? &cfg : nullptr, argc > 2) + pick(argc > 3);
}
```

`clang++ --analyze analyze.cpp` (Clang 19) reports both bugs, even though no test has run:

```text
analyze.cpp:8:12: warning: Access to field 'retries' results in a dereference of a null pointer (loaded from variable 'c') [core.NullDereference]
    8 |     return c->retries;          // still null when !c && !verbose
      |            ^~~~~~~~~~
analyze.cpp:15:5: warning: Undefined or garbage value returned to caller [core.uninitialized.UndefReturn]
   15 |     return limit;               // garbage when !fast
      |     ^~~~~~~~~~~~
2 warnings generated.
```

The check `if (!c && verbose)` tells the analyzer that `c` can be null, and it then finds the path where `c` is null and `verbose` is false. Analyzers also apply heuristics to keep reports believable. For example, when the null pointer comes from the return value of another function that the analyzer inlined, it does not report the dereference by default, because such paths are often infeasible in practice. So a clean analyzer run is evidence, not proof.

Use the analyzers in layers:

- **Compiler warnings** cost nothing: `-Wall -Wextra` enables `-Wuninitialized`, `-Wshift-count-overflow`, `-Wreturn-type` and more. GCC's `-Wnull-dereference` and `-Warray-bounds` work only when optimizing.
- **clang-tidy** runs the Static Analyzer's checks as `clang-analyzer-*`, plus pattern checks such as `bugprone-use-after-move`, `bugprone-undefined-memory-manipulation`, `bugprone-signed-char-misuse` and `cert-err34-c` (unchecked `atoi`).
- **Deeper commercial and open-source analyzers** (PVS-Studio, Coverity, CodeQL) find more cross-function and cross-file bugs, at the cost of longer runs and some false positives.

### Q3: Use constant evaluation as a UB detector, and know what no tool catches

An expression that would have core-language undefined behavior is not a constant expression, so the compiler must reject it when it has to evaluate it at compile time. Every `static_assert` over a `constexpr` function is therefore a UB check that runs on every build:

<!-- compile: skip: fails to compile on purpose, showing UB diagnosed during constant evaluation -->
```cpp
#include <climits>

constexpr int add_one(int x) { return x + 1; }

constexpr int sum(const int* p, int n) {
    int s = 0;
    for (int i = 0; i <= n; ++i)   // BUG: reads one past the end
        s += p[i];
    return s;
}

constexpr int arr[3] = {1, 2, 3};

static_assert(add_one(41) == 42);
static_assert(add_one(INT_MAX) > 0);
static_assert(sum(arr, 3) == 6);

int main() {}
```

Clang 19 rejects both faulty assertions and explains why:

```text
constexpr_ub.cpp:15:15: error: static assertion expression is not an integral constant expression
   15 | static_assert(add_one(INT_MAX) > 0);
      |               ^~~~~~~~~~~~~~~~~~~~
constexpr_ub.cpp:3:41: note: value 2147483648 is outside the range of representable values of type 'int'
    3 | constexpr int add_one(int x) { return x + 1; }
      |                                         ^
constexpr_ub.cpp:16:15: error: static assertion expression is not an integral constant expression
   16 | static_assert(sum(arr, 3) == 6);
      |               ^~~~~~~~~~~~~~~~
constexpr_ub.cpp:8:14: note: read of dereferenced one-past-the-end pointer is not allowed in a constant expression
    8 |         s += p[i];
      |              ^
```

This works for the core language: overflow, out-of-bounds access, null dereference, reading an uninitialized or dead object, invalid shifts. Violations of *library* preconditions, such as `vector::operator[]` out of range, do not have to be diagnosed, although a hardened standard library often catches them in constant evaluation too.

Some UB is caught by none of the common tools, so it still needs review and coding discipline:

- **Strict aliasing violations**, such as reading a `float` through an `int*`. Use `std::bit_cast` or `std::memcpy` instead.
- **ODR violations** between translation units. GCC's `-Wodr` with LTO and ASan's global ODR check catch only some of them.
- **Infinite loops without side effects** (still UB in C++26, except trivially empty loops like `while (true) {}`).
- **UB on paths that never execute** in tests and that analyzers miss. This is why fuzzing complements the sanitizers.

---

## Notes

- `-fsanitize=address,undefined -fno-sanitize-recover=all` is the default debugging build for tests. UBSan combines with every other sanitizer.
- UBSan reports come from checks inserted at compile time, so UB the optimizer has already removed cannot be reported. Run sanitizer builds at `-O0` or `-O1`.
- MSVC does not implement UBSan. Use Clang (also as `clang-cl`) or GCC to get it.
- `-fsanitize-trap=undefined` (Clang) or `-fsanitize-undefined-trap-on-error` (GCC) gives a runtime-free hardening mode that traps on the first violation.
- Constant evaluation catches UB only in code that runs at compile time. Making core algorithms `constexpr` and testing them with `static_assert` buys that check for free.
- A clean analyzer run is not proof of absence: analyzers suppress some paths on purpose to avoid false positives.
