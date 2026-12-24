# Answer range queries with Fenwick and segment trees

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Fenwick_tree>  

---

## Topic Overview

How many orders came in between 12:00 and 14:00? What was the highest temperature from March to May? Such *range queries* combine all values between two positions. If the values never change, prefix sums answer them at once. If you rarely ask, a loop is fine. The interesting case is in the middle: the values change, and you ask often.

| Structure | Change a value | Query a range | Works for |
| --- | --- | --- | --- |
| Plain array | O(1) | O(n) | Everything |
| Prefix sums | O(n) | O(1) | Sums |
| Fenwick tree | O(log n) | O(log n) | Sums, and other operations that can be undone |
| Segment tree | O(log n) | O(log n) | Every associative operation, such as min, max or gcd |

A Fenwick tree, also called *binary indexed tree*, is an array of partial sums. Position `i`, counted from 1, holds the sum of the last `i & -i` values up to and including `i`. The expression `i & -i` is the lowest bit that is set in `i`:

```text
position          1    2    3    4    5    6    7    8
i & -i            1    2    1    4    1    2    1    8
covers values     1   1-2   3   1-4   5   5-6   7   1-8

sum of 1 to 7  =  position 7  +  position 6  +  position 4
                  (7)            (5-6)          (1-4)
```

To get the sum up to 7, remove the lowest bit again and again: 7 is `111`, 6 is `110`, 4 is `100`. The number of steps is the number of bits that are set. To change a value, go the other way and add the lowest bit. That leads to exactly those positions that cover the value.

---

## Self-Assessment

### Q1: Keep totals that can change

```cpp
#include <bit>
#include <iostream>
#include <vector>

class Fenwick {
public:
    explicit Fenwick(int count) : sums_(count + 1) {}            // position 0 is not used

    void add(int index, long long amount) {
        for (int i = index + 1; i < static_cast<int>(sums_.size()); i += i & -i) sums_[i] += amount;
    }
    long long sum_before(int end) const {                        // the values at [0, end)
        long long sum = 0;
        for (int i = end; i > 0; i -= i & -i) sum += sums_[i];
        return sum;
    }
    long long sum(int first, int last) const { return sum_before(last) - sum_before(first); }

    // The index where the running total passes `target`. All values must be 0 or more.
    int find(long long target) const {
        int position = 0;
        for (int step = static_cast<int>(std::bit_floor(sums_.size() - 1)); step > 0; step /= 2)
            if (position + step < static_cast<int>(sums_.size()) && sums_[position + step] <= target) {
                position += step;
                target -= sums_[position];
            }
        return position;
    }

private:
    std::vector<long long> sums_;                                // sums_[i] covers the i & -i values that end at i
};

int main() {
    Fenwick orders(24);                                          // orders per hour of the day
    orders.add(9, 30);
    orders.add(12, 80);
    orders.add(13, 50);
    orders.add(18, 40);

    std::cout << "before noon: " << orders.sum_before(12) << '\n';
    std::cout << "12:00 to 14:00: " << orders.sum(12, 14) << '\n';
    orders.add(9, 5);                                            // five late entries for 9:00
    std::cout << "whole day: " << orders.sum_before(24) << '\n';
    std::cout << "half of the orders were in by hour " << orders.find(orders.sum_before(24) / 2) << '\n';
}
// Output:
// before noon: 30
// 12:00 to 14:00: 130
// whole day: 205
// half of the orders were in by hour 12
```

`find()` searches and sums at the same time. It tries large steps first and halves the step each time, so it needs only one pass over the levels of the tree. It is useful beyond statistics. If the values are weights, `find()` with a random number below the total picks an item with the right probability, and the weights can change at any time.

A Fenwick tree needs an operation that can be undone, because a range is the difference between two prefixes. Sums and XOR work. The maximum doesn't: if you know the maximum of the first 14 values and of the first 12, you can't tell the maximum of the last two.

### Q2: Support any associative operation

A segment tree stores the combined value of ever larger blocks. A query picks the few blocks that exactly cover the range. Nothing has to be undone, so every associative operation works. This one finds the best run of consecutive days, even though the result of a range is more than a single number:

