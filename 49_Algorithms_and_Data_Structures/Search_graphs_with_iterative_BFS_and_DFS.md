# Search graphs with iterative BFS and DFS

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/container/queue>  

---

## Topic Overview

Breadth-first search (BFS) and depth-first search (DFS) visit every vertex that can be reached from a start vertex. They differ only in which vertex comes next. BFS takes the one that has waited longest, so it uses a queue. DFS takes the newest one, so it uses a stack, or recursion.

| | BFS | DFS |
| --- | --- | --- |
| Order | All neighbors first, then their neighbors | One path as deep as possible, then back |
| Finds | Shortest paths, if all edges count the same | Cycles, dependency orders, strongly connected components |
| Holds in memory | The vertices at the edge of the searched area | The path from the start to the current vertex |

Both look at each vertex and each edge once, so they take O(V + E) time. What matters is the moment when a vertex is marked as seen. Marking too late makes the queue or the stack grow far beyond the number of vertices. Marking too early turns DFS into something else. Q2 shows both.

---

## Self-Assessment

### Q1: Find a shortest path with BFS

The first path on which BFS reaches a vertex is a shortest one. It is enough to remember for each vertex where the search came from:

```cpp
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

struct Maze {
    int width;
    std::string cells;                                  // all rows, one after the other
};

// The cells of a shortest path from `start` to `goal`, or nothing if there is no path.
std::vector<int> shortest_path(const Maze& maze, int start, int goal) {
    constexpr int unseen = -1;
    std::vector<int> parent(maze.cells.size(), unseen);  // where we came from
    std::vector<int> queue{start};
    parent[start] = start;

    for (std::size_t next = 0; next < queue.size() && parent[goal] == unseen; ++next) {
        const int cell = queue[next];
        for (int step : {-maze.width, -1, 1, maze.width}) {
            const int neighbor = cell + step;
            if (maze.cells[neighbor] == '#' || parent[neighbor] != unseen) continue;
            parent[neighbor] = cell;                     // mark when it enters the queue, not when it leaves
            queue.push_back(neighbor);
        }
    }

    if (parent[goal] == unseen) return {};
    std::vector<int> path{goal};
    while (path.back() != start) path.push_back(parent[path.back()]);
    std::ranges::reverse(path);
    return path;
}

int main() {
    Maze maze{16, "################"
                  "#S   #     #   #"
                  "# ## # ### # # #"
                  "# #    #   # # #"
                  "# # #### ### # #"
                  "#   #        #G#"
                  "################"};
    const int start = static_cast<int>(maze.cells.find('S'));
    const int goal = static_cast<int>(maze.cells.find('G'));

    const std::vector<int> path = shortest_path(maze, start, goal);
    for (int cell : path)
        if (cell != start && cell != goal) maze.cells[cell] = '.';

    for (std::size_t row = 0; row < maze.cells.size(); row += maze.width)
        std::cout << maze.cells.substr(row, maze.width) << '\n';
    std::cout << path.size() - 1 << " steps\n";
}
// Output:
// ################
// #S...#.....#...#
// # ##.#.###.#.#.#
// # # ...#...#.#.#
// # # ####.###.#.#
// #   #   .....#G#
// ################
// 33 steps
```

Four details keep this short and fast:

- **The graph is never built.** The neighbors of a cell are computed when they are needed. This works for mazes, puzzles, state machines and everything else with a "what can come next?" function.
- **`parent` has two jobs.** It stores the way back, and it marks the cells that have been seen.
- **The queue is a vector with a read position.** Each cell enters it at most once, so nothing needs to be removed at the front. `std::queue` works too.
- **The maze has walls on all sides.** So `cell + step` never leaves the array, and the loop needs no bounds checks. If your input doesn't guarantee a border, add one.

A cell is marked when it *enters* the queue. If you mark it only when it leaves, all neighbors that are processed in between add it again.

### Q2: Replace recursion without changing the order

A recursive DFS is short, but the depth is limited (see Q3). There are three common ways to write it with your own stack, and they don't do the same:

