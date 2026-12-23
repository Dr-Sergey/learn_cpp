# Replace owning raw pointers with `std::unique_ptr` without a big-bang rewrite

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++14, C++23  
**Reference:** <https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rr-owner>  

---

## Topic Overview

In old code, `Shape*` can mean "this is yours, delete it", "look, but don't delete" or "the first of many". The type doesn't say which, so the answer is in a comment or in somebody's memory. `std::unique_ptr<Shape>` means the first one, and does the deleting itself.

Changing the type in one function breaks all its callers. A large codebase can't take that in one commit, and it doesn't have to, because the two kinds of pointer convert into each other wherever you like:

- **Old to new:** `std::unique_ptr<Shape>(raw)` takes ownership.
- **New to old:** `owner.release()` gives it up again.

So convert one class or function at a time, and put one of these two at the border to code that isn't converted yet.

Before you convert anything, find out what each pointer is:

| What the old code does with it | What it is | New type |
| --- | --- | --- |
| Calls `delete`, or says "the caller must delete it" | The owner | `std::unique_ptr<T>` |
| Calls `new T[n]` and `delete[]` | The owner of an array | `std::vector<T>`, or `std::unique_ptr<T[]>` |
| Calls `free` or a function such as `db_close` | The owner of something from C | `std::unique_ptr` with a deleter (Q3) |
| Counts the users, and the last one deletes | One of several owners | `std::shared_ptr<T>` |
| Only uses it: a parameter, or the result of a `find` | An observer | None: it stays `T*`, or becomes `T&` if it is never null |

Most raw pointers are in the last row. **They are fine, and they stay.** If you can't tell who owns an object, don't make everything a `std::shared_ptr`. Find out, because the old code either has an owner or has a bug.

---

## Self-Assessment

### Q1: In which order do you convert a class, its functions and their callers?

From the inside out. This is the old code:

```cpp
// scene.cpp, as found
#include <cstdio>
#include <string>
#include <vector>

class Shape {
public:
    static int alive;
    explicit Shape(std::string name) : m_name(std::move(name)) { ++alive; }
    virtual ~Shape() { --alive; }
    const std::string& name() const { return m_name; }
private:
    std::string m_name;
};
int Shape::alive = 0;

Shape* make_shape(const std::string& name) { return new Shape(name); }

class Scene {
public:
    ~Scene() { for (Shape* shape : m_shapes) delete shape; }
    void add(Shape* shape) { m_shapes.push_back(shape); }
    Shape* find(const std::string& name) const {
        for (Shape* shape : m_shapes) if (shape->name() == name) return shape;
        return nullptr;
    }
    Shape* take_last() {
        Shape* last = m_shapes.back();
        m_shapes.pop_back();
        return last;
    }
private:
    std::vector<Shape*> m_shapes;
};

int main() {
    {
        Scene scene;
        scene.add(make_shape("circle"));
        scene.add(make_shape("square"));
        std::printf("found %s, %d alive\n", scene.find("circle")->name().c_str(), Shape::alive);
        Shape* last = scene.take_last();
        std::printf("took %s\n", last->name().c_str());
        delete last;
    }
    std::printf("%d alive at the end\n", Shape::alive);
}
// Output:
// found circle, 2 alive
// took square
// 0 alive at the end
```

`clang-tidy` shows where ownership starts and ends. The check `cppcoreguidelines-owning-memory` reports the `return new Shape(name)` and both calls of `delete`:

```text
legacy.cpp:17:46: warning: returning a newly created resource of type 'Shape *' or 'gsl::owner<>' from a function whose return type is not 'gsl::owner<>'
legacy.cpp:21:46: warning: deleting a pointer through a type that is not marked 'gsl::owner<>'; consider using a smart pointer instead
legacy.cpp:44:9: warning: deleting a pointer through a type that is not marked 'gsl::owner<>'; consider using a smart pointer instead
```

**Commit 1: the private member.** Nobody outside `Scene` can see it, so no caller changes. The functions keep their signatures and convert at the border:

<!-- compile: fragment: the class alone, in place of the old one -->
```cpp
class Scene {
public:
    // no destructor any more
    void add(Shape* shape) { m_shapes.push_back(std::unique_ptr<Shape>(shape)); }
    Shape* find(const std::string& name) const {
        for (const auto& shape : m_shapes) if (shape->name() == name) return shape.get();
        return nullptr;
    }
    Shape* take_last() {
        std::unique_ptr<Shape> last = std::move(m_shapes.back());
        m_shapes.pop_back();
        return last.release();                          // still the caller's job to delete it
    }
private:
    std::vector<std::unique_ptr<Shape>> m_shapes;
};
```

The program prints the same as before. One thing has changed: `Scene copy = scene;` used to compile without a warning, although both destructors would then delete the same shapes. Now it is an error. If this commit doesn't compile because something copies the class, it has found a bug.

**Commit 2: the functions that take ownership.** Add an overload with the new type, and mark the old one `[[deprecated]]`. Callers can now move over one at a time.

