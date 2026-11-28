# Use = delete("reason") and user-generated static_assert messages (C++26)

**Category:** Core Language Fundamentals  
**Standard:** C++26 (P2573, P2741)  
**Reference:** <https://en.cppreference.com/w/cpp/language/function#Deleted_functions>  

---

## Topic Overview

Two small C++26 features make compile errors explain themselves.

**`= delete("reason")` (P2573).** A deleted function can carry a message that the compiler shows when someone tries to call it:

```cpp
void set_timeout(int milliseconds);
void set_timeout(double) = delete("pass whole milliseconds; fractions are truncated");
```

Without the message, the user sees only "call to deleted function `set_timeout`" and has to find the declaration to understand why. With it, the explanation is in the error itself. The message must be a string literal.

**User-generated `static_assert` messages (P2741).** The message of a `static_assert` no longer has to be a string literal. It can be any constant expression with `data()` and `size()` members, such as a `std::string` or `std::string_view` built at compile time. Messages can then include type names, sizes or limits computed from template arguments:

```cpp
static_assert(sizeof(T) <= 64, make_message<T>());   // make_message returns a std::string
```

Clang has supported user-generated messages since Clang 17 and `= delete("reason")` since Clang 19, and GCC supports both from GCC 14 and 15 respectively.

---

## Self-Assessment

### Q1: Explain why an overload is deleted

Deleted overloads are a common way to block dangerous implicit conversions. A reason turns the resulting error into documentation:

```cpp
#include <cstdio>
#include <string>

class Buffer {
public:
    explicit Buffer(std::size_t bytes) : size_(bytes) {}
    Buffer(int) = delete("use a std::size_t byte count; a negative int would wrap around");
    Buffer(const char*) = delete("did you mean Buffer::from_string?");

    std::size_t size() const { return size_; }
private:
    std::size_t size_;
};

int main() {
    Buffer ok(std::size_t{4096});
    // Buffer bad(-1);       // error: call to deleted constructor of 'Buffer':
    //                       //   use a std::size_t byte count; a negative int would wrap around
    // Buffer oops("data");  // error: ...: did you mean Buffer::from_string?
    std::printf("%zu\n", ok.size());
}
// Output:
// 4096
```

This works in older language modes too as a compiler extension (Clang 19 accepts it with a warning before `-std=c++2c`), so libraries can adopt it behind a feature-test check of `__cpp_deleted_function >= 202403L`.

### Q2: Build a `static_assert` message that names the offending type

A `consteval` function can build the message with `std::string` operations. Here a constraint on cache-line-sized types reports which type failed and by how much:

<!-- compile: flags -std=c++2c -->
```cpp
#include <cstddef>
#include <string>
#include <string_view>

constexpr std::string to_text(std::size_t n) {
    std::string s;
    do { s.insert(s.begin(), char('0' + n % 10)); n /= 10; } while (n);
    return s;
}

template <class T>
consteval std::string too_big(std::string_view name) {
    return std::string(name) + " is " + to_text(sizeof(T)) +
           " bytes; a cache-line slot holds at most 64";
}

template <class T>
struct Slot {
    static_assert(sizeof(T) <= 64, too_big<T>("the element type"));
    T value;
};

struct Small { char c[16]; };
// struct Large { char c[100]; };

int main() {
    Slot<Small> s{};
    // Slot<Large> l{};   // error: static assertion failed: the element type is 100 bytes;
    //                    //        a cache-line slot holds at most 64
    return static_cast<int>(sizeof(s.value)) - 16;
}
```

`std::to_string` is not `constexpr` in most standard libraries yet, which is why the example converts the number by hand. The message expression is only evaluated when the assertion fails, so an expensive message costs nothing in the normal case.

### Q3: Where do these features fit compared with concepts?

They complement each other:

| Tool | Best for | Error quality |
| --- | --- | --- |
| Concepts / `requires` | Selecting overloads, constraining templates | Lists which requirement failed, can be long |
| `static_assert` with a custom message | Enforcing an invariant inside a template once it is chosen | One precise sentence you wrote |
| `= delete("reason")` | Blocking specific overloads or conversions | One precise sentence you wrote |

A good pattern is to use concepts to choose between implementations, and `static_assert` with a computed message inside the catch-all fallback, so that a type nobody planned for gets an explanation rather than a wall of candidate lists:

<!-- compile: fragment: illustrates a catch-all overload -->
```cpp
template <class T>
void serialize(const T&) {
    static_assert(false, "serialize: no overload for this type; add one or make T an aggregate");
}
```

(`static_assert(false, ...)` in a template is allowed since C++23 thanks to P2593. It only fires when the template is instantiated.)

---

## Notes

- The `= delete` message must be an unevaluated string literal. Only `static_assert` accepts computed messages.
- Deleted functions still take part in overload resolution, which is the point: they win the match and then produce the error.
- Feature-test macros: `__cpp_deleted_function` (202403L) and `__cpp_static_assert` (202306L for user-generated messages).
- Keep messages actionable: say what to do instead, not only what went wrong.
