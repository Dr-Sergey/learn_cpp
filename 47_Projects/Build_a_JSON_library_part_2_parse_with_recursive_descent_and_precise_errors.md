# Build a JSON library, part 2: parse with recursive descent and precise errors

**Category:** Projects  
**Standard:** C++23  
**Reference:** <https://www.rfc-editor.org/rfc/rfc8259>  

---

## Topic Overview

JSON's grammar is small, and each rule maps directly onto a function: `value` looks at the next character and calls `object`, `array`, `string`, `number` or a literal; `object` and `array` call `value` for their elements. That is a *recursive-descent parser*, the most common way to write parsers by hand.

The hard parts are not the grammar but the details that make a parser trustworthy:

- **Exact grammar.** JSON numbers forbid leading zeros, a leading `+`, and a bare `.`. Strings forbid raw control characters and need `\uXXXX` escapes, including *surrogate pairs* for characters outside the Basic Multilingual Plane.
- **Useful errors**: a line, a column and a reason, for every rejected input.
- **Robustness against hostile input.** Nesting depth must be limited, because each level of recursion uses stack space, and a few kilobytes of `[` can crash an unprotected parser.
- **A clear policy for ambiguous input**, such as duplicate keys.

---

## Self-Assessment

### Q1: Implement the parser

```cpp
#include <charconv>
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

std::string to_string(const Json& j) {                         // compact, for display
    return j.visit(Overloaded{
        [](std::nullptr_t) -> std::string { return "null"; },
        [](bool b) -> std::string { return b ? "true" : "false"; },
        [](double d) -> std::string { char b[32]; return std::string(b, std::to_chars(b, b + 32, d).ptr); },
        [](const std::string& s) -> std::string { return '"' + s + '"'; },
        [](const Json::Array& a) -> std::string {
            std::string o = "[";
            for (std::size_t i = 0; i < a.size(); ++i) o += (i ? "," : "") + to_string(a[i]);
            return o + "]";
        },
        [](const Json::Object& m) -> std::string {
            std::string o = "{";
            for (std::size_t i = 0; i < m.size(); ++i) o += (i ? ",\"" : "\"") + m[i].first + "\":" + to_string(m[i].second);
            return o + "}";
        },
    });
}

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

int main() {
    const char* document = R"({
  "tool": "mgrep",
  "patterns": ["error", "warníng"],
  "limits": {"max_files": 1e3, "depth": -2.5}
})";
    if (auto j = Parser(document).parse())
        std::printf("ok: %s\n", to_string(*j).c_str());

    auto smiley = Parser(R"("😀")").parse();
    std::printf("surrogate pair -> %zu UTF-8 bytes\n", smiley->get_if<std::string>()->size());

    const std::string deep(100000, '[');
    const std::vector<std::string_view> bad = {
        R"({"a": [1, 2,]})",
        "{\"name\": \"x\"\n \"age\": 3}",
        "[01]",
        "\"tab\there\"",
        R"({"a": 1, "a": 2})",
        "[1e999]",
        "true false",
        R"("\ud800")",
        deep,
    };
    for (std::string_view text : bad) {
        auto result = Parser(text).parse();
        std::string shown(text.substr(0, 20));
        for (char& c : shown) if (c == '\n' || c == '\t') c = ' ';
        std::printf("%-22s -> line %zu, column %zu: %s\n", shown.c_str(), result.error().line,
                    result.error().column, result.error().message.c_str());
    }
}
// Output:
// ok: {"tool":"mgrep","patterns":["error","warníng"],"limits":{"max_files":1000,"depth":-2.5}}
// surrogate pair -> 4 UTF-8 bytes
// {"a": [1, 2,]}         -> line 1, column 13: expected a value
// {"name": "x"  "age":   -> line 2, column 2: expected ',' or '}'
// [01]                   -> line 1, column 3: leading zeros are not allowed
// "tab here"             -> line 1, column 5: control character in string
// {"a": 1, "a": 2}       -> line 1, column 10: duplicate key "a"
// [1e999]                -> line 1, column 2: number out of range
// true false             -> line 1, column 6: unexpected content after the value
// "\ud800"               -> line 1, column 8: unpaired surrogate
// [[[[[[[[[[[[[[[[[[[[   -> line 1, column 258: nesting deeper than 256 levels
```

