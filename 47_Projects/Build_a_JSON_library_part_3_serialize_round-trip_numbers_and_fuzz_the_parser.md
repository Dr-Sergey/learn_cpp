# Build a JSON library, part 3: serialize, round-trip numbers, and fuzz the parser

**Category:** Projects  
**Standard:** C++23  
**Reference:** <https://en.cppreference.com/w/cpp/utility/to_chars>  

---

## Topic Overview

The last part completes the library and then attacks it:

- **A real serializer.** Strings are escaped as JSON requires (quotes, backslashes and *every* control character), numbers are printed so that they parse back to exactly the same `double`, and optional indentation produces readable output.
- **A round-trip property.** For any value `v`, `parse(serialize(v)) == v`. Instead of writing examples by hand, a generator produces thousands of random documents, including awkward strings and doubles with arbitrary bit patterns, and checks the property for each one.
- **A fuzz target.** For any byte string that parses, serializing and re-parsing must give the same value and the same text. This finds crashes and inconsistencies in the parser on inputs nobody thought to write down.

The program below is the complete library: the value type from part 1, the parser from part 2 (unchanged), and the new serializer, generator and test.

---

## Self-Assessment

### Q1: Implement the serializer and test the round-trip property

```cpp
#include <bit>
#include <charconv>
#include <cmath>
#include <iterator>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

// ---- the value type from part 1, condensed ----
class Json {
public:
    using Array = std::vector<Json>;
    using Object = std::vector<std::pair<std::string, Json>>;
    Json() = default;
    Json(std::nullptr_t) {}
    Json(bool b) : value_(b) {}
    Json(double d) : value_(d) {}
    Json(std::string s) : value_(std::move(s)) {}
    Json(Array a) : value_(std::move(a)) {}
    Json(Object o) : value_(std::move(o)) {}
    template <class T> const T* get_if() const noexcept { return std::get_if<T>(&value_); }
    template <class V> decltype(auto) visit(V&& v) const { return std::visit(std::forward<V>(v), value_); }
    friend bool operator==(const Json&, const Json&) = default;
private:
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> value_;
};

template <class... Fs> struct Overloaded : Fs... { using Fs::operator()...; };

// ---- the parser ----
struct ParseError {
    std::size_t line, column;
    std::string message;
};

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    // Errors are values at the API boundary; inside, a thrown ParseError unwinds the recursion.
    std::expected<Json, ParseError> parse() {
        try {
            Json result = value(0);
            skip_whitespace();
            if (pos_ != text_.size()) fail("unexpected content after the value");
            return result;
        } catch (ParseError& e) {
            return std::unexpected(std::move(e));
        }
    }

private:
    static constexpr int max_depth = 256;                      // bounded recursion: no stack overflow
    std::string_view text_;
    std::size_t pos_ = 0;

    [[noreturn]] void fail(std::string message) const {
        std::size_t line = 1, column = 1;
        for (std::size_t i = 0; i < pos_ && i < text_.size(); ++i) {
            if (text_[i] == '\n') { ++line; column = 1; }
            else ++column;
        }
        throw ParseError{line, column, std::move(message)};
    }

    void skip_whitespace() {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\n' || text_[pos_] == '\r'))
            ++pos_;
    }
    char peek() const { return pos_ < text_.size() ? text_[pos_] : '\0'; }
    bool at_end() const { return pos_ >= text_.size(); }

    Json value(int depth) {
        if (depth > max_depth) fail("nesting deeper than 256 levels");
        skip_whitespace();
        if (at_end()) fail("unexpected end of input");
        switch (peek()) {
        case '{': return object(depth);
        case '[': return array(depth);
        case '"': return string();
        case 't': literal("true"); return true;
        case 'f': literal("false"); return false;
        case 'n': literal("null"); return nullptr;
        default:
            if (peek() == '-' || (peek() >= '0' && peek() <= '9')) return number();
            fail("expected a value");
        }
    }

    void literal(std::string_view word) {
        if (text_.substr(pos_, word.size()) != word) fail("invalid literal");
        pos_ += word.size();
    }

    Json array(int depth) {
        ++pos_;                                                // '['
        Json::Array items;
        skip_whitespace();
        if (peek() == ']') { ++pos_; return items; }
        while (true) {
            items.push_back(value(depth + 1));
            skip_whitespace();
            if (peek() == ',') { ++pos_; continue; }
            if (peek() == ']') { ++pos_; return items; }
            fail("expected ',' or ']'");
        }
    }

    Json object(int depth) {
        ++pos_;                                                // '{'
        Json::Object members;
        skip_whitespace();
        if (peek() == '}') { ++pos_; return members; }
        while (true) {
            skip_whitespace();
            if (peek() != '"') fail("expected a string key");
            std::size_t key_pos = pos_;
            std::string key = string();
            for (const auto& [k, v] : members)
                if (k == key) { pos_ = key_pos; fail("duplicate key \"" + key + "\""); }
            skip_whitespace();
            if (peek() != ':') fail("expected ':'");
            ++pos_;
            members.emplace_back(std::move(key), value(depth + 1));
            skip_whitespace();
            if (peek() == ',') { ++pos_; continue; }
            if (peek() == '}') { ++pos_; return members; }
            fail("expected ',' or '}'");
        }
    }

    Json number() {
        std::size_t start = pos_;
        auto digits = [&] { std::size_t n = 0; while (peek() >= '0' && peek() <= '9') { ++pos_; ++n; } return n; };
        if (peek() == '-') ++pos_;
        if (peek() == '0') {
            ++pos_;
            if (peek() >= '0' && peek() <= '9') fail("leading zeros are not allowed");
        } else if (digits() == 0) {
            fail("expected a digit");
        }
        if (peek() == '.') { ++pos_; if (digits() == 0) fail("expected a digit after '.'"); }
        if (peek() == 'e' || peek() == 'E') {
            ++pos_;
            if (peek() == '+' || peek() == '-') ++pos_;
            if (digits() == 0) fail("expected a digit in the exponent");
        }
        double d = 0;                                          // the grammar is checked; now convert exactly
        auto [end, ec] = std::from_chars(text_.data() + start, text_.data() + pos_, d);
        if (ec == std::errc::result_out_of_range) { pos_ = start; fail("number out of range"); }
        return d;
    }

    unsigned hex4() {
        if (pos_ + 4 > text_.size()) fail("truncated \\u escape");
        unsigned v = 0;
        auto [end, ec] = std::from_chars(text_.data() + pos_, text_.data() + pos_ + 4, v, 16);
        if (ec != std::errc{} || end != text_.data() + pos_ + 4) fail("invalid \\u escape");
        pos_ += 4;
        return v;
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    std::string string() {
        ++pos_;                                                // opening quote
        std::string out;
        while (true) {
            if (at_end()) fail("unterminated string");
            char c = text_[pos_];
            if (c == '"') { ++pos_; return out; }
            if (static_cast<unsigned char>(c) < 0x20) fail("control character in string");
            if (c != '\\') { out += c; ++pos_; continue; }
            ++pos_;                                            // backslash
            char e = peek();
            ++pos_;
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                std::uint32_t cp = hex4();
                if (cp >= 0xD800 && cp <= 0xDBFF) {            // high surrogate: a low one must follow
                    if (text_.substr(pos_, 2) != "\\u") fail("unpaired surrogate");
                    pos_ += 2;
                    std::uint32_t low = hex4();
                    if (low < 0xDC00 || low > 0xDFFF) fail("invalid low surrogate");
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    fail("unpaired surrogate");
                }
                append_utf8(out, cp);
                break;
            }
            default:
                --pos_;
                fail("invalid escape");
            }
        }
    }
};

// ---- the serializer ----
void escape_into(std::string& out, std::string_view s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {                                    // other control characters: \u00XX
                const char* hex = "0123456789abcdef";
                out += "\\u00";
                out += hex[c >> 4];
                out += hex[c & 0xF];
            } else {
                out += static_cast<char>(c);                   // UTF-8 bytes pass through unchanged
            }
        }
    }
    out += '"';
}

void write_json(std::string& out, const Json& j, int indent, int level) {
    auto newline = [&](int lvl) {
        if (indent > 0) { out += '\n'; out.append(static_cast<std::size_t>(lvl * indent), ' '); }
    };
    j.visit(Overloaded{
        [&](std::nullptr_t) { out += "null"; },
        [&](bool b) { out += b ? "true" : "false"; },
        [&](double d) {
            if (!std::isfinite(d)) { out += "null"; return; }  // JSON has no NaN or infinity
            char buf[32];
            out.append(buf, std::to_chars(buf, buf + sizeof buf, d).ptr);   // shortest exact form
        },
        [&](const std::string& s) { escape_into(out, s); },
        [&](const Json::Array& a) {
            out += '[';
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i) out += ',';
                newline(level + 1);
                write_json(out, a[i], indent, level + 1);
            }
            if (!a.empty()) newline(level);
            out += ']';
        },
        [&](const Json::Object& o) {
            out += '{';
            for (std::size_t i = 0; i < o.size(); ++i) {
                if (i) out += ',';
                newline(level + 1);
                escape_into(out, o[i].first);
                out += indent > 0 ? ": " : ":";
                write_json(out, o[i].second, indent, level + 1);
            }
            if (!o.empty()) newline(level);
            out += '}';
        },
    });
}

std::string serialize(const Json& j, int indent = 0) {
    std::string out;
    write_json(out, j, indent, 0);
    return out;
}

// ---- a random document generator for round-trip testing ----
class Generator {
public:
    explicit Generator(std::uint64_t seed) : state_(seed) {}

    Json value(int depth) {
        switch (next() % (depth < 4 ? 6 : 4)) {               // containers only near the top
        case 0: return nullptr;
        case 1: return next() % 2 == 0;
        case 2: return number();
        case 3: return text();
        case 4: {
            Json::Array a;
            for (std::uint64_t n = next() % 4; n > 0; --n) a.push_back(value(depth + 1));
            return a;
        }
        default: {
            Json::Object o;
            for (std::uint64_t n = next() % 4; n > 0; --n) o.emplace_back("k" + std::to_string(o.size()), value(depth + 1));
            return o;
        }
        }
    }

private:
    std::uint64_t state_;
    std::uint64_t next() {                                     // splitmix64: small, fast, fully specified
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    double number() {
        for (;;) {                                             // any finite bit pattern: subnormals, huge, tiny
            double d = std::bit_cast<double>(next());
            if (std::isfinite(d)) return d;
        }
    }
    std::string text() {
        static constexpr std::string_view pieces[] = {"a", "Z", " ", "\"", "\\", "/", "\n", "\t", "\x01", "\x1f",
                                                      "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x98\x80"};
        std::string s;
        for (std::uint64_t n = next() % 8; n > 0; --n) s += pieces[next() % std::size(pieces)];
        return s;
    }
};

int main() {
    Json doc = Json::Object{
        {"name", std::string("say \"hi\"\n")},
        {"ratio", 0.1},
        {"tiny", 5e-324},
        {"list", Json::Array{true, nullptr, std::string("\xe2\x82\xac")}},
    };
    std::printf("%s\n", serialize(doc).c_str());
    std::printf("%s\n", serialize(doc, 2).c_str());

    Generator gen(2026);
    int checked = 0, failures = 0;
    for (; checked < 2000; ++checked) {
        Json original = gen.value(0);
        auto reparsed = Parser(serialize(original)).parse();
        if (!reparsed || !(*reparsed == original)) ++failures;
    }
    std::printf("%d random documents, %d round-trip failures\n", checked, failures);
}
// Output:
// {"name":"say \"hi\"\n","ratio":0.1,"tiny":5e-324,"list":[true,null,"€"]}
// {
//   "name": "say \"hi\"\n",
//   "ratio": 0.1,
//   "tiny": 5e-324,
//   "list": [
//     true,
//     null,
//     "€"
//   ]
// }
// 2000 random documents, 0 round-trip failures
```

