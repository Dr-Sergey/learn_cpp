# Text, Strings & Unicode

Working with text in modern C++: formatting your own types with `std::format`, choosing a regex engine, handling UTF-8 correctly, transcoding and normalizing with dedicated libraries, avoiding locale traps, extending iostreams with custom stream buffers, and building strings without needless copies.

**Topics:** 7

## Contents

- [Avoid std::locale pitfalls in parsing and character classification](Avoid_stdlocale_pitfalls_in_parsing_and_character_classification.md)
- [Build strings efficiently with format_to, reserve, and append](Build_strings_efficiently_with_format_to_reserve_and_append.md)
- [Handle UTF-8 correctly: code units, code points, and grapheme clusters](Handle_UTF-8_correctly_code_units_code_points_and_grapheme_clusters.md)
- [Know why std::regex is slow and when to use CTRE or RE2](Know_why_stdregex_is_slow_and_when_to_use_CTRE_or_RE2.md)
- [Use ICU, simdutf, or utfcpp for transcoding and normalization](Use_ICU_simdutf_or_utfcpp_for_transcoding_and_normalization.md)
- [Write a custom std::streambuf for tee, counting, and adapter streams](Write_a_custom_stdstreambuf_for_tee_counting_and_adapter_streams.md)
- [Write custom std::formatter specializations for your own types](Write_custom_stdformatter_specializations_for_your_own_types.md)

## Notes

- `std::string` stores bytes, not characters. With UTF-8, one user-visible character can be 1 to 4 bytes, and some (like emoji with modifiers) span several code points.
- Specializing `std::formatter` makes your type work with `std::format`, `std::print` and `std::format_to`, with format-string errors caught at compile time.
- `std::regex` is correct but slow, and its ABI is frozen, so it cannot be fixed. Prefer CTRE for compile-time patterns and RE2 or PCRE2 for runtime ones.
- The C++ standard library has no Unicode normalization, case folding or grapheme segmentation. Use ICU, or a focused library like utf8proc or simdutf.
- Locale-dependent functions (`std::tolower`, `std::stod`, iostream number formatting) change behaviour with the global locale. `std::from_chars`/`std::to_chars` and `std::format` (without `L`) do not.
