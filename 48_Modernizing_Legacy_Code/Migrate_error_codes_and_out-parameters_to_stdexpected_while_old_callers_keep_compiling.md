# Migrate error codes and out-parameters to `std::expected` while old callers keep compiling

**Category:** Modernizing Legacy Code  
**Standard:** C++23  
**Reference:** <https://en.cppreference.com/w/cpp/utility/expected>  

---

## Topic Overview

`int get_int(const std::string& key, int* value)` has two results. It returns an error code and writes the value through a pointer. The caller has to look at the first before using the second, and nothing makes sure of that. `std::expected<int, ConfigError>` (C++23) returns one object that holds either the value or the error.

A function with two hundred callers can't change its signature in one commit. So don't change it. Write the new function underneath the old one:

1. Start at the bottom, with functions that don't call others of the same kind.
2. Move the body into a new function **with a new name**, which returns `std::expected`. Q2 shows why the name matters.
3. Reduce the old function to a wrapper that translates the result back, and mark it `[[deprecated]]`.
4. Convert the callers whenever you like. Delete the wrapper when the last one is done.

What the new signature looks like depends on what the old one really said:

| Old signature | What it means | New signature |
| --- | --- | --- |
| `int get(Key, T* out)` | A value, or a reason why not | `std::expected<T, Error> read(Key)` |
| `bool find(Key, T* out)` | A value, or nothing. Not finding it is normal | `std::optional<T> find(Key)` |
| `int save(const T&)` | It worked, or a reason why not | `std::expected<void, Error> store(const T&)` |
| `FILE* open(...)`, and the reason is in `errno` | A resource, or a reason why not | `std::expected<File, std::error_code>` (Q3) |
| `void size(int* w, int* h)` | Two values, no error | `Size size()`, which returns a struct |
| `int append(Buffer* buffer)` | Changes an object that the caller already has | Keep the parameter, as a reference |

Compilers without C++23 can use `tl::expected`, a single header with the same interface. If you haven't decided yet between exceptions and return values, read [the topic on choosing an error-handling style](../11_Error_Handling/Know_when_to_use_exceptions_vs_error_codes_vs_stdexpected.md) first.

---

## Self-Assessment

### Q1: How do the old and the new interface live side by side?

This is the old code, with one caller in `main`:

```cpp
// config.cpp, as found
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

enum { CFG_OK = 0, CFG_NOT_FOUND = 1, CFG_BAD_NUMBER = 2, CFG_RANGE = 3 };

const std::map<std::string, std::string> settings = {
    {"port", "8080"}, {"timeout", "3o"}, {"workers", "900"}};

// Returns CFG_OK and writes *value, or returns an error and leaves *value alone.
int get_int(const std::string& key, int* value) {
    const auto it = settings.find(key);
    if (it == settings.end()) return CFG_NOT_FOUND;
    char* end = nullptr;
    const long number = std::strtol(it->second.c_str(), &end, 10);
    if (end == it->second.c_str() || *end != '\0') return CFG_BAD_NUMBER;
    *value = static_cast<int>(number);
    return CFG_OK;
}

int get_limited(const std::string& key, int low, int high, int* value) {
    int number = 0;
    const int error = get_int(key, &number);
    if (error) return error;
    if (number < low || number > high) return CFG_RANGE;
    *value = number;
    return CFG_OK;
}

int main() {
    for (const char* key : {"port", "timeout", "workers", "color"}) {
        int value = 0;
        const int error = get_limited(key, 1, 65535, &value);
        if (error) std::printf("%s: error %d\n", key, error);
        else std::printf("%s = %d\n", key, value);
    }
}
// Output:
// port = 8080
// timeout: error 2
// workers = 900
// color: error 1
```

In the next version, the new functions do the work, and the old ones only translate. The old caller is the same, character for character:

