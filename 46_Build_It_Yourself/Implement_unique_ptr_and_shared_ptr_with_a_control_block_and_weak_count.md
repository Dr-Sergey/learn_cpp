# Implement unique_ptr and shared_ptr with a control block and weak count

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/memory/shared_ptr>  

---

## Topic Overview

`unique_ptr` is almost nothing: a pointer plus a deleter, move-only, with the deleter stored so that an empty one takes no space. `shared_ptr` is where the interesting design lives. It points to two things:

```text
 SharedPtr<T>            control block (one per owned object)
 +---------+             +-------------------------------+
 | T* ptr  |-----+       | strong count  (shared owners) |
 | cb*     |---+ |       | weak count    (weak owners+1) |
 +---------+   | |       | deleter / or the T itself     |
               | |       +-------------------------------+
               | +-----> the managed T object
               +-------> control block
```

- The **strong count** is the number of `shared_ptr`s. When it reaches zero, the *object* is destroyed.
- The **weak count** is the number of `weak_ptr`s, plus one that all strong owners hold together. When it reaches zero, the *control block* is freed. A `weak_ptr` can therefore still ask "is the object alive?" after the object is gone.
- `make_shared` allocates the object *inside* the control block: one allocation instead of two, and better locality. The catch is that the memory is only freed when the last `weak_ptr` goes away, even though the object was destroyed earlier.
- Counts are atomic so that copies in different threads are safe. Increments can be relaxed, but the final decrement needs acquire-release ordering so that every thread's writes to the object happen before its destructor runs.

```cpp
#include <atomic>
#include <cstdio>
#include <memory>
#include <new>
#include <utility>

struct ControlBlock {
    std::atomic<long> strong{1};
    std::atomic<long> weak{1};                     // +1 held jointly by all strong owners
    virtual void destroy_object() noexcept = 0;
    virtual ~ControlBlock() = default;

    void add_strong() noexcept { strong.fetch_add(1, std::memory_order_relaxed); }
    void release_strong() noexcept {
        if (strong.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            destroy_object();
            release_weak();                        // drop the strong owners' joint +1
        }
    }
    void add_weak() noexcept { weak.fetch_add(1, std::memory_order_relaxed); }
    void release_weak() noexcept {
        if (weak.fetch_sub(1, std::memory_order_acq_rel) == 1) delete this;
    }
    bool try_add_strong() noexcept {               // for WeakPtr::lock
        long s = strong.load(std::memory_order_relaxed);
        while (s != 0)
            if (strong.compare_exchange_weak(s, s + 1, std::memory_order_acq_rel,
                                             std::memory_order_relaxed))
                return true;
        return false;
    }
};

template <class T>
struct PointerBlock final : ControlBlock {         // object allocated separately
    T* p;
    explicit PointerBlock(T* q) : p(q) {}
    void destroy_object() noexcept override { delete p; }
};

template <class T>
struct InplaceBlock final : ControlBlock {         // make_shared: object inside the block
    alignas(T) unsigned char storage[sizeof(T)];
    template <class... A> explicit InplaceBlock(A&&... a) { ::new (storage) T(std::forward<A>(a)...); }
    T* get() noexcept { return std::launder(reinterpret_cast<T*>(storage)); }
    void destroy_object() noexcept override { std::destroy_at(get()); }
};

template <class T> class WeakPtr;

template <class T>
class SharedPtr {
public:
    SharedPtr() = default;
    explicit SharedPtr(T* p) : ptr_(p) {
        try { cb_ = new PointerBlock<T>(p); } catch (...) { delete p; throw; }
    }
    SharedPtr(const SharedPtr& o) noexcept : ptr_(o.ptr_), cb_(o.cb_) { if (cb_) cb_->add_strong(); }
    SharedPtr(SharedPtr&& o) noexcept
        : ptr_(std::exchange(o.ptr_, nullptr)), cb_(std::exchange(o.cb_, nullptr)) {}
    SharedPtr& operator=(SharedPtr o) noexcept {
        std::swap(ptr_, o.ptr_); std::swap(cb_, o.cb_); return *this;
    }
    ~SharedPtr() { if (cb_) cb_->release_strong(); }

    T* get() const noexcept { return ptr_; }
    T* operator->() const noexcept { return ptr_; }
    T& operator*() const noexcept { return *ptr_; }
    long use_count() const noexcept { return cb_ ? cb_->strong.load() : 0; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    template <class U, class... A> friend SharedPtr<U> make_shared_like(A&&... a);
    friend class WeakPtr<T>;

private:
    SharedPtr(T* p, ControlBlock* cb) noexcept : ptr_(p), cb_(cb) {}   // adopts one strong ref
    T* ptr_ = nullptr;
    ControlBlock* cb_ = nullptr;
};

template <class T, class... A>
SharedPtr<T> make_shared_like(A&&... a) {
    auto* block = new InplaceBlock<T>(std::forward<A>(a)...);   // one allocation
    return SharedPtr<T>(block->get(), block);
}

template <class T>
class WeakPtr {
public:
    WeakPtr(const SharedPtr<T>& s) noexcept : ptr_(s.ptr_), cb_(s.cb_) { if (cb_) cb_->add_weak(); }
    WeakPtr(const WeakPtr& o) noexcept : ptr_(o.ptr_), cb_(o.cb_) { if (cb_) cb_->add_weak(); }
    WeakPtr& operator=(const WeakPtr&) = delete;     // kept minimal
    ~WeakPtr() { if (cb_) cb_->release_weak(); }

    bool expired() const noexcept { return !cb_ || cb_->strong.load() == 0; }
    SharedPtr<T> lock() const noexcept {
        if (cb_ && cb_->try_add_strong()) return SharedPtr<T>(ptr_, cb_);
        return {};
    }
private:
    T* ptr_;
    ControlBlock* cb_;
};

struct Session {
    int id;
    explicit Session(int i) : id(i) { std::printf("open session %d\n", id); }
    ~Session() { std::printf("close session %d\n", id); }
};

int main() {
    auto a = make_shared_like<Session>(7);
    WeakPtr<Session> observer(a);
    {
        SharedPtr<Session> b = a;
        std::printf("use_count %ld\n", a.use_count());
    }
    std::printf("use_count %ld, expired %d\n", a.use_count(), observer.expired());
    a = SharedPtr<Session>();                          // last owner gone: object destroyed
    std::printf("expired %d, lock gives %s\n", observer.expired(),
                observer.lock() ? "an object" : "null");
}   // observer destroyed here: control block freed
// Output:
// open session 7
// use_count 2
// use_count 1, expired 0
// close session 7
// expired 1, lock gives null
```

