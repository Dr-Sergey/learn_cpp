# Use views::cache_latest and views::as_input (C++26)

**Category:** Ranges Cpp20  
**Standard:** C++26 (P3138, P3137)  
**Reference:** <https://en.cppreference.com/w/cpp/ranges/as_input_view>  

---

## Topic Overview

Range adaptors are lazy: `views::transform(f)` calls `f` every time an element is *dereferenced*, not once per element. Usually that is what you want. But some adaptors dereference the same position more than once, and then an expensive transform runs repeatedly. The classic case is `transform` followed by `filter`:

```cpp
auto r = items | std::views::transform(expensive) | std::views::filter(pred);
for (auto&& x : r) use(x);
```

`filter` dereferences each element once to test `pred`. Then the loop body dereferences the elements that passed *again*, and `expensive` runs a second time for each of them. C++26 adds two small adaptors that give you control over this kind of overhead:

| Adaptor | What it does | Cost |
| --- | --- | --- |
| `views::cache_latest` | Caches the result of dereferencing the current position, so repeated dereferences reuse it | The result range is input-only (single pass) |
| `views::as_input` | Presents any range as an input-only, non-common range | Downstream adaptors can drop the bookkeeping they keep for multi-pass iteration |

Both deliberately *weaken* the range to an input range. That is the price of caching (a forward iterator copy would need its own cache), and the point of `as_input`.

---

## Self-Assessment

### Q1: Count how often a transform runs, with and without `cache_latest`

A counting transform makes the duplicate calls visible. Six elements pass through `transform`, three of them pass `filter`:

<!-- compile: needs C++26 views::cache_latest (libstdc++ 15) -->
```cpp
#include <iostream>
#include <ranges>
#include <vector>

int calls = 0;
int expensive(int x) { ++calls; return x * x; }

int main() {
    std::vector<int> v{1, 2, 3, 4, 5, 6};
    auto is_even = [](int sq) { return sq % 2 == 0; };

    calls = 0;
    for (int sq : v | std::views::transform(expensive) | std::views::filter(is_even))
        std::cout << sq << ' ';
    std::cout << "| transform ran " << calls << " times\n";

    calls = 0;
    for (int sq : v | std::views::transform(expensive)
                    | std::views::cache_latest
                    | std::views::filter(is_even))
        std::cout << sq << ' ';
    std::cout << "| transform ran " << calls << " times\n";
}
// Output:
// 4 16 36 | transform ran 9 times
// 4 16 36 | transform ran 6 times
```

Without the cache: six calls while `filter` tests every element, plus three more when the loop reads the three accepted elements. With `cache_latest` between them, each element is computed exactly once. Put it directly after the expensive adaptor, before the adaptor that dereferences more than once.

### Q2: Why does `views::as_input` exist, if making a range *weaker* never adds features?

Some adaptors pay a real cost to support forward iteration. `views::join`, for example, must keep enough state to let you copy an iterator and walk the same inner range twice. When the consumer only ever makes one pass, that state is wasted work. `as_input` tells the downstream adaptors "this will be consumed once", so they can use their simpler single-pass implementations:

<!-- compile: needs C++26 views::as_input (libstdc++ 15) -->
```cpp
#include <iostream>
#include <ranges>
#include <vector>

int main() {
    std::vector<std::vector<int>> matrix{{1, 2, 3}, {4, 5}, {6, 7, 8, 9}};

    auto flat = matrix | std::views::as_input | std::views::join;   // single-pass join
    static_assert(!std::ranges::forward_range<decltype(flat)>);

    for (int n : flat) std::cout << n << ' ';
    std::cout << '\n';
}
// Output:
// 1 2 3 4 5 6 7 8 9
```

The output is identical to plain `views::join`. The difference is that the iterators are simpler and the range no longer pretends to support operations, like iterating twice, that this code never uses.

### Q3: When should you *not* use these adaptors?

- When the downstream code needs a forward or stronger range: `std::ranges::sort`, `views::reverse`, `views::slide`, algorithms that make two passes, or storing iterators. Both adaptors produce input ranges, so these will not compile, which is at least a loud failure.
- When the transform is cheap. Re-computing `x * x` is faster than storing and checking a cache. Use `cache_latest` for genuinely expensive work: parsing, allocation, I/O, or heavy math.
- When the transform has side effects you rely on happening exactly once. A cache helps here, but a function with side effects in a lazy pipeline is fragile regardless. A plain loop is clearer.

Before C++26, the workaround for Q1 was to materialize the transformed values with `std::ranges::to<std::vector>()` first, which allocates, or to restructure the loop so the filter test happens inside the body.

---

## Notes

- `views::as_input` was called `views::to_input` in earlier drafts of P3137. The name changed before C++26 was finalized.
- `cache_latest_view` stores the cached value in the view object, not in the iterator, which is why the view is input-only and not copyable while being iterated.
- Feature-test macros: `__cpp_lib_ranges_cache_latest` (202411L) and `__cpp_lib_ranges_as_input` (202502L).
- C++26 also adds `views::concat` and `views::indices(n)`, which is shorthand for `views::iota(decltype(n){}, n)`.