```cpp
#include <algorithm>
#include <iostream>
#include <utility>
#include <vector>

// Answers queries for any associative operation, such as min, max, gcd or matrix product.
template <class T, class Combine>
class SegmentTree {
public:
    SegmentTree(const std::vector<T>& values, T identity, Combine combine)
        : count_(values.size()), identity_(std::move(identity)), combine_(std::move(combine)),
          nodes_(2 * count_, identity_) {
        std::ranges::copy(values, nodes_.begin() + static_cast<std::ptrdiff_t>(count_));
        for (std::size_t i = count_; i-- > 1;) nodes_[i] = combine_(nodes_[2 * i], nodes_[2 * i + 1]);
    }

    void set(std::size_t index, T value) {
        std::size_t i = index + count_;
        nodes_[i] = std::move(value);
        while (i /= 2) nodes_[i] = combine_(nodes_[2 * i], nodes_[2 * i + 1]);
    }

    T query(std::size_t first, std::size_t last) const {         // the values at [first, last)
        T left = identity_, right = identity_;
        for (std::size_t a = first + count_, b = last + count_; a < b; a /= 2, b /= 2) {
            if (a % 2 == 1) left = combine_(left, nodes_[a++]);
            if (b % 2 == 1) right = combine_(nodes_[--b], right);
        }
        return combine_(left, right);
    }

private:
    std::size_t count_;
    T identity_;
    Combine combine_;
    std::vector<T> nodes_;                                       // node i has the children 2i and 2i + 1
};

struct Span {                                                    // what we need to know about a run of days
    int total, best_start, best_end, best;                       // best sums at the start, at the end, anywhere
};

Span join(const Span& a, const Span& b) {                        // the order of a and b matters
    return {a.total + b.total, std::max(a.best_start, a.total + b.best_start),
            std::max(b.best_end, b.total + a.best_end), std::max({a.best, b.best, a.best_end + b.best_start})};
}

int main() {
    auto day = [](int profit) {
        const int gain = std::max(profit, 0);
        return Span{profit, gain, gain, gain};
    };
    std::vector<Span> days;
    for (int profit : {3, -5, 4, 2, -1, 6, -9, 5}) days.push_back(day(profit));

    SegmentTree profits(days, Span{0, 0, 0, 0}, join);
    std::cout << "best run in the whole period: " << profits.query(0, 8).best << '\n';     // 4 + 2 - 1 + 6
    std::cout << "best run in the first 4 days: " << profits.query(0, 4).best << '\n';     // 4 + 2
    profits.set(6, day(-1));                                                               // was -9
    std::cout << "after the correction: " << profits.query(0, 8).best << '\n';             // 11 - 1 + 5
}
// Output:
// best run in the whole period: 11
// best run in the first 4 days: 6
// after the correction: 15
```

- **Implicit layout.** The values are in the second half of the array, and node `i` combines the nodes `2 * i` and `2 * i + 1`. There are no pointers.
- **The order is kept.** `query()` collects the blocks on the left and on the right separately, because `join(a, b)` and `join(b, a)` differ. Many short versions of this code ignore that, and then work only for operations like sum and max.
- **An identity value** marks an empty range: 0 for sums, the smallest possible number for max, an empty string for concatenation.

To design your own node type, ask: if I know the answer for two neighboring blocks, what else do I need to know to get the answer for both together? For the best run, that is the best sum at the start and at the end of each block, because a run can cross the border.

### Q3: From which size on are the trees worth it?

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <vector>

struct PlainArray {                                              // update O(1), query O(n)
    std::vector<long long> values;
    explicit PlainArray(int count) : values(count) {}
    void add(int index, long long amount) { values[index] += amount; }
    long long sum(int first, int last) const {
        return std::accumulate(values.begin() + first, values.begin() + last, 0LL);
    }
};

struct PrefixSums {                                              // update O(n), query O(1)
    std::vector<long long> before;
    explicit PrefixSums(int count) : before(count + 1) {}
    void add(int index, long long amount) {
        for (std::size_t i = index + 1; i < before.size(); ++i) before[i] += amount;
    }
    long long sum(int first, int last) const { return before[last] - before[first]; }
};

struct Fenwick {                                                 // both O(log n)
    std::vector<long long> sums;
    explicit Fenwick(int count) : sums(count + 1) {}
    void add(int index, long long amount) {
        for (int i = index + 1; i < static_cast<int>(sums.size()); i += i & -i) sums[i] += amount;
    }
    long long sum_before(int end) const {
        long long sum = 0;
        for (int i = end; i > 0; i -= i & -i) sum += sums[i];
        return sum;
    }
    long long sum(int first, int last) const { return sum_before(last) - sum_before(first); }
};