`0.1` prints as `0.1`, and the smallest subnormal `double` prints as `5e-324`. `std::to_chars` without a precision argument produces the *shortest* text that reads back to exactly the same value. Printing with `%.17g` would also round-trip, but gives `0.10000000000000001`. Printing with `%g` (six significant digits) or `std::to_string` (six digits after the decimal point, so `5e-324` becomes `0.000000`) is lossy and breaks the round trip for most values.

The generator deliberately produces the values most likely to break a serializer: strings containing quotes, backslashes, raw control characters and multi-byte UTF-8, and doubles made from *random bit patterns* (all exponents, subnormals, negative zero), not "nice" decimal numbers. It uses splitmix64, whose output is fully specified, so the 2000 documents are the same on every platform and a failure can be reproduced from the seed.

### Q2: Write a fuzz target for the parser

<!-- compile: fragment: the fuzz entry point for the library above; build with clang++ -fsanitize=fuzzer,address -->
```cpp
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::string_view text(reinterpret_cast<const char*>(data), size);
    auto parsed = Parser(text).parse();
    if (!parsed) return 0;                                    // rejecting input is fine; crashing is not
    std::string once = serialize(*parsed);
    auto again = Parser(once).parse();
    if (!again || !(*again == *parsed) || serialize(*again) != once) __builtin_trap();
    return 0;
}
```

