# Handle UTF-8 correctly: code units, code points, and grapheme clusters

**Category:** Text Strings and Unicode  
**Standard:** C++20 (`char8_t`)  
**Reference:** <https://www.unicode.org/reports/tr29/>  

---

## Topic Overview

"How long is this string?" has at least three answers in Unicode text, and `std::string::size()` gives only the first:

| Unit | What it is | Example: "é" written as e + combining accent |
| --- | --- | --- |
| Code unit | One byte in UTF-8 (`char`/`char8_t`), two bytes in UTF-16 | 3 bytes: `65 CC 81` |
| Code point | One Unicode scalar value, `U+0000` to `U+10FFFF` | 2 code points: `U+0065 U+0301` |
| Grapheme cluster | What a reader sees as one character | 1 grapheme |

UTF-8 encodes each code point in 1 to 4 bytes. The first byte says how many follow, and every continuation byte has the form `10xxxxxx`:

| Code points | Bytes | Pattern |
| --- | --- | --- |
| U+0000 to U+007F | 1 | `0xxxxxxx` (ASCII) |
| U+0080 to U+07FF | 2 | `110xxxxx 10xxxxxx` |
| U+0800 to U+FFFF | 3 | `1110xxxx 10xxxxxx 10xxxxxx` |
| U+10000 to U+10FFFF | 4 | `11110xxx 10xxxxxx 10xxxxxx 10xxxxxx` |

A valid decoder must also reject *overlong* encodings (ASCII written with 2 bytes, a classic security bypass), UTF-16 surrogates (`U+D800` to `U+DFFF`) and values above `U+10FFFF`.

The C++ standard library can store UTF-8 (`std::string`, or `std::u8string` since C++20) but has almost no Unicode algorithms: no decoding loop, no normalization, no grapheme segmentation. Those come from libraries such as ICU, or from code you write carefully.

---

## Self-Assessment

### Q1: Decode UTF-8 into code points with full validation

This decoder walks a `std::string_view` and rejects every kind of malformed input. The strings are written with `\x` escapes so the example does not depend on the source file's encoding:

```cpp
#include <cstdio>
#include <optional>
#include <string_view>

// Decodes the code point at s[i] and advances i; nullopt if s is not valid UTF-8 there.
std::optional<char32_t> decode_one(std::string_view s, std::size_t& i) {
    auto byte = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char b0 = byte(i);
    const int len = b0 < 0x80 ? 1 : (b0 >> 5) == 0x6 ? 2 : (b0 >> 4) == 0xE ? 3
                  : (b0 >> 3) == 0x1E ? 4 : 0;
    if (len == 0 || i + len > s.size()) return std::nullopt;

    char32_t cp = len == 1 ? b0 : len == 2 ? (b0 & 0x1F) : len == 3 ? (b0 & 0x0F) : (b0 & 0x07);
    for (int k = 1; k < len; ++k) {
        const unsigned char b = byte(i + k);
        if ((b & 0xC0) != 0x80) return std::nullopt;          // not a continuation byte
        cp = (cp << 6) | (b & 0x3F);
    }
    static constexpr char32_t min_for_len[] = {0, 0, 0x80, 0x800, 0x10000};
    if (cp < min_for_len[len]) return std::nullopt;           // overlong encoding
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return std::nullopt;
    i += len;
    return cp;
}

void describe(const char* label, std::string_view s) {
    std::printf("%-10s %2zu bytes:", label, s.size());
    for (std::size_t i = 0; i < s.size();) {
        auto cp = decode_one(s, i);
        if (!cp) { std::printf(" <invalid>"); break; }
        std::printf(" U+%04X", static_cast<unsigned>(*cp));
    }
    std::printf("\n");
}

int main() {
    describe("ascii", "Cafe");
    describe("composed", "Caf\xC3\xA9");                 // e-acute as one code point
    describe("combining", "Cafe\xCC\x81");               // e + combining acute accent
    describe("emoji", "\xF0\x9F\x91\x8D");               // thumbs up, U+1F44D
    describe("family", "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7");
    describe("overlong", "\xC0\xAF");                    // '/' encoded in 2 bytes
}
// Output:
// ascii       4 bytes: U+0043 U+0061 U+0066 U+0065
// composed    5 bytes: U+0043 U+0061 U+0066 U+00E9
// combining   6 bytes: U+0043 U+0061 U+0066 U+0065 U+0301
// emoji       4 bytes: U+1F44D
// family     18 bytes: U+1F468 U+200D U+1F469 U+200D U+1F467
// overlong    2 bytes: <invalid>
```

