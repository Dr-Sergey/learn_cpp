# Build an interpreter, part 2: evaluate statements with scopes and runtime errors

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://craftinginterpreters.com/statements-and-state.html>  

---

## Topic Overview

Part 1 parsed expressions. This part turns the expression parser into a small programming language:

```text
let n = 10;              // declare a variable in the current scope
n = n - 1;               // assign to an existing variable
print n * 2;             // evaluate and print
if (n > 5) { ... } else { ... }
while (n > 0) { ... }
{ let tmp = 1; }         // a block opens a new scope
```

Statements are parsed by recursive descent, with one function per statement form, and expressions by the Pratt parser from part 1. A *tree-walking evaluator* then executes the syntax tree directly: `evaluate` computes the value of an expression node, and `execute` performs a statement node. Variables live in *environments*, one per scope, linked to the enclosing scope. Values are `std::variant<double, bool>`, and type errors are reported at run time with the line number of the offending code.

---

## Self-Assessment

### Q1: Implement statements, environments and the evaluator

```cpp
#include <cctype>
#include <charconv>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

// ---------- lexer (part 1, plus = ; { } and keywords) ----------
enum class Tok { number, identifier, op, lparen, rparen, lbrace, rbrace, comma, semicolon, end };

struct Token {
    Tok kind;
    std::string text;
    int line, column;
};

struct SyntaxError : std::runtime_error { using std::runtime_error::runtime_error; };
struct RuntimeError : std::runtime_error { using std::runtime_error::runtime_error; };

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
        if (c == '/' && src.substr(i, 2) == "//") { while (i < src.size() && src[i] != '\n') advance(1); continue; }
        int tl = line, tc = column;
        std::size_t start = i;
        if (std::isdigit(static_cast<unsigned char>(c))) {
            while (i < src.size() && (std::isdigit(static_cast<unsigned char>(src[i])) || src[i] == '.')) advance(1);
            tokens.push_back({Tok::number, std::string(src.substr(start, i - start)), tl, tc});
        } else if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            while (i < src.size() && (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) advance(1);
            tokens.push_back({Tok::identifier, std::string(src.substr(start, i - start)), tl, tc});
        } else if (std::string_view("(){},;").find(c) != std::string_view::npos) {
            static constexpr Tok kinds[] = {Tok::lparen, Tok::rparen, Tok::lbrace, Tok::rbrace, Tok::comma, Tok::semicolon};
            advance(1);
            tokens.push_back({kinds[std::string_view("(){},;").find(c)], std::string(1, c), tl, tc});
        } else {
            std::string_view two = src.substr(i, 2);
            if (two == "<=" || two == ">=" || two == "==" || two == "!=" || two == "&&" || two == "||") {
                advance(2);
                tokens.push_back({Tok::op, std::string(two), tl, tc});
                continue;
            }
            if (std::string_view("+-*/%<>!=").find(c) == std::string_view::npos)
                throw SyntaxError("line " + std::to_string(tl) + ": unexpected character '" + c + "'");
            advance(1);
            tokens.push_back({Tok::op, std::string(1, c), tl, tc});
        }
    }
    tokens.push_back({Tok::end, "end of input", line, column});
    return tokens;
}

// ---------- syntax tree ----------
struct Expr;
using ExprPtr = std::unique_ptr<Expr>;
struct Number { double value; };
struct Boolean { bool value; };
struct Variable { std::string name; };
struct Unary { std::string op; ExprPtr operand; };
struct Binary { std::string op; ExprPtr left, right; };
struct Expr { std::variant<Number, Boolean, Variable, Unary, Binary> node; int line; };

struct Stmt;
using StmtPtr = std::unique_ptr<Stmt>;
struct Let { std::string name; ExprPtr value; };
struct Assign { std::string name; ExprPtr value; };
struct Print { ExprPtr value; };
struct Block { std::vector<StmtPtr> body; };
struct If { ExprPtr condition; StmtPtr then_branch, else_branch; };
struct While { ExprPtr condition; StmtPtr body; };
struct Stmt { std::variant<Let, Assign, Print, Block, If, While> node; int line; };

template <class N, class T> std::unique_ptr<N> make(T node, int line) { return std::make_unique<N>(N{std::move(node), line}); }

// ---------- parser: statements by recursive descent, expressions by Pratt ----------
class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

    std::vector<StmtPtr> program() {
        std::vector<StmtPtr> stmts;
        while (peek().kind != Tok::end) stmts.push_back(statement());
        return stmts;
    }

private:
    std::vector<Token> tokens_;
    std::size_t pos_ = 0;

    const Token& peek(std::size_t ahead = 0) const { return tokens_[std::min(pos_ + ahead, tokens_.size() - 1)]; }
    const Token& next() { return tokens_[pos_++]; }
    [[noreturn]] void error(const std::string& msg) const {
        throw SyntaxError("line " + std::to_string(peek().line) + ": " + msg);
    }
    bool is_word(std::string_view w) const { return peek().kind == Tok::identifier && peek().text == w; }
    void expect(Tok kind, const char* what) {
        if (peek().kind != kind) error(std::string("expected ") + what + ", found '" + peek().text + "'");
        next();
    }
    std::string identifier() {
        if (peek().kind != Tok::identifier) error("expected a name, found '" + peek().text + "'");
        return next().text;
    }

    StmtPtr statement() {
        int line = peek().line;
        if (is_word("let")) {
            next();
            std::string name = identifier();
            if (peek().text != "=") error("expected '=' after the name");
            next();
            ExprPtr value = expression(0);
            expect(Tok::semicolon, "';'");
            return make<Stmt>(Let{std::move(name), std::move(value)}, line);
        }
        if (is_word("print")) {
            next();
            ExprPtr value = expression(0);
            expect(Tok::semicolon, "';'");
            return make<Stmt>(Print{std::move(value)}, line);
        }
        if (is_word("if")) {
            next();
            expect(Tok::lparen, "'('");
            ExprPtr cond = expression(0);
            expect(Tok::rparen, "')'");
            StmtPtr then_branch = block();
            StmtPtr else_branch;
            if (is_word("else")) { next(); else_branch = is_word("if") ? statement() : block(); }
            return make<Stmt>(If{std::move(cond), std::move(then_branch), std::move(else_branch)}, line);
        }
        if (is_word("while")) {
            next();
            expect(Tok::lparen, "'('");
            ExprPtr cond = expression(0);
            expect(Tok::rparen, "')'");
            return make<Stmt>(While{std::move(cond), block()}, line);
        }
        if (peek().kind == Tok::lbrace) return block();
        if (peek().kind == Tok::identifier && peek(1).text == "=") {
            std::string name = next().text;
            next();                                            // '='
            ExprPtr value = expression(0);
            expect(Tok::semicolon, "';'");
            return make<Stmt>(Assign{std::move(name), std::move(value)}, line);
        }
        error("expected a statement, found '" + peek().text + "'");
    }

    StmtPtr block() {
        int line = peek().line;
        expect(Tok::lbrace, "'{'");
        Block b;
        while (peek().kind != Tok::rbrace && peek().kind != Tok::end) b.body.push_back(statement());
        expect(Tok::rbrace, "'}'");
        return make<Stmt>(std::move(b), line);
    }

    static int infix_power(std::string_view op) {
        if (op == "||") return 1;
        if (op == "&&") return 2;
        if (op == "==" || op == "!=") return 3;
        if (op == "<" || op == "<=" || op == ">" || op == ">=") return 4;
        if (op == "+" || op == "-") return 5;
        if (op == "*" || op == "/" || op == "%") return 6;
        return -1;
    }

    ExprPtr expression(int min_power) {
        ExprPtr left = prefix();
        while (peek().kind == Tok::op) {
            int power = infix_power(peek().text);
            if (power < 0 || power <= min_power) break;
            Token op = next();
            left = make<Expr>(Binary{op.text, std::move(left), expression(power)}, op.line);
        }
        return left;
    }

    ExprPtr prefix() {
        const Token& t = next();
        if (t.kind == Tok::number) {
            double v = 0;
            std::from_chars(t.text.data(), t.text.data() + t.text.size(), v);
            return make<Expr>(Number{v}, t.line);
        }
        if (t.kind == Tok::identifier) {
            if (t.text == "true" || t.text == "false") return make<Expr>(Boolean{t.text == "true"}, t.line);
            return make<Expr>(Variable{t.text}, t.line);
        }
        if (t.kind == Tok::lparen) {
            ExprPtr inner = expression(0);
            expect(Tok::rparen, "')'");
            return inner;
        }
        if (t.kind == Tok::op && (t.text == "-" || t.text == "!"))
            return make<Expr>(Unary{t.text, expression(7)}, t.line);
        --pos_;
        error("expected an expression, found '" + t.text + "'");
    }
};

// ---------- evaluator ----------
using Value = std::variant<double, bool>;

struct Environment {                                       // one scope; parent is the enclosing scope
    std::unordered_map<std::string, Value> vars;
    std::shared_ptr<Environment> parent;

    Value* find(const std::string& name) {
        for (Environment* e = this; e; e = e->parent.get())
            if (auto it = e->vars.find(name); it != e->vars.end()) return &it->second;
        return nullptr;
    }
};

template <class... Fs> struct Overloaded : Fs... { using Fs::operator()...; };

std::string to_text(const Value& v) {
    if (const bool* b = std::get_if<bool>(&v)) return *b ? "true" : "false";
    char buf[32];
    return std::string(buf, std::to_chars(buf, buf + 32, std::get<double>(v)).ptr);
}

class Interpreter {
public:
    void run(const std::vector<StmtPtr>& program) {
        for (const auto& s : program) execute(*s, global_);
    }

private:
    std::shared_ptr<Environment> global_ = std::make_shared<Environment>();

    [[noreturn]] static void fail(int line, const std::string& msg) {
        throw RuntimeError("line " + std::to_string(line) + ": " + msg);
    }
    static double number(const Value& v, int line, std::string_view op) {
        if (const double* d = std::get_if<double>(&v)) return *d;
        fail(line, "operator '" + std::string(op) + "' needs numbers");
    }
    static bool truth(const Value& v, int line) {
        if (const bool* b = std::get_if<bool>(&v)) return *b;
        fail(line, "condition must be true or false");
    }

    Value evaluate(const Expr& e, Environment& env) {
        return std::visit(Overloaded{
            [](const Number& n) -> Value { return n.value; },
            [](const Boolean& b) -> Value { return b.value; },
            [&](const Variable& v) -> Value {
                if (Value* found = env.find(v.name)) return *found;
                fail(e.line, "undefined variable '" + v.name + "'");
            },
            [&](const Unary& u) -> Value {
                Value x = evaluate(*u.operand, env);
                if (u.op == "!") return !truth(x, e.line);
                return -number(x, e.line, u.op);
            },
            [&](const Binary& b) -> Value {
                if (b.op == "&&") return truth(evaluate(*b.left, env), e.line) && truth(evaluate(*b.right, env), e.line);
                if (b.op == "||") return truth(evaluate(*b.left, env), e.line) || truth(evaluate(*b.right, env), e.line);
                Value l = evaluate(*b.left, env), r = evaluate(*b.right, env);
                if (b.op == "==") return l == r;
                if (b.op == "!=") return l != r;
                double x = number(l, e.line, b.op), y = number(r, e.line, b.op);
                if (b.op == "+") return x + y;
                if (b.op == "-") return x - y;
                if (b.op == "*") return x * y;
                if (b.op == "/" || b.op == "%") {
                    if (y == 0) fail(e.line, "division by zero");
                    return b.op == "/" ? x / y : static_cast<double>(static_cast<long long>(x) % static_cast<long long>(y));
                }
                if (b.op == "<") return x < y;
                if (b.op == "<=") return x <= y;
                if (b.op == ">") return x > y;
                return x >= y;
            },
        }, e.node);
    }

    void execute(const Stmt& s, const std::shared_ptr<Environment>& env) {
        std::visit(Overloaded{
            [&](const Let& l) {
                if (env->vars.contains(l.name)) fail(s.line, "'" + l.name + "' is already defined in this scope");
                env->vars[l.name] = evaluate(*l.value, *env);
            },
            [&](const Assign& a) {
                Value v = evaluate(*a.value, *env);
                Value* target = env->find(a.name);
                if (!target) fail(s.line, "assignment to undefined variable '" + a.name + "'");
                *target = v;
            },
            [&](const Print& p) { std::printf("%s\n", to_text(evaluate(*p.value, *env)).c_str()); },
            [&](const Block& b) {
                auto inner = std::make_shared<Environment>();  // a new scope for the block
                inner->parent = env;
                for (const auto& stmt : b.body) execute(*stmt, inner);
            },
            [&](const If& i) {
                if (truth(evaluate(*i.condition, *env), s.line)) execute(*i.then_branch, env);
                else if (i.else_branch) execute(*i.else_branch, env);
            },
            [&](const While& w) {
                while (truth(evaluate(*w.condition, *env), s.line)) execute(*w.body, env);
            },
        }, s.node);
    }
};

void run(const char* source) {
    try {
        Interpreter().run(Parser(tokenize(source)).program());
    } catch (const SyntaxError& e) {
        std::printf("syntax error, %s\n", e.what());
    } catch (const RuntimeError& e) {
        std::printf("runtime error, %s\n", e.what());
    }
}

int main() {
    run(R"(
        let n = 10;
        let a = 0;
        let b = 1;
        let i = 0;
        while (i < n) {          // a becomes the n-th Fibonacci number
            let next = a + b;
            a = b;
            b = next;
            i = i + 1;
        }
        print a;
        let x = 1;
        {
            let x = 2;           // shadows the outer x inside this block
            print x;
            x = 3;
        }
        print x;
        if (a > 50 && !(b < 0)) { print true; } else { print false; }
        print 7 % 3 + 2 * -1.5;
    )");
    run("let y = 1;\nprint y + true;");
    run("print 1 / (2 - 2);");
    run("let q = 1;\nz = 2;");
    run("let = 5;");
    run("if (1) { print 1; }");
}
// Output:
// 55
// 2
// 1
// true
// -2
// runtime error, line 2: operator '+' needs numbers
// runtime error, line 1: division by zero
// runtime error, line 2: assignment to undefined variable 'z'
// syntax error, line 1: expected a name, found '='
// runtime error, line 1: condition must be true or false
```

