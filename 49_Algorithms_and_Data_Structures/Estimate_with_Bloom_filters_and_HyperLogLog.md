# Estimate with Bloom filters and HyperLogLog

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Bloom_filter>  

---

## Topic Overview

Exact answers about large sets need memory for every element. If a small error is acceptable, a few kilobytes can be enough. Two such structures are in use everywhere:

| | Bloom filter | HyperLogLog |
| --- | --- | --- |
| Question | Have I seen this element? | How many different elements have I seen? |
| Answer | "Definitely not" or "probably yes" | A number that is a few percent off |
| Memory | About 10 bits per element for 1 % errors | 4 KB for any number of elements, for 1.6 % typical error |
| Used for | Skipping a disk access or a network request for data that doesn't exist | Counting visitors, distinct values in a database column |

Both turn each element into a hash value and forget the element itself. That makes them small, and it means that you can never get the elements back out. It also means that they are only as good as the hash function.

---

## Self-Assessment

### Q1: Build a Bloom filter with a chosen error rate

A Bloom filter is an array of bits. Inserting an element sets a handful of bits, chosen by its hash value. If one of these bits is 0 later, the element was never inserted. If all are 1, it was probably inserted, but other elements may have set the same bits.

The number of bits follows from the error rate you want. For `n` elements and a rate of `p`, it is `-n * ln(p) / ln(2)^2`:

```cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <vector>

std::uint64_t mix(std::uint64_t x) {                             // the finalizer of splitmix64, a good cheap hash
    x += 0x9E3779B97F4A7C15u;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9u;
    x = (x ^ x >> 27) * 0x94D049BB133111EBu;
    return x ^ x >> 31;
}

class BloomFilter {
public:
    BloomFilter(std::size_t expected_keys, double false_positive_rate) {
        const double ln2 = std::numbers::ln2;
        const double bits_per_key = -std::log(false_positive_rate) / (ln2 * ln2);
        bit_count_ = static_cast<std::uint64_t>(std::ceil(bits_per_key * static_cast<double>(expected_keys)));
        hash_count_ = std::max(1, static_cast<int>(std::lround(bits_per_key * ln2)));
        words_.resize(bit_count_ / 64 + 1);
    }
    void insert(std::uint64_t key) {
        for_each_bit(key, [&](std::uint64_t word, std::uint64_t mask) { words_[word] |= mask; return true; });
    }
    bool may_contain(std::uint64_t key) const {                  // false is certain, true is not
        return for_each_bit(key, [&](std::uint64_t word, std::uint64_t mask) { return (words_[word] & mask) != 0; });
    }
    std::size_t bytes() const { return words_.size() * 8; }
    int hash_count() const { return hash_count_; }

private:
    template <class F>
    bool for_each_bit(std::uint64_t key, F visit) const {
        const std::uint64_t hash = mix(key);
        const std::uint64_t a = hash >> 32, b = hash << 32 >> 32 | 1;
        for (int i = 0; i < hash_count_; ++i) {
            const std::uint64_t bit = (a + i * b) % bit_count_;  // one hash value yields as many positions as needed
            if (!visit(bit / 64, std::uint64_t{1} << bit % 64)) return false;
        }
        return true;
    }
    std::uint64_t bit_count_;
    int hash_count_;
    std::vector<std::uint64_t> words_;
};

int main() {
    const std::uint64_t count = 100'000;
    for (double rate : {0.1, 0.01, 0.001}) {
        BloomFilter filter(count, rate);
        for (std::uint64_t key = 0; key < count; ++key) filter.insert(key);

        int missed = 0, false_positives = 0;
        for (std::uint64_t key = 0; key < count; ++key) missed += !filter.may_contain(key);
        for (std::uint64_t key = count; key < 11 * count; ++key) false_positives += filter.may_contain(key);
        std::cout << "wanted " << std::setw(4) << rate * 100 << " %: " << filter.bytes() / 1000 << " kB, "
                  << filter.hash_count() << " bits per key, missed " << missed << ", false positives "
                  << false_positives / (10.0 * count) * 100 << " %\n";
    }
}
// Output:
// wanted   10 %: 59 kB, 3 bits per key, missed 0, false positives 10.1363 %
// wanted    1 %: 119 kB, 7 bits per key, missed 0, false positives 1.0204 %
// wanted  0.1 %: 179 kB, 10 bits per key, missed 0, false positives 0.0994 %
```