---

## Self-Assessment

### Q1: Write a `unique_ptr` whose empty deleter takes no space

A unique pointer only needs to store the pointer and the deleter. Default and stateless deleters (empty lambdas, function objects) should add nothing to the size, which `[[no_unique_address]]` gives you in C++20:

```cpp
#include <cstdio>
#include <utility>

template <class T>
struct DefaultDelete { void operator()(T* p) const noexcept { delete p; } };

template <class T, class D = DefaultDelete<T>>
class UniquePtr {
public:
    UniquePtr() = default;
    explicit UniquePtr(T* p, D d = D{}) noexcept : ptr_(p), del_(std::move(d)) {}
    UniquePtr(UniquePtr&& o) noexcept : ptr_(o.release()), del_(std::move(o.del_)) {}
    UniquePtr& operator=(UniquePtr&& o) noexcept {
        reset(o.release());
        del_ = std::move(o.del_);
        return *this;
    }
    UniquePtr(const UniquePtr&) = delete;              // move-only
    UniquePtr& operator=(const UniquePtr&) = delete;
    ~UniquePtr() { reset(); }

    T* get() const noexcept { return ptr_; }
    T* operator->() const noexcept { return ptr_; }
    T* release() noexcept { return std::exchange(ptr_, nullptr); }
    void reset(T* p = nullptr) noexcept {
        if (T* old = std::exchange(ptr_, p)) del_(old);   // set first: safe if del_ re-enters
    }

private:
    T* ptr_ = nullptr;
    [[no_unique_address]] D del_;
};

int main() {
    auto closer = [](std::FILE* f) noexcept { if (f) std::fclose(f); };
    std::printf("sizeof(UniquePtr<int>)         = %zu\n", sizeof(UniquePtr<int>));
    std::printf("sizeof(UniquePtr<FILE, lambda>) = %zu\n", sizeof(UniquePtr<std::FILE, decltype(closer)>));
    std::printf("sizeof(UniquePtr<int, fnptr>)  = %zu\n", sizeof(UniquePtr<int, void (*)(int*)>));
}
// Typical output (64-bit GCC or Clang on Linux):
// sizeof(UniquePtr<int>)         = 8
// sizeof(UniquePtr<FILE, lambda>) = 8
// sizeof(UniquePtr<int, fnptr>)  = 16
```

A function-pointer deleter has state (the pointer), so it doubles the size. That is a reason to prefer lambdas or function objects as custom deleters. On MSVC, `[[no_unique_address]]` is ignored (use `[[msvc::no_unique_address]]`), so there all three sizes are larger unless the deleter is applied with the empty-base optimization instead, which is what MSVC's own `std::unique_ptr` does.

### Q2: Why does `lock()` use a compare-exchange loop instead of `fetch_add`?

Because it must not resurrect a dead object. If `lock()` simply incremented the strong count, a race could go like this: thread A drops the last `shared_ptr`, the count goes 1 to 0, and A starts destroying the object. Thread B's `lock()` then increments 0 to 1 and returns a `shared_ptr` to an object being destroyed. The compare-exchange loop only increments when the current value is non-zero, so once the count hits zero, no `lock()` can succeed. This "increment if not zero" is the key operation that makes `weak_ptr` thread-safe.

### Q3: What does `enable_shared_from_this` need from this design?

An object sometimes needs a `shared_ptr` to *itself*, for example to hand to a callback that might outlive the current call. Writing `SharedPtr<T>(this)` would create a second control block, and the object would be deleted twice. Instead, `std::enable_shared_from_this<T>` stores a `weak_ptr<T>` inside the object. When a `shared_ptr` constructor sees that `T` derives from it, it initializes that weak pointer to share its own control block. `shared_from_this()` is then just `weak_this.lock()`, which returns a pointer that shares ownership correctly (and since C++17 throws `std::bad_weak_ptr` if the object is not owned by any `shared_ptr` yet). In this implementation, the hook would go in the `SharedPtr` constructors and `make_shared_like`, guarded by `if constexpr (std::is_base_of_v<EnableSharedFromThis<T>, T>)`.

---

## Notes

- The real `std::shared_ptr` also supports custom deleters and allocators (stored in the control block, which is why they do not change `sizeof(shared_ptr)`), arrays, and the *aliasing constructor*, which shares ownership of one object while pointing at another, such as a member.
- Copying a `shared_ptr` costs an atomic increment and destroying one an atomic decrement. Pass `const std::shared_ptr<T>&`, or just `T&`, when the callee does not need to share ownership.
- Reference cycles (A owns B, B owns A) never reach zero. Break them with a `weak_ptr` on one side.
- `std::atomic<std::shared_ptr<T>>` (C++20) makes the pointer object itself safe to read and write from several threads. Without it, only the counts are thread-safe, not assignments to the same `shared_ptr` variable.
