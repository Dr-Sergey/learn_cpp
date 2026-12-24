# Find where radix sort beats `std::sort`

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Radix_sort>  

---

## Topic Overview

`std::sort` compares elements. For values in random order, any sort that only compares needs at least about `n * log2(n)` comparisons. Radix sort doesn't compare. It distributes the elements by the digits of their keys, so the work grows only with the number of elements:

```text
input                  170  045  075  802  024
by the last digit      170  802  024  045  075
by the middle digit    802  024  045  170  075
by the first digit     024  045  075  170  802
```

The variant on this page is called LSD radix sort, for *least significant digit first*. It sorts by the last digit, then by the one before, and so on. This works because each pass is *stable*: elements with the same digit keep their order from the previous pass. A "digit" is a byte in practice, so a 32-bit key needs four passes.

| | `std::sort` | LSD radix sort |
| --- | --- | --- |
| Works for | Everything with a comparison | Keys that can be turned into a fixed number of bits |
| Extra memory | Almost none | A second array of the same size |
| Keeps the order of equal elements | No | Yes |
| Speed depends on | The order of the input | The size of the keys |

---

## Self-Assessment

### Q1: Implement radix sort for unsigned integers

```cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

void radix_sort(std::vector<std::uint32_t>& values) {
    // One pass over the data counts all four digits at once. A digit is one byte.
    std::array<std::array<std::size_t, 256>, 4> counts{};
    for (std::uint32_t v : values)
        for (int digit = 0; digit < 4; ++digit) ++counts[digit][v >> (8 * digit) & 0xFF];

    std::vector<std::uint32_t> buffer(values.size());
    for (int digit = 0; digit < 4; ++digit) {                    // from the least to the most significant
        std::array<std::size_t, 256>& next = counts[digit];
        if (std::ranges::find(next, values.size()) != next.end()) continue;      // all values agree in this digit
        std::size_t start = 0;
        for (std::size_t& n : next) start += std::exchange(n, start);            // counts become start positions
        for (std::uint32_t v : values) buffer[next[v >> (8 * digit) & 0xFF]++] = v;
        values.swap(buffer);
    }
}

int main() {
    std::vector<std::uint32_t> values{170, 45, 75, 4'000'000'000, 802, 24, 2, 66, 45, 0};
    radix_sort(values);
    for (std::uint32_t v : values) std::cout << v << ' ';
    std::cout << '\n';

    std::vector<std::uint32_t> many(100'000);
    std::uint32_t state = 1;
    for (std::uint32_t& v : many) v = state = state * 1664525u + 1013904223u;
    std::vector<std::uint32_t> expected = many;
    std::ranges::sort(expected);
    radix_sort(many);
    std::cout << (many == expected ? "same as std::sort" : "WRONG") << '\n';
}
// Output:
// 0 2 24 45 45 66 75 170 802 4000000000
// same as std::sort
```

- **Counting comes first.** The counts say how many elements belong to each of the 256 digit values. Added up, they say where the first element of each group goes. This is the same technique as in [Store graphs as adjacency lists or compressed sparse rows](Store_graphs_as_adjacency_lists_or_compressed_sparse_rows.md).
- **All four digits are counted in one pass.** The counts don't depend on the order of the elements, so there is no need to read the data four times for them.
- **Passes without effect are skipped.** If all values have the same byte, nothing would move. Small numbers in a 32-bit type then need only one or two passes.
- **`values.swap(buffer)`** exchanges only pointers. The sorted data is always in `values` at the end, no matter how many passes ran.

### Q2: Sort negative numbers, floats and whole records

Radix sort sees only bits. So turn each key into an unsigned number that has the same order:

```cpp
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

// Turn a key into an unsigned number that sorts in the same order.
std::uint32_t radix_key(std::uint32_t v) { return v; }
std::uint32_t radix_key(std::int32_t v) {
    return static_cast<std::uint32_t>(v) ^ 0x8000'0000u;         // moves the negative numbers below the others
}
std::uint32_t radix_key(float v) {
    const auto bits = std::bit_cast<std::uint32_t>(v);
    return bits >> 31 ? ~bits : bits | 0x8000'0000u;             // the more negative, the larger the bits: flip them all
}

// A stable sort of any elements by a 32-bit key.
template <class T, class Key>
void radix_sort_by(std::vector<T>& items, Key key) {
    std::vector<T> buffer(items.size());
    for (int shift = 0; shift < 32; shift += 8) {
        std::array<std::size_t, 256> next{};
        for (const T& item : items) ++next[radix_key(key(item)) >> shift & 0xFF];
        std::size_t start = 0;
        for (std::size_t& n : next) start += std::exchange(n, start);
        for (T& item : items) {
            const std::size_t digit = radix_key(key(item)) >> shift & 0xFF;
            buffer[next[digit]++] = std::move(item);
        }
        items.swap(buffer);
    }
}

int main() {
    std::vector<int> numbers{5, -3, 0, std::numeric_limits<int>::min(), 127, -128};
    radix_sort_by(numbers, [](int v) { return v; });
    for (int v : numbers) std::cout << v << ' ';
    std::cout << '\n';

    std::vector<float> floats{2.5f, -0.25f, 1e-30f, -1e30f, 0.0f, -std::numeric_limits<float>::infinity()};
    radix_sort_by(floats, [](float v) { return v; });
    for (float v : floats) std::cout << v << ' ';
    std::cout << '\n';

    struct Reading {
        std::string sensor;
        float value;
    };
    std::vector<Reading> readings{{"a", 21.5f}, {"b", -3.0f}, {"c", 21.5f}, {"d", 4.0f}};
    radix_sort_by(readings, [](const Reading& r) { return r.value; });
    for (const Reading& r : readings) std::cout << r.sensor << '=' << r.value << ' ';
    std::cout << '\n';
}
// Output:
// -2147483648 -128 -3 0 5 127
// -inf -1e+30 -0.25 0 1e-30 2.5
// b=-3 d=4 a=21.5 c=21.5
```

- **Signed integers:** in two's complement, negative numbers have the highest bit set and would come last. Flipping this bit puts them first.
- **Floats:** the IEEE 754 format is made so that positive numbers sort like integers. Negative numbers run in the opposite direction, so all their bits are flipped. The order is then total: -0.0 comes directly before 0.0, and NaN values go to the ends.
- **Records:** move the whole element, but read only the key. For large records, sort pairs of key and index, and move the records once at the end.
- **Several keys:** sort by the least important key first. Because the sort is stable, the order of the first sort survives within equal keys of the second. In the output above, sensor `a` still comes before `c`.

### Q3: From which size on is radix sort faster?

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <utility>
#include <vector>

void radix_sort(std::vector<std::uint32_t>& values) {            // as in Q1
    std::array<std::array<std::size_t, 256>, 4> counts{};
    for (std::uint32_t v : values)
        for (int digit = 0; digit < 4; ++digit) ++counts[digit][v >> (8 * digit) & 0xFF];
    std::vector<std::uint32_t> buffer(values.size());
    for (int digit = 0; digit < 4; ++digit) {
        std::array<std::size_t, 256>& next = counts[digit];
        if (std::ranges::find(next, values.size()) != next.end()) continue;
        std::size_t start = 0;
        for (std::size_t& n : next) start += std::exchange(n, start);
        for (std::uint32_t v : values) buffer[next[v >> (8 * digit) & 0xFF]++] = v;
        values.swap(buffer);
    }
}

template <class Sort>
double ns_per_value(const std::vector<std::uint32_t>& input, std::size_t count, Sort sort) {
    double best = 1e300;                                         // fastest of five runs
    for (int run = 0; run < 5; ++run) {
        std::vector<std::vector<std::uint32_t>> parts;           // sort many different parts if they are small
        for (std::size_t i = 0; i + count <= input.size(); i += count)
            parts.emplace_back(input.begin() + static_cast<std::ptrdiff_t>(i), input.begin() + static_cast<std::ptrdiff_t>(i + count));
        const auto start = std::chrono::steady_clock::now();
        for (auto& part : parts) sort(part);
        const std::chrono::duration<double, std::nano> time = std::chrono::steady_clock::now() - start;
        best = std::min(best, time.count() / static_cast<double>(parts.size() * count));
        if (!std::ranges::is_sorted(parts.back())) std::puts("NOT SORTED");
    }
    return best;
}

void compare(const char* name, const std::vector<std::uint32_t>& input, std::size_t count) {
    const double standard = ns_per_value(input, count, [](auto& v) { std::sort(v.begin(), v.end()); });
    const double radix = ns_per_value(input, count, radix_sort);
    std::printf("%-22s %9zu values   std::sort %5.1f ns   radix %5.1f ns\n", name, count, standard, radix);
}

