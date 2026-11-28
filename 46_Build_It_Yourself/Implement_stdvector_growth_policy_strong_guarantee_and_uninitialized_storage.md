# Implement std::vector: growth policy, strong guarantee, and uninitialized storage

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/container/vector>  

---

## Topic Overview

A vector is three pieces of state, a pointer to a heap block, the number of live elements and the block's capacity, plus four ideas that make it fast and safe:

1. **Separate allocation from construction.** The block is raw memory. Only the first `size` slots hold objects. `std::allocator<T>::allocate` gets memory without constructing anything, `std::construct_at` creates one object, and `std::destroy_n` ends the lifetimes of many.
2. **Geometric growth.** When full, allocate a block a constant factor larger (2 in libstdc++ and libc++, 1.5 in MSVC). Each element is then moved a bounded number of times on average, so `push_back` is amortized O(1).
3. **Move if it cannot throw, otherwise copy.** Moving elements to the new block is cheapest, but if a move throws halfway, the old block has already been plundered and cannot be restored. So the vector moves only when the move constructor is `noexcept`, and otherwise copies. A failed copy leaves the original intact.
4. **Construct the new element first.** In `v.push_back(v[0])` the argument refers to an element in the old block. Building the new element in the new block *before* moving the old elements keeps that reference valid.

```cpp
#include <cstddef>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

template <class T>
class Vec {
public:
    Vec() = default;
    ~Vec() { std::destroy_n(data_, size_); deallocate(data_, cap_); }

    Vec(const Vec& o) : data_(allocate(o.size_)), cap_(o.size_) {
        try { std::uninitialized_copy_n(o.data_, o.size_, data_); }
        catch (...) { deallocate(data_, cap_); throw; }
        size_ = o.size_;
    }
    Vec(Vec&& o) noexcept
        : data_(std::exchange(o.data_, nullptr)), size_(std::exchange(o.size_, 0)),
          cap_(std::exchange(o.cap_, 0)) {}
    Vec& operator=(Vec o) noexcept { swap(o); return *this; }   // copy-and-swap
    void swap(Vec& o) noexcept {
        std::swap(data_, o.data_); std::swap(size_, o.size_); std::swap(cap_, o.cap_);
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return cap_; }
    T& operator[](std::size_t i) noexcept { return data_[i]; }
    T* begin() noexcept { return data_; }
    T* end() noexcept { return data_ + size_; }

    void reserve(std::size_t n) {
        if (n <= cap_) return;
        T* fresh = allocate(n);
        try { transfer(fresh); } catch (...) { deallocate(fresh, n); throw; }
        adopt(fresh, n);
    }

    template <class... Args>
    T& emplace_back(Args&&... args) {
        if (size_ < cap_) {
            std::construct_at(data_ + size_, std::forward<Args>(args)...);
        } else {
            const std::size_t n = cap_ ? cap_ * 2 : 1;
            T* fresh = allocate(n);
            try { std::construct_at(fresh + size_, std::forward<Args>(args)...); }  // 1. new element
            catch (...) { deallocate(fresh, n); throw; }
            try { transfer(fresh); }                                                // 2. old elements
            catch (...) { std::destroy_at(fresh + size_); deallocate(fresh, n); throw; }
            adopt(fresh, n);
        }
        return data_[size_++];
    }
    void push_back(const T& x) { emplace_back(x); }
    void push_back(T&& x) { emplace_back(std::move(x)); }
    void pop_back() noexcept { std::destroy_at(data_ + --size_); }

private:
    static T* allocate(std::size_t n) { return n ? std::allocator<T>{}.allocate(n) : nullptr; }
    static void deallocate(T* p, std::size_t n) noexcept { if (p) std::allocator<T>{}.deallocate(p, n); }

    // Move the elements into 'fresh' if that cannot throw, otherwise copy them.
    void transfer(T* fresh) {
        if constexpr (std::is_nothrow_move_constructible_v<T> || !std::is_copy_constructible_v<T>)
            std::uninitialized_move_n(data_, size_, fresh);
        else
            std::uninitialized_copy_n(data_, size_, fresh);   // destroys partial copies on throw
    }
    void adopt(T* fresh, std::size_t n) noexcept {
        std::destroy_n(data_, size_);
        deallocate(data_, cap_);
        data_ = fresh;
        cap_ = n;
    }

    T* data_ = nullptr;
    std::size_t size_ = 0, cap_ = 0;
};

int main() {
    Vec<int> v;
    for (int i = 0; i < 10; ++i) v.push_back(i * i);
    v.push_back(v[3]);                         // argument aliases an element: safe
    std::printf("size %zu, capacity %zu, last %d\n", v.size(), v.capacity(), v[10]);
}
// Output:
// size 11, capacity 16, last 9
```

