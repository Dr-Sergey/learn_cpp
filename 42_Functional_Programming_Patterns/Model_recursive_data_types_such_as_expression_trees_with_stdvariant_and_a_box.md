# Model recursive data types such as expression trees with std::variant and a box

**Category:** Functional Programming Patterns  
**Standard:** C++17, C++26 (`std::variant` C++17; `std::indirect` C++26)  
**Reference:** <https://en.cppreference.com/w/cpp/utility/variant>  

---

## Topic Overview

In functional languages, an expression tree is a one-line *recursive sum type*:

```text
data Expr = Num Double | Var String | Add Expr Expr | Mul Expr Expr      -- Haskell
```

C++17's `std::variant` is a sum type, but it cannot contain itself directly: `Add` holds two `Expr`s, `Expr` holds an `Add`, and a type cannot be its own member. The usual object-oriented answer is a class hierarchy with `std::unique_ptr<Node>` children. The functional answer keeps the variant and puts the recursive alternatives behind a **box**: a small wrapper that stores its value on the heap but behaves like a value (copying it copies the contents, comparing compares the contents).

| | Class hierarchy (`virtual eval()`) | `std::variant` + box |
| --- | --- | --- |
| Add a new **operation** (print, simplify, differentiate) | Edit every class | Write one new function |
| Add a new **case** (`Neg`, `Pow`) | Write one new class | Edit every function (the compiler finds them all) |
| Copying a tree | Needs a virtual `clone()` | Ordinary copy |
| Exhaustiveness checking | None | A missing case in `std::visit` is a compile error |

This is the classic *expression problem*: hierarchies make new cases cheap, sum types make new operations cheap. Trees that are mostly analysed and transformed (compilers, query planners, configuration ASTs, symbolic math) usually favour the sum type.

C++26 adds a standard box, `std::indirect<T>` (with `std::polymorphic<T>` for the hierarchy case). Until your library has it, a box is about ten lines of code.

---

## Self-Assessment

### Q1: Build an expression tree with a box, and write operations over it

```cpp
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <variant>

// Box<T>: a heap-allocated T with VALUE semantics (copies deep-copy).
// It breaks the recursion: a variant cannot contain itself directly.
template <typename T>
class Box {
    std::unique_ptr<T> p_;
public:
    Box(T value) : p_(std::make_unique<T>(std::move(value))) {}
    Box(const Box& other) : p_(std::make_unique<T>(*other.p_)) {}
    Box& operator=(const Box& other) { *p_ = *other.p_; return *this; }
    Box(Box&&) noexcept = default;
    Box& operator=(Box&&) noexcept = default;
    const T& operator*() const { return *p_; }
    const T* operator->() const { return p_.get(); }
};

// The data type: an expression is a number, a variable, a sum or a product
struct Num { double value; };
struct Var { std::string name; };
struct Add;
struct Mul;
using Expr = std::variant<Num, Var, Box<Add>, Box<Mul>>;
struct Add { Expr lhs, rhs; };
struct Mul { Expr lhs, rhs; };

template <typename... Fs> struct overloaded : Fs... { using Fs::operator()...; };

// Each operation is a function over all cases; std::visit checks that every
// alternative is handled (a missing case is a compile error, not a runtime one).
std::string show(const Expr& e) {
    return std::visit(overloaded{
        [](const Num& n) { char b[32]; std::snprintf(b, sizeof b, "%g", n.value); return std::string(b); },
        [](const Var& v) { return v.name; },
        [](const Box<Add>& a) { return "(" + show(a->lhs) + " + " + show(a->rhs) + ")"; },
        [](const Box<Mul>& m) { return show(m->lhs) + " * " + show(m->rhs); },
    }, e);
}

double eval(const Expr& e, double x) {
    return std::visit(overloaded{
        [](const Num& n) { return n.value; },
        [x](const Var&) { return x; },
        [x](const Box<Add>& a) { return eval(a->lhs, x) + eval(a->rhs, x); },
        [x](const Box<Mul>& m) { return eval(m->lhs, x) * eval(m->rhs, x); },
    }, e);
}

// A transformation returns a NEW tree; the input is never modified.
// Rules: 0 + e = e, e + 0 = e, 1 * e = e, e * 1 = e, 0 * e = 0, constant folding.
Expr simplify(const Expr& e) {
    auto num = [](const Expr& x) { return std::get_if<Num>(&x); };
    return std::visit(overloaded{
        [&](const Box<Add>& a) -> Expr {
            Expr l = simplify(a->lhs), r = simplify(a->rhs);
            if (auto n = num(l); n && n->value == 0) return r;
            if (auto n = num(r); n && n->value == 0) return l;
            if (num(l) && num(r)) return Num{num(l)->value + num(r)->value};
            return Box<Add>(Add{std::move(l), std::move(r)});
        },
        [&](const Box<Mul>& m) -> Expr {
            Expr l = simplify(m->lhs), r = simplify(m->rhs);
            if (auto n = num(l); n && n->value == 0) return Num{0};
            if (auto n = num(r); n && n->value == 0) return Num{0};
            if (auto n = num(l); n && n->value == 1) return r;
            if (auto n = num(r); n && n->value == 1) return l;
            if (num(l) && num(r)) return Num{num(l)->value * num(r)->value};
            return Box<Mul>(Mul{std::move(l), std::move(r)});
        },
        [](const auto& leaf) -> Expr { return leaf; },   // Num and Var stay as they are
    }, e);
}

int main() {
    // (x * (2 + 3)) + (0 * x) + (1 * x)
    Expr x = Var{"x"};
    Expr e = Box<Add>(Add{
        Box<Add>(Add{Box<Mul>(Mul{x, Box<Add>(Add{Num{2}, Num{3}})}),
                     Box<Mul>(Mul{Num{0}, x})}),
        Box<Mul>(Mul{Num{1}, x})});

    Expr s = simplify(e);
    std::printf("original:   %s\n", show(e).c_str());
    std::printf("simplified: %s\n", show(s).c_str());
    std::printf("at x = 4:   %g and %g\n", eval(e, 4), eval(s, 4));
}
```