```cpp
// config.cpp, with both interfaces
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <map>
#include <string>

enum { CFG_OK = 0, CFG_NOT_FOUND = 1, CFG_BAD_NUMBER = 2, CFG_RANGE = 3 };
enum class ConfigError { not_found = CFG_NOT_FOUND, bad_number = CFG_BAD_NUMBER, out_of_range = CFG_RANGE };

const std::map<std::string, std::string> settings = {
    {"port", "8080"}, {"timeout", "3o"}, {"workers", "900"}};

// ---- the new functions do the work ----
[[nodiscard]] std::expected<int, ConfigError> read_int(const std::string& key) {
    const auto it = settings.find(key);
    if (it == settings.end()) return std::unexpected(ConfigError::not_found);
    char* end = nullptr;
    const long number = std::strtol(it->second.c_str(), &end, 10);
    if (end == it->second.c_str() || *end != '\0') return std::unexpected(ConfigError::bad_number);
    return static_cast<int>(number);
}

[[nodiscard]] std::expected<int, ConfigError> read_limited(const std::string& key, int low, int high) {
    const auto number = read_int(key);
    if (number && (*number < low || *number > high)) return std::unexpected(ConfigError::out_of_range);
    return number;                                      // the value, or the error from read_int
}

// ---- the old functions translate ----
int to_code(const std::expected<int, ConfigError>& result, int* value) {
    if (!result) return static_cast<int>(result.error());
    *value = *result;                                   // written only on success, as before
    return CFG_OK;
}
[[deprecated("use read_int")]]
int get_int(const std::string& key, int* value) { return to_code(read_int(key), value); }
[[deprecated("use read_limited")]]
int get_limited(const std::string& key, int low, int high, int* value) {
    return to_code(read_limited(key, low, high), value);
}

int main() {
    // An old caller. Nothing in it has changed.
    for (const char* key : {"port", "timeout", "workers", "color"}) {
        int value = 0;
        const int error = get_limited(key, 1, 65535, &value);
        if (error) std::printf("%s: error %d\n", key, error);
        else std::printf("%s = %d\n", key, value);
    }
    // New callers.
    if (const auto workers = read_limited("workers", 1, 64)) std::printf("%d workers\n", *workers);
    else if (workers.error() == ConfigError::out_of_range) std::puts("workers: out of range");
    std::printf("retries = %d\n", read_int("retries").value_or(3));
}
// Output:
// port = 8080
// timeout: error 2
// workers = 900
// color: error 1
// workers: out of range
// retries = 3
```

- **The old caller prints the same four lines.** The numbers match because `ConfigError` has the values of the old constants.
- **The wrapper leaves `*value` alone on failure, as the old function did.** Check this in your code. Callers may depend on it: `int retries = 3; get_int("retries", &retries);` ignores the error on purpose and keeps the 3. In the new style, that is `read_int("retries").value_or(3)`.
- **`read_limited` returns the error from `read_int` unchanged.** Both functions return the same type, so `return number;` is enough. With different value types, it would be `return std::unexpected(number.error());`.
- **The parsing hasn't changed.** `strtol` has its flaws, but the commit that changes the interface should change nothing else. `std::from_chars` can come later. It isn't an exact replacement: `strtol` skips leading spaces, and `std::from_chars` fails on them.

### Q2: Which leftovers of the old style compile and do the wrong thing?

With error codes, 0 means success, so "true" means failure. With `std::expected`, "true" means success. And an old error constant is an `int`, which may also be a perfectly good value:

```cpp
#include <cstdio>
#include <expected>
#include <string>

enum { CFG_OK = 0, CFG_NOT_FOUND = 1 };
enum class ConfigError { not_found = 1, bad_number = 2 };

std::expected<int, ConfigError> read_int(const std::string& key) {
    if (key == "port") return 8080;
    return CFG_NOT_FOUND;                       // left over from the old version
}

std::expected<void, ConfigError> save(const std::string& name) {
    if (name.empty()) return std::unexpected(ConfigError::not_found);
    return {};
}

std::expected<bool, ConfigError> read_flag(const std::string& key) {
    if (key == "verbose") return false;         // the setting exists, and it is off
    return std::unexpected(ConfigError::not_found);
}

int main() {
    const auto color = read_int("color");
    std::printf("color: %s, value %d\n", color ? "success" : "error", color.value_or(-1));
    if (save("app.cfg")) std::puts("save: reported as failed");
    if (read_flag("verbose")) std::puts("verbose: reported as on");
}
// Output:
// color: success, value 1
// save: reported as failed
// verbose: reported as on
```

All three lines are wrong, and Clang 19 has no warning for any of them, even with `-Wall -Wextra`:

| Leftover | What it does now | How to prevent it |
| --- | --- | --- |
| `return CFG_NOT_FOUND;` in the new function | Returns success, with the value 1 | Use an `enum class` for the errors. `return ConfigError::not_found;` is an error, and the compiler makes you write `std::unexpected` |
| `if (save(file))`, meaning "if it failed" | Runs the error handling when it worked | Give the new function a new name, so that no old call can reach it |
| `if (read_flag("verbose"))` | Asks whether there was an error, not whether the flag is set | Write `read_flag("verbose").value_or(false)`, or avoid `std::expected<bool, E>` |
| `read_int("port") != 0` | Compares the value with 0. An error is also "not equal" | As above: a new name |

