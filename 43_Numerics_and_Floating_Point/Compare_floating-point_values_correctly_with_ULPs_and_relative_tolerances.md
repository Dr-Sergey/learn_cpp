# Compare floating-point values correctly with ULPs and relative tolerances

**Category:** Numerics and Floating Point  
**Standard:** C++11, C++20 (C++20 for `std::bit_cast`)  
**Reference:** <https://randomascii.wordpress.com/2012/02/25/comparing-floating-point-numbers-2012-edition/>  

---

## Topic Overview

Computed floating-point values carry rounding error, so `a == b` is almost never the right test for two results that "should" be equal. But there is no single right replacement either. The three common tools each fail somewhere:

| Comparison | Formula | Works well | Fails |
| --- | --- | --- | --- |
| Absolute tolerance | `abs(a - b) <= eps` | Values near zero | Large values: `1e20` and `1e20 + 1e4` differ by far more than any small `eps` but are "equal" to 16 digits |
| Relative tolerance | `abs(a - b) <= rel * max(abs(a), abs(b))` | Values of any magnitude | Near zero: `1e-30` vs `0` has 100% relative error |
| ULP distance | Count representable values between `a` and `b` | Testing that an algorithm is accurate to N ULPs | Near zero, and across the sign boundary |

The practical recipe combines them: an absolute floor for values near zero and a relative tolerance everywhere else.

```cpp
#include <algorithm>
#include <cmath>

// True if a and b agree to within rel_tol relative error,
// or are both within abs_tol of each other (for values near zero).
bool nearly_equal(double a, double b,
                  double rel_tol = 1e-9, double abs_tol = 1e-12) {
    if (a == b) return true;                         // exact, including infinities
    if (std::isnan(a) || std::isnan(b)) return false;
    double diff = std::abs(a - b);
    return diff <= abs_tol ||
           diff <= rel_tol * std::max(std::abs(a), std::abs(b));
}
```

This is the same rule Python's `math.isclose` uses. The tolerances are not universal constants. `rel_tol = 1e-9` suits results of a short chain of `double` operations. A long iterative algorithm, or one that subtracts nearly equal values, needs a looser tolerance, and the right value comes from understanding the computation, not from a default.

### Why not `std::numeric_limits<double>::epsilon()`?

`epsilon()` is the ULP size at 1.0 (about `2.2e-16`). As an absolute tolerance it is too strict for values above 2, where the spacing between doubles is larger than `epsilon()` itself, and meaningless for tiny values. As a relative tolerance it allows only about one rounding error, which any non-trivial computation exceeds.

---

## Self-Assessment

### Q1: Show where absolute and relative tolerances each go wrong

```cpp
#include <algorithm>
#include <cmath>
#include <cstdio>

bool abs_equal(double a, double b, double eps) { return std::abs(a - b) <= eps; }
bool rel_equal(double a, double b, double rel) {
    return std::abs(a - b) <= rel * std::max(std::abs(a), std::abs(b));
}

int main() {
    // Large values: tiny relative difference, large absolute difference
    double big1 = 1e20, big2 = 1e20 * (1 + 1e-15);
    std::printf("big:   abs %d  rel %d\n", abs_equal(big1, big2, 1e-9), rel_equal(big1, big2, 1e-9));

    // Near zero: tiny absolute difference, huge relative difference
    double tiny = 1e-30;
    std::printf("tiny:  abs %d  rel %d\n", abs_equal(tiny, 0.0, 1e-9), rel_equal(tiny, 0.0, 1e-9));

    // Typical accumulated error
    double sum = 0.0;
    for (int i = 0; i < 10; ++i) sum += 0.1;
    std::printf("sum:   ==1.0 %d  abs %d  rel %d\n", sum == 1.0, abs_equal(sum, 1.0, 1e-9), rel_equal(sum, 1.0, 1e-9));
}
// Output:
// big:   abs 0  rel 1
// tiny:  abs 1  rel 0
// sum:   ==1.0 0  abs 1  rel 1
```

Absolute tolerance rejects the large pair that agrees to 15 digits. Relative tolerance rejects `1e-30` versus `0`, which is almost always "equal" in practice. Combining both handles each case.

### Q2: Measure the distance between two doubles in ULPs

For finite doubles of the same sign, the IEEE 754 bit patterns are ordered like the values, so the difference of the bit patterns as integers is the number of representable values between them. Mapping negative numbers onto a continuous integer scale extends this across zero:

```cpp
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>

// Maps doubles to integers so that adjacent doubles map to adjacent integers.
std::int64_t ordered(double x) {
    auto bits = std::bit_cast<std::int64_t>(x);
    return bits < 0 ? INT64_MIN - bits : bits;   // flip negatives below zero
}

std::uint64_t ulp_distance(double a, double b) {
    std::int64_t ia = ordered(a), ib = ordered(b);
    return ia > ib ? std::uint64_t(ia) - std::uint64_t(ib)
                   : std::uint64_t(ib) - std::uint64_t(ia);
}

int main() {
    double one = 1.0;
    std::printf("1.0 vs nextafter : %llu\n", (unsigned long long)ulp_distance(one, std::nextafter(one, 2.0)));
    std::printf("0.1+0.2 vs 0.3   : %llu\n", (unsigned long long)ulp_distance(0.1 + 0.2, 0.3));
    std::printf("-0.0 vs +0.0     : %llu\n", (unsigned long long)ulp_distance(-0.0, 0.0));
    std::printf("1e-300 vs 0      : %llu\n", (unsigned long long)ulp_distance(1e-300, 0.0));
}
// Output:
// 1.0 vs nextafter : 1
// 0.1+0.2 vs 0.3   : 1
// -0.0 vs +0.0     : 0
// 1e-300 vs 0      : 118622047889322841
```

ULP distance is ideal for testing math functions ("`my_sin` is within 2 ULPs of the correctly rounded result") because it adapts to the magnitude automatically. The last line shows why it fails near zero: `1e-300` is physically indistinguishable from zero, yet there are about 10^17 doubles in between. Pair ULP checks with an absolute floor, just as with relative tolerance.

### Q3: How do test frameworks handle floating-point comparisons?

They provide the same building blocks, so use them instead of hand-rolled checks in tests:

| Framework | Assertion | Rule |
| --- | --- | --- |
| GoogleTest | `EXPECT_DOUBLE_EQ(a, b)` | Within 4 ULPs |
| GoogleTest | `EXPECT_NEAR(a, b, abs_err)` | Absolute tolerance |
| Catch2 | `REQUIRE_THAT(a, WithinRel(b, 1e-9))` | Relative tolerance |
| Catch2 | `REQUIRE_THAT(a, WithinULP(b, 4))` | ULP distance |
| Catch2 | `WithinAbs(b, eps) \|\| WithinRel(b, rel)` | Combined |
| doctest | `CHECK(a == doctest::Approx(b).epsilon(1e-9))` | Relative, with scale |

Whichever you choose, write down why the tolerance has the value it has. A test with `1e-6` copied from elsewhere either hides real regressions or fails on a harmless compiler change.

---

## Notes

- Exact comparison is correct in some cases: comparing against a value you stored earlier, testing for exactly zero before dividing, or checking integers stored in a double below 2^53.
- `nearly_equal` is not transitive: `a ≈ b` and `b ≈ c` do not imply `a ≈ c`. Never use a tolerance comparison as the comparator for sorting or for `std::set`/`std::map` keys.
- Subtracting nearly equal values ("catastrophic cancellation") loses relative precision. The fix is usually to rearrange the formula, not to loosen the tolerance.
- For money and other quantities that must be exact in decimal, use integers (cents) or a decimal type, not `double`.
