# Find shortest paths with Dijkstra and A*

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Dijkstra%27s_algorithm>  

---

## Topic Overview

Dijkstra's algorithm finds shortest paths by always continuing from the closest vertex that is not finished yet. [Use priority_queue, stack, and queue as container adaptors](../07_Standard_Library_Containers/Use_priority_queue_stack_and_queue_as_container_adaptors.md) shows the basic version with `std::priority_queue`. This page is about the questions that come up when you use it in a real program: what the simple version costs, when it gives wrong answers, and how to avoid searching the whole map for one route.

Which algorithm fits depends mostly on the weights of the edges:

| Edge weights | Algorithm | Time |
| --- | --- | --- |
| All the same | Breadth-first search | O(V + E) |
| Zero or more | Dijkstra | O((V + E) log V) |
| Zero or more, one goal, and you can estimate the remaining distance | A* | As Dijkstra, but usually visits far fewer vertices |
| Some are negative | Bellman-Ford | O(V · E) |
| Any, in a graph without cycles | Go through a topological order | O(V + E) |

---

## Self-Assessment

### Q1: What does it cost that `std::priority_queue` can't change an entry?

When Dijkstra finds a shorter way to a vertex that is in the queue already, the textbook says "decrease its key". `std::priority_queue` has no such operation. The usual answer is to push a second entry and to skip the outdated one later. The alternative is a heap that knows the position of each vertex:

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <queue>
#include <span>
#include <utility>
#include <vector>

struct Arc {
    int to, weight;
};

struct Graph {                                      // compressed sparse rows
    std::vector<int> offsets;
    std::vector<Arc> arcs;
    int size() const { return static_cast<int>(offsets.size()) - 1; }
    std::span<const Arc> from(int v) const {
        return std::span(arcs).subspan(offsets[v], offsets[v + 1] - offsets[v]);
    }
};

struct Result {
    std::vector<int> distance;
    long long pushes = 0, stale = 0;
};

Result lazy(const Graph& graph, int start) {        // std::priority_queue with outdated entries
    Result r{std::vector<int>(graph.size(), INT_MAX)};
    using Entry = std::pair<int, int>;              // distance, vertex
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    r.distance[start] = 0;
    queue.push({0, start});
    ++r.pushes;
    while (!queue.empty()) {
        const auto [d, v] = queue.top();
        queue.pop();
        if (d > r.distance[v]) {                    // a shorter way was found after this push
            ++r.stale;
            continue;
        }
        for (const auto& [to, weight] : graph.from(v))
            if (d + weight < r.distance[to]) {
                r.distance[to] = d + weight;
                queue.push({d + weight, to});
                ++r.pushes;
            }
    }
    return r;
}

class IndexedHeap {                                 // a 4-ary heap that knows where each vertex is
public:
    IndexedHeap(int count, const std::vector<int>& key) : key_(key), position_(count, -1) {}
    bool empty() const { return heap_.empty(); }
    bool push_or_decrease(int v) {                  // call it after lowering the key of v
        const bool is_new = position_[v] < 0;
        if (is_new) {
            position_[v] = static_cast<int>(heap_.size());
            heap_.push_back(v);
        }
        up(position_[v]);
        return is_new;
    }
    int pop() {
        const int top = heap_[0], last = heap_.back();
        heap_.pop_back();
        position_[top] = -1;
        if (!heap_.empty()) down(last);
        return top;
    }

private:
    void place(int i, int v) { heap_[i] = v, position_[v] = i; }
    void up(int i) {
        const int v = heap_[i];
        for (; i > 0 && key_[v] < key_[heap_[(i - 1) / 4]]; i = (i - 1) / 4) place(i, heap_[(i - 1) / 4]);
        place(i, v);
    }
    void down(int v) {                              // put v at the root and let it sink
        const int count = static_cast<int>(heap_.size());
        int i = 0;
        for (;;) {
            const int first = 4 * i + 1;
            if (first >= count) break;
            int best = first;
            for (int c = first + 1; c < std::min(first + 4, count); ++c)
                if (key_[heap_[c]] < key_[heap_[best]]) best = c;
            if (key_[v] <= key_[heap_[best]]) break;
            place(i, heap_[best]);
            i = best;
        }
        place(i, v);
    }
    const std::vector<int>& key_;
    std::vector<int> heap_, position_;
};

