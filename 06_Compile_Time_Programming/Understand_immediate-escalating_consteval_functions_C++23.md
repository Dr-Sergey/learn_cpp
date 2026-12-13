# Understand immediate-escalating consteval functions (C++23)

**Category:** Compile Time Programming  
**Standard:** C++20, C++23 (P2564, applied to C++20 as a defect report)  
**Reference:** <https://en.cppreference.com/w/cpp/language/consteval>  

---

## Topic Overview

A `consteval` function is an *immediate function*: every call to it must produce a constant. In the original C++20 rules, that made `consteval` hard to use from generic code. A call to a `consteval` function with a function parameter as the argument is never a constant expression, because the parameter's value is not known, so this was an error even when the template was only ever used at compile time:

```cpp
consteval int id(int i) { return i; }

template <class T>
constexpr int twice(T t) { return t + id(t); }   // original C++20: error, id(t) is not constant
```

P2564 fixed this with *immediate escalation*. Some functions are *immediate-escalating*:

- lambdas' call operators that are not explicitly `constexpr` or `consteval`,
- `constexpr` functions instantiated from templates (and member functions of class templates),
- defaulted special member functions.

If such a function contains a call to a `consteval` function that is not a constant expression, the function is not ill-formed. Instead it *becomes* an immediate function itself, as if it had been declared `consteval`. The requirement "this must be a constant" moves outward to *its* callers, until it reaches a context that really is constant or a non-escalating function, where the error is finally reported.

The paper was adopted for C++23 as a defect report against C++20. Clang 17+, GCC 14+ and MSVC 19.40+ apply the new rules in C++20 mode as well.

---

## Self-Assessment

### Q1: Watch a template escalate to consteval

`twice<int>` escalates because its body calls `id(t)` with a non-constant argument. It can then be used in a constant expression, but not with a run-time value:

```cpp
#include <cstdio>

consteval int id(int i) { return i; }

template <class T>
constexpr int twice(T t) { return t + id(t); }   // twice<int> becomes an immediate function

constexpr int answer = twice(21);                 // OK: evaluated at compile time

int main(int argc, char**) {
    // int r = twice(argc);   // error: call to immediate function 'twice<int>' is not a
    //                        // constant expression; 'argc' cannot be used in a constant
    //                        // expression (Clang explains that twice<int> escalated
    //                        // because it calls 'id')
    std::printf("%d %d\n", answer, argc > 0);
}
// Output:
// 42 1
```

Clang's diagnostic for the commented-out line includes a note that `twice<int>` "is an immediate function because its body contains a call to a consteval function 'id' and that call is not a constant expression", which makes the escalation chain easy to follow.

### Q2: Use a consteval function through a standard algorithm at compile time

Escalation is what lets `consteval` functions work with generic code such as the standard algorithms. Here a `consteval` function is called from a lambda, which is called from inside `std::ranges::transform`, inside an immediately invoked lambda that initializes a `constexpr` array:

```cpp
#include <algorithm>
#include <array>
#include <cstdio>

consteval int square(int x) { return x * x; }

constexpr std::array<int, 5> squares = [] {
    std::array<int, 5> a{1, 2, 3, 4, 5};
    std::ranges::transform(a, a.begin(), [](int x) { return square(x); });
    return a;
}();

int main() {
    for (int s : squares) std::printf("%d ", s);
    std::printf("\n");
}
// Output:
// 1 4 9 16 25
```

Under the original C++20 rules, `square(x)` inside the inner lambda was an error, because `x` is a parameter and the lambda is not itself `consteval`. Now the inner lambda escalates (it calls `square` with a non-constant argument), the instantiation of `ranges::transform` that calls it escalates (it is a function template), and so does the outer lambda. That outer lambda is called while initializing a `constexpr` variable, which is a constant expression, so the whole chain is fine. The same mechanism lets `consteval` checks, like the format-string check behind `std::format`, sit inside generic wrappers.

### Q3: Which functions do *not* escalate?

Only the immediate-escalating kinds listed above can escalate. An ordinary non-template `constexpr` function, or a function declared without `constexpr`, does not. A non-constant `consteval` call inside one is still an error at that point:

<!-- compile: skip: deliberately ill-formed -->
```cpp
consteval int id(int i) { return i; }

constexpr int plain(int x) { return id(x); }   // error: not a template, not a lambda:
                                                // no escalation, id(x) is not constant
int also_plain(int x) { return id(x); }        // error for the same reason
```

That is deliberate. Escalation only applies where the compiler is generating a function from a pattern (templates, lambdas, defaulted members), so the author of a non-template function still gets the error where they wrote the mistake. A consequence worth knowing: you cannot take the address of an escalated function at run time (`auto p = &twice<char>;` is an error), because immediate functions have no run-time existence.

---

## Notes

- Feature-test macro: `__cpp_consteval` is 202211L when escalation is supported.
- Escalation interacts with `if consteval` (C++23): code inside the `if consteval { ... }` branch is an immediate-function context, so `consteval` calls there never escalate the enclosing function.
- When debugging escalation errors, read the notes: compilers list the chain of functions that became immediate and why.
- `consteval` constructors (such as `std::format_string`'s) are the main way libraries enforce compile-time checks on arguments. Escalation is what makes them practical in generic code.
