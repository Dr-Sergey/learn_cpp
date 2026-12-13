# Implement std::string with the small-string optimization

**Category:** Build It Yourself  
**Standard:** C++17  
**Reference:** <https://en.cppreference.com/w/cpp/string/basic_string>  

---

## Topic Overview

Most strings in real programs are short: names, keys, tokens, small numbers. Allocating heap memory for each one would dominate the cost of using them. The *small-string optimization* (SSO) stores short strings inside the string object itself and only allocates when the contents outgrow that internal buffer. All three major standard libraries do it, with different layouts:

| Library | `sizeof(std::string)` (64-bit) | Characters stored inline |
| --- | --- | --- |
| libstdc++ (GCC) | 32 | 15 |
| MSVC STL | 32 | 15 |
| libc++ (LLVM) | 24 | 22 |

The libstdc++ and MSVC numbers were measured (both also report `capacity()` 15 for an empty string). libc++ packs a flag bit into the size field to fit 22 characters into 24 bytes.

The design below follows libstdc++. A pointer always points at the characters, either into the object's own buffer or to the heap, so `data()` never needs a branch. The buffer shares storage with the heap capacity, which is not needed while the string is short:

```text
String (32 bytes)
  char*       ptr_      -> local_ when short, heap block when long
  std::size_t size_
  union {
      char        local_[16];   // up to 15 characters + '\0'
      std::size_t capacity_;    // heap capacity, used only when long
  };
```

---

## Self-Assessment

### Q1: Implement the string: construction, copy, move, growth and comparison

```cpp
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <utility>

class String {
public:
    String() noexcept { local_[0] = '\0'; }
    String(std::string_view s) { init(s.data(), s.size()); }
    String(const char* s) : String(std::string_view(s)) {}
    String(const String& other) { init(other.ptr_, other.size_); }
    String(String&& other) noexcept { steal(other); }

    String& operator=(const String& other) {
        if (this != &other) {
            String copy(other);              // may throw: *this is untouched until it succeeds
            *this = std::move(copy);
        }
        return *this;
    }
    String& operator=(String&& other) noexcept {
        if (this != &other) {
            release();
            steal(other);
        }
        return *this;
    }
    ~String() { release(); }

    const char* c_str() const noexcept { return ptr_; }
    std::size_t size() const noexcept { return size_; }
    bool is_local() const noexcept { return ptr_ == local_; }
    std::size_t capacity() const noexcept { return is_local() ? local_capacity : capacity_; }

    void reserve(std::size_t n) {
        if (n <= capacity()) return;
        char* fresh = new char[n + 1];       // allocate first: strong guarantee
        std::memcpy(fresh, ptr_, size_ + 1);
        release();
        ptr_ = fresh;
        capacity_ = n;
    }

    void push_back(char c) {
        if (size_ == capacity()) reserve(2 * capacity());   // geometric growth: amortized O(1)
        ptr_[size_++] = c;
        ptr_[size_] = '\0';
    }

    String& append(std::string_view s) {
        if (size_ + s.size() > capacity()) reserve(std::max(size_ + s.size(), 2 * capacity()));
        std::memcpy(ptr_ + size_, s.data(), s.size());
        size_ += s.size();
        ptr_[size_] = '\0';
        return *this;
    }

    friend bool operator==(const String& a, const String& b) noexcept {
        return a.size_ == b.size_ && std::memcmp(a.ptr_, b.ptr_, a.size_) == 0;
    }

private:
    static constexpr std::size_t local_capacity = 15;

    char* ptr_ = local_;
    std::size_t size_ = 0;
    union {
        char local_[local_capacity + 1];
        std::size_t capacity_;
    };

    void init(const char* s, std::size_t n) {
        if (n > local_capacity) {
            ptr_ = new char[n + 1];
            capacity_ = n;
        }
        std::memcpy(ptr_, s, n);
        ptr_[n] = '\0';
        size_ = n;
    }

    void release() noexcept {
        if (!is_local()) delete[] ptr_;
    }

    void steal(String& other) noexcept {
        if (other.is_local()) {
            ptr_ = local_;                                       // our own buffer, not other's
            std::memcpy(local_, other.local_, other.size_ + 1);  // short: copy the characters
        } else {
            ptr_ = other.ptr_;                                   // long: take the heap block
            capacity_ = other.capacity_;
        }
        size_ = other.size_;
        other.ptr_ = other.local_;                               // leave other empty and valid
        other.size_ = 0;
        other.local_[0] = '\0';
    }
};

int main() {
    std::printf("sizeof(String) = %zu\n", sizeof(String));

    String a = "short";
    String b = "this text is longer than fifteen characters";
    std::printf("a: \"%s\" local=%d capacity=%zu\n", a.c_str(), a.is_local(), a.capacity());
    std::printf("b: size=%zu local=%d capacity=%zu\n", b.size(), b.is_local(), b.capacity());

    String c = std::move(b);                  // long: steals the heap block
    String d = std::move(a);                  // short: copies six bytes
    std::printf("after moves: b.size=%zu c.size=%zu d=\"%s\" d.local=%d\n", b.size(), c.size(), d.c_str(), d.is_local());

    String e;
    for (char ch = 'a'; ch <= 'z'; ++ch) e.push_back(ch);
    std::printf("e: \"%s\" capacity=%zu\n", e.c_str(), e.capacity());
    e.append("0123456789");
    std::printf("e: size=%zu capacity=%zu equal to a copy: %d\n", e.size(), e.capacity(), e == String(e));
}
// Output:
// sizeof(String) = 32
// a: "short" local=1 capacity=15
// b: size=43 local=0 capacity=43
// after moves: b.size=0 c.size=43 d="short" d.local=1
// e: "abcdefghijklmnopqrstuvwxyz" capacity=30
// e: size=36 capacity=60 equal to a copy: 1
```

