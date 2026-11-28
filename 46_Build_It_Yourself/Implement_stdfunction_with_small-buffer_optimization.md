# Implement std::function with small-buffer optimization

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/utility/functional/function>  

---

## Topic Overview

`std::function<R(Args...)>` can hold any callable with a matching signature: a function pointer, a lambda with captures, a functor object. Each of those has a different type and size, so `function` must *erase* the type: store the callable somewhere, plus a way to call, copy and destroy it without knowing its type at the call site.

The standard technique has two parts:

1. **A hand-made vtable.** For each callable type `F`, generate a static table of function pointers (`invoke`, `copy`, `move`, `destroy`) instantiated for `F`. The `function` object stores a pointer to that table. Calling it is one indirect call, like a virtual function, but without requiring the callable to inherit from anything.
2. **Small-buffer optimization (SBO).** Most callables are small: a function pointer, or a lambda capturing a pointer or two. Storing those inside the `function` object itself avoids a heap allocation. Larger callables go on the heap. A callable is stored inline only if it fits, is suitably aligned, *and* is nothrow move-constructible, so that moving the `function` stays `noexcept`.

```cpp
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>

template <class Sig> class Function;

template <class R, class... Args>
class Function<R(Args...)> {
    static constexpr std::size_t kBufSize = 3 * sizeof(void*);
    struct VTable {
        R (*invoke)(void* obj, Args&&... args);
        void (*copy)(const void* src, void* dst_storage);   // constructs a copy in dst
        void (*move)(void* src, void* dst_storage) noexcept;
        void (*destroy)(void* obj) noexcept;
    };

    template <class F>
    static constexpr bool fits_inline = sizeof(F) <= kBufSize &&
        alignof(F) <= alignof(std::max_align_t) && std::is_nothrow_move_constructible_v<F>;

    // Storage holds either the callable itself (inline) or a pointer to it (heap).
    template <class F> static F* target(void* storage) noexcept {
        if constexpr (fits_inline<F>) return std::launder(static_cast<F*>(storage));
        else return *static_cast<F**>(storage);
    }

    template <class F> static constexpr VTable vtable_for = {
        [](void* s, Args&&... a) -> R { return (*target<F>(s))(std::forward<Args>(a)...); },
        [](const void* s, void* d) {
            const F& src = *target<F>(const_cast<void*>(s));
            if constexpr (fits_inline<F>) ::new (d) F(src);
            else *static_cast<F**>(d) = new F(src);
        },
        [](void* s, void* d) noexcept {
            if constexpr (fits_inline<F>) { ::new (d) F(std::move(*target<F>(s))); std::destroy_at(target<F>(s)); }
            else *static_cast<F**>(d) = *static_cast<F**>(s);          // just steal the pointer
        },
        [](void* s) noexcept {
            if constexpr (fits_inline<F>) std::destroy_at(target<F>(s));
            else delete target<F>(s);
        },
    };

public:
    Function() = default;

    template <class F>
        requires (!std::is_same_v<std::remove_cvref_t<F>, Function> &&
                  std::is_invocable_r_v<R, std::decay_t<F>&, Args...>)
    Function(F&& f) {
        using D = std::decay_t<F>;
        if constexpr (fits_inline<D>) ::new (static_cast<void*>(buf_)) D(std::forward<F>(f));
        else *reinterpret_cast<D**>(buf_) = new D(std::forward<F>(f));
        vt_ = &vtable_for<D>;
    }

    Function(const Function& o) : vt_(nullptr) {
        if (o.vt_) { o.vt_->copy(o.buf_, buf_); vt_ = o.vt_; }
    }
    Function(Function&& o) noexcept : vt_(std::exchange(o.vt_, nullptr)) {
        if (vt_) vt_->move(o.buf_, buf_);
    }
    Function& operator=(Function o) noexcept {          // copy-and-swap via moves
        reset();
        if (o.vt_) { o.vt_->move(o.buf_, buf_); vt_ = std::exchange(o.vt_, nullptr); }
        return *this;
    }
    ~Function() { reset(); }

    explicit operator bool() const noexcept { return vt_ != nullptr; }
    R operator()(Args... args) const {
        if (!vt_) throw std::bad_function_call();
        return vt_->invoke(const_cast<unsigned char*>(buf_), std::forward<Args>(args)...);
    }

private:
    void reset() noexcept { if (vt_) { vt_->destroy(buf_); vt_ = nullptr; } }

    alignas(std::max_align_t) unsigned char buf_[kBufSize];
    const VTable* vt_ = nullptr;
};

static std::size_t g_allocs = 0;
void* operator new(std::size_t n) {
    ++g_allocs;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int add(int a, int b) { return a + b; }

int main() {
    int offset = 100;
    struct Big { double data[16]; int operator()(int a, int b) const { return a * b + int(data[0]); } };

    g_allocs = 0;
    Function<int(int, int)> f1 = add;                                  // function pointer
    Function<int(int, int)> f2 = [offset](int a, int b) { return a + b + offset; };
    std::printf("small callables: %zu heap allocations\n", g_allocs);

    Function<int(int, int)> f3 = Big{{1.0}};                           // 128 bytes: heap
    Function<int(int, int)> f4 = f3;                                   // copy: heap again
    std::printf("after big ones:  %zu heap allocations\n", g_allocs);

    std::printf("%d %d %d %d\n", f1(2, 3), f2(2, 3), f3(2, 3), f4(2, 3));
}
// Output:
// small callables: 0 heap allocations
// after big ones:  2 heap allocations
// 5 105 7 7
```