```cpp
#include <algorithm>
#include <iostream>
#include <utility>
#include <vector>

using Graph = std::vector<std::vector<int>>;

void visit(const Graph& graph, int v, std::vector<char>& seen, std::vector<int>& order) {
    seen[v] = true;
    order.push_back(v);
    for (int w : graph[v])
        if (!seen[w]) visit(graph, w, seen, order);
}

struct Result {
    std::vector<int> order;
    std::size_t largest_stack = 0;
};

// Does exactly what the recursive version does. Each entry remembers the next edge to try.
Result with_positions(const Graph& graph, int start) {
    struct Frame {
        int vertex;
        std::size_t next_edge;
    };
    Result result{{start}};
    std::vector<char> seen(graph.size());
    std::vector<Frame> stack{{start, 0}};
    seen[start] = true;
    while (!stack.empty()) {
        result.largest_stack = std::max(result.largest_stack, stack.size());
        auto& [v, next_edge] = stack.back();
        if (next_edge == graph[v].size()) {
            stack.pop_back();                            // v is finished
            continue;
        }
        const int w = graph[v][next_edge++];
        if (seen[w]) continue;
        seen[w] = true;
        result.order.push_back(w);
        stack.push_back({w, 0});                         // `v` and `next_edge` dangle from here on
    }
    return result;
}

// Pushes every unseen neighbor and marks a vertex when it is taken off the stack.
Result mark_on_pop(const Graph& graph, int start) {
    Result result;
    std::vector<char> seen(graph.size());
    std::vector<int> stack{start};
    while (!stack.empty()) {
        result.largest_stack = std::max(result.largest_stack, stack.size());
        const int v = stack.back();
        stack.pop_back();
        if (std::exchange(seen[v], true)) continue;      // pushed more than once
        result.order.push_back(v);
        for (int w : graph[v])
            if (!seen[w]) stack.push_back(w);
    }
    return result;
}

// Like breadth-first search with a stack instead of a queue.
Result mark_on_push(const Graph& graph, int start) {
    Result result;
    std::vector<char> seen(graph.size());
    std::vector<int> stack{start};
    seen[start] = true;
    while (!stack.empty()) {
        result.largest_stack = std::max(result.largest_stack, stack.size());
        const int v = stack.back();
        stack.pop_back();
        result.order.push_back(v);
        for (int w : graph[v])
            if (!std::exchange(seen[w], true)) stack.push_back(w);
    }
    return result;
}

void print(const char* name, const std::vector<int>& order) {
    std::cout << name;
    for (int v : order) std::cout << ' ' << v;
    std::cout << '\n';
}

int main() {
    // Edges 0-1, 0-2, 0-3, 1-3 and 3-4, stored in both directions.
    const Graph graph{{1, 2, 3}, {0, 3}, {0}, {0, 1, 4}, {3}};
    std::vector<char> seen(graph.size());
    std::vector<int> recursive;
    visit(graph, 0, seen, recursive);
    print("recursive:     ", recursive);
    print("with positions:", with_positions(graph, 0).order);
    print("mark on pop:   ", mark_on_pop(graph, 0).order);
    print("mark on push:  ", mark_on_push(graph, 0).order);

    Graph complete(1000);                                // every vertex is connected to every other one
    for (int v = 0; v < 1000; ++v)
        for (int w = 0; w < 1000; ++w)
            if (v != w) complete[v].push_back(w);
    std::cout << "largest stack: " << with_positions(complete, 0).largest_stack << ", "
              << mark_on_pop(complete, 0).largest_stack << ", "
              << mark_on_push(complete, 0).largest_stack << '\n';
}
// Output:
// recursive:      0 1 3 4 2
// with positions: 0 1 3 4 2
// mark on pop:    0 3 4 1 2
// mark on push:   0 3 4 2 1
// largest stack: 1000, 498502, 999
```

| Version | Order | Largest stack for 1000 connected vertices |
| --- | --- | --- |
| With positions | The same as recursion | 1000 |
| Mark on pop | Depth-first, but takes the last neighbor first | 498,502 |
| Mark on push | Not depth-first | 999 |

