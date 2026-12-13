# Implement an arbitrary-precision unsigned integer (BigUint)

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://www.boost.org/doc/libs/release/libs/multiprecision/>  

---

## Topic Overview

Built-in integers stop at 64 bits. Cryptography, exact combinatorics, arbitrary-precision decimals and big-number puzzles need integers that grow as large as the value requires. The classic representation is a vector of fixed-size *limbs*: digits in base 2^32 (or 2^64), least significant first. All arithmetic is then the pencil-and-paper algorithms from school, applied in that large base.

| Operation | Algorithm here | Cost for n-limb and m-limb operands |
| --- | --- | --- |
| addition | limb by limb with carry | O(max(n, m)) |
| multiplication | schoolbook | O(n·m) |
| comparison | length first, then the most significant limb | O(n) |
| decimal input | multiply by 10 and add each digit | O(d²) for d digits |
| decimal output | repeatedly divide by 10^9 | O(n²) |

C++ makes the implementation pleasant in three ways: `std::uint64_t` holds any product of two 32-bit limbs plus carries without overflow, `operator<=>` derives all six comparisons from one function, and the value semantics of `std::vector` make copying and moving free of extra code.

---

## Self-Assessment

### Q1: Implement addition, multiplication, comparison and decimal conversion

```cpp
#include <compare>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Arbitrary-precision unsigned integer: base-2^32 "limbs", least significant first.
class BigUint {
public:
    BigUint() = default;
    BigUint(std::uint64_t v) {
        while (v) {
            limbs_.push_back(static_cast<std::uint32_t>(v));
            v >>= 32;
        }
    }
    explicit BigUint(std::string_view decimal) {
        for (char c : decimal) {
            if (c < '0' || c > '9') throw std::invalid_argument("not a decimal digit");
            mul_small(10);
            add_small(static_cast<std::uint32_t>(c - '0'));
        }
    }

    friend BigUint operator+(const BigUint& a, const BigUint& b) {
        const auto& x = a.limbs_.size() >= b.limbs_.size() ? a.limbs_ : b.limbs_;   // the longer one
        const auto& y = a.limbs_.size() >= b.limbs_.size() ? b.limbs_ : a.limbs_;
        BigUint r;
        r.limbs_.resize(x.size());
        std::uint64_t carry = 0;
        for (std::size_t i = 0; i < x.size(); ++i) {
            std::uint64_t sum = std::uint64_t{x[i]} + (i < y.size() ? y[i] : 0) + carry;
            r.limbs_[i] = static_cast<std::uint32_t>(sum);
            carry = sum >> 32;
        }
        if (carry) r.limbs_.push_back(static_cast<std::uint32_t>(carry));
        return r;
    }

    friend BigUint operator*(const BigUint& a, const BigUint& b) {      // schoolbook: O(n*m)
        if (a.is_zero() || b.is_zero()) return {};
        BigUint r;
        r.limbs_.assign(a.limbs_.size() + b.limbs_.size(), 0);
        for (std::size_t i = 0; i < a.limbs_.size(); ++i) {
            std::uint64_t carry = 0;
            for (std::size_t j = 0; j < b.limbs_.size(); ++j) {
                // (2^32-1)^2 + 2*(2^32-1) == 2^64-1: this sum never overflows 64 bits
                std::uint64_t cur = std::uint64_t{a.limbs_[i]} * b.limbs_[j] + r.limbs_[i + j] + carry;
                r.limbs_[i + j] = static_cast<std::uint32_t>(cur);
                carry = cur >> 32;
            }
            r.limbs_[i + b.limbs_.size()] = static_cast<std::uint32_t>(carry);
        }
        r.trim();
        return r;
    }

    friend std::strong_ordering operator<=>(const BigUint& a, const BigUint& b) {
        if (a.limbs_.size() != b.limbs_.size()) return a.limbs_.size() <=> b.limbs_.size();
        for (std::size_t i = a.limbs_.size(); i-- > 0;)
            if (a.limbs_[i] != b.limbs_[i]) return a.limbs_[i] <=> b.limbs_[i];
        return std::strong_ordering::equal;
    }
    friend bool operator==(const BigUint&, const BigUint&) = default;

    std::string to_string() const {
        if (is_zero()) return "0";
        BigUint t = *this;
        std::vector<std::uint32_t> chunks;                      // base-10^9 digits, least significant first
        while (!t.is_zero()) chunks.push_back(t.divmod_small(1'000'000'000));
        std::string s = std::to_string(chunks.back());
        for (std::size_t i = chunks.size() - 1; i-- > 0;) {
            std::string part = std::to_string(chunks[i]);
            s += std::string(9 - part.size(), '0') + part;      // inner chunks keep their leading zeros
        }
        return s;
    }

private:
    std::vector<std::uint32_t> limbs_;                          // no leading zero limbs; zero is empty

    bool is_zero() const noexcept { return limbs_.empty(); }
    void trim() {
        while (!limbs_.empty() && limbs_.back() == 0) limbs_.pop_back();
    }
    void mul_small(std::uint32_t m) {
        std::uint64_t carry = 0;
        for (auto& limb : limbs_) {
            std::uint64_t cur = std::uint64_t{limb} * m + carry;
            limb = static_cast<std::uint32_t>(cur);
            carry = cur >> 32;
        }
        if (carry) limbs_.push_back(static_cast<std::uint32_t>(carry));
        trim();
    }
    void add_small(std::uint32_t v) {
        std::uint64_t carry = v;
        for (std::size_t i = 0; carry && i < limbs_.size(); ++i) {
            std::uint64_t cur = std::uint64_t{limbs_[i]} + carry;
            limbs_[i] = static_cast<std::uint32_t>(cur);
            carry = cur >> 32;
        }
        if (carry) limbs_.push_back(static_cast<std::uint32_t>(carry));
    }
    std::uint32_t divmod_small(std::uint32_t d) {               // *this /= d; returns the remainder
        std::uint64_t rem = 0;
        for (std::size_t i = limbs_.size(); i-- > 0;) {
            std::uint64_t cur = (rem << 32) | limbs_[i];
            limbs_[i] = static_cast<std::uint32_t>(cur / d);
            rem = cur % d;
        }
        trim();
        return static_cast<std::uint32_t>(rem);
    }
};

int main() {
    BigUint p = 1;
    for (int i = 0; i < 128; ++i) p = p + p;                    // 2^128 by repeated doubling
    std::printf("2^128  = %s\n", p.to_string().c_str());

    BigUint f = 1;
    for (std::uint32_t i = 2; i <= 50; ++i) f = f * BigUint(i);
    std::printf("50!    = %s\n", f.to_string().c_str());

    BigUint a = 0, b = 1;
    for (int i = 0; i < 100; ++i) {
        BigUint next = a + b;
        a = b;
        b = next;
    }
    std::printf("F(100) = %s\n", a.to_string().c_str());

    BigUint parsed("340282366920938463463374607431768211456");
    std::printf("parsed == 2^128: %s, 50! > 2^128: %s, 50! * 0 == 0: %s\n",
                parsed == p ? "yes" : "no", f > p ? "yes" : "no", f * BigUint(0) == BigUint(0) ? "yes" : "no");
}
// Output:
// 2^128  = 340282366920938463463374607431768211456
// 50!    = 30414093201713378043612608166064768844377641568960512000000000000
// F(100) = 354224848179261915075
// parsed == 2^128: yes, 50! > 2^128: yes, 50! * 0 == 0: yes
```

