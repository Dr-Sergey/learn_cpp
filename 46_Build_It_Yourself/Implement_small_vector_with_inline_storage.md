# Implement small_vector with inline storage

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://www.boost.org/doc/libs/release/doc/html/container/non_standard_containers.html#container.non_standard_containers.small_vector>  

---

## Topic Overview

Many vectors are small most of the time: the arguments of a function call, the children of a syntax-tree node, the tags on a record. A `std::vector` allocates on its first `push_back` no matter how few elements it will hold. A *small vector* reserves space for N elements inside the object itself and only moves to the heap when it outgrows that buffer. It is the same idea as the small-string optimization in `std::string`.

| Container | Storage | Heap use | Capacity limit |
| --- | --- | --- | --- |
| `std::vector<T>` | Heap | From the first element | None |
| `std::inplace_vector<T, N>` (C++26) | Inline only | Never | N (throws or fails beyond it) |
| `small_vector<T, N>` (Boost, LLVM, Folly, Abseil `InlinedVector`) | Inline, then heap | Only beyond N | None |

The implementation is a vector whose `data_` pointer starts out pointing at an inline buffer:

```cpp
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

static std::size_t g_allocs = 0;
void* operator new(std::size_t n) {
    ++g_allocs;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

template <class T, std::size_t N>
class SmallVec {
public:
    SmallVec() noexcept = default;
    ~SmallVec() { std::destroy_n(data_, size_); release(); }

    SmallVec(SmallVec&& o) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (o.is_inline()) {                          // elements live inside o: move them one by one
            std::uninitialized_move_n(o.data_, o.size_, data_);
            size_ = o.size_;
            o.clear();
        } else {                                      // heap: just steal the buffer
            data_ = std::exchange(o.data_, o.inline_ptr());
            cap_  = std::exchange(o.cap_, N);
            size_ = std::exchange(o.size_, 0);
        }
    }
    SmallVec(const SmallVec&) = delete;               // kept minimal
    SmallVec& operator=(const SmallVec&) = delete;

    template <class... A> T& emplace_back(A&&... a) {
        if (size_ == cap_) grow(cap_ * 2);
        std::construct_at(data_ + size_, std::forward<A>(a)...);
        return data_[size_++];
    }
    void clear() noexcept { std::destroy_n(data_, size_); size_ = 0; }

    bool is_inline() const noexcept { return data_ == inline_ptr(); }
    std::size_t size() const noexcept { return size_; }
    T& operator[](std::size_t i) noexcept { return data_[i]; }

private:
    T* inline_ptr() const noexcept {
        return std::launder(reinterpret_cast<T*>(const_cast<unsigned char*>(inline_)));
    }
    void grow(std::size_t n) {                        // simplified: assumes nothrow moves
        T* fresh = std::allocator<T>{}.allocate(n);
        std::uninitialized_move_n(data_, size_, fresh);
        std::destroy_n(data_, size_);
        release();
        data_ = fresh;
        cap_ = n;
    }
    void release() noexcept {
        if (!is_inline()) std::allocator<T>{}.deallocate(data_, cap_);
    }

    alignas(T) unsigned char inline_[N * sizeof(T)];
    T* data_ = inline_ptr();
    std::size_t size_ = 0, cap_ = N;
};

int main() {
    g_allocs = 0;
    SmallVec<int, 8> small;
    for (int i = 0; i < 8; ++i) small.emplace_back(i);
    std::printf("8 ints:  inline=%d allocations=%zu\n", small.is_inline(), g_allocs);

    small.emplace_back(8);                            // 9th element: spill to the heap
    std::printf("9 ints:  inline=%d allocations=%zu\n", small.is_inline(), g_allocs);

    SmallVec<std::string, 4> words;
    words.emplace_back("alpha");
    words.emplace_back("beta");
    SmallVec<std::string, 4> moved(std::move(words));  // inline: elements moved individually
    std::printf("moved: %s %s, source size %zu\n", moved[0].c_str(), moved[1].c_str(), words.size());
}
// Output:
// 8 ints:  inline=1 allocations=0
// 9 ints:  inline=0 allocations=1
// moved: alpha beta, source size 0
```

---

## Self-Assessment

### Q1: Why is moving a small vector O(n), when moving a `std::vector` is O(1)?

Moving a `std::vector` steals the heap pointer: three pointer copies, regardless of size, and the elements never move. A small vector in inline mode has no pointer to steal, because its elements are *part of the object*. Moving it must move-construct each element into the destination's own inline buffer, which costs O(n) and, for element types whose move can throw, means the small vector's move constructor is not unconditionally `noexcept`. That is why the move constructor above is `noexcept(std::is_nothrow_move_constructible_v<T>)`, not plain `noexcept`.

Two consequences follow. References to elements of a moved-from `std::vector` stay valid (now pointing into the new owner), but references into an inline small vector do not. And a `std::vector<SmallVec<std::string, 4>>` will copy rather than move its elements on reallocation unless the move is `noexcept`.

### Q2: How do you choose N?

`sizeof(SmallVec<T, N>)` is roughly `N * sizeof(T) + 3 pointers`, and that cost is paid by *every* instance, including empty ones and ones that spilled to the heap. Good values come from measurements of the real distribution of sizes:

- Pick N so that most (say 90-95%) of instances fit. LLVM's code base commonly uses `SmallVector<T, 4>` or `<T, 8>` for exactly this reason.
- Keep the whole object small enough to live comfortably on the stack and inside other objects. A `SmallVec<std::string, 64>` is over 2 KB.
- If the container never needs more than N, `std::inplace_vector<T, N>` (C++26) is smaller and simpler, since it has no heap mode.

LLVM also provides `SmallVectorImpl<T>`, a base class without N, so that functions can accept any small vector by reference without becoming templates.

### Q3: Why does `grow` here assume nothrow moves, and how would you make it exception-safe?

`grow` moves elements into the new buffer with `std::uninitialized_move_n`. If a move constructor throws halfway, `uninitialized_move_n` destroys the elements it already built in the new buffer, but some elements in the old buffer are now moved-from. The container cannot restore its previous state, so the strong guarantee is lost.

The fix is the same as in `std::vector`: move only when the move constructor is `noexcept`, and copy otherwise. That is `std::uninitialized_copy_n` when `!std::is_nothrow_move_constructible_v<T> && std::is_copy_constructible_v<T>`, with the new buffer freed in a `catch` block. Then a failure leaves the old buffer untouched. The same choice applies to the inline-to-inline move in the move constructor.

---

## Notes

- `reinterpret_cast` of the inline buffer plus `std::launder` gives a `T*` to raw storage. Elements only exist after `construct_at`.
- `std::inplace_vector` (C++26) is the standard "inline only" container. There is no standard small vector with heap fallback yet. Use Boost.Container, LLVM's ADT, Folly or Abseil.
- Small vectors are not always faster: the inline check on every operation costs a little, and large inline buffers hurt cache behaviour when most instances are empty. Measure before switching widely.
- A swap between two inline small vectors must swap elements one by one, again O(n), unlike `std::vector::swap`.
