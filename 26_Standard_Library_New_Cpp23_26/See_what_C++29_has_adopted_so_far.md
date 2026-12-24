# See what C++29 has adopted so far

**Category:** Standard Library New Cpp23 26  
**Standard:** Not in the standard (C++29 working draft)  
**Reference:** <https://en.cppreference.com/w/cpp/29>  

---

## Topic Overview

Work on C++29 started in June 2026. At each meeting, the committee votes finished proposals into the working draft. This page lists the ones you are most likely to use, as of December 2026, and shows how to get the same effect today.

"Adopted" does not mean "final". Until the standard is published, the committee can change a feature or take it out again. Trivial relocation, for example, was voted into C++26 in February 2025 and removed in November 2025. So learn these features, but don't plan a product around them yet.

### Language

GCC 17 and Clang 24 are both still in development.

| Feature | What it does | Support |
| --- | --- | --- |
| Labels for `break` and `continue` (P3568) | `break rows;` leaves the loop or `switch` labeled `rows`, even from an inner loop | GCC 17, Clang 24 in part |
| Designated initializers for base classes (P2287) | `Circle{.name = "c1", .radius = 2.0}` can set `name`, a member of the base class | GCC 17 |
| Defaulted postfix `++` and `--` (P3668) | `T operator++(int) = default;` is written for you in terms of the prefix operator | Clang 24 |
| Octal literals with a prefix (P0085) | `0o755` | GCC 17 |
| `pre` and `post` on virtual functions (P3097) | Lifts a C++26 limit. See [Use C++26 contracts](../11_Error_Handling/Use_C++26_contracts_pre_post_and_contract_assert.md) | None |
| `#embed` with an offset (P3540) | Skips bytes at the start of the file | GCC 17 |

The old octal form with a leading zero still works, but it is now deprecated, except for a plain `0`. That form is easy to misread: `042` is 34, not 42.

### Library

| Feature | What it does |
| --- | --- |
| `map.lookup(key)` (P3091) | Finds an element without inserting one. Returns `std::optional<T&>`. Also in `unordered_map` and `flat_map` |
| `std::ranges::any_view<T>` (P3411) | Holds any view over elements of type `T`, whatever the view's real type is |
| `std::views::slice(first, last)` (P3216) | The elements from index `first` up to, but not including, `last` |
| `view_interface::at(i)` (P3052) | Gives views a bounds-checked `at()`, like the one in `std::vector` |
| `std::thread::name_hint`, `std::thread::stack_size_hint` (P2019) | Set the name and the stack size when a thread starts |
| `std::bit_reverse`, `bit_repeat`, `bit_compress`, `bit_expand` (P3104) | Rearrange the bits of an integer |
| `std::clmul` (P3642) | Carry-less multiplication, the core of fast CRC and AES-GCM code |
| `std::pointer_tag_pair` (P3125) | Stores a small tag in the unused bits of a pointer |
| Formatter for `std::error_code` (P3395) | `std::format("{}", ec)` |

Library support has barely begun. GCC 17 has the bit functions. libc++ 24 has `view_interface::at()` and part of `std::clmul`.

### Trying them out

Use `-std=c++29` with GCC 17 or `-std=c++2d` with Clang. Test for the feature, not for the compiler version, because support arrives one feature at a time:

```cpp
#if defined(__cpp_break_label) && __cpp_break_label >= 202611L
// `break rows;` is available
#endif
```

---

## Self-Assessment

### Q1: Leave two nested loops at once

A plain `break` ends only the innermost loop. This is a common source of bugs in search code. Until labels arrive, the cleanest fix is to move the loops into a function and `return`:

```cpp
#include <array>
#include <iostream>
#include <optional>
#include <utility>

using Grid = std::array<std::array<int, 3>, 2>;

// `return` leaves both loops at once, and also works in a constant expression.
constexpr std::optional<std::pair<int, int>> find_cell(const Grid& grid, int wanted) {
    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 3; ++col)
            if (grid[row][col] == wanted) return std::pair{row, col};
    return std::nullopt;
}

int main() {
    constexpr Grid grid{{{4, 8, 15}, {16, 23, 42}}};
    static_assert(find_cell(grid, 23) == std::pair{1, 1});

    // A plain `break` ends only the inner loop. The outer one goes on with the next row.
    int visited = 0;
    for (const auto& row : grid)
        for (int value : row) {
            if (value == 8) break;
            ++visited;
        }
    std::cout << "visited " << visited << " cells\n";
}
// Output:
// visited 4 cells
```

The second half shows the trap: `break` stopped the first row at the 8, and then the loops went on with the second row. In C++29 a label makes the intent explicit:

<!-- compile: needs C++29 labels for `break` (GCC 17, in development) -->
```cpp
int visited = 0;

rows:
for (const auto& row : grid)
    for (int value : row) {
        if (value == 8) break rows;       // leaves both loops: visited is 1
        ++visited;
    }
```

`continue rows;` would go on with the next row instead. Three rules are worth knowing:

- The label must belong to a loop or `switch` that encloses the `break`. You can't use it to jump anywhere else, as you can with `goto`.
- It works on `switch` as well. That solves a second old problem: leaving a loop from inside a `switch`.
- One function can use the same label name several times. This lets a macro contain a labeled loop.

### Q2: Look up a key without inserting it

`operator[]` inserts a default value when the key is missing, and it doesn't work on a `const` map. `at()` throws, and `find()` returns an iterator that you have to compare and unpack. A small helper fills the gap today:

```cpp
#include <iostream>
#include <map>
#include <string>
#include <type_traits>

// Stand-in for the C++29 member function. It returns a pointer,
// because std::optional<T&> needs C++26.
template <class Map>
auto lookup(Map& map, const typename Map::key_type& key) -> decltype(&map.find(key)->second) {
    auto it = map.find(key);
    return it == map.end() ? nullptr : &it->second;
}

int main() {
    std::map<std::string, int> stock{{"apple", 3}, {"pear", 5}};

    std::cout << stock["plum"] << ", size " << stock.size() << '\n';   // operator[] inserted "plum"

    if (int* pears = lookup(stock, "pear")) *pears -= 1;               // changes the value in the map
    const int* kiwis = lookup(stock, "kiwi");                          // absent: nothing is inserted
    std::cout << stock.at("pear") << ' ' << (kiwis ? *kiwis : -1)
              << ", size " << stock.size() << '\n';

    const auto& read_only = stock;                                     // operator[] can't do this
    static_assert(std::is_same_v<decltype(lookup(read_only, "pear")), const int*>);
}
// Output:
// 0, size 3
// 4 -1, size 3
```

In C++29 this is a member function, and the result has all the operations of `std::optional`:

<!-- compile: needs C++29 std::map::lookup -->
```cpp
int plums = stock.lookup("plum").value_or(0);              // no insertion
if (auto pears = stock.lookup("pear")) *pears -= 1;        // changes the value in the map
```

Either way, the result refers to an element of the map. Don't keep it after the element is erased. For `flat_map`, any insertion can invalidate it too.

### Q3: Return a view without exposing its type

A function that returns `widgets_ | std::views::filter(...)` has a return type nobody wants to write in a header. With `auto`, the body must be visible to every caller. In C++23 a generator hides the implementation:

```cpp
#include <generator>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

struct Widget {
    std::string name;
    bool visible;
};

class Panel {
public:
    void add(Widget w) { widgets_.push_back(std::move(w)); }

    std::generator<const Widget&> visible() const;     // the header shows no container and no filter

private:
    std::vector<Widget> widgets_;
};

// This part can live in panel.cpp.
std::generator<const Widget&> Panel::visible() const {
    for (const Widget& w : widgets_)
        if (w.visible) co_yield w;
}

int main() {
    Panel panel;
    panel.add({"menu", true});
    panel.add({"debug", false});
    panel.add({"canvas", true});

    for (const Widget& w : panel.visible()) std::cout << w.name << '\n';
}
// Output:
// menu
// canvas
```

In C++29, `any_view` does this for a view you already have:

<!-- compile: needs C++29 std::ranges::any_view -->
```cpp
std::ranges::any_view<const Widget> Panel::visible() const {
    return widgets_ | std::views::filter(&Widget::visible);
}
```

By default an `any_view` can only be read once from front to back, and it can be moved but not copied. A second template argument asks for more, such as random access or a known size. The price is about three indirect calls per element, so use it in interfaces and not in inner loops. In both versions the result refers to the panel's data, so the panel must outlive it.

`views::slice` is a smaller addition. It is defined in terms of `drop` and `take`, so you can already write it by hand:

```cpp
#include <iostream>
#include <ranges>
#include <vector>

int main() {
    const std::vector v{1, 2, 3, 4, 5};
    auto print = [](auto&& range) {
        for (int x : range) std::cout << x << ' ';
        std::cout << '\n';
    };
    print(v | std::views::drop(1) | std::views::take(3 - 1));     // C++29: views::slice(1, 3)
    print(v | std::views::drop(3) | std::views::take(10 - 3));    // C++29: views::slice(3, 10)
}
// Output:
// 2 3
// 4 5
```

As the second line shows, an index past the end is not an error. The range just stops there.

---

## Notes

- `std::optional<T&>`, the result type of `lookup()`, is a C++26 feature. See [Use `std::optional<T&>`](Use_stdoptionalT_C++26_for_optional_references.md).
- Labeled `break` and `continue` also exist in C2y, the next C standard, with the same syntax. A `goto` can do the same job in today's code, but a constant expression can't execute one.
- For now, avoid leading zeros in new code. For file permissions, `std::filesystem::perms` has a named constant for each bit.
- The C++29 draft also gains two annexes that list the core language's cases of undefined behavior and of "ill-formed, no diagnostic required" (P3596). They collect existing rules and change none.
- To follow the work, read the trip reports that committee members publish after each meeting, and the C++29 tables on the status pages of GCC, Clang and libc++.