Writing to `local_[0]` or copying into `local_` makes the array the active member of the union again, and storing `capacity_` makes the size the active member. The code only reads the member that was last written, which keeps the union use valid.

### Q2: Why is moving a short string different from moving a long one?

A long string's characters live on the heap, so a move just takes the pointer, which costs O(1) and allocates nothing. A short string's characters live *inside* the source object, so there is nothing to take: the move must copy the characters into the destination's own buffer and re-aim the destination's pointer at that buffer. Copying the pointer would leave the new string pointing into the old object, a dangling pointer as soon as the old object dies. This is the classic bug in hand-written SSO strings with a self-pointer.

Two consequences hold for `std::string` too:

- **Moving a short string costs about as much as copying it.** That is fine, since copying at most 15 or 22 bytes is cheap, but don't expect `std::move` to make short strings faster.
- **Pointers and iterators into a moved-from string are invalidated differently for short and long strings.** Measured with both libstdc++ and the MSVC library: after `std::string t = std::move(s);`, a pointer obtained from `s.data()` equals `t.data()` when `s` was long, and does not when `s` was short. Code that relies on pointers surviving a move works for long strings in tests and breaks for short ones, or the reverse. The standard does not guarantee either, so never rely on it.

The moved-from source must stay valid. Here it becomes empty and short, which is also what the standard libraries do in practice. The standard only promises "valid but unspecified".

### Q3: How should the buffer grow, and how do the standard libraries differ?

Appending one character at a time must be amortized O(1), so capacity has to grow *geometrically*: by a constant factor, not by a constant amount. The implementation above doubles. The standard libraries choose different factors. Printing `capacity()` whenever it changes while appending 100 characters to an empty `std::string`:

| Library | Capacities |
| --- | --- |
| libstdc++ | 15, 30, 60, 120 |
| MSVC STL | 15, 31, 47, 70, 105 |

libstdc++ doubles. MSVC grows by 1.5x and rounds up so that the allocation size fits its allocation granularity. A smaller factor wastes less memory and lets freed blocks be reused by later growth, while a larger factor copies less often. Both are amortized O(1).

`reserve` is where the exception guarantees are decided. It allocates the new block *before* touching the old one, so if `new` throws, the string is unchanged. That gives the strong guarantee for `push_back`, `append` and `reserve`. Copy assignment gets the same guarantee by building the copy first and then moving it in.

Two standard-library features build on control over growth:

- `reserve(n)` up front avoids all intermediate reallocations when the final size is known.
- `resize_and_overwrite` (C++23) lets you write directly into the buffer (for example from a C API or `std::to_chars`) without first zero-filling it.

---

## Notes

- The layout is a trade-off: libstdc++ and MSVC use 32 bytes and 15 inline characters, libc++ uses 24 bytes and 22. Smaller objects pack better in containers, and a larger inline capacity avoids more allocations.
- With a self-pointer design, every copy and move must re-aim the pointer at the destination's own buffer when the string is short.
- Grow geometrically and allocate before releasing, to get amortized O(1) appends and the strong exception guarantee.
- Moving short strings copies their bytes. Moves only make long strings cheaper.
- A production string also needs allocator support, `npos` searching, iterators, `char_traits`, and overflow checks on `size_ + n`. Write this one to learn, and use `std::string` in real code.
