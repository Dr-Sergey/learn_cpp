# Read input robustly with iostreams: stream state, getline, and the eof() loop bug

**Category:** Standard Library Utilities  
**Standard:** C++11  
**Reference:** <https://en.cppreference.com/w/cpp/io/ios_base/iostate>  

---

## Topic Overview

Formatted input with `>>` looks simple, and most of its bugs come from not knowing what a stream does when a read fails. Every stream carries a *state*, a set of three flags:

| Flag | Set when | Test with |
| --- | --- | --- |
| `eofbit` | an operation reached the end of the input | `eof()` |
| `failbit` | an operation failed: no characters matched, or the value did not fit | `fail()` (also true when `badbit` is set) |
| `badbit` | the stream itself is broken (a read error from the device) | `bad()` |
| none of them | all good | `good()` |

Five rules cover almost everything:

1. `operator>>` skips leading whitespace, reads as many characters as form a value, and leaves everything after it in the stream, including the newline.
2. On failure it sets `failbit` and leaves the offending characters in the stream. What happens to the target depends on why it failed. If characters were there but did not form a number, C++11 and later store `0` (or the type's minimum or maximum, if the number was out of range). If the read found only whitespace and then the end of the input, the target is not touched at all.
3. Once `failbit` is set, every later input operation does nothing until you call `clear()`.
4. A stream converts to `bool` as `!fail()`. So `if (in >> x)` and `while (in >> x)` test exactly the operation that just ran.
5. `eof()` says that a *previous* operation hit the end. It does not predict whether the *next* one will succeed.

---

## Self-Assessment

### Q1: Why is `while (!in.eof())` a bug, and what is the correct loop?

The loop checks for the end *before* reading, but the end is only discovered *by* a read. When the input ends with a newline, which text files almost always do, reading the last number stops before that newline. `eof()` is still false, the loop runs once more, the read fails, and the loop body uses a value that was never read:

```cpp
#include <iostream>
#include <sstream>

void average_buggy(const char* text) {
    std::istringstream in(text);
    int sum = 0, count = 0, x;
    while (!in.eof()) {          // BUG: tests the past, not the next read
        in >> x;
        sum += x;
        ++count;
    }
    std::cout << "buggy:   " << count << " values, sum " << sum << '\n';
}

void average_correct(const char* text) {
    std::istringstream in(text);
    int sum = 0, count = 0, x;
    while (in >> x) {            // the read itself is the condition
        sum += x;
        ++count;
    }
    std::cout << "correct: " << count << " values, sum " << sum << '\n';
}

int main() {
    average_buggy("1 2 3\n");     // input ends with a newline
    average_correct("1 2 3\n");
    average_buggy("1 2 3");       // no trailing newline: the bug hides
}
// Output:
// buggy:   4 values, sum 9
// correct: 3 values, sum 6
// buggy:   3 values, sum 6
```

The buggy loop processes the last number twice. The fourth read found only the newline and then the end of the input, so it failed without touching `x`, and `x` still held 3. Both libstdc++ and the MSVC standard library print the same result. Without the trailing newline, the read of `3` hits the end, `eof()` becomes true, and the bug disappears, which is why it survives testing with hand-typed input. If the input contains a non-number, the buggy loop never ends at all: the read fails, `eof()` stays false, and nothing is consumed.

The correct forms all test the read: `while (in >> x)`, `while (std::getline(in, line))`, and `if (!(in >> x)) { /* handle */ }`. After the loop, `in.eof()` tells you *why* it stopped. If `eof()` is true, the input ran out normally. If it is false, a value failed to parse.

### Q2: Why does `getline` after `>>` return an empty string?

`>>` stops reading right before the newline that ends the number. The following `getline` reads up to the next newline, finds it immediately, and returns an empty line:

```cpp
#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::istringstream in("36\nAda Lovelace\n");
    int age;
    std::string name;

    in >> age;
    std::getline(in, name);                       // reads the rest of the "36" line
    std::cout << "age " << age << ", name '" << name << "'\n";

    std::istringstream in2("36\nAda Lovelace\n");
    in2 >> age;
    std::getline(in2 >> std::ws, name);           // skip leading whitespace first
    std::cout << "age " << age << ", name '" << name << "'\n";
}
// Output:
// age 36, name ''
// age 36, name 'Ada Lovelace'
```

Two fixes are common:

- `std::getline(in >> std::ws, line)` skips all whitespace, including the newline, before reading. This is right when the next line can't legitimately start with spaces or be empty.
- `in.ignore(std::numeric_limits<std::streamsize>::max(), '\n')` discards the rest of the current line, whatever it contains. This is right when the remainder of the line should be thrown away.

Better still, don't mix the two styles: read every line with `getline`, then parse each line on its own (Q3).

### Q3: How do you recover from bad input and report useful errors?

For interactive input, recovery means clearing the state and throwing away the rest of the bad line:

<!-- compile: norun: reads from the console -->
```cpp
#include <iostream>
#include <limits>

int main() {
    int n;
    std::cout << "number: ";
    while (!(std::cin >> n)) {
        if (std::cin.eof()) return 1;                                         // end of input: give up
        std::cin.clear();                                                     // reset failbit
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');   // drop the bad line
        std::cout << "not a number, try again: ";
    }
    std::cout << "got " << n << '\n';
}
```

For files and other non-interactive input, a line-oriented loop is more robust. It reads whole lines, parses each one strictly, and reports errors with line numbers. A stream extraction would accept `12x` as 12 and leave `x` for the next read. `std::from_chars` makes the whole-field check easy:

```cpp
#include <charconv>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

int main() {
    std::istringstream in("10\nabc\n 7 \n12x\n\n99999999999\n");
    std::string line;
    long sum = 0;
    for (int number = 1; std::getline(in, line); ++number) {
        std::string_view field = trim(line);
        if (field.empty()) continue;                              // allow blank lines
        int value = 0;
        auto [end, ec] = std::from_chars(field.data(), field.data() + field.size(), value);
        if (ec == std::errc::result_out_of_range)
            std::cout << "line " << number << ": out of range: " << field << '\n';
        else if (ec != std::errc{} || end != field.data() + field.size())
            std::cout << "line " << number << ": not a number: " << field << '\n';
        else
            sum += value;
    }
    std::cout << "sum of valid lines: " << sum << '\n';
}
// Output:
// line 2: not a number: abc
// line 4: not a number: 12x
// line 6: out of range: 99999999999
// sum of valid lines: 17
```

The trailing `'\r'` in `trim` handles files with Windows line endings read on Linux, where text mode does not remove it. To make a stream report failures as exceptions instead of flags, set `in.exceptions(std::ios::badbit)`. Including `failbit` in the mask is rarely a good idea, because reaching the end of the input with `getline` also sets it.

---

## Notes

- Test the read, not the state beforehand: `while (in >> x)`, `while (std::getline(in, line))`.
- After a loop ends, `eof()` distinguishes "input exhausted" from "bad data".
- `clear()` resets the flags but does not remove the bad characters. Follow it with `ignore(...)` or by reading a line.
- `>>` into a `std::string` reads one whitespace-delimited word. Use `getline` for whole lines.
- Line-oriented reading with `getline` plus strict parsing (`std::from_chars`) gives precise errors and never leaves a stream half-consumed.
- For console performance and for reading files, see the topic on file I/O. `std::ios::sync_with_stdio(false)` and `std::cin.tie(nullptr)` matter for large interactive inputs.
