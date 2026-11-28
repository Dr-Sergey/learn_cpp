# Diagnose linker errors: undefined reference, multiple definition, and ODR violations

**Category:** Compilation Model and Linking  
**Standard:** Not version-specific  
**Reference:** <https://en.cppreference.com/w/cpp/language/definition>  

---

## Topic Overview

The linker sees the program as a set of *symbols*. Each object file defines some and refers to others, and the linker's job is to connect every reference to exactly one definition. Its errors come in two kinds, with different wording per toolchain:

| Problem | GNU ld / gold | LLVM lld | MSVC link.exe |
| --- | --- | --- | --- |
| No definition found | `undefined reference to 'foo()'` | `undefined symbol: foo()` | `LNK2019: unresolved external symbol` |
| More than one definition | `multiple definition of 'foo()'` | `duplicate symbol: foo()` | `LNK2005: ... already defined` |

A third problem is worse because it is usually *not* reported: an **ODR violation**, where two translation units contain different definitions of the same inline function, class or template. The linker keeps one copy and discards the rest without comparing them, so some callers silently run code that differs from what they were compiled against.

### Common causes of "undefined reference"

| Cause | Typical message clue | Fix |
| --- | --- | --- |
| Function declared, never defined | The exact name you wrote | Define it, or remove the call |
| Object file or library not on the link line | Symbols from one `.cpp` or library | Add it (`target_link_libraries` in CMake) |
| Library listed before the code that needs it | Only with static libraries on GNU ld | Put dependents first, or use `--start-group` |
| C function called without `extern "C"` | Mangled name like `_Z3foov` for a C function | Wrap the C header's declarations in `extern "C"` |
| Template defined in a `.cpp` | `undefined reference to 'T f<int>(...)'` | Define in the header, or instantiate explicitly |
| No definition of a class's first non-inline virtual function | `undefined reference to 'vtable for X'` | Define that function (the "key function") |
| Mismatched ABI settings between objects | `std::__cxx11::basic_string` vs `std::basic_string` in the name | Rebuild everything with the same flags |

### Common causes of "multiple definition"

- A non-`inline` function defined in a header that two `.cpp` files include.
- A global variable defined (not just declared) in a header: `int counter = 0;` in `globals.h`. Use `inline int counter = 0;` (C++17) or `extern` in the header plus one definition in a `.cpp`.
- The same source file compiled twice into the link (for example, listed in two CMake targets that both get linked).

---

## Self-Assessment

### Q1: Decode "undefined reference to vtable for Widget"

This message names no function you wrote, which makes it confusing. GCC and Clang emit a class's vtable in the translation unit that defines its *key function*: the first virtual function that is neither pure nor defined inline in the class. If that function is declared but never defined, no translation unit emits the vtable, and every constructor, which stores the vtable pointer, fails to link:

<!-- compile: fragment: linker error example -->
```cpp
// widget.h
struct Widget {
    virtual ~Widget();          // key function: first non-inline virtual
    virtual void draw();
};

// widget.cpp
#include "widget.h"
void Widget::draw() {}
// Widget::~Widget() was never defined, so no vtable is emitted anywhere:
//   undefined reference to `vtable for Widget'
//   undefined reference to `Widget::~Widget()'
```

Fix it by defining the missing virtual function, or `= default` the destructor in the `.cpp`. MSVC uses different rules (it emits vtables where constructors are used), so the same mistake shows up there as an unresolved destructor instead.

### Q2: Find which object or library is supposed to define a symbol

The symbol tools answer "who defines this?" and "who needs this?" directly:

```bash
# Demangled list of symbols. T = defined in text, U = undefined (needed), W = weak
nm -C util.o
nm -C --defined-only libgeometry.a | grep area
nm -C -u main.o                       # everything main.o expects someone else to define

c++filt _ZN8Geometry4areaEv           # -> Geometry::area()

# Ask GNU ld or lld to report every file that references or defines a symbol
g++ main.o -L. -lgeometry -Wl,--trace-symbol=_ZN8Geometry4areaEv

# MSVC equivalents
dumpbin /symbols util.obj | findstr area
undname ?area@Geometry@@QEAANXZ
```

The most common discovery is a mangled-name mismatch: the definition exists but with a different signature (`const` missing, `long` vs `int`, a different namespace), so it is a different symbol.

### Q3: Detect ODR violations the linker ignores

Two translation units each define `struct Config` (or an inline function) differently, which happens with conflicting header versions or macros that change a struct's layout. The program links cleanly and then misbehaves. Several tools can catch it:

```bash
# GCC with link-time optimization warns about mismatched types across units
g++ -O2 -flto -Wodr a.cpp b.cpp -o app

# AddressSanitizer reports globals defined with different sizes
clang++ -fsanitize=address a.cpp b.cpp -o app
ASAN_OPTIONS=detect_odr_violation=2 ./app

# Gold and lld can compare debug info for one-definition violations
g++ -g -fuse-ld=gold -Wl,--detect-odr-violations a.cpp b.cpp
```

Prevention works better than detection: give every type one header that every user includes, never let preprocessor settings (`NDEBUG`, feature macros, packing pragmas) change a class layout, and put file-local helpers in unnamed namespaces so they cannot collide with someone else's helper of the same name.

---

## Notes

- Read the *first* linker error. Later ones are often consequences of the same missing object or library.
- `-Wl,--no-undefined` makes shared libraries fail to link when they have unresolved symbols, instead of failing later when they are loaded.
- `static` and unnamed-namespace functions have internal linkage. Two of them with the same name in different files never conflict, and never ODR-violate.
- An "undefined reference" to a function you *did* define often means the definition is in a translation unit compiled with different macros or namespaces. Check the mangled names with `nm`.
