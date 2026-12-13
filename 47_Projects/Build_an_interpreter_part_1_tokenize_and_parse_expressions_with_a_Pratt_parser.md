# Build an interpreter, part 1: tokenize and parse expressions with a Pratt parser

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://matklad.github.io/2020/04/13/simple-but-powerful-pratt-parsing.html>  

---

## Topic Overview

This project builds an interpreter for a small language in three parts:

1. **Tokens and expressions** (this part): a lexer that splits source text into tokens, and a Pratt parser that builds a syntax tree with correct operator precedence and associativity.
2. **Statements and scopes**: `let`, assignment, `print`, `if`, `while` and blocks, evaluated over nested environments with runtime errors that carry line numbers.
3. **Functions and closures**: first-class functions that capture their environment, recursion, and `return`.

The pipeline is the one every compiler and interpreter shares:

```text
source text --lexer--> tokens --parser--> syntax tree --evaluator--> values and output
"1 + 2 * 3"            [1] [+] [2] [*] [3]     (+ 1 (* 2 3))                 7
```

Expressions are the tricky part of parsing, because of precedence (`*` binds tighter than `+`) and associativity (`10 - 4 - 3` means `(10 - 4) - 3`). A *Pratt parser* (top-down operator precedence) handles both with one loop and a table of *binding powers*, instead of one grammar function per precedence level.

---

## Self-Assessment

### Q1: Implement the lexer, the syntax tree and the Pratt parser

