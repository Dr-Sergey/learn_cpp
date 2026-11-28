# Build parsers from small functions with parser combinators

**Category:** Functional Programming Patterns  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Parser_combinator>  

---

## Topic Overview

A **parser combinator** library builds parsers the way functional programs build everything else: from small functions combined by higher-order functions. A *parser* is a function from input text to "either a value plus the unconsumed rest of the input, or failure". A *combinator* is a function that takes parsers and returns a new parser:

| Combinator | Meaning | Grammar notation |
| --- | --- | --- |
| `map(p, f)` | Run `p`, transform its result with `f` | (semantic action) |
| `alt(p, q)` | Try `p`; if it fails, try `q` on the same input | `p` or `q` |
| `many1(p)` | Run `p` one or more times, collect the results | `p+` |
| `chain_left(p, op, f)` | `p (op p)*`, folding the results left to right | `p (op p)*` |

Because each piece is an ordinary value, the parser for a grammar reads almost like the grammar itself, and every piece can be tested on its own. This is how Haskell's Parsec works, and C++ libraries such as Boost.Spirit X3, PEGTL and lexy apply the same idea with templates.

In C++ the natural representation is "any callable `std::string_view -> std::optional<std::pair<T, std::string_view>>`". Lambdas give each parser its own type, so combinators are function templates and the compiler can inline whole parsers. The one place that needs type erasure is recursion, discussed in Q2.

---

## Self-Assessment

### Q1: Write a small combinator library and use it to parse arithmetic

The grammar handles `+` and `*` with the usual precedence and parentheses:

```text
expr   := term ('+' term)*
term   := factor ('*' factor)*
factor := number | '(' expr ')'
```

```cpp
#include <cctype>
#include <cstdio>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

// A parser is any callable: string_view -> optional<(value, remaining input)>
template <typename T>
using Result = std::optional<std::pair<T, std::string_view>>;

template <typename P>
using value_of = typename std::invoke_result_t<P, std::string_view>::value_type::first_type;

// --- primitive parsers -------------------------------------------------------
inline auto satisfy(bool (*pred)(char)) {
    return [pred](std::string_view in) -> Result<char> {
        if (!in.empty() && pred(in[0])) return std::pair{in[0], in.substr(1)};
        return std::nullopt;
    };
}
inline auto symbol(char c) {
    return [c](std::string_view in) -> Result<char> {
        while (!in.empty() && in[0] == ' ') in.remove_prefix(1);    // skip spaces
        if (!in.empty() && in[0] == c) return std::pair{c, in.substr(1)};
        return std::nullopt;
    };
}

// --- combinators: functions that take parsers and return new parsers ---------
template <typename P, typename F>
auto map(P p, F f) {                          // transform the result
    return [=](std::string_view in) -> Result<std::invoke_result_t<F, value_of<P>>> {
        if (auto r = p(in)) return std::pair{f(r->first), r->second};
        return std::nullopt;
    };
}
template <typename P, typename Q>
auto alt(P p, Q q) {                          // try p, and if it fails, q
    return [=](std::string_view in) -> Result<value_of<P>> {
        if (auto r = p(in)) return r;
        return q(in);
    };
}
template <typename P>
auto many1(P p) {                             // one or more repetitions
    return [=](std::string_view in) -> Result<std::vector<value_of<P>>> {
        std::vector<value_of<P>> out;
        while (auto r = p(in)) { out.push_back(r->first); in = r->second; }
        if (out.empty()) return std::nullopt;
        return std::pair{std::move(out), in};
    };
}
// p (op p)* folded left to right: the classic way to parse a + b + c
template <typename P, typename Op, typename F>
auto chain_left(P p, Op op, F combine) {
    return [=](std::string_view in) -> Result<value_of<P>> {
        auto first = p(in);
        if (!first) return std::nullopt;
        auto [acc, rest] = *first;
        while (auto o = op(rest)) {
            auto rhs = p(o->second);
            if (!rhs) break;
            acc = combine(acc, rhs->first);
            rest = rhs->second;
        }
        return std::pair{acc, rest};
    };
}

// --- a grammar built from the pieces -----------------------------------------
//   expr   := term ('+' term)*
//   term   := factor ('*' factor)*
//   factor := number | '(' expr ')'
std::function<Result<long>(std::string_view)> expr;   // declared first: the grammar is recursive

auto number = [](std::string_view in) -> Result<long> {
    while (!in.empty() && in[0] == ' ') in.remove_prefix(1);
    auto digits = many1(satisfy([](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }));
    return map(digits, [](const std::vector<char>& ds) {
        long v = 0;
        for (char d : ds) v = v * 10 + (d - '0');
        return v;
    })(in);
};
auto parens = [](std::string_view in) -> Result<long> {
    auto open = symbol('(')(in);
    if (!open) return std::nullopt;
    auto inner = expr(open->second);
    if (!inner) return std::nullopt;
    auto close = symbol(')')(inner->second);
    if (!close) return std::nullopt;
    return std::pair{inner->first, close->second};
};
auto factor = alt(number, parens);
auto term = chain_left(factor, symbol('*'), [](long a, long b) { return a * b; });

int main() {
    expr = chain_left(term, symbol('+'), [](long a, long b) { return a + b; });

    for (std::string_view text : {"2*(3+4)+5", "1 + 2 * 3", "((7))", "2*", "x+1"}) {
        if (auto r = expr(text))
            std::printf("%-10s = %ld   (unparsed: \"%.*s\")\n", text.data(), r->first,
                        static_cast<int>(r->second.size()), r->second.data());
        else
            std::printf("%-10s : no parse\n", text.data());
    }
}
```