struct SumTree {                                                 // a segment tree for sums, both O(log n)
    int count;
    std::vector<long long> nodes;
    explicit SumTree(int n) : count(n), nodes(2 * n) {}
    void add(int index, long long amount) {
        for (int i = index + count; i > 0; i /= 2) nodes[i] += amount;
    }
    long long sum(int first, int last) const {
        long long sum = 0;
        for (int a = first + count, b = last + count; a < b; a /= 2, b /= 2) {
            if (a % 2) sum += nodes[a++];
            if (b % 2) sum += nodes[--b];
        }
        return sum;
    }
};

long long check = 0;

template <class S>
double ns_per_pair(int count, int pairs) {                       // one update and one query
    std::uint64_t state = 1;
    auto pick = [&](int limit) {
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<int>((state >> 33) % limit);
    };
    std::vector<int> random(3 * pairs);
    for (int& r : random) r = pick(count);

    S data(count);
    double best = 1e300;
    for (int run = 0; run < 5; ++run) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < pairs; ++i) {
            data.add(random[3 * i], i);
            const auto [first, last] = std::minmax(random[3 * i + 1], random[3 * i + 2]);
            check += data.sum(first, last);
        }
        const std::chrono::duration<double, std::nano> time = std::chrono::steady_clock::now() - start;
        best = std::min(best, time.count() / pairs);
    }
    return best;
}

int main() {
    std::printf("%9s %12s %12s %12s %12s   (ns)\n", "values", "array", "prefix sums", "Fenwick", "segment tree");
    for (int count : {64, 256, 1'024, 16'384, 1'048'576}) {
        const int slow = std::clamp(200'000'000 / count, 100, 200'000);    // fewer rounds for the O(n) versions
        std::printf("%9d %12.0f", count, ns_per_pair<PlainArray>(count, slow));
        std::printf(" %12.0f", ns_per_pair<PrefixSums>(count, slow));
        std::printf(" %12.0f", ns_per_pair<Fenwick>(count, 200'000));
        std::printf(" %12.0f\n", ns_per_pair<SumTree>(count, 200'000));
    }
    std::printf("(check: %lld)\n", check);
}
```

The time for one change and one query of a random range in nanoseconds, on an Intel Core i5-11400H. The ranges come from three program runs.

Clang 19 `-O2`, MSVC library:

| Values | Plain array | Prefix sums | Fenwick tree | Segment tree |
| --- | --- | --- | --- | --- |
| 64 | 15 to 16 | 14 to 15 | 20 to 21 | 31 to 34 |
| 256 | 20 to 22 | 24 to 26 | 23 to 24 | 44 to 46 |
| 1,024 | 46 to 47 | 71 to 72 | 26 | 60 |
| 16,384 | 631 to 635 | 1266 to 1288 | 31 | 82 to 84 |
| 1,048,576 | 75,664 to 83,533 | 137,677 to 145,936 | 60 to 75 | 167 to 202 |

g++ 11 `-O2`, libstdc++:

| Values | Plain array | Prefix sums | Fenwick tree | Segment tree |
| --- | --- | --- | --- | --- |
| 64 | 17 to 18 | 21 to 22 | 20 to 22 | 29 to 31 |
| 256 | 36 to 37 | 49 to 51 | 22 to 23 | 44 to 46 |
| 1,024 | 120 to 125 | 169 to 176 | 25 to 26 | 56 to 58 |
| 16,384 | 1764 to 1823 | 2628 to 2708 | 29 to 31 | 78 to 80 |
| 1,048,576 | 153,177 to 162,436 | 236,601 to 246,639 | 59 to 63 | 152 to 184 |

For a million values, the Fenwick tree is more than a thousand times as fast as the loop. For a hundred values, the loop is as good as anything else, and it can compute whatever you like. With Clang, the loop keeps up a little longer, because it adds several values per instruction. g++ 11 does that only at `-O3`. Since version 15, GCC also does it at `-O2` for loops like this one.

If you only need sums, take the Fenwick tree. It is the shortest code and uses half the memory of the segment tree. From 256 values on, it was also about two to three times as fast here.

---

## Notes

- Two Fenwick trees together support "add 5 to all values in a range". A segment tree does the same with *lazy propagation*: a node remembers a pending change and passes it on to its children only when someone needs them.
- For min and max over values that never change, a *sparse table* answers each query in O(1) after O(n log n) preparation.
- In two dimensions, use a Fenwick tree of Fenwick trees: two nested loops instead of one.
- Positions in a Fenwick tree must start at 1. `0 & -0` is 0, so `add()` would never leave position 0 and loop forever. The class above hides this: its callers count from 0.
