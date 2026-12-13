# Implement railway-oriented programming for error handling

**Category:** Functional Programming Patterns  
**Standard:** C++23  
**Reference:** <https://fsharpforfunandprofit.com/rop/>  

---

## Topic Overview

Railway-oriented programming (ROP) pictures a computation as two parallel tracks. A value starts on the success track. Each step is a switch that either keeps it there or diverts it to the error track, and once on the error track, it passes every later step untouched to the end of the line:

```text
success track: ──[parse]──[validate]──[format]──> value
                    │          │          │
error track:   ─────┴──────────┴──────────┴─────> error
```

C++23 gives both `std::optional` and `std::expected` the operations that build such tracks. They are the same operations that functional languages call `map` and `bind`:

| Railway piece | C++23 member | FP name | What it does |
| --- | --- | --- | --- |
| a switch: a step that can fail | `and_then(f)`, `f` returns `optional`/`expected` | bind, flatMap, `>>=` | on success, call `f`, whose result decides the track |
| a plain step that cannot fail | `transform(f)`, `f` returns a plain value | map, fmap | on success, call `f` and wrap its result |
| a step on the error track | `transform_error(f)` (`expected` only) | mapError | change the error, stay on the error track |
| a recovery switch back to success | `or_else(f)` | `orElse`, catch | on failure, call `f`, which may produce a value again |

The payoff is code that shows the happy path top to bottom, with error propagation in the types instead of in repeated `if (!r) return r.error();` blocks.

---

## Self-Assessment

### Q1: Build a railway with std::expected, and the same shape with std::optional

`std::expected<T, E>` is the two-track type: success carries a `T`, failure carries an `E` that explains why. `std::optional<T>` is the same shape when there is nothing to explain, only absence:

```cpp
#include <charconv>
#include <expected>
#include <iostream>
#include <map>
#include <optional>
#include <string>

template <class T>
using Result = std::expected<T, std::string>;

Result<int> parse_age(const std::string& s) {
    int age = 0;
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), age);
    if (ec != std::errc{} || end != s.data() + s.size())
        return std::unexpected("not a number: " + s);
    return age;
}

Result<int> validate_age(int age) {
    if (age < 0 || age > 150) return std::unexpected("age out of range: " + std::to_string(age));
    return age;
}

Result<std::string> process(const std::string& input) {
    return parse_age(input)                                  // switch
        .and_then(validate_age)                              // switch
        .transform([](int a) { return "age " + std::to_string(a); })   // plain step
        .transform_error([&](std::string e) { return "field 'age': " + e; });
}

// The same shape with optional: lookups that may find nothing.
const std::map<std::string, int> user_ids = {{"ada", 1}, {"linus", 2}};
const std::map<int, std::string> cities = {{1, "London"}};

std::optional<int> find_user(const std::string& name) {
    auto it = user_ids.find(name);
    return it == user_ids.end() ? std::nullopt : std::optional(it->second);
}
std::optional<std::string> find_city(int id) {
    auto it = cities.find(id);
    return it == cities.end() ? std::nullopt : std::optional(it->second);
}

int main() {
    for (auto input : {"42", "abc", "999"}) {
        auto r = process(input);
        std::cout << (r ? *r : r.error()) << '\n';
    }
    for (auto name : {"ada", "linus", "grace"})
        std::cout << name << ": " << find_user(name).and_then(find_city).value_or("unknown") << '\n';
}
// Output:
// age 42
// field 'age': not a number: abc
// field 'age': age out of range: 999
// ada: London
// linus: unknown
// grace: unknown
```

The optional chain cannot tell "no such user" (grace) from "user without a city" (linus). When the caller needs that distinction, switch to `expected` with an error that says which lookup failed. Optional is the right choice only when absence is all there is to know.

### Q2: Implement and_then and transform for your own Result type

The standard types are not magic. A minimal `Result` built on `std::variant` shows exactly what `and_then` and `transform` do, and it is also how pre-C++23 libraries such as `tl::expected` and Boost.Outcome provide the same operations:

