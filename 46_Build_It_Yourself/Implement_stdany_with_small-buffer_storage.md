# Implement std::any with small-buffer storage

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/utility/any>  

---

## Topic Overview

`std::any` holds one value of any copyable type and remembers the type. It is *type erasure*: the class itself is not a template, so code that stores, copies and destroys an `any` knows nothing about the type inside. The type is recovered only in `any_cast<T>`, which checks it at run time.

An implementation needs three things:

- **Storage** that can hold any type: a small inline buffer for small values, and a heap allocation for everything else.
- **A way to copy, move and destroy the value without knowing its type.** This is a table of function pointers per stored type, a hand-made vtable, created by instantiating function templates for that type.
- **A type check for `any_cast`.** The address of the per-type table works within one program, and `typeid` works across shared libraries.

Standard libraries choose very different buffer sizes. Measured on 64-bit systems:

| Library | `sizeof(std::any)` | Inline storage |
| --- | --- | --- |
| libstdc++ | 16 | one pointer's worth (a manager pointer plus 8 bytes) |
| MSVC STL | 64 | a much larger buffer, so many more types avoid the heap |

The implementation below sits in between: three pointers of buffer (24 bytes) plus the vtable pointer, 32 bytes in total.

---

## Self-Assessment

### Q1: Implement Any with an inline buffer, a hand-made vtable and any_cast

```cpp
#include <cstddef>
#include <cstdio>
#include <new>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

class Any {
public:
    Any() noexcept = default;

    template <class T, class D = std::decay_t<T>>
        requires(!std::is_same_v<D, Any> && std::is_copy_constructible_v<D>)
    Any(T&& value) { emplace<D>(std::forward<T>(value)); }

    Any(const Any& other) {
        if (other.ops_) other.ops_->copy(other, *this);
    }
    Any(Any&& other) noexcept {
        if (other.ops_) other.ops_->move(other, *this);
    }
    Any& operator=(const Any& other) {
        if (this != &other) *this = Any(other);    // copy first: strong guarantee
        return *this;
    }
    Any& operator=(Any&& other) noexcept {
        if (this != &other) {
            reset();
            if (other.ops_) other.ops_->move(other, *this);
        }
        return *this;
    }
    ~Any() { reset(); }

    void reset() noexcept {
        if (ops_) {
            ops_->destroy(*this);
            ops_ = nullptr;
        }
    }
    bool has_value() const noexcept { return ops_ != nullptr; }
    const std::type_info& type() const noexcept { return ops_ ? ops_->type() : typeid(void); }
    bool stored_inline() const noexcept { return ops_ && ops_->is_inline; }

    template <class T>
    friend T* any_cast(Any* a) noexcept;

private:
    static constexpr std::size_t buffer_size = 3 * sizeof(void*);

    // Only nothrow-movable types go into the buffer, so that moving an Any never throws.
    template <class T>
    static constexpr bool fits_inline = sizeof(T) <= buffer_size && alignof(T) <= alignof(void*) &&
                                        std::is_nothrow_move_constructible_v<T>;

    struct Ops {                                   // a hand-made vtable, one per stored type
        void (*copy)(const Any& from, Any& to);
        void (*move)(Any& from, Any& to) noexcept;
        void (*destroy)(Any& self) noexcept;
        const std::type_info& (*type)() noexcept;
        bool is_inline;
    };

    union {
        alignas(void*) unsigned char buffer_[buffer_size];
        void* heap_;
    };
    const Ops* ops_ = nullptr;

    template <class T>
    T* ptr() noexcept {
        if constexpr (fits_inline<T>) return std::launder(reinterpret_cast<T*>(buffer_));
        else return static_cast<T*>(heap_);
    }
    template <class T>
    const T* ptr() const noexcept { return const_cast<Any*>(this)->ptr<T>(); }

    template <class T, class... Args>
    void emplace(Args&&... args) {
        if constexpr (fits_inline<T>) ::new (static_cast<void*>(buffer_)) T(std::forward<Args>(args)...);
        else heap_ = new T(std::forward<Args>(args)...);
        ops_ = &ops_for<T>;                        // set last: if construction throws, *this stays empty
    }

    // The vtable entries for T: member function bodies may use the complete class.
    template <class T>
    static void copy_impl(const Any& from, Any& to) { to.emplace<T>(*from.ptr<T>()); }

    template <class T>
    static void move_impl(Any& from, Any& to) noexcept {
        if constexpr (fits_inline<T>) {
            ::new (static_cast<void*>(to.buffer_)) T(std::move(*from.ptr<T>()));
            from.ptr<T>()->~T();
        } else {
            to.heap_ = from.heap_;                 // heap storage: just hand over the pointer
        }
        to.ops_ = from.ops_;
        from.ops_ = nullptr;
    }

    template <class T>
    static void destroy_impl(Any& self) noexcept {
        if constexpr (fits_inline<T>) self.ptr<T>()->~T();
        else delete self.ptr<T>();
    }

    template <class T>
    static const std::type_info& type_impl() noexcept { return typeid(T); }

    template <class T>
    static constexpr Ops ops_for = {&copy_impl<T>, &move_impl<T>, &destroy_impl<T>, &type_impl<T>, fits_inline<T>};
};

template <class T>
T* any_cast(Any* a) noexcept {
    // Within one program, the address of ops_for<T> identifies T: no RTTI comparison needed.
    if (!a || a->ops_ != &Any::ops_for<std::remove_cv_t<T>>) return nullptr;
    return a->ptr<std::remove_cv_t<T>>();
}

int main() {
    std::printf("sizeof(Any) = %zu\n", sizeof(Any));

    Any a = 42;
    Any b = std::string("text");
    Any c = std::vector<int>{1, 2, 3};
    std::printf("int: inline=%d, string: inline=%d, vector: inline=%d\n",
                a.stored_inline(), b.stored_inline(), c.stored_inline());

    Any d = b;                                     // deep copy through the vtable
    *any_cast<std::string>(&d) += "!";
    std::printf("b=%s d=%s\n", any_cast<std::string>(&b)->c_str(), any_cast<std::string>(&d)->c_str());

    a = std::move(c);                              // a now holds the vector; c is empty
    std::printf("a holds %zu ints, c.has_value=%d\n", any_cast<std::vector<int>>(&a)->size(), c.has_value());
    std::printf("wrong type gives nullptr: %d\n", any_cast<int>(&a) == nullptr);
    std::printf("type matches typeid: %d\n", a.type() == typeid(std::vector<int>));
}
// Output:
// sizeof(Any) = 32
// int: inline=1, string: inline=0, vector: inline=1
// b=text d=text!
// a holds 3 ints, c.has_value=0
// wrong type gives nullptr: 1
// type matches typeid: 1
```

