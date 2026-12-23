# Modernize a legacy program, part 2: replace raw ownership, macros and fixed-size strings

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++14  
**Reference:** <https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#s-resource>  

---

## Topic Overview

Part 1 put `ledger` under a golden-master test without changing its behavior. Since then the build has moved from C++03 to C++14, following the topic on raising the `-std` level: the legacy code compiled unchanged, with deprecation warnings. This part rewrites the program's internals in C++14. Each change below was its own commit, and the golden master ran after each one:

1. **Ownership.** `std::map<std::string, Account*>`, the destructor that deleted the accounts, and `std::auto_ptr` became `std::map<std::string, std::unique_ptr<Account>>` and `std::make_unique`. `Ledger` no longer declares a destructor: the Rule of Zero.
2. **Constants.** The `#define` constants became `constexpr` variables in an unnamed namespace, and the `ERR_` codes became an `enum class Status`.
3. **Names and messages.** The `char m_name[16]` filled by `strncpy` became a `std::string`. The `char*` error buffer filled by `strcpy` and `sprintf` became a `std::string&`.
4. **Mechanical C++11 updates**, the kind clang-tidy's `modernize-*` checks make automatically: `override` and `final`, `nullptr`, range-based `for`, `using Account::Account` to inherit the constructor, `static_cast` instead of C-style casts, and `snprintf` instead of `sprintf`.

Two things are deliberately left alone. The `sscanf` parsing and the `snprintf` report formatting are part 3's job. `std::bind2nd` is valid C++14, so it stays until the standard moves past it, and part 3 shows what happens then.

---

## Self-Assessment

### Q1: Rewrite the internals and keep the output identical

The test at the bottom is byte-for-byte the one from part 1: same input, same approved text, same comparison. Only the code above it changed:

<!-- compile: flags -std=c++14 -->
```cpp
// ledger.cpp after part 2, C++14: owners are std::unique_ptr, constants are constexpr,
// names and messages are std::string. Parsing and formatting are still C-style (part 3).
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int report_name_width = 15;          // the report shows at most 15 characters of a name
constexpr double overdraft_limit = 100.0;
constexpr double monthly_fee = 5.0;
constexpr double savings_rate = 0.02;

enum class Status { ok, syntax, no_account, funds };

}  // namespace

class Account {
public:
    Account(std::string name, double balance) : m_name(std::move(name)), m_balance(balance) {}
    virtual ~Account() = default;
    const std::string& name() const { return m_name; }
    double balance() const { return m_balance; }
    void deposit(double amount) { m_balance += amount; }
    void withdraw(double amount) { m_balance -= amount; }
    virtual bool can_withdraw(double amount) const = 0;
    virtual void month_end() = 0;
    virtual const char* kind() const = 0;
private:
    std::string m_name;
protected:
    double m_balance;
};

class Checking final : public Account {
public:
    using Account::Account;
    bool can_withdraw(double amount) const override { return m_balance + overdraft_limit >= amount; }
    void month_end() override { if (m_balance < 0) m_balance -= monthly_fee; }
    const char* kind() const override { return "checking"; }
};

class Savings final : public Account {
public:
    using Account::Account;
    bool can_withdraw(double amount) const override { return m_balance >= amount; }
    void month_end() override { m_balance += m_balance * savings_rate / 12; }
    const char* kind() const override { return "savings"; }
};

class Ledger {
public:
    Status apply(const std::string& line, std::string& error);
    void report(std::ostream& out) const;
private:
    Account* find(const std::string& name) const {        // non-owning result
        auto it = m_accounts.find(name);
        return it == m_accounts.end() ? nullptr : it->second.get();
    }
    std::map<std::string, std::unique_ptr<Account>> m_accounts;
};

Status Ledger::apply(const std::string& line, std::string& error) {
    char cmd[16], kind[16], a[64], b[64];
    double amount;
    const char* text = line.c_str();
    if (std::sscanf(text, "%15s", cmd) != 1) { error = "empty command"; return Status::syntax; }
    const std::string command = cmd;
    if (command == "OPEN") {
        if (std::sscanf(text, "%*s %15s %63s %lf", kind, a, &amount) != 3) {
            error = "usage: OPEN kind name amount";
            return Status::syntax;
        }
        const std::string type = kind;
        std::unique_ptr<Account> acc;
        if (type == "checking") acc = std::make_unique<Checking>(a, amount);
        else if (type == "savings") acc = std::make_unique<Savings>(a, amount);
        else { error = "unknown account kind '" + type + "'"; return Status::syntax; }
        m_accounts[a] = std::move(acc);            // still replaces a same-named account, but frees it
        return Status::ok;
    }
    if (command == "DEPOSIT" || command == "WITHDRAW") {
        if (std::sscanf(text, "%*s %63s %lf", a, &amount) != 2) {
            error = "usage: " + command + " name amount";
            return Status::syntax;
        }
        Account* acc = find(a);
        if (!acc) { error = "no account '" + std::string(a) + "'"; return Status::no_account; }
        if (command == "DEPOSIT") { acc->deposit(amount); return Status::ok; }
        if (!acc->can_withdraw(amount)) { error = "insufficient funds in '" + std::string(a) + "'"; return Status::funds; }
        acc->withdraw(amount);
        return Status::ok;
    }
    if (command == "TRANSFER") {
        if (std::sscanf(text, "%*s %63s %63s %lf", a, b, &amount) != 3) {
            error = "usage: TRANSFER from to amount";
            return Status::syntax;
        }
        Account* from = find(a);
        Account* to = find(b);
        if (!from || !to) { error = "no account '" + std::string(from ? b : a) + "'"; return Status::no_account; }
        if (!from->can_withdraw(amount)) { error = "insufficient funds in '" + std::string(a) + "'"; return Status::funds; }
        from->withdraw(amount);
        to->deposit(amount);
        return Status::ok;
    }
    if (command == "MONTH-END") {
        for (auto& entry : m_accounts) entry.second->month_end();
        return Status::ok;
    }
    error = "unknown command '" + command + "'";
    return Status::syntax;
}

void Ledger::report(std::ostream& out) const {
    std::vector<const Account*> sorted;
    std::vector<double> balances;
    for (const auto& entry : m_accounts) {
        sorted.push_back(entry.second.get());
        balances.push_back(entry.second->balance());
    }
    std::sort(sorted.begin(), sorted.end(),
              [](const Account* x, const Account* y) { return x->balance() > y->balance(); });
    std::time_t now = std::time(nullptr);
    out << "Ledger report, generated " << std::ctime(&now);  // ctime ends with '\n'
    char line[128];
    double total = 0;
    for (const Account* acc : sorted) {
        std::snprintf(line, sizeof line, "  %-*.*s %-8s %10.2f\n", report_name_width, report_name_width,
                      acc->name().c_str(), acc->kind(), acc->balance());
        out << line;
        total += acc->balance();
    }
    const int overdrawn = static_cast<int>(std::count_if(balances.begin(), balances.end(),
                                                         std::bind2nd(std::less<double>(), 0.0)));
    std::snprintf(line, sizeof line, "  %d accounts, %d overdrawn, total %.2f\n",
                  static_cast<int>(sorted.size()), overdrawn, total);
    out << line;
}

// Was main(): read commands from cin, report to cout.
int process(std::istream& in, std::ostream& out) {
    Ledger ledger;
    std::string line, error;
    int line_no = 0, failures = 0;
    while (std::getline(in, line)) {
        ++line_no;
        if (line.empty()) continue;
        if (ledger.apply(line, error) != Status::ok) {
            out << "line " << line_no << ": " << error << "\n";
            ++failures;
        }
    }
    ledger.report(out);
    return failures == 0 ? 0 : 1;
}

// ---- golden-master test, written in C++03 so that the legacy build compiles it too ----

const char* const input =
    "OPEN checking alice 120.00\n"
    "OPEN savings bob 1000\n"
    "OPEN checking carol 0\n"
    "DEPOSIT alice 30.50\n"
    "WITHDRAW carol 80\n"
    "WITHDRAW carol 50\n"
    "TRANSFER bob alice 250\n"
    "WITHDRAW dave 10\n"
    "TRANSFER alice dave 5\n"
    "TRANSFER carol bob 50\n"
    "OPEN premium erin 10\n"
    "REFUND alice 5\n"
    "DEPOSIT alice\n"
    "OPEN savings frank\n"
    "TRANSFER bob\n"
    "   \n"
    "\n"
    "MONTH-END\n"
    // Edge cases. The approved output records what the code does today.
    "OPEN savings international_sales 500\n"
    "OPEN savings international_support 700\n"
    "OPEN checking alice 10\n"
    "DEPOSIT bob -2000\n";

const char* const approved =
    "line 6: insufficient funds in 'carol'\n"
    "line 8: no account 'dave'\n"
    "line 9: no account 'dave'\n"
    "line 10: insufficient funds in 'carol'\n"
    "line 11: unknown account kind 'premium'\n"
    "line 12: unknown command 'REFUND'\n"
    "line 13: usage: DEPOSIT name amount\n"
    "line 14: usage: OPEN kind name amount\n"
    "line 15: usage: TRANSFER from to amount\n"
    "line 16: empty command\n"
    "Ledger report, generated <time>\n"
    "  international_s savings      700.00\n"
    "  international_s savings      500.00\n"
    "  alice           checking      10.00\n"
    "  carol           checking     -85.00\n"
    "  bob             savings    -1248.75\n"
    "  5 accounts, 2 overdrawn, total -123.75\n";

// Replace what legitimately changes between runs, so the comparison is exact.
std::string scrub(std::string text) {
    const std::string marker = "generated ";
    std::string::size_type at = text.find(marker);
    if (at != std::string::npos) {
        std::string::size_type from = at + marker.size();
        text.replace(from, text.find('\n', from) - from, "<time>");
    }
    return text;
}

int main() {
    std::istringstream in(input);
    std::ostringstream out;
    process(in, out);
    const std::string actual = scrub(out.str());
    std::cout << actual;
    if (actual == approved) {
        std::cout << "golden master: PASS\n";
        return 0;
    }
    std::istringstream got(actual), want(approved);
    std::string g, w;
    for (int n = 1; ; ++n) {
        bool more_got = !std::getline(got, g).fail();
        bool more_want = !std::getline(want, w).fail();
        if (!more_got && !more_want) break;
        if (!more_got) g = "<missing>";
        if (!more_want) w = "<missing>";
        if (g != w) {
            std::cout << "golden master: FAIL at line " << n << "\n  approved: " << w
                      << "\n  actual:   " << g << "\n";
            break;
        }
    }
    return 1;
}
// Output:
// line 6: insufficient funds in 'carol'
// line 8: no account 'dave'
// line 9: no account 'dave'
// line 10: insufficient funds in 'carol'
// line 11: unknown account kind 'premium'
// line 12: unknown command 'REFUND'
// line 13: usage: DEPOSIT name amount
// line 14: usage: OPEN kind name amount
// line 15: usage: TRANSFER from to amount
// line 16: empty command
// Ledger report, generated <time>
//   international_s savings      700.00
//   international_s savings      500.00
//   alice           checking      10.00
//   carol           checking     -85.00
//   bob             savings    -1248.75
//   5 accounts, 2 overdrawn, total -123.75
// golden master: PASS
```

