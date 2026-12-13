# Use Boost.PFR and Boost.Describe for reflection before C++26 compilers arrive

**Category:** Reflection Cpp26  
**Standard:** C++17, C++20, C++26 (Boost.PFR C++14 and later, field names with C++20; Boost.Describe C++14; standard reflection C++26)  
**Reference:** <https://www.boost.org/doc/libs/release/libs/pfr/>  

---

## Topic Overview

C++26 reflection (`^^T`, `std::meta::nonstatic_data_members_of`, splicing) can enumerate a type's members, names and attributes. In late 2026 only GCC 16 ships it, so most code bases need something that works with today's compilers. Two Boost libraries cover the most common uses: serialization, printing, hashing and comparison of structs, and enum-to-string conversion.

| | Boost.PFR | Boost.Describe | C++26 reflection |
| --- | --- | --- | --- |
| Works on | aggregates (no base classes, no private members) | any class or enum you annotate | everything |
| Annotation needed | none | one macro per type | none |
| Field values | yes | yes, through member pointers | yes |
| Field names | yes, with C++20 and a supporting compiler | yes | yes |
| Enumerator names | no | yes | yes |
| Private members, base classes | no | yes, if listed in the macro | yes, subject to access checking |
| How it works | brace-initialization probing and structured bindings | macros that record names and member pointers | the compiler |

Both libraries are header-only. PFR is also available without the rest of Boost, as a standalone `pfr` library.

---

## Self-Assessment

### Q1: How can a library see a struct's fields without any macros?

Boost.PFR (Precise and Flat Reflection) relies on two language features. First, an aggregate can be brace-initialized with exactly as many values as it has fields, so a library can *count* the fields by testing how many "convert-to-anything" values `T{...}` accepts. Second, structured bindings can then bind that many names to the fields. Both steps can be written in a few lines of standard C++:

```cpp
#include <cstddef>
#include <cstdio>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

// Converts to any type: used only to probe how many initializers an aggregate accepts.
struct any_init {
    template <class T>
    operator T() const;                       // declared, never defined: unevaluated use only
};

template <class T, class... A>
concept brace_constructible = requires { T{std::declval<A>()...}; };

template <class T, class... A>
constexpr std::size_t field_count() {
    if constexpr (brace_constructible<T, A..., any_init>)
        return field_count<T, A..., any_init>();
    else
        return sizeof...(A);
}

// Structured bindings give names to the fields; std::tie turns them into a tuple of references.
template <class T>
constexpr auto tie_fields(T& t) {
    constexpr std::size_t n = field_count<std::remove_const_t<T>>();
    static_assert(n >= 1 && n <= 4, "this sketch handles 1 to 4 fields");
    if constexpr (n == 1) { auto& [a] = t; return std::tie(a); }
    else if constexpr (n == 2) { auto& [a, b] = t; return std::tie(a, b); }
    else if constexpr (n == 3) { auto& [a, b, c] = t; return std::tie(a, b, c); }
    else { auto& [a, b, c, d] = t; return std::tie(a, b, c, d); }
}

template <class T, class F>
void for_each_field(T& t, F f) {
    std::apply([&](auto&... field) { (f(field), ...); }, tie_fields(t));
}

struct Employee { std::string name; int age; double salary; };
struct Point { int x, y; };

int main() {
    static_assert(field_count<Employee>() == 3);
    static_assert(field_count<Point>() == 2);

    const Employee e{"Ada", 36, 120000.0};
    std::printf("Employee has %zu fields:", field_count<Employee>());
    for_each_field(e, [](const auto& field) {
        using F = std::decay_t<decltype(field)>;
        if constexpr (std::is_same_v<F, std::string>) std::printf(" \"%s\"", field.c_str());
        else if constexpr (std::is_integral_v<F>)     std::printf(" %d", field);
        else                                          std::printf(" %.1f", field);
    });
    std::printf("\n");

    Point a{1, 2}, b{1, 2}, c{2, 1};
    std::printf("a == b: %s, a == c: %s\n",
                tie_fields(a) == tie_fields(b) ? "yes" : "no",
                tie_fields(a) == tie_fields(c) ? "yes" : "no");
}
// Output:
// Employee has 3 fields: "Ada" 36 120000.0
// a == b: yes, a == c: no
```

