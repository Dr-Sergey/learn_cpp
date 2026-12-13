# Sum floating-point values accurately with Kahan and pairwise summation

**Category:** Numerics and Floating Point  
**Standard:** C++17, C++20 (C++20 for `std::ranges`)  
**Reference:** <https://en.wikipedia.org/wiki/Kahan_summation_algorithm>  

---

## Topic Overview

A naive loop `s += x[i]` adds every element to a running total that keeps growing. Once the total is much larger than the elements, each addition loses the low bits of the element, and those errors accumulate. For `n` elements the worst-case error grows proportionally to `n`.

Three better algorithms trade a little speed for a lot of accuracy:

| Algorithm | Error growth | Cost | Notes |
| --- | --- | --- | --- |
| Naive loop | O(n · ε) | 1 add per element | What `std::accumulate` does |
| Pairwise (recursive halves) | O(log n · ε) | Same adds, different order | What NumPy's `sum` uses; vectorizes well |
| Kahan (compensated) | O(ε), independent of n | 4 ops per element | Tracks the lost low bits in a second variable |
| Neumaier (improved Kahan) | O(ε) | 4 ops plus a compare | Also correct when an element is larger than the running sum |

Kahan summation keeps a *compensation* term holding the part of each addition that was rounded away, and feeds it back into the next element:

```cpp
#include <span>

double kahan_sum(std::span<const double> xs) {
    double sum = 0.0;
    double c = 0.0;                  // running compensation for lost low bits
    for (double x : xs) {
        double y = x - c;            // apply the correction from last time
        double t = sum + y;          // big + small: low bits of y are lost...
        c = (t - sum) - y;           // ...recover them (algebraically zero!)
        sum = t;
    }
    return sum;
}
```

The line `c = (t - sum) - y` is algebraically zero, which is exactly why it must not be "simplified". Under `-ffast-math` (specifically `-fassociative-math`) the compiler is allowed to do that simplification, and Kahan summation silently becomes the naive loop.

---

## Self-Assessment

### Q1: Compare naive, Kahan and pairwise summation on a hard input

Adding ten million copies of `0.1f` in `float` makes the effect easy to see. The exact answer is 1,000,000:

```cpp
#include <cstdio>
#include <span>
#include <vector>

float naive_sum(std::span<const float> xs) {
    float s = 0.0f;
    for (float x : xs) s += x;
    return s;
}

float kahan_sum(std::span<const float> xs) {
    float s = 0.0f, c = 0.0f;
    for (float x : xs) {
        float y = x - c;
        float t = s + y;
        c = (t - s) - y;
        s = t;
    }
    return s;
}

float pairwise_sum(std::span<const float> xs) {
    if (xs.size() <= 128) return naive_sum(xs);           // small blocks: plain loop
    auto half = xs.size() / 2;
    return pairwise_sum(xs.first(half)) + pairwise_sum(xs.subspan(half));
}

int main() {
    std::vector<float> v(10'000'000, 0.1f);
    std::printf("naive:    %.1f\n", naive_sum(v));
    std::printf("kahan:    %.1f\n", kahan_sum(v));
    std::printf("pairwise: %.1f\n", pairwise_sum(v));
}
// Output (strict IEEE build, no -ffast-math):
// naive:    1087937.0
// kahan:    1000000.0
// pairwise: 999999.4
```

The naive sum is off by almost 9%. Kahan is correct to the printed precision, and pairwise is off by less than one part in a million: its error grows with the logarithm of the length, not the length, at no extra cost per element. (`0.1f` itself is about `0.1000000015`, so the true sum of the stored values is slightly above one million.)

### Q2: Why does plain Kahan fail when a single element is larger than the sum, and how does Neumaier fix it?

Kahan's compensation assumes the running sum is the larger operand. With input like `{1.0, 1e100, 1.0, -1e100}` the exact sum is 2, but Kahan returns 0, because when `1e100` arrives it is the *element* whose low bits are lost, not the sum's. Neumaier's variant checks which operand is larger and compensates accordingly:

```cpp
#include <cmath>
#include <cstdio>
#include <initializer_list>

double kahan(std::initializer_list<double> xs) {
    double s = 0, c = 0;
    for (double x : xs) { double y = x - c, t = s + y; c = (t - s) - y; s = t; }
    return s;
}

double neumaier(std::initializer_list<double> xs) {
    double s = 0, c = 0;
    for (double x : xs) {
        double t = s + x;
        if (std::abs(s) >= std::abs(x)) c += (s - t) + x;   // low bits of x lost
        else                            c += (x - t) + s;   // low bits of s lost
        s = t;
    }
    return s + c;                                           // apply correction once
}

int main() {
    std::printf("kahan:    %g\n", kahan({1.0, 1e100, 1.0, -1e100}));
    std::printf("neumaier: %g\n", neumaier({1.0, 1e100, 1.0, -1e100}));
}
// Output:
// kahan:    0
// neumaier: 2
```

Neumaier is the better default when nothing is known about the data. Python's `math.fsum` goes further and returns the correctly rounded exact sum, using a list of partial sums.

### Q3: How do parallel and vectorized sums fit in?

`std::reduce` (C++17) and `std::transform_reduce` are allowed to add in any order, which is what lets them vectorize and run in parallel. Splitting the work across threads or SIMD lanes is itself a form of pairwise summation, so these are usually *more* accurate than the serial loop. But the result also depends on the number of threads and the vector width, so it is not reproducible from run to run on different machines.

When you need both accuracy and determinism, fix the order yourself: split the data into fixed-size blocks (independent of thread count), sum each block with Kahan or pairwise, and combine the block results in index order. Each block can still run on any thread.

---

## Notes

- `std::accumulate` always adds left to right, so it inherits the naive loop's error. `std::reduce` may reorder.
- Sorting values by magnitude before summing (smallest first) reduces error but costs O(n log n). Compensated summation is usually cheaper.
- Never compile Kahan or Neumaier code with `-ffast-math` or `-fassociative-math`. If the rest of the project uses them, put the summation in its own file built with strict flags.
- Summing in a wider type (`float` data accumulated in `double`) is the simplest big improvement when the data is `float`.
