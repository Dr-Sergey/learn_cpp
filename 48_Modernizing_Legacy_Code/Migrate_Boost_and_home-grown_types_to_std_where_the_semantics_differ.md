# Migrate Boost and home-grown types to `std` where the semantics differ

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++17, C++20  
**Reference:** <https://en.cppreference.com/w/cpp/filesystem/path/append>  

---

## Topic Overview

Many parts of the standard library were in Boost first, and most of them kept their names. So replacing `boost::` with `std::` looks like a job for search and replace. For the types in this table, it nearly is. What doesn't match is a compile error:

| Boost | Standard library | Since |
| --- | --- | --- |
| `shared_ptr`, `weak_ptr`, `make_shared` | Same names | C++11 |
| `scoped_ptr` | `std::unique_ptr` | C++11 |
| `function`, `bind` | `std::function`, a lambda | C++11 |
| `array`, `tuple`, `unordered_map`, `mutex` | Same names | C++11 |
| `noncopyable`, `BOOST_FOREACH`, `BOOST_STATIC_ASSERT` | `= delete`, range-based `for`, `static_assert` | C++11 |
| `optional`, `any`, `string_view` | Same names | C++17 |
| `format` | `std::format`, with another syntax | C++20 |
| `optional<T&>` | `std::optional<T&>` | C++26 |

Other types compile and then behave differently (Q1). And a home-grown `String` or `RefPtr` is the same problem with less documentation (Q2).

A good order of work:

1. Start with the types in the table above. They appear in most interfaces, so they bring the most.
2. Give each type from Q1 a commit of its own, with tests for the differences.
3. Leave alone what the standard library can't do as well. Boost.Asio and Boost.MultiIndex have no counterpart, and `std::regex` has fewer features than Boost.Regex.

The goal isn't a program without Boost. It is one set of types in the interfaces, so that nobody has to convert between two kinds of `shared_ptr`.

---

## Self-Assessment

### Q1: Which Boost types change their behavior without a compile error?

These results are from Boost 1.82 and Microsoft's standard library:

| Code | Boost | `std` |
| --- | --- | --- |
| `path("/srv/files") / "/etc/passwd"` | `/srv/files/etc/passwd` | `/etc/passwd` |
| `path("/data/").filename()` | `.` | Empty |
| `path(".bashrc").extension()` | `.bashrc` | Empty |
| A `thread` object is destroyed while the thread runs | The thread is detached and runs on | `std::thread` calls `std::terminate`. [`std::jthread` waits](Replace_platform_threads_volatile_flags_and_hand-rolled_double-checked_locking.md) |
| A `variant`, after an assignment that threw | Still has the old value | May have none: `valueless_by_exception()` is `true` |
| `lexical_cast<unsigned>("-1")`, replaced by `std::from_chars` | 4294967295 | An error |
| `lexical_cast<std::string>(0.1)` | `0.10000000000000001` | `std::to_string`: `0.100000`. `std::format`: `0.1` |
| `normal_distribution` with seed 42 | -0.638714, -0.836808 | 0.515433, -0.550234 |
| `regex("(?<=price: )\\d+")` | Finds the number | Throws `std::regex_error` |
| `catch (const boost::filesystem::filesystem_error&)` left behind | Catches the error | Compiles, and never matches |

The first row can be a security hole:

<!-- compile: needs third-party library header `boost/filesystem.hpp` -->
```cpp
#include <boost/filesystem.hpp>
#include <filesystem>
#include <iostream>
#include <string>

int main() {
    const std::string requested = "/etc/passwd";            // sent by a client
    std::cout << "boost: " << (boost::filesystem::path("/srv/files") / requested).generic_string() << "\n";
    std::cout << "std:   " << (std::filesystem::path("/srv/files") / requested).generic_string() << "\n";
}
// Output:
// boost: /srv/files/etc/passwd
// std:   /etc/passwd
```

With Boost, a client that asked for an absolute path got a file below `/srv/files`, or nothing. With `std`, it gets `/etc/passwd`. Neither library protects you from `..`, so the server needs a proper check in any case. But the migration removed the protection that was there by accident.

Boost lets you try this change before you leave Boost. Compile with `-DBOOST_FILESYSTEM_VERSION=4`, and `boost::filesystem` behaves like `std` in all three path rows. So first switch the version and run the tests, with a [golden master](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md) if there is nothing better. Switch the library in a second commit.

