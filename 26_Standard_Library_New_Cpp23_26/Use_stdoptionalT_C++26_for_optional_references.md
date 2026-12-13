# Use `std::optional<T&>` (C++26) for optional references

**Category:** Standard Library New Cpp23 26  
**Standard:** C++26 (P2988, P3836)  
**Reference:** <https://en.cppreference.com/w/cpp/utility/optional>  

---

## Topic Overview

"Return the element if it exists" is one of the most common function shapes in C++, and until C++26 it had no good return type:

| Return type | Problem |
| --- | --- |
| `T*` | Works, but invites pointer arithmetic, `delete`, and confusion about ownership. Callers must remember to check for null |
| `std::optional<T>` | Copies the element, so the caller cannot modify the original and pays for the copy |
| `std::optional<std::reference_wrapper<T>>` | Correct but clumsy: `opt->get().field` |
| `T&` plus a separate `bool` or exception | Verbose, or makes "not found" exceptional |

C++26 allows `std::optional<T&>` (P2988). It holds either nothing or a reference to an existing `T`, and is typically implemented as a single pointer. Its semantics were chosen to avoid the traps that kept it out of C++17:

- **Assignment rebinds.** `opt = other_object;` makes `opt` refer to `other_object`. It never assigns *through* the reference to the old target. This is the same as pointer semantics and the same as `std::reference_wrapper`.
- **No binding to temporaries.** Constructing an `optional<T&>` from a temporary that would immediately dangle is rejected at compile time.
- **`value_or` returns a value**, a `T` by copy, because returning a reference to the fallback argument would often dangle.
- **No `make_optional` for references.** `std::make_optional(x)` still creates `optional<T>` (a copy). Write `std::optional<T&>(x)` explicitly.
- **Trivially copyable** (P3836), so passing it around costs the same as passing a pointer.

C++26 also makes `std::optional` a range of zero or one elements, so `for (auto& e : find(...))` works for both forms.

---

## Self-Assessment

### Q1: Return an optional reference from a lookup function

The caller can read *and modify* the found element, and the "not found" case is explicit in the type:

<!-- compile: needs C++26 std::optional<T&> (libc++ 22, libstdc++ 16) -->
```cpp
#include <iostream>
#include <optional>
#include <string>
#include <vector>

struct Employee { int id; std::string name; double salary; };

class Directory {
public:
    std::optional<Employee&> find(int id) {
        for (Employee& e : staff_)
            if (e.id == id) return e;          // binds a reference: no copy
        return std::nullopt;
    }
    std::vector<Employee> staff_{{1, "Ada", 5000}, {2, "Alan", 4800}};
};

int main() {
    Directory dir;
    if (auto e = dir.find(2)) {
        e->salary *= 1.1;                      // modifies the element in the directory
    }
    std::cout << dir.staff_[1].salary << '\n';
    std::cout << dir.find(9).has_value() << '\n';
    for (Employee& e : dir.find(1))            // optional as a range: 0 or 1 iterations
        std::cout << e.name << '\n';
}
// Output:
// 5280
// 0
// Ada
```

Compare the signature with `Employee* find(int id)`. The behaviour is the same, but `optional<Employee&>` says "may be absent" and "not owned" in the type, and supports `value()`, `value_or`, `and_then`, `transform` and `or_else`.

### Q2: Why does assignment rebind instead of assigning through?

Consider what each choice would mean:

```cpp
int a = 1, b = 2;
std::optional<int&> r = a;
r = b;      // C++26: r now refers to b; a is still 1
```

If assignment assigned *through* the reference, `r = b` would write 2 into `a`, but only when `r` was engaged. When `r` was empty, it would have to bind instead. The same line of code would mean two different things depending on run-time state, which was the main objection that kept optional references out of C++17. Rebinding is consistent: assignment always changes what the optional refers to, never the referred-to object. To change the object, dereference first: `*r = b;`.

### Q3: What does `value_or` return, and why?

`opt.value_or(fallback)` on an `optional<T&>` returns a `T` *by value*:

<!-- compile: needs C++26 std::optional<T&> (libc++ 22, libstdc++ 16) -->
```cpp
#include <map>
#include <optional>
#include <string>

std::optional<const std::string&> lookup(const std::map<int, std::string>& m, int key) {
    if (auto it = m.find(key); it != m.end()) return it->second;
    return std::nullopt;
}

int main() {
    std::map<int, std::string> names{{1, "one"}};
    std::string a = lookup(names, 1).value_or("unknown");   // a copy of "one"
    std::string b = lookup(names, 2).value_or("unknown");   // a copy of the fallback
    return a.size() + b.size() == 10 ? 0 : 1;
}
```

If it returned `const std::string&`, the second call would return a reference to the temporary `std::string` built from `"unknown"`, which is destroyed at the end of the full expression: a dangling reference in the most common usage. Returning by value is safe, and when you want to avoid the copy, test the optional and use `*opt` directly.

---

## Notes

- Feature-test macro: `__cpp_lib_optional` is 202506L with optional references. Range support is `__cpp_lib_optional_range_support` (202406L).
- `optional<T&>` does not own anything. Like any reference or pointer, it dangles if the referenced object dies first.
- `std::expected<T&, E>` is *not* part of C++26. Only `optional` gained reference support.
- For APIs that must work before C++26, `T*` with a clear "may be null, not owning" contract remains the idiomatic choice.
