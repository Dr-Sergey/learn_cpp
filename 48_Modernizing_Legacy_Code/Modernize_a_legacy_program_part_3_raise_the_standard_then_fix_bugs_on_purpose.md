# Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose

**Category:** Modernizing Legacy Code  
**Standard:** C++17, C++20, C++23  
**Reference:** <https://en.cppreference.com/w/cpp/utility/format/spec>  

---

## Topic Overview

After part 2, `ledger` is C++14 with modern ownership, but it still parses with `sscanf` and formats with `snprintf`. This part finishes in two halves.

The first half modernizes without changing behavior, and the golden master from part 1 checks every step:

1. **Raise the standard one revision at a time**, from C++14 to C++17, C++20 and C++23, with a trial build at each step.
2. **Replace the C-style text handling:** `std::string_view` fields instead of `sscanf`, `std::from_chars` for amounts, `std::print` instead of `snprintf`, and `std::expected` instead of a status code plus an out-parameter.

The second half changes behavior on purpose. The bugs recorded in part 1 are fixed one at a time, and each fix updates the approved output in the same commit, where a reviewer can see exactly what changed for users.

---

## Self-Assessment

### Q1: Raise the standard and replace the C-style parsing and formatting

The trial build of part 2's code as C++17 fails with Clang 19 and the MSVC standard library:

```text
ledger.cpp:142:63: error: no member named 'bind2nd' in namespace 'std'
```

GCC 11 with libstdc++ compiles the same code as C++17 without a single warning. libstdc++ still provides the removed binders, and the MSVC library removes them from C++17 mode on. No compatibility warning predicted the failure either: library removals are outside what the compiler checks, which is why the trial build runs on every toolchain (see the topic on raising the `-std` level). The fix is valid in C++14 too, so it went in before the switch: `std::bind2nd(std::less<double>(), 0.0)` became `[](double b) { return b < 0.0; }`. With it, the C++17, C++20 and C++23 trial builds were clean, and the golden master passed in each.

Then the text handling. This is the program in C++23, with part 1's test unchanged at the bottom:

