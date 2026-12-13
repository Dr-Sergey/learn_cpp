# Build a JSON library, part 1: model values with std::variant and recursive types

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://www.rfc-editor.org/rfc/rfc8259>  

---

## Topic Overview

JSON (RFC 8259) has six kinds of value: `null`, booleans, numbers, strings, arrays of values, and objects mapping strings to values. This project builds a small JSON library in three parts:

1. **The value model** (this part): one type that can hold any JSON value, including nested arrays and objects.
2. **Parsing**: a recursive-descent parser with exact error positions and protection against malicious input.
3. **Serialization and testing**: correct escaping, numbers that survive a round trip, and fuzzing.

A JSON value is a *sum type*, exactly one of six alternatives, and it is *recursive*, since arrays and objects contain values. In C++ that becomes a class wrapping a `std::variant` whose alternatives include containers of the class itself:

```text
Json
 └─ std::variant<std::nullptr_t, bool, double, std::string,
                 std::vector<Json>,                          // array
                 std::vector<std::pair<std::string, Json>>>  // object, insertion order kept
```

---

## Self-Assessment

### Q1: Implement the value type with construction, access, comparison and a serializer

```cpp
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

class Json {
public:
    using Array = std::vector<Json>;                                  // vector of an incomplete type: OK since C++17
    using Object = std::vector<std::pair<std::string, Json>>;         // keeps insertion order

    Json() = default;                                                 // null
    Json(std::nullptr_t) {}
    Json(bool b) : value_(b) {}
    Json(int i) : value_(static_cast<double>(i)) {}
    Json(double d) : value_(d) {}
    Json(const char* s) : value_(std::string(s)) {}
    Json(std::string s) : value_(std::move(s)) {}
    Json(Array a) : value_(std::move(a)) {}
    Json(Object o) : value_(std::move(o)) {}

    template <class T> bool is() const noexcept { return std::holds_alternative<T>(value_); }
    template <class T> const T* get_if() const noexcept { return std::get_if<T>(&value_); }
    template <class T> T* get_if() noexcept { return std::get_if<T>(&value_); }

    // Object member access; a null value becomes an empty object on first use, like most JSON libraries.
    Json& operator[](std::string_view key) {
        if (is<std::nullptr_t>()) value_ = Object{};
        Object& members = std::get<Object>(value_);                   // throws std::bad_variant_access otherwise
        for (auto& [k, v] : members)
            if (k == key) return v;
        return members.emplace_back(std::string(key), Json{}).second;
    }
    const Json* find(std::string_view key) const {
        if (const Object* members = get_if<Object>())
            for (const auto& [k, v] : *members)
                if (k == key) return &v;
        return nullptr;
    }

    template <class Visitor> decltype(auto) visit(Visitor&& vis) const { return std::visit(std::forward<Visitor>(vis), value_); }

    friend bool operator==(const Json&, const Json&) = default;

private:
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> value_;
};

template <class... Fs> struct Overloaded : Fs... { using Fs::operator()...; };

// A compact serializer, enough to display values (part 3 makes it complete).
std::string to_string(const Json& j) {
    return j.visit(Overloaded{
        [](std::nullptr_t) -> std::string { return "null"; },
        [](bool b) -> std::string { return b ? "true" : "false"; },
        [](double d) -> std::string {
            char buf[32];
            auto [end, ec] = std::to_chars(buf, buf + sizeof buf, d);   // shortest round-trip form
            return std::string(buf, end);
        },
        [](const std::string& s) -> std::string { return '"' + s + '"'; },
        [](const Json::Array& a) -> std::string {
            std::string out = "[";
            for (std::size_t i = 0; i < a.size(); ++i) out += (i ? "," : "") + to_string(a[i]);
            return out + "]";
        },
        [](const Json::Object& o) -> std::string {
            std::string out = "{";
            for (std::size_t i = 0; i < o.size(); ++i)
                out += (i ? "," : "") + ('"' + o[i].first + "\":") + to_string(o[i].second);
            return out + "}";
        },
    });
}

int main() {
    Json config = Json::Object{
        {"name", "mgrep"},
        {"version", 1.5},
        {"flags", Json::Array{"-i", "-n"}},
        {"limits", Json::Object{{"max_files", 1000}, {"follow_links", false}}},
    };
    config["limits"]["timeout_ms"] = 250;                           // add a nested member
    config["owner"] = nullptr;

    std::printf("%s\n", to_string(config).c_str());

    if (const Json* flags = config.find("flags"))
        std::printf("flags has %zu entries\n", flags->get_if<Json::Array>()->size());
    std::printf("missing key: %s\n", config.find("nope") ? "found" : "nullptr");

    Json copy = config;                                             // deep copy: value semantics
    copy["name"] = "mgrep2";
    std::printf("copy == config: %s, sizeof(Json) = %zu\n", copy == config ? "yes" : "no", sizeof(Json));
}
// Output:
// {"name":"mgrep","version":1.5,"flags":["-i","-n"],"limits":{"max_files":1000,"follow_links":false,"timeout_ms":250},"owner":null}
// flags has 2 entries
// missing key: nullptr
// copy == config: no, sizeof(Json) = 40
```

