# Implement optional and variant while preserving triviality

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/language/constraints>  

---

## Topic Overview

`std::optional<int>` is trivially copyable: copying it is a plain `memcpy`, it can be passed in registers, and a `std::vector<std::optional<int>>` relocates with `memmove`. `std::optional<std::string>` is not, because copying it must run `std::string`'s copy constructor. A wrapper should be exactly as trivial as what it wraps. If it adds non-trivial special members to a trivial type, it silently makes every user slower.

The storage is easy: a union holds the value without constructing it, and a flag (for optional) or an index (for variant) records which member is alive. The hard part is the special members. Each must be:

- **trivial**, defaulted, when the wrapped type's corresponding member is trivial;
- **user-provided** and doing the right thing (construct, assign, destroy only the live member) otherwise;
- **deleted** when the wrapped type does not support the operation at all.

Before C++20 this needed a tower of base classes, one per combination. C++20's *conditionally trivial special members* (P0848) allow several declarations of the same special member, distinguished by `requires` clauses. The most constrained satisfiable one is used:

```cpp
#include <cstdio>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

template <class T>
class Optional {
public:
    Optional() noexcept : empty_{} {}
    Optional(const T& v) : value_(v), has_(true) {}

    // Destructor: trivial when T's is, otherwise destroy the live value.
    ~Optional() requires std::is_trivially_destructible_v<T> = default;
    ~Optional() { if (has_) std::destroy_at(&value_); }

    // Copy constructor: trivial, user-provided, or deleted.
    Optional(const Optional&) requires std::is_trivially_copy_constructible_v<T> = default;
    Optional(const Optional& o) requires (std::is_copy_constructible_v<T> &&
                                          !std::is_trivially_copy_constructible_v<T>)
        : empty_{}, has_(o.has_) {
        if (has_) std::construct_at(&value_, o.value_);
    }

    // Copy assignment, same three cases (deleted if neither applies).
    Optional& operator=(const Optional&)
        requires (std::is_trivially_copy_assignable_v<T> &&
                  std::is_trivially_copy_constructible_v<T> &&
                  std::is_trivially_destructible_v<T>) = default;
    Optional& operator=(const Optional& o)
        requires (std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T> &&
                  !(std::is_trivially_copy_assignable_v<T> &&
                    std::is_trivially_copy_constructible_v<T> &&
                    std::is_trivially_destructible_v<T>)) {
        if (has_ && o.has_)      value_ = o.value_;
        else if (o.has_)       { std::construct_at(&value_, o.value_); has_ = true; }
        else if (has_)         { std::destroy_at(&value_); has_ = false; }
        return *this;
    }

    bool has_value() const noexcept { return has_; }
    const T& operator*() const noexcept { return value_; }

private:
    union { char empty_; T value_; };   // value_ is constructed only when has_ is true
    bool has_ = false;
};

static_assert(std::is_trivially_copyable_v<Optional<int>>);
static_assert(std::is_trivially_destructible_v<Optional<double>>);
static_assert(!std::is_trivially_copyable_v<Optional<std::string>>);
static_assert(std::is_copy_constructible_v<Optional<std::string>>);
static_assert(!std::is_copy_constructible_v<Optional<std::unique_ptr<int>>>);

int main() {
    Optional<std::string> a(std::string("a fairly long string, to defeat SSO"));
    Optional<std::string> b = a;                 // runs std::string's copy constructor
    Optional<std::string> c;
    c = b;                                       // empty <- engaged: constructs
    std::printf("%s | %s | %d\n", (*b).c_str(), (*c).c_str(), Optional<int>(5).has_value());
}
// Output:
// a fairly long string, to defeat SSO | a fairly long string, to defeat SSO | 1
```

Move construction and move assignment follow the same pattern and are left out to keep the example readable. Note the union: because `T` may have a non-trivial constructor and destructor, the union's own special members are deleted, and `Optional`'s user-provided ones take over the job of constructing and destroying `value_` explicitly.

---

## Self-Assessment

### Q1: Why does triviality matter in practice?

Three concrete effects:

- **Calling convention.** On the Itanium ABI (Linux, macOS), a type with a non-trivial copy constructor or destructor is passed and returned through memory, never in registers. An `Optional<int>` that is accidentally non-trivial turns every `return opt;` into a store and a load.
- **Container operations.** `std::vector` and friends use `memcpy`/`memmove` for trivially copyable element types. Non-trivial ones are copied or moved one by one.
- **Compile-time and C interop.** Trivially copyable types can be `std::bit_cast`, written to files byte-for-byte, and shared with C code. Implicit-lifetime rules (C++20) also let `malloc`'d memory hold them without placement new.