Output (identical with clang 19 and GCC 11):

```text
original:   ((x * (2 + 3) + 0 * x) + 1 * x)
simplified: (x * 5 + x)
at x = 4:   24 and 24
```

Each function is a complete case analysis, and the rules in `simplify` read like the rewrite rules you would write on paper. Because `Box` has value semantics, `x` can appear three times in the tree: each use is an independent copy, and `simplify` can return parts of its input (`return r;`) without any ownership questions.

### Q2: Why does `Box` need a declared-but-incomplete `Add` to work?

`using Expr = std::variant<Num, Var, Box<Add>, Box<Mul>>;` appears *before* `Add` and `Mul` are defined. That is fine because `Box<Add>` holds a `std::unique_ptr<Add>`, and a pointer to an incomplete type has a known size. `std::variant<Num, Var, Add, Mul>` would not compile, since a variant must know the size of every alternative. So `Expr` is complete, `Add` can contain two `Expr`s by value, and the cycle is broken by one heap allocation per interior node.

The box's constructors and destructor are only *instantiated* where they are used, which is after `Add` is complete, so `std::unique_ptr`'s requirement that the type be complete at destruction is met.

Two design decisions are visible in the box:

- **Copying is deep** (`std::make_unique<T>(*other.p_)`), which is what makes the tree a value. Sharing subtrees with `std::shared_ptr<const T>` instead makes copies O(1) and is how persistent (immutable) trees are built, at the cost of reference counting.
- **There is no null state.** A box always holds a value; a moved-from box is the only exception, and it is only ever destroyed or assigned to. `std::indirect` in C++26 has the same design, with a `valueless_after_move()` query.

### Q3: What does adding a new case cost, and how does the compiler help?

Add negation, `struct Neg { Expr operand; };`, and put `Box<Neg>` into the variant. Every `std::visit` call whose overload set has no lambda for `Box<Neg>` stops compiling, with an error inside `std::visit` saying that the visitor cannot be called with that alternative. The compiler finds every function you have to update, which a class hierarchy does not do for missing overrides of a non-pure virtual function.

The exception is a generic lambda: `simplify`'s `[](const auto& leaf)` silently accepts `Box<Neg>` and returns it unsimplified. That is convenient for genuine leaves, and dangerous for interior nodes. A common compromise is to list every alternative explicitly in functions where forgetting a case would be a bug, and to use a generic fallback only in functions where the default is correct for every future case.

---

## Notes

- Deep recursion over a very deep tree can overflow the stack, in `eval` and also in the tree's destructor. Trees built from user input (parsers) should limit the nesting depth or use an explicit stack.
- `std::visit` on a variant with a handful of alternatives typically compiles to a jump table or a chain of comparisons, comparable in cost to a virtual call.
- For trees where nodes need parent links or are mutated in place, a class hierarchy or an arena of nodes indexed by integers is usually a better fit than a value-semantic variant.
- See also: `std::indirect` and `std::polymorphic` (C++26) in the Standard Library New C++23/26 section, and pattern matching with `std::visit` in this section.
