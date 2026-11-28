# Use Taskflow for task-graph parallelism

**Category:** Concurrency and Parallelism  
**Standard:** C++17 (Taskflow 3.x)  
**Reference:** <https://taskflow.github.io/>  

---

## Topic Overview

Many programs are not one big parallel loop but a set of steps with dependencies: load configuration and assets in parallel, then build the scene once both are done, then run three independent analyses, then write a report. You can express that with futures or condition variables, but the dependency logic gets tangled quickly. A *task graph* states it directly: tasks are nodes, and "A must finish before B starts" is an edge. A scheduler then runs every task as soon as its dependencies are satisfied, on as many threads as are available.

Taskflow is a header-only C++17 library for exactly this:

| Concept | Taskflow |
| --- | --- |
| The graph | `tf::Taskflow taskflow;` |
| A task | `tf::Task t = taskflow.emplace([]{ ... });` |
| An edge | `a.precede(b)` ("a before b") or `b.succeed(a)` |
| Running it | `tf::Executor executor; executor.run(taskflow).wait();` |
| Dynamic sub-graphs | A task taking `tf::Subflow&` can spawn and join its own tasks |
| Branches and loops | *Condition tasks* return an index that selects the next task |
| Parallel algorithms | `taskflow.for_each_index`, `reduce`, `sort`, `transform` as graph nodes |
| Visualization | `taskflow.dump(std::cout)` prints GraphViz DOT |

The executor uses a work-stealing pool and can run many task graphs at once.

---

## Self-Assessment

### Q1: Build and run a small dependency graph

Two loading tasks run in parallel, the build waits for both, and two independent checks then run in parallel before the report:

<!-- compile: needs third-party library header `taskflow/taskflow.hpp` -->
```cpp
#include <taskflow/taskflow.hpp>
#include <atomic>
#include <iostream>

int main() {
    tf::Executor executor;            // thread pool, one worker per hardware thread
    tf::Taskflow flow("pipeline");
    std::atomic<int> steps{0};

    auto [load_config, load_assets, build, check_a, check_b, report] = flow.emplace(
        [&] { ++steps; },                             // load_config
        [&] { ++steps; },                             // load_assets
        [&] { ++steps; },                             // build
        [&] { ++steps; },                             // check_a
        [&] { ++steps; },                             // check_b
        [&] { std::cout << "report after " << ++steps << " steps\n"; });

    build.succeed(load_config, load_assets);          // build waits for both loads
    build.precede(check_a, check_b);                  // then the checks run in parallel
    report.succeed(check_a, check_b);

    executor.run(flow).wait();
    flow.dump(std::cout);                             // GraphViz description of the graph
}
// Output (first line; the DOT text follows):
// report after 6 steps
```

The program never creates a thread, a future or a lock for the dependencies. The graph is the only coordination, which also makes it easy to see in the DOT output what can run concurrently.

### Q2: Spawn tasks dynamically with a subflow

When the amount of parallel work is only known while running, for example one task per file found in a directory, a task can create a *subflow*. The parent finishes only after its subflow joins:

<!-- compile: needs third-party library header `taskflow/taskflow.hpp` -->
```cpp
#include <taskflow/taskflow.hpp>
#include <iostream>
#include <vector>

int main() {
    tf::Executor executor;
    tf::Taskflow flow;
    std::vector<int> sizes;

    auto scan = flow.emplace([&](tf::Subflow& sf) {
        sizes.assign({120, 45, 300, 8});               // discovered at run time
        for (int& s : sizes)
            sf.emplace([&s] { s *= 2; });              // one task per item
        sf.join();                                      // wait for all spawned tasks
    });
    auto sum = flow.emplace([&] {
        int total = 0;
        for (int s : sizes) total += s;
        std::cout << "total " << total << '\n';
    });
    scan.precede(sum);

    executor.run(flow).wait();
}
// Output:
// total 946
```

Each spawned task modifies a different element, so no synchronization is needed. Tasks that write the same data still need locks or atomics, as in any parallel code.

### Q3: When should you choose a task-graph library over other tools?

| Tool | Best fit |
| --- | --- |
| A parallel loop (`std::execution::par`, OpenMP, `tbb::parallel_for`) | Many independent, similar iterations |
| `std::async` / futures | A handful of independent operations |
| Taskflow / `tbb::flow::graph` | Many heterogeneous steps with explicit dependencies, especially reused across runs |
| `std::execution` senders (C++26) | Asynchronous pipelines with cancellation and scheduler control, including I/O |

A task graph pays off when the same structure runs repeatedly (a frame in a game engine, an iteration of a simulation, a build system's dependency graph), because the graph is built once and executed many times. Taskflow also supports GPU tasks (CUDA graphs) in the same graph as CPU tasks, which is a common reason to choose it for heterogeneous pipelines.

---

## Notes

- Taskflow is header-only, but needs a C++17 compiler and links with the platform's threading library (`-pthread` on Linux).
- Keep tasks reasonably coarse (microseconds or more each). Scheduling overhead per task is small, but not free.
- Condition tasks allow loops and branches inside the graph. Use them instead of rebuilding the graph when control flow changes between runs.
- `executor.run(flow)` returns a `tf::Future`, so a graph can run asynchronously while the calling thread does other work.
