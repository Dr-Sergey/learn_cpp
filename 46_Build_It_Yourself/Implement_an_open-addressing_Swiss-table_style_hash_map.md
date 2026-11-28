# Implement an open-addressing Swiss-table style hash map

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://abseil.io/about/design/swisstables>  

---

## Topic Overview

`std::unordered_map` is a *node-based* hash table: each bucket is a linked list, and every element lives in its own heap allocation. The standard requires this, because references to elements must stay valid across rehashing. It costs an allocation per insert and a cache miss per node visited.

*Open addressing* stores elements directly in one flat array. On a collision, it probes other slots of the same array until it finds the key or an empty slot. Modern designs such as Google's Swiss table (`absl::flat_hash_map`), `boost::unordered_flat_map` and Folly's F14 add a separate array of one-byte *control bytes*, one per slot:

| Control byte | Meaning |
| --- | --- |
| `0x80` | Empty: probing can stop here |
| `0xFE` | Deleted (tombstone): keep probing, but the slot can be reused |
| `0x00`-`0x7F` | Full: the low 7 bits of the key's hash ("H2") |

The hash is split in two. The high bits (H1) choose the starting slot, and the low 7 bits (H2) are stored in the control byte. A lookup compares H2 against control bytes first, and only compares full keys when the 7 bits match. That happens for about 1 in 128 non-matching slots, so most probes never touch the slot array at all. The real implementations compare 16 control bytes at once with one SSE2 instruction. The version below compares them one at a time, which is simpler and keeps every other idea intact:

```cpp
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

template <class K, class V, class Hash = std::hash<K>>
class FlatMap {
    static constexpr std::uint8_t kEmpty = 0x80, kDeleted = 0xFE;

public:
    explicit FlatMap(std::size_t capacity = 16) { rehash(capacity); }

    bool insert(const K& key, V value) {
        if ((size_ + tombstones_ + 1) * 8 > ctrl_.size() * 7)     // max load 7/8
            rehash(size_ * 2 >= ctrl_.size() ? ctrl_.size() * 2 : ctrl_.size());
        auto [h1, h2] = split(Hash{}(key));
        std::size_t first_free = SIZE_MAX;
        for (std::size_t i = h1 & mask();; i = (i + 1) & mask()) {    // linear probing
            const std::uint8_t c = ctrl_[i];
            if (c == h2 && slots_[i]->first == key) return false;       // already present
            if (c == kDeleted && first_free == SIZE_MAX) first_free = i;
            if (c == kEmpty) {
                if (first_free == SIZE_MAX) first_free = i;
                else --tombstones_;                                     // reusing a tombstone
                ctrl_[first_free] = h2;
                slots_[first_free].emplace(key, std::move(value));
                ++size_;
                return true;
            }
        }
    }

    V* find(const K& key) {
        auto [h1, h2] = split(Hash{}(key));
        for (std::size_t i = h1 & mask();; i = (i + 1) & mask()) {
            if (ctrl_[i] == kEmpty) return nullptr;                     // end of probe chain
            if (ctrl_[i] == h2 && slots_[i]->first == key) return &slots_[i]->second;
        }
    }

    bool erase(const K& key) {
        auto [h1, h2] = split(Hash{}(key));
        for (std::size_t i = h1 & mask();; i = (i + 1) & mask()) {
            if (ctrl_[i] == kEmpty) return false;
            if (ctrl_[i] == h2 && slots_[i]->first == key) {
                slots_[i].reset();
                ctrl_[i] = kDeleted;             // not kEmpty: that would cut later probe chains
                --size_; ++tombstones_;
                return true;
            }
        }
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return ctrl_.size(); }

private:
    std::size_t mask() const noexcept { return ctrl_.size() - 1; }   // capacity is a power of 2

    static std::pair<std::size_t, std::uint8_t> split(std::size_t h) noexcept {
        h *= 0x9E3779B97F4A7C15ull;                          // mix: std::hash<int> is the identity
        return {h >> 7, static_cast<std::uint8_t>(h & 0x7F)};
    }

    void rehash(std::size_t cap) {
        std::size_t n = 16;
        while (n < cap) n *= 2;
        std::vector<std::uint8_t> old_ctrl = std::exchange(ctrl_, std::vector<std::uint8_t>(n, kEmpty));
        std::vector<std::optional<std::pair<K, V>>> old = std::exchange(slots_, decltype(slots_)(n));
        size_ = tombstones_ = 0;
        for (std::size_t i = 0; i < old.size(); ++i)
            if (old_ctrl[i] < 0x80) insert(old[i]->first, std::move(old[i]->second));
    }

    std::vector<std::uint8_t> ctrl_;
    std::vector<std::optional<std::pair<K, V>>> slots_;
    std::size_t size_ = 0, tombstones_ = 0;
};

int main() {
    FlatMap<std::string, int> ages;
    ages.insert("ada", 36);
    ages.insert("alan", 41);
    ages.insert("grace", 85);
    ages.insert("ada", 99);                    // duplicate key: ignored
    ages.erase("alan");

    for (const char* name : {"ada", "alan", "grace", "linus"}) {
        if (int* age = ages.find(name)) std::printf("%-6s %d\n", name, *age);
        else                            std::printf("%-6s (not found)\n", name);
    }

    FlatMap<int, int> squares;
    for (int i = 0; i < 1000; ++i) squares.insert(i, i * i);
    for (int i = 0; i < 1000; i += 2) squares.erase(i);
    std::printf("size %zu, capacity %zu, 999^2 = %d\n", squares.size(), squares.capacity(), *squares.find(999));
}
// Output:
// ada    36
// alan   (not found)
// grace  85
// linus  (not found)
// size 500, capacity 2048, 999^2 = 998001
```

