# Implement a minimal unit-test framework with self-registering tests

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/utility/source_location>  

---

## Topic Overview

`TEST("name") { ... }` in Catch2, doctest or Google Test looks like a language feature, but it is a few lines of macros over standard C++. Building a small version explains what those frameworks do, why they need macros at all, and where their classic pitfalls come from. Three mechanisms are involved:

- **Self-registration.** Each `TEST` expands to a function plus a static object whose constructor adds the function to a global registry before `main` runs. No list of tests is maintained by hand.
- **Capturing the expression and its location.** The preprocessor's `#expr` turns the checked expression into a string, and `std::source_location` (C++20) records the line, so a failure reports what failed and where.
- **Two kinds of assertion.** `CHECK` records a failure and continues the test. `REQUIRE` stops the test by throwing an exception that the runner catches.

---

## Self-Assessment

### Q1: Implement registration, CHECK, REQUIRE and a runner

```cpp
#include <cstdio>
#include <exception>
#include <source_location>
#include <stdexcept>
#include <string>
#include <vector>

namespace mini_test {

struct TestCase {
    const char* name;
    void (*body)();
};

// A function-local static is created on first use, so registration from other
// translation units' static initializers cannot run before it exists.
inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, void (*body)()) { registry().push_back({name, body}); }
};

struct RequireFailed {};                          // thrown by REQUIRE to end the current test

inline int& failures_in_current_test() {
    static int count = 0;
    return count;
}

// The default argument is evaluated at the call site, so `where` is the line of the CHECK.
inline bool check(bool ok, const char* expression,
                  std::source_location where = std::source_location::current()) {
    if (!ok) {
        std::printf("    line %u: CHECK(%s) failed\n", static_cast<unsigned>(where.line()), expression);
        ++failures_in_current_test();
    }
    return ok;
}

inline int run_all() {
    int failed_tests = 0;
    for (const TestCase& test : registry()) {
        failures_in_current_test() = 0;
        try {
            test.body();
        } catch (const RequireFailed&) {
            std::printf("    test stopped by REQUIRE\n");
        } catch (const std::exception& e) {
            std::printf("    unexpected exception: %s\n", e.what());
            ++failures_in_current_test();
        }
        bool passed = failures_in_current_test() == 0;
        failed_tests += !passed;
        std::printf("[%s] %s\n", passed ? "PASS" : "FAIL", test.name);
    }
    std::printf("%zu tests, %d failed\n", registry().size(), failed_tests);
    return failed_tests;
}

}  // namespace mini_test

#define MT_CONCAT2(a, b) a##b
#define MT_CONCAT(a, b) MT_CONCAT2(a, b)

// TEST("name") { ... } declares a function, registers it, then opens its definition.
#define TEST(name)                                                                              \
    static void MT_CONCAT(mt_test_, __LINE__)();                                                \
    static const mini_test::Registrar MT_CONCAT(mt_registrar_, __LINE__)(name, &MT_CONCAT(mt_test_, __LINE__)); \
    static void MT_CONCAT(mt_test_, __LINE__)()

#define CHECK(expr) mini_test::check(static_cast<bool>(expr), #expr)
#define REQUIRE(expr)                                                                           \
    do {                                                                                        \
        if (!mini_test::check(static_cast<bool>(expr), #expr)) throw mini_test::RequireFailed{}; \
    } while (false)

// ---- the code under test, and its tests ----

int add(int a, int b) { return a + b; }
std::string load_config() { throw std::runtime_error("config file missing"); }

TEST("addition works") {
    CHECK(add(2, 2) == 4);
    CHECK(add(-1, 1) == 0);
}

TEST("CHECK reports and continues") {
    CHECK(add(2, 2) == 5);
    CHECK(add(2, 3) == 6);
}

TEST("REQUIRE stops the test") {
    std::vector<int> v;
    REQUIRE(!v.empty());
    CHECK(v.front() == 1);                       // not reached: front() on an empty vector would be UB
}

TEST("unexpected exceptions fail the test") {
    CHECK(load_config() == "ok");
}

int main() {
    // This demo fails three tests on purpose. A real runner would return run_all() != 0.
    return mini_test::run_all() == 3 ? 0 : 1;
}
// Output:
// [PASS] addition works
//     line 91: CHECK(add(2, 2) == 5) failed
//     line 92: CHECK(add(2, 3) == 6) failed
// [FAIL] CHECK reports and continues
//     line 97: CHECK(!v.empty()) failed
//     test stopped by REQUIRE
// [FAIL] REQUIRE stops the test
//     unexpected exception: config file missing
// [FAIL] unexpected exceptions fail the test
// 4 tests, 3 failed
```

