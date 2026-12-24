# Implement a B+ tree sized to cache lines

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/B%2B_tree>  

---

## Topic Overview

`std::map` stores each element in its own node. With a million elements, a lookup visits about 20 nodes, and many of them are not in the cache. A B+ tree puts many keys into each node instead. The tree becomes much flatter, and each cache miss brings in several useful keys at once.

```text
inner nodes              [ 30 | 60 ]                 only keys, to find the way
                        /     |     \
leaves      [10 20 25] -> [30 40 55] -> [60 80]      all keys and values, linked
```

- **Inner nodes** contain only keys and links. A node with `n` keys has `n + 1` children, and `keys[i]` is the smallest key below child `i + 1`.
- **Leaves** contain all keys with their values. Each leaf knows the next one, so reading a range means walking along the bottom.
- **All leaves have the same depth.** The tree never needs rotations. A full node is split in two, and if the root is split, the tree grows by one level at the top.

Databases have used this structure for decades, with nodes as large as a disk page. The same idea works in memory, with nodes of a few cache lines. This page builds such a tree, tests it against `std::map`, and measures which node size is best.

---

## Self-Assessment

### Q1: Implement insert, find and range scans

Most explanations insert first and then split nodes on the way back up. That needs recursion or links to the parents. This version splits every full node that it meets on the way *down*. The parent then always has room for one more key, and a simple loop is enough:

```cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <map>
#include <vector>

template <class Key, class Value, int Capacity = 32>
class BPlusTree {
    static_assert(Capacity >= 3);

public:
    const Value* find(const Key& key) const {
        const Leaf& leaf = leaves_[leaf_for(key)];
        const int i = first_not_less(leaf, key);
        return i < leaf.count && leaf.keys[i] == key ? &leaf.values[i] : nullptr;
    }

    bool insert(const Key& key, const Value& value) {            // false: the key exists already
        if (is_full(root_, height_)) {                           // the tree grows at the top
            inners_.emplace_back().children[0] = root_;
            root_ = static_cast<int>(inners_.size()) - 1;
            split_child(root_, 0, height_++);
        }
        int node = root_;
        for (int level = height_; level > 0; --level) {
            int i = child_for(inners_[node], key);
            if (is_full(inners_[node].children[i], level - 1)) { // split on the way down: the parent has room
                split_child(node, i, level - 1);
                if (!(key < inners_[node].keys[i])) ++i;
            }
            node = inners_[node].children[i];
        }

        Leaf& leaf = leaves_[node];
        const int i = first_not_less(leaf, key);
        if (i < leaf.count && leaf.keys[i] == key) return false;
        std::copy_backward(leaf.keys.begin() + i, leaf.keys.begin() + leaf.count, leaf.keys.begin() + leaf.count + 1);
        std::copy_backward(leaf.values.begin() + i, leaf.values.begin() + leaf.count, leaf.values.begin() + leaf.count + 1);
        leaf.keys[i] = key;
        leaf.values[i] = value;
        ++leaf.count;
        return true;
    }

    template <class Visit>
    void for_each_in(const Key& first, const Key& last, Visit visit) const {     // keys in [first, last)
        int node = leaf_for(first);
        int i = first_not_less(leaves_[node], first);
        for (; node >= 0; node = leaves_[node].next, i = 0)
            for (const Leaf& leaf = leaves_[node]; i < leaf.count; ++i) {
                if (!(leaf.keys[i] < last)) return;
                visit(leaf.keys[i], leaf.values[i]);
            }
    }

    int height() const { return height_; }

private:
    struct Leaf {
        int count = 0;
        int next = -1;                                           // the leaf with the next larger keys
        std::array<Key, Capacity> keys;
        std::array<Value, Capacity> values;
    };
    struct Inner {
        int count = 0;                                           // number of keys, one less than children
        std::array<Key, Capacity> keys;                          // keys[i] is the smallest key below children[i + 1]
        std::array<int, Capacity + 1> children;                  // indexes into inners_ or, at the bottom, leaves_
    };

    static int first_not_less(const Leaf& leaf, const Key& key) {
        return static_cast<int>(std::lower_bound(leaf.keys.begin(), leaf.keys.begin() + leaf.count, key) - leaf.keys.begin());
    }
    static int child_for(const Inner& inner, const Key& key) {
        return static_cast<int>(std::upper_bound(inner.keys.begin(), inner.keys.begin() + inner.count, key) - inner.keys.begin());
    }
    int leaf_for(const Key& key) const {
        int node = root_;
        for (int level = height_; level > 0; --level) node = inners_[node].children[child_for(inners_[node], key)];
        return node;
    }
    bool is_full(int node, int level) const {
        return (level == 0 ? leaves_[node].count : inners_[node].count) == Capacity;
    }

    void split_child(int parent, int index, int level) {         // moves the upper half to a new node on the right
        const int left = inners_[parent].children[index];
        int right;
        Key separator;
        if (level == 0) {
            right = static_cast<int>(leaves_.size());
            leaves_.emplace_back();                              // may move all leaves, so take references after it
            Leaf &a = leaves_[left], &b = leaves_[right];
            const int half = a.count / 2;
            std::copy(a.keys.begin() + half, a.keys.begin() + a.count, b.keys.begin());
            std::copy(a.values.begin() + half, a.values.begin() + a.count, b.values.begin());
            b.count = a.count - half;
            a.count = half;
            b.next = a.next;
            a.next = right;
            separator = b.keys[0];
        } else {
            right = static_cast<int>(inners_.size());
            inners_.emplace_back();
            Inner &a = inners_[left], &b = inners_[right];
            const int half = a.count / 2;                        // this key moves up instead of being copied
            std::copy(a.keys.begin() + half + 1, a.keys.begin() + a.count, b.keys.begin());
            std::copy(a.children.begin() + half + 1, a.children.begin() + a.count + 1, b.children.begin());
            b.count = a.count - half - 1;
            a.count = half;
            separator = a.keys[half];
        }
        Inner& p = inners_[parent];
        std::copy_backward(p.keys.begin() + index, p.keys.begin() + p.count, p.keys.begin() + p.count + 1);
        std::copy_backward(p.children.begin() + index + 1, p.children.begin() + p.count + 1, p.children.begin() + p.count + 2);
        p.keys[index] = separator;
        p.children[index + 1] = right;
        ++p.count;
    }

    std::vector<Leaf> leaves_{1};                                // an empty tree is one empty leaf
    std::vector<Inner> inners_;
    int root_ = 0;
    int height_ = 0;                                             // inner levels above the leaves
};

int main() {
    BPlusTree<int, int, 4> tree;                                 // tiny nodes, so that many of them split
    std::map<int, int> expected;
    std::uint32_t state = 1;
    for (int i = 0; i < 20'000; ++i) {
        state = state * 1664525u + 1013904223u;
        const int key = static_cast<int>(state >> 17);
        if (tree.insert(key, i) != expected.try_emplace(key, i).second) return 1;
    }

    int errors = 0;
    for (int key = 0; key < (1 << 15); ++key) {
        const int* value = tree.find(key);
        const auto it = expected.find(key);
        errors += (value == nullptr) != (it == expected.end()) || (value && *value != it->second);
    }
    auto it = expected.lower_bound(1'000);
    int visited = 0;
    tree.for_each_in(1'000, 30'000, [&](int key, int value) {
        errors += key != it->first || value != it->second;
        ++it, ++visited;
    });
    errors += it != expected.lower_bound(30'000);
    std::cout << expected.size() << " keys, height " << tree.height() << ", " << visited << " in the range, "
              << errors << " errors\n";
}
// Output:
// 14867 keys, height 8, 13113 in the range, 0 errors
```

- **Nodes are addressed by index**, in one vector per kind of node. The tree has no owning pointers and needs no destructor. `height_` says how many levels of inner nodes to go through, so a node doesn't have to store what kind it is.
- **References are taken after `emplace_back()`.** Adding a node can move all others.
- **Splitting differs between the levels.** A leaf copies its middle key up, because the leaf must keep all keys. An inner node *moves* its middle key up.
- **The test uses tiny nodes.** With four keys per node, 15,000 keys cause thousands of splits on eight levels. `std::map` has a simple job here: it is the reference that the new code is compared with, for keys that exist and for keys that don't.

### Q2: How large should a node be?

This program measures the class from Q1 with different capacities. Keys and values are 64-bit integers:

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <utility>
#include <vector>

template <class Key, class Value, int Capacity = 32>
class BPlusTree {
    static_assert(Capacity >= 3);

public:
    const Value* find(const Key& key) const {
        const Leaf& leaf = leaves_[leaf_for(key)];
        const int i = first_not_less(leaf, key);
        return i < leaf.count && leaf.keys[i] == key ? &leaf.values[i] : nullptr;
    }

