# Implement an LRU cache with O(1) operations

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/container/list/splice>  

---

## Topic Overview

A *least recently used* cache holds at most `capacity` entries. When it is full and a new key arrives, it evicts the entry that was used longest ago. Both `get` and `put` must be O(1). The classic solution combines two containers that each provide half of what is needed:

- A **doubly linked list** keeps entries in recency order: most recent at the front, least recent at the back. Moving a node to the front and removing the back node are O(1).
- A **hash map** from key to the node's *iterator* finds any entry in O(1).

`std::list::splice` is the key operation. It relinks an existing node to another position without copying the element, allocating, or invalidating any iterator. So the iterators stored in the map stay valid as entries move around:

```cpp
#include <cstdio>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

template <class K, class V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);   // move node to front, O(1)
        return it->second->second;
    }

    void put(const K& key, V value) {
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = std::move(value);
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {                     // evict least recently used
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, std::move(value));
        index_.emplace(key, items_.begin());
    }

    std::size_t size() const noexcept { return items_.size(); }

    template <class F> void for_each_recent_first(F f) const {
        for (const auto& [k, v] : items_) f(k, v);
    }

private:
    using Node = std::pair<K, V>;
    std::size_t capacity_;
    std::list<Node> items_;                                     // front = most recent
    std::unordered_map<K, typename std::list<Node>::iterator> index_;
};

int main() {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.get("a");                 // a becomes most recent: order a, c, b
    cache.put("d", 4);              // full: evicts b, the least recent

    std::printf("b -> %s\n", cache.get("b") ? "hit" : "miss");
    std::printf("a -> %d\n", cache.get("a").value_or(-1));
    std::printf("order:");
    cache.for_each_recent_first([](const std::string& k, int v) { std::printf(" %s=%d", k.c_str(), v); });
    std::printf("\n");
}
// Output:
// b -> miss
// a -> 1
// order: a=1 d=4 c=3
```

---

## Self-Assessment

### Q1: Why store list iterators in the map, and why must the container be a `std::list`?

The map has to point at a position in the recency list, so that `get` can move that entry to the front without searching. An iterator is exactly such a position. Storing it is only safe if it stays valid while *other* entries are inserted, moved and erased. `std::list` guarantees that: inserting or splicing never invalidates iterators, and erasing invalidates only the erased node's iterator. A `std::vector` or `std::deque` would invalidate iterators on insertion or need O(n) moves to reorder. The map's key is duplicated in the list node (`items_.back().first`) so that eviction, which starts from the list, can find and erase the map entry.

### Q2: What does each operation cost in allocations, and how can that be reduced?

Each `put` of a new key allocates a list node and a hash-map node, and each eviction frees two. `get` allocates nothing, since splice only relinks pointers. For a hot cache that churns constantly, the allocator dominates. Options:

- **Reuse the evicted node.** Instead of `pop_back` then `emplace_front`, overwrite the back node's key and value and splice it to the front, and use `std::unordered_map::extract` and `insert` (C++17 node handles) to re-key the map entry without reallocating it.
- **Use a flat hash map** (open addressing) storing indices into a pre-allocated array of nodes linked by indices instead of pointers. Then nothing is allocated after construction.
- **Heterogeneous lookup** (`is_transparent` hash and equality, C++20 for unordered containers) lets `get(std::string_view)` avoid building a temporary `std::string` key.

### Q3: How do you make the cache thread-safe?

`get` *modifies* the structure (it reorders the list), so even concurrent reads conflict. A reader-writer lock does not help: every call needs exclusive access. Practical designs:

```cpp
// 1. One mutex around everything: simple and correct, but every access serializes.
std::optional<V> get(const K& key) {
    std::lock_guard lock(mutex_);
    /* ... same body as before ... */
}

// 2. Sharding: N independent caches, each with its own mutex, selected by hash(key) % N.
//    Contention drops by about N; the eviction order becomes approximately LRU per shard.

// 3. Approximate LRU: record accesses cheaply (a timestamp or an "accessed" bit per entry)
//    and reorder lazily or evict with a CLOCK sweep. This is what many production caches
//    (and CPU caches) do, because exact LRU ordering is costly to maintain concurrently.
```

Sharding is usually the best first step. If profiling still shows contention, approximate schemes trade a little hit rate for much better scalability.

---

## Notes

- The interview version is usually exactly the code above. Be ready to explain why `splice` is O(1) and why iterators stay valid.
- `std::list` nodes are allocated individually, so iterating the recency list is cache-unfriendly. That rarely matters for an LRU cache, which almost never iterates.
- Size the cache by total memory, not entry count, when values vary in size: track the sum of value sizes and evict until under budget.
- For a time-based cache, store an expiry time in each node and check it in `get`. Expired entries can be treated as misses and removed lazily.