```cpp
// ledger.cpp after part 3, C++23: string_view tokens instead of sscanf, std::from_chars for
// amounts, std::print instead of snprintf, and errors returned as std::expected.
#include <algorithm>
#include <charconv>
#include <ctime>
#include <expected>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <print>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr int report_name_width = 15;          // the report shows at most 15 characters of a name
constexpr double overdraft_limit = 100.0;
constexpr double monthly_fee = 5.0;
constexpr double savings_rate = 0.02;

// Splits at the same characters as sscanf's %s, so the '\r' of a CRLF line still separates fields.
std::vector<std::string_view> split(std::string_view line) {
    constexpr std::string_view space = " \t\n\v\f\r";
    std::vector<std::string_view> fields;
    std::size_t pos = line.find_first_not_of(space);
    while (pos != std::string_view::npos) {
        const std::size_t end = std::min(line.find_first_of(space, pos), line.size());
        fields.push_back(line.substr(pos, end - pos));
        pos = line.find_first_not_of(space, end);
    }
    return fields;
}

// Like %lf, accepts a leading '+'. Unlike %lf, rejects trailing characters and hex.
std::optional<double> parse_amount(std::string_view text) {
    if (text.starts_with('+')) {
        text.remove_prefix(1);
        if (text.starts_with('-')) return std::nullopt;
    }
    double value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return value;
}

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
    virtual std::string_view kind() const = 0;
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
    std::string_view kind() const override { return "checking"; }
};

class Savings final : public Account {
public:
    using Account::Account;
    bool can_withdraw(double amount) const override { return m_balance >= amount; }
    void month_end() override { m_balance += m_balance * savings_rate / 12; }
    std::string_view kind() const override { return "savings"; }
};

class Ledger {
public:
    std::expected<void, std::string> apply(std::string_view line);
    void report(std::ostream& out) const;
private:
    Account* find(std::string_view name) const {        // non-owning result
        auto it = m_accounts.find(name);
        return it == m_accounts.end() ? nullptr : it->second.get();
    }
    std::map<std::string, std::unique_ptr<Account>, std::less<>> m_accounts;
};

std::expected<void, std::string> Ledger::apply(std::string_view line) {
    const std::vector<std::string_view> args = split(line);
    if (args.empty()) return std::unexpected("empty command");
    const std::string_view command = args[0];
    const auto amount_at = [&](std::size_t i) { return i < args.size() ? parse_amount(args[i]) : std::nullopt; };
    const auto usage = [&](std::string_view form) {
        return std::unexpected(std::format("usage: {} {}", command, form));
    };

    if (command == "OPEN") {
        const auto amount = amount_at(3);
        if (!amount) return usage("kind name amount");
        std::unique_ptr<Account> account;
        if (args[1] == "checking") account = std::make_unique<Checking>(std::string(args[2]), *amount);
        else if (args[1] == "savings") account = std::make_unique<Savings>(std::string(args[2]), *amount);
        else return std::unexpected(std::format("unknown account kind '{}'", args[1]));
        m_accounts[std::string(args[2])] = std::move(account);   // still replaces a same-named account
        return {};
    }
    if (command == "DEPOSIT" || command == "WITHDRAW") {
        const auto amount = amount_at(2);
        if (!amount) return usage("name amount");
        Account* account = find(args[1]);
        if (!account) return std::unexpected(std::format("no account '{}'", args[1]));
        if (command == "DEPOSIT") {
            account->deposit(*amount);
            return {};
        }
        if (!account->can_withdraw(*amount)) return std::unexpected(std::format("insufficient funds in '{}'", args[1]));
        account->withdraw(*amount);
        return {};
    }
    if (command == "TRANSFER") {
        const auto amount = amount_at(3);
        if (!amount) return usage("from to amount");
        Account* from = find(args[1]);
        Account* to = find(args[2]);
        if (!from || !to) return std::unexpected(std::format("no account '{}'", from ? args[2] : args[1]));
        if (!from->can_withdraw(*amount)) return std::unexpected(std::format("insufficient funds in '{}'", args[1]));
        from->withdraw(*amount);
        to->deposit(*amount);
        return {};
    }
    if (command == "MONTH-END") {
        for (auto& [name, account] : m_accounts) account->month_end();
        return {};
    }
    return std::unexpected(std::format("unknown command '{}'", command));
}

void Ledger::report(std::ostream& out) const {
    std::vector<const Account*> sorted;
    for (const auto& [name, account] : m_accounts) sorted.push_back(account.get());
    std::ranges::sort(sorted, std::greater{}, &Account::balance);
    const std::time_t now = std::time(nullptr);
    out << "Ledger report, generated " << std::ctime(&now);  // ctime ends with '\n'
    double total = 0;
    for (const Account* account : sorted) {
        std::print(out, "  {:<{}.{}} {:<8} {:10.2f}\n", account->name(), report_name_width,
                   report_name_width, account->kind(), account->balance());
        total += account->balance();
    }
    const auto overdrawn = std::ranges::count_if(sorted, [](const Account* a) { return a->balance() < 0; });
    std::print(out, "  {} accounts, {} overdrawn, total {:.2f}\n", sorted.size(), overdrawn, total);
}

// Was main(): read commands from cin, report to cout.
int process(std::istream& in, std::ostream& out) {
    Ledger ledger;
    std::string line;
    int line_no = 0, failures = 0;
    while (std::getline(in, line)) {
        ++line_no;
        if (line.empty()) continue;
        if (auto result = ledger.apply(line); !result) {
            std::print(out, "line {}: {}\n", line_no, result.error());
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

The details that keep the output identical:

- **`split` uses the whitespace set of `%s`.** `sscanf` separates fields at any character for which `isspace` is true. Splitting only at `' '` would make a tab-separated line fail, and a file with Windows line endings read on Linux would put `'\r'` at the end of every amount.
- **Each format specification was translated, not rewritten.** Strings are the trap: `printf` right-aligns everything by default, while `std::format` left-aligns strings and right-aligns numbers. `%8s` therefore becomes `{:>8}`, not `{:8}`.

| `printf` | `std::format` |
| --- | --- |
| `%-*.*s` with 15, 15 | `{:<{}.{}}` with 15, 15: precision cuts a string to 15 characters |
| `%-8s` | `{:<8}` |
| `%10.2f` | `{:10.2f}` |
| `%.2f` | `{:.2f}` |
| `%d` | `{}` |

- **`Status` is gone.** A search showed that no caller ever distinguished `funds` from `no_account`. `process` only asked whether the call succeeded. `std::expected<void, std::string>` says exactly that: success, or a message.
- **The map has a transparent comparator, `std::less<>`,** so `find(std::string_view)` looks up a name without building a `std::string` first.
- **`ctime` stays.** The test scrubs the time, so it cannot check a replacement. Replacing it is safe only after the clock becomes a parameter and the header gets its own test.

### Q2: The golden master passes. Does that prove the new parser is equivalent?

No. A golden master checks only the inputs it contains, and its input has no odd amounts such as `12abc`. To compare two implementations of the same function, run both on the same inputs and print where they disagree. This is differential testing:

```cpp
#include <charconv>
#include <cstdio>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>

// The old code: what sscanf's %lf made of the amount field.
std::optional<double> legacy_amount(const std::string& field) {
    double value = 0;
    if (std::sscanf(field.c_str(), "%lf", &value) != 1) return std::nullopt;
    return value;
}

// The new code, copied from the program above.
std::optional<double> parse_amount(std::string_view text) {
    if (text.starts_with('+')) {
        text.remove_prefix(1);
        if (text.starts_with('-')) return std::nullopt;
    }
    double value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return value;
}

std::string show(std::optional<double> value) {
    return value ? std::format("{}", *value) : "rejected";
}