    bool insert(const Key& key, const Value& value) {            // false: the key exists already
        if (is_full(root_, height_)) {                           // the tree grows at the top
            inners_.emplace_back().children[0] = root_;
            root_ = static_cast<int>(inners_.size()) - 1;
            split_child(root_, 0, height_++);
        }
        int node = root_;
        for (int level = height_; level > 0; --level) {
            int i = child_for(inners_[node], key);
            if (is_full(inners_[node].children[i], level - 1)) { // split on the way down: the parent has room
                split_child(node, i, level - 1);
                if (!(key < inners_[node].keys[i])) ++i;
            }
            node = inners_[node].children[i];
        }

        Leaf& leaf = leaves_[node];
        const int i = first_not_less(leaf, key);
        if (i < leaf.count && leaf.keys[i] == key) return false;
        std::copy_backward(leaf.keys.begin() + i, leaf.keys.begin() + leaf.count, leaf.keys.begin() + leaf.count + 1);
        std::copy_backward(leaf.values.begin() + i, leaf.values.begin() + leaf.count, leaf.values.begin() + leaf.count + 1);
        leaf.keys[i] = key;
        leaf.values[i] = value;
        ++leaf.count;
        return true;
    }

    template <class Visit>
    void for_each_in(const Key& first, const Key& last, Visit visit) const {     // keys in [first, last)
        int node = leaf_for(first);
        int i = first_not_less(leaves_[node], first);
        for (; node >= 0; node = leaves_[node].next, i = 0)
            for (const Leaf& leaf = leaves_[node]; i < leaf.count; ++i) {
                if (!(leaf.keys[i] < last)) return;
                visit(leaf.keys[i], leaf.values[i]);
            }
    }

    int height() const { return height_; }

private:
    struct Leaf {
        int count = 0;
        int next = -1;                                           // the leaf with the next larger keys
        std::array<Key, Capacity> keys;
        std::array<Value, Capacity> values;
    };
    struct Inner {
        int count = 0;                                           // number of keys, one less than children
        std::array<Key, Capacity> keys;                          // keys[i] is the smallest key below children[i + 1]
        std::array<int, Capacity + 1> children;                  // indexes into inners_ or, at the bottom, leaves_
    };

    static int first_not_less(const Leaf& leaf, const Key& key) {
        return static_cast<int>(std::lower_bound(leaf.keys.begin(), leaf.keys.begin() + leaf.count, key) - leaf.keys.begin());
    }
    static int child_for(const Inner& inner, const Key& key) {
        return static_cast<int>(std::upper_bound(inner.keys.begin(), inner.keys.begin() + inner.count, key) - inner.keys.begin());
    }
    int leaf_for(const Key& key) const {
        int node = root_;
        for (int level = height_; level > 0; --level) node = inners_[node].children[child_for(inners_[node], key)];
        return node;
    }
    bool is_full(int node, int level) const {
        return (level == 0 ? leaves_[node].count : inners_[node].count) == Capacity;
    }

    void split_child(int parent, int index, int level) {         // moves the upper half to a new node on the right
        const int left = inners_[parent].children[index];
        int right;
        Key separator;
        if (level == 0) {
            right = static_cast<int>(leaves_.size());
            leaves_.emplace_back();                              // may move all leaves, so take references after it
            Leaf &a = leaves_[left], &b = leaves_[right];
            const int half = a.count / 2;
            std::copy(a.keys.begin() + half, a.keys.begin() + a.count, b.keys.begin());
            std::copy(a.values.begin() + half, a.values.begin() + a.count, b.values.begin());
            b.count = a.count - half;
            a.count = half;
            b.next = a.next;
            a.next = right;
            separator = b.keys[0];
        } else {
            right = static_cast<int>(inners_.size());
            inners_.emplace_back();
            Inner &a = inners_[left], &b = inners_[right];
            const int half = a.count / 2;                        // this key moves up instead of being copied
            std::copy(a.keys.begin() + half + 1, a.keys.begin() + a.count, b.keys.begin());
            std::copy(a.children.begin() + half + 1, a.children.begin() + a.count + 1, b.children.begin());
            b.count = a.count - half - 1;
            a.count = half;
            separator = a.keys[half];
        }
        Inner& p = inners_[parent];
        std::copy_backward(p.keys.begin() + index, p.keys.begin() + p.count, p.keys.begin() + p.count + 1);
        std::copy_backward(p.children.begin() + index + 1, p.children.begin() + p.count + 1, p.children.begin() + p.count + 2);
        p.keys[index] = separator;
        p.children[index + 1] = right;
        ++p.count;
    }

