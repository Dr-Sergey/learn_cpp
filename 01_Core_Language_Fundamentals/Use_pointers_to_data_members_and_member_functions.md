# Use pointers to data members and member functions

**Category:** Core Language Fundamentals  
**Standard:** C++98, C++17, C++20 (`std::invoke` C++17; `std::bind_front` and ranges projections C++20)  
**Reference:** <https://en.cppreference.com/w/cpp/language/pointer#Pointers_to_members>  

---

## Topic Overview

A *pointer to member* names a member of a class without naming an object. You supply the object later. It is the C++ way of saying "the `age` field" or "the `pause` operation" as a value that can be stored, passed and chosen at run time.

| | Data member | Member function |
| --- | --- | --- |
| Type | `int Employee::*` | `void (Player::*)(int)` |
| Taking one | `&Employee::age` | `&Player::seek` (the `&` and the class name are required) |
| Using it with an object | `obj.*pm` | `(obj.*pmf)(42)` |
| Using it with a pointer | `ptr->*pm` | `(ptr->*pmf)(42)` |
| Uniform call | `std::invoke(pm, obj)` | `std::invoke(pmf, obj, 42)` |

Member pointers appear in modern code more often than their syntax suggests. Ranges projections (`std::ranges::sort(v, {}, &Employee::age)`), `std::invoke`, `std::mem_fn` and `std::bind_front` all accept them, and so do many library APIs that select a field or an operation.

---

## Self-Assessment

### Q1: Use data member pointers to write code that works on any field

A data member pointer selects a field, and a generic function can then work on whichever field it is given:

```cpp
#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct Employee {
    std::string name;
    int age;
    double salary;
};

template <class T, class Field>
void sort_by(std::vector<T>& v, Field T::* field) {
    std::sort(v.begin(), v.end(), [field](const T& a, const T& b) { return a.*field < b.*field; });
}

void print(const std::vector<Employee>& staff) {
    for (const auto& e : staff) std::printf("%s ", e.name.c_str());
    std::printf("\n");
}

int main() {
    std::vector<Employee> staff = {{"Grace", 45, 87000}, {"Ada", 36, 120000}, {"Linus", 28, 95000}};

    int Employee::* age = &Employee::age;
    Employee& first = staff[0];
    first.*age += 1;                       // .*  with an object
    (&first)->*age += 1;                   // ->* with a pointer
    std::printf("%s is now %d\n", first.name.c_str(), first.age);

    sort_by(staff, &Employee::age);
    print(staff);

    std::ranges::sort(staff, std::ranges::greater{}, &Employee::salary);   // a projection
    print(staff);
}
// Output:
// Grace is now 47
// Linus Ada Grace
// Ada Linus Grace
```

The projection form is the one to remember. `std::ranges::sort(staff, std::ranges::greater{}, &Employee::salary)` reads as "sort by salary, descending" without a lambda. Every range algorithm calls its projection through `std::invoke`, which is what makes a member pointer usable there.

### Q2: Use member function pointers for dispatch, and call them through the standard helpers

A member function pointer selects an operation. A table from command names to member functions replaces a long `if`/`else` chain, and a pointer to a virtual function still dispatches virtually:

```cpp
#include <cstdio>
#include <functional>
#include <map>
#include <string>

class Player {
public:
    virtual ~Player() = default;
    void play()  { std::printf("playing\n"); }
    void pause() { std::printf("paused\n"); }
    void seek(int seconds) { std::printf("seek to %ds\n", seconds); }
    virtual void stop() { std::printf("Player::stop\n"); }
};

class LoggingPlayer : public Player {
public:
    void stop() override { std::printf("LoggingPlayer::stop (logged)\n"); }
};

int main() {
    const std::map<std::string, void (Player::*)()> commands = {
        {"play", &Player::play}, {"pause", &Player::pause}, {"stop", &Player::stop}};

    LoggingPlayer p;
    Player* base = &p;
    for (const char* cmd : {"play", "pause", "stop"})
        (base->*commands.at(cmd))();           // the parentheses are required

    void (Player::*seek)(int) = &Player::seek;
    std::invoke(seek, p, 42);                  // uniform call syntax
    auto seek_p = std::bind_front(seek, &p);   // bind the object, keep the argument open
    seek_p(7);
    auto stop = std::mem_fn(&Player::stop);    // a callable that takes the object
    stop(p);
}
// Output:
// playing
// paused
// LoggingPlayer::stop (logged)
// seek to 42s
// seek to 7s
// LoggingPlayer::stop (logged)
```