All three values agree with Python's built-in integers (`2**128`, `math.factorial(50)` and the 100th Fibonacci number). The program prints the same with g++ and Clang, and runs clean under AddressSanitizer and UndefinedBehaviorSanitizer.

### Q2: Why base 2^32 limbs, and why print in chunks of 10^9?

**Limb size.** Multiplication needs the full product of two limbs plus the carry and the partial result already in the output: at most (2^32 − 1)² + 2·(2^32 − 1) = 2^64 − 1, which exactly fits a `std::uint64_t`. So 32-bit limbs with 64-bit intermediates need nothing beyond standard integer types. Production libraries use 64-bit limbs with 128-bit intermediates (`unsigned __int128` on GCC and Clang, `_umul128` on MSVC, or assembly), which halves the number of limbs and roughly quarters the multiplication work.

**Invariant.** The vector has no leading zero limbs, and zero is the empty vector. With that rule, comparing sizes first is correct, and the defaulted `operator==` (comparing the vectors) is correct as well. Every operation that can produce leading zeros (`*`, division, `mul_small`) ends with `trim()`.

**Decimal output.** Converting to base 10 means repeated division by 10, an O(n) pass per digit. Dividing by 10^9 instead, the largest power of ten below 2^32, produces nine decimal digits per pass. Every chunk except the most significant one must be printed with leading zeros (`000000123`), which is the classic bug in this function. The conversion is still O(n²) overall. Libraries use divide-and-conquer conversion for numbers with thousands of digits.

### Q3: How do real libraries multiply faster, and what is missing here?

Schoolbook multiplication does n² limb products. *Karatsuba* multiplication splits each number into halves, x = x1·B + x0 and y = y1·B + y0, and needs only three half-size products instead of four:

```text
z2 = x1 * y1
z0 = x0 * y0
z1 = (x1 + x0) * (y1 + y0) - z2 - z0
x * y = z2 * B^2 + z1 * B + z0
```

Applied recursively, this costs O(n^1.585). Because of its overhead, libraries switch to it only above a threshold of a few dozen limbs. Toom-Cook variants go further, and FFT- or NTT-based multiplication reaches O(n log n) for numbers with many thousands of digits. GMP selects among all of these by operand size.

To grow this class into a general integer type, add:

- **Subtraction** with borrow, defined only for a ≥ b in an unsigned type.
- **Signed values** as sign plus magnitude: the magnitude is this class, and the sign decides whether `+` adds or subtracts magnitudes.
- **Division by a multi-limb divisor**: Knuth's Algorithm D (*The Art of Computer Programming*, vol. 2) normalizes the divisor and estimates each quotient limb from the top two limbs.
- **Bitwise operators and shifts**: they are easy in base 2^32 and are needed for efficient powers and for modular arithmetic.

For production code use GMP, Boost.Multiprecision (`cpp_int` is header-only; it can also wrap GMP), or a domain-specific library. For cryptography, use a constant-time implementation such as those in BoringSSL or libsodium, since general-purpose bignum code leaks timing.

---

## Notes

- Store limbs least significant first, with no leading zeros, and zero as the empty vector. Many algorithms become simpler with that invariant.
- 32-bit limbs with 64-bit intermediates never overflow, even in a multiply-accumulate step. For 64-bit limbs you need 128-bit intermediates.
- `operator<=>` plus a defaulted `operator==` gives all six comparisons for a value type in a few lines.
- Print with zero-padded base-10^9 chunks. Forgetting the padding of inner chunks is the most common bug.
- Schoolbook multiplication is O(n·m). Karatsuba, Toom-Cook and FFT methods pay off only for large operands.
