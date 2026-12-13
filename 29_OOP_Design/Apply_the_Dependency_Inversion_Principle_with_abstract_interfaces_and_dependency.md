# Apply the Dependency Inversion Principle with abstract interfaces and dependency injection

**Category:** OOP Design  
**Standard:** C++20  
**Reference:** <https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#ri-abstract>  

---

## Topic Overview

The **Dependency Inversion Principle (DIP)** says that high-level policy should not depend on low-level details: both should depend on abstractions. Business logic should not create a `SqlDatabase`, call `std::chrono::system_clock::now()` or open files itself. It talks to an interface, and code outside it decides which implementation plugs in. **Dependency injection (DI)** is the mechanism: dependencies are handed to an object, usually through its constructor, instead of being created inside it.

```text
without DIP:                              with DIP:
ReportGenerator ──> SqlDatabase           ReportGenerator ──> IDataSource <── SqlDataSource
                ──> system clock                          ──> IClock      <── SystemClock
                ──> std::ofstream                         ──> IFileWriter <── DiskWriter
(untestable without a database,           (tests plug in fakes; main() plugs in the real ones)
 a real clock and a disk)
```

The most visible benefit is testability. Code that creates its own dependencies can only be tested together with them. These patterns are the usual culprits:

| Hard to test | Testable alternative |
| --- | --- |
| `new`/`make_unique` of collaborators inside business logic | inject the collaborator, or a factory for it |
| a singleton holding shared state | inject the shared object |
| calling `system_clock::now()`, `rand()`, `getenv()` directly | inject a clock, a random source, a configuration object |
| file, network or database I/O inside the logic | inject an interface, and keep the I/O in an adapter |
| `static` functions with side effects | wrap them behind an interface |

C++ offers several ways to inject:

| Style | Form | Use it when |
| --- | --- | --- |
| Constructor injection, interface | `Service(IRepo& repo)` or `Service(std::unique_ptr<IRepo>)` | the default: dependencies explicit, swappable at run time |
| Template or concept injection | `template <Repo R> class Service` | hot paths and embedded code: no virtual calls, chosen at compile time |
| `std::function` injection | `Service(std::function<Time()> clock)` | a single operation, such as a clock or a callback |
| Setter injection | `service.set_logger(...)` | genuinely optional dependencies only |

---

## Self-Assessment

### Q1: Refactor code to receive its dependencies through the constructor

The report generator below receives a clock, a data source and a file writer as interfaces. The test fakes are a few lines each. The test controls the time, supplies the data, and inspects what would have been written, without a database, a real clock or a disk:

```cpp
#include <cassert>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

class IClock {
public:
    virtual ~IClock() = default;
    virtual std::string today() const = 0;            // "YYYY-MM-DD"
};

class IDataSource {
public:
    virtual ~IDataSource() = default;
    virtual std::vector<std::string> fetch_sales() = 0;
};

class IFileWriter {
public:
    virtual ~IFileWriter() = default;
    virtual bool write(const std::string& path, const std::string& content) = 0;
};

// Business logic: knows only the interfaces.
class ReportGenerator {
public:
    ReportGenerator(const IClock& clock, IDataSource& data, IFileWriter& writer)
        : clock_(clock), data_(data), writer_(writer) {}

    std::string generate() {
        std::string csv;
        for (const auto& row : data_.fetch_sales()) csv += row + '\n';
        std::string path = "reports/" + clock_.today() + ".csv";
        if (!writer_.write(path, csv)) throw std::runtime_error("cannot write " + path);
        return path;
    }

private:
    const IClock& clock_;      // references: the generator does not own its dependencies
    IDataSource& data_;
    IFileWriter& writer_;
};

// Test doubles: no framework needed.
struct FixedClock : IClock {
    std::string today() const override { return "2026-01-31"; }
};
struct FakeSales : IDataSource {
    std::vector<std::string> fetch_sales() override { return {"widget,3", "gadget,5"}; }
};
struct MemoryWriter : IFileWriter {
    std::map<std::string, std::string> files;
    bool fail = false;
    bool write(const std::string& path, const std::string& content) override {
        if (fail) return false;
        files[path] = content;
        return true;
    }
};

int main() {
    FixedClock clock;
    FakeSales sales;
    MemoryWriter writer;
    ReportGenerator gen(clock, sales, writer);

    auto path = gen.generate();
    assert(writer.files.at(path) == "widget,3\ngadget,5\n");
    std::cout << "wrote " << path << '\n';

    writer.fail = true;                               // the error path is just as easy to test
    try {
        gen.generate();
    } catch (const std::runtime_error& e) {
        std::cout << "error: " << e.what() << '\n';
    }
}
// Output:
// wrote reports/2026-01-31.csv
// error: cannot write reports/2026-01-31.csv
```

Ownership is part of the design. Inject by reference when the dependency outlives the object, which is the common case when `main` owns everything. Inject `std::unique_ptr` when the object should own its dependency, and `std::shared_ptr` only when ownership is genuinely shared. A long constructor parameter list is a design signal, not a reason to switch to setters: the class probably does too much.

