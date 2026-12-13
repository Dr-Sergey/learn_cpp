# Implement an intrusive doubly linked list

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://www.boost.org/doc/libs/release/doc/html/intrusive.html>  

---

## Topic Overview

`std::list<T>` allocates a node for every element and copies or moves the element into it. An *intrusive* list turns that around: the link pointers live *inside* the element, in a member or base class called a *hook*, and the list only connects objects that already exist. This changes what the list can do:

| | `std::list<T>` | Intrusive list |
| --- | --- | --- |
| Allocation per insertion | one node | none |
| Owns the elements | yes | no: the elements live wherever their owner put them |
| Remove a known element | O(1) with an iterator, O(n) by value | O(1) from the element itself |
| One object in several lists | no (copies) | yes, one hook per list |
| Element types | any | types with a hook |
| Risk | none special | dangling links if an element dies while linked, unless hooks unlink themselves |

Operating system kernels, schedulers, timer wheels, LRU caches and game engines use intrusive lists heavily. An object such as a task or a network connection moves between ready, waiting and timeout lists all the time, and allocating on every move would be both slow and a failure point. The Linux kernel's `list_head`, Boost.Intrusive and the free lists in many allocators are all intrusive.

---

## Self-Assessment

### Q1: Implement a hook-based list where one object can be in two lists

Each list kind has its own *tag* type, and an element derives from one `ListHook<Tag>` per list it can join. Converting between the hook and the element is then an ordinary `static_cast` from a base class to the derived class:

```cpp
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <new>

static std::size_t g_allocations = 0;             // counts every global operator new
void* operator new(std::size_t n) {
    ++g_allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

// The links live inside the element. A type derives from one hook per list it can join;
// the Tag keeps the hooks of different lists apart.
template <class Tag>
class ListHook {
public:
    ListHook() = default;
    ListHook(const ListHook&) noexcept {}          // a copy is not a member of any list
    ListHook& operator=(const ListHook&) noexcept { return *this; }
    ~ListHook() { unlink(); }                      // destroying an element removes it

    bool is_linked() const noexcept { return next_ != nullptr; }
    void unlink() noexcept {
        if (!is_linked()) return;
        prev_->next_ = next_;
        next_->prev_ = prev_;
        prev_ = next_ = nullptr;
    }

private:
    template <class, class> friend class IntrusiveList;
    ListHook* prev_ = nullptr;
    ListHook* next_ = nullptr;
};

template <class T, class Tag>
class IntrusiveList {
    using Hook = ListHook<Tag>;

public:
    class iterator {
    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = T*;
        using reference = T&;

        iterator() = default;
        T& operator*() const { return element(*h_); }
        T* operator->() const { return &element(*h_); }
        iterator& operator++() { h_ = h_->next_; return *this; }
        iterator& operator--() { h_ = h_->prev_; return *this; }
        iterator operator++(int) { auto old = *this; ++*this; return old; }
        iterator operator--(int) { auto old = *this; --*this; return old; }
        bool operator==(const iterator&) const = default;

    private:
        friend class IntrusiveList;
        explicit iterator(Hook* h) : h_(h) {}
        Hook* h_ = nullptr;
    };

    IntrusiveList() noexcept { head_.prev_ = head_.next_ = &head_; }   // circular, with a sentinel
    IntrusiveList(const IntrusiveList&) = delete;
    IntrusiveList& operator=(const IntrusiveList&) = delete;
    ~IntrusiveList() { clear(); }

    bool empty() const noexcept { return head_.next_ == &head_; }
    iterator begin() noexcept { return iterator(head_.next_); }
    iterator end() noexcept { return iterator(&head_); }

    void push_back(T& item) noexcept { link_before(head_, item); }
    void push_front(T& item) noexcept { link_before(*head_.next_, item); }
    static void erase(T& item) noexcept { hook(item).unlink(); }        // O(1): no search, no list needed
    void clear() noexcept { while (!empty()) head_.next_->unlink(); }

private:
    Hook head_;

    static Hook& hook(T& item) noexcept { return item; }                // T derives from Hook
    static T& element(Hook& h) noexcept { return static_cast<T&>(h); }

    static void link_before(Hook& pos, T& item) noexcept {
        Hook& h = hook(item);
        assert(!h.is_linked() && "an element can be in only one list per hook");
        h.prev_ = pos.prev_;
        h.next_ = &pos;
        pos.prev_->next_ = &h;
        pos.prev_ = &h;
    }
};

struct ReadyTag {};
struct TimerTag {};

struct Task : ListHook<ReadyTag>, ListHook<TimerTag> {   // can be in both lists at once
    const char* name;
    explicit Task(const char* n) : name(n) {}
};

template <class List>
void print(const char* label, List& list) {
    std::printf("%-8s", label);
    for (Task& t : list) std::printf(" %s", t.name);
    std::printf("\n");
}

int main() {
    std::size_t before = g_allocations;
    IntrusiveList<Task, ReadyTag> ready;
    IntrusiveList<Task, TimerTag> timers;
    Task a{"a"}, b{"b"}, c{"c"};

    ready.push_back(a);
    ready.push_back(b);
    ready.push_back(c);
    timers.push_back(c);
    timers.push_back(b);
    print("ready:", ready);
    print("timers:", timers);

    IntrusiveList<Task, ReadyTag>::erase(b);       // leaves b in the timer list
    print("ready:", ready);
    print("timers:", timers);

    {
        Task d{"d"};
        ready.push_front(d);
        timers.push_front(d);
        print("ready:", ready);
        print("timers:", timers);
    }                                              // d's hooks unlink it from both lists
    print("ready:", ready);
    print("timers:", timers);
    std::printf("allocations: %zu\n", g_allocations - before);
}
// Output:
// ready:   a b c
// timers:  c b
// ready:   a c
// timers:  c b
// ready:   d a c
// timers:  d c b
// ready:   a c
// timers:  c b
// allocations: 0
```

