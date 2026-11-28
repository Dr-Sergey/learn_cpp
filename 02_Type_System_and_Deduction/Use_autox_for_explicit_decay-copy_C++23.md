# Use auto(x) for explicit decay-copy (C++23)

**Category:** Type System and Deduction  
**Standard:** C++23 (P0849)  
**Reference:** <https://en.cppreference.com/w/cpp/language/explicit_cast>  

---

## Topic Overview

`auto(x)` and `auto{x}` create a *prvalue copy* of `x`, with its type decayed the same way `auto` deduction would decay it (references and top-level `const` dropped, arrays and functions turned into pointers). It is a cast to "the type of `x`, as a fresh value", without having to spell that type:

```cpp
const std::string& name = person.name;
auto copy1 = name;                  // a named copy: needs a variable
some_function(auto(name));          // C++23: an unnamed copy, right in the expression
some_function(std::string(name));   // the same, but you must name the type
```

Before C++23, generic code had no clean way to say "pass a copy of this". The options were a named local variable, `T(x)` (which needs the type, and in templates `std::decay_t<decltype(x)>(x)`), or the standard library's internal *decay-copy* helper that every implementation wrote for itself. `auto(x)` makes decay-copy a language feature.

The two spellings differ only the way `T(x)` and `T{x}` do. `auto{x}` rejects narrowing and, unlike `auto x{...}` declarations, always means a copy of `x`, never an initializer list.

---

## Self-Assessment

### Q1: Fix an aliasing bug by passing a copy

Standard algorithms like `std::remove` and `std::erase` take the value to compare by `const T&`. If that reference points *into the container being modified*, the value can change halfway through the algorithm, as elements are shifted over it. Passing `auto(v.front())` gives the algorithm its own copy:

```cpp
#include <algorithm>
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> v{3, 1, 3, 2, 3};
    std::erase(v, auto(v.front()));    // erase every element equal to (a copy of) the first
    std::printf("result:");
    for (int x : v) std::printf(" %d", x);
    std::printf("\n");
}
// Output:
// result: 1 2
```

Without the copy, `std::erase(v, v.front())` depends on the implementation. libstdc++ (GCC 11) returns `1 3 2 3`: after `1` is moved into the first slot, the "value" being removed has silently become `1`. The MSVC standard library happens to return the expected `1 2`. Code should not rely on either. The same applies to `std::replace(v.begin(), v.end(), v[0], 0)`, `std::count`, and `insert(pos, v[i])`-style calls on many containers.

### Q2: Pass a copy to a function that would otherwise bind a reference

Forwarding references bind to anything, so a call like `consume(member_)` passes a *reference* to the member, and a function that moves from its argument then steals it. `auto(member_)` makes the intent explicit:

```cpp
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

std::vector<std::string> sink;

template <class T>
void consume(T&& value) {                 // forwarding reference
    sink.push_back(std::forward<T>(value));   // moves if given an rvalue
}

int main() {
    std::string config = "verbose=1";

    consume(auto(config));                // rvalue copy: moved into sink, config untouched
    std::printf("after auto(config): config=\"%s\"\n", config.c_str());

    consume(std::move(config));           // explicitly give it away
    std::printf("after std::move:    config=\"%s\" (moved-from)\n", config.c_str());
}
// Typical output:
// after auto(config): config="verbose=1"
// after std::move:    config="" (moved-from)
```

(A moved-from `std::string` is valid but unspecified. Every major implementation leaves it empty, which is why the output is labelled typical.)

### Q3: How does `auto(x)` differ from `T(x)` and from a named copy?

| Form | Type | Works in generic code without naming `T` | Notes |
| --- | --- | --- | --- |
| `auto copy = x;` then `f(copy)` | `std::decay_t` of `x` | Yes | Needs a statement and a name; `copy` is an lvalue |
| `T(x)` / `T{x}` | `T` | No | In templates usually `std::decay_t<decltype(x)>(x)` |
| `auto(x)` / `auto{x}` | `std::decay_t` of `x` | Yes | A prvalue, so it can be moved from or bound to `T&&` |

`auto(x)` decays exactly like `auto` deduction: an array argument becomes a pointer, a `const int&` becomes an `int`. For class types it calls the copy (or, for an rvalue `x`, the move) constructor, so it is not free for expensive types. Use it where a copy is what you need, not as a general-purpose cast.

---

## Notes

- Supported by GCC 12, Clang 15 and MSVC 19.32 (`__cpp_auto_cast` is 202110L).
- `auto(x)` on a prvalue is a no-op thanks to guaranteed copy elision: `auto(make_string())` does not copy.
- Library writers previously needed an internal `decay_copy` helper to specify behaviour such as `std::thread`'s argument copying. The standard now uses `auto(x)` in its own wording.
- For aliasing problems like Q1, a named local copy (`const int first = v.front();`) is equally correct and may read better in non-generic code.