int main() {
    std::uint64_t state = 1;
    auto random = [&] {                                          // a fixed generator: the same data everywhere
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint32_t>(state >> 32);
    };
    for (std::size_t count : {30, 100, 300, 1'000, 10'000, 100'000, 1'000'000, 10'000'000}) {
        std::vector<std::uint32_t> values(std::max<std::size_t>(count, 300'000));
        std::ranges::generate(values, random);
        compare("random, 32 bits", values, count);
    }
    std::vector<std::uint32_t> values(1'000'000);
    std::ranges::generate(values, [&] { return random() % 50'000; });
    compare("random, below 50000", values, values.size());
    std::ranges::generate(values, random);
    std::ranges::sort(values);
    compare("sorted already", values, values.size());
    std::ranges::sort(values, std::greater<>());
    compare("sorted, descending", values, values.size());
}
```

Time per value in nanoseconds, on an Intel Core i5-11400H. The ranges come from three program runs:

| Input | Clang 19 `-O2`, MSVC library: `std::sort` | Radix sort | g++ 11 `-O2`, libstdc++: `std::sort` | Radix sort |
| --- | --- | --- | --- | --- |
| 30 random values | 8.6 to 9.5 | 19.8 to 21.5 | 13.2 to 14.2 | 26.5 to 29.6 |
| 100 random values | 17.0 to 18.7 | 8.5 to 9.4 | 17.7 to 19.8 | 11.2 to 12.4 |
| 1,000 random values | 29.3 to 30.3 | 4.0 to 4.4 | 26.9 to 29.3 | 5.3 to 5.8 |
| 10,000 random values | 39.8 to 42.9 | 4.1 to 4.3 | 35.3 to 38.4 | 5.1 to 5.7 |
| 1,000,000 random values | 62.7 to 67.9 | 5.6 to 6.3 | 52.6 to 53.9 | 7.2 to 7.7 |
| 10,000,000 random values | 74.5 to 75.3 | 7.1 to 7.2 | 61.5 to 64.5 | 8.7 to 9.5 |
| 1,000,000 random values below 50,000 | 52.4 to 53.0 | 4.4 to 4.6 | 48.0 to 52.2 | 5.8 to 6.6 |
| 1,000,000 values, sorted already | 5.9 to 6.3 | 6.2 to 7.6 | 7.5 to 8.2 | 7.6 to 8.7 |
| 1,000,000 values, descending | 7.6 to 8.9 | 6.2 to 6.5 | 5.3 to 6.2 | 7.5 to 8.8 |

- **From about 100 random values on, radix sort is faster.** For 10,000 values and more, it is about 7 times as fast with g++, and 10 to 12 times as fast with Clang. For 30 values, `std::sort` wins, because filling and reading four tables of 256 counters costs more than the sorting itself.
- **Sorted data removes the advantage.** `std::sort` then has almost nothing to do, and the processor predicts every comparison correctly. Radix sort always does the same work.
- **Mispredicted branches are what makes `std::sort` slow on random data.** The result of each comparison is a coin toss, and a wrong guess costs the processor 15 to 20 cycles. The loops of a radix sort have no branches that depend on the data.

That last point also makes sorting easy to measure wrongly. The first version of this program sorted many copies of the *same* 1000 values, and `std::sort` needed only 7 ns per value instead of 30. The branch predictor had learned the data by heart. If you measure small inputs, use different data each time.

So is it worth it? If your program sorts millions of numbers or short keys, yes. For complex keys, small inputs or data that is nearly in order, stay with `std::sort`.

---

## Notes

- A standard library may use radix sort internally where it can't change the result. libc++ does so in `std::stable_sort` for integers since version 20. The two libraries tested here don't.
- For 64-bit keys, radix sort needs eight passes. The advantage shrinks, but the passes over constant bytes are skipped.
- MSD radix sort starts with the *most* significant digit and sorts each group separately. It can work in place, and it suits strings, because it stops as soon as a group has one element. `boost::sort::spreadsort` combines this with comparisons.
- To sort on several threads, let each thread count and distribute its own part of the array. Combined counts tell every thread where its elements go, without any locks.
