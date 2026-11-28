# Use trivial unions and constexpr placement new (C++26)

**Category:** Compile Time Programming  
**Standard:** C++26 (P3074, P3726, P2747)  
**Reference:** <https://en.cppreference.com/w/cpp/language/union>  

---

## Topic Overview

Containers that manage raw storage, such as `std::optional`, `std::inplace_vector`, `std::variant` and small vectors, need memory that can hold a `T` without constructing one. At run time a byte array plus placement new does the job. In constant evaluation it did not, because `reinterpret_cast` and placement new into arbitrary storage were not allowed. The usual workaround was a union with a single member:

```cpp
template <class T, std::size_t N>
union Storage { T items[N]; };    // never default-construct items
```

That ran into the union rules for special members. If `T` has a non-trivial default constructor or destructor, the union's corresponding special member is *deleted*, so the union is unusable unless you write those members by hand, and even then a defaulted constructor tried to construct the first member. C++26 fixes both halves of the problem.

**Trivial unions (P3074, adjusted by P3726).** A union's implicit default constructor and destructor are now trivial *regardless* of the members' triviality. The default constructor does not start the lifetime of any member, so the storage simply exists, uninitialized. The destructor does nothing, and the code that manages the union is responsible for destroying whichever member is alive. (The destructor is still deleted in a few narrow cases, for example when a variant member with a non-trivial destructor has a default member initializer.)

**`constexpr` placement new (P2747).** `::new (p) T(args)` is now allowed in constant expressions, as long as `p` points to storage suitable for a `T` (in practice, the address of a union member or array element of type `T`, converted to `void*`). Together with `std::construct_at` and `std::destroy_at`, this lets container code be written once and used both at compile time and at run time.

---

## Self-Assessment

### Q1: Write uninitialized storage that works in `constexpr`

With trivial unions, a fixed-capacity vector can declare its storage as a plain union member, no hand-written special members, and construct elements into it during constant evaluation:

<!-- compile: needs C++26 trivial unions (P3074) and constexpr placement new -->
```cpp
#include <cstddef>
#include <memory>
#include <string>

template <class T, std::size_t N>
class FixedVec {
public:
    constexpr FixedVec() = default;              // storage stays uninitialized
    constexpr ~FixedVec() { std::destroy_n(storage_.items, size_); }

    constexpr T& push_back(const T& v) {
        ::new (static_cast<void*>(storage_.items + size_)) T(v);   // constexpr in C++26
        return storage_.items[size_++];
    }
    constexpr std::size_t size() const { return size_; }
    constexpr const T& operator[](std::size_t i) const { return storage_.items[i]; }

private:
    union { T items[N]; } storage_;              // trivial default ctor and dtor in C++26
    std::size_t size_ = 0;
};

consteval std::size_t total_length() {
    FixedVec<std::string, 4> words;              // std::string is constexpr since C++20
    words.push_back("compile");
    words.push_back("time");
    std::size_t n = 0;
    for (std::size_t i = 0; i < words.size(); ++i) n += words[i].size();
    return n;
}

static_assert(total_length() == 11);

int main() {}
```

Before C++26 the same class needed a user-provided union constructor and destructor and `std::construct_at` instead of placement new, and the union approach failed for element types with default member initializers. This is exactly how `std::inplace_vector` is specified to be usable in constant expressions.

### Q2: What changed about which union member is "active"?

Under the old rules, a union's defaulted default constructor *initialized the first member* if it had a default member initializer, or if it was a class type that could be default-constructed. For a union used as storage, that is the opposite of what you want: it constructs `N` objects you did not ask for.

Under C++26, the union's implicit default constructor activates no member at all. A member becomes active only when your code creates an object in it, by assignment (for trivial types), `std::construct_at`, or placement new. The rule "the destructor does nothing" follows from the same idea: the union does not know which member is alive, so it cannot destroy it. In the example above, `FixedVec`'s destructor destroys exactly the first `size_` elements, the ones it constructed.

### Q3: How do these features relate to `std::start_lifetime_as` and implicit object creation?

They cover different situations:

| Tool | Use it when |
| --- | --- |
| Trivial union + `construct_at`/placement new | You create typed objects in storage you own, possibly at compile time |
| Implicit object creation (C++20) | Memory from `malloc`, `operator new` or `memcpy` should hold implicit-lifetime objects at run time |
| `std::start_lifetime_as<T>` (C++23) | Existing bytes (from I/O or the network) should be reinterpreted as a `T` at run time |

Only the first works in constant evaluation, because the compiler must track exactly which object lives where. The other two are run-time tools that make byte-level code well-defined. Library implementers mostly benefit from the C++26 features, since they can delete the base-class towers and special cases that made `optional`, `variant` and `inplace_vector` `constexpr`-friendly.

---

## Notes

- Feature-test macros: `__cpp_trivial_union` (202603L) and `__cpp_constexpr` (202406L for constexpr placement new).
- Placement new in constant evaluation still has to construct the right type in the right place. Constructing an `int` into storage typed as `double` is rejected.
- Union members' destructors are never called implicitly. If a union holds a non-trivial type, whoever owns the union must call `std::destroy_at` on the active member before it goes away or another member is activated.
- Compiler support was still being implemented in 2026: Clang and GCC had trivial-union work in progress, and Clang 20 supports constexpr placement new.