int main() {
    const std::string_view fields[] = {"250",  "30.50", "+5",   "-2000", "1e3", ".5",
                                       "12abc", "1,5",  "0x1A", "+-5",   "inf", "nan"};
    std::println("{:<7} {:<10} {}", "field", "%lf", "new parser");
    for (std::string_view field : fields) {
        const std::string before = show(legacy_amount(std::string(field)));
        const std::string after = show(parse_amount(field));
        std::println("{:<7} {:<10} {}", field, before,
                     before == after ? after : std::format("{:<10} <- differs", after));
    }
}
// Output:
// field   %lf        new parser
// 250     250        250
// 30.50   30.5       30.5
// +5      5          5
// -2000   -2000      -2000
// 1e3     1000       1000
// .5      0.5        0.5
// 12abc   12         rejected   <- differs
// 1,5     1          rejected   <- differs
// 0x1A    26         rejected   <- differs
// +-5     rejected   rejected
// inf     inf        inf
// nan     nan        nan
```

Three fields differ, all of them malformed. `%lf` reads as much of a number as it can and ignores the rest, so `12abc` meant 12 and `1,5` meant 1, which was surely never what the user intended. It also reads C99 hexadecimal floats, so `0x1A` meant 26. The new parser rejects all three with a usage error. That is a behavior change, accepted on purpose and noted in the release notes. The leading `+`, which `%lf` accepted, is still accepted, so valid input that worked before still works.

The table also shows what both parsers accept: `inf` and `nan`. A deposit of `inf` makes a balance infinite, and every report after it is useless. That is a new finding, B5, for Q3.

The fields in the table were chosen by hand from the grammar of `%lf`. For larger rewrites, feed both implementations the same generated inputs from a fuzzer or recorded production inputs, and stop at the first disagreement (see the topics on fuzzing).

### Q3: Fix the recorded bugs as deliberate, reviewed changes

The findings and what happens to each:

| Finding | Decision |
| --- | --- |
| B1: report names cut to 15 characters | Keep. A downstream script parses the fixed-width report, so the cut stays, now in one named constant. |
| B2: `OPEN` with an existing name replaces the account | Fix: reject it. Part 2 already removed the leak. |
| B3: negative amounts are accepted | Fix: amounts must be positive, and an opening balance zero or more. |
| B4: copying a `Ledger` deletes accounts twice | Fixed in part 2: a copy no longer compiles. |
| B5: `inf` and `nan` are accepted | Fix: amounts must be finite. |

The code change is a few lines in `Ledger::apply`. `std::isfinite` comes from `<cmath>`:

<!-- compile: fragment: changes to Ledger::apply from Q1 -->
```cpp
// OPEN, after its amount is parsed:
if (!std::isfinite(*amount) || *amount < 0) return std::unexpected("opening balance must be zero or a positive number");
if (m_accounts.contains(args[2])) return std::unexpected(std::format("account '{}' already exists", args[2]));

// DEPOSIT, WITHDRAW and TRANSFER, after their amounts are parsed:
if (!std::isfinite(*amount) || *amount <= 0) return std::unexpected("amount must be a positive number");
```

The test gets one new input line, `"DEPOSIT carol inf\n"`, so B5 has a regression test. Then the test runs before anyone touches the approved text. It fails, and that is expected:

```text
golden master: FAIL at line 11
  approved: Ledger report, generated <time>
  actual:   line 21: account 'alice' already exists
```

The first difference only says where to look. Read the whole new output, check every changed line against the decisions in the table, and replace the approved text:

<!-- compile: fragment: replaces the approved text in the test -->
```cpp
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
    "line 21: account 'alice' already exists\n"
    "line 22: amount must be a positive number\n"
    "line 23: amount must be a positive number\n"
    "Ledger report, generated <time>\n"
    "  bob             savings      751.25\n"
    "  international_s savings      700.00\n"
    "  international_s savings      500.00\n"
    "  alice           checking     400.50\n"
    "  carol           checking     -85.00\n"
    "  5 accounts, 1 overdrawn, total 2266.75\n";
```

Each change in the diff has a reason a reviewer can check. Lines 21, 22 and 23 are now errors, so Alice keeps her `400.50` and Bob keeps `751.25`, which includes the month's interest. The overdrawn count drops to 1 and the total becomes `2266.75`. The 15-character names are unchanged, as decided. If the approved text changed in any way the table doesn't explain, the fix would have a side effect, and the review would catch it.

Where a production version would go next:

- **Money as integer cents.** `double` cannot represent most decimal amounts exactly, and interest on large balances will eventually round differently from what an accountant expects. The switch changes output, so it is another deliberate change with a reviewed update to the approved text.
- **Split the program into a library and a small `main`**, and unit-test `Ledger` directly. Keep the golden master as the end-to-end test.
- **Make the clock a parameter** and replace `ctime` with `<chrono>` formatting, tested with a fixed time.

---

## Notes

- Raise the standard one revision at a time. A trial build on every toolchain finds library removals such as `std::bind2nd`, which no compiler warning predicts.
- When translating `printf` formats to `std::format`, remember that `std::format` left-aligns strings by default. Translate each specification and let the golden master confirm it.
- A passing golden master covers only its input. When you replace a parser or another function with a large input space, compare the old and new versions directly with a differential test.
- Fix bugs only after the modernization is done, one finding at a time. Update the approved output in the same commit, and check every changed line against the reason for the fix.
- Not every recorded oddity is a bug. Decide each one, record the decision, and pin the behavior you keep.
