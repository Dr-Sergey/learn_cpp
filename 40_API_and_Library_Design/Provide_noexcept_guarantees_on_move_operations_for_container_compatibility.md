# Provide noexcept guarantees on move operations for container compatibility

**Category:** API and Library Design  
**Standard:** C++11, C++17  
**Reference:** <https://en.cppreference.com/w/cpp/types/is_nothrow_move_constructible>  

---

## Topic Overview

`std::vector` and other containers use `std::move_if_noexcept` during reallocation. The reason this matters so much is the strong exception guarantee: if a reallocation throws partway through, the container must be able to restore itself to its original state. Moves can't be undone - once you've moved an element, the source is in a "valid but unspecified" state. Copies can be undone by simply discarding the partially-filled new buffer. So if your type's move constructor is not `noexcept`, vector plays it safe and copies everything instead. That can be a massive performance penalty when your type holds heap-allocated data.

### The Problem

Here's a concrete demonstration of how a missing `noexcept` forces copies when you expected moves:

```cpp
#include <vector>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

struct Slow {
    std::string data;
    explicit Slow(std::string d) : data(std::move(d)) {}
    Slow(const Slow&) = default;
    // Move constructor NOT noexcept
    Slow(Slow&& other) : data(std::move(other.data)) {
        // Missing noexcept!
    }
};

struct Fast {
    std::string data;
    explicit Fast(std::string d) : data(std::move(d)) {}
    Fast(const Fast&) = default;
    // Move constructor IS noexcept
    Fast(Fast&& other) noexcept : data(std::move(other.data)) {}
};

int main() {
    // Slow: vector COPIES during reallocation (for strong exception guarantee)
    std::vector<Slow> v1;
    for (int i = 0; i < 10000; ++i) v1.push_back(Slow{"data"});
    // Many unnecessary copies!

    // Fast: vector MOVES during reallocation
    std::vector<Fast> v2;
    for (int i = 0; i < 10000; ++i) v2.push_back(Fast{"data"});
    // Efficient moves!

    std::cout << "Slow is nothrow move: "
              << std::is_nothrow_move_constructible_v<Slow> << "\n";  // 0
    std::cout << "Fast is nothrow move: "
              << std::is_nothrow_move_constructible_v<Fast> << "\n";  // 1
}
```

The only difference between `Slow` and `Fast` is the `noexcept` keyword on the move constructor. That one word determines whether vector reallocates by moving (cheap pointer swaps) or by copying (deep heap allocation clones). (The fallback to copying only exists when the type *has* a copy constructor, which is why both types declare one; a move-only type is moved either way, and simply loses the strong exception guarantee.) For types that hold anything heap-allocated, this is the difference between O(n) pointer operations and O(n) full copies.

### Conditional noexcept

When you write a generic wrapper type, you want its move operations to be `noexcept` if and only if the wrapped type's move operations are `noexcept`. You should propagate the guarantee rather than either unconditionally promising it (which could be lying) or unconditionally omitting it (which loses the performance benefit for all the types that do qualify):

```cpp
#include <type_traits>

template<typename T>
class Wrapper {
    T value_;
public:
    // Propagate noexcept from T's move constructor
    Wrapper(Wrapper&& other) noexcept(std::is_nothrow_move_constructible_v<T>)
        : value_(std::move(other.value_)) {}

    Wrapper& operator=(Wrapper&& other)
        noexcept(std::is_nothrow_move_assignable_v<T>) {
        value_ = std::move(other.value_);
        return *this;
    }
};
```

This is the correct approach for any generic container or wrapper: let the `noexcept` status flow through from the element type automatically.

---

## Self-Assessment

### Q1: How does std::move_if_noexcept work

`std::move_if_noexcept` is how the standard library implements the "move only if safe" decision. It does not move or copy anything itself: like `std::move`, it is a cast, and the only question is which reference type it returns:

```cpp
#include <type_traits>

// The standard definition (namespace std):
template<typename T>
constexpr std::conditional_t<
    !std::is_nothrow_move_constructible_v<T> && std::is_copy_constructible_v<T>,
    const T&,     // the move might throw and a copy is possible: copy
    T&&>          // otherwise: move
move_if_noexcept(T& x) noexcept {
    return std::move(x);
}
```

Note the second condition. If the type *cannot* be copied, a throwing move is still used, because there is no alternative; such a type simply loses the strong exception guarantee. `std::vector` calls this on each element during reallocation, so the `noexcept` on your move constructor is what flips the choice from copy to move.

### Q2: Show the performance impact with a benchmark

The gap comes from the cost difference between moving a `std::string` (copying three pointers) and copying it (allocating and copying its buffer). Like every benchmark, this one only means something with optimization on:

<!-- compile: flags -O2 -->
```cpp
#include <chrono>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

// Same data, same code - only the noexcept on the move constructor differs
struct Slow {
    std::string payload;
    explicit Slow(std::string s) : payload(std::move(s)) {}
    Slow(const Slow&) = default;
    Slow(Slow&& other) : payload(std::move(other.payload)) {}            // may throw
};
struct Fast {
    std::string payload;
    explicit Fast(std::string s) : payload(std::move(s)) {}
    Fast(const Fast&) = default;
    Fast(Fast&& other) noexcept : payload(std::move(other.payload)) {}   // promises not to
};

template <typename T>
double fill_ms(int n) {
    const std::string kilobyte(1024, 'x');
    auto start = std::chrono::steady_clock::now();
    std::vector<T> v;                      // no reserve(): every growth reallocates
    for (int i = 0; i < n; ++i) v.emplace_back(kilobyte);
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

int main() {
    constexpr int N = 100'000;
    fill_ms<Fast>(N);                      // warm up the allocator
    double slow = fill_ms<Slow>(N);
    double fast = fill_ms<Fast>(N);
    std::cout << "Slow (copies on growth): " << slow << " ms\n";
    std::cout << "Fast (moves on growth):  " << fast << " ms\n";
    std::cout << "ratio: " << slow / fast << "x\n";
}
```

Measured with 100,000 one-kilobyte strings at `-O2`: 454 ms vs 77 ms (5.9x) with clang 19 and the MSVC STL, and 382 ms vs 140 ms (2.7x) with GCC 11 and libstdc++. The ratio is far below the 100x that comparing a single move with a single copy would suggest, because the vector reallocates only about 17 times with libstdc++'s doubling, or about 30 with MSVC's 1.5x growth, and every element still has to be constructed once in either version. It is still a free speedup from one keyword, and it grows with the size of what each element owns.

For small types that fit in a few registers, the difference is negligible. For types with heap-allocated members (strings, vectors, unique_ptr-wrapped data), it is real and easy to avoid.

### Q3: What about swap

`swap` should always be `noexcept`. A throwing swap is almost never useful - the copy-and-swap idiom and many generic algorithms rely on swap being safe to call unconditionally:

```cpp
class MyType {
    std::vector<int> data_;
public:
    // Swap should ALWAYS be noexcept
    friend void swap(MyType& a, MyType& b) noexcept {
        using std::swap;
        swap(a.data_, b.data_);  // vector::swap is noexcept
    }

    // Copy-and-swap assignment leverages noexcept swap
    MyType& operator=(MyType other) noexcept {
        swap(*this, other);
        return *this;
    }
};
```

Since `std::vector::swap` is already `noexcept`, delegating to it lets you mark your own `swap` `noexcept` without any risk. The copy-and-swap assignment then gets the `noexcept` for free.

---

## Notes

- As a rule, move constructors and move assignment operators should always be `noexcept` if you can make them so - the performance implications are real.
- Use `static_assert(std::is_nothrow_move_constructible_v<MyType>)` to lock in the guarantee and get an immediate compile error if a future change breaks it.
- If your type wraps only standard library types with defaulted move operations, those are almost certainly already `noexcept` - the compiler-generated defaults propagate `noexcept` from member types automatically.
- Use `noexcept(noexcept(...))` for conditional propagation in generic code when you want to be precise about exactly which expression you're querying.
