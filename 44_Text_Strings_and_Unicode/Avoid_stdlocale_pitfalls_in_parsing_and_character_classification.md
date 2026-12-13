# Avoid std::locale pitfalls in parsing and character classification

**Category:** Text Strings and Unicode  
**Standard:** C++98, C++17, C++20 (C++17 for `<charconv>`, C++20 for `std::format`)  
**Reference:** <https://en.cppreference.com/w/cpp/locale/locale>  

---

## Topic Overview

A locale bundles culture-specific rules: the decimal separator, digit grouping, which characters count as letters, how to compare strings, and more. C++ has two locale systems, and both can change your program's behaviour far from where they were set:

| System | Set with | Affects |
| --- | --- | --- |
| C locale | `std::setlocale(LC_ALL, ...)` | `printf`/`scanf`, `strtod`/`atof`, `std::stod`/`std::to_string`, `isalpha` and friends from `<cctype>` |
| C++ locale | `std::locale::global(...)`, `stream.imbue(...)` | Streams created afterwards, `std::isalpha(c, loc)`, `std::regex`, `std::format` with the `L` option |

`std::locale::global` also calls `setlocale` for named locales, so one call can change both. Everything starts in the "C" locale (`.` as the decimal point, no grouping, ASCII classification), which is why the bugs only appear on a user's machine with a different setting, or after some library changes the global locale.

The locale-independent tools are the safe default for data formats (JSON, CSV, config files, protocols):

| Need | Locale-dependent | Locale-independent |
| --- | --- | --- |
| Number to text | `std::to_string`, `printf`, `ostream <<` | `std::to_chars`, `std::format("{}")` |
| Text to number | `std::stod`, `strtod`, `istream >>` | `std::from_chars` |
| Classify ASCII | `std::isalpha(ch)` | A simple range check, e.g. `c >= 'a' && c <= 'z'` |

Use locale-aware formatting only for text meant for humans, and pass the locale explicitly.

---

## Self-Assessment

### Q1: Why can `std::tolower(c)` be undefined behaviour, and what is the fix?

The `<cctype>` functions take an `int` that must be representable as `unsigned char` or equal `EOF`. Where `char` is signed (x86 Windows and Linux), every byte above `0x7F`, which includes every byte of a non-ASCII UTF-8 character, becomes a negative `int`, and passing it is undefined behaviour. Some C libraries index a table with it and read out of bounds:

```cpp
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>

// Correct: convert through unsigned char first.
char ascii_lower(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

int main() {
    std::string s = "HELLO Caf\xC3\x89";     // ends with UTF-8 for capital E-acute
    // std::transform(s.begin(), s.end(), s.begin(), ::tolower);   // UB on 0xC3 and 0x89
    std::transform(s.begin(), s.end(), s.begin(), ascii_lower);
    for (unsigned char c : s) std::printf("%02X ", c);
    std::printf("\n");
}
// Output (in the default "C" locale):
// 68 65 6C 6C 6F 20 63 61 66 C3 89
```

The ASCII letters are lowered and the UTF-8 bytes pass through unchanged, which is correct in the "C" locale but still does not lowercase the "É". Under a single-byte locale such as Latin-1, `tolower` could also rewrite those bytes individually and corrupt the UTF-8. Real case mapping of Unicode text needs a Unicode library.

### Q2: Show how an imbued locale changes number formatting and parsing

Here a custom `numpunct` facet stands in for a German-style locale (comma decimal point, dot thousands separator). Using a facet instead of a named locale like `"de_DE.UTF-8"` keeps the example portable, since locale names differ between systems and may not be installed:

```cpp
#include <charconv>
#include <format>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>

struct comma_decimal : std::numpunct<char> {
    char do_decimal_point() const override { return ','; }
    char do_thousands_sep() const override { return '.'; }
    std::string do_grouping() const override { return "\3"; }
};

int main() {
    std::locale german_like(std::locale::classic(), new comma_decimal);

    std::ostringstream out;
    out.imbue(german_like);
    out << std::fixed << std::setprecision(1) << 1234567.5;
    std::cout << "stream:        " << out.str() << '\n';

    std::cout << "format {}:     " << std::format("{}", 1234567.5) << '\n';
    std::cout << "format {:L}:   " << std::format(german_like, "{:L}", 1234567.5) << '\n';

    std::istringstream in("3,25");
    in.imbue(german_like);
    double parsed = 0;
    in >> parsed;
    std::cout << "stream parse:  " << parsed << '\n';

    double fc = 0;
    const char text[] = "3,25";
    auto [ptr, ec] = std::from_chars(text, text + 4, fc);
    std::cout << "from_chars:    " << fc << " (stopped after " << (ptr - text) << " chars)\n";
}
// Output:
// stream:        1.234.567,5
// format {}:     1234567.5
// format {:L}:   1.234.567,5
// stream parse:  3.25
// from_chars:    3 (stopped after 1 chars)
```

The stream parses `"3,25"` as 3.25 because it uses the comma rule, while `from_chars` always uses `.` and stops at the comma. That is exactly what you want for a file format, and exactly wrong for parsing what a German user typed into a form. Decide which one each piece of text is.

### Q3: What goes wrong when a library calls `std::locale::global`?

The global locale is process-wide mutable state. If any component changes it (a GUI toolkit, a plugin, `std::locale::global(std::locale(""))` to "use the user's settings"), then:

- every stream created afterwards formats numbers with the new rules, so a JSON or CSV writer starts emitting `1,5` instead of `1.5`;
- `std::stod`, `atof` and `printf` follow the C locale that `locale::global` also changed, so config parsing breaks in some countries only;
- calling `setlocale` while other threads use locale-dependent functions is a data race.

Defensive habits:

1. Never change the global locale in library code.
2. For data formats, use `to_chars`/`from_chars`/`std::format` without `L`. They ignore every locale.
3. If you must use streams for data, `imbue(std::locale::classic())` on each one.
4. For user-facing text, pass a locale explicitly (`std::format(loc, "{:L}", x)`) instead of relying on the global one.

---

## Notes

- `std::locale("")` means "the user's environment settings". The names of specific locales (`"de_DE.UTF-8"` on Linux, `"de-DE"` on Windows) are not portable, and constructing a missing one throws `std::runtime_error`.
- `std::regex` uses the locale of its `regex_traits` for character classes like `[[:alpha:]]`.
- Locale facets in `std::` work one `char` (or `wchar_t`) at a time, so they cannot classify multi-byte UTF-8 characters. That is a limitation of the design, not of any particular locale.
- `std::isspace` and friends in the "C" locale are safe for ASCII parsing, as long as you pass `unsigned char` values.
