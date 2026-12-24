# Use C++26 contracts: pre, post, and contract_assert

**Category:** Error Handling  
**Standard:** C++26  
**Reference:** <https://en.cppreference.com/w/cpp/language/contracts>  

---

## Topic Overview

C++26 adds contracts to the language (P2900). A contract assertion states a condition that correct code must satisfy. There are three kinds:

| Syntax | Where it goes | Who must make it true |
| --- | --- | --- |
| `pre(expr)` | After the function declarator | The caller, before the call |
| `post(r: expr)` | After the function declarator | The function, when it returns |
| `contract_assert(expr);` | A statement inside a body | The code before that point |

```cpp
int isqrt(const int x)
    pre(x >= 0)                 // precondition
    post(r: r >= 0)             // postcondition: r names the return value
    post(r: r * r <= x)         // several assertions of each kind are allowed
{
    int r = 0;
    while ((r + 1) * (r + 1) <= x) ++r;
    contract_assert(r * r <= x);  // assertion inside the body
    return r;
}
```

Because `pre` and `post` sit on the declaration, they are part of the interface. A caller reading the header sees exactly what it must guarantee and what it gets back. Tools can read them too.

Three rules trip people up at first:

- **Parameters used in `post` must be `const`.** A postcondition is checked after the body ran. If the body could modify a by-value parameter, the postcondition would test the new value rather than the one the caller passed. So any non-reference parameter that a postcondition mentions must be declared `const` (that is why `x` above is `const int`).
- **No contracts on virtual functions in C++26.** `pre` and `post` on a virtual function are ill-formed. Put the contract on a non-virtual public function that calls a private virtual one (the NVI pattern, shown in Q3). C++29 lifts this restriction.
- **Contracts are not assumptions.** An ignored contract tells the optimizer nothing. This is deliberate: unlike `[[assume(expr)]]`, a contract can never introduce undefined behaviour just because it was switched off.

### Evaluation semantics

Each time a contract assertion is reached, it is evaluated with one of four *semantics*. Which one applies is implementation-defined. In practice compilers expose it as a build option, so you can ship the same source with checks on or off:

| Semantic | Checks the condition? | On violation |
| --- | --- | --- |
| `ignore` | No | Nothing happens |
| `observe` | Yes | Calls the violation handler, then **continues** |
| `enforce` | Yes | Calls the violation handler, then **terminates** |
| `quick_enforce` | Yes | **Terminates immediately**, without calling the handler |

`quick_enforce` exists for hardened production builds. It gives you the safety of `enforce` with the smallest possible code at each check.

The predicate may be evaluated more than once, or (under `ignore`) not at all, so it should not have side effects your program depends on.

### Checks that no build option can switch off

The build picks the semantic, not the source code. For a few conditions that is the wrong place to decide: if continuing after a violation would corrupt data or open a security hole, the check must stay on in every build. In November 2026 the committee added a label for such checks to C++26 (P4451):

<!-- compile: needs C++26 contracts with the `enforced` label (GCC 17, in development) -->
```cpp
#include <contracts>                  // declares the label; `import std;` works too
#include <cstddef>
#include <span>

namespace controls = std::contracts::controls;

void erase_bytes(std::span<std::byte> memory, std::size_t first, std::size_t last)
    pre<controls::enforced>(first <= last && last <= memory.size())   // always checked
    pre(!memory.empty());                                             // follows the build option
```

The label works on `pre`, `post` and `contract_assert`. A labelled assertion is always evaluated with `enforce` or `quick_enforce`, even if the build ignores or observes all others.

- **The label has to be found by ordinary name lookup.** Include `<contracts>`, then write `std::contracts::controls::enforced` in full, through a namespace alias as above, or as plain `enforced` after a using-directive.
- **"Enforced" means that control never continues past the check.** A violation handler can still leave it by throwing an exception.
- **The check may run twice.** By default, GCC checks preconditions inside the function. The option `-fcontracts-client-check=pre` adds a check at the call. An enforced condition is then evaluated in both places, so keep it cheap.
- **It is for bugs, not for bad input.** A violated contract says that the program is wrong. If a condition can fail in a correct program, test it with `if` and report an error.

---

## Self-Assessment

### Q1: Annotate functions with preconditions and postconditions

Write `pre`/`post` for a square root and for a binary search. Note the `const` on every by-value parameter that a postcondition reads:

<!-- compile: needs C++26 contracts (GCC 16 implements them) -->
```cpp
#include <cmath>
#include <iostream>
#include <span>

double safe_sqrt(const double x)
    pre(x >= 0.0)                          // caller's job
    post(r: r >= 0.0)                      // function's promise
    post(r: std::abs(r * r - x) < 1e-9 * (x + 1))
{
    return std::sqrt(x);
}

// Returns the index of target, or -1 if it is not present.
int find_sorted(const std::span<const int> data, const int target)
    pre(!data.empty())
    post(r: r == -1 || (r >= 0 && r < static_cast<int>(data.size())))
    post(r: r == -1 || data[r] == target)
{
    int lo = 0, hi = static_cast<int>(data.size()) - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        contract_assert(mid >= lo && mid <= hi);
        if (data[mid] == target) return mid;
        if (data[mid] < target) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

int main() {
    const int values[] = {1, 3, 5, 7, 9};
    std::cout << safe_sqrt(2.0) << '\n';
    std::cout << find_sorted(values, 7) << '\n';
    std::cout << find_sorted(values, 4) << '\n';
}
// Output:
// 1.41421
// 3
// -1
```

