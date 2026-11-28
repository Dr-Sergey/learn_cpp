# Serialize floating-point values without losing precision

**Category:** Serialization and Data Formats  
**Standard:** C++17  
**Reference:** <https://en.cppreference.com/w/cpp/utility/to_chars>  

---

## Topic Overview

Writing a `double` as text and reading it back should give the same `double`. With the most common ways of printing it does not: `std::ostream` and `printf("%g")` default to 6 significant digits, and a `double` needs up to 17. The value that comes back is a different number, and the difference is silent. Configuration files, JSON payloads, CSV exports and test fixtures all suffer from it.

The rules for exact text round trips:

| Approach | Round-trips? | Notes |
| --- | --- | --- |
| `os << d`, `%g` (6 digits) | No | Loses everything past 6 significant digits |
| `std::setprecision(17)`, `%.17g` | Yes | `max_digits10` digits always suffice, but print noise: `0.10000000000000001` |
| `std::to_chars(first, last, d)` | Yes | **Shortest** string that round-trips: `0.1`. Locale-independent, no allocation |
| `std::format("{}", d)` | Yes | Same shortest round-trip rule as `to_chars` |
| `%a`, `std::hexfloat` | Yes | Exact binary representation: `0x1.999999999999ap-4`. Not human-friendly |

`std::numeric_limits<double>::max_digits10` (17) is the number of significant decimal digits that guarantees a round trip. `digits10` (15) is the opposite guarantee: how many decimal digits survive a trip *through* a `double`. Mixing them up is a classic bug.

For reading, `std::from_chars` is the counterpart: locale-independent, non-allocating, and correctly rounded. `std::stod` and `strtod` also round correctly, but they depend on the C locale, so a German locale's decimal comma can break them.

---

## Self-Assessment

### Q1: Show which formatting choices lose information

```cpp
#include <charconv>
#include <cstdio>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

double parse(const std::string& s) {
    double d = 0;
    std::from_chars(s.data(), s.data() + s.size(), d);
    return d;
}

std::string with_stream(double d) {          // default stream formatting: 6 digits
    std::ostringstream os;
    os << d;
    return os.str();
}

std::string with_to_chars(double d) {        // shortest string that round-trips
    char buf[32];
    auto r = std::to_chars(buf, buf + sizeof buf, d);
    return std::string(buf, r.ptr);
}

int main() {
    const double values[] = {0.1, 1.0 / 3.0, 123456789.123, 0.1 + 0.2, 1e21};
    for (double d : values) {
        std::string a = with_stream(d), b = with_to_chars(d);
        std::printf("%-24s stream: %-12s %-5s  to_chars: %-22s %s\n",
                    with_to_chars(d).c_str(), a.c_str(), parse(a) == d ? "ok" : "LOST",
                    b.c_str(), parse(b) == d ? "ok" : "LOST");
    }
    std::printf("max_digits10 = %d, digits10 = %d\n",
                std::numeric_limits<double>::max_digits10, std::numeric_limits<double>::digits10);
    std::printf("%%.17g of 0.1 = %.17g\n", 0.1);
    std::printf("%%a of 0.1    = %a\n", 0.1);
}
```

Output (identical with GCC 11 on Linux and clang 19 with the MSVC STL):

```text
0.1                      stream: 0.1          ok     to_chars: 0.1                    ok
0.3333333333333333       stream: 0.333333     LOST   to_chars: 0.3333333333333333     ok
123456789.123            stream: 1.23457e+08  LOST   to_chars: 123456789.123          ok
0.30000000000000004      stream: 0.3          LOST   to_chars: 0.30000000000000004    ok
1e+21                    stream: 1e+21        ok     to_chars: 1e+21                  ok
max_digits10 = 17, digits10 = 15
%.17g of 0.1 = 0.10000000000000001
%a of 0.1    = 0x1.999999999999ap-4
```

The stream output looks fine for `0.1` and silently changes three of the five values. `0.1 + 0.2` is the instructive one: the stream prints `0.3`, which reads back as a *different* double from the one that was written, so a test comparing written and re-read values fails for no visible reason. `to_chars` prints `0.30000000000000004`, the shortest string that identifies that exact double. `%.17g` also round-trips, but prints 17 digits even when fewer would do, as the `0.1` line shows.