---

## Self-Assessment

### Q1: Why does `erase` leave a tombstone instead of marking the slot empty?

Because a lookup stops at the first empty slot. Suppose keys A and B hash to the same starting slot: A went into slot 5 and B, after probing past it, into slot 6. Erasing A by marking slot 5 *empty* would make a later `find(B)` start at 5, see "empty" and wrongly report that B is absent. A tombstone says "something was here, keep probing". Tombstones are reused by later inserts and cleared by the next rehash. The load check counts them, so that a table full of tombstones still triggers a rehash instead of probing forever.

### Q2: How do real Swiss tables test 16 control bytes at once?

They load a 16-byte group of control bytes into an SSE2 register, broadcast H2 into another, and compare all 16 lanes in one instruction. `_mm_movemask_epi8` turns the result into a 16-bit mask with one bit per matching slot:

<!-- compile: fragment: SSE2 group match, as used by Swiss tables -->
```cpp
#include <emmintrin.h>
#include <cstdint>

// Bit i is set if ctrl[i] == h2, for the 16 control bytes starting at 'ctrl'.
inline std::uint32_t match_h2(const std::uint8_t* ctrl, std::uint8_t h2) {
    __m128i group = _mm_loadu_si128(reinterpret_cast<const __m128i*>(ctrl));
    __m128i want  = _mm_set1_epi8(static_cast<char>(h2));
    return static_cast<std::uint32_t>(_mm_movemask_epi8(_mm_cmpeq_epi8(group, want)));
}
// Empty slots: _mm_movemask_epi8(group) gives the high bits, set for both
// empty (0x80) and deleted (0xFE); a second compare against 0x80 isolates empty.
```

The lookup then iterates over the set bits (`std::countr_zero`), compares full keys only for those few slots, and moves to the next group only if the group has no empty slot. Probing goes group by group (quadratically) rather than slot by slot. With a good hash, almost every lookup finishes in the first group.

### Q3: What does an open-addressing map give up compared with `std::unordered_map`?

| Property | `std::unordered_map` | Flat open addressing |
| --- | --- | --- |
| Allocation per insert | Yes (one node each) | No (amortized array growth) |
| Lookup cache misses | Bucket array + each node | Usually one or two |
| Pointer/reference stability | Stable across rehash | Invalidated by every rehash |
| Very large values | Fine | Moved on every rehash; store a pointer instead |
| Bucket interface | Yes (required by the standard) | No |
| Sensitivity to bad hashes | Long chains | Long probe sequences; needs well-mixed hashes |

The pointer-stability difference is why `std::unordered_map` cannot simply be replaced in the standard. Code may hold pointers to elements across inserts. When you do not need that guarantee, a flat map is usually 2-5 times faster for lookups and uses less memory. `boost::unordered_node_map` and `absl::node_hash_map` offer the open-addressing layout with stable references, at the cost of one allocation per element.

---

## Notes

- `std::hash<int>` is the identity function in all major standard libraries. Open-addressing tables must mix the hash themselves (as `split` does), or sequential keys cluster badly.
- Keeping the capacity a power of two turns `% capacity` into a mask, but makes the table sensitive to hashes whose low bits vary little. Mixing fixes that too.
- This teaching version stores `std::optional<std::pair<K, V>>` for simplicity. Real implementations use raw storage, so a slot costs exactly `sizeof(pair)`, with the control bytes kept in a separate array.
- C++26 has no standard flat hash map. `std::flat_map` (C++23) is a *sorted* vector-backed map with O(log n) lookup, a different structure.
