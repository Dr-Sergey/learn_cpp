# Modernize a legacy program, part 1: pin its behavior with a golden-master test

**Category:** Modernizing Legacy Code  
**Standard:** C++03  
**Reference:** <https://en.wikipedia.org/wiki/Characterization_test>  

---

## Topic Overview

This project modernizes `ledger`, a small command-line program written in C++03 around 2005. It reads commands such as `OPEN checking alice 120.00` and `TRANSFER bob alice 250`, prints an error for each bad line, and ends with a balance report. Its code is typical of its age:

- raw owning pointers, a hand-written destructor and `std::auto_ptr`
- `#define` constants and `#define` error codes
- fixed-size `char` arrays filled by `strncpy`, `sscanf` and `sprintf`
- errors returned as an `int` plus a `char*` out-parameter
- `std::bind2nd`, which C++17 removed

The rule for all three parts: **modernization changes how the code is written, never what it does.** Every step must leave the output byte-for-byte identical, and a golden-master test proves it. A golden-master test, also called a characterization test, records what the program does today and fails when that changes. Bugs found along the way are recorded and pinned by the test, not fixed. Part 3 fixes them one at a time, each as a deliberate change that updates the recorded output.

The three parts:

1. **Pin the behavior** (this part): put the program under a golden-master test with the smallest possible edits, and probe its edge cases.
2. **Ownership, constants and names**: `std::unique_ptr` instead of raw owners, `constexpr` instead of macros, `std::string` instead of `char` arrays.
3. **Raise the standard, then fix bugs on purpose**: move from C++14 to C++23 one revision at a time, replace the C-style parsing and formatting, then fix the recorded bugs.

The code in this part is C++03. It was checked with `g++ -std=c++03 -Wall -Wextra -pedantic`. The examples here are built with `-std=c++14` because the MSVC standard library supports no older mode.

---

## Self-Assessment

### Q1: Put the program under a golden-master test

Before a test exists, the only safe edits are those the compiler checks for you. Two were needed. `Ledger::report()` wrote to `std::cout`, and now takes the stream as a parameter. `main` read `std::cin` in a loop. The loop moved into `process(std::istream&, std::ostream&)`, and the program's `main` became one line:

<!-- compile: fragment: the production main, replaced by the test's main below -->
```cpp
int main() { return process(std::cin, std::cout); }
```

If a call to the old `report()` had been missed, the build would fail. Michael Feathers calls this *leaning on the compiler*. Nothing else in the program changed. The test feeds a fixed input through `process` with string streams and compares the output with the approved text:

