# Break dependencies in legacy code with link, preprocessor, object and template seams

**Category:** Modernizing Legacy Code  
**Standard:** C++11, C++20  
**Reference:** <https://www.informit.com/articles/article.aspx?p=359417&seqNum=2>  

---

## Topic Overview

Legacy code is hard to change safely without tests, and hard to test without changing it first. The obstacle is usually a dependency. A function reads the clock, opens a connection or sends mail, and a test can't let it.

A **seam** is a place where you can change what a program does without editing the code at that place. The term comes from Michael Feathers's *Working Effectively with Legacy Code*. Every seam has an **enabling point**: the place where you choose which behavior you get. C++ has four kinds:

| Seam | What replaces the dependency | Enabling point | Edits to the code under test |
| --- | --- | --- | --- |
| Link | Another definition of the same function | The link command | None |
| Preprocessor | Another header, or a macro | Compiler options such as `-I` and `-D` | None |
| Object | Another implementation of an interface | Where the object is created | Small: a parameter and an interface |
| Template | Another template argument | Where the template is instantiated | The function becomes a template |

The first two need no edits, so they get the first test in place. The last two change the code and leave it better designed. That gives the usual order of work:

1. Use a link seam to put the untouched code under a [golden-master test](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md).
2. With that test running, refactor to an object or template seam.
3. Move the tests to the new seam, and delete the fakes that relied on the linker.

This topic is about getting seams into code that has none. For designing them into new code, see [the topic on testable architecture](../31_Project_Architecture/Design_a_testable_architecture_with_clear_seams_for_mocking.md). For what to put behind a seam, see [the one on fakes, stubs, spies and mocks](../27_Testing_and_Verification/Understand_test_doubles_fakes_stubs_spies_and_mocks_and_when_to_use_each.md).

---

## Self-Assessment

### Q1: How do you test a function that sends mail and reads the clock without editing it?

This is the code under test. `smtp_send` comes from a vendor's library and is declared in `smtp.h` as `int smtp_send(const char* to, const char* text);`:

<!-- compile: fragment: one of several files built together -->
```cpp
// reminders.cpp, production code: not edited
#include "reminders.h"
#include "smtp.h"

int send_reminders(const std::vector<Invoice>& invoices) {
    int sent = 0;
    const std::time_t now = std::time(NULL);
    for (std::size_t i = 0; i < invoices.size(); ++i) {
        if (now <= invoices[i].due) continue;
        const long days = static_cast<long>((now - invoices[i].due) / 86400);
        const std::string text = "Your invoice is " + std::to_string(days) + " days overdue.";
        if (smtp_send(invoices[i].email.c_str(), text.c_str()) == 0) ++sent;
    }
    return sent;
}
```

The compiler leaves the calls to `smtp_send` and `time` open, and the linker fills them in. So the linker can fill in something else. The test supplies its own versions of both functions:

<!-- compile: fragment: linked with reminders.cpp and the test below -->
```cpp
// fakes.cpp, linked into the test instead of the vendor's library
#include "smtp.h"
#include <cstdio>
#include <cstring>
#include <ctime>

int smtp_send(const char* to, const char* text) {
    if (std::strcmp(to, "bounce@example.com") == 0) return 1;
    std::printf("mail to %s: %s\n", to, text);
    return 0;
}

// The linker sends calls of time() here because of --wrap=time.
extern "C" std::time_t __wrap_time(std::time_t* out) {
    const std::time_t fixed = 1000000000;                    // 2001-09-09 01:46:40 UTC
    if (out) *out = fixed;
    return fixed;
}
```

<!-- compile: fragment: linked with reminders.cpp and fakes.cpp -->
```cpp
// reminders_test.cpp
#include "reminders.h"
#include <cstdio>

int main() {
    const std::time_t now = 1000000000, day = 86400;
    std::vector<Invoice> invoices;
    invoices.push_back(Invoice{"ann@example.com", now - 30 * day});
    invoices.push_back(Invoice{"bob@example.com", now + 1 * day});
    invoices.push_back(Invoice{"bounce@example.com", now - 2 * day});
    invoices.push_back(Invoice{"cat@example.com", now});
    const int sent = send_reminders(invoices);
    std::printf("sent: %d\n", sent);
    return sent == 1 ? 0 : 1;
}
```

Built with GCC 11 on Linux, without the vendor's library:

```text
$ g++ -std=c++11 reminders.cpp reminders_test.cpp fakes.cpp -Wl,--wrap=time -o reminders_test && ./reminders_test
mail to ann@example.com: Your invoice is 30 days overdue.
sent: 1
```

Two different tricks are at work:

- **`smtp_send` is replaced by leaving something out.** The test doesn't link the vendor's library, so the only definition left is the fake.
- **`time` is replaced by a linker option.** It lives in the C library, which can't be left out. With `--wrap=time`, the GNU linker resolves undefined references to `time` as `__wrap_time`, and the original stays reachable as `__real_time`. Without the option, the code uses the real clock. The invoices from 2001 are then thousands of days late, and the test sends three mails instead of one.

A link seam has limits, and most of them follow from how linking works:

- **The call must cross an object-file boundary.** When the caller and the callee are in the same `.cpp` file, a second definition is a `multiple definition` error, and `--wrap` has no effect: the real function still runs. Moving the callee to a file of its own is then the smallest edit that creates the seam.
- **Inline functions and templates have no link seam.** Their definitions come from a header. Defining one differently in the test violates the One Definition Rule, and the linker silently keeps one of the two.
- **A fake replaces the function in the whole executable.** Tests of the real `smtp_send` need an executable of their own.
- **The linker doesn't check return types.** They aren't part of a mangled function name on Linux, so a fake that returns `void` by mistake links without a complaint. Include the vendor's header in the file with the fake, as `fakes.cpp` does. The same mistake is then a compile error.
- **`--wrap` belongs to the GNU linker, and LLVM's `ld.lld` has it too.** Microsoft's linker doesn't. There, use the edit from Q3 for functions like `time`.

### Q2: When does a preprocessor seam help, and why is `#define private public` a bad one?

The preprocessor decides what text the compiler sees, so a test build can show it different text. The tidy form swaps a whole header. The test has its own `smtp.h`, in a directory that comes first on the include path:

```cpp
// test_fakes/smtp.h
#include <cstdio>

inline int smtp_send(const char* to, const char* text) {
    std::printf("mail to %s: %s\n", to, text);
    return 0;
}
```

The same `reminders.cpp` then compiles into two different object files. In the production one, `smtp_send` is undefined (`U`) and the linker has to find it. In the test one, it is already there:

```text
$ g++ -std=c++11 -Ivendor -c reminders.cpp && nm -C reminders.o | grep smtp
                 U smtp_send(char const*, char const*)
$ g++ -std=c++11 -Itest_fakes -Ivendor -c reminders.cpp && nm -C reminders.o | grep smtp
0000000000000000 W smtp_send(char const*, char const*)
```

This reaches what a link seam can't: inline functions, templates and macros in the vendor's header. It works only if the real header is in another directory, because `#include "smtp.h"` looks next to the including file first. And it costs a second compilation, whose object files must never end up in the production build.

Macros that rename things are less predictable, because a macro ignores scopes. `-Dtime=fake_time` looks like an easy way to replace the clock. With GCC 11, `#include <ctime>` alone no longer compiles: `'time' has not been declared in '::'`.

The best-known macro seam opens up a class for its test:

<!-- compile: fragment: needs cache.h, a class with a private member function evict -->
```cpp
#define private public
#include "cache.h"
#undef private

int count_evicted(Cache& cache) { return cache.evict(); }     // evict() is private
```

`cache.h` includes `<sstream>`. Here is what the trick does in practice:

| Toolchain | Result |
| --- | --- |
| Microsoft's standard library | `error: The C++ Standard Library forbids macroizing the keyword "private"` |
| GCC 11 with libstdc++ | `<sstream>` doesn't compile: a class is `redeclared with different access` |
| GCC 11, standard headers included before the macro | It works |
| Clang 19 on Windows, standard headers included before the macro | `unresolved external symbol "public: int __cdecl Cache::evict(void)"` |

The last one surprises people. The Microsoft ABI encodes the access level in the mangled name. The library contains a private `evict`, the test asks for a public one, and they don't match. The C++ standard forbids macros named like keywords in the first place.

If a test really needs a private member, one line in the class, `friend struct CacheTest;`, works with every toolchain and changes nothing for anybody else. Often the better answer is that `evict` and the data it works on want to be a class of their own, with `evict` as a public function.

### Q3: Which edit gives the function a permanent seam without touching its callers?

Turn the dependencies into parameters, and keep the old signature as a short wrapper that passes the real ones. This is the object seam:

```cpp
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

// The vendor's function. This stand-in prints, so that the example runs without a mail server.
int smtp_send(const char* to, const char* text) {
    std::printf("REAL mail to %s: %s\n", to, text);
    return 0;
}

struct Invoice {
    std::string email;
    std::time_t due;
};

// ---- the object seam: an interface with the one operation the code needs ----
class Mailer {
public:
    virtual ~Mailer() = default;
    virtual bool send(const std::string& to, const std::string& text) = 0;
};

class SmtpMailer final : public Mailer {
public:
    bool send(const std::string& to, const std::string& text) override {
        return smtp_send(to.c_str(), text.c_str()) == 0;
    }
};

// The old body, unchanged except for where the time and the mail function come from.
int send_reminders(const std::vector<Invoice>& invoices, std::time_t now, Mailer& mailer) {
    int sent = 0;
    for (const Invoice& invoice : invoices) {
        if (now <= invoice.due) continue;
        const long days = static_cast<long>((now - invoice.due) / 86400);
        if (mailer.send(invoice.email, "Your invoice is " + std::to_string(days) + " days overdue.")) ++sent;
    }
    return sent;
}

// The old signature stays, so no caller changes.
int send_reminders(const std::vector<Invoice>& invoices) {
    SmtpMailer mailer;
    return send_reminders(invoices, std::time(nullptr), mailer);
}

// ---- the test ----
class RecordingMailer final : public Mailer {
public:
    bool send(const std::string& to, const std::string& text) override {
        if (to == broken_address) return false;
        log.push_back(to + " | " + text);
        return true;
    }
    std::string broken_address;
    std::vector<std::string> log;
};

int main() {
    const std::time_t now = 1'000'000'000, day = 86'400;
    const std::vector<Invoice> invoices = {
        {"ann@example.com", now - 30 * day}, {"bob@example.com", now + 1 * day},
        {"bounce@example.com", now - 2 * day}, {"cat@example.com", now}};

    RecordingMailer mailer;
    mailer.broken_address = "bounce@example.com";
    std::printf("sent: %d\n", send_reminders(invoices, now, mailer));
    for (const std::string& entry : mailer.log) std::printf("  %s\n", entry.c_str());

    std::printf("nothing due: %d\n", send_reminders({}, now, mailer));
}
// Output:
// sent: 1
//   ann@example.com | Your invoice is 30 days overdue.
// nothing due: 0
```

What to notice:

- **The clock needs no interface.** The function uses one moment in time, so it takes that moment as a value. Passing data is the cheapest seam there is.
- **`Mailer` has the one operation this code uses**, not the vendor's whole API. A small interface is easy to fake, and it hides the vendor if you ever change to another one.
- **No caller changes.** `send_reminders(invoices)` still exists and does what it did. It is the only part the test doesn't reach, and it is short enough to check by reading.
- **The test needs no linker options**, runs on every platform, and can live in the same executable as all other tests. `RecordingMailer` stores the messages, so a test can inspect them instead of parsing printed output.

A template seam does the same at compile time:

```cpp
#include <concepts>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

struct Invoice {
    std::string email;
    std::time_t due;
};

// The template seam: anything callable as bool(to, text) can send the mail.
template <std::predicate<const std::string&, const std::string&> Send>
int send_reminders(const std::vector<Invoice>& invoices, std::time_t now, Send send) {
    int sent = 0;
    for (const Invoice& invoice : invoices) {
        if (now <= invoice.due) continue;
        const long days = static_cast<long>((now - invoice.due) / 86400);
        if (send(invoice.email, "Your invoice is " + std::to_string(days) + " days overdue.")) ++sent;
    }
    return sent;
}

int main() {
    const std::time_t now = 1'000'000'000, day = 86'400;
    std::vector<std::string> log;
    const int sent = send_reminders({{"ann@example.com", now - 30 * day}, {"cat@example.com", now}}, now,
                                    [&](const std::string& to, const std::string& text) {
                                        log.push_back(to + " | " + text);
                                        return true;
                                    });
    std::printf("sent: %d, %s\n", sent, log.front().c_str());
}
// Output:
// sent: 1, ann@example.com | Your invoice is 30 days overdue.
```

There is no interface and no virtual call, and any callable will do. The `std::predicate` constraint (C++20) keeps the error message short when someone passes the wrong thing. The cost is that the body has to be in a header, and is compiled again for each type of `send`.

Prefer the object seam when the implementation is chosen at run time, or when the dependency is handed down through several layers. Prefer the template seam for small leaf functions, and for hot loops where an indirect call would show up in a profile. In both cases, first run the golden master from step 1 against the refactored function. When it passes, the fakes from Q1 have done their job, and you can delete them.

---

## Notes

- A seam lets you replace a dependency without editing the code that uses it. Its enabling point is where you choose the replacement.
- Start with a link seam, because it needs no edits: leave the real library out, or use `--wrap` for functions in the C library. Include the real header where you define the fake, so that the compiler checks the signature.
- Swapping a header on the include path reaches inline functions and templates. Renaming macros and `#define private public` break standard headers, and on Windows the second one breaks linking as well.
- For the permanent seam, add parameters and keep the old signature as a wrapper. Pass plain data, such as the current time, by value, and use an interface or a template argument only for behavior.
- Once the new seam has tests, delete the link-level fakes.