**Commit 3: the functions that give ownership away.** They can't have two versions, because functions can't be overloaded on the return type alone. Change the type, and the compiler lists the callers: `no viable conversion from 'std::unique_ptr<Shape>' to 'Shape *'`. Convert a caller, or give it a `.release()` and come back later.

```cpp
// scene.cpp after three commits
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

class Shape {
public:
    static inline int alive = 0;
    explicit Shape(std::string name) : m_name(std::move(name)) { ++alive; }
    virtual ~Shape() { --alive; }
    const std::string& name() const { return m_name; }
private:
    std::string m_name;
};

std::unique_ptr<Shape> make_shape(const std::string& name) { return std::make_unique<Shape>(name); }

class Scene {
public:
    void add(std::unique_ptr<Shape> shape) { m_shapes.push_back(std::move(shape)); }

    [[deprecated("pass a std::unique_ptr")]]
    void add(Shape* shape) { add(std::unique_ptr<Shape>(shape)); }

    Shape* find(const std::string& name) const {        // an observer: its type doesn't change
        for (const auto& shape : m_shapes) if (shape->name() == name) return shape.get();
        return nullptr;
    }
    std::unique_ptr<Shape> take_last() {
        std::unique_ptr<Shape> last = std::move(m_shapes.back());
        m_shapes.pop_back();
        return last;
    }
private:
    std::vector<std::unique_ptr<Shape>> m_shapes;
};

// Not converted yet. The only change is release(), where it takes ownership.
void old_caller(Scene& scene) {
    Shape* shape = make_shape("triangle").release();
    scene.add(shape);                                   // warning: 'add' is deprecated
}

int main() {
    {
        Scene scene;
        scene.add(make_shape("circle"));
        old_caller(scene);
        std::printf("found %s, %d alive\n", scene.find("circle")->name().c_str(), Shape::alive);
        const std::unique_ptr<Shape> last = scene.take_last();
        std::printf("took %s\n", last->name().c_str());
    }
    std::printf("%d alive at the end\n", Shape::alive);
}
// Output:
// found circle, 2 alive
// took triangle
// 0 alive at the end
```

`old_caller` isn't converted, and works as before. You can count the work that's left: it is the number of `release()` calls plus the number of deprecation warnings. With a [warning baseline](Get_a_legacy_build_free_of_warnings_gradually_record_a_baseline_allow_no_new_ones.md), the second number can only go down. When it reaches zero, delete the old overload.

This works inside one codebase. If customers link against your library, a changed parameter or return type breaks their binaries. Then add functions with new names, and keep the old ones as wrappers. [The topic on `unique_ptr` parameters and the ABI](../34_ABI_and_Binary_Compatibility/Know_why_unique_ptr_parameters_are_not_free_and_how_trivial_abi_changes_that.md) shows what a call with such a parameter looks like at that level.

### Q2: Which bugs does the conversion itself introduce?

All of these were tried with Clang 19, clang-tidy 19 and GCC 11:

| Mistake | What goes wrong | What reports it |
| --- | --- | --- |
| `std::unique_ptr<Shape> shape(scene.find("circle"));` takes an observer for an owner | The shape is deleted twice | AddressSanitizer: `heap-use-after-free` |
| `shape.release();` in place of `delete shape;` | Nobody deletes it | clang-tidy: `bugprone-unused-return-value`. LeakSanitizer: `Direct leak` |
| `std::unique_ptr<int> buffer(new int[256]);` | `delete` instead of `delete[]` | clang-tidy: `bugprone-unique-ptr-array-mismatch`. AddressSanitizer: `alloc-dealloc-mismatch` |
| `std::unique_ptr<Shape>` holds a derived `Text`, and `Shape` has no virtual destructor | The wrong destructor runs. The old code was right, because it deleted a `Text*` | Clang: `-Wdelete-non-abstract-non-virtual-dtor`. AddressSanitizer: `new-delete-type-mismatch` |
| A `std::unique_ptr<Impl>` member where only `class Impl;` is visible | Doesn't compile: `invalid application of 'sizeof' to an incomplete type` | Every compiler |

The first one is easy to make, and neither the compilers nor `clang-tidy` report it. So run the tests with `-fsanitize=address` during the whole migration.

The last one is good news. The old `delete impl;` with an incomplete type compiles, with a warning, and doesn't run the destructor. C++26 makes it an error. Declare the destructor of the class in the header, and define it in the `.cpp` file, where `Impl` is complete. [The topic on the Pimpl idiom](../29_OOP_Design/Use_the_Pimpl_idiom_for_ABI_stability_and_compilation_firewall.md) shows the pattern.

One more bug gets past every tool, because nothing is leaked or deleted twice. `delete` ran where somebody wrote it. A `unique_ptr` deletes at the end of the scope, in reverse order of declaration:

```cpp
#include <iostream>
#include <memory>

struct Log {
    Log() { std::cout << "  open log\n"; }
    ~Log() { std::cout << "  close log\n"; }
};
struct Session {
    ~Session() { std::cout << "  write 'session ended' to the log\n"; }
};

void before() {
    Session* session = new Session;
    Log* log = new Log;
    delete session;                         // the old code chose this order
    delete log;
}

void converted() {
    auto session = std::make_unique<Session>();
    auto log = std::make_unique<Log>();
}                                           // destroyed in reverse: the log goes first

void fixed() {
    auto log = std::make_unique<Log>();     // what others depend on is created first
    auto session = std::make_unique<Session>();
}

int main() {
    std::cout << "before:\n";
    before();
    std::cout << "converted:\n";
    converted();
    std::cout << "fixed:\n";
    fixed();
}
// Output:
// before:
//   open log
//   write 'session ended' to the log
//   close log
// converted:
//   open log
//   close log
//   write 'session ended' to the log
// fixed:
//   open log
//   write 'session ended' to the log
//   close log
```

`Session` needs the log in its destructor, and nothing in its interface says so. The old code got the order right by hand. In the converted version, the log is already closed. So look at every `delete` that isn't the last statement of its scope. Either declare first what the others depend on, as `fixed` does, or keep the old moment with `session.reset();`.

### Q3: How do you convert pointers that come from a C library?

Give the `unique_ptr` a deleter that calls the library's own function. Then convert the calls at the border, where C describes ownership only in its manual:

```cpp
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

// ---- the C library: ownership is described only in its manual ----
extern "C" {
struct Db { int id; };
int db_open(const char* name, Db** out) {                 // on success, *out must be closed
    if (std::strlen(name) == 0) return 1;
    *out = new Db{7};
    std::puts("  db_open");
    return 0;
}
void db_close(Db* db) { std::puts("  db_close"); delete db; }
char* db_name(const Db*) {                                // the caller must free() it
    char* text = static_cast<char*>(std::malloc(8));
    if (text) std::memcpy(text, "ledger", 7);
    return text;
}
int db_attach(Db* db, int limit) {                        // takes ownership, but only if it returns 0
    if (limit <= 0) return 2;
    std::puts("  attached");
    db_close(db);
    return 0;
}
}

// ---- the boundary: one deleter per release function ----
struct DbClose { void operator()(Db* db) const { db_close(db); } };
struct Free    { void operator()(void* memory) const { std::free(memory); } };
using DbPtr = std::unique_ptr<Db, DbClose>;
using CString = std::unique_ptr<char, Free>;
static_assert(sizeof(DbPtr) == sizeof(Db*));              // an empty deleter costs nothing

DbPtr open_db(const char* name) {
    DbPtr db;
    if (db_open(name, std::out_ptr(db)) != 0) return nullptr;       // C++23
    return db;
}

int main() {
    std::puts("open, use, close:");
    {
        const DbPtr db = open_db("main");
        const CString name(db_name(db.get()));
        std::printf("  using %s\n", name.get());
    }
    std::puts("failed open:");
    std::printf("  %s\n", open_db("") ? "opened" : "nothing to close");

    for (int limit : {0, 10}) {
        std::printf("hand over, limit %d:\n", limit);
        DbPtr db = open_db("main");
        if (db_attach(db.get(), limit) == 0) (void)db.release();    // it's theirs now, and only now
    }
}
// Output:
// open, use, close:
//   db_open
//   using ledger
//   db_close
// failed open:
//   nothing to close
// hand over, limit 0:
//   db_open
//   db_close
// hand over, limit 10:
//   db_open
//   attached
//   db_close
```

- **One small struct per release function.** The struct is empty, so the pointer stays as small as a raw one. With a function pointer as the deleter, it would be [twice as large](../03_Memory_and_Ownership/Understand_how_deleter_types_affect_unique_ptr_size.md).
- **`std::out_ptr` (C++23) passes the `Db**`** and stores the result in `db` after the call. Before C++23, use a local `Db* raw = nullptr;`, pass `&raw`, and return `DbPtr(raw)`. [The topic on `std::out_ptr`](../03_Memory_and_Ownership/Use_stdout_ptr_and_stdinout_ptr_C++23_for_smart_pointer_interop_with_C_APIs.md) covers the details.
- **Memory from `malloc` goes back through `free`.** A plain `std::unique_ptr<char>` would call `delete` on it.
- **`db_attach` takes ownership only when it succeeds.** That is common in C, and easy to get wrong. `db_attach(db.release(), limit)` would leak the database on failure. Pass `db.get()`, and call `release()` after the function has said yes. The cast to `void` tells the reader, and clang-tidy, that ignoring the result is intended.

---

## Notes

- Decide first whether a pointer owns, shares or only observes. Only owners become a `unique_ptr`.
- Convert from the inside out: the private member, then the functions that take ownership, then those that give it away. Every step compiles and passes the tests.
- `std::unique_ptr<T>(raw)` and `release()` mark the border to old code. The number of `release()` calls shows how much is left.
- Run the tests with AddressSanitizer while you convert. No compiler warns when an observer is taken for an owner.
- A `unique_ptr` deletes at the end of the scope. Check every `delete` that ran earlier than that.
- For C libraries, write one empty deleter struct per release function, and call `release()` only after the library has accepted the object.
