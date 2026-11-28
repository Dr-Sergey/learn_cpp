# Understand the translation phases from preprocessing to linking

**Category:** Compilation Model and Linking  
**Standard:** C++98 (phases defined in [lex.phases])  
**Reference:** <https://en.cppreference.com/w/cpp/language/translation_phases>  

---

## Topic Overview

The standard describes how source text becomes a program as nine *translation phases*. Compilers merge and reorder them internally, but every observable behaviour must be as if they ran in this order:

| Phase | What happens | Visible consequence |
| --- | --- | --- |
| 1 | Source file bytes are mapped to characters | Source encoding matters (`/utf-8` on MSVC) |
| 2 | A backslash at the end of a line joins it with the next line | A `//` comment ending in `\` swallows the next line |
| 3 | Text is split into preprocessing tokens; comments become one space | Comments cannot hide inside tokens |
| 4 | Preprocessing: directives run, macros expand, `#include` files go through phases 1-4 | Headers are pasted in as text |
| 5 | Character and string literals are converted to the execution encoding | `"é"` becomes UTF-8 bytes (or not) here |
| 6 | Adjacent string literals are concatenated | `"abc" "def"` is `"abcdef"` |
| 7 | Tokens are parsed and analysed; the result is a *translation unit* | Syntax and type errors |
| 8 | Templates are instantiated as needed | Errors inside templates appear only for the types you use |
| 9 | Translation units and libraries are linked into a program | "Undefined reference" and "multiple definition" errors |

A *translation unit* is one `.cpp` file after phase 4: the file plus everything it includes, transitively. Phases 1-8 run independently for each translation unit. Only phase 9 sees the whole program. That single fact explains most of C++'s build model: why headers exist, why the One Definition Rule is needed, why templates usually live in headers, and why some mistakes are only caught by the linker.

Real toolchains map the phases onto separate tools, and you can stop after each:

```bash
clang++ -E main.cpp -o main.ii     # phases 1-6: preprocessed source
clang++ -S main.cpp -o main.s      # phases 1-8: assembly for this translation unit
clang++ -c main.cpp -o main.o      # ... assembled into an object file
clang++ main.o util.o -o app       # phase 9: link
clang++ -save-temps -c main.cpp    # keep all the intermediate files at once
```

---

## Self-Assessment

### Q1: Show two surprising effects of the early phases

Line splicing (phase 2) happens before comments are recognized (phase 3), so a comment that ends with a backslash continues onto the next line. String concatenation (phase 6) happens before parsing, so adjacent literals, including ones produced by macros, merge into one:

```cpp
#include <cstdio>

#define APP "demo"
#define VERSION "1.4"

int main() {
    int x = 1;
    // Windows path in a comment: C:\temp\
    x = x + 1;                    // spliced into the comment above: never runs

    const char* banner = APP " v" VERSION " (" __DATE__ ")";   // one literal
    std::printf("x = %d\n", x);
    std::printf("%.9s\n", banner);
}
// Output:
// x = 1
// demo v1.4
```

GCC and Clang warn about the comment with `-Wcomment` (part of `-Wall`). The concatenation is what makes `__FILE__ ":" "msg"` idioms and the `PRIu64` format macros from `<cinttypes>` work.

### Q2: Why does a 20-line `.cpp` file take seconds to compile?

Because phase 4 pastes every included header into the translation unit, and phase 7 must parse all of it. A small file that includes `<iostream>`, `<vector>`, `<string>` and `<algorithm>` typically becomes tens of thousands of lines after preprocessing, and including a large framework can reach hundreds of thousands. You can measure it directly:

```bash
$ echo '#include <iostream>
int main() { std::cout << "hi\n"; }' > hello.cpp
$ clang++ -std=c++23 -E hello.cpp | wc -l
# about 43,600 lines with GCC 11's libstdc++, about 106,000 with the MSVC standard library
```

And every translation unit that includes the same headers parses them again. That repeated work is what precompiled headers, `-ftime-trace` analysis, forward declarations and C++20 modules each attack in a different way.

### Q3: What does phase 8 mean for where templates are defined?

A template is only a pattern. Code is generated when phase 8 instantiates it for specific arguments, and that can only happen in a translation unit where the full definition is visible. If a template is declared in a header but defined in `util.cpp`, other translation units can only emit *calls* to `max_of<int>`. No translation unit instantiates it unless `util.cpp` happens to use it with `int`, and the program fails at phase 9:

<!-- compile: fragment: three files shown together -->
```cpp
// util.h
template <class T> T max_of(const T* p, int n);   // declaration only

// util.cpp
#include "util.h"
template <class T> T max_of(const T* p, int n) {  // definition hidden here
    T m = p[0];
    for (int i = 1; i < n; ++i) if (p[i] > m) m = p[i];
    return m;
}

// main.cpp
#include "util.h"
int main() { int a[] = {3, 9, 4}; return max_of(a, 3); }
// link error: undefined reference to `int max_of<int>(int const*, int)'
```

The usual fix is to define templates in headers. The alternative, when the set of types is known, is to keep the definition in `util.cpp` and add *explicit instantiations* there, such as `template int max_of<int>(const int*, int);`, which force the code to be generated in that translation unit.

---

## Notes

- Use `-E` (or `/P` on MSVC) whenever a macro does something unexpected. The preprocessed output shows exactly what the compiler parsed.
- `__FILE__`, `__LINE__` and `__DATE__` are expanded in phase 4, per translation unit. `std::source_location` (C++20) gives the same information without macros.
- Trigraphs (`??/` for `\`) were part of phase 1 until C++17 removed them. Old code occasionally still contains them inside string literals.
- Phase 9 includes *all* object files and libraries, so the order and set of libraries on the link line can change the program. See the topic on static and shared libraries.
