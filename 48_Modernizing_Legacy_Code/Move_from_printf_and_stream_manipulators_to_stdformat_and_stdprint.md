# Move from `printf` and stream manipulators to `std::format` and `std::print`

**Category:** Modernizing Legacy Code  
**Standard:** C++20, C++23  
**Reference:** <https://en.cppreference.com/w/cpp/utility/format/spec>  

---

## Topic Overview

`printf` believes its format string. If the string and the arguments don't match, the behavior is undefined, and the compiler only notices when it sees both. Streams are type-safe, but every manipulator changes a global object, and the text ends up in pieces between the `<<`. `std::format` (C++20) and `std::print` (C++23) check the format string at compile time, know the type of each argument, and keep no state.

| Old code | New code |
| --- | --- |
| `printf("...\n", ...)`, `fprintf(stderr, ...)` | `std::println(...)`, `std::println(stderr, ...)` |
| `sprintf` or a `std::ostringstream` to build a text | `std::format` |
| `snprintf` into a fixed buffer | `std::format_to_n`, and add the `'\0'` yourself |
| `std::cout << std::setw(8) << x` | `std::print("{:8}", x)` |
| Your own `log(const char* format, ...)` | A function template with a `std::format_string` parameter (Q3) |

The syntax is easy. The risk is output that changes a little: a report that another program reads, or a log file that a script searches. So do it in this order:

1. **Pin the output** with a [golden-master test](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md).
2. **Let the compiler check the old calls first.** GCC and Clang check `printf` with `-Wformat`, which is part of `-Wall`. Your own `printf`-like functions need an attribute (Q3). A call that is wrong today can't be translated.
3. **Convert the `printf` calls with a tool.** `clang-tidy --fix` with `modernize-use-std-print` rewrites them, one file at a time.
4. **Convert the stream code by hand**, a whole function at a time (Q2).

For the features themselves, see the topics on [`std::format`](../09_Standard_Library_Utilities/Use_stdformat_C++20_for_type-safe_string_formatting.md) and [`std::print`](../09_Standard_Library_Utilities/Use_stdprint_and_stdprintln_C++23_for_formatted_output.md). [Part 3 of the ledger project](Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md) applies them to a whole report.

---

## Self-Assessment

### Q1: Which translations look right and print something else?

This program prints each value three ways: with `printf`, with the `std::format` string that first comes to mind, and with the one that gives the same text:

```cpp
#include <cstdio>
#include <format>
#include <iostream>
#include <string>
#include <string_view>

std::string cell(std::string_view spec, std::string_view text) { return std::format("{:<6} [{}]", spec, text); }

// Prints a value with printf, with the obvious std::format string, and with the right one.
template <class T, class U>
void compare(const char* old_spec, std::string_view obvious, std::string_view right, T value, U right_value) {
    char old_text[32];
    std::snprintf(old_text, sizeof old_text, old_spec, value);
    const std::string obvious_text = std::vformat(obvious, std::make_format_args(value));
    const std::string right_text = std::vformat(right, std::make_format_args(right_value));
    std::cout << std::format("{:<22}{:<20}{:<22}{}\n", cell(old_spec, old_text), cell(obvious, obvious_text),
                             cell(right, right_text), right_text != old_text ? "BUG" : obvious_text == old_text ? "" : "differs");
}
template <class T>
void compare(const char* old_spec, std::string_view obvious, std::string_view right, T value) {
    compare(old_spec, obvious, right, value, value);
}

int main() {
    std::cout << std::format("{:<22}{:<20}{}\n", "printf", "obvious", "right");
    compare("%5d", "{:5}", "{:5}", 42);
    compare("%05d", "{:05}", "{:05}", 42);
    compare("%.2f", "{:.2f}", "{:.2f}", 2.5);
    compare("%-5s", "{:5}", "{:5}", "ab");
    compare("%5s", "{:5}", "{:>5}", "ab");
    compare("%f", "{}", "{:f}", 2.5);
    compare("%g", "{}", "{:g}", 1234567.0);
    compare("%d", "{}", "{:d}", true);
    compare("%d", "{}", "{:d}", 'A');
    compare("%c", "{}", "{:c}", 65);
    compare("%x", "{:x}", "{:x}", -1, static_cast<unsigned>(-1));
}
// Output:
// printf                obvious             right
// %5d    [   42]        {:5}   [   42]      {:5}   [   42]
// %05d   [00042]        {:05}  [00042]      {:05}  [00042]
// %.2f   [2.50]         {:.2f} [2.50]       {:.2f} [2.50]
// %-5s   [ab   ]        {:5}   [ab   ]      {:5}   [ab   ]
// %5s    [   ab]        {:5}   [ab   ]      {:>5}  [   ab]        differs
// %f     [2.500000]     {}     [2.5]        {:f}   [2.500000]     differs
// %g     [1.23457e+06]  {}     [1234567]    {:g}   [1.23457e+06]  differs
// %d     [1]            {}     [true]       {:d}   [1]            differs
// %d     [65]           {}     [A]          {:d}   [65]           differs
// %c     [A]            {}     [65]         {:c}   [A]            differs
// %x     [ffffffff]     {:x}   [-1]         {:x}   [ffffffff]     differs
```