    std::vector<Leaf> leaves_{1};                                // an empty tree is one empty leaf
    std::vector<Inner> inners_;
    int root_ = 0;
    int height_ = 0;                                             // inner levels above the leaves
};

template <class F>
double best_ns(std::size_t count, F f) {                         // per element, fastest of three runs
    double best = 1e300;
    for (int i = 0; i < 3; ++i) {
        const auto start = std::chrono::steady_clock::now();
        f();
        const std::chrono::duration<double, std::nano> time = std::chrono::steady_clock::now() - start;
        best = std::min(best, time.count() / static_cast<double>(count));
    }
    return best;
}

using Key = std::int64_t;
std::vector<Key> keys, lookups;
Key check = 0;

template <int Capacity>
void measure_tree() {
    using Tree = BPlusTree<Key, Key, Capacity>;
    const double insert = best_ns(keys.size(), [] {
        Tree tree;
        for (Key k : keys) tree.insert(k, k);
    });
    Tree tree;
    for (Key k : keys) tree.insert(k, k);
    const double find = best_ns(lookups.size(), [&] { for (Key k : lookups) check += *tree.find(k); });
    const double scan = best_ns(keys.size(), [&] { tree.for_each_in(0, INT64_MAX, [](Key, Key v) { check += v; }); });
    std::printf("B+ tree, %3d keys   insert %4.0f   find %4.0f   scan %5.2f   height %d\n", Capacity, insert, find, scan,
                tree.height());
}