The target checks three things: the parser never crashes or hangs on any input, everything it accepts serializes to something it accepts again, and the result is a fixed point (serializing twice gives the same text).

How this was verified on the Windows machine used for this guide: Clang 19's libFuzzer runtime could not run the target. The parser rejects bad input by throwing an exception internally, and the instrumented process died on the first such input, with and without `-handle_winexcept=0`. A deterministic mutation driver did the same job instead. It ran the target's checks on 20,000 inputs: random documents, serialized compactly or with indentation, then corrupted with up to three random byte replacements, deletions or insertions. 6,810 inputs parsed and round-tripped, 13,190 were rejected, and there were no failures, both in a normal Clang build and in an MSVC build with `/fsanitize=address`. For continuous fuzzing, build the target where libFuzzer and C++ exceptions coexist, such as Clang on Linux, or use AFL++ there.

### Q3: What does it take to make a JSON library production-grade?

| Concern | What production libraries do |
| --- | --- |
| Correctness corpus | run the JSONTestSuite collection of valid, invalid and implementation-defined inputs |
| Numbers | keep 64-bit integers exact (separate `int64_t`/`uint64_t` alternatives), or keep the original text |
| Performance | parse with SIMD (simdjson validates UTF-8 and finds structure at gigabytes per second), and avoid allocating per value |
| Memory | arena allocation (`std::pmr`) or lazy, view-based access instead of a tree |
| API | typed binding to structs (`from_json`/`to_json`, or reflection as in glaze) instead of manual tree walking |
| Streaming | SAX-style events for documents too large to hold in memory |

The two testing techniques in this part scale to any format: properties checked over generated values (as property-based testing libraries such as RapidCheck do with shrinking), and fuzzing on raw bytes for everything the generator cannot produce. Generators find logic bugs in the happy path, and fuzzers find crashes in the error paths.

---

## Notes

- Escape `"`, `\` and every control character below `0x20` when writing JSON strings. UTF-8 can pass through unchanged.
- `std::to_chars(first, last, value)` without a precision gives the shortest exact round-trip representation of a `double`. `%g` and `std::to_string` do not round-trip.
- Test serializers with a round-trip property over generated values, and include worst cases: random bit patterns for doubles, control characters and multi-byte UTF-8 for strings.
- A fuzz target asserts properties, not just "no crash": accepted input must re-serialize to accepted input and reach a fixed point.
- Use a fully specified generator (splitmix64, or a `<random>` engine without a distribution) so failures are reproducible everywhere.
