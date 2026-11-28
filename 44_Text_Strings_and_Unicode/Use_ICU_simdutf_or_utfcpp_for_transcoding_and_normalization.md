# Use ICU, simdutf, or utfcpp for transcoding and normalization

**Category:** Text Strings and Unicode  
**Standard:** Not version-specific (third-party libraries)  
**Reference:** <https://unicode-org.github.io/icu/userguide/>  

---

## Topic Overview

The standard library leaves most Unicode work to you. `std::codecvt` conversions were deprecated in C++17 because they were hard to use correctly, and there is no standard normalization, case folding or segmentation. A small set of libraries fills the gap, and choosing between them is mostly about scope:

| Library | What it does | Size | Speed | When to use |
| --- | --- | --- | --- | --- |
| **simdutf** | Validate and transcode UTF-8/16/32, Latin-1, base64 | Small | Gigabytes per second (SIMD) | High-volume I/O, parsers, any boundary conversion |
| **utfcpp** | Validate, iterate and convert UTF-8/16/32 | Header-only, tiny | Good | Simple needs, no build changes |
| **utf8proc** | Normalization (NFC/NFD/NFKC/NFKD), case folding, grapheme breaks | Small C library | Good | Normalization without ICU's weight |
| **ICU** | Everything: normalization, collation, case mapping, segmentation, transliteration, locale data | Large (tens of MB of data) | Good | Full internationalization |

The operations they provide answer the questions that bytes alone cannot:

| Operation | Question it answers |
| --- | --- |
| Validation | Is this byte sequence legal UTF-8? |
| Transcoding | What is this text in UTF-16, for `CreateFileW` or Java? |
| Normalization (NFC) | Are these two strings the same text, even if accents were encoded differently? |
| Case folding | Do these strings match ignoring case, in every language? |
| Segmentation | Where are the user-perceived characters, words and sentences? |
| Collation | What order should these names be sorted in, for this language? |

---

## Self-Assessment

### Q1: Validate UTF-8 and convert it to UTF-16 for a Windows API

Windows "W" APIs take UTF-16. Converting at the boundary with simdutf is both safe and very fast. It validates while converting and returns 0 on invalid input:

<!-- compile: needs third-party library header `simdutf.h` -->
```cpp
#include <simdutf.h>
#include <iostream>
#include <string>
#include <string_view>

std::u16string to_utf16(std::string_view utf8) {
    std::u16string out(simdutf::utf16_length_from_utf8(utf8.data(), utf8.size()), u'\0');
    std::size_t written = simdutf::convert_utf8_to_utf16le(utf8.data(), utf8.size(), out.data());
    if (written == 0 && !utf8.empty())
        throw std::invalid_argument("input is not valid UTF-8");
    out.resize(written);
    return out;
}

int main() {
    std::string_view name = "Caf\xC3\xA9.txt";
    std::cout << "valid: " << simdutf::validate_utf8(name.data(), name.size()) << '\n';
    std::cout << "UTF-16 units: " << to_utf16(name).size() << '\n';
}
// Output:
// valid: 1
// UTF-16 units: 8
```

With utfcpp the same conversion is a single call, `utf8::utf8to16(s.begin(), s.end(), std::back_inserter(out))`, which throws `utf8::invalid_utf8` on bad input. utfcpp is a good choice when you want no build-system changes. simdutf is the choice when throughput matters.

### Q2: Compare strings correctly with Unicode normalization

"é" can be one code point (`U+00E9`) or two (`e` + `U+0301`). Both render identically, but the bytes differ, so `==`, hashing and map lookups treat them as different. Normalizing both sides to NFC (the composed form, and the W3C recommendation for the web) fixes that:

<!-- compile: needs third-party library ICU (unicode/normalizer2.h) -->
```cpp
#include <unicode/normalizer2.h>
#include <unicode/unistr.h>
#include <iostream>
#include <string>

std::string to_nfc(const std::string& utf8) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::Normalizer2* nfc = icu::Normalizer2::getNFCInstance(status);
    if (U_FAILURE(status)) throw std::runtime_error(u_errorName(status));

    icu::UnicodeString normalized = nfc->normalize(icu::UnicodeString::fromUTF8(utf8), status);
    if (U_FAILURE(status)) throw std::runtime_error(u_errorName(status));

    std::string out;
    normalized.toUTF8String(out);
    return out;
}

int main() {
    std::string composed   = "Caf\xC3\xA9";        // U+00E9
    std::string decomposed = "Cafe\xCC\x81";       // e + U+0301
    std::cout << "bytes equal: " << (composed == decomposed) << '\n';
    std::cout << "NFC equal:   " << (to_nfc(composed) == to_nfc(decomposed)) << '\n';
}
// Output:
// bytes equal: 0
// NFC equal:   1
```

Normalize when text enters your system (or when you build keys), not on every comparison. Use NFKC instead of NFC when "compatibility" variants should also match, such as the ligature "ﬁ" and the letters "fi", or full-width digits.

### Q3: Count user-perceived characters with grapheme segmentation

Neither bytes nor code points match what a user calls a character. ICU's `BreakIterator` implements the Unicode segmentation rules (UAX #29), including emoji sequences and combining marks:

<!-- compile: needs third-party library ICU (unicode/brkiter.h) -->
```cpp
#include <unicode/brkiter.h>
#include <unicode/unistr.h>
#include <iostream>
#include <memory>
#include <string>

int count_graphemes(const std::string& utf8) {
    UErrorCode status = U_ZERO_ERROR;
    std::unique_ptr<icu::BreakIterator> it(
        icu::BreakIterator::createCharacterInstance(icu::Locale::getRoot(), status));
    if (U_FAILURE(status)) return -1;

    icu::UnicodeString text = icu::UnicodeString::fromUTF8(utf8);
    it->setText(text);
    int count = 0;
    for (int32_t pos = it->next(); pos != icu::BreakIterator::DONE; pos = it->next())
        ++count;
    return count;
}

int main() {
    std::string family = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7";
    std::cout << family.size() << " bytes, " << count_graphemes(family) << " grapheme\n";
    std::cout << count_graphemes("Cafe\xCC\x81") << " graphemes in decomposed Cafe\n";
}
// Output:
// 18 bytes, 1 grapheme
// 4 graphemes in decomposed Cafe
```

This is what you need for cursor movement, text truncation with an ellipsis, and "maximum N characters" validation in a UI. utf8proc offers the same rules through `utf8proc_grapheme_break_stateful` if ICU is too heavy.

---

## Notes

- ICU's main cost is its data file (collation, locale data). Its build lets you strip the data down to what you use, and many platforms (Android, macOS, recent Windows) ship ICU you can link against.
- C++26 adds `std::text_encoding` to identify the literal and environment encodings, but still no transcoding or normalization. Libraries remain necessary.
- Prefer converting once at the system boundary to one internal encoding (usually UTF-8) over converting back and forth inside the program.
- Case-insensitive matching should use *case folding*, not `tolower`: German "ß" folds to "ss", and Turkish dotted/dotless "i" need locale-specific rules.