- **With positions** copies what recursion does. The call stack stores the local variables of each call, and here they are in `Frame`. The line `stack.pop_back()` is the point where a recursive function would return. Code that must run after all children, for example to compute a topological order, goes there.
- **Mark on pop** can push the same vertex once per edge, so a dense graph needs a lot of memory.
- **Mark on push** is the version people write when they replace the queue in a BFS with a stack. Look at the last line of orders: after 3 and 4 comes 2. A depth-first search would first go from 3 to its other neighbor, 1. This version is fine for "what can I reach?". It gives wrong results in algorithms that depend on the order, such as finding cycles or strongly connected components.

### Q3: How deep can recursion go, and what replaces it?

The depth of the recursion is the length of the longest path that the search follows. I ran the recursive `visit()` from Q2 on longer and longer chains 0 → 1 → 2 → … until it crashed:

| Build | Stack size (default) | Longest chain without a crash |
| --- | --- | --- |
| Clang 19 `-O2`, Windows | 1 MB | about 12,900 |
| Clang 19 `-O0`, Windows | 1 MB | about 10,700 |
| g++ 11 `-O2`, Linux | 8 MB | about 174,000 |
| g++ 11 `-O0`, Linux | 8 MB | about 87,000 |

A balanced tree with a million vertices is only 20 levels deep and causes no trouble. A linked list, a long road or a file made by an attacker does. A stack overflow can't be caught like an exception: the program just ends. So don't use recursion if the depth depends on input that you don't control.

For trees there is a simple replacement that doesn't even need a stack. List the vertices so that parents come before their children, then walk through the list backwards. Every vertex is then processed after all of its children:

```cpp
#include <iostream>
#include <vector>

// For a tree given by the children of each vertex: how many vertices each subtree contains.
std::vector<int> subtree_sizes(const std::vector<std::vector<int>>& children, int root) {
    std::vector<int> order{root}, parent(children.size(), -1);
    for (std::size_t next = 0; next < order.size(); ++next)
        for (int child : children[order[next]]) {
            parent[child] = order[next];
            order.push_back(child);                      // parents come before their children
        }

    std::vector<int> size(children.size(), 1);
    for (std::size_t i = order.size(); --i > 0;)         // backwards: children come first
        size[parent[order[i]]] += size[order[i]];
    return size;
}

int main() {
    const std::vector<std::vector<int>> tree{{1, 2}, {3, 4}, {}, {}, {5}, {}};
    for (int size : subtree_sizes(tree, 0)) std::cout << size << ' ';
    std::cout << '\n';

    std::vector<std::vector<int>> chain(1'000'000);      // a tree with a million levels
    for (int v = 0; v < 999'999; ++v) chain[v].push_back(v + 1);
    std::cout << subtree_sizes(chain, 0)[0] << '\n';
}
// Output:
// 6 4 1 1 2 1
// 1000000
```

This covers most calculations that combine results from the children: sizes, heights, sums, "does this subtree contain x?". For general graphs, use the version with positions from Q2.

---

## Notes

- `seen` is a `std::vector<char>`, not a `std::vector<bool>`. It uses eight times the memory, but each access is a plain load or store. See [Understand `std::vector<bool>`'s non-standard behavior](../07_Standard_Library_Containers/Understand_stdvectorbools_non-standard_behavior.md).
- If you search the same graph many times, don't clear `seen` for each search. Store the number of the current search in it instead, and treat other numbers as "not seen".
- BFS finds shortest paths only if all edges count the same. For different weights, see [Find shortest paths with Dijkstra and A*](Find_shortest_paths_with_Dijkstra_and_A-star.md).
- If you know the goal, you can search from both ends at once and stop when the two searches meet. This often visits far fewer vertices.
- `ulimit -s` shows the stack size on Linux. New threads have their own limit, and `std::thread` can't change it yet. See [See what C++29 has adopted so far](../26_Standard_Library_New_Cpp23_26/See_what_C++29_has_adopted_so_far.md).
