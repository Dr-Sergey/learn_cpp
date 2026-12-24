# Group elements with union-find

**Category:** Algorithms and Data Structures  
**Standard:** C++17  
**Reference:** <https://en.wikipedia.org/wiki/Disjoint-set_data_structure>  

---

## Topic Overview

Union-find, also called *disjoint sets*, keeps track of groups that only ever grow together. It has two operations:

- `find(x)` returns the representative of the group that contains `x`. Two elements are in the same group if their representatives are the same.
- `unite(a, b)` merges two groups.

It answers "are these two connected?" while connections are still being added. A breadth-first search would have to start over after each new connection. Typical uses are merging duplicate records, finding connected regions in an image, building networks, and unifying types in a compiler.

Each group is a tree, stored in a single array: every element points to its parent, and the root is the representative. Two small tricks keep the trees flat:

- **Union by size:** the root of the smaller group is attached to the root of the larger one.
- **Path halving:** on its way to the root, `find()` lets each element that it visits point to its grandparent.

With both, a sequence of operations takes almost constant time per operation. The exact bound contains the inverse Ackermann function, which is below 5 for any input that fits into a computer.

---

## Self-Assessment

### Q1: Merge records that belong to the same person

Two records belong together if they share an email address or a phone number, directly or through other records:

```cpp
#include <iostream>
#include <map>
#include <numeric>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class UnionFind {
public:
    explicit UnionFind(int count) : parent_(count), size_(count, 1) {
        std::iota(parent_.begin(), parent_.end(), 0);            // at first, everyone is alone
    }
    int find(int x) {                                            // the representative of x's group
        while (parent_[x] != x) x = parent_[x] = parent_[parent_[x]];
        return x;
    }
    bool unite(int a, int b) {                                   // false: they were together already
        a = find(a), b = find(b);
        if (a == b) return false;
        if (size_[a] < size_[b]) std::swap(a, b);
        parent_[b] = a;                                          // the smaller group joins the larger one
        size_[a] += size_[b];
        return true;
    }

private:
    std::vector<int> parent_, size_;
};

int main() {
    struct Record {
        std::string name, email, phone;
    };
    const std::vector<Record> records{
        {"A. Berg", "ab@example.com", "555-0101"},
        {"C. Dahl", "cd@example.com", "555-0102"},
        {"Anna Berg", "anna@example.com", "555-0101"},           // same phone as record 0
        {"Berg, A.", "anna@example.com", "555-0103"},            // same address as record 2
        {"Carl Dahl", "cd@example.com", "555-0104"},             // same address as record 1
    };

    UnionFind people(static_cast<int>(records.size()));
    std::unordered_map<std::string, int> first_with;             // the first record with this address or phone
    for (int r = 0; r < static_cast<int>(records.size()); ++r)
        for (const std::string& key : {records[r].email, records[r].phone}) {
            const auto [entry, is_new] = first_with.try_emplace(key, r);
            if (!is_new) people.unite(r, entry->second);
        }

    std::map<int, std::vector<std::string>> groups;
    for (int r = 0; r < static_cast<int>(records.size()); ++r) groups[people.find(r)].push_back(records[r].name);
    for (const auto& [representative, names] : groups) {
        for (const std::string& name : names) std::cout << '[' << name << "] ";
        std::cout << '\n';
    }
}
// Output:
// [A. Berg] [Anna Berg] [Berg, A.]
// [C. Dahl] [Carl Dahl]
```

Nothing compares "A. Berg" with "Berg, A." directly. Record 0 and record 2 share a phone number, records 2 and 3 share an address, and so all three end up in one group. Each record needs two hash lookups, instead of a comparison with every other record.

The representative is an arbitrary member of the group. Don't show it to users or store it: which element becomes the root depends on the order of the calls.

### Q2: How much do the two tricks matter?

This version counts how many parent links it follows:

```cpp
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <utility>
#include <vector>

class CountingUnionFind {
public:
    CountingUnionFind(int count, bool by_size, bool halving)
        : parent_(count), size_(count, 1), by_size_(by_size), halving_(halving) {
        std::iota(parent_.begin(), parent_.end(), 0);
    }
    int find(int x) {
        while (parent_[x] != x) {
            if (halving_) parent_[x] = parent_[parent_[x]];
            x = parent_[x];
            ++steps;
        }
        return x;
    }
    void unite(int a, int b) {
        a = find(a), b = find(b);
        if (a == b) return;
        if (by_size_ && size_[a] < size_[b]) std::swap(a, b);
        parent_[b] = a;
        size_[a] += size_[b];
    }
    long long steps = 0;

private:
    std::vector<int> parent_, size_;
    bool by_size_, halving_;
};

int main() {
    const int count = 20'000;
    std::cout << "                     bad order   random order\n";
    for (auto [by_size, halving] : {std::pair{false, false}, {true, false}, {false, true}, {true, true}}) {
        CountingUnionFind bad(count, by_size, halving);
        for (int i = 1; i < count; ++i) bad.unite(i, 0);         // puts the whole group under a new vertex

        CountingUnionFind random(count, by_size, halving);
        std::uint64_t state = 1;
        auto pick = [&] {                                        // a fixed generator: the same pairs everywhere
            state = state * 6364136223846793005u + 1442695040888963407u;
            return static_cast<int>((state >> 33) % count);
        };
        for (int i = 0; i < 4 * count; ++i) {
            const int a = pick(), b = pick();
            random.unite(a, b);
        }
        std::cout << (by_size ? "by size" : "       ") << (halving ? " + halving " : "           ")
                  << std::setw(12) << bad.steps << std::setw(15) << random.steps << '\n';
    }
}
// Output:
//                      bad order   random order
//                      199970001      275969019
// by size                  19998         265252
//         + halving        19998         251865
// by size + halving        19998         137723
```

