# Implement std::tuple with empty-base optimization and structured bindings

**Category:** Build It Yourself  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/utility/tuple>  

---

## Topic Overview

`std::tuple<Ts...>` stores a heterogeneous list of values and lets you reach them by index at compile time. Implementing one exercises most of modern template technique: parameter packs, `std::index_sequence`, deducing a base class from a derived one, the *empty-base optimization* (EBO), and the protocol that makes a class usable with structured bindings.

The usual design gives each element its own base class, a *leaf*, tagged with the element's index so that two elements of the same type remain distinct:

```text
Tuple<int, std::string, Less>
 └─ TupleImpl<index_sequence<0, 1, 2>, int, std::string, Less>
     ├─ Leaf<0, int>          holds an int
     ├─ Leaf<1, std::string>  holds a std::string
     └─ Leaf<2, Less>         empty: *derives from* Less instead of holding one
```

Storing an empty element as a member would cost at least one byte plus padding, because every member object needs a distinct address. Deriving from it lets the compiler give the empty base zero size. That matters for function objects, allocators and policies stored next to data, which is exactly how `std::unique_ptr` stores its deleter and how containers store their comparators and allocators.

---

## Self-Assessment

### Q1: Implement the tuple: leaves, construction, get, comparison and structured bindings

```cpp
#include <cstddef>
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

// One element of the tuple. Empty, non-final element types become a base class,
// so that the empty-base optimization can store them in zero bytes.
template <std::size_t I, class T, bool = std::is_empty_v<T> && !std::is_final_v<T>>
struct Leaf {
    T value;
    Leaf() = default;
    template <class U> explicit Leaf(U&& u) : value(std::forward<U>(u)) {}
    T& ref() & noexcept { return value; }
    const T& ref() const& noexcept { return value; }
};

template <std::size_t I, class T>
struct Leaf<I, T, true> : private T {
    Leaf() = default;
    template <class U> explicit Leaf(U&& u) : T(std::forward<U>(u)) {}
    T& ref() & noexcept { return *this; }
    const T& ref() const& noexcept { return *this; }
};

template <class Indices, class... Ts>
struct TupleImpl;

template <std::size_t... Is, class... Ts>
struct TupleImpl<std::index_sequence<Is...>, Ts...> : Leaf<Is, Ts>... {
    TupleImpl() = default;
    template <class... Us>
    explicit TupleImpl(Us&&... us) : Leaf<Is, Ts>(std::forward<Us>(us))... {}
};

template <class... Ts>
class Tuple : public TupleImpl<std::index_sequence_for<Ts...>, Ts...> {
    using Base = TupleImpl<std::index_sequence_for<Ts...>, Ts...>;
public:
    Tuple() = default;
    template <class... Us>
        requires(sizeof...(Us) == sizeof...(Ts) && (std::is_constructible_v<Ts, Us&&> && ...))
    Tuple(Us&&... us) : Base(std::forward<Us>(us)...) {}
};

// get<I>: deduce the leaf for index I from the base classes.
template <std::size_t I, class T, bool B>
T& leaf_of(Leaf<I, T, B>& leaf) { return leaf.ref(); }
template <std::size_t I, class T, bool B>
const T& leaf_of(const Leaf<I, T, B>& leaf) { return leaf.ref(); }

template <std::size_t I, class... Ts>
decltype(auto) get(Tuple<Ts...>& t) { return leaf_of<I>(t); }
template <std::size_t I, class... Ts>
decltype(auto) get(const Tuple<Ts...>& t) { return leaf_of<I>(t); }
template <std::size_t I, class... Ts>
decltype(auto) get(Tuple<Ts...>&& t) { return std::move(leaf_of<I>(t)); }

// Structured bindings need tuple_size and tuple_element.
template <class... Ts>
struct std::tuple_size<Tuple<Ts...>> : std::integral_constant<std::size_t, sizeof...(Ts)> {};
template <std::size_t I, class... Ts>
struct std::tuple_element<I, Tuple<Ts...>> {
    using type = std::remove_cvref_t<decltype(get<I>(std::declval<Tuple<Ts...>&>()))>;
};

template <class... Ts>
bool operator==(const Tuple<Ts...>& a, const Tuple<Ts...>& b) {
    return [&]<std::size_t... Is>(std::index_sequence<Is...>) {
        return ((get<Is>(a) == get<Is>(b)) && ...);
    }(std::index_sequence_for<Ts...>{});
}

struct Less {                                  // an empty function object
    bool operator()(int a, int b) const { return a < b; }
};
struct Naive { int value; Less compare; };     // the same data without EBO

int main() {
    Tuple<int, std::string, double> t(1, "two", 3.0);
    get<0>(t) += 41;
    auto& [n, s, d] = t;                       // structured bindings refer into t
    s += "!";
    std::printf("%d %s %.1f\n", get<0>(t), get<1>(t).c_str(), get<2>(t));

    Tuple<int, std::string, double> copy = t;
    std::printf("copy == t: %d\n", copy == t);

    std::printf("sizeof(Tuple<int, Less>) = %zu, sizeof(Naive) = %zu\n", sizeof(Tuple<int, Less>), sizeof(Naive));
    std::printf("sizeof(Tuple<Less, int>) = %zu\n", sizeof(Tuple<Less, int>));
    Tuple<int, Less> with_comparator(5, Less{});
    std::printf("comparator works: %d\n", get<1>(with_comparator)(1, 2));
}
// Output:
// 42 two! 3.0
// copy == t: 1
// sizeof(Tuple<int, Less>) = 4, sizeof(Naive) = 8
// sizeof(Tuple<Less, int>) = 4
// comparator works: 1
```

