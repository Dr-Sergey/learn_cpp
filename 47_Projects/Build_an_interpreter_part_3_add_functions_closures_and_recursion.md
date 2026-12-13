# Build an interpreter, part 3: add functions, closures, and recursion

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://craftinginterpreters.com/closures.html>  

---

## Topic Overview

The final part makes functions first-class values:

```text
fn add3(x) { return x + 3; }        // a declaration binds a function value to a name
fn twice(f, x) { return f(f(x)); }  // functions can be passed as arguments...
fn make_counter() {
    let count = 0;
    fn increment() { count = count + 1; return count; }
    return increment;               // ...and returned, keeping access to `count`
}
```

Three mechanisms are needed:

- **Calls.** A call creates a new scope for the parameters, whose parent is the scope where the function was *defined*, not where it is called. That rule, *lexical scoping*, is what makes closures work.
- **Return.** `return` must abandon the rest of the function body, however deeply nested in `if`s and loops it is. Here a `ReturnSignal` exception carries the value back to the call.
- **Lifetimes.** A function value must keep its defining scope alive after that scope's code has finished (`make_counter` returned, but `count` lives on). Who owns the scopes is the central design question of this part.

---

## Self-Assessment

### Q1: Implement calls, closures, return and a recursion limit

The lexer is unchanged from part 2. The parser gains `fn` declarations, `return`, expression statements and calls. Calls are parsed as a postfix step after each primary expression, so `make_counter()()` works.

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

// ---------- lexer (unchanged from part 2) ----------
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

// ---------- syntax tree: part 2 plus calls, functions, return and expression statements ----------
struct Expr;
using ExprPtr = std::unique_ptr<Expr>;
struct Number { double value; };
struct Boolean { bool value; };
struct Variable { std::string name; };
struct Unary { std::string op; ExprPtr operand; };
struct Binary { std::string op; ExprPtr left, right; };
struct Call { ExprPtr callee; std::vector<ExprPtr> args; };
struct Expr { std::variant<Number, Boolean, Variable, Unary, Binary, Call> node; int line; };

struct Stmt;
using StmtPtr = std::unique_ptr<Stmt>;
struct Let { std::string name; ExprPtr value; };
struct Assign { std::string name; ExprPtr value; };
struct Print { ExprPtr value; };
struct Block { std::vector<StmtPtr> body; };
struct If { ExprPtr condition; StmtPtr then_branch, else_branch; };
struct While { ExprPtr condition; StmtPtr body; };
struct FnDecl { std::string name; std::vector<std::string> params; std::shared_ptr<Stmt> body; };
struct Return { ExprPtr value; };
struct ExprStmt { ExprPtr expr; };
struct Stmt { std::variant<Let, Assign, Print, Block, If, While, FnDecl, Return, ExprStmt> node; int line; };

template <class N, class T> std::unique_ptr<N> make(T node, int line) { return std::make_unique<N>(N{std::move(node), line}); }

