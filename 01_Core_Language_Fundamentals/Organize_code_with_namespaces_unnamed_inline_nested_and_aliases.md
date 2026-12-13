# Organize code with namespaces: unnamed, inline, nested, and aliases

**Category:** Core Language Fundamentals  
**Standard:** C++98, C++11, C++17, C++20 (inline namespaces C++11; nested definitions C++17; nested inline namespaces C++20)  
**Reference:** <https://en.cppreference.com/w/cpp/language/namespace>  

---

## Topic Overview

Namespaces keep names from colliding: your `parse` and a library's `parse` can coexist as `app::parse` and `lib::parse`. Beyond that basic job, each form of namespace solves a specific problem:

| Form | Example | Purpose |
| --- | --- | --- |
| named namespace | `namespace geometry { ... }` | group a library's or a component's names |
| nested definition (C++17) | `namespace company::project::detail { ... }` | shorthand for three nested blocks |
| unnamed namespace | `namespace { ... }` | give names internal linkage: visible only in this translation unit |
| inline namespace (C++11) | `namespace lib { inline namespace v2 { ... } }` | versioning: `lib::f` means `lib::v2::f`, and `lib::v1::f` stays reachable |
| nested inline (C++20) | `namespace lib::inline v2 { ... }` | the same, in the nested shorthand |
| namespace alias | `namespace fs = std::filesystem;` | a short local name for a long namespace |
| using-declaration | `using std::swap;` | bring *one* name into scope |
| using-directive | `using namespace std::chrono_literals;` | make *all* names of a namespace visible here |

A namespace can be reopened anywhere: every `namespace geometry { ... }` block, in any file, adds to the same namespace. Argument-dependent lookup also searches the namespaces of a call's argument types, which is why the operators and helper functions for a type belong in the type's own namespace.

---

## Self-Assessment

### Q1: When should you use an unnamed namespace, and why never in a header?

Everything declared in an unnamed namespace has *internal linkage*. It is private to the translation unit, as if declared `static`, and the linker never sees it. That is the right home for helper functions, constants and types that only one `.cpp` file uses:

```cpp
// report.cpp
#include <cstdio>
#include <string>

namespace {                                   // private to this translation unit
    constexpr int column_width = 12;

    std::string pad(std::string s) {
        s.resize(column_width, ' ');
        return s;
    }

    struct Totals { int rows = 0; };          // types too, which `static` cannot do
}

void print_row(const std::string& name, int value, Totals& totals) {
    std::printf("%s%d\n", pad(name).c_str(), value);
    ++totals.rows;
}

int main() {
    Totals totals;
    print_row("apples", 12, totals);
    print_row("pears", 7, totals);
    std::printf("%d rows\n", totals.rows);
}
// Output:
// apples      12
// pears       7
// 2 rows
```

Unnamed namespaces are preferred over `static` because they also work for types and templates, and because they express "file-local" in one place. Two rules:

- **Never put an unnamed namespace in a header.** Every `.cpp` file that includes the header gets its own private copy of everything in it. That means duplicated code and data, a separate "global" per file, and ODR violations when an inline function or template in the header uses those names.
- **Use them freely in `.cpp` files.** Internal linkage lets the compiler inline, specialize or drop functions it can see are unused, and it guarantees that two files' helpers named `pad` never collide at link time. The one exception is unity builds, which paste several `.cpp` files into one translation unit.

### Q2: What is wrong with `using namespace std;`, and what should you write instead?

A using-directive makes every name of the namespace visible for unqualified lookup, including names added by future standard library versions. Names in your own code then collide with standard names:

<!-- compile: skip: ambiguous on purpose, to show the diagnostic -->
```cpp
#include <algorithm>
#include <iostream>

using namespace std;

int count = 0;                    // a global named like std::count

int main() {
    ++count;                      // which count?
    cout << count << '\n';
}
```

Clang 19 (and g++) reject it:

```text
ambiguous.cpp:9:7: error: reference to 'count' is ambiguous
    9 |     ++count;                      // which count?
      |       ^
ambiguous.cpp:6:5: note: candidate found by name lookup is 'count'
    6 | int count = 0;                    // a global named like std::count
      |     ^
...\include\xutility:6335:33: note: candidate found by name lookup is 'std::count'
```

The code compiled fine until someone included `<algorithm>`, directly or through another header. In a header, a using-directive is worse: it is forced on every file that includes the header, and the includer cannot undo it. Better options:

- **Qualify names**: `std::vector`, `std::cout`. It is short and unambiguous, and it is what most codebases do.
- **Use using-declarations for specific names**, ideally inside a function: `using std::swap;` (the "two-step" that enables ADL), or `using std::chrono::milliseconds;`.
- **Use a namespace alias for long names**: `namespace fs = std::filesystem;`, `namespace chr = std::chrono;`.
- **Keep directives narrow**: `using namespace std::chrono_literals;` inside a function body is the intended use of literal namespaces.

### Q3: How do inline namespaces support versioning?

Members of an inline namespace are also members of the enclosing namespace. A library can keep several versions side by side and choose which one the unqualified name refers to:

```cpp
#include <cstdio>

namespace mylib {
    namespace v1 {
        int parse(const char*) { return 1; }
    }
    inline namespace v2 {                    // the current version
        int parse(const char*) { return 2; }
    }
}

namespace mylib::inline v3_preview {}        // C++20 shorthand for a nested inline namespace (empty here)

int main() {
    std::printf("default: v%d\n", mylib::parse("x"));         // finds mylib::v2::parse
    std::printf("explicit: v%d\n", mylib::v1::parse("x"));    // the old version, by name
}
// Output:
// default: v2
// explicit: v1
```

The point is mostly binary compatibility. The inline namespace's name becomes part of every mangled symbol (`mylib::v2::parse`), so code compiled against v1 and code compiled against v2 cannot be linked together by accident. Users can still write `mylib::parse` and get the current version. Standard libraries use the same technique: libstdc++'s `std::__cxx11` for the C++11 `std::string`, libc++'s `std::__1`. The ABI and Binary Compatibility topics cover this in depth.

C++17's nested definition shortens deep hierarchies: `namespace company::project::detail { }` instead of three nested blocks. C++20 allows `inline` in it, as in `namespace mylib::inline v2 { }`.

---

## Notes

- Put every library's names in a namespace named after the library. Keep implementation details in a nested `detail` namespace.
- Unnamed namespaces belong in `.cpp` files. In a header, use a named `detail` namespace instead.
- Never write `using namespace` at namespace scope in a header. In a `.cpp` file, prefer qualified names or using-declarations.
- Declare a type's operators and helper functions in the type's namespace, so argument-dependent lookup finds them.
- A namespace alias is local to its scope and costs nothing. Use it generously for long names.
- Inline namespaces version a library at the ABI level. The name users write stays the same while the mangled symbols change.
