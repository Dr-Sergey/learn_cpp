# Search by prefix with a trie

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Trie>  

---

## Topic Overview

A trie (pronounced like "try") stores strings as paths from a root. Each edge is one character, and strings with the same beginning share the first part of their path:

```text
root - s - t - a - c - k*          stack
               |   |
               |   + - r* - t*     star and start
               |
               + - o - p*          stop          (* = a word ends here)
```

Looking up a word takes one step per character, no matter how many words are stored. More important, the trie answers questions that a hash table can't:

- Which words start with these letters?
- Which stored string is the longest prefix of this input?

Tries are used for autocompletion, routing tables, URL routers and dictionaries for spell checking. They have one serious weakness, their size in memory. Q2 measures it, and shows that a sorted vector is often the better tool.

---

## Self-Assessment

### Q1: Complete words from their first letters

```cpp
#include <array>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

class Trie {                                                     // words of the letters a to z
public:
    void insert(std::string_view word) {
        int node = 0;
        for (char c : word) {
            if (nodes_[node].child[c - 'a'] == 0) {
                nodes_[node].child[c - 'a'] = static_cast<int>(nodes_.size());
                nodes_.emplace_back();                           // may move the nodes: indexes stay valid, pointers don't
            }
            node = nodes_[node].child[c - 'a'];
        }
        nodes_[node].is_word = true;
    }

    // Up to `limit` words that start with `prefix`, in alphabetical order.
    std::vector<std::string> complete(std::string_view prefix, std::size_t limit) const {
        int node = 0;
        for (char c : prefix) {
            node = nodes_[node].child[c - 'a'];
            if (node == 0) return {};
        }
        std::vector<std::string> found;
        std::string word(prefix);
        collect(node, word, limit, found);
        return found;
    }

private:
    struct Node {
        std::array<int, 26> child{};                             // 0 means "none": no edge leads to the root
        bool is_word = false;
    };

    void collect(int node, std::string& word, std::size_t limit, std::vector<std::string>& found) const {
        if (found.size() == limit) return;
        if (nodes_[node].is_word) found.push_back(word);
        for (int i = 0; i < 26; ++i)
            if (const int next = nodes_[node].child[i]) {
                word.push_back(static_cast<char>('a' + i));
                collect(next, word, limit, found);
                word.pop_back();
            }
    }

    std::vector<Node> nodes_{1};                                 // node 0 is the root
};

int main() {
    Trie trie;
    for (const char* word : {"stop", "star", "start", "stack", "string", "std", "vector", "static"}) trie.insert(word);

    for (const char* prefix : {"sta", "st", "x"}) {
        std::cout << prefix << ':';
        for (const std::string& word : trie.complete(prefix, 4)) std::cout << ' ' << word;
        std::cout << '\n';
    }
}
// Output:
// sta: stack star start static
// st: stack star start static
// x:
```

- **Indexes instead of pointers.** All nodes live in one vector. They need only 4 bytes per link, freeing the trie means freeing one vector, and copying it just works. A reference to a node would be invalid after the next `emplace_back()`, but an index stays valid.
- **0 means "no child".** No edge ever leads back to the root, so its index is free for this purpose. The nodes can then be initialized with zeros.
- **The order comes for free.** `collect()` visits the children from a to z, so the results are sorted.

The recursion in `collect()` is only as deep as the longest word. The class accepts only the letters a to z. For other text, treat the strings as bytes, which works for UTF-8, and use one of the node layouts from Q2.

### Q2: Is a trie faster than a sorted vector?

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

struct Trie {
    struct Node {
        std::array<int, 26> child{};
        bool is_word = false;
    };
    std::vector<Node> nodes{1};
    void insert(std::string_view word) {
        int node = 0;
        for (char c : word) {
            if (nodes[node].child[c - 'a'] == 0) {
                nodes[node].child[c - 'a'] = static_cast<int>(nodes.size());
                nodes.emplace_back();
            }
            node = nodes[node].child[c - 'a'];
        }
        nodes[node].is_word = true;
    }
    int count_from(int node) const {
        int count = nodes[node].is_word;
        for (int next : nodes[node].child)
            if (next) count += count_from(next);
        return count;
    }
    int count(std::string_view prefix) const {                   // how many words start with it
        int node = 0;
        for (char c : prefix)
            if ((node = nodes[node].child[c - 'a']) == 0) return 0;
        return count_from(node);
    }
    bool contains(std::string_view word) const {
        int node = 0;
        for (char c : word)
            if ((node = nodes[node].child[c - 'a']) == 0) return false;
        return nodes[node].is_word;
    }
};

