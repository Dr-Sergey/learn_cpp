# Implement an ordered map as a red-black tree with bidirectional iterators

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/container/map>  

---

## Topic Overview

`std::map` and `std::set` are, in every major standard library, *red-black trees*: binary search trees that stay balanced by coloring each node red or black and enforcing four rules.

1. Every node is red or black.
2. The root is black.
3. A red node has no red child.
4. Every path from a node down to a null leaf passes through the same number of black nodes (the *black height*).

Rules 3 and 4 together bound the height. The longest path alternates red and black, and it is at most twice as long as the shortest all-black path, so the height is at most 2·log2(n + 1). Every search, insertion and deletion is therefore O(log n), whatever order the keys arrive in. Insertion keeps the rules by recoloring nodes and doing at most two *rotations*. A rotation is a local restructuring that changes the shape of the tree but not the order of its keys.

Iteration is an in-order walk. With a parent pointer in every node, the next node is either the leftmost node of the right subtree, or the first ancestor reached from a left child. That makes `++` and `--` amortized O(1) without any stack.

---

## Self-Assessment

### Q1: Implement insertion with rebalancing, lookup and bidirectional iterators

The map below supports `try_emplace`, `operator[]`, `find` and bidirectional iteration, and checks its own invariants. The test inserts 10,000 keys drawn directly from `std::mt19937` (whose output is specified, so the test is the same on every platform), compares the result element by element with `std::map`, and verifies the red-black rules:

```cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <utility>

template <class Key, class Value, class Compare = std::less<Key>>
class RbMap {
    enum class Color : unsigned char { red, black };

    struct Node {
        std::pair<const Key, Value> kv;
        Node* parent = nullptr;
        Node* left = nullptr;
        Node* right = nullptr;
        Color color = Color::red;                    // new nodes start red
        template <class K> explicit Node(K&& k) : kv(std::forward<K>(k), Value{}) {}
    };

public:
    class iterator {
    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = std::pair<const Key, Value>;
        using difference_type = std::ptrdiff_t;
        using pointer = value_type*;
        using reference = value_type&;

        iterator() = default;
        reference operator*() const { return node_->kv; }
        pointer operator->() const { return &node_->kv; }
        iterator& operator++() { node_ = successor(node_); return *this; }
        iterator& operator--() { node_ = node_ ? predecessor(node_) : rightmost(map_->root_); return *this; }
        iterator operator++(int) { auto old = *this; ++*this; return old; }
        iterator operator--(int) { auto old = *this; --*this; return old; }
        friend bool operator==(const iterator& a, const iterator& b) { return a.node_ == b.node_; }

    private:
        friend class RbMap;
        iterator(Node* n, const RbMap* m) : node_(n), map_(m) {}
        Node* node_ = nullptr;                       // nullptr means end()
        const RbMap* map_ = nullptr;                 // needed to step back from end()
    };

    RbMap() = default;
    RbMap(const RbMap&) = delete;                    // copying is left out to keep the code short
    RbMap& operator=(const RbMap&) = delete;
    ~RbMap() { destroy(root_); }

    std::size_t size() const noexcept { return size_; }
    iterator begin() const { return {root_ ? leftmost(root_) : nullptr, this}; }
    iterator end() const { return {nullptr, this}; }

    iterator find(const Key& k) const {
        Node* n = root_;
        while (n) {
            if (less_(k, n->kv.first)) n = n->left;
            else if (less_(n->kv.first, k)) n = n->right;
            else return {n, this};
        }
        return end();
    }

    template <class K>
    std::pair<iterator, bool> try_emplace(K&& k) {
        Node* parent = nullptr;
        Node** link = &root_;
        while (*link) {                              // ordinary binary-search-tree descent
            parent = *link;
            if (less_(k, parent->kv.first)) link = &parent->left;
            else if (less_(parent->kv.first, k)) link = &parent->right;
            else return {{parent, this}, false};     // already present
        }
        Node* z = new Node(std::forward<K>(k));
        z->parent = parent;
        *link = z;
        ++size_;
        fix_after_insert(z);
        return {{z, this}, true};
    }

    Value& operator[](const Key& k) { return try_emplace(k).first->second; }

    // Returns the black height, or -1 if a red-black or ordering invariant is violated.
    int check() const {
        if (root_ && root_->color != Color::black) return -1;
        return check(root_, nullptr, nullptr);
    }
    int height() const { return height(root_); }

private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;
    Compare less_{};

    static Node* leftmost(Node* n) { while (n->left) n = n->left; return n; }
    static Node* rightmost(Node* n) { while (n->right) n = n->right; return n; }
    static Node* successor(Node* n) {
        if (n->right) return leftmost(n->right);
        while (n->parent && n == n->parent->right) n = n->parent;
        return n->parent;                            // nullptr after the last node: end()
    }
    static Node* predecessor(Node* n) {
        if (n->left) return rightmost(n->left);
        while (n->parent && n == n->parent->left) n = n->parent;
        return n->parent;
    }

    // rotate_left: x's right child y moves up; x becomes y's left child, and y's former
    // left subtree becomes x's right subtree. In-order sequence and keys are unchanged.
    void rotate_left(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        if (y->left) y->left->parent = x;
        replace_child(x, y);
        y->left = x;
        x->parent = y;
    }
    void rotate_right(Node* x) {
        Node* y = x->left;
        x->left = y->right;
        if (y->right) y->right->parent = x;
        replace_child(x, y);
        y->right = x;
        x->parent = y;
    }
    void replace_child(Node* old_child, Node* new_child) {   // y takes x's place under x's parent
        new_child->parent = old_child->parent;
        if (!old_child->parent) root_ = new_child;
        else if (old_child == old_child->parent->left) old_child->parent->left = new_child;
        else old_child->parent->right = new_child;
    }

    static bool is_red(Node* n) { return n && n->color == Color::red; }

    void fix_after_insert(Node* z) {
        while (is_red(z->parent)) {                  // a red node with a red parent: repair
            Node* p = z->parent;
            Node* g = p->parent;                     // exists: a red node is never the root
            bool p_is_left = (p == g->left);
            Node* uncle = p_is_left ? g->right : g->left;
            if (is_red(uncle)) {                     // case 1: recolor and move the problem up
                p->color = Color::black;
                uncle->color = Color::black;
                g->color = Color::red;
                z = g;
                continue;
            }
            if (p_is_left && z == p->right) { rotate_left(p); z = p; p = z->parent; }    // case 2
            if (!p_is_left && z == p->left) { rotate_right(p); z = p; p = z->parent; }
            p->color = Color::black;                 // case 3: rotate the grandparent
            g->color = Color::red;
            if (p_is_left) rotate_right(g); else rotate_left(g);
        }
        root_->color = Color::black;
    }

    int check(Node* n, const Key* lo, const Key* hi) const {
        if (!n) return 1;                            // null leaves count as black
        if ((lo && !less_(*lo, n->kv.first)) || (hi && !less_(n->kv.first, *hi))) return -1;
        if (is_red(n) && (is_red(n->left) || is_red(n->right))) return -1;
        if ((n->left && n->left->parent != n) || (n->right && n->right->parent != n)) return -1;
        int l = check(n->left, lo, &n->kv.first);
        int r = check(n->right, &n->kv.first, hi);
        if (l < 0 || r < 0 || l != r) return -1;     // equal black count on every path
        return l + (n->color == Color::black ? 1 : 0);
    }
    static int height(Node* n) { return n ? 1 + std::max(height(n->left), height(n->right)) : 0; }
    static void destroy(Node* n) {
        while (n) {                                  // recurse left, loop right: bounded stack depth
            destroy(n->left);
            Node* right = n->right;
            delete n;
            n = right;
        }
    }
};

int main() {
    RbMap<int, std::string> tree;
    std::map<int, std::string> reference;
    std::mt19937 gen(7);                             // engine output is specified, so this is portable
    for (int i = 0; i < 10000; ++i) {
        int key = static_cast<int>(gen() % 100000);
        tree[key] += "x";
        reference[key] += "x";
    }

    bool same = tree.size() == reference.size() &&
                std::equal(tree.begin(), tree.end(), reference.begin(), reference.end(),
                           [](const auto& a, const auto& b) { return a.first == b.first && a.second == b.second; });
    std::printf("size %zu, matches std::map: %s\n", tree.size(), same ? "yes" : "no");
    std::printf("black height %d (invariants hold: %s)\n", tree.check(), tree.check() > 0 ? "yes" : "no");
    std::printf("height %d, bound 2*log2(n+1) = %.1f\n", tree.height(), 2 * std::log2(tree.size() + 1.0));

    auto last = std::prev(tree.end());
    std::printf("smallest key %d, largest key %d\n", tree.begin()->first, last->first);
    std::printf("find 12345: %s\n", tree.find(12345) == tree.end() ? "absent" : "present");
}
// Output:
// size 9517, matches std::map: yes
// black height 9 (invariants hold: yes)
// height 16, bound 2*log2(n+1) = 26.4
// smallest key 2, largest key 99985
// find 12345: absent
```