"The data is sorted" is a real precondition of `find_sorted`, but checking it costs O(n) and would turn an O(log n) function into an O(n) one. Leave such conditions as comments, or check them only in a debug-only `contract_assert`.

### Q2: Choose evaluation semantics and handle violations

The four semantics give you a path from development to production without ever deleting the annotations:

```text
Phase 1  observe   in staging/production: violations are logged, nothing crashes.
                   Fix the callers the logs reveal.
Phase 2  enforce   in CI and testing: any violation fails the run.
Phase 3  ship with enforce or quick_enforce where safety matters,
         or ignore where every cycle counts and the code is well tested.
```

A violation calls the *contract-violation handler*. The default one prints a diagnostic. You can replace it by defining `::handle_contract_violation` (whether it is replaceable is implementation-defined, but the major implementations allow it). It receives a `std::contracts::contract_violation` describing the failure:

<!-- compile: needs C++26 contracts (GCC 16 implements them) -->
```cpp
#include <contracts>
#include <iostream>

void handle_contract_violation(const std::contracts::contract_violation& v) {
    using std::contracts::assertion_kind;
    const char* kind = v.kind() == assertion_kind::pre  ? "precondition"
                     : v.kind() == assertion_kind::post ? "postcondition"
                                                        : "assertion";
    std::cerr << kind << " failed at " << v.location().file_name()
              << ':' << v.location().line() << ": " << v.comment() << '\n';
    // Under observe, returning continues the program.
    // Under enforce, the program terminates after the handler returns.
}
```

Unlike `assert()`, the handler is one central place to route violations to your logging or crash-reporting system.

### Q3: Compare contracts with `assert()`, and work around the virtual function limit

| Feature | `assert()` | C++26 contracts |
| --- | --- | --- |
| Location | Inside the body | `pre`/`post` on the declaration, `contract_assert` in the body |
| Visible to callers | No | Yes, part of the interface |
| Postconditions | Manual check before every `return` | `post(r: expr)`, checked on every return path |
| Build modes | On or off (`NDEBUG`) | `ignore`, `observe`, `enforce`, `quick_enforce` |
| "Log but continue" | Not available | `observe` |
| Optimizer effect when off | None | None (contracts are never assumptions) |
| A check that no build can disable | Not available | The `enforced` label |
| Virtual functions | Works anywhere | `pre` and `post` are not allowed on them in C++26 |
| Customizable failure | No | Replaceable violation handler |

For virtual functions, use the non-virtual interface pattern. The public function carries the contract, so every override is checked through it:

<!-- compile: needs C++26 contracts (GCC 16 implements them) -->
```cpp
class Shape {
public:
    double area() const
        post(r: r >= 0.0)          // checked for every implementation
    {
        return do_area();
    }
    virtual ~Shape() = default;
private:
    virtual double do_area() const = 0;
};
```

C++29 will allow `pre` and `post` on virtual functions directly (P3097, adopted in June 2026). They are not inherited: an override without assertions has none of its own. Instead, a virtual call checks two sets of assertions, those of the function that the caller named and those of the override that runs. The order is: preconditions of the named function, preconditions of the override, the body, postconditions of the override, postconditions of the named function. Neither GCC 17 nor Clang 24, both in development, implements this yet.

Until your compiler supports contracts, a macro can give you the observe/enforce split today. You lose the declaration-level visibility and `post` syntax, but keep the runtime behaviour:

```cpp
#include <cstdio>
#include <cstdlib>

#ifndef CONTRACT_MODE
#define CONTRACT_MODE 1   // 0 = ignore, 1 = observe, 2 = enforce
#endif

#define EXPECTS(cond)                                                      \
    do {                                                                   \
        if constexpr (CONTRACT_MODE > 0) {                                 \
            if (!(cond)) {                                                 \
                std::fprintf(stderr, "precondition failed: %s (%s:%d)\n",  \
                             #cond, __FILE__, __LINE__);                   \
                if constexpr (CONTRACT_MODE == 2) std::abort();            \
            }                                                              \
        }                                                                  \
    } while (0)

int checked_divide(int a, int b) {
    EXPECTS(b != 0);
    return b == 0 ? 0 : a / b;
}

int main() {
    std::printf("%d\n", checked_divide(10, 2));
    std::printf("%d\n", checked_divide(1, 0));   // reported, then continues
}
// Output:
// 5
// 0
```

---

## Notes

- GCC 16 implements C++26 contracts without the `enforced` label. The label comes with GCC 17, which defines `__cpp_contracts` as 202611L. Clang and MSVC don't support contracts yet (December 2026), so check before relying on them in portable code.
- C++26 is not published yet. Its first approval ballot failed in 2026, mostly because of contracts. The committee kept the feature, added the `enforced` label in November, and plans a second ballot.
- Contracts went through earlier designs (P0542, removed from C++20 shortly before publication). The C++26 design, P2900, is a deliberately small "minimum viable product" that later papers extend.
- `[[assume(expr)]]` (C++23) is the opposite tool: it is never checked, and a false assumption is undefined behaviour. Contracts are checked or ignored, never assumed.
- Keep predicates cheap and free of side effects. They may be evaluated more than once, or not at all.
- GSL `Expects()`/`Ensures()` are the closest pre-C++26 equivalents and migrate naturally to `pre`/`post`.
