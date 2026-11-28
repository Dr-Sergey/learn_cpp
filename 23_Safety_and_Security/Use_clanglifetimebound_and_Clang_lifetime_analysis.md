# Use [[clang::lifetimebound]] and Clang lifetime analysis

**Category:** Safety and Security  
**Standard:** Not version-specific (Clang attribute; MSVC has `[[msvc::lifetimebound]]`)  
**Reference:** <https://clang.llvm.org/docs/AttributeReference.html#lifetimebound>  

---

## Topic Overview

Many dangling-reference bugs have the same shape: a function returns a reference, pointer or view *into one of its arguments*, and the caller passes a temporary. The temporary dies at the end of the full-expression, and the returned reference dangles:

```cpp
const std::string& name = get_or(map, key, "default");   // "default" becomes a temporary std::string
std::string_view v = make_config().view();               // view into a temporary Config
```

The compiler cannot know from a declaration alone that the result refers to the argument. `[[clang::lifetimebound]]` tells it. Put it on a parameter (or, after the parameter list, on the implicit object `this`) to declare "the return value may refer to this", and Clang will warn when the corresponding argument is a temporary that dies too early:

```cpp
const std::string& get_or(const Map& m [[clang::lifetimebound]], int key,
                          const std::string& fallback [[clang::lifetimebound]]);

std::string_view Config::view() const [[clang::lifetimebound]];
```

The warnings (`-Wdangling` and related) are on by default in Clang. The annotation costs nothing at run time and does not change the type or ABI, so it is safe to add to existing APIs. libc++ and the MSVC standard library use it, or MSVC's equivalent `[[msvc::lifetimebound]]`, on functions like `std::min`, `std::max` and `std::map::at`. Clang also knows the standard "owner" and "pointer" types (`std::string` and `std::string_view`, `std::vector` and its iterators), which catches a second family of bugs with no annotations at all.

---

## Self-Assessment

### Q1: Annotate functions and see the warnings

All three dangling cases below are diagnosed at compile time by Clang 19 with default warnings:

<!-- compile: norun: the dangling references are the point of the example -->
```cpp
#include <map>
#include <string>
#include <string_view>

const std::string& value_or(const std::map<int, std::string>& m [[clang::lifetimebound]], int key,
                            const std::string& fallback [[clang::lifetimebound]]) {
    auto it = m.find(key);
    return it != m.end() ? it->second : fallback;
}

struct Config {
    std::string name;
    std::string_view view() const [[clang::lifetimebound]] { return name; }
};

Config make_config() { return {"temporary"}; }

int main() {
    std::map<int, std::string> m{{1, "one"}};
    const std::string& a = value_or(m, 2, "fallback");
    std::string_view v = make_config().view();
    std::string_view w = std::string("also temporary");
    return static_cast<int>(a.size() + v.size() + w.size());
}
```

```text
lb.cpp:20:43: warning: temporary bound to local reference 'a' will be destroyed
              at the end of the full-expression [-Wdangling]
lb.cpp:21:26: warning: temporary whose address is used as value of local variable 'v'
              will be destroyed at the end of the full-expression [-Wdangling]
lb.cpp:22:26: warning: object backing the pointer will be destroyed at the end of the
              full-expression [-Wdangling-gsl]
```

The first two come from the annotations. The third needs none: Clang knows that a `std::string_view` built from a `std::string` points into it. Building with `-Werror=dangling -Werror=dangling-gsl` turns these into errors, which is a cheap safety win for any Clang-built project.

### Q2: Which parameters should be annotated?

Annotate a parameter when the function's return value may refer to memory owned by that argument:

| Function | Annotate |
| --- | --- |
| `const T& max(const T& a [[lifetimebound]], const T& b [[lifetimebound]])` | Both: either may be returned |
| `std::string_view trim(std::string_view s [[lifetimebound]])` | `s`: the result points into what `s` views |
| `T& Container::operator[](size_t) [[lifetimebound]]` | The implicit object: elements live in the container |
| `Iterator find(const Container& c [[lifetimebound]], const Key&)` | `c` only: the key is not referred to afterwards |
| `std::string join(...)` | Nothing: the result owns its data |

Annotating too much causes false warnings, and annotating too little misses bugs. Use the attribute through a macro (`#define LIFETIMEBOUND [[clang::lifetimebound]]` when `__has_cpp_attribute(clang::lifetimebound)`, `[[msvc::lifetimebound]]` on MSVC, empty otherwise) so portable code still compiles everywhere.

### Q3: What does this analysis *not* catch?

It is a local, statement-level check, not a borrow checker:

- It only catches temporaries destroyed at the end of the full-expression. A reference to a local variable that outlives the variable (`return` of a pointer to a local, a lambda capturing by reference that runs later) needs other warnings (`-Wreturn-stack-address`) or sanitizers.
- It does not track lifetimes through containers or object members, such as a `std::string_view` stored in a struct and used after its source is freed.
- It cannot see through calls whose declarations are not annotated, or through type erasure.

Clang has been extending the model: `[[clang::lifetime_capture_by(X)]]` (Clang 20) marks that a parameter's lifetime is captured by another object, catching `vec.push_back(std::string_view(temp_string))`-style bugs. Pair these annotations with AddressSanitizer (`detect_stack_use_after_return`) in tests for the cases the static analysis cannot see.

---

## Notes

- GCC has no `lifetimebound` attribute, but GCC 13 added `-Wdangling-reference`, a heuristic warning for similar patterns, which can produce false positives on view types.
- C++23's P2718 extended the lifetime of temporaries in range-based `for` initializers, fixing a related class of dangling bugs in the language itself.
- The attribute is documentation as much as a check: a reader of `view() const [[clang::lifetimebound]]` immediately knows the view must not outlive the object.
- `-Wdangling-gsl` relies on the `[[gsl::Owner]]` and `[[gsl::Pointer]]` attributes, which you can apply to your own owning and view types too.