"Café" is 5 or 6 bytes depending on how the accent is encoded, and the family emoji is 18 bytes and 5 code points but one grapheme on screen. Joining code points with `U+200D` (zero-width joiner) is how many emoji are built.

### Q2: Which everyday string operations silently break UTF-8?

Every operation that treats a byte as a character:

- **`substr`, `resize`, truncation to N bytes** can cut a multi-byte sequence in half, leaving invalid UTF-8 at the end.
- **`std::reverse`** reverses bytes, scrambling every multi-byte character.
- **`std::toupper`/`std::tolower` per `char`** only work for ASCII, and passing a negative `char` (any non-ASCII byte where `char` is signed) is undefined behaviour.
- **Indexing `s[i]`** gives a byte, not the i-th character.

Truncation is the one you fix most often, and it only needs a small adjustment: never cut just before a continuation byte.

```cpp
#include <cstdio>
#include <string_view>

// Longest prefix of s that is at most max_bytes long and ends on a code point boundary.
std::string_view truncate_utf8(std::string_view s, std::size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    std::size_t n = max_bytes;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80)
        --n;                                   // s[n] is a continuation byte: back up
    return s.substr(0, n);
}

int main() {
    std::string_view word = "Caf\xC3\xA9s";    // C a f e-acute s: 6 bytes
    for (std::size_t limit = 3; limit <= 5; ++limit) {
        std::string_view naive = word.substr(0, limit);
        std::string_view safe  = truncate_utf8(word, limit);
        std::printf("limit %zu: naive %zu bytes (last 0x%02X), safe %zu bytes\n",
                    limit, naive.size(), static_cast<unsigned char>(naive.back()), safe.size());
    }
}
// Output:
// limit 3: naive 3 bytes (last 0x66), safe 3 bytes
// limit 4: naive 4 bytes (last 0xC3), safe 3 bytes
// limit 5: naive 5 bytes (last 0xA9), safe 5 bytes
```

At limit 4, the naive cut ends with `0xC3`, a lead byte without its continuation: invalid UTF-8 that many parsers will reject or render as a replacement character. Note that this keeps code points whole but can still split a grapheme (cutting off a combining accent). For user-visible truncation, use grapheme segmentation from a Unicode library.

### Q3: How do you make UTF-8 work end to end in a C++ build?

Three separate encodings are involved, and all three must agree:

1. **Source encoding**: how the compiler reads your `.cpp` files. Save sources as UTF-8. MSVC needs `/utf-8` (it otherwise assumes the system code page). GCC and Clang default to UTF-8.
2. **Execution (literal) encoding**: how string literals are stored in the binary. `/utf-8` also sets this on MSVC. GCC uses `-fexec-charset`. A `u8"..."` literal is always UTF-8, regardless of these flags.
3. **Console/OS encoding**: how the terminal interprets the bytes you print. On Windows, call `SetConsoleOutputCP(CP_UTF8)` or set the "Use Unicode UTF-8 for worldwide language support" option, and use UTF-16 (`wchar_t`) for Win32 APIs, converting at the boundary.

<!-- compile: fragment: needs <windows.h> for SetConsoleOutputCP -->
```cpp
#ifdef _WIN32
#include <windows.h>
#endif
#include <cstdio>

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);       // interpret our bytes as UTF-8
#endif
    std::puts("Caf\xC3\xA9 \xE2\x9C\x93");   // prints the accent and a check mark correctly
}
```

C++20 made `u8"..."` literals have type `const char8_t[]`, which does not convert to `const char*`. That makes the encoding visible in the type system, but means `std::string s = u8"x";` no longer compiles. Either use `std::u8string` consistently, or keep UTF-8 in `std::string` with plain literals and a UTF-8 execution charset, which is what most codebases do.

---

## Notes

- Validate UTF-8 at the boundary (file input, network, user input) and treat everything inside the program as valid. Decoding with checks in every inner loop is slow and easy to get wrong.
- Byte-wise operations are safe for searching ASCII delimiters: because UTF-8 continuation and lead bytes are all `>= 0x80`, `find(',')` or splitting on `'\n'` never lands inside a multi-byte character.
- Comparing two strings for "the same text" needs normalization first. Composed and decomposed "é" are different bytes and different code points.
- For anything beyond validation and code point iteration (case mapping, collation, word and grapheme breaks), use a library such as ICU or utf8proc.