Other leftovers don't compile: `int error = save(file);`, `save(file) != 0`, and any call that still passes the out-parameter. So a function without an out-parameter is the dangerous kind, because its calls look the same before and after.

Some old functions have more than one success code, for example 0 for "read" and -1 for "read, but from the backup". The second one isn't an error. Return a struct as the value, with a member that says where the data came from.

The last thing to check is an ignored result. Put `[[nodiscard]]` on every new function. Microsoft's standard library has it on `std::expected` itself, so that Clang and MSVC warn about any ignored result there. The standard doesn't ask for this, so don't rely on it elsewhere.

### Q3: How do errors get through the layers, and out to C code at both ends?

Convert at the borders, and use one style in between:

```cpp
#include <cerrno>
#include <cstdio>
#include <expected>
#include <memory>
#include <string>
#include <system_error>

// ---- bottom border: a C function that returns null and sets errno ----
struct CloseFile { void operator()(std::FILE* file) const { std::fclose(file); } };
using File = std::unique_ptr<std::FILE, CloseFile>;

std::expected<File, std::error_code> open_file(const std::string& path) {
    File file(std::fopen(path.c_str(), "rb"));
    if (!file) return std::unexpected(std::error_code(errno, std::generic_category()));
    return file;
}

// ---- in between: only the steps, errors pass through ----
struct LoadError { std::string path; std::error_code cause; };

std::expected<std::string, LoadError> load(const std::string& path) {
    return open_file(path)
        .transform([](const File& file) {
            std::string text(5, '\0');
            text.resize(std::fread(text.data(), 1, text.size(), file.get()));
            return text;
        })
        .transform_error([&](std::error_code cause) { return LoadError{path, cause}; });
}

// ---- top border: C callers want a number, and must never see an exception ----
extern "C" int app_load(const char* path, char* buffer, unsigned size) noexcept try {
    const auto text = load(path);
    if (!text) return text.error().cause == std::errc::no_such_file_or_directory ? 1 : 2;
    if (text->size() >= size) return 3;
    text->copy(buffer, text->size());
    buffer[text->size()] = '\0';
    return 0;
} catch (...) {
    return 99;
}

int main() {
    if (std::FILE* file = std::fopen("greeting.txt", "wb")) {
        std::fputs("hello, world", file);
        std::fclose(file);
    }
    for (const char* path : {"greeting.txt", "missing.txt"}) {
        if (const auto text = load(path)) std::printf("%s: %s\n", path, text->c_str());
        else std::printf("%s: %s\n", text.error().path.c_str(),
                         text.error().cause == std::errc::no_such_file_or_directory ? "not found" : "other error");
        char buffer[8] = "";
        const int code = app_load(path, buffer, sizeof buffer);
        std::printf("app_load: %d \"%s\"\n", code, buffer);
    }
    std::remove("greeting.txt");
}
// Output:
// greeting.txt: hello
// app_load: 0 "hello"
// missing.txt: not found
// app_load: 1 ""
```

- **At the bottom, `open_file` turns a null pointer and `errno` into a `std::error_code`.** It reads `errno` right after the call, before anything else can change it. The file closes itself, so no error path has to remember it.
- **In the middle, `load` lists only the steps.** `transform` runs if there is a value, and an error goes past it. `transform_error` adds the path, which only this layer knows. [The topic on monadic operations](../11_Error_Handling/Use_stdexpected_monadic_operations_transform_and_then_or_else.md) covers the whole set. If a step needs a loop or has several exits, `if (!result) return std::unexpected(result.error());` is easier to read, and easier to step through in a debugger.
- **At the top, `app_load` goes back to numbers**, because its callers are written in C. It catches every exception as well: `std::string` can throw, and C code can't handle that.

Decide early which error type each layer returns. One `enum class` per library is easy to compare in tests. `std::error_code` fits where most errors come from the operating system. A struct, as in `load`, carries details for the message. [The topic on error propagation across library boundaries](../11_Error_Handling/Design_structured_error_propagation_across_library_boundaries.md) goes further into this.

---

## Notes

- Put the new function underneath the old one, and keep the old signature as a deprecated wrapper. No caller has to change on the same day.
- Give the new function a new name. An `if` around the old call would compile with the opposite meaning.
- Use an `enum class` for errors. With plain `enum` constants or macros, a forgotten `return CFG_NOT_FOUND;` becomes a success.
- Keep what the old function did with its out-parameter on failure. `value_or` replaces the idiom of a preset default.
- Return `std::optional` when "nothing there" isn't an error, and a struct when there are several values.
- Convert to and from C at the borders only, and let no exception pass through a function that C code calls.
