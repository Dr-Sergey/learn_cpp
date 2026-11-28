# Understand C++20 comparison rewriting: reversed and synthesized candidates

**Category:** Modern OOP Patterns  
**Standard:** C++20 (P1185, P0515)  
**Reference:** <https://en.cppreference.com/w/cpp/language/overload_resolution#Call_to_an_overloaded_operator>  

---

## Topic Overview

C++20 lets you write two comparison operators, `==` and `<=>`, and get all six. It does this not by generating new functions, but by changing overload resolution: when you write a comparison, the compiler also considers *rewritten* forms of it.

| You write | Candidates the compiler also considers |
| --- | --- |
| `a == b` | `b == a` (reversed) |
| `a != b` | `!(a == b)`, `!(b == a)` |
| `a < b` | `(a <=> b) < 0`, `0 < (b <=> a)` (reversed) |
| `a <= b`, `a > b`, `a >= b` | The same pattern with `<=`, `>`, `>=` |

So with `bool operator==(const S&, int)` defined, `42 == s` also works (reversed), and `s != 42` works (rewritten as `!(s == 42)`). With `operator<=>` defined, all four ordering operators work in both argument orders.

When several candidates are equally good, the tie-breakers prefer a normal candidate over a rewritten one, and a non-reversed rewritten candidate over a reversed one. Defaulting `<=>` also implicitly declares a defaulted `==`. Defining a custom `<=>` does not: you must write `==` too.

Equality is deliberately *not* derived from `<=>`. For many types, equality can be much cheaper than ordering. Two strings of different lengths are unequal without comparing any characters, but ordering them needs a character comparison. A type that only defines `<=>` therefore does not get `==` and `!=`.

---

## Self-Assessment

### Q1: Show which operator is actually called for each comparison

A type that defines only `==` and `<=>`, with logging, shows the rewrites at work:

```cpp
#include <compare>
#include <cstdio>

struct Version {
    int major, minor;

    friend bool operator==(const Version& a, const Version& b) {
        std::printf("  [==] ");
        return a.major == b.major && a.minor == b.minor;
    }
    friend std::strong_ordering operator<=>(const Version& a, const Version& b) {
        std::printf("  [<=>] ");
        if (auto c = a.major <=> b.major; c != 0) return c;
        return a.minor <=> b.minor;
    }
    friend bool operator==(const Version& a, int major) {
        std::printf("  [==int] ");
        return a.major == major && a.minor == 0;
    }
};

int main() {
    Version v1{1, 4}, v2{2, 0};
    std::printf("v1 != v2 ->"); std::printf("%d\n", v1 != v2);   // !(v1 == v2)
    std::printf("v1 <  v2 ->"); std::printf("%d\n", v1 < v2);    // (v1 <=> v2) < 0
    std::printf("v2 >= v1 ->"); std::printf("%d\n", v2 >= v1);   // (v2 <=> v1) >= 0
    std::printf("2 == v2  ->"); std::printf("%d\n", 2 == v2);    // reversed: v2 == 2
    std::printf("v2 != 3  ->"); std::printf("%d\n", v2 != 3);    // !(v2 == 3)
}
// Output:
// v1 != v2 ->  [==] 1
// v1 <  v2 ->  [<=>] 1
// v2 >= v1 ->  [<=>] 1
// 2 == v2  ->  [==int] 1
// v2 != 3  ->  [==int] 1
```

Five comparisons, three functions written, no `!=`, `<`, `>=` or reversed `==` declared anywhere.

### Q2: Why can old code become ambiguous in C++20?

Code written for C++17 often declares `operator==` as a *non-const* member function, by accident:

```cpp
#include <cstdio>

struct Id {
    int value;
    bool operator==(const Id& other) { return value == other.value; }   // missing const
};

int main() {
    Id a{1}, b{1};
    std::printf("%d\n", a == b);
}
// Output:
// 1
```

For `a == b`, C++20 considers both `a.operator==(b)` and the reversed `b.operator==(a)`. Because the member function is not `const`, the two candidates convert the operands differently (one binds the implicit object `a` as non-const, the other binds the parameter as `const`), and neither is better in every argument. Strictly, that is ambiguous. Compilers accept it with a warning (Clang: "ISO C++20 considers use of overloaded operator '==' ... to be ambiguous despite there being a unique best viable function"), but combinations with conversions can become hard errors. The fix is what the code should have done anyway: make the operator `const`, or better, a hidden friend taking both parameters by `const&`.

### Q3: What breaks if `operator==` returns something other than `bool`?

Rewritten `!=` is `!(a == b)`, and the standard requires the return type of a rewritten `operator==` to be exactly `bool`. Libraries that return a proxy from `==` lose the automatic `!=`. Expression-template libraries such as Eigen are the typical case, where `a == b` builds an element-wise comparison object:

<!-- compile: skip: deliberately ill-formed -->
```cpp
struct Mask { /* element-wise result */ };

struct Vec {
    friend Mask operator==(const Vec&, const Vec&);   // returns a proxy, not bool
};

void f(Vec a, Vec b) {
    auto m = a == b;     // fine: calls operator== directly
    auto n = a != b;     // error: rewritten candidate 'operator==' must return 'bool'
}
```

Such libraries must declare their own `operator!=`. A user-declared `!=` is a normal candidate, so it wins over rewriting. The same applies to `<=>`: a type whose `<=>` returns a custom type can still be compared with `<`, as long as `result < 0` is valid for that type.

---

## Notes

- `= default` for `operator<=>` compares members in declaration order and also gives you a defaulted `operator==`. That is usually the right choice for value types.
- Reversed candidates make mixed-type comparisons symmetric for free: define `operator==(const Widget&, std::string_view)` once, and `"name" == widget` works too.
- If you define both `operator==(A, B)` and `operator==(B, A)` as in C++17 code, the normal candidate always wins, so the old code keeps working. You can delete the redundant one.
- Use `std::compare_three_way` and `std::compare_three_way_result_t` in generic code that needs to order arbitrary types.