Both g++ with libstdc++ and Clang with the MSVC standard library produce this output, and the program runs clean under AddressSanitizer and UndefinedBehaviorSanitizer. The tree of 9,517 keys has height 16, comfortably inside the guaranteed bound of 26.4. A perfectly balanced tree would need 14 levels.

### Q2: Walk through the three insertion cases

A new node is inserted red, so it cannot change any path's black count (rule 4). The only rule it can break is rule 3, a red node under a red parent. `fix_after_insert` repairs that by looking at the *uncle*, the parent's sibling:

- **Case 1: the uncle is red.** Recolor the parent and uncle black and the grandparent red. Black counts below the grandparent are unchanged, but the grandparent may now be a red child of a red node, so the problem moves two levels up and the loop continues there. This is the only case that can repeat, and only O(log n) times.
- **Case 2: the uncle is black and the new node is an "inner" grandchild** (the right child of a left child, or the mirror). Rotate at the parent to turn it into an outer grandchild, which is case 3.
- **Case 3: the uncle is black and the node is an "outer" grandchild.** Color the parent black and the grandparent red, then rotate at the grandparent. The parent becomes the root of this subtree with a black color, so nothing above changes, and the loop ends.

So an insertion does at most two rotations and O(log n) recolorings. Finally, the root is painted black, which is always allowed: it adds one black node to every path at once.

Deletion is the harder half, with more cases: removing a black node shortens some paths, and the "double black" deficit has to be pushed up or resolved by rotations. It is a good exercise to add `erase` and keep `check()` passing after every operation.

### Q3: How do real implementations differ, and when is a tree the wrong choice?

Standard libraries refine this design in two ways:

- **A header node.** libstdc++ keeps a sentinel node inside the map object. Its parent is the root, and its left and right pointers are the leftmost and rightmost nodes, which makes `begin()` O(1). Since `end()` is a real node, `--end()` reaches the maximum without the extra map pointer that this implementation's iterator carries. In the same way, the color bit is often packed into the low bit of the parent pointer.
- **Allocator-aware nodes with node handles.** `extract` (C++17) unlinks a node without freeing it, so a key can be changed and the node reinserted with no allocation.

Red-black trees are a good *general* choice: O(log n) worst case, stable iterators and references (nodes never move), and cheap insertion and deletion anywhere. But each node is a separate allocation holding one key, and every step down the tree is a dependent pointer load that is likely to miss the cache. Depending on the workload, other structures beat them:

| Need | Better choice |
| --- | --- |
| mostly lookups, data built once | sorted `std::vector` with binary search, or `std::flat_map` (C++23) |
| many keys, ordered iteration, fewer cache misses | B-tree maps (`absl::btree_map`), which hold many keys per node |
| no ordering needed | hash maps (`std::unordered_map`, or open-addressing tables) |
| the same O(log n) bounds with a stricter balance | AVL trees: lookups slightly faster, updates slightly slower |

---

## Notes

- The four red-black rules bound the height by 2·log2(n + 1). Insertion needs at most two rotations, and recoloring may climb the tree.
- Parent pointers make `++` and `--` simple. A header (sentinel) node makes `begin()` O(1) and lets `--end()` work without extra state.
- Write an invariant checker first, and run it after every operation in tests. Balanced-tree bugs often keep lookups working while silently breaking balance.
- A backslash at the end of a `//` comment continues the comment onto the next line. While writing this map, an ASCII-art tree diagram ending in `\` silently commented out two statements of the rotation, and the program looped forever. Compile with `-Wall`, whose `-Wcomment` warning flags it.
- Clang and MSVC ignore the standard `[[no_unique_address]]` under the MSVC ABI. Use `[[msvc::no_unique_address]]` there, or the empty-base technique.