The buffer here is three pointers, 24 bytes on 64-bit systems. Real implementations make different choices: libstdc++ stores callables of up to 16 bytes inline, while libc++ and MSVC reserve several pointers' worth.

---

## Self-Assessment

### Q1: Why must a callable be nothrow move-constructible to be stored inline?

Moving a `Function` must be `noexcept`, both because containers like `std::vector<Function<...>>` rely on it (see the strong guarantee in vector reallocation) and because users expect moving a type-erased handle to be cheap. When the callable lives on the heap, moving the `Function` just copies a pointer and can never throw. When it lives inline, moving the `Function` means *move-constructing the callable itself* into the new buffer. If that could throw, `Function`'s move could throw too. So a callable with a potentially throwing move constructor is put on the heap, even if it is small.

### Q2: What is the `const`-correctness bug in `std::function`, and how did C++23/26 fix it?

`std::function::operator()` is `const`, yet it calls the stored callable as non-`const`. A `const std::function` can therefore invoke a lambda declared `mutable` and change its state, which breaks the promise `const` makes and is a data race if two threads call the same `const` object. The implementation above has the same flaw: it `const_cast`s the buffer.

The newer wrappers fix it by putting the qualifiers in the signature:

| Wrapper | Owns | Copyable | Qualifiers in signature |
| --- | --- | --- | --- |
| `std::function<R(A...)>` (C++11) | Yes | Yes | No (the bug) |
| `std::move_only_function<R(A...) const>` (C++23) | Yes | No | Yes: `const`, `&&`, `noexcept` |
| `std::copyable_function<R(A...) const>` (C++26) | Yes | Yes | Yes |
| `std::function_ref<R(A...) const>` (C++26) | No | Yes (cheap) | Yes |

With `copyable_function<int() const>`, a `mutable` lambda is rejected at compile time, because it cannot be called through a `const` reference.

### Q3: When should a function parameter not be a `std::function` at all?

When the callee only calls the callable during the call and does not store it. Then type erasure buys nothing and costs a possible allocation and an indirect call that blocks inlining. Better options, in order of preference:

1. A template parameter (`template <std::invocable<int> F> void for_each_item(F&& f)`), which is fully inlinable.
2. `std::function_ref<void(int)>` (C++26), or a hand-written equivalent of two pointers, which is non-owning and never allocates.
3. `std::function` or `std::move_only_function` only when the callable must be *stored* beyond the call, as in callbacks, task queues and event handlers.

---

## Notes

- `vtable_for<F>` is a `static constexpr` variable template, so each callable type gets exactly one table in read-only memory, shared by every `Function` holding that type.
- The real `std::function` also supports `target<T>()` and `target_type()`, which need RTTI, and allocators (removed in C++17).
- Clang and GCC can sometimes devirtualize a call through `std::function` when the stored callable is visible, but do not rely on it in hot loops.
- To test an implementation, count allocations (as above), count copies of a stateful functor, and check `Function` inside a `std::vector` that reallocates.