The `int` and the `std::vector<int>` (24 bytes) fit the buffer. The 32-byte `std::string` does not and goes to the heap. Copying `b` performs a deep copy through `copy_impl<std::string>`, so changing `d` leaves `b` alone.

### Q2: Why are only nothrow-movable types stored inline?

Moving an `Any` that holds a heap-allocated value is just a pointer handoff, which can never fail. Moving an inline value means move-constructing it into the other buffer, and that can throw if the type's move constructor can throw. If an inline value's move could throw, `Any`'s move constructor could not be `noexcept`. That matters a great deal: `std::vector<Any>` would then copy instead of move its elements when it grows, and swap would lose its no-throw guarantee.

So the rule, which `std::any` also follows, is: a type is stored inline only if it is small enough, suitably aligned, *and* `std::is_nothrow_move_constructible`. Everything else goes to the heap, where moving is a pointer copy. The result is that `Any(Any&&)` is `noexcept` for every possible content.

The same reasoning sets the order inside `emplace`. The value is constructed first and `ops_` is set last. If construction throws (an allocation failure, or the value's own constructor throwing), `ops_` is still null, and the `Any` is a valid, empty object. Copy assignment builds a complete copy before touching `*this`, which gives the strong guarantee.

### Q3: How does any_cast know the type, and when is that check not enough?

`any_cast<T>` compares the stored vtable pointer with `&Any::ops_for<T>`. A variable template has exactly one instance per type in a program, because the linker merges the copies from all translation units (COMDAT folding). So equal addresses mean equal types, and the check is a single pointer comparison, without RTTI.

That reasoning breaks across shared libraries. On Windows, each DLL has its own copy of `ops_for<T>`, and on other systems it depends on symbol visibility. An `Any` created in one module would then fail `any_cast` in another, even for the same `T`. Production implementations handle this the way libstdc++ does: compare the fast per-type address first, and fall back to comparing `typeid(T)` (through `type()`) when the addresses differ.

`std::any` itself is rarely the best tool. When the set of possible types is known, `std::variant` is safer (the compiler checks exhaustive handling) and needs no heap. When the types are open but the *operations* are known, a type-erased wrapper with those operations (like `std::function`, or your own `AnyDrawable`) beats `any_cast` chains. `std::any` fits genuinely open-ended payloads, such as user data attached to a UI node or properties of unknown type in a plugin system.

---

## Notes

- Type erasure means a non-template class plus a table of operations instantiated per stored type.
- Store small, nothrow-movable values inline, and everything else on the heap, so that moving an `Any` is always `noexcept`.
- Construct the value before setting the vtable pointer, so a throwing constructor leaves an empty, valid object.
- Comparing per-type addresses is fast but not reliable across shared-library boundaries. Fall back to `typeid` there.
- Prefer `std::variant` for closed sets of types, and a purpose-built type-erased interface when the operations are known.