The first program computes the 10th Fibonacci number with a loop, shows that a block's `let x` shadows the outer `x` without changing it, and evaluates a boolean condition. Each of the other programs triggers one error, reported with its line. g++ and Clang produce the same output, and the program runs clean under AddressSanitizer and UndefinedBehaviorSanitizer.

### Q2: How do environments implement scopes and shadowing?

Each scope is an `Environment`: a hash map from names to values, plus a pointer to the enclosing environment. The rules of the language map directly onto three operations:

- **`let` defines in the current scope only.** Defining a name twice in one scope is an error, while defining it again in an *inner* scope shadows the outer variable.
- **Lookup and assignment search outward.** `find` walks the chain from the innermost scope to the global one, so `x = 3` inside the block changes the block's `x`, the nearest one, and the outer `x` still prints 1.
- **A block creates a fresh environment** whose parent is the current one. When the block ends, nothing refers to that environment anymore, and its variables disappear.

The parent link is a `std::shared_ptr` even though blocks alone would not need shared ownership: a block's environment never outlives the block. Part 3 needs it. A function value will keep the environment it was created in alive after that scope has ended, and that is exactly what a *closure* is.

### Q3: How should an interpreter report errors?

There are two kinds, detected at different times:

- **Syntax errors** are found while parsing, before anything runs. "expected a name, found '='" stops the program from starting at all.
- **Runtime errors** depend on values: adding a boolean to a number, dividing by zero, assigning to a variable that was never declared, or an `if` condition that isn't a boolean. Every syntax tree node stores its line, so the error can name it.

