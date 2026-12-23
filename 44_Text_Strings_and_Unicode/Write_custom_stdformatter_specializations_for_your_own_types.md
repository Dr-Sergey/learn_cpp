# Write custom std::formatter specializations for your own types

**Category:** Text Strings and Unicode  
**Standard:** C++20, C++23 (C++23 for range formatting and `std::print`)  
**Reference:** <https://en.cppreference.com/w/cpp/utility/format/formatter>  

---

## Topic Overview

`std::format`, `std::print` and `std::format_to` know how to format built-in types, strings, pointers, chrono types and (since C++23) ranges and tuples. To make your own type work with them, you specialize `std::formatter<T>`. A formatter has two jobs:

| Member | Job | Called |
| --- | --- | --- |
| `constexpr parse(format_parse_context&)` | Read the format spec after the `:` in `{:...}` and remember it | At compile time, when the format string is a literal |
| `format(const T&, format_context&) const` | Write the value to `ctx.out()` and return the end iterator | At run time |

Because `parse` runs during compilation for literal format strings, an invalid spec for your type is a *compile error*, just as `std::format("{:q}", 42)` is.

The easiest formatter reuses an existing one. Deriving from `std::formatter<double>` gives your type the full floating-point spec (`.2f`, `e`, width, alignment) for free:

```cpp
#include <format>
#include <iostream>

struct Point { double x, y; };

template <>
struct std::formatter<Point> : std::formatter<double> {
    // parse() is inherited: "{:.2f}" is parsed as a double spec
    auto format(const Point& p, std::format_context& ctx) const {
        ctx.advance_to(std::format_to(ctx.out(), "("));
        ctx.advance_to(std::formatter<double>::format(p.x, ctx));   // uses the spec
        ctx.advance_to(std::format_to(ctx.out(), ", "));
        ctx.advance_to(std::formatter<double>::format(p.y, ctx));
        return std::format_to(ctx.out(), ")");
    }
};

int main() {
    Point p{1.0, 2.5};
    std::cout << std::format("{}\n", p);
    std::cout << std::format("{:.2f}\n", p);
    std::cout << std::format("{:e}\n", p);
}
// Output:
// (1, 2.5)
// (1.00, 2.50)
// (1.000000e+00, 2.500000e+00)
```

`ctx.advance_to(it)` tells the context where the output now ends, so that the next call to `ctx.out()` continues from there. Call it whenever you write through an iterator and then hand the context to another formatter.

---

## Self-Assessment

### Q1: Format an enum by name, with width and alignment

For enums and other types that are "really a string", derive from `std::formatter<std::string_view>`. Width, fill and alignment then work automatically:

```cpp
#include <format>
#include <iostream>
#include <string_view>

enum class Level { debug, info, warning, error };

template <>
struct std::formatter<Level> : std::formatter<std::string_view> {
    auto format(Level lv, std::format_context& ctx) const {
        std::string_view name = "unknown";
        switch (lv) {
            case Level::debug:   name = "debug";   break;
            case Level::info:    name = "info";    break;
            case Level::warning: name = "warning"; break;
            case Level::error:   name = "error";   break;
        }
        return std::formatter<std::string_view>::format(name, ctx);
    }
};

int main() {
    std::cout << std::format("[{:<7}] disk almost full\n", Level::warning);
    std::cout << std::format("[{:^7}] started\n", Level::info);
    std::cout << std::format("[{:*>7}] crashed\n", Level::error);
}
// Output:
// [warning] disk almost full
// [ info  ] started
// [**error] crashed
```

Reusing the string formatter is better than formatting into a temporary `std::string` and printing that: no allocation, and every string option keeps working.

### Q2: Parse your own format spec and reject bad ones at compile time

When the spec is specific to your type, implement `parse` yourself. It receives the text after `:` up to the closing `}`, and must return an iterator to the `}`. Throwing `std::format_error` inside `parse` is how you report an error, and for a literal format string that becomes a compile error:

```cpp
#include <cmath>
#include <format>
#include <iostream>

struct Point { double x, y; };

template <>
struct std::formatter<Point> {
    bool polar = false;

    constexpr auto parse(std::format_parse_context& ctx) {
        auto it = ctx.begin();
        if (it != ctx.end() && (*it == 'p' || *it == 'c')) {
            polar = (*it == 'p');
            ++it;
        }
        if (it != ctx.end() && *it != '}')
            throw std::format_error("Point spec must be 'c' or 'p'");
        return it;
    }

    auto format(const Point& p, std::format_context& ctx) const {
        if (polar)
            return std::format_to(ctx.out(), "r={:.3f} theta={:.3f}",
                                  std::hypot(p.x, p.y), std::atan2(p.y, p.x));
        return std::format_to(ctx.out(), "({}, {})", p.x, p.y);
    }
};

int main() {
    Point p{3.0, 4.0};
    std::cout << std::format("{}\n", p);
    std::cout << std::format("{:c}\n", p);
    std::cout << std::format("{:p}\n", p);
    // std::format("{:x}", p);   // compile error: call to consteval function ...
    //                           // not a constant expression (format_error thrown)
}
// Output:
// (3, 4)
// (3, 4)
// r=5.000 theta=0.927
```

The format string is checked when it is a compile-time constant. If you build format strings at run time, use `std::vformat` (or C++26 `std::dynamic_format`, [which older libraries call `std::runtime_format`](../26_Standard_Library_New_Cpp23_26/Understand_compile-time_format_checking_with_stdbasic_format_string.md)), and the same `parse` then throws `std::format_error` at run time instead.

### Q3: Format containers of your type and check that a type is formattable

Once `std::formatter<Point>` exists, C++23 range formatting composes with it. A `std::vector<Point>` or `std::map<std::string, Point>` formats with no extra code, and the element spec can be passed through after a `:` in the range spec:

```cpp
#include <format>
#include <iostream>
#include <map>
#include <string>
#include <vector>

struct Point { double x, y; };

template <>
struct std::formatter<Point> : std::formatter<double> {
    template <class FormatContext>          // any context, not just std::format_context
    auto format(const Point& p, FormatContext& ctx) const {
        ctx.advance_to(std::format_to(ctx.out(), "("));
        ctx.advance_to(std::formatter<double>::format(p.x, ctx));
        ctx.advance_to(std::format_to(ctx.out(), ", "));
        ctx.advance_to(std::formatter<double>::format(p.y, ctx));
        return std::format_to(ctx.out(), ")");
    }
};

static_assert(std::formattable<Point, char>);   // C++23 concept

int main() {
    std::vector<Point> path{{0, 0}, {1.5, 2}, {3, 4.25}};
    std::map<std::string, Point> named{{"home", {1, 1}}, {"work", {5, 2}}};

    std::cout << std::format("{}\n", path);
    std::cout << std::format("{::.1f}\n", path);   // element spec after the second ':'
    std::cout << std::format("{}\n", named);
}
// Output:
// [(0, 0), (1.5, 2), (3, 4.25)]
// [(0.0, 0.0), (1.5, 2.0), (3.0, 4.2)]
// {"home": (1, 1), "work": (5, 2)}
```

This formatter's `format` is a template over the context type. `std::formattable`, and therefore range formatting, checks the formatter against an unspecified context type, so a `format` that only accepts `std::format_context&` makes `std::formattable<Point, char>` false and `std::format("{}", path)` fail to compile.

Note `4.25` printed as `4.2` with `.1f`: formatting rounds the exact binary value, with ties going to even. The `std::formattable` concept is useful in generic code and in `static_assert`s that document which types a logging API accepts.

---

## Notes

- `format` must be a `const` member function. C++23 requires it for a type to model `std::formattable`, and some libraries reject non-const formatters.
- Specialize `std::formatter` in namespace `std` (or with the qualified name, as above). Do not specialize it for types you do not own, such as `std::vector<int>`, since that may conflict with the library or other code.
- To support `wchar_t` output, template the specialization on the character type: `template <class CharT> struct std::formatter<Point, CharT>`.
- The `{fmt}` library uses the same design. Code written against `fmt::formatter` ports to `std::formatter` almost unchanged, and `fmt::format_as` is a shortcut that has no standard equivalent yet.