<!-- compile: flags -std=c++14 -->
```cpp
// ledger.cpp: account ledger from 2005, C++03. The only change so far: process()
// and Ledger::report() take stream parameters instead of reading cin and writing cout.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#define MAX_NAME 16
#define OVERDRAFT_LIMIT 100.0
#define MONTHLY_FEE 5.0
#define SAVINGS_RATE 0.02
#define ERR_OK 0
#define ERR_SYNTAX 1
#define ERR_NO_ACCOUNT 2
#define ERR_FUNDS 3

class Account {
public:
    Account(const char* name, double balance) : m_balance(balance) {
        strncpy(m_name, name, MAX_NAME - 1);
        m_name[MAX_NAME - 1] = '\0';
    }
    virtual ~Account() {}
    const char* name() const { return m_name; }
    double balance() const { return m_balance; }
    void deposit(double amount) { m_balance += amount; }
    void withdraw(double amount) { m_balance -= amount; }
    virtual bool can_withdraw(double amount) const = 0;
    virtual void month_end() = 0;
    virtual const char* kind() const = 0;
protected:
    char m_name[MAX_NAME];
    double m_balance;
};

class Checking : public Account {
public:
    Checking(const char* name, double balance) : Account(name, balance) {}
    bool can_withdraw(double amount) const { return m_balance + OVERDRAFT_LIMIT >= amount; }
    void month_end() { if (m_balance < 0) m_balance -= MONTHLY_FEE; }
    const char* kind() const { return "checking"; }
};

class Savings : public Account {
public:
    Savings(const char* name, double balance) : Account(name, balance) {}
    bool can_withdraw(double amount) const { return m_balance >= amount; }
    void month_end() { m_balance += m_balance * SAVINGS_RATE / 12; }
    const char* kind() const { return "savings"; }
};

typedef std::map<std::string, Account*> AccountMap;

struct ByBalanceDesc {
    bool operator()(const Account* a, const Account* b) const { return a->balance() > b->balance(); }
};

class Ledger {
public:
    ~Ledger() {
        for (AccountMap::iterator it = m_accounts.begin(); it != m_accounts.end(); ++it)
            delete it->second;
    }
    int apply(const char* line, char* error);       // error: room for 128 chars
    void report(std::ostream& out) const;
private:
    Account* find(const char* name) {
        AccountMap::iterator it = m_accounts.find(name);
        return it == m_accounts.end() ? NULL : it->second;
    }
    AccountMap m_accounts;
};

int Ledger::apply(const char* line, char* error) {
    char cmd[16], kind[16], a[64], b[64];
    double amount;
    if (sscanf(line, "%15s", cmd) != 1) { strcpy(error, "empty command"); return ERR_SYNTAX; }
    if (strcmp(cmd, "OPEN") == 0) {
        if (sscanf(line, "%*s %15s %63s %lf", kind, a, &amount) != 3) {
            strcpy(error, "usage: OPEN kind name amount");
            return ERR_SYNTAX;
        }
        std::auto_ptr<Account> acc;
        if (strcmp(kind, "checking") == 0) acc.reset(new Checking(a, amount));
        else if (strcmp(kind, "savings") == 0) acc.reset(new Savings(a, amount));
        else { sprintf(error, "unknown account kind '%s'", kind); return ERR_SYNTAX; }
        m_accounts[a] = acc.release();
        return ERR_OK;
    }
    if (strcmp(cmd, "DEPOSIT") == 0 || strcmp(cmd, "WITHDRAW") == 0) {
        if (sscanf(line, "%*s %63s %lf", a, &amount) != 2) {
            sprintf(error, "usage: %s name amount", cmd);
            return ERR_SYNTAX;
        }
        Account* acc = find(a);
        if (acc == NULL) { sprintf(error, "no account '%s'", a); return ERR_NO_ACCOUNT; }
        if (cmd[0] == 'D') { acc->deposit(amount); return ERR_OK; }
        if (!acc->can_withdraw(amount)) { sprintf(error, "insufficient funds in '%s'", a); return ERR_FUNDS; }
        acc->withdraw(amount);
        return ERR_OK;
    }
    if (strcmp(cmd, "TRANSFER") == 0) {
        if (sscanf(line, "%*s %63s %63s %lf", a, b, &amount) != 3) {
            strcpy(error, "usage: TRANSFER from to amount");
            return ERR_SYNTAX;
        }
        Account* from = find(a);
        Account* to = find(b);
        if (from == NULL || to == NULL) { sprintf(error, "no account '%s'", from ? b : a); return ERR_NO_ACCOUNT; }
        if (!from->can_withdraw(amount)) { sprintf(error, "insufficient funds in '%s'", a); return ERR_FUNDS; }
        from->withdraw(amount);
        to->deposit(amount);
        return ERR_OK;
    }
    if (strcmp(cmd, "MONTH-END") == 0) {
        for (AccountMap::iterator it = m_accounts.begin(); it != m_accounts.end(); ++it)
            it->second->month_end();
        return ERR_OK;
    }
    sprintf(error, "unknown command '%s'", cmd);
    return ERR_SYNTAX;
}

void Ledger::report(std::ostream& out) const {
    std::vector<Account*> sorted;
    std::vector<double> balances;
    for (AccountMap::const_iterator it = m_accounts.begin(); it != m_accounts.end(); ++it) {
        sorted.push_back(it->second);
        balances.push_back(it->second->balance());
    }
    std::sort(sorted.begin(), sorted.end(), ByBalanceDesc());
    time_t now = time(NULL);
    out << "Ledger report, generated " << ctime(&now);       // ctime ends with '\n'
    char line[128];
    double total = 0;
    for (size_t i = 0; i < sorted.size(); ++i) {
        sprintf(line, "  %-15s %-8s %10.2f\n", sorted[i]->name(), sorted[i]->kind(), sorted[i]->balance());
        out << line;
        total += sorted[i]->balance();
    }
    int overdrawn = (int)std::count_if(balances.begin(), balances.end(),
                                       std::bind2nd(std::less<double>(), 0.0));
    sprintf(line, "  %d accounts, %d overdrawn, total %.2f\n", (int)sorted.size(), overdrawn, total);
    out << line;
}

// Was main(): read commands from cin, report to cout.
int process(std::istream& in, std::ostream& out) {
    Ledger ledger;
    std::string line;
    char error[128];
    int line_no = 0, failures = 0;
    while (std::getline(in, line)) {
        ++line_no;
        if (line.empty()) continue;
        if (ledger.apply(line.c_str(), error) != ERR_OK) {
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

The approved text was produced by running the program once and reading every line before pasting it into the test. It records what the program *does*, not what it should do. That is why it contains two accounts both shown as `international_s`, and a savings account with a balance of `-1248.75`. Q3 explains those lines.

The input reaches every `return` statement in `apply`, both account types, a blank line, a line of spaces and the month-end processing. A golden master is only as good as its input, and the code is the checklist: list the branches, write an input line for each, and use a line-coverage report (see the testing topic on code coverage) to find the ones you missed. The test is written in C++03, like the code, so the legacy build can run it before any modernization starts.

### Q2: Why does the test scrub the timestamp, and what else makes a golden master unreliable?

The report header contains the current time, so two runs never produce the same text. `scrub` replaces the time with `<time>` before comparing. The comparison of everything else stays exact, character by character. That is the point of a golden master: it catches changes nobody thought to assert, such as a column one character wider.

Scrubbing has a cost: the scrubbed text is no longer tested. If the format of the time matters, give it a separate test. Make the clock a parameter, which is another compiler-checked edit, and compare the header for a fixed time.

The timestamp is the obvious source of variation. Others are easier to miss:

- **Iteration order that the program doesn't control:** `std::unordered_map`, a `std::map` keyed by pointers, or a directory listing. The ledger uses a `std::map` keyed by name, so its order is fixed.
- **The order of equal elements after `std::sort`**, which is unspecified. It is the same on every run with one standard library, but can differ with another. The input has no two equal balances.
- **Addresses, thread scheduling, the locale** (a decimal comma), the time zone and environment variables.

Each of these makes a test fail sometimes, and a test that fails sometimes soon gets ignored. Make the output deterministic by scrubbing, by sorting, or by fixing the input, until repeated runs on every platform agree.

The approved text lives next to the test in version control. A change to it is a change to the program's specified behavior, and deserves the same review as code. When the test fails, it prints the first differing line, as part 2 shows. For large outputs, write the actual text to a file and compare it with a diff tool. The Approval Tests library automates that workflow (see the testing topic on it).

### Q3: What did the edge cases reveal, and why are they recorded instead of fixed?

The last four input lines probe the edges, and their output looks wrong. The approved text keeps it that way, and a list records what was found:

- **B1: names longer than 15 characters are cut.** `international_sales` and `international_support` are different accounts, but the report shows both as `international_s`. The constructor copies at most `MAX_NAME - 1` characters.
- **B2: `OPEN` with an existing name replaces the account.** Alice had `400.50` after the deposit and the transfer. The second `OPEN checking alice 10` silently replaced her account, and the report shows `10.00`.
- **B3: amounts can be negative.** `DEPOSIT bob -2000` is accepted and works as a withdrawal that skips `can_withdraw`, so a savings account ends at `-1248.75`.

Some problems don't show in the output at all. Built with GCC's sanitizers, the same test reports a leak:

```text
$ g++ -std=c++03 -g -fsanitize=address,undefined ledger.cpp -o ledger && ./ledger > /dev/null
==521==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #0 0x75f2b7cb61e7 in operator new(unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:99
    #1 0x5ff0619fee10 in Ledger::apply(char const*, char*) /tmp/ledger.cpp:91
    #2 0x5ff061a01654 in process(std::istream&, std::ostream&) /tmp/ledger.cpp:163
    #3 0x5ff061a025be in main /tmp/ledger.cpp:232