`std::uninitialized_copy_n` and `std::uninitialized_move_n` already clean up after themselves: if constructing element *k* throws, they destroy elements 0 to *k*-1 before rethrowing. That is what makes `transfer` safe to wrap in a single `try`.

---

## Self-Assessment

### Q1: Show the effect of a `noexcept` move constructor on reallocation

A type with a throwing move constructor gets *copied* on every reallocation, which for strings or vectors means allocating and copying all their contents again. Counting operations makes it visible:

```cpp
#include <cstdio>
#include <vector>

struct Counts { int copies = 0, moves = 0; } counts;

template <bool NoexceptMove>
struct Tracer {
    int v;
    explicit Tracer(int x) : v(x) {}
    Tracer(const Tracer& o) : v(o.v) { ++counts.copies; }
    Tracer(Tracer&& o) noexcept(NoexceptMove) : v(o.v) { ++counts.moves; }
};

template <bool NoexceptMove>
void run(const char* label) {
    counts = {};
    std::vector<Tracer<NoexceptMove>> v;
    for (int i = 0; i < 1000; ++i) v.push_back(Tracer<NoexceptMove>(i));
    std::printf("%-14s copies=%d moves=%d\n", label, counts.copies, counts.moves);
}

int main() {
    run<true>("noexcept move");
    run<false>("throwing move");
}
// Typical output (MSVC STL, growth factor 1.5):
// noexcept move  copies=0 moves=3137
// throwing move  copies=2137 moves=1000
```

Each `push_back` of a temporary costs one move either way. The reallocations add 2,137 element transfers here (1 + 2 + 3 + 4 + 6 + 9 + ... + 711, growing by half each time), done with moves only when they cannot throw. With libstdc++ (growth factor 2) the reallocation total is 1,023 (1 + 2 + 4 + ... + 512), so the output is `copies=0 moves=2023` and `copies=1023 moves=1000`. Marking move constructors `noexcept`, or letting the compiler generate them from `noexcept` members, is one of the cheapest optimizations in C++.

### Q2: Why must `emplace_back` construct the new element before moving the old ones?

Because the arguments may refer into the vector itself. In `v.push_back(v[0])` with `size() == capacity()`, the parameter is a reference to the first element of the *old* block. If the implementation moved the old elements first, `v[0]` would be a moved-from object (or, after the old block is freed, a dangling reference) by the time the new element is built from it. Constructing at `fresh + size_` first, while the old block is still fully intact, makes the call correct for any argument. The same reasoning applies to `insert`, which is why `std::vector::insert(pos, value)` often makes a temporary copy of `value` before shifting elements.

### Q3: Test that a failed `push_back` leaves the vector unchanged

The strong guarantee says: if `push_back` throws, the vector is exactly as it was. A type whose copy constructor throws on demand tests it. Its move constructor is deliberately not `noexcept`, so the vector must copy during reallocation:

```cpp
#include <cstdio>
#include <stdexcept>
#include <vector>

int copies_allowed = 1000;

struct Fragile {
    int v;
    explicit Fragile(int x) : v(x) {}
    Fragile(const Fragile& o) : v(o.v) {
        if (copies_allowed-- <= 0) throw std::runtime_error("copy failed");
    }
    Fragile(Fragile&& o) : v(o.v) {}          // not noexcept: vector will copy instead
};

int main() {
    std::vector<Fragile> v;
    for (int i = 0; i < 4; ++i) v.emplace_back(i);
    v.shrink_to_fit();                        // capacity == size: next push reallocates

    copies_allowed = 2;                       // the 3rd copy during reallocation throws
    try {
        v.push_back(Fragile(99));
    } catch (const std::exception& e) {
        std::printf("push_back failed: %s\n", e.what());
    }
    std::printf("size %zu:", v.size());
    for (const Fragile& f : v) std::printf(" %d", f.v);
    std::printf("\n");
}
// Output:
// push_back failed: copy failed
// size 4: 0 1 2 3
```

Running the same test against your own `Vec` is a good check of its exception safety. Replace `shrink_to_fit` with filling exactly to a power of two, so that the next `push_back` reallocates.

---

## Notes

- `std::vector<bool>` is a bit-packed specialization, not a container of `bool`. A teaching implementation should not try to imitate it.
- A real vector also takes an allocator (using `std::allocator_traits` instead of calling the allocator directly), supports `insert`/`erase` in the middle, and has debug-mode iterator checks.
- Growth factor 2 is simplest. Factor 1.5 lets freed blocks be reused for later allocations in some allocators, at the cost of more reallocations.
- `reserve` when the final size is known removes every reallocation and is the single most effective vector optimization.