The `í` escape became the two UTF-8 bytes of "í", and the surrogate pair `😀` became one four-byte UTF-8 character (U+1F600). Every rejected input reports where the problem is: the column points at the offending character, such as the `]` after a trailing comma, the second digit of `01`, or the duplicate key.

Numbers are handled in two steps. The parser first checks the JSON number grammar by hand, then converts the validated characters with `std::from_chars`. The check matters: on its own, `from_chars` accepts `inf`, `nan`, `01`, `.5` and `5.` (checked with both libstdc++ and the MSVC library), and none of those are JSON. `from_chars` reports `result_out_of_range` for `1e999`, which becomes an error instead of an infinity.

### Q2: Why does the parser use exceptions inside but return std::expected?

Errors are detected deep in the recursion: a bad character inside a string inside an array inside an object. With `std::expected` everywhere, every call would need to check and forward the error:

```cpp
auto v = value(depth + 1);
if (!v) return std::unexpected(v.error());   // repeated at every call site
items.push_back(std::move(*v));
```

That is correct but noisy, and C++ has no equivalent of Rust's `?` operator to shorten it. The parser therefore throws a private `ParseError` internally, which unwinds the whole recursion in one step, and converts it to `std::unexpected` in `parse()`, the single public entry point. Callers see only a value-based API, and no exception escapes the library. The cost of throwing (microseconds per throw, see the Design Patterns topic on `std::expected` pipelines) is paid once per *rejected document*, which is acceptable even for services that see many bad inputs.

The design also gives exact positions for free. `fail()` computes the line and column from the current offset only when an error occurs, so valid input pays nothing for error reporting.

### Q3: What limits and policies does a parser for untrusted input need?

- **Nesting depth.** Each nested array or object costs a few stack frames. With the limit raised to a billion, the input of 100,000 `[` above crashed the Windows build with `0xC00000FD`, `STATUS_STACK_OVERFLOW`, instead of reporting an error. The default stack is only 1 MB for the main thread on Windows and typically 8 MB on Linux, and less in worker threads. A depth of 256 is generous for real documents. Alternatives are an explicit stack (an iterative parser) or a SAX-style event interface that never builds deep recursion.
- **Sizes.** Cap the input size, string lengths and element counts before allocating, so a short document claiming huge sizes cannot exhaust memory.
- **Duplicate keys.** Parsers disagree on `{"a": 1, "a": 2}`: some keep the first value, some the last, some reject. When two components parse the same document with different policies, an attacker can show each a different value, the basis of several real-world vulnerabilities. Rejecting duplicates, as this parser does, is the safe choice for security-relevant input.
- **Number precision.** JSON numbers are arbitrary-precision decimals, but this model stores `double`, which represents integers exactly only up to 2^53. Large IDs such as `12345678901234567891` silently lose digits. Libraries offer 64-bit integer alternatives, or keep the original number text, for this reason.
- **Encoding.** RFC 8259 requires UTF-8 between systems. A strict parser also validates that raw (unescaped) bytes form valid UTF-8 and rejects lone surrogates, as this one does for escapes.

Exercise: make the depth limit and the duplicate-key policy options of `Parser`, and add tests for each choice.

---

## Notes

- One function per grammar rule gives a recursive-descent parser. Keep the current position in a single offset into a `std::string_view`.
- Validate JSON's number grammar first, then convert with `std::from_chars`. It is exact and fast, but it accepts more than JSON allows.
- Decode `\uXXXX` escapes to UTF-8, combine surrogate pairs, and reject lone surrogates.
- Throw internally if it keeps the recursion clean, but return `std::expected` from the public API, with the line and column of the error.
- Limit nesting depth, sizes and allocations for untrusted input, and choose an explicit policy for duplicate keys.