Equality, ordering, hashing and printing of any aggregate follow from `tie_fields`, with no per-type code. The real library goes much further. It handles many more fields (generated code instead of four hand-written cases), nested aggregates and arrays, where brace elision would make this naive count wrong, and, with C++20, field *names*, which it extracts from compiler-specific function signatures such as `__PRETTY_FUNCTION__`. The limits are inherent to the technique: only aggregates qualify (no constructors, no private members, no virtual functions), and base classes are not supported.

### Q2: Use Boost.PFR for printing, comparison and serialization of plain structs

<!-- compile: needs third-party library header `boost/pfr.hpp` -->
```cpp
#include <boost/pfr.hpp>

#include <iostream>
#include <string>

struct Employee {
    std::string name;
    int age;
    double salary;
};

int main() {
    Employee e{"Ada", 36, 120000.0};

    // Visit every field, with its index.
    boost::pfr::for_each_field(e, [](const auto& field, std::size_t i) {
        std::cout << i << ": " << field << '\n';
    });

    // Field names (C++20, compiler support required).
    std::cout << boost::pfr::get_name<1, Employee>() << " = " << boost::pfr::get<1>(e) << '\n';

    // Generic comparison and printing without writing any operators.
    Employee f = e;
    std::cout << std::boolalpha << boost::pfr::eq(e, f) << '\n';
    std::cout << boost::pfr::io(e) << '\n';
}
```

Typical uses: logging and debug printing of configuration and message structs, generic `operator==` and hashing, and serializers that walk fields in declaration order (binary formats, CSV rows, database row mapping). `boost::pfr::structure_tie(e)` exposes the fields as a `std::tuple` of references, so existing tuple-based code works unchanged. Because PFR needs no annotations, it works on structs from other libraries too, as long as they are aggregates.

### Q3: When do you need Boost.Describe, and how do you migrate to C++26 reflection?

PFR cannot see enumerators, classes with private members or base classes, or anything that isn't an aggregate. Boost.Describe covers those cases with one macro per type, at the cost of keeping the macro in sync with the type:

<!-- compile: needs third-party library header `boost/describe.hpp` -->
```cpp
#include <boost/describe.hpp>
#include <boost/describe/enum_to_string.hpp>
#include <boost/mp11.hpp>

#include <iostream>

enum class Color { red, green, blue };
BOOST_DESCRIBE_ENUM(Color, red, green, blue)

class Account {
public:
    Account(std::string owner, long cents) : owner_(std::move(owner)), cents_(cents) {}
private:
    std::string owner_;
    long cents_;
    BOOST_DESCRIBE_CLASS(Account, (), (), (), (owner_, cents_))   // bases, public, protected, private
};

template <class T>
void print_members(const T& obj) {
    using members = boost::describe::describe_members<T, boost::describe::mod_any_access>;
    boost::mp11::mp_for_each<members>([&](auto member) {
        std::cout << member.name << " = " << obj.*member.pointer << '\n';
    });
}

int main() {
    std::cout << boost::describe::enum_to_string(Color::green, "?") << '\n';
    print_members(Account{"ada", 4200});
}
```

C++26 reflection removes the macros and the aggregate restriction. The same member walk with P2996 reflection, as implemented by GCC 16:

<!-- compile: needs `meta` (not in the CI standard library yet) -->
```cpp
#include <meta>
#include <print>

template <class T>
void print_members(const T& obj) {
    constexpr auto ctx = std::meta::access_context::unchecked();      // allow private members here
    template for (constexpr auto member :
                  std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
        std::println("{} = {}", std::meta::identifier_of(member), obj.[:member:]);
    }
}
```

A practical migration path: hide the mechanism behind your own small interface (`for_each_field(obj, f)`, `enum_name(e)`, `field_names<T>()`), implement it with PFR or Describe today, and switch the implementation to `std::meta` when all your compilers support it. Call sites don't change.

---

## Notes

- Boost.PFR needs no annotations but works only on aggregates. Boost.Describe works on any class or enum but needs one macro per type, listing the members.
- PFR's field names rely on compiler-specific tricks and need C++20. Values and counts work from C++14.
- Neither library can see what the type does not expose: PFR sees fields in declaration order, and Describe sees exactly what the macro lists.
- Keep the reflection mechanism behind your own interface, so that moving to C++26 reflection is a local change.
- `magic_enum` is another popular macro-free option for enums, with known limits on the range of enumerator values.