template <class Iterator>
int count_prefix(Iterator first, Iterator last, std::string_view prefix) {       // the words are sorted
    int count = 0;
    for (; first != last && first->starts_with(prefix); ++first) ++count;
    return count;
}

template <class F>
double best_ms(F f) {                                            // fastest of five runs
    double best = 1e300;
    for (int i = 0; i < 5; ++i) {
        const auto start = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    return best;
}

int main() {
    std::uint64_t state = 1;
    auto pick = [&](int limit) {                                 // a fixed generator: the same words everywhere
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<int>((state >> 33) % limit);
    };
    std::vector<std::string> words;
    while (words.size() < 200'000) {                             // syllables, so that words share prefixes
        std::string word;
        for (int i = 2 + pick(3); i > 0; --i) {
            word += "bcdfghklmnprstvz"[pick(16)];
            word += "aeiou"[pick(5)];
        }
        if (pick(2)) word += "nrst"[pick(4)];
        words.push_back(word);
    }
    std::ranges::sort(words);
    words.erase(std::unique(words.begin(), words.end()), words.end());

    std::vector<std::string> prefixes, lookups;
    for (int i = 0; i < 100'000; ++i) {
        const std::string& word = words[pick(static_cast<int>(words.size()))];
        prefixes.push_back(word.substr(0, 4));
        lookups.push_back(word);
        if (pick(2)) lookups.back().back() = 'q';                // about half of the lookups fail
    }

    Trie trie;
    for (const std::string& word : words) trie.insert(word);
    trie.nodes.shrink_to_fit();
    const std::set<std::string, std::less<>> tree(words.begin(), words.end());

    long long sums[3][2]{};
    const double ms[3][2]{
        {best_ms([&] { for (auto& p : prefixes) sums[0][0] += trie.count(p); }),
         best_ms([&] { for (auto& w : lookups) sums[0][1] += trie.contains(w); })},
        {best_ms([&] { for (auto& p : prefixes) sums[1][0] += count_prefix(std::ranges::lower_bound(words, p), words.end(), p); }),
         best_ms([&] { for (auto& w : lookups) sums[1][1] += std::ranges::binary_search(words, w); })},
        {best_ms([&] { for (auto& p : prefixes) sums[2][0] += count_prefix(tree.lower_bound(p), tree.end(), p); }),
         best_ms([&] { for (auto& w : lookups) sums[2][1] += tree.contains(w); })},
    };
    std::printf("%zu words, %zu trie nodes of %zu bytes = %.1f MB, vector of strings %.1f MB\n", words.size(),
                trie.nodes.size(), sizeof(Trie::Node), trie.nodes.size() * sizeof(Trie::Node) / 1e6,
                words.size() * sizeof(std::string) / 1e6);
    const char* names[]{"trie", "sorted vector", "std::set"};
    for (int i = 0; i < 3; ++i)
        std::printf("%-14s prefix count %4.0f ns   lookup %4.0f ns   (check: %lld %lld)\n", names[i], ms[i][0] * 10,
                    ms[i][1] * 10, sums[i][0], sums[i][1]);
}
```

157,000 words of 4 to 9 letters, measured on an Intel Core i5-11400H. Each time is the fastest of five, the ranges come from three program runs. On average, 25 words match a prefix:

| | Memory | Clang 19 `-O2`, MSVC library: count a prefix | Look up a word | g++ 11 `-O2`, libstdc++: count a prefix | Look up a word |
| --- | --- | --- | --- | --- | --- |
| Trie | 43.6 MB | 1896 to 2045 ns | 76 to 97 ns | 1798 to 1942 ns | 79 to 91 ns |
| Sorted `std::vector` | 5.0 MB | 242 to 384 ns | 243 to 289 ns | 216 to 236 ns | 183 to 193 ns |
| `std::set` | 10 MB (64 bytes per node) | 938 to 1154 ns | 466 to 552 ns | 654 to 689 ns | 356 to 385 ns |

The trie finds a single word fastest. But going through all words with a prefix, the thing it is famous for, takes about eight times as long as in the sorted vector. In the vector, matching words are neighbors in memory: one binary search, then read on. In the trie, they are spread over many nodes, and each step can be a cache miss.

The memory has a simple explanation. Every node except the root is the child of exactly one other node. So on average, a node uses *one* of its 26 links, and 96 % of the memory for links is empty. Production tries avoid this:

- **Radix trees** merge chains of nodes with a single child into one node with a longer label.
- **Adaptive radix trees** have several node sizes, for example for 4, 16, 48 and 256 children, and exchange a node when it gets too full.
- **Sorted child lists** store only the children that exist. That costs a short search per step.

If your words rarely change, start with a sorted vector and `std::ranges::lower_bound`, as in the measurement.

### Q3: Find the longest matching prefix

This question is where a trie has no simple competitor. A router looks up the most specific network that contains an address. The trie follows the bits of the address and remembers the last route that it passed:

```cpp
#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

constexpr std::uint32_t ip(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    return a << 24 | b << 16 | c << 8 | d;
}

class RouteTable {                                               // a binary trie: one level per address bit
public:
    void add(std::uint32_t network, int length, std::string gateway) {
        int node = 0;
        for (int i = 0; i < length; ++i) {
            const int bit = network >> (31 - i) & 1;
            if (nodes_[node].child[bit] == 0) {
                nodes_[node].child[bit] = static_cast<int>(nodes_.size());
                nodes_.emplace_back();
            }
            node = nodes_[node].child[bit];
        }
        nodes_[node].gateway = std::move(gateway);
    }

    std::string find(std::uint32_t address) const {
        std::string best = "no route";
        int node = 0;
        for (int i = 0;; ++i) {
            if (!nodes_[node].gateway.empty()) best = nodes_[node].gateway;      // longer than any match before
            if (i == 32) break;
            node = nodes_[node].child[address >> (31 - i) & 1];
            if (node == 0) break;
        }
        return best;
    }

private:
    struct Node {
        std::array<int, 2> child{};
        std::string gateway;                                     // empty: no route ends here
    };
    std::vector<Node> nodes_{1};
};

int main() {
    RouteTable routes;
    routes.add(ip(10, 0, 0, 0), 8, "core");
    routes.add(ip(10, 20, 0, 0), 16, "branch");
    routes.add(ip(10, 20, 30, 0), 24, "lab");

    std::cout << routes.find(ip(10, 1, 2, 3)) << '\n';
    std::cout << routes.find(ip(10, 20, 1, 1)) << '\n';
    std::cout << routes.find(ip(10, 20, 30, 40)) << '\n';
    std::cout << routes.find(ip(192, 0, 2, 1)) << '\n';
    routes.add(0, 0, "internet");                                // the default route matches everything
    std::cout << routes.find(ip(192, 0, 2, 1)) << '\n';
}
// Output:
// core
// branch
// lab
// no route
// internet
```

One walk of at most 32 steps finds the answer, even though all three networks contain 10.20.30.40. A sorted vector would need one search for each possible prefix length. The same pattern works for URL routers (`/api` and `/api/users`), for telephone rates by area code, and for splitting text into the longest known tokens.

---

## Notes

- For autocompletion, users want the most popular words, not the first ones in the alphabet. Store the best few results in each node when you build the trie. A query is then a single walk without a search.
- To find many patterns in a text at once, add links that say where to continue after a mismatch. This is the Aho-Corasick algorithm.
- A hash table can also answer prefix queries if the length of the prefix is fixed: use the first `k` characters as the key.
- `std::set` and `std::map` offer the same prefix search as the sorted vector through `lower_bound()`. They are slower, but inserting a word doesn't move the others.