Result decrease_key(const Graph& graph, int start) {
    Result r{std::vector<int>(graph.size(), INT_MAX)};
    IndexedHeap heap(graph.size(), r.distance);
    r.distance[start] = 0;
    r.pushes += heap.push_or_decrease(start);
    while (!heap.empty()) {
        const int v = heap.pop();
        for (const auto& [to, weight] : graph.from(v))
            if (r.distance[v] + weight < r.distance[to]) {
                r.distance[to] = r.distance[v] + weight;
                r.pushes += heap.push_or_decrease(to);
            }
    }
    return r;
}

template <class F>
double best_ms(F f) {                               // fastest of five runs
    double best = 1e300;
    for (int i = 0; i < 5; ++i) {
        const auto start = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    return best;
}

std::uint64_t state = 1;
int random_below(int limit) {                       // a fixed generator: the same graphs everywhere
    state = state * 6364136223846793005u + 1442695040888963407u;
    return static_cast<int>((state >> 33) % limit);
}

Graph road_grid(int side) {                         // each crossing is connected to its 4 neighbors
    Graph g{{0}, {}};
    for (int v = 0; v < side * side; ++v) {
        const int row = v / side, column = v % side;
        if (row > 0) g.arcs.push_back({v - side, 1 + random_below(100)});
        if (column > 0) g.arcs.push_back({v - 1, 1 + random_below(100)});
        if (column + 1 < side) g.arcs.push_back({v + 1, 1 + random_below(100)});
        if (row + 1 < side) g.arcs.push_back({v + side, 1 + random_below(100)});
        g.offsets.push_back(static_cast<int>(g.arcs.size()));
    }
    return g;
}

Graph random_graph(int count, int degree) {         // each vertex has `degree` edges to anywhere
    Graph g{{0}, {}};
    for (int v = 0; v < count; ++v) {
        for (int i = 0; i < degree; ++i) g.arcs.push_back({random_below(count), 1 + random_below(100)});
        g.offsets.push_back(static_cast<int>(g.arcs.size()));
    }
    return g;
}

void compare(const char* name, const Graph& graph) {
    Result a, b;
    const double lazy_ms = best_ms([&] { a = lazy(graph, 0); });
    const double decrease_ms = best_ms([&] { b = decrease_key(graph, 0); });
    std::printf("%-22s lazy %4.0f ms (%lld pushes, %lld stale)   decrease-key %4.0f ms (%lld pushes)   %s\n", name,
                lazy_ms, a.pushes, a.stale, decrease_ms, b.pushes, a.distance == b.distance ? "same" : "DIFFERENT");
}

int main() {
    compare("grid, 1000 x 1000", road_grid(1000));
    compare("random, 8 per vertex", random_graph(300'000, 8));
    compare("random, 64 per vertex", random_graph(50'000, 64));
}
```

Measured on an Intel Core i5-11400H. Each time is the fastest of five, the ranges come from three program runs:

| Graph | Outdated entries | Clang 19 `-O2`, MSVC library: skip outdated | Change the key | g++ 11 `-O2`, libstdc++: skip outdated | Change the key |
| --- | --- | --- | --- | --- | --- |
| Grid, 1,000,000 vertices, 4 edges each | 24 % | 129 to 139 ms | 115 to 124 ms | 98 to 101 ms | 110 to 119 ms |
| Random, 300,000 vertices, 8 edges each | 44 % | 112 to 127 ms | 88 to 104 ms | 99 to 101 ms | 87 to 93 ms |
| Random, 50,000 vertices, 64 edges each | 71 % | 29 to 34 ms | 15 to 17 ms | 23 to 25 ms | 16 ms |

The more edges per vertex, the more often a shorter way turns up, and the more outdated entries pile up. For sparse graphs such as road networks, the difference is small, and with g++ the simple version was even faster on the grid. So start with `std::priority_queue`. Consider the indexed heap for dense graphs, or if the memory for outdated entries is a problem.

### Q2: What goes wrong with negative weights?

Dijkstra relies on one fact: when the closest vertex leaves the queue, no later path to it can be shorter. A negative edge breaks this:

```cpp
#include <algorithm>
#include <climits>
#include <functional>
#include <iostream>
#include <queue>
#include <utility>
#include <vector>

struct Edge {
    int from, to, weight;
};

constexpr int unreachable = INT_MAX;

// The textbook version that never looks at a vertex again once it is done.
std::vector<int> dijkstra_with_done(int count, const std::vector<Edge>& edges, int start) {
    std::vector<int> distance(count, unreachable);
    std::vector<char> done(count);
    std::priority_queue<std::pair<int, int>, std::vector<std::pair<int, int>>, std::greater<>> queue;
    distance[start] = 0;
    queue.push({0, start});
    while (!queue.empty()) {
        const int v = queue.top().second;
        queue.pop();
        if (std::exchange(done[v], true)) continue;
        for (const Edge& e : edges)                  // short, not fast: a real graph stores edges per vertex
            if (e.from == v && !done[e.to] && distance[v] + e.weight < distance[e.to]) {
                distance[e.to] = distance[v] + e.weight;
                queue.push({distance[e.to], e.to});
            }
    }
    return distance;
}

struct Paths {
    std::vector<int> distance;
    std::vector<int> cycle;                          // not empty: a negative cycle, first vertex repeated
};

Paths bellman_ford(int count, const std::vector<Edge>& edges, int start) {
    std::vector<int> distance(count, unreachable), parent(count, -1);
    distance[start] = 0;
    int changed = -1;
    for (int round = 0; round < count; ++round) {    // shortest paths have at most count - 1 edges
        changed = -1;
        for (const Edge& e : edges)
            if (distance[e.from] != unreachable && distance[e.from] + e.weight < distance[e.to]) {
                distance[e.to] = distance[e.from] + e.weight;
                parent[e.to] = e.from;
                changed = e.to;
            }
        if (changed < 0) return {distance, {}};
    }

    for (int i = 0; i < count; ++i) changed = parent[changed];      // walk back until we are on the cycle
    std::vector<int> cycle{changed};
    do cycle.push_back(parent[cycle.back()]);
    while (cycle.back() != changed);
    std::ranges::reverse(cycle);
    return {{}, cycle};
}

int main() {
    std::vector<Edge> edges{{0, 1, 2}, {0, 2, 5}, {2, 1, -4}, {1, 3, 1}};
    auto print = [](const char* name, const std::vector<int>& values) {
        std::cout << name;
        for (int v : values) std::cout << ' ' << v;
        std::cout << '\n';
    };
    print("Dijkstra:    ", dijkstra_with_done(4, edges, 0));
    print("Bellman-Ford:", bellman_ford(4, edges, 0).distance);

    edges.push_back({3, 2, 2});                      // 2 -> 1 -> 3 -> 2 now costs -4 + 1 + 2 = -1
    print("cycle:       ", bellman_ford(4, edges, 0).cycle);
}
// Output:
// Dijkstra:     0 2 5 3
// Bellman-Ford: 0 1 5 2
// cycle:        3 2 1 3
```

The shortest way to vertex 1 is 0 → 2 → 1 with a length of 5 - 4 = 1. Dijkstra finished vertex 1 with a distance of 2 before it had looked at vertex 2. The mistake then spread to vertex 3. There is no error message, just a wrong result.

The version from Q1 has no `done` flags, so it would visit vertex 1 again and get this example right. Don't rely on that. With negative edges it can visit the same vertices exponentially often, and with a negative cycle it never ends.

Bellman-Ford makes no assumption about the order. It goes through all edges until nothing changes. A shortest path has at most V - 1 edges, so if something still changes in round V, there is a cycle that gets cheaper each time around, and no shortest path exists. Such a cycle is often the answer you are looking for. In a graph of exchange rates with `-log(rate)` as weights, it is a series of trades that ends with more money than it started with.

### Q3: Search toward the goal with A*

Dijkstra explores in all directions, because it doesn't know where the goal is. A* adds an estimate of the remaining distance to each entry, so vertices in the right direction come first:

```cpp
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <queue>
#include <tuple>
#include <vector>

struct Grid {
    int side;
    std::vector<char> wall;
};

struct Result {
    int steps = -1;                                          // -1: there is no path
    int expanded = 0;                                        // cells whose neighbors were looked at
};

// `estimate(cell)` guesses the number of steps from the cell to the goal.
template <class Estimate>
Result search(const Grid& grid, int start, int goal, Estimate estimate) {
    using Entry = std::tuple<int, int, int>;                 // steps so far + estimate, -steps so far, cell
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    std::vector<int> steps(grid.wall.size(), -1);
    Result result;
    steps[start] = 0;
    open.push({estimate(start), 0, start});
    while (!open.empty()) {
        const auto [priority, minus_steps, cell] = open.top();
        open.pop();
        if (-minus_steps > steps[cell]) continue;            // outdated entry
        if (cell == goal) {
            result.steps = steps[cell];
            break;
        }
        ++result.expanded;
        for (int next : {cell - grid.side, cell - 1, cell + 1, cell + grid.side}) {
            if (grid.wall[next]) continue;
            const int s = steps[cell] + 1;
            if (steps[next] >= 0 && steps[next] <= s) continue;
            steps[next] = s;
            open.push({s + estimate(next), -s, next});
        }
    }
    return result;
}

int main() {
    Grid grid{400, std::vector<char>(400 * 400)};
    std::uint32_t state = 7;                                 // a fixed generator: the same maze everywhere
    for (int cell = 0; cell < 400 * 400; ++cell) {
        state = state * 1664525u + 1013904223u;
        const int row = cell / 400, column = cell % 400;
        const bool border = row == 0 || column == 0 || row == 399 || column == 399;
        grid.wall[cell] = border || state >> 30 == 0;        // one cell in four is a wall
    }
    const int start = 200 * 400 + 100, goal = 200 * 400 + 300;
    grid.wall[start] = grid.wall[goal] = false;

    auto manhattan = [&](int cell) {                         // steps to the goal if there were no walls
        return std::abs(cell / 400 - goal / 400) + std::abs(cell % 400 - goal % 400);
    };
    auto print = [](const char* name, Result r) {
        std::cout << std::left << std::setw(18) << name << r.steps << " steps, " << r.expanded << " cells expanded\n";
    };
    print("Dijkstra", search(grid, start, goal, [](int) { return 0; }));
    print("A*", search(grid, start, goal, manhattan));
    print("A*, estimate x 2", search(grid, start, goal, [&](int cell) { return 2 * manhattan(cell); }));
}
// Output:
// Dijkstra          246 steps, 67819 cells expanded
// A*                246 steps, 4923 cells expanded
// A*, estimate x 2  268 steps, 351 cells expanded
```

All three searches use the same function. With an estimate of 0, A* *is* Dijkstra.

- **The estimate must never be too high.** Then the path is a shortest one. In a grid with four directions, the Manhattan distance is safe, because walls can only make the way longer. For road maps, use the straight-line distance, or for travel times the straight-line distance divided by the highest speed limit.
- **An estimate that is too high trades quality for speed.** With twice the Manhattan distance, the search looked at 351 cells instead of 4923, and found a path that is 9 % longer. The result is never worse than the factor in front of the estimate, here 2. Games often accept that.
- **Ties should be decided in favor of progress.** Many cells have the same sum of steps and estimate, and the second field of `Entry` prefers the cell that is farther along. In this maze that saves only 5 %. On an empty grid it matters much more: with the goal 200 rows and 200 columns away, A* expanded 400 cells with this rule and 40,400 without it.

A* helps only if you search for one goal. If you need the distances to many goals, one run of Dijkstra finds them all.

---

## Notes

- Be careful with "infinity" as the start value. `INT_MAX + weight` overflows, which is undefined behavior. The code above never adds to an unreachable distance: such a vertex isn't in the queue, and Bellman-Ford checks for it.
- For large road networks, even A* is too slow. Route planners prepare the graph in advance, for example with contraction hierarchies, and then answer a query in well under a millisecond.
- For all distances between all pairs of a few hundred vertices, Floyd-Warshall is three nested loops over a matrix.
- To print the path itself, store for each vertex where its best distance came from, as in [Search graphs with iterative BFS and DFS](Search_graphs_with_iterative_BFS_and_DFS.md).
