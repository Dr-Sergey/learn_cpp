# Design a multi-stage std::expected pipeline architecture

**Category:** Design Patterns Modern Takes  
**Standard:** C++23  
**Reference:** <https://en.cppreference.com/w/cpp/utility/expected>  

---

## Topic Overview

Many programs are a sequence of fallible stages: read, parse, validate, transform, store. With `std::expected<T, E>` (C++23) each stage returns either its result or an error, and the monadic member functions connect the stages into a pipeline. The first failure skips all later stages, and the error arrives at the end of the chain unchanged:

```text
input ─ parse() ──────> expected<RawRecord, Error>
          .and_then(validate) ──> expected<ValidRecord, Error>    a fallible stage
          .and_then(evaluate) ──> expected<Report, Error>
          .transform(format) ───> expected<std::string, Error>    a pure stage, cannot fail
          .transform_error(add_context)                           only runs on the error track
```

| Member function | Runs when | The function returns | Use it for |
| --- | --- | --- | --- |
| `and_then(f)` | a value is present | `expected<U, E>` with the **same** `E` | a stage that can fail |
| `transform(f)` | a value is present | plain `U` (wrapped for you) | a pure stage |
| `transform_error(f)` | an error is present | a new error `E2` | adding context, converting error types |
| `or_else(f)` | an error is present | `expected<T, E2>` | recovery, fallbacks |

Designing such a pipeline is mostly about the types between the stages, and about the error type that runs alongside them.

| Aspect | `std::expected` pipeline | Exceptions |
| --- | --- | --- |
| Failure visible in the signature | yes | no |
| Control flow | linear, explicit | non-local jump |
| Cost of a failure | the cost of returning a value | stack unwinding: microseconds per throw (Q3) |
| Composition | chain stages with member calls | nested `try` blocks or one coarse handler |
| Constructors, operators, deep call chains | awkward | natural |

---

## Self-Assessment

### Q1: Chain a parse, validate and evaluate pipeline where each stage returns expected

Give every stage its own output type. The types document what each stage guarantees: a `ValidRecord` can only be produced by `validate`, so later stages never re-check. The error type records which stage failed:

```cpp
#include <iostream>
#include <string>
#include <expected>
#include <charconv>

struct Error { std::string stage; std::string detail; };

// Domain types
struct RawRecord {
    std::string name;
    std::string age_str;
    std::string score_str;
};

struct ValidRecord {
    std::string name;
    int age;
    double score;
};

struct Report {
    std::string name;
    std::string grade;
    bool eligible;
};

// Step 1: Parse CSV line
auto parse(const std::string& line)
    -> std::expected<RawRecord, Error>
{
    auto p1 = line.find(',');
    auto p2 = line.find(',', p1 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos)
        return std::unexpected(Error{"parse", "expected 3 comma-separated fields"});

    return RawRecord{
        line.substr(0, p1),
        line.substr(p1 + 1, p2 - p1 - 1),
        line.substr(p2 + 1)
    };
}

// Step 2: Validate & convert types
auto validate(RawRecord raw)
    -> std::expected<ValidRecord, Error>
{
    int age{};
    auto [p1, e1] = std::from_chars(
        raw.age_str.data(), raw.age_str.data() + raw.age_str.size(), age);
    if (e1 != std::errc{})
        return std::unexpected(Error{"validate", "invalid age: " + raw.age_str});

    if (age < 0 || age > 150)
        return std::unexpected(Error{"validate", "age out of range"});

    double score{};
    auto [p2, e2] = std::from_chars(
        raw.score_str.data(), raw.score_str.data() + raw.score_str.size(), score);
    if (e2 != std::errc{})
        return std::unexpected(Error{"validate", "invalid score: " + raw.score_str});

    return ValidRecord{raw.name, age, score};
}

// Step 3: Transform to domain output
auto evaluate(ValidRecord rec)
    -> std::expected<Report, Error>
{
    std::string grade;
    if (rec.score >= 90) grade = "A";
    else if (rec.score >= 80) grade = "B";
    else if (rec.score >= 70) grade = "C";
    else grade = "F";

    bool eligible = (rec.age >= 18 && rec.score >= 70);
    return Report{rec.name, grade, eligible};
}

int main() {
    std::string lines[] = {
        "Alice,25,92.5",
        "Bob,17,85.0",
        "Charlie,abc,70",    // Bad age
        "Diana,30"           // Missing field
    };

    for (const auto& line : lines) {
        auto result = parse(line)
            .and_then(validate)
            .and_then(evaluate)
            .transform([](Report r) {
                return r.name + ": grade=" + r.grade +
                       " eligible=" + (r.eligible ? "yes" : "no");
            });

        if (result)
            std::cout << *result << '\n';
        else
            std::cout << "[" << result.error().stage << "] "
                      << result.error().detail << '\n';
    }
    // Output:
    // Alice: grade=A eligible=yes
    // Bob: grade=B eligible=no
    // [validate] invalid age: abc
    // [parse] expected 3 comma-separated fields
}
```

The pipeline reads like the specification: parse, validate, evaluate, format. Every line is checked once, at the end. Adding a stage means inserting one more `.and_then(...)`, and the compiler rejects a stage whose input type does not match the previous output.

### Q2: Carry errors across stages and layers with transform_error