g++ with libstdc++ and Clang with the MSVC library print the same, including the size: a `Json` is the 32-byte `std::string` alternative plus the variant's index, padded to 40 bytes.

The pieces worth noting:

- **Constructors for each alternative** make literals natural: `Json::Object{{"name", "mgrep"}}`, `Json::Array{"-i", "-n"}`. `Json(int)` exists so that `1000` doesn't have to be written as `1000.0`. `Json(const char*)` exists because otherwise a string literal would prefer the `bool` constructor: pointer-to-`bool` is a standard conversion, while `const char*` to `std::string` is a user-defined one.
- **`visit` with an overload set** dispatches on the alternative without a chain of `if (is<...>)` tests. Forgetting an alternative is a compile error.
- **`operator==` is defaulted**, which compares the variants, which compare the vectors, which compare elements recursively.
- **Numbers are printed with `std::to_chars`**, which writes the shortest text that reads back as exactly the same `double` (`1.5`, `1000`).

### Q2: Why vectors for arrays and objects, and not std::map?

Two reasons, one about language rules and one about JSON:

- **Incomplete types.** Inside `class Json`, `Json` is still incomplete. Since C++17 the standard explicitly allows `std::vector`, `std::list` and `std::forward_list` to be instantiated with an incomplete element type, as long as it is complete before the members are used. `std::map<std::string, Json>` and `std::unordered_map` are *not* covered by that guarantee. Many implementations accept them anyway, but portable code cannot rely on it. The alternative is indirection: `std::map<std::string, std::unique_ptr<Json>>`, or a "box" type that holds a pointer.
- **JSON semantics.** Real documents are small, and their key order is meaningful to humans, to diffs and to some protocols. A vector of pairs keeps insertion order, uses one allocation, and is fast for the handful of keys a typical object has. Lookup is linear, which only becomes a problem for objects with hundreds of keys. A library can switch to a sorted vector or a hash index above a size threshold.

RFC 8259 says object names *should* be unique but doesn't require it, and parsers differ on duplicates. A vector of pairs can represent them, so the parser (part 2) decides the policy explicitly.

### Q3: What does value semantics cost, and what are the pitfalls?

`Json` behaves like an `int`: copying makes an independent deep copy (the `copy` above), and moving is cheap because only vectors and strings change owners. That is what makes it easy to use. It has two costs:

- **Deep copies are expensive for large documents.** Pass `const Json&`, return by value (with guaranteed elision), and `std::move` subtrees into place when building.
- **References into a document are invalidated by insertion**, because an object is a vector, and adding a member may reallocate it. In `doc["a"] = doc["b"];`, the right-hand side is evaluated first (sequenced since C++17). Its reference can then be invalidated when `doc["a"]` inserts a new member, and the assignment reads freed memory. For a document whose only member is `"b"`, g++'s AddressSanitizer reports exactly that: a heap-use-after-free inside `Json::operator=`. Copy first, `Json b = doc["b"]; doc["a"] = b;`, or look up with `find` and avoid inserting while holding references.

Alternatives with different trade-offs exist for heavy workloads: immutable nodes shared through `std::shared_ptr` (cheap copies, persistent structure), and arena allocation through `std::pmr` containers (one allocation per document, freed all at once). Parse-only libraries like simdjson avoid building a tree at all and expose a lazy view over the input text.

---

## Notes

- Model JSON as a class wrapping `std::variant` with an alternative per JSON type. Arrays and objects are containers of the class itself.
- Use `std::vector` for recursive members: it is guaranteed to accept an incomplete element type, while `std::map` is not.
- Provide constructors for literals, including `const char*`, so that string literals do not silently become `bool`.
- Value semantics make the type simple to use. Watch out for references invalidated by insertion into vector-backed objects.
- Print numbers with `std::to_chars` to get the shortest exact representation.