### Q2: How do you choose between shortest decimal, `max_digits10`, and hex floats?

- **Shortest decimal (`to_chars`, `std::format("{}")`)**: the default for anything humans read or other programs parse: JSON, CSV, config files, logs. It round-trips and produces the "expected" text for values like `0.1`. Both are available in C++17/C++20 standard libraries, including GCC 11.
- **`max_digits10` with streams or printf**: when you are stuck with `iostream` or `printf`, for example in older code bases. Set `os << std::setprecision(std::numeric_limits<double>::max_digits10)` and accept the noisy digits.
- **Hex floats (`%a`, `std::hexfloat`, `std::chars_format::hex`)**: when you need exact, unambiguous bits and do not care about readability: golden test files for numerical code, bug reports about a specific value, or communicating with tools that parse C99 hex float literals. Every hex float is an exact binary value, so there is no rounding at all on either side.

For binary formats the question disappears: store the 8 bytes of the IEEE 754 representation (with a defined byte order), for example via `std::bit_cast<std::uint64_t>(d)`.

### Q3: How should a text format handle NaN, infinity and negative zero?

`to_chars` and `from_chars` handle the special values, but many formats have no syntax for them. JSON, for example, has no NaN or infinity:

```cpp
#include <charconv>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <system_error>

std::string to_text(double d) {
    char buf[32];
    auto r = std::to_chars(buf, buf + sizeof buf, d);
    return std::string(buf, r.ptr);
}

void parse(const char* s) {
    double d = 0;
    auto [ptr, ec] = std::from_chars(s, s + std::char_traits<char>::length(s), d);
    if (ec != std::errc{})
        std::printf("from_chars(\"%s\"): error\n", s);
    else
        std::printf("from_chars(\"%s\"): %s, signbit=%d\n", s, to_text(d).c_str(), std::signbit(d));
}

int main() {
    const double values[] = {std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity(), -0.0};
    for (double d : values) std::printf("to_chars: %s\n", to_text(d).c_str());
    for (const char* s : {"nan", "inf", "-inf", "-0", "Infinity", "1e999"}) parse(s);
}
```

Output (identical on both platforms):

```text
to_chars: nan
to_chars: inf
to_chars: -inf
to_chars: -0
from_chars("nan"): nan, signbit=0
from_chars("inf"): inf, signbit=0
from_chars("-inf"): -inf, signbit=1
from_chars("-0"): -0, signbit=1
from_chars("Infinity"): inf, signbit=0
from_chars("1e999"): error
```

Decide the policy per format and write it down:

- **Negative zero** survives as `-0`, and comparisons treat it as equal to `0`, so it is easy to lose without noticing. Keep it if the sign matters (it does for `1/x` and `atan2`).
- **NaN and infinity** have no JSON representation. The usual choices are to reject them when writing (the strict choice), to write `null` (lossy), or to write a string such as `"NaN"` that both sides agree on. Do not emit bare `nan`: it is not valid JSON and many parsers reject the whole document.
- **Out-of-range input** such as `1e999` is reported by `from_chars` as `std::errc::result_out_of_range`, not silently turned into infinity, so the reader can decide.

`printf` is not a portable way to write the special values: for a NaN and its negation, `printf("%f %f", n, -n)` printed `nan -nan(ind)` with the MSVC C runtime and `nan -nan` with glibc. `to_chars` prints the same text on every implementation.

---

## Notes

- Floating-point `to_chars`/`from_chars` need a recent library: they are in libstdc++ since GCC 11 and the MSVC STL since VS 2019 16.4, while libc++ added them much later. Check `__cpp_lib_to_chars >= 201611L`; on older libraries, `%.17g` with `strtod` is the fallback.
- For `float`, `max_digits10` is 9. Writing a `float` with `double` precision and parsing it back as `double` does *not* give the original `float` value back unless you convert back to `float`.
- Shortest round-trip printing is what Python's `repr`, JavaScript and Java do, so text produced by `to_chars` matches what most other languages print for the same value.
- Use the same type on both ends: a value written from a `double` and read into a `float` is rounded twice.