`and_then` requires every stage to use the same error type. Real systems have layers (storage, domain, API), each with errors that make sense at its level. `transform_error` converts the error at the boundary, and it runs only on the error track, so the success path pays nothing:

```cpp
#include <iostream>
#include <string>
#include <expected>

// Layer-specific error types
struct DbError  { int code; std::string detail; };
struct AppError { std::string source; std::string message; };

// Database layer returns DbError
auto db_lookup(int id)
    -> std::expected<std::string, DbError>
{
    if (id == 0) return std::unexpected(DbError{404, "record not found"});
    return "user_" + std::to_string(id);
}

// Application layer expects AppError
auto process_user(const std::string& name)
    -> std::expected<std::string, AppError>
{
    if (name.size() < 3)
        return std::unexpected(AppError{"validation", "name too short"});
    return "Processed: " + name;
}

int main() {
    // Convert DbError -> AppError at the boundary
    auto result = db_lookup(0)
        .transform_error([](DbError e) -> AppError {
            return AppError{
                "database",
                "DB error " + std::to_string(e.code) + ": " + e.detail
            };
        });
    // result is now expected<string, AppError>

    if (!result)
        std::cout << "[" << result.error().source << "] "
                  << result.error().message << '\n';
    // [database] DB error 404: record not found

    // Success path: convert error type but never invoked
    auto good = db_lookup(42)
        .transform_error([](DbError e) -> AppError {
            return AppError{"database", e.detail};  // Never called
        })
        .and_then(process_user);

    if (good) std::cout << *good << '\n';
    // Processed: user_42
}
```

The same tool adds context as an error travels outward, the value-based equivalent of "while loading the configuration: file not found". Design rules that keep error types useful:

- **One error type per layer**, converted once at the layer boundary, not a `std::string` everywhere and not one global enum for the whole program.
- **Keep the machine-readable part** (a code, an enum) separate from the human-readable message, so callers can branch on it.
- **Add context where it is known.** The parser knows the line number, and the loader knows the file name. Attach each with `transform_error` at that level instead of passing it down into every stage.
- **Recover deliberately** with `or_else`, for example by falling back to a default configuration. Do it at one level, so that a single failure is not handled twice.

### Q3: Compare the pipeline with exceptions, including the cost of failure

Both styles express the same logic. The difference is where failure is visible and what it costs. This program calls two equivalent functions 100,000 times, half of them failing. One returns an `expected`, and the other throws:

<!-- compile: flags -O2 -->
```cpp
#include <chrono>
#include <cstdio>
#include <expected>
#include <stdexcept>
#include <string>

[[gnu::noinline]] std::expected<int, std::string> half_expected(int i) {
    if (i % 2 != 0) return std::unexpected(std::string("odd"));
    return i / 2;
}

[[gnu::noinline]] int half_throwing(int i) {
    if (i % 2 != 0) throw std::invalid_argument("odd");
    return i / 2;
}

template <class F>
double ms(F f) {
    auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    const int n = 100000;                         // every second call fails
    long long sum1 = 0, sum2 = 0;
    double t_expected = ms([&] {
        for (int i = 0; i < n; ++i)
            if (auto r = half_expected(i)) sum1 += *r;
    });
    double t_throwing = ms([&] {
        for (int i = 0; i < n; ++i) {
            try { sum2 += half_throwing(i); } catch (const std::invalid_argument&) {}
        }
    });
    std::printf("same result: %s\n", sum1 == sum2 ? "yes" : "no");
    std::printf("expected:   %8.2f ms\n", t_expected);
    std::printf("exceptions: %8.2f ms  (%.0fx)\n", t_throwing, t_throwing / t_expected);
}
```

Three runs of a Clang 19 `-O2` build on Windows took 0.14 to 0.19 ms with `expected` and 105 to 146 ms with exceptions: about 2 to 3 µs per throw, roughly 730 to 780 times slower overall. On Linux, g++ 11 (which lacks `<expected>`, so `std::optional` stood in for it) took about 51 to 55 ms for the 50,000 throws, about 1 µs per throw and 85 times slower than the optional version. The exact factor depends on the platform's exception ABI and on how deep the stack is, but the conclusion holds everywhere: **a thrown exception costs microseconds, and returning an error costs about as much as returning a value.** On the success path, exceptions cost almost nothing on mainstream 64-bit ABIs.

That gives a practical rule:

- Use `std::expected` where failure is a normal outcome: parsing user input, validation, lookups that may miss, network replies. There, failures are frequent and the caller handles them immediately.
- Use exceptions for failures that are rare and handled far away (out of memory, a broken invariant, I/O failing deep inside a library), and where there is no return value to use, as in constructors and operators.
- Convert at the boundary: a pipeline stage that calls throwing code can catch locally and return `std::unexpected(...)`.

---

## Notes

- `and_then` needs the same error type on both sides. Use `transform_error` to convert before chaining stages from different layers.
- Make stage outputs distinct types (`RawRecord`, `ValidRecord`), so the compiler enforces the order of the stages.
- Keep stages small and free functions. A pipeline of named functions documents itself, while long inline lambdas hide the structure.
- Mark functions returning `expected` `[[nodiscard]]` (or the error type itself), so a result cannot be ignored silently.
- For C++17 and C++20 code, `tl::expected` provides the same interface, including the monadic functions.