Boost.Thread has a similar switch, `BOOST_THREAD_VERSION`, but it must match the way the library was built. In a test with the prebuilt DLL and version 4, the destructor still detached the thread, because the program uses the DLL's copy of that function. With the static library, the switch worked.

The other rows need a search each:

- **Numbers from a seeded generator.** `std::mt19937` gives the same numbers everywhere. The standard doesn't specify the distributions, so even two standard libraries disagree: GCC's returns the two values above in the opposite order. If a test or a simulation has to be reproducible, keep the Boost distribution, or [write your own](../43_Numerics_and_Floating_Point/Get_reproducible_random_numbers_engines_are_portable_distributions_are_not.md).
- **`catch` blocks.** Search for `boost::` in every `catch`, not only in the file you are converting. The handler may be three calls further up.
- **Iteration order.** Neither `unordered_map` promises one, but they differ. A report that prints such a map comes out in another order, and a golden master notices.

### Q2: How do you replace a home-grown class whose habits nobody wrote down?

Old classes have habits that callers depend on. Take a string class with a `mid(start, count)` function that never fails. Whatever is outside the text is just cut off. `std::string::substr` looks like the replacement.

You don't have to guess whether it is. Keep the old class for a while, and run both on every small input:

```cpp
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

// The home-grown class (shortened). It never fails: mid() cuts off what is outside of the text.
class OldString {
public:
    OldString(const char* text) : m_text(text) {}
    OldString mid(int start, int count) const {
        OldString result("");
        for (int i = std::max(start, 0); i < start + count && i < static_cast<int>(m_text.size()); ++i)
            result.m_text += m_text[i];
        return result;
    }
    const char* c_str() const { return m_text.c_str(); }
private:
    std::string m_text;
};

// Two candidates for the replacement.
std::string with_substr(const std::string& text, int start, int count) {
    return text.substr(start, count);
}
std::string mid(const std::string& text, int start, int count) {
    const int size = static_cast<int>(text.size());
    const int first = std::clamp(start, 0, size);
    const int last = std::clamp(start + count, first, size);
    return text.substr(first, last - first);
}

// Runs the old and the new version on every small input, and reports where they differ.
template <class New>
void compare(const char* name, New replacement) {
    int cases = 0, differences = 0;
    std::string first;
    for (const char* text : {"", "a", "abcde"})
        for (int start = -3; start <= 7; ++start)
            for (int count = -3; count <= 7; ++count) {
                const std::string expected = OldString(text).mid(start, count).c_str();
                std::string actual;
                try { actual = '"' + replacement(text, start, count) + '"'; }
                catch (const std::out_of_range&) { actual = "an exception"; }
                ++cases;
                if (actual == '"' + expected + '"') continue;
                if (++differences == 1)
                    first = std::string("mid(\"") + text + "\", " + std::to_string(start) + ", " + std::to_string(count) +
                            "): old \"" + expected + "\", new " + actual;
            }
    std::printf("%s: %d of %d cases differ\n", name, differences, cases);
    if (differences) std::printf("  first: %s\n", first.c_str());
}

int main() {
    compare("substr", with_substr);
    compare("mid", mid);
}
// Output:
// substr: 282 of 363 cases differ
//   first: mid("", -3, -3): old "", new an exception
// mid: 0 of 363 cases differ
```

`substr` throws when the start is outside the text, and it takes a negative count for "the rest". A test with three hand-picked calls would probably have missed that. Trying all combinations of small numbers takes less than a second and finds every boundary.

So `mid` becomes a function of its own, and the test shows that it is a true replacement. If you know that no caller passes a negative count, the better answer is an `assert` and the simpler code. The point is to decide this, and not to find out later.

Look at the types, too. In the old class, `find` returned an `int`, and -1 for "not there". `std::string::find` returns an unsigned number, and this still compiles:

<!-- compile: fragment: the condition from an old caller -->
```cpp
if (text.find('x') >= 0) { /* always true */ }
```

GCC warns about it with `-Wextra`, Clang 19 only with `-Wtype-limits`. Turn the flag on before you change the type.

Then replace the class from the inside out:

1. Let the old class hold a `std::string`, and delete its own buffer code. No caller notices.
2. Add conversions from and to `std::string`.
3. Move the callers to `std::string` one file at a time. Functions such as `mid` go into a small header.
4. Delete the class when nobody includes it any more.

### Q3: How do the old and the new type live side by side?

If you build everything yourself, avoid the question. Put one name in front of both:

<!-- compile: fragment: a header of the project, needs Boost -->
```cpp
// smart_ptr.h
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace app {
using boost::make_shared;
using boost::shared_ptr;
}
```

First replace `boost::shared_ptr` with `app::shared_ptr` everywhere. Nothing changes, so the commit can be as large as it likes. Then change the four lines in this header to `std`. That is the real migration, and it is small enough to undo with one `git revert`.

At the border to a library that keeps the old type, you need a conversion. Don't take the raw pointer out of one and put it into the other, because both would delete the object. Let the new pointer hold the old one in its deleter:

```cpp
#include <iostream>
#include <memory>
#include <utility>

// ---- the old side: an intrusive pointer, as many codebases have one ----
class Document {
public:
    void add_ref() { ++m_references; }
    void release() { if (--m_references == 0) delete this; }
    int references() const { return m_references; }
private:
    ~Document() { std::cout << "document deleted\n"; }
    int m_references = 0;
};

template <class T>
class RefPtr {
public:
    explicit RefPtr(T* object = nullptr) : m_object(object) { if (m_object) m_object->add_ref(); }
    RefPtr(const RefPtr& other) : RefPtr(other.m_object) {}
    RefPtr& operator=(RefPtr other) { std::swap(m_object, other.m_object); return *this; }
    ~RefPtr() { if (m_object) m_object->release(); }
    T* get() const { return m_object; }
    void reset() { *this = RefPtr(); }
private:
    T* m_object;
};

// ---- the border: the deleter holds one reference of the old kind ----
template <class T>
std::shared_ptr<T> to_std(RefPtr<T> pointer) {
    T* const object = pointer.get();
    if (!object) return nullptr;
    return std::shared_ptr<T>(object, [pointer](T*) mutable { pointer.reset(); });
}

int main() {
    RefPtr<Document> old_side(new Document);
    std::shared_ptr<Document> new_side = to_std(old_side);
    std::cout << "both sides: " << new_side->references() << " references\n";

    std::weak_ptr<Document> weak = new_side;
    new_side.reset();
    std::cout << "old side only: " << old_side.get()->references() << " reference, the weak_ptr is "
              << (weak.expired() ? "expired" : "alive") << "\n";
    old_side.reset();
}
// Output:
// both sides: 2 references
// old side only: 1 reference, the weak_ptr is expired
// document deleted
```

The same function works for `boost::shared_ptr`, and in the other direction. (Whether the old pointer should become a `std::shared_ptr` at all is another question. [Intrusive counting has advantages](../03_Memory_and_Ownership/Know_when_to_use_intrusive_reference_counting_vs_stdshared_ptr.md) that some programs need.)

- **The object lives as long as either side needs it.** The deleter doesn't delete anything. It gives back one reference of the old kind.
- **The deleter calls `reset()` itself**, and doesn't leave that to its own destruction. A `std::weak_ptr` keeps the deleter alive, and with it the document.
- **A `std::weak_ptr` sees only the new side.** In the output, it is expired, although the document still exists. If you convert the pointer again for each call and somebody keeps a `weak_ptr`, it is empty right away. Convert once, and store the `std::shared_ptr`.
- **Classes that hand out pointers to themselves need more care.** With `boost::enable_shared_from_this` and an object from `std::make_shared`, `shared_from_this()` throws `boost::bad_weak_ptr`. Change the base class and every place that creates the object in the same commit.

---

## Notes

- Most Boost types that have a counterpart in `std` can be replaced one by one. What doesn't match is a compile error.
- Paths, threads, variants, text conversion, random distributions and `catch` blocks compile and behave differently. Give each a commit and a test.
- Set `BOOST_FILESYSTEM_VERSION=4` first. It brings the behavior of `std` while you still use Boost.
- Compare a home-grown type with its replacement on all small inputs. That shows its habits better than its documentation.
- Put a project-wide alias in front of a type before you replace it.
- Convert between two kinds of shared pointer with a deleter that holds the other one, and never through the raw pointer.