Output (identical with clang 19 and GCC 11):

```text
2*(3+4)+5  = 19   (unparsed: "")
1 + 2 * 3  = 7   (unparsed: "")
((7))      = 7   (unparsed: "")
2*         = 2   (unparsed: "*")
x+1        : no parse
```

Precedence comes from the structure, not from any special code: `term` handles `*` inside each operand of `expr`'s `+`, so `1 + 2 * 3` is 7. `chain_left` folds from the left, which gives `-` and `/` the conventional left associativity if you add them the same way.

The `2*` line shows a property of this style: a parser succeeds on the longest prefix it can understand and reports the rest as unconsumed. `chain_left` saw `*`, failed to parse a factor after it, and stopped *before* the `*`. Q3 shows how to turn that into an error.

### Q2: Why does the recursive rule need `std::function`?

Every lambda has its own unique type, and a combinator's return type is built from the types of its arguments. A recursive grammar would therefore need a type that contains itself: `expr` is built from `term`, which is built from `factor`, which contains `parens`, which calls `expr`. No such type can be written.

`std::function<Result<long>(std::string_view)>` breaks the cycle. It has one fixed type whatever callable it holds, so it can be *declared* before the grammar and *assigned* after it, in `main`. `parens` captures nothing and refers to the global `expr` by name, so it sees the assigned value at run time.

The cost is one indirect call per use of `expr`, and the compiler cannot inline through it. That is why it is used for exactly one rule, the one that closes the cycle, while the rest stay as lambdas the optimizer can inline. Libraries do the same with dedicated "rule" types (`x3::rule` in Boost.Spirit X3).

### Q3: How do you report errors instead of silently stopping?

Two additions turn the toy into something usable:

1. **Require the whole input to be consumed.** Wrap the top-level parser so that leftover input is an error. This makes `2*` fail instead of returning 2.
2. **Remember how far parsing got.** Report the position where parsing stopped, which is usually where the real error is.

<!-- compile: fragment: extends the Q1 example -->
```cpp
// Succeeds only if p consumes everything (apart from trailing spaces)
template <typename P>
auto parse_all(P p, std::string_view in) -> std::optional<value_of<P>> {
    auto r = p(in);
    if (!r) return std::nullopt;
    std::string_view rest = r->second;
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    if (!rest.empty()) {
        std::printf("error at column %zu: unexpected '%c'\n",
                    in.size() - rest.size() + 1, rest.front());
        return std::nullopt;
    }
    return r->first;
}
```

With this, `parse_all(expr, "2*")` prints `error at column 2: unexpected '*'`. Production libraries go further: they track the furthest position reached across all alternatives, collect the tokens that would have been accepted there ("expected number or '('"), and use *cut* points to stop backtracking once a construct has been recognised.

Keep in mind the limits of naive combinators. `alt` re-parses the same input for each alternative, so ambiguous grammars can backtrack exponentially; factor out common prefixes or memoise results (packrat parsing). And left-recursive rules (`expr := expr '+' term`) recurse forever; `chain_left` is the standard way to express them as a loop.

---

## Notes

- For a fixed, simple format (a config line, a version string), hand-written parsing with `std::from_chars` is shorter and faster. Combinators pay off when the grammar grows or changes, because each rule stays small and testable.
- Returning `std::string_view` slices of the input avoids copying, but ties the results' lifetime to the input buffer: keep the text alive as long as you use the results.
- The same pattern works for binary formats: a "parser" over `std::span<const std::byte>` with combinators for fixed-size fields, varints and length-prefixed blocks.
- Libraries such as lexy and CTRE run parsers of this kind inside constant expressions, which makes compile-time parsing of format strings and embedded languages practical.