The pieces, in the order the compiler uses them:

- **`index_sequence_for<Ts...>`** generates `0, 1, 2, ...`, and the pack expansion `Leaf<Is, Ts>...` pairs each index with its type in one base-class list.
- **`get<I>`** passes the tuple to `leaf_of<I>`, which takes a `Leaf<I, T, B>&`. Template argument deduction searches the base classes for the one `Leaf` with index `I` and deduces `T` from it. No recursion, no `std::conditional` chains.
- **The constructor constraint** `(std::is_constructible_v<Ts, Us&&> && ...)` stops the forwarding constructor from hijacking copies: `Tuple<int> b(a)` with a non-const `a` would otherwise prefer the template over the copy constructor.
- **Structured bindings** use `std::tuple_size`, `std::tuple_element` and a `get<I>` function. The leaf accessor is deliberately called `ref`, not `get`. Structured bindings first look for a *member* named `get`, and with an accessor of that name in every leaf, Clang rejected the binding with "member 'get' found in multiple base classes of different types".

### Q2: How much does the empty-base optimization save, and where does it fail?

Measured with Clang on Windows (MSVC ABI) and with g++ on Linux (Itanium ABI):

| Type | MSVC ABI | Itanium ABI |
| --- | --- | --- |
| `Naive` (`int` plus an empty member) | 8 | 8 |
| `Tuple<int, Less>` | 4 | 4 |
| `Tuple<Less, int>` | 4 | 4 |
| `Tuple<Hash, Equal, int>` (two different empty types) | 8 | 4 |
| `Tuple<int, Hash, Equal>` | 8 | 4 |
| `Tuple<Less, Less, int>` (the same empty type twice) | 8 | 4 |

With one empty element, both ABIs give it zero size. With *two* empty bases, the MSVC ABI no longer overlaps them and the tuple grows to 8 bytes. MSVC (and Clang in MSVC mode) offers `__declspec(empty_bases)` on the class to enable the optimization for multiple empty bases, at the cost of changing the class's layout. The Itanium ABI even fits two `Less` subobjects into 4 bytes. Two subobjects of the same type need different addresses, so it places one at offset 0 and one at offset 1, and both overlap the `int`.

EBO through inheritance has three limits:

- **`final` classes cannot be bases**, hence `!std::is_final_v<T>` in the leaf selection.
- **Inheriting from a user type exposes its members to name lookup** in the leaf. Private inheritance and a distinct accessor name (`ref`) keep surprises out.
- **Polymorphic types are never empty**, so they always use the member form.

C++20's `[[no_unique_address]]` attribute gets the same saving without inheritance (`[[no_unique_address]] T value;`). Under the MSVC ABI, however, MSVC and Clang ignore the standard attribute and require `[[msvc::no_unique_address]]`, so portable code still often uses the base-class technique.

### Q3: How do `make_tuple`, `tie` and `apply` fit on top of this?

The remaining standard tuple utilities are thin layers over the same parts:

```cpp
namespace mini {                 // call these qualified: mini::make_tuple(...)

// make_tuple: decay the arguments and store copies
template <class... Us>
Tuple<std::decay_t<Us>...> make_tuple(Us&&... us) {
    return Tuple<std::decay_t<Us>...>(std::forward<Us>(us)...);
}

// tie: a tuple of references, which makes "assign several variables at once" work
template <class... Us>
Tuple<Us&...> tie(Us&... us) {
    return Tuple<Us&...>(us...);
}

// apply: call f with the tuple's elements as arguments
template <class F, class... Ts>
decltype(auto) apply(F&& f, Tuple<Ts...>& t) {
    return [&]<std::size_t... Is>(std::index_sequence<Is...>) -> decltype(auto) {
        return std::forward<F>(f)(get<Is>(t)...);
    }(std::index_sequence_for<Ts...>{});
}

}  // namespace mini
```

The helpers live in their own namespace for a reason. Called unqualified with a `std::string` argument, a global `make_tuple` is ambiguous with `std::make_tuple`: argument-dependent lookup finds the standard one through the argument's namespace, and Clang reports "call to 'make_tuple' is ambiguous". Give such helpers their own namespace and call them qualified.

For `tie` the element types are references. A `Leaf<I, int&>` stores an `int&` member, so the class has no assignment operator of its own, and a production tuple must define assignment element by element to give `tie(a, b) = something` its meaning. `std::tuple` also provides converting constructors and assignments between different tuple types, allocator-aware construction, `operator<=>`, `tuple_cat`, and conditional `explicit` for every constructor. That is several thousand lines in a real standard library.

---

## Notes

- Give each element a base class tagged with its index. `get<I>` then becomes a single deduction of the base class, with no recursion.
- Empty, non-final element types become bases, so EBO stores them in zero bytes. The MSVC ABI applies it to only one empty base per class unless `__declspec(empty_bases)` is used.
- Constrain forwarding constructors, so they never beat the copy and move constructors.
- Structured bindings look for a member `get` first. Name element accessors something else.
- `std::tuple` is the right choice in real code. Its value here is that every technique above also appears in `std::variant`, `std::function` and allocator-aware containers.
