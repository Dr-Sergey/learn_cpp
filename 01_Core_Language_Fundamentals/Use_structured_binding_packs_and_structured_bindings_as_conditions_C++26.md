# Use structured binding packs and structured bindings as conditions (C++26)

**Category:** Core Language Fundamentals  
**Standard:** C++26 (P1061, P0963)  
**Reference:** <https://en.cppreference.com/w/cpp/language/structured_binding>  

---

## Topic Overview

C++26 extends structured bindings (C++17) in two independent ways.

**Structured binding packs (P1061).** One of the names in a structured binding can be preceded by `...`, and it then binds to a *pack* of all remaining elements:

```cpp
auto [first, ...rest] = std::tuple(1, 2.5, "three");   // rest is a pack of 2
auto [...all] = point;                                   // every member of an aggregate
auto [head, ...middle, tail] = arr;                      // the pack can be in the middle
```

The pack can be used anywhere a parameter pack can: in fold expressions, `sizeof...`, and pack expansions such as function call arguments. That turns "do something with every element of a tuple or struct" from an `std::apply` or `index_sequence` exercise into a one-liner. A structured binding pack must be declared in a templated context (inside a template or a generic lambda), and only one pack per declaration is allowed. It may be empty.

**Structured bindings as conditions (P0963).** A structured binding declaration can now be the condition of `if`, `while`, `for` and `switch`:

```cpp
if (auto [ptr, ec] = std::to_chars(buf, buf + 32, value)) { /* success */ }
```

The value tested is the whole object (here the `to_chars_result`), contextually converted to `bool`. The conversion is evaluated first, and the bindings are introduced from the same object. C++26 also gives `std::to_chars_result` and `std::from_chars_result` an explicit `operator bool` that is true on success, so the two features work together for exactly this kind of code.

---

## Self-Assessment

### Q1: Print every member of an aggregate without knowing how many it has

With a pack, a generic function can expand all members of any aggregate (or tuple-like type) with a fold expression:

<!-- compile: needs C++26 structured binding packs (Clang 21, GCC 16) -->
```cpp
#include <iostream>
#include <string>

struct Employee { std::string name; int id; double salary; };
struct Point3 { int x, y, z; };

template <class T>
void print_fields(const T& obj) {
    const auto& [...fields] = obj;                      // a pack of references to members
    std::cout << sizeof...(fields) << " fields:";
    ((std::cout << ' ' << fields), ...);                // fold over the pack
    std::cout << '\n';
}

template <class T>
auto sum_fields(const T& obj) {
    const auto& [...fields] = obj;
    return (fields + ...);
}

int main() {
    print_fields(Employee{"Ada", 7, 5500.0});
    print_fields(Point3{1, 2, 3});
    std::cout << sum_fields(Point3{1, 2, 3}) << '\n';
}
// Output:
// 3 fields: Ada 7 5500
// 3 fields: 1 2 3
// 6
```

Before C++26 this needed a library like Boost.PFR or hand-written binding code for each member count. It is not full reflection (there are no member names), but it covers serialization of values, hashing, comparison and printing.

### Q2: Split a tuple into head and tail

Packs make the classic "first element and the rest" recursion direct. Here a tuple is turned into a call with its first element as a separator and the rest as arguments:

<!-- compile: needs C++26 structured binding packs (Clang 21, GCC 16) -->
```cpp
#include <iostream>
#include <string>
#include <tuple>

template <class Tuple>
void print_joined(const Tuple& t) {
    const auto& [sep, first, ...rest] = t;              // two named, the rest a pack
    std::cout << first;
    ((std::cout << sep << rest), ...);
    std::cout << '\n';
}

int main() {
    print_joined(std::tuple(", ", "red", "green", "blue"));
    print_joined(std::tuple(std::string(" | "), 1, 2.5, 'c'));
    print_joined(std::tuple("-", "solo"));                   // rest is an empty pack
}
// Output:
// red, green, blue
// 1 | 2.5 | c
// solo
```

The empty-pack case just works: the fold over `rest` expands to nothing.

### Q3: Use a structured binding as the condition of an `if`

The common pattern of "call something that returns a status plus data, then check the status" becomes one statement, and the names are scoped to the `if`:

<!-- compile: needs C++26 structured bindings in conditions and to_chars_result::operator bool -->
```cpp
#include <charconv>
#include <iostream>
#include <map>
#include <string>
#include <system_error>

int main() {
    char buf[32];
    if (auto [end, ec] = std::to_chars(buf, buf + sizeof buf, 3.14159)) {
        std::cout << "formatted: " << std::string(buf, end) << '\n';
    } else {
        std::cout << "error: " << std::make_error_code(ec).message() << '\n';
    }

    std::map<std::string, int> m{{"a", 1}};
    // insert returns pair<iterator, bool>; pair has no operator bool, so this
    // form needs a type whose conversion to bool means "success":
    // if (auto [it, inserted] = m.insert({"b", 2})) { ... }   // error: pair not convertible
    auto [it, inserted] = m.insert({"b", 2});
    std::cout << "inserted: " << inserted << '\n';
}
// Output:
// formatted: 3.14159
// inserted: 1
```

The feature only applies when the bound object itself converts to `bool`. For types like `std::pair<iterator, bool>`, use the C++17 form `if (auto [it, ok] = m.insert(x); ok)`, with an explicit condition after the semicolon.

---

## Notes

- C++26 also allows structured bindings to be declared `constexpr` (P2686), so `constexpr auto [a, b] = some_constexpr_pair;` works.
- Structured binding packs follow the same binding rules as ordinary structured bindings: arrays, tuple-like types (`std::tuple_size`/`get`), and aggregates with all public direct members.
- `[[maybe_unused]]` and other attributes can be applied to individual bindings since C++26, which helps when only some elements are used.
- Use `_` (C++26 placeholder) for elements you want to ignore: `auto [_, value] = pair;`.