SUMMARY: AddressSanitizer: 32 byte(s) leaked in 1 allocation(s).
$ echo $?
1
```

Line 91 is the `new Checking` in `OPEN`. B2 is worse than it looked: `m_accounts[a] = acc.release()` overwrites the pointer to Alice's first account, which is never deleted. LeakSanitizer also makes the process exit with status 1, so a CI job that runs the golden master under the sanitizers fails until the leak is fixed. That job is worth having from the start.

Reading the code finds one more:

- **B4: copying a `Ledger` would delete every account twice.** `Ledger` has a destructor that deletes its accounts, but no copy constructor and no copy assignment, which breaks the Rule of Three. Nothing copies a `Ledger` today. Part 2 shows what happens if something does.

Why not fix them now?

- **A fix changes the output, so the golden master fails.** While it fails, it can no longer tell an intended change from a modernization mistake. Keep the two kinds of change apart, and the test can check every modernization step.
- **Someone may depend on the behavior.** A script downstream might parse the fixed-width report and break if names grow longer than 15 characters (see the topic on Hyrum's Law). Whether B1 is a bug is a product decision, not a refactoring decision.
- **Each fix deserves its own review**, with the change to the approved output in the same commit as the code change.

Exercise: add input lines for a `TRANSFER` *from* an account that doesn't exist (the input covers only a missing destination) and for a `WITHDRAW` that empties a savings account exactly. Run the test, read the new output, and approve it.

---

## Notes

- Before changing legacy code, pin its current behavior with a golden-master test: run a fixed input, capture all output, and compare it exactly with an approved copy.
- Get the code under test with the fewest possible edits, and only edits the compiler checks, such as passing streams instead of using `std::cin` and `std::cout`.
- The approved text records what the code does, not what it should do. Strange output is recorded and listed as a finding, not corrected.
- Scrub or fix whatever varies between runs: time, addresses, unspecified orderings, locale. What you scrub is untested.
- Run the golden master under the sanitizers. They find bugs that never show in the output, such as the leak behind B2.