```cpp
#include <charconv>
#include <cstdio>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

template <class E>
struct Err { E error; };

template <class T, class E>
class Result {
public:
    Result(T value) : data_(std::in_place_index<0>, std::move(value)) {}
    Result(Err<E> e) : data_(std::in_place_index<1>, std::move(e.error)) {}

    bool ok() const { return data_.index() == 0; }
    const T& value() const { return std::get<0>(data_); }
    const E& error() const { return std::get<1>(data_); }

    // bind: f takes a T and returns Result<U, E> itself
    template <class F>
    auto and_then(F&& f) const -> std::invoke_result_t<F, const T&> {
        if (ok()) return std::invoke(std::forward<F>(f), value());
        return Err<E>{error()};                       // stay on the error track
    }

    // map: f takes a T and returns a plain U, which gets wrapped
    template <class F>
    auto transform(F&& f) const -> Result<std::invoke_result_t<F, const T&>, E> {
        if (ok()) return std::invoke(std::forward<F>(f), value());
        return Err<E>{error()};
    }

private:
    std::variant<T, E> data_;   // in_place_index keeps T and E apart even when they are the same type
};

Result<int, std::string> parse_int(const std::string& s) {
    int v = 0;
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || end != s.data() + s.size()) return Err<std::string>{"not a number: " + s};
    return v;
}

Result<int, std::string> non_negative(int v) {
    if (v < 0) return Err<std::string>{"negative: " + std::to_string(v)};
    return v;
}

int main() {
    for (const char* input : {"21", "-5", "x1"}) {
        auto r = parse_int(input).and_then(non_negative).transform([](int v) { return v * 2; });
        if (r.ok()) std::printf("%s -> %d\n", input, r.value());
        else        std::printf("%s -> error: %s\n", input, r.error().c_str());
    }
}
// Output:
// 21 -> 42
// -5 -> error: negative: -5
// x1 -> error: not a number: x1
```

The two functions differ only in who builds the result. `and_then` returns what `f` returns, so `f` decides the track. `transform` wraps `f`'s plain value, so it cannot leave the success track. Good implementations also obey the monad laws, which make refactoring safe. For example, `Result(x).and_then(f)` must equal `f(x)`, and chaining `and_then(f)` then `and_then(g)` must equal `and_then` of "f followed by g". These laws guarantee that splitting or merging pipeline steps never changes behavior.

### Q3: Collect all errors instead of stopping at the first

`and_then` is *fail-fast*: the first error ends the pipeline. That is right when steps depend on each other, because there is nothing to validate without a parsed value. For independent checks, such as the fields of a form, users want every problem at once. Accumulate errors into a list and decide at the end:

```cpp
#include <charconv>
#include <expected>
#include <iostream>
#include <string>
#include <vector>

struct Form { std::string name, age, email; };
struct User { std::string name; int age; std::string email; };

std::expected<User, std::vector<std::string>> validate(const Form& f) {
    std::vector<std::string> errors;                 // every independent check adds to this

    if (f.name.empty()) errors.push_back("name is required");

    int age = 0;
    auto [end, ec] = std::from_chars(f.age.data(), f.age.data() + f.age.size(), age);
    if (ec != std::errc{} || end != f.age.data() + f.age.size()) errors.push_back("age must be a number");
    else if (age < 0 || age > 150) errors.push_back("age is out of range");

    if (f.email.find('@') == std::string::npos) errors.push_back("email needs an @");

    if (!errors.empty()) return std::unexpected(std::move(errors));
    return User{f.name, age, f.email};
}

int main() {
    for (const Form& f : {Form{"Ada", "36", "ada@example.com"}, Form{"", "abc", "nobody"}}) {
        auto user = validate(f);
        if (user) {
            std::cout << "ok: " << user->name << ", " << user->age << '\n';
        } else {
            std::cout << user.error().size() << " problems:\n";
            for (const auto& e : user.error()) std::cout << "  - " << e << '\n';
        }
    }
}
// Output:
// ok: Ada, 36
// 3 problems:
//   - name is required
//   - age must be a number
//   - email needs an @
```

In FP terms, accumulation is *applicative* validation, and fail-fast chaining is *monadic*. Real code mixes them: accumulate the independent field checks, then `and_then` into steps that need the validated `User`, such as a uniqueness check against a database.

---

## Notes

- `and_then` for steps that can fail, `transform` for steps that cannot, `transform_error` to change the error, and `or_else` to recover. Choosing the wrong one is a compile error, not a silent bug.
- Rust's `?` operator does the same thing with early returns: `let age = parse_age(s)?;` returns the error to the caller. C++ has no `?`, so chained calls are the idiomatic equivalent, or an explicit `if (!r) return std::unexpected(r.error());`.
- `std::optional`'s monadic functions (C++23) are the right tool when absence needs no explanation. As soon as the caller would ask "why", use `std::expected`.
- Keep steps as named functions. A pipeline of names documents the flow, and the steps can be tested one by one.
- Before C++23, `tl::expected` and Boost.Outcome provide the same operations.
