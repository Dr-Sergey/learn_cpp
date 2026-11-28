# Use `std::unreachable()` (C++23) to Mark Impossible Code Paths

**Category:** Standard Library New Cpp23 26  
**Standard:** C++23  
**Reference:** [cppreference — std::unreachable](https://en.cppreference.com/w/cpp/utility/unreachable)  

---

## Topic Overview

`std::unreachable()`, defined in `<utility>`, informs the compiler that a particular point in the code is never reached during valid execution. If control flow does reach it, the behavior is undefined. This gives the optimizer license to assume the path is dead, enabling elimination of redundant checks, better branch prediction hints, and tighter code generation.

Before C++23, developers relied on compiler-specific intrinsics: `__builtin_unreachable()` (GCC/Clang) and `__assume(false)` (MSVC). `std::unreachable()` standardizes this pattern, making portable code cleaner and eliminating `#ifdef` blocks.

| Mechanism | Portable | Standard | UB if reached | Optimizer hint |
| --------- | -------- | -------- | ------------- | -------------- |
| `__builtin_unreachable()` | GCC/Clang only | No | Yes | Yes |
| `__assume(false)` | MSVC only | No | Yes | Yes |
| `std::unreachable()` | Yes | C++23 | Yes | Yes |
| `assert(false)` | Yes | Yes | No (abort) | No |
| `std::abort()` | Yes | Yes | No (abort) | No |

**Critical safety rule:** `std::unreachable()` is not a debugging tool - it is a *performance* tool for provably dead code. If there is any possibility the path is reachable, use `assert(false)` or `std::abort()` instead. In debug builds, consider guarding with an assertion before the unreachable hint.

Here's the classic example - an exhaustive switch where the compiler can eliminate the default branch entirely once it knows the other cases cover everything:

```cpp
switch (color) {
    case Red:   ...
    case Green: ...
    case Blue:  ...
    default:    std::unreachable();   // enum is exhaustive
}           ^
            |  Compiler may now omit the default branch entirely,
               eliminate bounds checks, and assume only 3 cases exist.
```

---

## Self-Assessment

### Q1: How does `std::unreachable()` eliminate generated code in an exhaustive switch

An `enum class` variable can hold any value of its underlying type, not just the named enumerators, so a switch over the four directions does not cover every possible `d`. What the compiler generates depends on what you write after the switch. Notice that `unreachable()` goes *after* the switch, not inside `default:` - this preserves `-Wswitch` warnings if you add a new enumerator without a case:

```cpp
#include <cstdint>
#include <iostream>
#include <string_view>
#include <utility>

enum class Direction : uint8_t { North, South, East, West };

// Defensive version: a real fallback for out-of-range values
constexpr std::string_view to_string_or_unknown(Direction d) {
    switch (d) {
        case Direction::North: return "North";
        case Direction::South: return "South";
        case Direction::East:  return "East";
        case Direction::West:  return "West";
    }
    return "?";
}

// Hinted version: out-of-range values are declared impossible
constexpr std::string_view to_string(Direction d) {
    switch (d) {
        case Direction::North: return "North";
        case Direction::South: return "South";
        case Direction::East:  return "East";
        case Direction::West:  return "West";
    }
    std::unreachable();  // provably dead if Direction only ever holds its 4 enumerators
}

// What clang 19 -O2 generates on x86-64 (both become lookups in a table of strings):
//   to_string_or_unknown:  cmpb $3, %dl ; ja <return "?"> ; two table loads ; ret
//   to_string:             two table loads ; ret   (no range check at all)

static_assert(to_string(Direction::North) == "North");
static_assert(to_string(Direction::West)  == "West");

int main() {
    std::cout << to_string(Direction::East) << '\n';   // Output: East
}
```

The hint removed the range check and the fallback. What about simply writing nothing after the switch? Falling off the end of a non-void function is itself undefined behavior, so the optimizer treats that path as unreachable already: clang 19 compiles that version to exactly the same code as `to_string`. The difference is in the source. Falling off the end looks like a mistake and GCC warns about it (`control reaches end of non-void function [-Wreturn-type]`), while `std::unreachable()` says the path is impossible *on purpose* and keeps the build warning-free.

The placement outside the switch body rather than in `default:` is the key ergonomic detail. Putting it in `default: std::unreachable()` would suppress the compiler warning when a new enumerator is added. Placing it after the switch keeps that warning alive, so you get the optimization hint *and* the safety net.

---

### Q2: How do you safely combine `std::unreachable()` with debug assertions

The right pattern for production code is a wrapper that gives you a hard assertion in debug builds and the optimizer hint in release builds. `std::source_location` (C++20) makes the debug message maximally useful - you get the exact file, line, and function where the impossible path was actually reached:

```cpp
#include <utility>
#include <cassert>
#include <iostream>
#include <source_location>

// Production: unreachable hint. Debug: hard assertion with location info.
[[noreturn]] inline void unreachable_safe(
    std::source_location loc = std::source_location::current())
{
#ifndef NDEBUG
    std::cerr << "FATAL: reached unreachable code at "
              << loc.file_name() << ':' << loc.line()
              << " in " << loc.function_name() << '\n';
    std::abort();
#else
    std::unreachable();
#endif
}

enum class Op : uint8_t { Add, Sub, Mul, Div };

double compute(double a, double b, Op op) {
    switch (op) {
        case Op::Add: return a + b;
        case Op::Sub: return a - b;
        case Op::Mul: return a * b;
        case Op::Div: return a / b;
    }
    unreachable_safe();  // debug: aborts with location; release: UB hint
}

// Modular usage in constexpr context
consteval double compute_checked(double a, double b, Op op) {
    switch (op) {
        case Op::Add: return a + b;
        case Op::Sub: return a - b;
        case Op::Mul: return a * b;
        case Op::Div: return a / b;
    }
    // In consteval: reaching std::unreachable() is a compile error
    // because UB is not allowed in constant evaluation
    std::unreachable();
}

static_assert(compute_checked(3.0, 4.0, Op::Add) == 7.0);

int main() {
    std::cout << compute(10, 3, Op::Mul) << '\n';  // 30
}
```

The `consteval` case is a particularly nice safety property: in constant evaluation, undefined behavior is not allowed, so the compiler will issue a compile-time error if `std::unreachable()` is ever actually reached. You get free correctness checking at compile time when the function is used in a constant context.

---

### Q3: What are valid vs. dangerous uses of `std::unreachable()`? Show an optimization benchmark pattern

The reason this trips people up is that `std::unreachable()` looks like it might be a useful error-handling tool - "if we get here something went wrong, so mark it unreachable." That thinking is backwards and dangerous. A user passing invalid input *can* reach that path, and the result is silent UB, not a helpful crash. The rule is: only use it when the *logic of the program* (not user behavior) makes the path impossible:

```cpp
#include <cstddef>
#include <iostream>
#include <utility>
#include <vector>

// VALID USE: a precondition the whole program maintains.
// Every buffer in this program is allocated with a size rounded up to a
// multiple of 8, so n % 8 != 0 never happens.
void scale_padded(float* p, std::size_t n, float k) {
    if (n % 8 != 0) std::unreachable();
    for (std::size_t i = 0; i < n; ++i) p[i] *= k;
}
// clang 19 -O2, x86-64: without the hint, the loop compiles to a check for
// small n, a vector loop doing 8 floats per iteration, and a scalar loop for
// the leftover 1-7 elements. With the hint, only the vector loop remains.

// VALID USE: an impossible case, proven by the type.
// For an unsigned value, x % 3 is always 0, 1 or 2.
int classify_mod3(unsigned value) {
    switch (value % 3) {
        case 0: return 0;
        case 1: return 1;
        case 2: return 2;
    }
    std::unreachable();
}
// With an int parameter this would be a BUG: integer division truncates toward
// zero, so -17 % 3 == -2, and a negative argument would reach std::unreachable().

// DANGEROUS: DO NOT use unreachable as error handling
// int parse_int(std::string_view s) {
//     auto result = try_parse(s);
//     if (!result) std::unreachable();  // BUG: user input can be invalid!
//     return *result;
// }

// Portable hint for pre-C++23 compilers. Give it your own name: adding
// declarations to namespace std is undefined behavior.
[[noreturn]] inline void unreachable_hint() {
#if defined(__cpp_lib_unreachable)
    std::unreachable();
#elif defined(__GNUC__) || defined(__clang__)
    __builtin_unreachable();
#elif defined(_MSC_VER)
    __assume(false);
#endif
}

int main() {
    std::vector<float> buf(16, 1.5f);                 // padded to a multiple of 8
    scale_padded(buf.data(), buf.size(), 2.0f);
    std::cout << buf[15] << '\n';                     // Output: 3
    std::cout << classify_mod3(17) << '\n';           // Output: 2
}
```

The commented-out dangerous example is the most important part of this question. The distinction between "guaranteed by the program's own invariants" (safe) and "comes from user input" (not safe) is what separates a valid use of `std::unreachable()` from a latent UB bug waiting to surface. The `classify_mod3` comment shows how thin that line can be: the same function with `int` instead of `unsigned` looks just as obviously correct, and is not.

Two hints that look plausible do nothing. `if (denom == 0) std::unreachable();` before a division gains nothing, because compilers never insert a division-by-zero check in the first place. And an index hint before `p[i]` on a raw pointer removes no bounds check, because there is none to remove.

---

## Notes

- `std::unreachable()` is in `<utility>`, declared `[[noreturn]]`.
- Reaching it is **undefined behavior** - treat it as a performance tool for provably dead paths, not as error handling.
- Place it after a switch (not inside `default:`) to preserve `-Wswitch` / `-Wswitch-enum` warnings when new enumerators are added.
- In `constexpr` evaluation, reaching `std::unreachable()` is a hard compile error - UB is diagnosed at compile time, which is a useful free safety check.
- Combine with `assert(false)` in debug builds via a wrapper like `unreachable_safe()` so you get actionable diagnostics during development.
- The optimizer benefits most in tight loops and lookup tables where eliminating a single branch matters.
- Feature-test macro: `__cpp_lib_unreachable >= 202202L`.
- Compilers: GCC 12+, Clang 15+, MSVC 19.32+ (VS 2022 17.2).