Both are thrown as exceptions and caught in `run`, the single entry point. In a tree-walking interpreter the error may surface many levels deep in the recursion over the tree, and an exception unwinds all of them at once. Unlike a parse error, a runtime error stops a program halfway: output already printed stays printed, which matches what users expect from scripting languages.

Some semantic choices are visible in the code:

- **`&&` and `||` short-circuit.** The right operand is only evaluated when needed, so `ok && risky()` never calls `risky()` when `ok` is false. This is why they are handled before both operands are evaluated.
- **Conditions must be booleans.** The language refuses "truthy" numbers (`if (1)`), which catches a whole class of mistakes. JavaScript and Python made the opposite choice.
- **`%` truncates both operands to integers**, a deliberate simplification. A real language would define it for doubles (`std::fmod`) or have a separate integer type.

Exercise: add `for (let i = 0; i < n; i = i + 1) { ... }` by desugaring it in the parser into a block containing a `let` and a `while`. The evaluator does not change.

---

## Notes

- Parse statements by recursive descent and expressions with the Pratt loop. Keep the line number in every node.
- A tree-walking evaluator is a `std::visit` over expression nodes (returning values) and statement nodes (performing effects).
- Environments are hash maps chained to their enclosing scope. `let` defines locally, while lookup and assignment walk outward.
- Report syntax errors before running and runtime errors with the line of the node, through one entry point that catches both.
- Short-circuit `&&` and `||` by evaluating the right operand only when needed.