- **"missed 0" is guaranteed.** Every inserted element is found. Errors go in one direction only.
- **Each factor of ten in accuracy costs about 4.8 bits per element.** The size of the elements doesn't matter. A million long URLs need as little as a million integers.
- **One hash is enough.** The filter needs up to ten positions per element, but `a + i * b` produces them from the two halves of a single 64-bit hash.
- **The size is fixed.** If you insert more elements than planned, the error rate climbs quickly. If you can't know the number, start a second, larger filter when the first is full, and ask both.

The typical use is in front of something slow. A database that keeps its data in many files on disk has one filter per file. If a key doesn't exist, the filters save 99 % of the disk accesses. If it does exist, they cost a few memory accesses extra.

### Q2: Count different elements with HyperLogLog

Look at the binary form of random numbers. Half of them start with 1, a quarter with 01, one in eight with 001. If the longest run of leading zeros you have seen is 20, you have probably seen about a million different numbers. Repeated elements don't change this, because they have the same hash value.

One such observation is far too noisy. HyperLogLog splits the elements into 4096 groups by the first 12 bits of the hash, remembers the longest run for each group in one byte, and combines them into an average:

```cpp
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

std::uint64_t mix(std::uint64_t x) {                             // as in Q1
    x += 0x9E3779B97F4A7C15u;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9u;
    x = (x ^ x >> 27) * 0x94D049BB133111EBu;
    return x ^ x >> 31;
}

class HyperLogLog {
public:
    explicit HyperLogLog(int index_bits) : index_bits_(index_bits), registers_(std::size_t{1} << index_bits) {}

    void add(std::uint64_t hash) {
        const std::size_t index = hash >> (64 - index_bits_);    // the first bits choose a register
        const std::uint64_t rest = hash << index_bits_ | std::uint64_t{1} << (index_bits_ - 1);
        const int rank = std::countl_zero(rest) + 1;             // position of the first 1 in the other bits
        registers_[index] = std::max(registers_[index], static_cast<std::uint8_t>(rank));
    }

    double estimate() const {
        const double m = static_cast<double>(registers_.size());
        double sum = 0;
        for (std::uint8_t r : registers_) sum += std::ldexp(1.0, -r);
        const double raw = 0.7213 / (1 + 1.079 / m) * m * m / sum;
        const auto empty = std::ranges::count(registers_, 0);
        if (raw <= 2.5 * m && empty > 0) return m * std::log(m / static_cast<double>(empty));    // few keys
        return raw;
    }

private:
    int index_bits_;
    std::vector<std::uint8_t> registers_;                        // the largest rank seen by each
};

int main() {
    HyperLogLog visitors(12);                                    // 4096 registers of one byte
    std::uint64_t next_goal = 100;
    std::cout << std::fixed << std::setprecision(1);
    for (std::uint64_t id = 1; id <= 10'000'000; ++id) {
        visitors.add(mix(id));
        visitors.add(mix(id / 2));                               // repeated visits don't count
        if (id == next_goal) {
            const double estimate = visitors.estimate(), exact = static_cast<double>(id + 1);
            std::cout << std::setw(8) << id + 1 << " distinct, estimate " << std::setw(10) << estimate << ", error "
                      << std::showpos << (estimate / exact - 1) * 100 << std::noshowpos << " %\n";
            next_goal *= 10;
        }
    }
}
// Output:
//      101 distinct, estimate       98.2, error -2.8 %
//     1001 distinct, estimate      998.4, error -0.3 %
//    10001 distinct, estimate    10098.9, error +1.0 %
//   100001 distinct, estimate   101736.9, error +1.7 %
//  1000001 distinct, estimate  1020719.4, error +2.1 %
// 10000001 distinct, estimate  9791674.5, error -2.1 %
```

The counter saw 20 million values, half of them repeats, and its size stayed at 4096 bytes. For an exact count, you would have to store the 10 million different IDs, which takes 80 MB with 64 bits each.