### Q2: Inject dependencies at compile time with templates and concepts

When the implementation is fixed at build time (production code with one real implementation, tests with a fake), a template parameter removes the virtual calls and lets the compiler inline everything. A concept states the requirements, so a wrong type fails with a clear error instead of deep inside the template:

```cpp
#include <concepts>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

template <class T>
concept Logger = requires(T& t, std::string_view msg) { t.log(msg); };

template <class T>
concept OrderStore = requires(T& t, const std::string& item) {
    t.save(item);
    { t.count() } -> std::convertible_to<std::size_t>;
};

template <Logger L, OrderStore S>
class OrderService {
public:
    OrderService(L& log, S& store) : log_(log), store_(store) {}
    void place(const std::string& item) {
        store_.save(item);
        log_.log("placed " + item);
    }
private:
    L& log_;
    S& store_;
};

// Production-style implementations: no base classes, no virtual functions.
struct ConsoleLogger {
    void log(std::string_view msg) { std::cout << "[log] " << msg << '\n'; }
};
struct VectorStore {
    std::vector<std::string> items;
    void save(const std::string& s) { items.push_back(s); }
    std::size_t count() const { return items.size(); }
};

// Test double that records instead of printing.
struct RecordingLogger {
    std::vector<std::string> lines;
    void log(std::string_view msg) { lines.emplace_back(msg); }
};

int main() {
    ConsoleLogger console;
    VectorStore store;
    OrderService service(console, store);              // class template argument deduction
    service.place("widget");

    RecordingLogger recorder;
    VectorStore test_store;
    OrderService under_test(recorder, test_store);
    under_test.place("gadget");
    std::cout << test_store.count() << " order, log: " << recorder.lines.at(0) << '\n';
}
// Output:
// [log] placed widget
// 1 order, log: placed gadget
```

| Aspect | Interfaces (virtual) | Templates and concepts |
| --- | --- | --- |
| Call cost | indirect call, usually not inlined | direct call, inlinable |
| Choose implementation at run time | yes (plugins, configuration) | no |
| Where the code lives | `.cpp` files | headers (or explicit instantiation) |
| Compile time and binary size | smaller | grows with each combination |
| Error messages | clear | clear with concepts |

Interfaces are the better default for application code. Templates pay off in hot paths, in embedded code without virtual functions, and in libraries.

### Q3: Wire the object graph in a composition root

The *composition root* is the one place, usually `main` or a function it calls, that knows the concrete types and connects them. Everything else receives its dependencies and never creates them. Production and test configurations then differ only in the root:

```cpp
#include <iostream>
#include <memory>
#include <string>

struct INotifier {
    virtual ~INotifier() = default;
    virtual void notify(const std::string& msg) = 0;
};
struct IUserStore {
    virtual ~IUserStore() = default;
    virtual bool add(const std::string& name) = 0;
};

class Signup {                                      // business logic: no concrete types
public:
    Signup(IUserStore& users, INotifier& notifier) : users_(users), notifier_(notifier) {}
    void run(const std::string& name) {
        if (users_.add(name)) notifier_.notify("welcome, " + name);
        else                  notifier_.notify(name + " is taken");
    }
private:
    IUserStore& users_;
    INotifier& notifier_;
};

// Concrete implementations, known only to the composition root.
struct ConsoleNotifier : INotifier {
    void notify(const std::string& msg) override { std::cout << msg << '\n'; }
};
struct OneUserStore : IUserStore {               // stands in for a database adapter
    std::string taken = "root";
    bool add(const std::string& name) override { return name != taken; }
};

// The composition root: builds and owns the graph, in dependency order.
struct App {
    OneUserStore users;
    ConsoleNotifier notifier;
    Signup signup{users, notifier};               // members are initialized in declaration order
};

int main() {
    auto app = std::make_unique<App>();           // App must not be copied: signup refers to members
    app->signup.run("ada");
    app->signup.run("root");
}
// Output:
// welcome, ada
// root is taken
```

Declaring the dependencies as members before the objects that use them makes the composition root's lifetime handling automatic. Construction happens in declaration order and destruction in reverse, so no service outlives what it refers to.

Large applications sometimes add a DI *container*: a registry of factories that builds objects on request (`resolve<IUserStore>()`), as in Boost.DI or Google Fruit. In C++ a container is rarely worth it. It moves the wiring from compile-time code into run-time registration, so a missing binding becomes a run-time error instead of a compile error. Plain constructors called in one composition root scale to surprisingly large programs.

---

## Notes

- Constructor injection is the default: dependencies are explicit, set once, and visible at every construction site.
- Keep the composition root close to `main`. If business code needs to construct objects at run time, inject a factory rather than the container.
- Interfaces should be small and shaped by what the client needs (`today()`, `fetch_sales()`), not mirror an entire infrastructure API.
- Inject time, randomness and configuration as well, not only I/O. They are the most common sources of flaky tests.
- A service locator (a global registry that classes query themselves) hides dependencies. Prefer injection, and see the Project Architecture topic on Service Locator for the rare legitimate uses.