// ---------- parser ----------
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
        if (is_word("fn")) {
            next();
            FnDecl fn{identifier(), {}, nullptr};
            expect(Tok::lparen, "'('");
            if (peek().kind != Tok::rparen) {
                fn.params.push_back(identifier());
                while (peek().kind == Tok::comma) { next(); fn.params.push_back(identifier()); }
            }
            expect(Tok::rparen, "')'");
            fn.body = block();                                   // unique_ptr converts to shared_ptr
            return make<Stmt>(std::move(fn), line);
        }
        if (is_word("return")) {
            next();
            ExprPtr value = peek().kind == Tok::semicolon ? nullptr : expression(0);
            expect(Tok::semicolon, "';'");
            return make<Stmt>(Return{std::move(value)}, line);
        }
        if (peek().kind == Tok::lbrace) return block();
        if (peek().kind == Tok::identifier && peek(1).text == "=") {
            std::string name = next().text;
            next();
            ExprPtr value = expression(0);
            expect(Tok::semicolon, "';'");
            return make<Stmt>(Assign{std::move(name), std::move(value)}, line);
        }
        ExprPtr e = expression(0);                               // e.g. a call made for its effects
        expect(Tok::semicolon, "';'");
        return make<Stmt>(ExprStmt{std::move(e)}, line);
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
        ExprPtr e = primary();
        while (peek().kind == Tok::lparen) {                     // calls bind tighter than any operator
            int line = next().line;
            Call call{std::move(e), {}};
            if (peek().kind != Tok::rparen) {
                call.args.push_back(expression(0));
                while (peek().kind == Tok::comma) { next(); call.args.push_back(expression(0)); }
            }
            expect(Tok::rparen, "')'");
            e = make<Expr>(std::move(call), line);
        }
        return e;
    }

    ExprPtr primary() {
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
struct Environment;

struct Function {
    std::string name;
    std::vector<std::string> params;
    std::shared_ptr<Stmt> body;                                  // shared with the syntax tree
    Environment* closure;                                        // the scope the function was defined in
};

using Value = std::variant<double, bool, std::shared_ptr<Function>>;

struct Environment {
    std::unordered_map<std::string, Value> vars;
    Environment* parent = nullptr;

    Value* find(const std::string& name) {
        for (Environment* e = this; e; e = e->parent)
            if (auto it = e->vars.find(name); it != e->vars.end()) return &it->second;
        return nullptr;
    }
};

struct ReturnSignal { Value value; };                           // unwinds from `return` to the call

template <class... Fs> struct Overloaded : Fs... { using Fs::operator()...; };

std::string to_text(const Value& v) {
    return std::visit(Overloaded{
        [](double d) { char b[32]; return std::string(b, std::to_chars(b, b + 32, d).ptr); },
        [](bool b) { return std::string(b ? "true" : "false"); },
        [](const std::shared_ptr<Function>& f) { return "<fn " + f->name + ">"; },
    }, v);
}

class Interpreter {
public:
    void run(const std::vector<StmtPtr>& program) {
        for (const auto& s : program) execute(*s, global_);
    }

private:
    // Every scope lives in this arena until the interpreter is destroyed. Closures point into it
    // with raw pointers, so function values never form shared_ptr ownership cycles.
    std::vector<std::unique_ptr<Environment>> arena_;
    Environment* global_ = new_scope(nullptr);
    int depth_ = 0;
    static constexpr int max_depth = 200;     // about 4 KB of C++ stack per call at -O0

    Environment* new_scope(Environment* parent) {
        arena_.push_back(std::make_unique<Environment>());
        arena_.back()->parent = parent;
        return arena_.back().get();
    }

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

    Value call(const Expr& e, const Call& c, Environment& env) {
        Value callee = evaluate(*c.callee, env);
        auto* fn = std::get_if<std::shared_ptr<Function>>(&callee);
        if (!fn) fail(e.line, "can only call functions");
        const Function& f = **fn;
        if (c.args.size() != f.params.size())
            fail(e.line, f.name + " expects " + std::to_string(f.params.size()) + " argument(s), got " + std::to_string(c.args.size()));
        if (depth_ >= max_depth) fail(e.line, "call depth exceeded " + std::to_string(max_depth));
        Environment* frame = new_scope(f.closure);              // parameters live in a new scope
        for (std::size_t i = 0; i < c.args.size(); ++i) frame->vars[f.params[i]] = evaluate(*c.args[i], env);
        ++depth_;
        struct Leave { int& d; ~Leave() { --d; } } leave{depth_};
        try {
            for (const auto& stmt : std::get<Block>(f.body->node).body) execute(*stmt, frame);
        } catch (ReturnSignal& r) {
            return std::move(r.value);
        }
        return false;                                            // no return statement: false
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
            [&](const Call& c) -> Value { return call(e, c, env); },
        }, e.node);
    }

    void execute(const Stmt& s, Environment* env) {
        std::visit(Overloaded{
            [&](const Let& l) {
                if (env->vars.contains(l.name)) fail(s.line, "'" + l.name + "' is already defined in this scope");
                env->vars[l.name] = evaluate(*l.value, *env);
            },
            [&](const Assign& a) {
                Value v = evaluate(*a.value, *env);
                Value* target = env->find(a.name);
                if (!target) fail(s.line, "assignment to undefined variable '" + a.name + "'");
                *target = std::move(v);
            },
            [&](const Print& p) { std::printf("%s\n", to_text(evaluate(*p.value, *env)).c_str()); },
            [&](const Block& b) {
                Environment* inner = new_scope(env);
                for (const auto& stmt : b.body) execute(*stmt, inner);
            },
            [&](const If& i) {
                if (truth(evaluate(*i.condition, *env), s.line)) execute(*i.then_branch, env);
                else if (i.else_branch) execute(*i.else_branch, env);
            },
            [&](const While& w) {
                while (truth(evaluate(*w.condition, *env), s.line)) execute(*w.body, env);
            },
            [&](const FnDecl& f) {                                // the function captures the current scope
                env->vars[f.name] = std::make_shared<Function>(Function{f.name, f.params, f.body, env});
            },
            [&](const Return& r) { throw ReturnSignal{r.value ? evaluate(*r.value, *env) : Value{false}}; },
            [&](const ExprStmt& x) { evaluate(*x.expr, *env); },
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
    } catch (const ReturnSignal&) {
        std::printf("runtime error, return outside a function\n");
    }
}

int main() {
    run(R"(
        fn fib(n) {
            if (n < 2) { return n; }
            return fib(n - 1) + fib(n - 2);
        }
        print fib(20);

        fn make_counter() {
            let count = 0;
            fn increment() {             // captures `count` from make_counter's scope
                count = count + 1;
                return count;
            }
            return increment;
        }
        let c1 = make_counter();
        let c2 = make_counter();
        print c1();
        print c1();
        print c2();                      // a separate counter: its own captured scope

        fn twice(f, x) { return f(f(x)); }
        fn add3(x) { return x + 3; }
        print twice(add3, 10);
        print make_counter()();          // call the returned function immediately
        print add3;
    )");
    run("fn add3(x) { return x + 3; }\nprint add3(1, 2);");
    run("let k = 5;\nk();");
    run("fn forever(n) { return forever(n + 1); }\nforever(0);");
    run("return 1;");
}
// Output:
// 6765
// 1
// 2
// 1
// 16
// 1
// <fn add3>
// runtime error, line 2: add3 expects 1 argument(s), got 2
// runtime error, line 2: can only call functions
// runtime error, line 1: call depth exceeded 200
// runtime error, return outside a function
```

`fib(20)` is 6765. The two counters have separate captured scopes, so `c2()` starts at 1 again. `twice(add3, 10)` passes a function as an argument. The output is identical with g++ and Clang, and the g++ build runs clean under AddressSanitizer, UndefinedBehaviorSanitizer and its leak checker.

### Q2: Who owns the scopes, and why not std::shared_ptr?

Part 2 linked scopes with `std::shared_ptr`. With closures, that creates ownership cycles: a scope holds a function value in its variables, and the function holds a `shared_ptr` back to the scope it was defined in. Neither count can reach zero, so both leak:

```cpp
#include <cstdio>
#include <memory>
#include <string>
#include <unordered_map>

struct Function;

struct Scope {
    std::unordered_map<std::string, std::shared_ptr<Function>> vars;
};

struct Function {
    std::shared_ptr<Scope> closure;          // a closure that owns the scope it was defined in
};

int main() {
    std::weak_ptr<Scope> observer;
    {
        auto scope = std::make_shared<Scope>();
        scope->vars["f"] = std::make_shared<Function>(Function{scope});   // scope -> f -> scope
        observer = scope;
    }                                        // the last owner outside the cycle is gone
    std::printf("scope still alive after its last owner left: %s\n", observer.expired() ? "no" : "yes");
}
// Output: scope still alive after its last owner left: yes
```

Every global function in the language would form such a cycle with the global scope. The interpreter above avoids reference counting for scopes entirely: it owns every scope in an *arena* (`arena_`, a vector of `unique_ptr<Environment>`), and functions and child scopes refer to scopes with plain pointers. Everything is freed together when the interpreter is destroyed. There are no cycles of ownership, and no leaks.

The price is that scopes are never freed *during* a run: every block execution and every call adds one. That is fine for scripts and tests, but not for a long-running loop. Real language runtimes solve the problem with a garbage collector: tracing collectors (mark and sweep) find unreachable cycles directly, and CPython combines reference counting with a cycle detector.

The recursion limit is set by measurement, not intuition. Each interpreted call nests several C++ frames (`call`, `execute`, `std::visit`, lambdas, `evaluate`). Comparing the address of a local variable at successive depths gave 4,128 bytes of C++ stack per interpreted call in an unoptimized Clang build, and 1,440 bytes at `-O2`. A first version with a limit of 1,000 crashed the unoptimized Windows build with `STATUS_STACK_OVERFLOW` (`0xC00000FD`) before reaching its own limit, because the main thread's stack on Windows is 1 MB. 200 levels fit with room to spare. Fixing this properly means not recursing in C++ for each interpreted call.

### Q3: How do real interpreters get faster than a tree-walker?

This interpreter favors clarity: it walks the syntax tree, looks every variable up by name in a chain of hash maps, and implements `return` with an exception, so every function return pays for a throw (microseconds; see the Design Patterns topic on `std::expected` pipelines). The standard techniques to speed it up, roughly in order of payoff:

| Technique | Removes |
| --- | --- |
| a resolver pass that turns each variable reference into (depth, slot) | hash lookups and string comparisons at run time |
| `return`, `break` and `continue` as status codes instead of exceptions | the cost of a throw per return |
| compiling to bytecode for a stack- or register-based virtual machine | recursion in the evaluator, and cache misses from chasing tree pointers |
| compact values (NaN-boxing or tagged pointers) | the size and branching of `std::variant` |
| a garbage-collected heap for closures and scopes | the arena's growth, and reference-counting overhead |
| a JIT compiler | interpretation itself, for hot code |

A bytecode VM also solves the stack problem: an interpreted call becomes a push onto the VM's own frame stack, whose depth is limited only by memory. Lua, CPython and most JavaScript engines start from that design.

---

## Notes

- Closures follow lexical scoping: a call's scope has the *defining* scope as its parent, and the function value keeps that scope alive.
- Reference-counted scopes plus closures form ownership cycles and leak. Use an arena (simple, frees at the end) or a garbage collector (frees cycles during the run).
- Implementing `return` with an exception is simple but costs a throw per call. Status codes or a bytecode VM avoid it.
- Measure the C++ stack used per interpreted call and set the recursion limit from it. Recursive evaluators crash long before memory runs out.
- Parse calls as a postfix step after primary expressions, so that calling a returned function (`f()()`) works.