What changed, and what didn't:

- **Accounts are owned by the map.** `find` still returns a raw pointer, and that is fine: a raw pointer that doesn't own its object is the normal way to refer to one (Core Guidelines R.3). Ownership is expressed by `std::unique_ptr` alone.
- **`Status` replaced the `ERR_` integers.** An `enum class` doesn't convert to `int`, so `if (ledger.apply(...) != 0)` and other mixes with plain numbers no longer compile.
- **The messages are built by concatenation**, so there is no buffer size to get wrong. Part 1 had to document "room for 128 chars" in a comment.
- **The report still uses `snprintf` and a fixed buffer.** Realistic balances fit easily in 128 characters, but `%10.2f` sets only a minimum width: a balance of `1e300` prints more than 300 digits. `sprintf` would then write past the buffer. `snprintf` cuts the line short instead, and part 3 removes the buffer.

### Q2: Which bugs did the ownership change remove without changing the output?

Two of part 1's findings. B2, the leaked account: `m_accounts[a] = std::move(acc)` destroys the account it replaces. The visible behavior is the same, since the second `OPEN` still replaces Alice's account, so the golden master still passes. The leak is gone, though: with `-fsanitize=address,undefined` the test now passes with exit status 0 and prints nothing on `stderr`. A leak is invisible in the output, and the sanitizer job is what showed it was fixed.

B4, the missing copy operations. In part 1's code, this compiles:

<!-- compile: fragment: main appended to part 1's Ledger code -->
```cpp
int main() {
    char error[128];
    Ledger ledger;
    ledger.apply("OPEN checking alice 10", error);
    Ledger backup = ledger;          // compiles: the implicit copy copies the pointers
}
```

At the end of `main`, `backup` deletes Alice's account, and then `ledger` deletes it again. GCC's AddressSanitizer catches the first access to the freed object (some stack frames removed):

