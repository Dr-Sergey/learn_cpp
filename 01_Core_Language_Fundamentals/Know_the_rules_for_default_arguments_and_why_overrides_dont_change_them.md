# Know the rules for default arguments, and why overrides don't change them

**Category:** Core Language Fundamentals  
**Standard:** C++98, C++20 (designated initializers as an alternative, C++20)  
**Reference:** <https://en.cppreference.com/w/cpp/language/default_arguments>  

---

## Topic Overview

A default argument lets callers omit trailing arguments: `void connect(std::string host, int port = 443);`. The feature is simple, but its rules surprise people who know default arguments from other languages:

| Rule | Consequence |
| --- | --- |
| Defaults are filled in **at the call site, by the compiler** | they depend on the *static* type the call goes through, so virtual overrides do not change them (Q1) |
| A default expression is **evaluated on every call** that uses it | unlike Python, `f(int id = next_id())` calls `next_id()` each time (Q2) |
| Only **trailing** parameters can have defaults | `void f(int a = 1, int b);` is an error, unless `b` got a default in an earlier declaration |
| A later declaration in the same scope may **add** defaults, but not **repeat or change** them | put defaults on the declaration in the header, not on the definition |
| Defaults are **not part of the function type** | a function pointer, `std::function` or template that receives the function never sees them |
| A default cannot use other parameters or `this` | `void f(int a, int b = a);` is ill-formed |
| Lambdas may have defaults (C++14) | the same rules apply to their call operator |

---

## Self-Assessment

### Q1: Why does a call through a base-class reference use the base class's default?

The compiler inserts the default argument where the call is written, based on the declaration it sees there: the static type. The virtual dispatch that picks the function to run happens later, at run time. A call through `Shape&` therefore runs `Circle::draw` with `Shape`'s default:

```cpp
#include <iostream>
#include <string>

struct Shape {
    virtual ~Shape() = default;
    virtual void draw(std::string color = "red") const { std::cout << "Shape in " << color << '\n'; }
};

struct Circle : Shape {
    void draw(std::string color = "blue") const override { std::cout << "Circle in " << color << '\n'; }
};

int main() {
    Circle c;
    const Shape& s = c;
    c.draw();          // static type Circle: Circle's default
    s.draw();          // static type Shape: Shape's default, but Circle's function
    s.draw("green");   // no default involved
}
// Output:
// Circle in blue
// Circle in red
// Circle in green
```

The same function, called on the same object, behaves differently depending on the expression used to call it. The C++ Core Guidelines rule C.140 says: do not give a virtual function and its override different default arguments. Two safe designs:

- Declare defaults only in the base class and none in the overrides.
- Better: put no defaults on virtual functions at all. Offer a non-virtual public overload with the default that forwards to the virtual function (the Non-Virtual Interface idiom). clang-tidy's `google-default-arguments` check flags default arguments on virtual functions.

### Q2: When is a default argument evaluated, and where should it be declared?

A default argument is an expression that is evaluated anew at every call that omits the argument. Defaults can be added in a later declaration of the same function, as long as each parameter gets its default only once:

```cpp
#include <cstdio>

int counter = 0;
int next_id() { return ++counter; }

void show(int id = next_id()) { std::printf("id %d\n", id); }   // evaluated per call

void connect(const char* host, int port);          // first declaration: no defaults
void connect(const char* host, int port = 443);    // a later declaration adds one
void connect(const char* host, int port) { std::printf("%s:%d\n", host, port); }

int main() {
    show();
    show();
    show(10);       // explicit argument: next_id() is not called
    show();
    connect("example.com");
}
// Output:
// id 1
// id 2
// id 10
// id 3
// example.com:443
```

In practice:

- **Put defaults on the declaration in the header**, and leave them off the out-of-line definition. Repeating a default in the definition is an error, because a parameter may not get a default twice in the same scope.
- **Never give the same function different defaults in different translation units.** That violates the One Definition Rule, no diagnostic is required, and callers silently disagree about the value.
- **Changing a default is a source-level change for callers**: their code must be recompiled to pick up the new value. A library that changes a default in a header, while old binaries keep calling the old way, is changing behavior silently. Overloads or an options struct avoid this.

### Q3: What are the alternatives when defaults get complicated?

Defaults work well for one or two trailing parameters. Beyond that, callers have to spell out every earlier argument to change a later one, and a sequence like `f(x, true, false, 0, 5000)` is unreadable. Three alternatives:

- **Overloads.** `connect(host)` forwards to `connect(host, 443)`. Each overload is a real function, so it can be passed around, and changing the forwarded value needs no recompilation of callers if it lives in a `.cpp` file.
- **An options struct with designated initializers (C++20).** Callers name only what they change:

```cpp
#include <cstdio>
#include <string>

struct ConnectOptions {
    std::string host = "localhost";
    int port = 443;
    bool tls = true;
    int timeout_ms = 5000;
};

void connect(const ConnectOptions& o) {
    std::printf("%s:%d tls=%s timeout=%dms\n", o.host.c_str(), o.port, o.tls ? "on" : "off", o.timeout_ms);
}

int main() {
    connect({});                                          // all defaults
    connect({.host = "example.com", .timeout_ms = 250});  // name only what differs
    connect({.port = 8080, .tls = false});
}
// Output:
// localhost:443 tls=on timeout=5000ms
// example.com:443 tls=on timeout=250ms
// localhost:8080 tls=off timeout=5000ms
```

- **`std::optional` parameters** say "this value may be absent" explicitly, for example `std::optional<std::chrono::milliseconds> timeout = std::nullopt`. Use this when the absence of a value means something different from any particular value.

Designated initializers must appear in declaration order and cannot be mixed with positional ones. The struct must stay an aggregate: no user-declared constructors, no private members.

---

## Notes

- Defaults are substituted at the call site from the declaration the compiler sees, so the static type decides, never the dynamic type.
- Each default expression is evaluated per call. A default can be any expression valid at the declaration, including function calls and globals, but not other parameters or `this`.
- Taking the address of a function drops its defaults: `void (*p)(const char*, int) = connect;` must be called with both arguments.
- Template parameters have their own defaults (`template <class T = int>`), with different rules: they are part of the template, and a later declaration may add them under similar restrictions.
- Prefer an options struct over long parameter lists with several defaults, and avoid defaults on virtual functions.