g++ and Clang print the same report. The line numbers are lines of this program: the failing `CHECK` calls on lines 91, 92 and 97.

### Q2: Why does the registry live in a function, and why are macros unavoidable?

**The registry.** Every `TEST` creates a `static` `Registrar` object at namespace scope, and its constructor runs during dynamic initialization, before `main`. In a real project, tests are spread over many `.cpp` files, and C++ does not specify the order in which different translation units initialize their globals. A registry declared as a global `std::vector` might not be constructed yet when another file's `Registrar` pushes into it: the static initialization order fiasco. A *function-local* static is constructed the first time the function runs, so `registry()` always returns a living vector, no matter which file registers first.

One related trap is linking. If test files are compiled into a *static library*, the linker only pulls object files that resolve a needed symbol. A test file whose only content is self-registering globals resolves nothing, so it is silently dropped, along with its tests. Frameworks document this. The fixes are to link test objects directly, or to use whole-archive linker options.

**The macros.** Three things cannot be done without the preprocessor:

- `#expr` produces the source text of the expression. No C++ feature turns an expression into its spelling.
- A unique name per test, built here with `__LINE__` and token pasting (`##`). Two `TEST`s on one line would collide. Many frameworks use the widely supported, though non-standard, `__COUNTER__` instead.
- Declaring a function and an object and then *opening* a function body that the user's braces complete.

`std::source_location::current()` replaced the `__FILE__`/`__LINE__` part. As a *default argument*, it is evaluated at the call site, so `check` sees the line of each `CHECK`.

### Q3: What do real frameworks add on top of this?

The core above is about 70 lines. Production frameworks add features that each answer a practical need:

| Feature | Why |
| --- | --- |
| expression decomposition | `CHECK(a == b)` reports the *values*: "`4 == 5`". Catch2 and doctest achieve this with operator overloading: `Decomposer{} <= a == b` captures `a`, then `== b` |
| test filtering and tags | run one test or a group from the command line (`--gtest_filter`, Catch2 tags) |
| fixtures and sections | shared setup per test, or Catch2's `SECTION`s that rerun the test for each branch |
| death tests and crash handling | a crashing test must not take the whole runner down: run tests in child processes |
| reporters | JUnit XML and similar formats for CI systems |
| parameterized and generated tests | the same body with many inputs |
| thread safety | assertions from multiple threads, or parallel test execution |

When choosing a framework, doctest compiles fastest, Catch2 has the richest syntax, and Google Test with Google Mock has the most integrations. They all share this design, and knowing it helps when one of them misbehaves: a test that never runs, a check that reports the wrong line, or a static-library build that loses tests.

---

## Notes

- Self-registration is static objects whose constructors push into a registry. Make the registry a function-local static to avoid initialization-order problems.
- Test files placed in a static library can be dropped by the linker. Link test objects directly, or force whole-archive linking.
- `#expr` captures the expression text, and `std::source_location::current()` as a default argument captures the caller's line.
- Wrap multi-statement macros in `do { ... } while (false)` so they behave as a single statement after an unbraced `if`.
- `CHECK` continues after a failure, and `REQUIRE` ends the test by throwing an exception the runner catches. Exceptions escaping a test are failures, never crashes of the runner.