A quick `static_assert(std::is_trivially_copyable_v<Wrapper<int>>)` in your test suite catches regressions immediately.

### Q2: Implement a minimal variant with a destroy table and `visit`

A variant generalizes the same idea to N types: aligned raw storage big enough for the largest alternative, plus an index. Operations that depend on the active type dispatch through a table of function pointers indexed by it, built with a pack expansion:

```cpp
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

template <class... Ts>
class Variant {
    static constexpr std::size_t kSize  = std::max({sizeof(Ts)...});
    static constexpr std::size_t kAlign = std::max({alignof(Ts)...});

    template <class T> static constexpr std::size_t index_of = [] {
        constexpr bool same[] = {std::is_same_v<T, Ts>...};
        return std::size_t(std::find(std::begin(same), std::end(same), true) - std::begin(same));
    }();

public:
    template <class T> requires (std::is_same_v<std::decay_t<T>, Ts> || ...)
    Variant(T&& v) : index_(index_of<std::decay_t<T>>) {
        ::new (static_cast<void*>(storage_)) std::decay_t<T>(std::forward<T>(v));
    }
    Variant(const Variant&) = delete;                 // kept minimal
    ~Variant() {
        using Destroy = void (*)(void*);
        static constexpr Destroy table[] = { [](void* p) { std::destroy_at(static_cast<Ts*>(p)); }... };
        table[index_](storage_);
    }

    template <class F> decltype(auto) visit(F&& f) {
        using R = std::invoke_result_t<F, std::tuple_element_t<0, std::tuple<Ts...>>&>;
        using Call = R (*)(F&, void*);
        static constexpr Call table[] = { [](F& fn, void* p) -> R { return fn(*std::launder(static_cast<Ts*>(p))); }... };
        return table[index_](f, storage_);
    }
    std::size_t index() const noexcept { return index_; }

private:
    alignas(kAlign) unsigned char storage_[kSize];
    std::size_t index_;
};

struct Describe {
    std::string operator()(int i) const { return "int " + std::to_string(i); }
    std::string operator()(double d) const { return "double " + std::to_string(d); }
    std::string operator()(const std::string& s) const { return "string \"" + s + '"'; }
};

int main() {
    Variant<int, double, std::string> a(42), b(2.5), c(std::string("hello"));
    for (auto* v : {&a, &b, &c})
        std::printf("index %zu: %s\n", v->index(), v->visit(Describe{}).c_str());
}
// Output:
// index 0: int 42
// index 1: double 2.500000
// index 2: string "hello"
```

This is how `std::visit` is typically implemented for a single variant: an array of function pointers, one per alternative, indexed by `index()`. That is a single indirect call, and it is why `std::visit` is efficient. A production variant also needs conditionally trivial copy and move (exactly as in `Optional`), assignment between alternatives, and `valueless_by_exception`.

### Q3: What is `valueless_by_exception`, and why does `std::variant` need it?

Assigning a `std::string` to a variant that currently holds an `int` means: destroy the `int`, then construct a `std::string` in the same storage. If that construction throws, the old value is already gone and there is no new one. The variant has no valid alternative to be in. `std::variant` handles this by entering a special *valueless* state: `index()` returns `std::variant_npos`, `valueless_by_exception()` returns true, and `std::visit` throws `std::bad_variant_access`.

Implementations avoid the state where they can. If the new alternative is nothrow-constructible, it cannot fail. If constructing a temporary first and then moving it in cannot throw, they do that. Some alternatives (`boost::variant2`) use double buffering to guarantee never becoming valueless, at the cost of size. `std::optional` has no such problem, because "empty" is always a valid state to fall back to.

---

## Notes

- Before C++20, conditional triviality needed a chain of base classes (`optional_destruct_base`, `optional_copy_base`, ...). Library implementations still contain them for older modes, which is why reading `<optional>` is daunting.
- A union member with a non-trivial destructor makes the union's destructor deleted, so the enclosing class must provide its own. C++26's trivial unions (P3074) relax this for unions that only need to provide storage.
- `std::launder` is needed when accessing an object created with placement new through a pointer obtained from the storage, so the compiler does not reuse knowledge about whatever lived there before.
- For a variant to be usable in `constexpr`, its storage must be a recursive union of alternatives rather than a byte array, since `reinterpret_cast` is not allowed in constant expressions.
