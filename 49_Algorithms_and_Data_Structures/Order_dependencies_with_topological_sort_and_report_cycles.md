# Order dependencies with topological sort and report cycles

**Category:** Algorithms and Data Structures  
**Standard:** C++23  
**Reference:** <https://en.wikipedia.org/wiki/Topological_sorting>  

---

## Topic Overview

Build systems, package managers, database migrations, spreadsheets and the start of services in a data center share one problem: some tasks must finish before others can start. A *topological order* is a list in which every task comes after everything it depends on. It exists exactly when the dependencies contain no cycle.

Kahn's algorithm finds one in O(tasks + dependencies):

1. Count for each task how many of its dependencies are still missing.
2. Take a task that misses none, and append it to the order.
3. Reduce the count of every task that was waiting for it. Repeat from step 2.

If tasks are left over at the end, there is a cycle. A depth-first search can compute an order as well: append each task after all of its dependencies have been visited. Kahn's algorithm has three practical advantages. It needs no recursion, it shows which tasks can run at the same time, and it makes it easy to control the order of tasks that don't depend on each other.

---

## Self-Assessment

### Q1: Compute an order, or say which tasks form a cycle

"There is a cycle" is not a helpful error message when there are 500 tasks. Return the cycle itself:

```cpp
#include <algorithm>
#include <expected>
#include <iostream>
#include <string>
#include <vector>

using Lists = std::vector<std::vector<int>>;        // for each task, the tasks it depends on

// Every unfinished task waits for another unfinished one. Following these dependencies
// must therefore come back to a task that was seen before.
std::vector<int> find_cycle(const Lists& dependencies, const std::vector<int>& missing) {
    std::vector<int> path, position(dependencies.size(), -1);
    int task = static_cast<int>(std::ranges::find_if(missing, [](int m) { return m > 0; }) - missing.begin());
    while (position[task] < 0) {
        position[task] = static_cast<int>(path.size());
        path.push_back(task);
        task = *std::ranges::find_if(dependencies[task], [&](int d) { return missing[d] > 0; });
    }
    path.erase(path.begin(), path.begin() + position[task]);    // the way into the cycle
    path.push_back(task);
    return path;
}

// Returns an order in which every task comes after its dependencies, or else one cycle.
std::expected<std::vector<int>, std::vector<int>> build_order(const Lists& dependencies) {
    const int count = static_cast<int>(dependencies.size());
    Lists dependents(count);
    std::vector<int> missing(count);                 // dependencies that are not in the order yet
    for (int task = 0; task < count; ++task) {
        missing[task] = static_cast<int>(dependencies[task].size());
        for (int d : dependencies[task]) dependents[d].push_back(task);
    }

    std::vector<int> order;
    for (int task = 0; task < count; ++task)
        if (missing[task] == 0) order.push_back(task);
    for (std::size_t next = 0; next < order.size(); ++next)      // `order` is also the queue
        for (int task : dependents[order[next]])
            if (--missing[task] == 0) order.push_back(task);

    if (static_cast<int>(order.size()) < count) return std::unexpected(find_cycle(dependencies, missing));
    return order;
}

int main() {
    const std::vector<std::string> names{"app", "parser", "lexer", "tokens", "log"};
    Lists dependencies{{1, 4}, {2, 4}, {3}, {}, {}};

    auto print = [&](const std::vector<int>& tasks, const char* separator) {
        for (std::size_t i = 0; i < tasks.size(); ++i) std::cout << (i ? separator : "") << names[tasks[i]];
        std::cout << '\n';
    };
    if (auto order = build_order(dependencies)) print(*order, ", ");

    dependencies[3].push_back(1);                    // now tokens needs parser
    if (auto order = build_order(dependencies); !order) {
        std::cout << "cycle: ";
        print(order.error(), " needs ");
    }
}
// Output:
// tokens, log, lexer, parser, app
// cycle: parser needs lexer needs tokens needs parser
```

- **`order` is also the queue.** Every task enters it once, and tasks before the read position are finished.
- **Not every task that is left over is part of a cycle.** `app` is left over too, but only because it waits for `parser`. That is why `find_cycle()` follows the missing dependencies until it comes back to a task it has seen, and then cuts off the way that led there.
- **`std::expected` fits well here.** Both results are lists of tasks, and the type makes it hard to confuse an order with a cycle.
- **The result is reproducible.** It depends only on the order of the input. If your tasks come from a `std::unordered_map`, sort them first, because its order is unspecified and differs between standard libraries. If the smallest available task should always come first, replace the queue with a `std::priority_queue`.

### Q2: What can run in parallel, and how long will it take?

Give each task a *wave*: one more than the highest wave among its dependencies. All tasks of a wave can run at the same time. With known durations, you can also compute the earliest finish of each task:

```cpp
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

struct Task {
    std::string name;
    int seconds;
    std::vector<int> needs;
};

int main() {
    // Listed in dependency order already, so that this example can concentrate on the schedule.
    const std::vector<Task> tasks{
        {"tokens", 2, {}}, {"log", 1, {}},      {"lexer", 4, {0}}, {"config", 3, {1}},
        {"parser", 6, {2, 1}}, {"docs", 5, {0}}, {"app", 2, {4, 3}},
    };
    const int count = static_cast<int>(tasks.size());

    std::vector<int> wave(count), finish(count), last_needed(count, -1);
    for (int t = 0; t < count; ++t) {
        int start = 0;                               // a task starts when its slowest dependency is done
        for (int d : tasks[t].needs) {
            wave[t] = std::max(wave[t], wave[d] + 1);
            if (finish[d] > start) start = finish[d], last_needed[t] = d;
        }
        finish[t] = start + tasks[t].seconds;
    }

    for (int w = 0; w <= std::ranges::max(wave); ++w) {
        std::cout << "wave " << w << ':';
        for (int t = 0; t < count; ++t)
            if (wave[t] == w) std::cout << ' ' << tasks[t].name;
        std::cout << '\n';
    }

    int total = 0;
    for (const Task& t : tasks) total += t.seconds;
    std::vector<int> path{static_cast<int>(std::ranges::max_element(finish) - finish.begin())};
    while (last_needed[path.back()] >= 0) path.push_back(last_needed[path.back()]);
    std::ranges::reverse(path);

    std::cout << "one worker: " << total << " s, unlimited workers: " << finish[path.back()] << " s\n";
    std::cout << "critical path:";
    for (int t : path) std::cout << ' ' << tasks[t].name;
    std::cout << '\n';
}
// Output:
// wave 0: tokens log
// wave 1: lexer config docs
// wave 2: parser
// wave 3: app
// one worker: 23 s, unlimited workers: 14 s
// critical path: tokens lexer parser app
```

The *critical path* is the chain of tasks that decides the total time. No number of extra workers makes this build faster than 14 seconds. Speeding up `docs` or `config` doesn't help either, because they are not on the path.

Waves are easy to understand, but they are not the best way to run the tasks: a whole wave waits for its slowest task. A real scheduler starts each task as soon as its own count of missing dependencies reaches zero. That is Kahn's algorithm with a thread pool instead of a loop, where each finished task reduces the counts of the tasks that wait for it.

### Q3: Recompute only what a change affects

When one input changes, most results stay valid. Mark the tasks that read the changed value, and go through the order once. If a recomputed result is the same as before, stop there:

```cpp
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

struct Cell {
    std::string name;
    std::vector<int> inputs;                                   // cells this one reads
    std::function<double(const std::vector<double>&)> formula; // empty for a plain number
};

class Sheet {
public:
    // The cells must be in dependency order.
    explicit Sheet(std::vector<Cell> cells)
        : cells_(std::move(cells)), values_(cells_.size()), readers_(cells_.size()) {
        for (int c = 0; c < static_cast<int>(cells_.size()); ++c) {
            for (int input : cells_[c].inputs) readers_[input].push_back(c);
            if (cells_[c].formula) values_[c] = cells_[c].formula(values_);
        }
    }

    void set(int cell, double value) {
        std::cout << cells_[cell].name << " = " << value << '\n';
        std::vector<char> dirty(cells_.size());
        auto store = [&](int c, double v) {
            if (values_[c] == v) return;                       // same result: stop here
            values_[c] = v;
            for (int reader : readers_[c]) dirty[reader] = true;
        };
        store(cell, value);
        for (int c = cell + 1; c < static_cast<int>(cells_.size()); ++c) {
            if (!dirty[c]) continue;
            const double result = cells_[c].formula(values_);
            std::cout << "  " << cells_[c].name << ": " << values_[c] << " -> " << result << '\n';
            store(c, result);
        }
    }

private:
    std::vector<Cell> cells_;
    std::vector<double> values_;
    std::vector<std::vector<int>> readers_;                    // the reverse of `inputs`
};

int main() {
    enum { price, count, subtotal, shipping, total };
    using V = std::vector<double>;
    Sheet sheet({
        {"price", {}, {}},
        {"count", {}, {}},
        {"subtotal", {price, count}, [](const V& v) { return v[price] * v[count]; }},
        {"shipping", {count}, [](const V& v) { return v[count] > 10 ? 9.0 : 5.0; }},
        {"total", {subtotal, shipping}, [](const V& v) { return v[subtotal] + v[shipping]; }},
    });
    sheet.set(price, 20);
    sheet.set(count, 3);
    sheet.set(count, 4);
    sheet.set(count, 4);
}
// Output:
// price = 20
//   subtotal: 0 -> 0
// count = 3
//   subtotal: 0 -> 60
//   shipping: 5 -> 5
//   total: 5 -> 65
// count = 4
//   subtotal: 60 -> 80
//   shipping: 5 -> 5
//   total: 65 -> 85
// count = 4
```

`shipping` was recomputed when `count` changed, but its result stayed 5, so it didn't mark `total` as dirty. `total` changed only because of `subtotal`. Setting `count` to 4 a second time did nothing at all. This *early cutoff* matters in practice: if a code generator runs again and produces the same header, nothing that includes the header needs to be compiled again. Bazel compares the contents of generated files for this reason. Ninja does it for rules with `restat = 1`, if the generator leaves an unchanged file alone.

The order guarantees that each cell is computed at most once per change, and only after all of its inputs are up to date. A naive version that lets every cell notify its readers directly would compute `total` twice, the first time with a mix of old and new values.

The loop looks at every cell after the changed one. With thousands of cells and small changes, keep the dirty ones in a priority queue that is sorted by their position in the order.

---

## Notes

- A task that depends on itself is a cycle of length one. The code in Q1 reports it correctly.
- A topological order also gives shortest and longest paths in O(V + E), even with negative weights: process the vertices in order, and each distance is final when you reach it. Q2 uses this for the longest path.
- `make`, `ninja` and CMake sort the tasks for you. Write your own only if the tasks live inside your program.
- C++20 modules make a compiler deal with the same problem: an `import` can only be compiled after the module it names. See [Plan incremental migration from headers to modules](../15_Modules_and_Build_Cpp20/Plan_incremental_migration_from_headers_to_modules.md).