```cpp
#include <cctype>
#include <charconv>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

// ---------- lexer ----------
enum class Tok { number, identifier, op, lparen, rparen, comma, end };

struct Token {
    Tok kind;
    std::string text;                              // the lexeme: "12.5", "x", "<=", ...
    int line, column;
};

struct SyntaxError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::vector<Token> tokenize(std::string_view src) {
    std::vector<Token> tokens;
    int line = 1, column = 1;
    std::size_t i = 0;
    auto advance = [&](std::size_t n) {
        for (; n > 0; --n, ++i) { if (src[i] == '\n') { ++line; column = 1; } else ++column; }
    };
    while (i < src.size()) {
        char c = src[i];
        if (std::isspace(static_cast<unsigned char>(c))) { advance(1); continue; }
        int tl = line, tc = column;
        std::size_t start = i;
        if (std::isdigit(static_cast<unsigned char>(c))) {
            while (i < src.size() && (std::isdigit(static_cast<unsigned char>(src[i])) || src[i] == '.')) advance(1);
            tokens.push_back({Tok::number, std::string(src.substr(start, i - start)), tl, tc});
        } else if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            while (i < src.size() && (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) advance(1);
            tokens.push_back({Tok::identifier, std::string(src.substr(start, i - start)), tl, tc});
        } else if (c == '(' || c == ')' || c == ',') {
            advance(1);
            tokens.push_back({c == '(' ? Tok::lparen : c == ')' ? Tok::rparen : Tok::comma, std::string(1, c), tl, tc});
        } else {
            static constexpr std::string_view two_char[] = {"<=", ">=", "==", "!=", "&&", "||"};
            std::string_view two = src.substr(i, 2);
            bool is_two = false;
            for (std::string_view t : two_char) is_two |= (two == t);
            if (is_two) { advance(2); tokens.push_back({Tok::op, std::string(two), tl, tc}); continue; }
            if (std::string_view("+-*/%<>!").find(c) == std::string_view::npos)
                throw SyntaxError(std::to_string(tl) + ":" + std::to_string(tc) + ": unexpected character '" + c + "'");
            advance(1);
            tokens.push_back({Tok::op, std::string(1, c), tl, tc});
        }
    }
    tokens.push_back({Tok::end, "end of input", line, column});
    return tokens;
}

// ---------- syntax tree ----------
struct Expr;
using ExprPtr = std::unique_ptr<Expr>;            // the "box" that makes the variant recursive

struct Number { double value; };
struct Variable { std::string name; };
struct Unary { std::string op; ExprPtr operand; };
struct Binary { std::string op; ExprPtr left, right; };
struct Call { std::string callee; std::vector<ExprPtr> args; };

struct Expr {
    std::variant<Number, Variable, Unary, Binary, Call> node;
    int line;
};

template <class T> ExprPtr make(T node, int line) { return std::make_unique<Expr>(Expr{std::move(node), line}); }

// ---------- Pratt parser ----------
class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

    ExprPtr parse() {
        ExprPtr e = expression(0);
        if (peek().kind != Tok::end) error("unexpected '" + peek().text + "'");
        return e;
    }

private:
    std::vector<Token> tokens_;
    std::size_t pos_ = 0;

    const Token& peek() const { return tokens_[pos_]; }
    const Token& next() { return tokens_[pos_++]; }
    [[noreturn]] void error(const std::string& msg) const {
        throw SyntaxError(std::to_string(peek().line) + ":" + std::to_string(peek().column) + ": " + msg);
    }

    // Binding powers: higher binds tighter. Left power < right power makes an operator left-associative.
    static int infix_power(std::string_view op) {
        if (op == "||") return 1;
        if (op == "&&") return 2;
        if (op == "==" || op == "!=") return 3;
        if (op == "<" || op == "<=" || op == ">" || op == ">=") return 4;
        if (op == "+" || op == "-") return 5;
        if (op == "*" || op == "/" || op == "%") return 6;
        return -1;                                 // not an infix operator
    }
    static constexpr int prefix_power = 7;         // -x and !x bind tighter than any binary operator

    ExprPtr expression(int min_power) {
        ExprPtr left = prefix();
        while (peek().kind == Tok::op) {
            int power = infix_power(peek().text);
            if (power < 0 || power <= min_power) break;
            Token op = next();
            ExprPtr right = expression(power);     // same power on the right: left-associative
            left = make(Binary{op.text, std::move(left), std::move(right)}, op.line);
        }
        return left;
    }

    ExprPtr prefix() {
        const Token& t = next();
        switch (t.kind) {
        case Tok::number: {
            double v = 0;
            auto [end, ec] = std::from_chars(t.text.data(), t.text.data() + t.text.size(), v);
            if (ec != std::errc{} || end != t.text.data() + t.text.size()) { --pos_; error("bad number '" + t.text + "'"); }
            return make(Number{v}, t.line);
        }
        case Tok::identifier: {
            if (peek().kind != Tok::lparen) return make(Variable{t.text}, t.line);
            next();                                // '('
            Call call{t.text, {}};
            if (peek().kind != Tok::rparen) {
                do call.args.push_back(expression(0));
                while (peek().kind == Tok::comma && (next(), true));
            }
            if (peek().kind != Tok::rparen) error("expected ')' after arguments");
            next();
            return make(std::move(call), t.line);
        }
        case Tok::lparen: {
            ExprPtr inner = expression(0);
            if (peek().kind != Tok::rparen) error("expected ')'");
            next();
            return inner;
        }
        case Tok::op:
            if (t.text == "-" || t.text == "!") return make(Unary{t.text, expression(prefix_power)}, t.line);
            [[fallthrough]];
        default:
            --pos_;
            error("expected an expression, found '" + t.text + "'");
        }
    }
};

// ---------- printing the tree as an s-expression ----------
template <class... Fs> struct Overloaded : Fs... { using Fs::operator()...; };

std::string show(const Expr& e) {
    return std::visit(Overloaded{
        [](const Number& n) { char b[32]; return std::string(b, std::to_chars(b, b + 32, n.value).ptr); },
        [](const Variable& v) { return v.name; },
        [](const Unary& u) { return "(" + u.op + " " + show(*u.operand) + ")"; },
        [](const Binary& b) { return "(" + b.op + " " + show(*b.left) + " " + show(*b.right) + ")"; },
        [](const Call& c) {
            std::string s = "(call " + c.callee;
            for (const auto& a : c.args) s += " " + show(*a);
            return s + ")";
        },
    }, e.node);
}

int main() {
    const char* inputs[] = {
        "1 + 2 * 3",
        "(1 + 2) * 3",
        "10 - 4 - 3",
        "-x * -(y + 1)",
        "a < b && b <= c || !done",
        "max(1, n % 2, f())",
        "2 * (3 + 4",
        "1 + * 2",
        "price # 3",
    };
    for (const char* src : inputs) {
        try {
            std::printf("%-28s => %s\n", src, show(*Parser(tokenize(src)).parse()).c_str());
        } catch (const SyntaxError& e) {
            std::printf("%-28s => error %s\n", src, e.what());
        }
    }
}
// Output:
// 1 + 2 * 3                    => (+ 1 (* 2 3))
// (1 + 2) * 3                  => (* (+ 1 2) 3)
// 10 - 4 - 3                   => (- (- 10 4) 3)
// -x * -(y + 1)                => (* (- x) (- (+ y 1)))
// a < b && b <= c || !done     => (|| (&& (< a b) (<= b c)) (! done))
// max(1, n % 2, f())           => (call max 1 (% n 2) (call f))
// 2 * (3 + 4                   => error 1:11: expected ')'
// 1 + * 2                      => error 1:5: expected an expression, found '*'
// price # 3                    => error 1:7: unexpected character '#'
```