```text
==623==ERROR: AddressSanitizer: heap-use-after-free on address 0x503000000040 at pc 0x607f6d1ddca0 bp 0x7fff0d1bf980 sp 0x7fff0d1bf970
READ of size 8 at 0x503000000040 thread T0
    #0 0x607f6d1ddc9f in Ledger::~Ledger() /tmp/ledger.cpp:69
    #1 0x607f6d1dd216 in main /tmp/ledger.cpp:177

0x503000000040 is located 0 bytes inside of 32-byte region [0x503000000040,0x503000000060)
freed by thread T0 here:
    #0 0x7dae4bab6d07 in operator delete(void*) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:160
    #1 0x607f6d1ea6b7 in Checking::~Checking() /tmp/ledger.cpp:43

previously allocated by thread T0 here:
    #0 0x7dae4bab61e7 in operator new(unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:99
    #1 0x607f6d1dba97 in Ledger::apply(char const*, char*) /tmp/ledger.cpp:91
```

Line 69 is the `delete it->second` in `~Ledger`. The 8-byte read is the virtual destructor call reading the freed object's vtable pointer.

With `std::unique_ptr` members, the same `main` doesn't compile, so the bug can't come back. Clang 19 with the MSVC standard library reports it from inside `std::map`, though, not at `Ledger` (paths shortened):

```text
include\xmemory:732:76: error: call to implicitly-deleted copy constructor of 'std::pair<const std::basic_string<char>, std::unique_ptr<Account>>'
...
copy_modern.cpp:58:7: note: in instantiation of member function 'std::map<std::basic_string<char>, std::unique_ptr<Account>>::map' requested here
```

`std::map` declares its copy constructor whether or not the elements can be copied, and the error appears only when that constructor is instantiated. So `Ledger`'s implicit copy constructor is not deleted, and `std::is_copy_constructible<Ledger>::value` is even `true`. Generic code that checks the trait, such as a container choosing between copying and moving, gets the wrong answer. If that matters, or if you want the error to name `Ledger`, declare the copy operations deleted:

<!-- compile: fragment: members of class Ledger -->
```cpp
Ledger() = default;
Ledger(const Ledger&) = delete;
Ledger& operator=(const Ledger&) = delete;
Ledger(Ledger&&) = default;
Ledger& operator=(Ledger&&) = default;
```

That is no longer the pure Rule of Zero. Choose by how the class is used: the ledger is created once in `process`, so the program here leaves the declarations out.

### Q3: Why did replacing the name buffer break the golden master, and what fixed it?

`MAX_NAME` meant two things at once. It was the size of the `m_name` buffer, and through `strncpy`'s `MAX_NAME - 1` it also decided how many characters of a name the report shows. Replace the buffer with a `std::string` and the second meaning silently disappears. The first attempt kept the old format, `"  %-15s %-8s %10.2f\n"`, and the golden master failed:

```text
golden master: FAIL at line 12
  approved:   international_s savings      700.00
  actual:     international_support savings      700.00
```

`%-15s` sets a minimum width, not a maximum, so long names now pushed the other columns to the right. This is the test working as intended. A change that was meant to keep behavior didn't, and the test found it before review did.

Part 1 recorded the truncation as B1, a decision for later, so this refactoring must preserve it. The fix makes the hidden rule explicit: `report_name_width` is a named constant, and the format passes it as both the field width and the precision, `%-*.*s`. For strings, the precision is the maximum number of characters printed. Truncation now happens where it is visible, in the report, while the account keeps its full name. If B1 is ever fixed, the fix is a change to one constant.

That is the general case against `#define` constants: one name, one meaning, one type, one scope. A `constexpr` variable has a type, obeys namespaces, is visible in the debugger, and can't be redefined by a header included later. Converting the macros forced the question of what `MAX_NAME` actually meant. A mechanical conversion to `constexpr int max_name = 16;` would have kept the ambiguity and passed the test.

Exercise: `Status` has four values, but `process` only checks whether the result is `Status::ok`. Search for other uses, then decide what the error type should contain. Part 3 answers this with `std::expected`.

---

## Notes

- Make one kind of change per commit and run the golden master after each one. When it fails, the cause is in a small diff.
- `std::unique_ptr` in a container, with no user-declared destructor, removes the leak and the double delete at once. Non-owning raw pointers are still fine.
- A memory leak doesn't change the output, so only the sanitizer build shows it is gone. Keep that CI job.
- A member such as `std::map<K, std::unique_ptr<V>>` makes copying fail to compile, but the error points into the library, and `std::is_copy_constructible` still says `true`. Delete the copy operations explicitly when that matters.
- When a macro carries two meanings, split it into two named constants. The golden master shows when a refactoring dropped one of them.