Without the tricks, the trees degenerate into long chains. 20,000 elements already cost 200 million steps in the bad order, and even more in a random one. Each trick alone brings this down by a factor of about a thousand or more. In the random test, both together need only about half as many steps as one alone. That is less than one step for each of the 160,000 calls of `find()`.

Path halving changes the array even in `find()`. That has two consequences. `find()` can't be `const` without `mutable`, and two threads must not call it at the same time without a lock. If many threads only read, call `find()` once for every element first, store the results, and share those.

### Q3: Build a cheapest network, and deal with removed connections

Kruskal's algorithm is union-find plus sorting. A cable is worth its money only if it connects two groups that are still separate:

```cpp
#include <algorithm>
#include <iostream>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

class UnionFind {                                                // as in Q1
public:
    explicit UnionFind(int count) : parent_(count), size_(count, 1) {
        std::iota(parent_.begin(), parent_.end(), 0);
    }
    int find(int x) {
        while (parent_[x] != x) x = parent_[x] = parent_[parent_[x]];
        return x;
    }
    bool unite(int a, int b) {
        a = find(a), b = find(b);
        if (a == b) return false;
        if (size_[a] < size_[b]) std::swap(a, b);
        parent_[b] = a;
        size_[a] += size_[b];
        return true;
    }

private:
    std::vector<int> parent_, size_;
};

struct Cable {
    int from, to, cost;
};

int main() {
    const std::vector<std::string> sites{"office", "lab", "plant", "depot", "store"};
    std::vector<Cable> offers{{0, 1, 4}, {0, 2, 8}, {1, 2, 3}, {1, 3, 7}, {2, 3, 5}, {3, 4, 2}, {2, 4, 6}};
    const int count = static_cast<int>(sites.size());

    // Kruskal: take the cheapest cable that connects two groups, again and again.
    std::ranges::sort(offers, {}, &Cable::cost);
    UnionFind network(count);
    int total = 0;
    for (const Cable& c : offers)
        if (network.unite(c.from, c.to)) {
            std::cout << sites[c.from] << " - " << sites[c.to] << ' ' << c.cost << '\n';
            total += c.cost;
        }
    std::cout << "total " << total << '\n';
}
// Output:
// depot - store 2
// lab - plant 3
// office - lab 4
// plant - depot 5
// total 14
```

The result is a *minimum spanning tree*: all sites are connected at the lowest total cost.

Union-find can't undo a merge, because path halving has overwritten the structure of the old groups. If you know all changes in advance, there is an elegant way out: go through them backwards. A connection that is removed in forward time is added in backward time.

```cpp
#include <iostream>
#include <numeric>
#include <utility>
#include <vector>

class UnionFind {                                                // as in Q1, and it counts the groups
public:
    explicit UnionFind(int count) : groups(count), parent_(count), size_(count, 1) {
        std::iota(parent_.begin(), parent_.end(), 0);
    }
    int find(int x) {
        while (parent_[x] != x) x = parent_[x] = parent_[parent_[x]];
        return x;
    }
    void unite(int a, int b) {
        a = find(a), b = find(b);
        if (a == b) return;
        if (size_[a] < size_[b]) std::swap(a, b);
        parent_[b] = a;
        size_[a] += size_[b];
        --groups;
    }
    int groups;

private:
    std::vector<int> parent_, size_;
};

int main() {
    // Links between 5 servers, in the order in which they failed. All were up at the start.
    const std::vector<std::pair<int, int>> failed{{0, 1}, {3, 4}, {1, 2}, {0, 2}, {2, 3}};

    UnionFind servers(5);                                        // the state after the last failure
    std::vector<int> groups_after(failed.size());
    for (std::size_t i = failed.size(); i-- > 0;) {
        groups_after[i] = servers.groups;
        servers.unite(failed[i].first, failed[i].second);        // going back in time, the link comes up again
    }
    std::cout << "at the start: " << servers.groups << '\n';
    for (std::size_t i = 0; i < failed.size(); ++i)
        std::cout << "after failure " << i + 1 << ": " << groups_after[i] << '\n';
}
// Output:
// at the start: 1
// after failure 1: 1
// after failure 2: 2
// after failure 3: 3
// after failure 4: 4
// after failure 5: 5
```

If you only ever need to take back the most recent merges, leave out path halving, keep union by size, and record each change on a stack. `find()` then takes O(log n). If connections come and go in any order, look for algorithms for *dynamic connectivity*. They are much more complex.

---

## Notes

- One array is enough: store the parent for normal elements, and the negative size of the group for roots.
- Union-find knows *that* two elements are connected, but not *how*. For the path between them, search the graph with [BFS](Search_graphs_with_iterative_BFS_and_DFS.md).
- To use your own types as elements, number them first, as in [Store graphs as adjacency lists or compressed sparse rows](Store_graphs_as_adjacency_lists_or_compressed_sparse_rows.md).
- Data can be kept per group: store it at the root, and combine the two values in `unite()`. The size is the simplest example. Sums, minimums and counters work the same way.