Printing the tree as an s-expression, with every operator and its operands in parentheses, makes precedence and associativity visible at a glance. That makes it the best tool for testing a parser.

### Q2: How does the Pratt loop get precedence and associativity right?

`expression(min_power)` parses a *prefix* (a number, a variable, a call, a parenthesized expression, or a unary operator with its operand) and then loops. As long as the next operator binds *more tightly* than `min_power`, it consumes the operator and parses the right operand with `expression(power)`.

- **Precedence.** In `1 + 2 * 3`, the right operand of `+` is parsed with `min_power` 5. `*` has power 6, more than 5, so it is absorbed into that operand, giving `1 + (2 * 3)`. In `2 * 3 + 1`, the right operand of `*` is parsed with `min_power` 6. `+` (power 5) stops it, and the outer loop applies `+` to `(2 * 3)`.
- **Left associativity.** The right operand is parsed with the operator's own power, and the loop only continues when the next operator is *strictly* stronger. So in `10 - 4 - 3`, the second `-` does not join the right operand of the first, and the result is `(10 - 4) - 3`. Right-associative operators, such as exponentiation or assignment, parse their right operand with `power - 1` instead.
- **Prefix operators** parse their operand with power 7, higher than every binary operator, so `-x * y` is `(-x) * y`.

Adding an operator is one line in `infix_power`. Calls work because an identifier followed by `(` is parsed as a call in the prefix step. Indexing and member access (`a[i]`, `a.b`) are usually added as postfix operators in the same loop.

### Q3: How is a recursive syntax tree represented in C++?

An expression contains other expressions, so the tree type is recursive. `std::variant<Number, Variable, Unary, Binary, Call>` cannot contain `Expr` directly, because a type cannot contain itself. The alternatives therefore hold *boxes*: `std::unique_ptr<Expr>`. A box gives unique ownership, automatic destruction of whole subtrees, and value-like moves.

| Representation | Pros | Cons |
| --- | --- | --- |
| `std::variant` of node structs with `unique_ptr` children (used here) | exhaustive `std::visit`: adding a node kind breaks every unhandled visitor at compile time | one allocation per node |
| class hierarchy with virtual `eval`/`print` | familiar, open to new node types | new *operations* require touching every class, or the visitor pattern |
| flat arena: nodes in one `std::vector`, children as indices | cache-friendly, one allocation, trivially copyable | indices are less type-safe |

One practical issue: destroying a very deep tree recursively (`1+1+1+...+1` with a hundred thousand terms) can overflow the stack, exactly like parsing it. Production compilers bound the nesting depth when parsing (as the JSON parser in the previous project does), or tear down trees iteratively.

Exercise: add the right-associative operator `^` for exponentiation, so that `2 ^ 3 ^ 2` parses as `(^ 2 (^ 3 2))`.

---

## Notes

- A lexer turns text into tokens with positions. Keep the line and column in every token so that later errors can point at the source.
- A Pratt parser handles all binary operators with one loop and a table of binding powers. Parse the right operand with the same power for left-associative operators, and with one less for right-associative ones.
- Represent the syntax tree as a `std::variant` of node types with `std::unique_ptr` children, and process it with `std::visit` and an overload set.
- Print trees as s-expressions in tests. It makes precedence bugs obvious.
- Report syntax errors with `line:column` and the token found. Throwing a dedicated exception type unwinds the recursive parser in one step.