The same objects appear in two lists in different orders, removal from one list leaves the other untouched, and the whole program allocates nothing. The output is the same with g++ and with Clang, and the program runs clean under AddressSanitizer and UndefinedBehaviorSanitizer.

### Q2: Why a sentinel, and why do the hooks unlink themselves?

**The sentinel.** The list keeps a `head_` hook that is not part of any element. An empty list is `head_` pointing to itself in both directions, and `end()` is the sentinel. With a circular list and a sentinel, every real element always has a non-null `prev_` and `next_`. Insertion and removal then need no special cases for the first, last or only element: `unlink` is four pointer assignments and never needs to know which list the element is in. That is why `erase` can be a static function taking only the element.

**Auto-unlink.** The list does not own its elements, so an element can be destroyed while it is still linked. Without precautions, the neighbors would keep pointers to a dead object, a dangling pointer that crashes much later, somewhere else. The hook's destructor therefore unlinks the element, as `d`'s end of scope shows. Two more rules follow from the same idea:

- **Copying an element must not copy its links.** The copy is a new object that belongs to no list, so the hook's copy constructor and copy assignment deliberately do nothing. A defaulted copy would duplicate the pointers and corrupt both lists.
- **Linking an already-linked hook is a bug.** It would detach the element from its first list in an inconsistent way, which is why `link_before` asserts on it.

Auto-unlinking costs a branch in every destructor and makes `size()` impossible to keep in O(1), since elements leave the list without telling it. Boost.Intrusive offers both modes: safe-mode and auto-unlink hooks, or plain hooks with an O(1) `size()`.

### Q3: What are the trade-offs, and when is an intrusive container the right choice?

Use an intrusive list when:

- **objects already have an owner and a stable address** (they live in a pool, an arena, or a `std::vector` that never reallocates, or are owned by `unique_ptr`), and lists only *track* them,
- **an object belongs to several collections at once**, and moving it between them must not allocate or fail,
- **you need O(1) removal by object** without storing an iterator in the object,
- **allocation is not allowed**, as in kernels, interrupt handlers, real-time code, or allocator internals.

Prefer `std::list`, or better `std::vector`, when the container should own its elements, when element addresses may change (an intrusive element must not move while linked, since its neighbors point to it), or when the code must work with arbitrary types.

Two variations are common. *Member hooks* store the hook as a data member instead of a base class, and recover the element from the hook's address with the member's offset. That only works for standard-layout types, through `offsetof` and pointer arithmetic, and must be written carefully to stay valid C++. *Singly linked* intrusive lists (`next` only) are used for free lists and lock-free stacks, where removing an arbitrary element is not needed.

---

## Notes

- An intrusive list links existing objects through hooks inside them: no allocation, O(1) removal, and one object can be in many lists.
- A circular list with a sentinel removes every special case from insertion and removal.
- The list does not own its elements, so hooks must unlink themselves on destruction, and copies must start unlinked.
- Elements must not move while linked. Keep them in stable storage.
- Boost.Intrusive provides production-quality intrusive lists, sets, hash tables and trees with both base and member hooks.