The typical error is `1.04 / sqrt(registers)`, which is 1.6 % here. Four times the memory halves it. Single results can be off by two or three times that amount, so don't use the estimate for billing. For small numbers, `estimate()` counts the registers that are still empty, which is more accurate. Improved versions, such as HyperLogLog++, also correct a small bias in the range where the two methods meet.

### Q3: Combine results from several machines, and check the hash function

Two HyperLogLog counters can be merged. The result is the same as if one counter had seen all elements:

```cpp
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

std::uint64_t mix(std::uint64_t x) {                             // as in Q1
    x += 0x9E3779B97F4A7C15u;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9u;
    x = (x ^ x >> 27) * 0x94D049BB133111EBu;
    return x ^ x >> 31;
}

class HyperLogLog {                                              // as in Q2, plus merge()
public:
    explicit HyperLogLog(int index_bits) : index_bits_(index_bits), registers_(std::size_t{1} << index_bits) {}
    void add(std::uint64_t hash) {
        const std::size_t index = hash >> (64 - index_bits_);
        const std::uint64_t rest = hash << index_bits_ | std::uint64_t{1} << (index_bits_ - 1);
        registers_[index] = std::max(registers_[index], static_cast<std::uint8_t>(std::countl_zero(rest) + 1));
    }
    void merge(const HyperLogLog& other) {                       // now it has seen what both have seen
        std::ranges::transform(registers_, other.registers_, registers_.begin(), std::ranges::max);
    }
    long estimate() const {
        const double m = static_cast<double>(registers_.size());
        double sum = 0;
        for (std::uint8_t r : registers_) sum += std::ldexp(1.0, -r);
        const double raw = 0.7213 / (1 + 1.079 / m) * m * m / sum;
        const auto empty = std::ranges::count(registers_, 0);
        return std::lround(raw <= 2.5 * m && empty > 0 ? m * std::log(m / static_cast<double>(empty)) : raw);
    }

private:
    int index_bits_;
    std::vector<std::uint8_t> registers_;
};

int main() {
    HyperLogLog monday(12), tuesday(12);
    for (std::uint64_t id = 0; id < 60'000; ++id) monday.add(mix(id));
    for (std::uint64_t id = 40'000; id < 100'000; ++id) tuesday.add(mix(id));     // 20000 came on both days
    std::cout << "Monday " << monday.estimate() << ", Tuesday " << tuesday.estimate();
    monday.merge(tuesday);
    std::cout << ", both days together " << monday.estimate() << '\n';

    HyperLogLog unmixed(12);
    for (std::uint64_t id = 0; id < 100'000; ++id) unmixed.add(id);               // "hash" = the number itself
    std::cout << "without mixing: " << unmixed.estimate() << '\n';
}
// Output:
// Monday 60863, Tuesday 60895, both days together 101737
// without mixing: 1
```

Adding the two daily numbers would give 120,000 visitors. The merged counter recognizes the 20,000 people who came on both days, although no list of visitors exists anywhere. So you can store one small counter per day and later get the number for any week or month. Two Bloom filters of the same size can be merged as well, by a bitwise OR.

The last line shows what happens without a good hash function: 100,000 different IDs are counted as one. All of them are small numbers, so their first 12 bits are zero and they all land in the same register.

This is a real danger in C++, because `std::hash` doesn't have to mix the bits. In libstdc++ and libc++, `std::hash<int>` returns the number itself. The MSVC library mixes it. Code that works on Windows can therefore fail silently on Linux. Always use a hash function whose quality you know, such as the one above for integers, or XXH3 or wyhash for strings. All machines whose results are merged must use the same one.

---

## Notes

- You can't remove an element from a Bloom filter, because its bits may belong to others too. Counting Bloom filters and cuckoo filters support removal.
- For data that never changes, an XOR filter or a ribbon filter needs less memory than a Bloom filter with the same error rate.
- If someone can choose the elements and knows your hash function, they can fill all bits on purpose. Mix a secret random number into the hash if that matters.
- A *count-min sketch* answers a third question in the same style: how often have I seen this element, approximately?
- Redis has HyperLogLog built in (`PFADD`, `PFCOUNT`, `PFMERGE`). Many databases offer it as `APPROX_COUNT_DISTINCT` or under a similar name.