The parentheses in `(base->*commands.at(cmd))()` are needed because `->*` and `.*` bind more weakly than the function call. `base->*f()` would mean `base->*(f())`. This is the main reason to prefer `std::invoke`, which hides the syntax and also works with ordinary functions and lambdas. A lambda (`[](Player& p) { p.pause(); }`) is often clearer than a member pointer when the operation is fixed. Member pointers shine when the operation is *data*: chosen at run time, stored in tables, or passed to generic code.

### Q3: How are member pointers represented, and how do they convert?

A data member pointer is essentially an offset into the object. A member function pointer must also handle virtual functions and `this` adjustment under multiple and virtual inheritance, so it is usually bigger than an ordinary pointer, and its size depends on the ABI:

| `sizeof` of | MSVC ABI (Clang on Windows) | Itanium ABI (g++ on Linux) |
| --- | --- | --- |
| `int Plain::*` | 4 | 8 |
| member function, single inheritance | 8 | 16 |
| member function, multiple inheritance | 16 | 16 |
| member function, virtual inheritance | 16 | 16 |
| member function of an incomplete class | 24 | 16 |

These values were printed by a program compiled with Clang 19 targeting MSVC on 64-bit Windows, and with g++ 11 on 64-bit Linux. The Itanium ABI always uses a pointer-sized offset or function pointer plus a `this` adjustment. MSVC chooses the representation per class, which is why a pointer to a member of a class that is still incomplete has to use the largest form. Never store member pointers in raw bytes or compare sizes across compilers. Within one program they are ordinary values that can be copied, compared with `==`, and set to `nullptr`.

Conversions go "the other way" compared with object pointers. A pointer to a member of the base converts implicitly to a pointer to a member of the derived class, because every derived object has that member:

```cpp
#include <cstdio>

struct Base { int id = 1; };
struct Derived : Base { int extra = 2; };

int main() {
    int Base::* pb = &Base::id;
    int Derived::* pd = pb;                          // implicit: every Derived has Base::id
    Derived d;
    std::printf("%d\n", d.*pd);

    int Derived::* pe = &Derived::extra;
    int Base::* back = static_cast<int Base::*>(pe);  // explicit: valid only on real Derived objects
    Base& b = d;
    std::printf("%d\n", b.*back);                    // OK: b refers to a Derived

    int Base::* none = nullptr;
    std::printf("%s\n", none ? "set" : "null");
}
// Output:
// 1
// 2
// null
```

The downcast, from a derived member pointer to a base member pointer, compiles with `static_cast`. Using the result on an object that is not actually a `Derived` is undefined behavior, just as with `static_cast` on object pointers.

---

## Notes

- Use `std::invoke` and projections instead of raw `.*`/`->*` syntax wherever you can. They accept member pointers and everything else callable.
- Taking a member function pointer requires `&Class::member`. Writing `Class::member` without `&` is an error, unlike with free functions.
- A member function pointer to a virtual function dispatches virtually when called.
- Overloaded member functions need a cast or a typed variable to select one: `static_cast<void (Player::*)(int)>(&Player::seek)`.
- Member pointers cannot point to static members (those are ordinary pointers) or to members of a bit-field type.
- The size and layout are ABI-specific. Treat member pointers as opaque values.
