# Replace C-style casts and find the ones that act as `reinterpret_cast`

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++20  
**Reference:** <https://en.cppreference.com/w/cpp/language/explicit_cast>  

---

## Topic Overview

`(T)x` doesn't say what it does. The compiler tries five interpretations in this order and uses the first one that fits:

1. `const_cast`
2. `static_cast`
3. `static_cast` followed by `const_cast`
4. `reinterpret_cast`
5. `reinterpret_cast` followed by `const_cast`

The same notation can convert an `int` to a `double`, or take a pointer to one class and claim that it points to another. An old codebase has thousands of these casts. Nearly all are harmless arithmetic. The point of converting them is to find the few that aren't.

The conversion works file by file:

1. Turn on `-Wold-style-cast` (GCC and Clang) and [record today's count in the warning baseline](Get_a_legacy_build_free_of_warnings_gradually_record_a_baseline_allow_no_new_ones.md). In Visual Studio, the C++ Core Guidelines checker reports C-style casts as C26493.
2. In one file, write `static_cast` for every cast. Whatever doesn't compile is a cast that needs thought (Q2).
3. Lock the finished file or library with `-Werror=old-style-cast` (Q3).

Often the right replacement isn't a cast at all:

| What the old cast does | What to write |
| --- | --- |
| Converts a number, on purpose | `static_cast<double>(sum)` |
| Converts a number that should always fit | A checked conversion (Q3) |
| Turns a `T*` into `void*`, or a derived pointer into a base pointer | Nothing, the conversion is implicit |
| Turns a `void*` back into the `T*` it came from | `static_cast<T*>(p)` |
| Goes down a class hierarchy | `static_cast` if the type is certain, `dynamic_cast` if it isn't |
| Removes `const` to call an old C function | `const_cast`, in one wrapper function |
| Looks at the bytes of an object | [`std::as_bytes`](Find_raw_pointer_arithmetic_with_-Wunsafe-buffer-usage_and_move_it_to_stdspan.md) or `std::bit_cast` (C++20), or `std::memcpy` |
| Changes the type of a function pointer | No cast: give the function the right signature |
| Discards a value, `(void)x` | Keep it, or use `[[maybe_unused]]` |

This topic is about finding and replacing the old casts. For what each named cast does, see [the topic on the four named casts](../01_Core_Language_Fundamentals/Understand_the_difference_between_static_cast_reinterpret_cast_const_cast_and_dy.md).

---

## Self-Assessment

### Q1: How can the same cast be right in one place and wrong in another?

It depends on what the compiler has seen by then. The two functions below contain the same cast. One stands before the definition of `Button`, the other after it:

```cpp
#include <cstdint>
#include <iostream>

struct Listener {
    virtual ~Listener() = default;
    virtual void on_event() { std::cout << "event\n"; }
};

class Button;                                   // forward declaration: no base classes known

Listener* before(Button* button) {
    return (Listener*)button;                   // compiles, and acts as reinterpret_cast
}

struct Widget {
    virtual ~Widget() = default;
    int x = 0, y = 0;
};

class Button : public Widget, public Listener {};

Listener* after(Button* button) {
    return (Listener*)button;                   // the same expression, now a static_cast
}

long long offset(const void* from, const void* to) {
    return static_cast<long long>(reinterpret_cast<std::uintptr_t>(to) -
                                  reinterpret_cast<std::uintptr_t>(from));
}

int main() {
    Button button;
    std::cout << "before the definition: Listener at offset " << offset(&button, before(&button)) << "\n";
    std::cout << "after the definition:  Listener at offset " << offset(&button, after(&button)) << "\n";
}
// Output:
// before the definition: Listener at offset 0
// after the definition:  Listener at offset 16
```

A `Button` contains a `Widget` and, 16 bytes further on, a `Listener`. A correct conversion to `Listener*` has to add those 16 bytes. After the definition, the compiler knows that `Listener` is a base class, uses `static_cast`, and adds them. Before the definition, it doesn't know that the two types are related. It uses `reinterpret_cast`, and the pointer still points at the `Widget` part.

Calling `on_event()` through that pointer is undefined behavior. With a virtual `draw()` in `Widget`, both Clang 19 on Windows and GCC 11 on Linux call `draw()` instead, because its entry comes at the same position in the other vtable. UndefinedBehaviorSanitizer names the problem:

```text
call.cpp:7:43: runtime error: member call on address 0x7ffe2f76fa30 which does not point to an object of type 'Listener'
0x7ffe2f76fa30: note: object is of type 'Button'
```

The standard says it is unspecified which of the two casts is used when one of the classes is incomplete. So the code compiles, and `-Wall -Wextra` is silent.

In a legacy codebase this bug can arrive with a cleanup. Somebody speeds up the build by replacing `#include "button.h"` with `class Button;`, everything still compiles, and the cast has changed its meaning. A named cast turns that into an error:

```text
error: static_cast from 'Button *' to 'Listener *', which are not related by inheritance, is not allowed
note: 'Button' is incomplete
```

Without any cast it's an error too, and `return button;` is all that this function needs. **So convert the casts first, and trim the includes afterwards.**

### Q2: How do you convert a file without studying every cast?

Let the compiler sort them. This file has seven C-style casts:

```cpp
// gateway.cpp
#include <cstdio>
#include <string>
#include <vector>

typedef void (*Handler)(void* context);
void on_alarm(int* level) { std::printf("alarm %d\n", *level); }
void run_handler(Handler handler, void* context) { handler(context); }

void c_log(char* text) { std::puts(text); }                    // old C API: never writes to text

struct Header { unsigned short kind, length; };
unsigned checksum(const unsigned char* bytes, int count) {
    unsigned sum = 0;
    for (int i = 0; i < count; ++i) sum += bytes[i];
    return sum;
}

double average(const std::vector<int>& values) {
    int sum = 0;
    for (int value : values) sum += value;
    return (double)sum / (int)values.size();
}

void report(const std::string& name, const Header& header, int level) {
    c_log((char*)name.c_str());
    std::printf("checksum %u\n", checksum((const unsigned char*)&header, (int)sizeof header));
    run_handler((Handler)on_alarm, (void*)&level);
}

int main() {
    std::printf("average %.2f\n", average({1, 2, 4}));
    report("gateway", Header{1, 2}, 3);
}
```

Replace all seven with `static_cast` and compile. Four are accepted: three number conversions and the one to `void*`. Clang rejects the other three:

```text
gateway.cpp:26:11: error: static_cast from 'const char *' to 'char *' is not allowed
gateway.cpp:27:43: error: static_cast from 'const Header *' to 'const unsigned char *' is not allowed
gateway.cpp:28:17: error: static_cast from 'void (*)(int *)' to 'Handler' (aka 'void (*)(void *)') is not allowed
```

That is the list of casts to think about, and each one has a different answer:

```cpp
// gateway.cpp, without C-style casts
#include <cstddef>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

typedef void (*Handler)(void* context);
void on_alarm(void* context) { std::printf("alarm %d\n", *static_cast<int*>(context)); }
void run_handler(Handler handler, void* context) { handler(context); }

void c_log(char* text) { std::puts(text); }                    // old C API: never writes to text
void log_text(const std::string& text) { c_log(const_cast<char*>(text.c_str())); }

struct Header { unsigned short kind, length; };
unsigned checksum(std::span<const std::byte> bytes) {
    unsigned sum = 0;
    for (std::byte byte : bytes) sum += std::to_integer<unsigned>(byte);
    return sum;
}

double average(const std::vector<int>& values) {
    int sum = 0;
    for (int value : values) sum += value;
    return static_cast<double>(sum) / static_cast<double>(values.size());
}

void report(const std::string& name, const Header& header, int level) {
    log_text(name);
    std::printf("checksum %u\n", checksum(std::as_bytes(std::span(&header, 1))));
    run_handler(on_alarm, &level);
}

int main() {
    std::printf("average %.2f\n", average({1, 2, 4}));
    report("gateway", Header{1, 2}, 3);
}
// Output:
// average 2.33
// gateway
// checksum 3
// alarm 3
```

- **`c_log` takes a `char*` that it never writes to.** That needs a `const_cast`, once, in a wrapper that explains why it is safe. The callers use the wrapper. If `c_log` did write, the cast would have been hiding a bug: `name.c_str()` must not be modified.
- **`checksum` wants bytes.** `std::as_bytes` provides them without a cast, together with their number, so the caller can no longer pass the wrong size.
- **`on_alarm` has the wrong signature.** A handler gets a `void*`, and this one takes an `int*`. Calling a function through a pointer to another function type is undefined behavior, even though it works on common platforms. The fix is to declare the parameter as `void*` and convert inside, where a `static_cast` is correct. Then nothing has to be cast at the call.

The output is the same before and after, which is what a [golden-master test](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md) checks for the whole program.

`clang-tidy` can do the typing. Its check `google-readability-casting` rewrites C-style casts with `--fix`. In the three lines above, it writes these calls:

<!-- compile: fragment: the calls from three lines of the rewritten file -->
```cpp
c_log(const_cast<char*>(name.c_str()));
checksum(reinterpret_cast<const unsigned char*>(&header), static_cast<int>(sizeof header));
run_handler(reinterpret_cast<Handler>(on_alarm), (void*)&level);
```

This keeps the behavior, including the undefined call through `Handler`, and now that call looks deliberate. So use the tool for the volume, and then search the diff for `reinterpret_cast` and `const_cast`. Each one it wrote is a decision that nobody has made yet.

### Q3: What else can a C-style cast hide, and how do you keep new ones out?

Here are three more things it hides, and one gap in the warning:

| Old code | What it hides | With a named cast |
| --- | --- | --- |
| `(Base*)derived` where `Base` is a private base class | It ignores `private` | `error: cannot cast 'Derived' to its private base class 'Base'` |
| `(int)file_size` | The value may not fit | `static_cast` compiles too, so the check must be written |
| `(char*)buffer` after somebody changes `buffer` from `void*` to `const void*` | It now removes `const` as well | `error: static_cast from 'const void *' to 'char *' casts away qualifiers` |
| `ListenerPtr(button)`, a cast that looks like a function call | Everything a C-style cast hides | `ListenerPtr{button}` is an error |

The last row is the gap. `T(x)` with one argument means exactly the same as `(T)x`, but `-Wold-style-cast` doesn't report it, neither in GCC nor in Clang. `google-readability-casting` does. With braces, a pointer or number type accepts only implicit conversions, and a narrowing one is an error.

Narrowing deserves a function of its own, because `static_cast<int>` only says that somebody wanted an `int`. It doesn't say that the value fits:

```cpp
#include <concepts>
#include <iostream>
#include <stdexcept>
#include <utility>

// For values that are expected to fit: a static_cast that checks the expectation.
template <std::integral To, std::integral From>
constexpr To checked_cast(From value) {
    if (!std::in_range<To>(value)) throw std::range_error("value does not fit the target type");
    return static_cast<To>(value);
}

int main() {
    const long long file_size = 3'000'000'000;
    std::cout << "static_cast:  " << static_cast<int>(file_size) << "\n";
    try {
        const int size = checked_cast<int>(file_size);
        std::cout << "checked_cast: " << size << "\n";
    } catch (const std::range_error& error) {
        std::cout << "checked_cast: " << error.what() << "\n";
    }
}
// Output:
// static_cast:  -1294967296
// checked_cast: value does not fit the target type
```

`std::in_range` (C++20) compares the values and not the converted types, so it is right for every mix of signed and unsigned. Use `checked_cast` where a value that doesn't fit would be a bug, and keep `static_cast` for intended truncation. The Guidelines Support Library has the same idea ready-made as `gsl::narrow`. [The topic on safe integer comparison](../23_Safety_and_Security/Use_stdcmp_less_stdin_range_and_safe_integer_comparison_C++20.md) covers the comparisons themselves.

When a library has no casts left, lock it, so that they don't come back:

```cmake
target_compile_options(gateway PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Werror=old-style-cast>)
```

Macros from C headers can get in the way here. `#define VENDOR_INVALID ((void*)-1)` contains a cast that expands in your file, and the warning counts it as yours. Put the vendor's directory on the include path with `-isystem` instead of `-I` (in CMake, `target_include_directories(... SYSTEM ...)`). GCC and Clang then stay quiet about casts that come from its macros.

---

## Notes

- A C-style cast is a `const_cast`, a `static_cast` or a `reinterpret_cast`, depending on what the compiler knows at that point. With a forward-declared class, it silently becomes a `reinterpret_cast`.
- Convert casts before you replace includes with forward declarations.
- Write `static_cast` everywhere first. The errors are the short list that needs a decision, and the best decision is often to change a signature so that no cast is needed.
- Review every `reinterpret_cast` and `const_cast` that a tool writes for you.
- `T(x)` is a C-style cast too, and `-Wold-style-cast` doesn't report it.
- `static_cast<int>` doesn't check anything. Use `std::in_range` when a value has to fit.