int main() {
    std::uint64_t state = 1;
    auto random = [&] {                                          // a fixed generator: the same keys everywhere
        state = state * 6364136223846793005u + 1442695040888963407u;
        return state >> 1;
    };
    for (int i = 0; i < 1'000'000; ++i) keys.push_back(static_cast<Key>(random()));
    for (int i = 0; i < 500'000; ++i) lookups.push_back(keys[random() % keys.size()]);
    std::printf("1 million keys, times in ns per key\n");

    measure_tree<4>();
    measure_tree<16>();
    measure_tree<32>();
    measure_tree<64>();
    measure_tree<256>();
    {
        const double insert = best_ns(keys.size(), [] {
            std::map<Key, Key> map;
            for (Key k : keys) map.emplace(k, k);
        });
        std::map<Key, Key> map;
        for (Key k : keys) map.emplace(k, k);
        const double find = best_ns(lookups.size(), [&] { for (Key k : lookups) check += map.find(k)->second; });
        const double scan = best_ns(keys.size(), [&] { for (const auto& [k, v] : map) check += v; });
        std::printf("std::map            insert %4.0f   find %4.0f   scan %5.2f\n", insert, find, scan);
    }
    {
        std::vector<std::pair<Key, Key>> sorted;
        for (Key k : keys) sorted.emplace_back(k, k);
        std::ranges::sort(sorted);
        const double find = best_ns(lookups.size(), [&] {
            for (Key k : lookups) check += std::ranges::lower_bound(sorted, k, {}, &std::pair<Key, Key>::first)->second;
        });
        const double scan = best_ns(keys.size(), [&] { for (const auto& [k, v] : sorted) check += v; });
        std::printf("sorted vector                     find %4.0f   scan %5.2f\n", find, scan);
    }
    std::printf("(check: %lld)\n", static_cast<long long>(check));
}
```

One million random keys, times per key in nanoseconds, on an Intel Core i5-11400H. Each time is the fastest of three, the ranges come from three program runs.

Clang 19 `-O2`, MSVC library:

|  | Insert | Find | Read all in order | Inner levels |
| --- | --- | --- | --- | --- |
| B+ tree, 4 keys per node | 391 to 501 | 523 to 551 | 31.71 to 31.88 | 12 |
| B+ tree, 16 keys per node | 198 to 209 | 222 to 288 | 7.40 to 8.87 | 5 |
| B+ tree, 32 keys per node | 193 to 222 | 201 to 271 | 4.57 to 5.93 | 4 |
| B+ tree, 64 keys per node | 203 to 237 | 181 to 212 | 3.31 to 3.62 | 3 |
| B+ tree, 256 keys per node | 265 to 345 | 168 to 197 | 2.15 to 2.61 | 2 |
| `std::map` | 875 to 894 | 378 to 382 | 91.40 to 93.23 |  |
| Sorted vector |  | 161 to 163 | 0.65 to 0.74 |  |

g++ 11 `-O2`, libstdc++:

|  | Insert | Find | Read all in order | Inner levels |
| --- | --- | --- | --- | --- |
| B+ tree, 4 keys per node | 347 to 457 | 426 to 539 | 30.21 to 37.19 | 12 |
| B+ tree, 16 keys per node | 184 to 222 | 198 to 235 | 7.10 to 8.51 | 5 |
| B+ tree, 32 keys per node | 173 to 184 | 186 to 194 | 4.17 to 4.28 | 4 |
| B+ tree, 64 keys per node | 177 to 182 | 183 to 186 | 2.72 to 2.79 | 3 |
| B+ tree, 256 keys per node | 214 to 219 | 191 to 193 | 1.48 to 1.55 | 2 |
| `std::map` | 765 to 777 | 826 to 872 | 144.62 to 150.31 |  |
| Sorted vector |  | 173 to 175 | 0.74 to 0.80 |  |

- **Four keys are too few.** The tree has 12 levels of inner nodes, and each one is a possible cache miss.
- **From 16 to 256 keys, the time to find a key changes much less.** The tree gets flatter, but searching inside a node takes longer. The best size depends on the types of the keys and on the machine, so treat the capacity as something to measure.
- **Scans and inserts pull in different directions.** Larger leaves make scans faster, because more elements lie side by side. But an insert has to move half a leaf on average.
- **32 keys are a good compromise here.** The keys of a node take 256 bytes, which is four cache lines.

Compared to `std::map`, the tree with 32 keys inserted elements more than 4 times as fast, and read all of them in order 15 to 36 times as fast. It found single elements 1.4 to 1.9 times as fast with the MSVC library, and more than 4 times as fast with libstdc++. The two versions of `std::map` differ a lot there, so the gain depends on the platform too. The sorted vector finds keys about as fast as the best trees, and reading it in order is more than 5 times as fast as reading the tree with 32 keys. So if your data doesn't change, you don't need a tree at all.

### Q3: What is missing before you can use it in production?

**Deletion.** The textbook merges a node with its neighbor when it becomes less than half full. Not every database does that. PostgreSQL, for example, removes a page only when it is completely empty. Simply removing the element from its leaf is correct with the code above. `find()` handles a leaf with few keys, and range scans walk over an empty one:

<!-- compile: fragment: a member function for the class above -->
```cpp
bool erase(const Key& key) {
    Leaf& leaf = leaves_[leaf_for(key)];
    const int i = first_not_less(leaf, key);
    if (i == leaf.count || !(leaf.keys[i] == key)) return false;
    std::copy(leaf.keys.begin() + i + 1, leaf.keys.begin() + leaf.count, leaf.keys.begin() + i);
    std::copy(leaf.values.begin() + i + 1, leaf.values.begin() + leaf.count, leaf.values.begin() + i);
    --leaf.count;
    return true;
}
```

The separator in the inner node stays behind, even if its key is gone. That is harmless, because it is only a signpost. If you delete most of the elements for good, rebuild the tree.

**Iterators and references.** In `std::map`, references to elements stay valid until the element is erased. Here, every insert can move elements within a leaf, to another leaf, or to a new place in memory. That is the price for storing them side by side, and the main reason why `std::map` can't be implemented this way.

**General types.** The arrays in a node construct all keys and values at once, so both types need a default constructor. Types that can only be moved need `std::move` in place of `std::copy`. An exception thrown while elements are moved would leave a broken node.

If you may use a library, take a tested one. Abseil's `absl::btree_map` has almost the interface of `std::map`. C++23 adds `std::flat_map`, which has the interface of a map and keeps its elements in sorted vectors.

---

## Notes

- With 32 keys per node, a million elements need only five levels, leaves included. The inner nodes are small enough to stay in the cache, so a lookup typically goes to main memory only for the leaf.
- To load many sorted elements at once, fill the leaves from left to right and build the inner levels from them. That is much faster than single inserts and leaves no half-empty nodes.
- When keys arrive in ascending order, splitting in the middle leaves every node half empty. Real implementations split at the end if the new key is the largest.
- `std::vector` briefly needs memory for the old and the new array when it grows. For very large trees, a `std::deque` or a list of blocks avoids this, and nodes never move.
- The comparison uses `<` and, in the leaves, `==`. A version for general use should take a comparison function like `std::map` and use only that.
