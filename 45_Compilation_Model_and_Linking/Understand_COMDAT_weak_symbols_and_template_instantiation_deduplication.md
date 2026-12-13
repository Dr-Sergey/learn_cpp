# Understand COMDAT, weak symbols, and template instantiation deduplication

**Category:** Compilation Model and Linking  
**Standard:** C++98, C++17 (C++17 for `inline` variables)  
**Reference:** <https://en.cppreference.com/w/cpp/language/inline>  

---

## Topic Overview

The One Definition Rule allows some entities to be *defined in every translation unit that uses them*, as long as all the definitions are identical:

- `inline` functions, including member functions defined inside a class
- function templates and members of class templates
- `inline` variables (C++17) and static data members of class templates
- class definitions themselves (which generate no code, but may generate vtables and type info)

Each translation unit compiles its own copy. If `std::vector<int>::push_back` is used in 200 files, 200 object files contain its machine code. Something must reduce that to one copy in the final program, and must keep `inline` variables and function-local statics as one shared object.

The mechanism is a *COMDAT* section (ELF section groups on Linux, COMDAT sections in COFF on Windows). The compiler puts each such entity in its own section, tagged with a key (usually the mangled name). The linker keeps the first section with a given key and discards the rest, **without comparing their contents**. In symbol tables these definitions show up as *weak* or *unique* symbols, which means "a duplicate definition is not an error". Here is GCC's output for a file that uses an inline function, a template and an inline variable:

```bash
$ nm -C a.o
0000000000000000 W instance_counter()         # W: weak function (inline)
0000000000000000 W int square<int>(int)       # W: weak function (template instantiation)
0000000000000026 T compute()                  # T: strong, ordinary function
0000000000000000 u instance_counter()::n      # u: GNU unique object (static local)
0000000000000000 u g_calls                    # u: GNU unique object (C++17 inline variable)
```

`u` is a GNU extension that the dynamic loader also keeps unique across shared libraries. Compilers that do not use it emit such variables as weak objects (`V`).

Because the copies are thrown away rather than checked, an ODR violation (two different definitions of the "same" inline function) produces no error. Whichever copy the linker kept wins, everywhere.

---

## Self-Assessment

### Q1: Show that one inline variable and one function-local static exist across translation units

Both translation units below include the same header. The `inline` variable and the `static` local inside the inline function each exist once in the program, because the linker merged the COMDAT copies:

<!-- compile: fragment: three files shown together -->
```cpp
// counter.h
#pragma once
inline int g_calls = 0;                       // C++17: one object program-wide
inline int& instance_counter() {
    static int n = 0;                         // one object, even though the
    return n;                                 // function is compiled in every TU
}

// a.cpp
#include "counter.h"
void from_a() { ++g_calls; ++instance_counter(); }

// main.cpp
#include <cstdio>
#include "counter.h"
void from_a();
int main() {
    from_a(); from_a();
    ++g_calls; ++instance_counter();
    std::printf("g_calls=%d counter=%d\n", g_calls, instance_counter());
}
// Output:
// g_calls=3 counter=3
```

If `g_calls` were declared `static` instead of `inline`, each translation unit would have its own private copy, and `main` would print `g_calls=1`. Before C++17, a header-defined global like this needed an `extern` declaration and one definition in a single `.cpp` file.

### Q2: Reduce duplicate instantiations at compile time with `extern template`

COMDAT folding removes duplicates at *link* time, but every translation unit still pays to instantiate and optimize the template. For a heavy template used with a known set of arguments, `extern template` tells other translation units not to instantiate it, and one `.cpp` provides the instantiation:

<!-- compile: fragment: header and source file -->
```cpp
// matrix.h
template <class T> class Matrix { /* large member functions defined here */ };
extern template class Matrix<double>;   // "someone else instantiates this"

// matrix.cpp
#include "matrix.h"
template class Matrix<double>;          // explicit instantiation definition: the one copy
```

Translation units that include `matrix.h` still see the full template, so they can use `Matrix<float>` normally, but for `Matrix<double>` they only emit calls. The standard library uses this technique for `std::basic_string<char>`, so including `<string>` does not recompile all of `std::string` in every file. Inline functions can still be inlined where the optimizer wants. `extern template` only suppresses the out-of-line copies.

### Q3: What is identical code folding, and why can it surprise you?

Different templates often compile to identical machine code. `std::vector<int*>::size()` and `std::vector<char*>::size()` are byte-for-byte the same. *Identical Code Folding* (ICF) is a linker optimization that merges such functions even though they have different names:

```bash
clang++ -ffunction-sections -fuse-ld=lld -Wl,--icf=all ...    # lld (gold has --icf too)
cl /O2 ... /link /OPT:ICF                                       # MSVC (default in release)
```

It often shrinks template-heavy binaries by 5-15%. The surprise is that two different functions can end up with the *same address*, so `&f == &g` may be true. Code that uses function pointers as unique keys (for example, type IDs built from the address of a template function) breaks. `--icf=safe` in lld and gold only merges functions whose address is never taken, which keeps that property. In stack traces from an ICF-optimized binary, a frame may show the name of a different but identical function.

---

## Notes

- `-ffunction-sections -fdata-sections` with `-Wl,--gc-sections` lets the linker drop functions and data that nothing references. That is a different optimization from COMDAT folding, but often enabled together.
- A non-inline function defined in a header is *not* in a COMDAT. Including it twice is a "multiple definition" error, which is the linker protecting you.
- Users can create weak symbols with `__attribute__((weak))` (GCC/Clang), most often to provide a default implementation that another object file can override.
- Class templates' static data members and vtables of classes without a key function are also emitted as COMDATs, so they follow the same "keep one, don't compare" rule.