The differences have three causes:

- **Alignment.** `printf` aligns everything to the right. `std::format` aligns numbers to the right and text to the left. So `%5s` needs `{:>5}`, and `%-5s` needs nothing.
- **`{}` follows the type.** A `bool` prints as `true`, a `char` as a character, and a `double` in the shortest form that reads back as the same number. `printf` sees only an `int` or a `double`. If the output has to stay the same, say which form you want: `{:d}`, `{:c}`, `{:f}`, `{:g}`.
- **`{:x}` keeps the sign.** `%x` reinterprets a negative number as `unsigned`. Convert it yourself before you format it.

`clang-tidy` gets most of these right. It writes `{:>5}`, `{:f}` and `{:d}` where they are needed. The signs are the exception: `printf("%u", count)` with an `int` becomes `{}`, which prints negative numbers with a minus. The option `modernize-use-std-print.StrictMode` adds a cast there. In version 19, it doesn't add one for `%x`.

Two more things don't show up in a table:

- **Null pointers.** `printf("%s", name)` with a null `name` is undefined, but the C libraries of GNU and Microsoft print `(null)`. `std::format` has the same rule and no such mercy: in a test with Microsoft's library, the program ended at that call. Check pointers before you convert the call.
- **Enums.** `%d` accepts an `enum`. `std::format` has no formatter for one and doesn't compile. Use `std::to_underlying` (C++23), or write a [`std::formatter` for your type](../44_Text_Strings_and_Unicode/Write_custom_stdformatter_specializations_for_your_own_types.md).

### Q2: What can change when you convert stream output?

Manipulators such as `std::hex`, `std::setfill` and `std::setprecision` stay in effect until something changes them back. `std::setw` is the only common one that doesn't. So a function can depend on what another one left behind:

```cpp
#include <format>
#include <iomanip>
#include <iostream>

namespace before {
void show_address(unsigned address) { std::cout << "address 0x" << std::hex << std::setfill('0') << std::setw(6) << address << "\n"; }
void show_retries(int retries) { std::cout << "retries " << std::setw(4) << retries << "\n"; }
}

namespace converted {
void show_address(unsigned address) { std::cout << std::format("address 0x{:06x}\n", address); }
void show_retries(int retries) { std::cout << "retries " << std::setw(4) << retries << "\n"; }    // not converted yet
}

int main() {
    std::cout << "before:\n";
    before::show_retries(10);
    before::show_address(4096);
    before::show_retries(10);

    std::cout << std::dec << std::setfill(' ') << "converted:\n";
    converted::show_retries(10);
    converted::show_address(4096);
    converted::show_retries(10);
}
// Output:
// before:
// retries   10
// address 0x001000
// retries 000a
// converted:
// retries   10
// address 0x001000
// retries   10
```

The old `show_address` left `hex` and a fill character on `std::cout`. After it had run, `show_retries` printed ten as `000a`. The conversion of `show_address` changes the output of a function that nobody touched. Here that's a bug fixed. In a file format, it can be the opposite: some reader expects those digits. When the golden master reports a difference in code that you didn't change, look for a manipulator that is gone.

Three more differences to watch for:

- **Small integers.** `std::cout << byte` with a `std::uint8_t` prints a character. `std::format("{}", byte)` prints a number. With `char`, both print a character.
- **The locale.** `printf` follows `setlocale`, and a stream follows the locale it was imbued with. `std::format` ignores both. After `setlocale(LC_ALL, "de-DE")` on Windows, `%.2f` prints `2,50`, and `{:.2f}` still prints `2.50`. For files and protocols that is what you want. For text on a screen, write `{:.2Lf}`, and set the locale with `std::locale::global(std::locale("de-DE"))`. After `setlocale` alone, even the `L` form prints `2.50`.
- **The order of the output.** `std::print` writes to C's `stdout`. A program that calls `std::ios::sync_with_stdio(false)` gives `std::cout` a buffer of its own, and the two no longer take turns. On Linux, with the output going to a pipe, two lines from `std::cout` came out before a `printf` between them. During the migration, remove that call, or convert all output of one file at the same time.

### Q3: How do you convert your own `printf`-like functions, and texts that are loaded at run time?

Start with the old function. Without help, the compiler checks calls of `printf` but not of your `log`. One attribute changes that for GCC and Clang: `format(printf, 1, 2)` says that parameter 1 is the format string and the arguments start at 2. For calls that were wrong all along, the compiler then says things like this:

```text
warning: format specifies type 'int' but the argument has type 'std::size_t' (aka 'unsigned long long') [-Wformat]
warning: more '%' conversions than data arguments [-Wformat-insufficient-args]
```

Then add the new function next to the old one, under a new name:

```cpp
#include <cstdarg>
#include <cstdio>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#if defined(__GNUC__)                                       // GCC and Clang
#define PRINTF_LIKE __attribute__((format(printf, 1, 2)))
#else
#define PRINTF_LIKE
#endif

void write_line(std::string_view line) {
    std::printf("| %.*s\n", static_cast<int>(line.size()), line.data());
}

// The old function. The attribute makes the compiler check the arguments of every call.
PRINTF_LIKE void log(const char* format, ...) {
    char buffer[32];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof buffer, format, arguments);
    va_end(arguments);
    write_line(buffer);
}

// The new function has the same destination and a new name.
template <class... Args>
void log_fmt(std::format_string<Args...> format, Args&&... args) {
    write_line(std::format(format, std::forward<Args>(args)...));
}

// For texts that are known only at run time, such as translations.
template <class... Args>
void log_runtime(std::string_view format, const Args&... args) {
    try {
        write_line(std::vformat(format, std::make_format_args(args...)));
    } catch (const std::format_error&) {
        write_line(std::format("bad format text: {}", format));
    }
}

int main() {
    log("copied %d files to %s", 3, "/backup/2026/december");
    log_fmt("copied {} files to {}", 3, "/backup/2026/december");
    log_fmt("copied %d files", 3);                          // converted in a hurry: compiles
    log_runtime("{0} Dateien nach {1} kopiert", 3, "/backup");
    log_runtime("{0} Dateien nach {2} kopiert", 3, "/backup");
}
// Output:
// | copied 3 files to /backup/2026/
// | copied 3 files to /backup/2026/december
// | copied %d files
// | 3 Dateien nach /backup kopiert
// | bad format text: {0} Dateien nach {2} kopiert
```

- **Line 1 is the old function, and it cuts off the text** at the size of its buffer. The new one has no buffer to choose. If something depends on the limit, ask for it: `{:.31}`.
- **Line 3 is the trap.** `"copied %d files"` is a valid format string for `std::format`. It has no placeholders, and extra arguments are allowed. So a call that was moved to the new function without translating its text compiles, and prints `%d`. This is why the new function has a new name. If you change `log` itself, every old call that you miss does this. If you keep both under one name, every call with arguments is ambiguous and doesn't compile. After the conversion, search the calls of `log_fmt` for `%`.
- **Line 5 is a text with a wrong placeholder.** `std::format` accepts only strings that are known at compile time. A translated text comes from a file, so it needs `std::vformat`, which checks at run time and throws `std::format_error`. Always catch it, because a typo in a translation shouldn't end the program. C++26 adds `std::dynamic_format` as a shorter way to do the same.

With placeholders such as `{0}` and `{1}`, a translation can change the order of the arguments, which standard `printf` can't do.

---

## Notes

- `std::format` aligns text to the left, prints `bool` and `char` by their type, and keeps the sign with `{:x}`. Write the presentation type (`d`, `f`, `g`, `c`) when the output must not change.
- Use `modernize-use-std-print` for the volume, and turn on its `StrictMode`. Check `%x` with signed arguments yourself.
- Manipulators leak from one function into the next. Converting one function can change the output of another.
- `std::format` ignores the locale unless you write `L`. Then it uses the one set with `std::locale::global`, not with `setlocale`.
- Add the `format(printf, ...)` attribute to your own functions before you convert them, and give the new function a new name. A `%d` that is left in a `std::format` string compiles.
- Use `std::vformat` for texts loaded at run time, and catch `std::format_error`.
