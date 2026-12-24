# Store graphs as adjacency lists or compressed sparse rows

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/container/span>  

---

## Topic Overview

Road maps, package dependencies and social networks are graphs: *vertices* connected by *edges*. The standard library has no graph type, so you choose the representation yourself. Most algorithms ask a graph only one question: which vertices can I reach directly from `v`? The representation decides how fast the answer comes.

| Representation | Memory | Good for |
| --- | --- | --- |
| Edge list, `vector<Edge>` | One entry per edge | Input and output. To find the neighbors of a vertex, you have to read the whole list |
| Adjacency lists, `vector<vector<int>>` | One vector per vertex, one entry per edge | Graphs that change while you use them |
| Compressed sparse rows (CSR) | One number per vertex, one entry per edge | Graphs that are built once and read many times |
| Bit matrix | One bit for every pair of vertices | Small or dense graphs, and frequent "is there an edge from a to b?" questions |

In all of them the vertices are numbered 0, 1, 2 and so on. Data about vertices can then live in plain arrays, such as `distance[v]`.

CSR is the least known and often the best choice. It stores the neighbors of all vertices in one array, ordered by vertex. A second array says where each vertex starts:

```text
edges:     0->1   0->2   1->3   3->2   3->0   3->4

targets:   1  2 | 3 | 2  0  4         vertex 2 and vertex 4 have no neighbors
index:     0  1   2   3  4  5

offsets:   0  2  3  3  6  6           one start position per vertex, and the end
```

The neighbors of `v` are the targets from index `offsets[v]` up to, but not including, `offsets[v + 1]`. For vertex 3 these are the indexes 3 to 5.

---

## Self-Assessment

### Q1: Build compressed sparse rows from a list of edges

The construction is a counting sort. It reads the edges twice and needs no memory allocation per vertex:

```cpp
#include <iostream>
#include <span>
#include <vector>

struct Edge {
    int from, to;
};

class Graph {
public:
    Graph(int vertex_count, std::span<const Edge> edges)
        : offsets_(vertex_count + 1), targets_(edges.size()) {
        // Pass 1: count the edges of each vertex, one place to the right of where the count belongs.
        for (const Edge& e : edges) ++offsets_[e.from + 1];
        // Adding up the counts turns them into start positions.
        for (int v = 0; v < vertex_count; ++v) offsets_[v + 1] += offsets_[v];
        // Pass 2: put each edge at the next free position of its vertex.
        std::vector<int> next(offsets_.begin(), offsets_.end() - 1);
        for (const Edge& e : edges) targets_[next[e.from]++] = e.to;
    }

    int vertex_count() const { return static_cast<int>(offsets_.size()) - 1; }

    std::span<const int> neighbors(int v) const {
        return std::span(targets_).subspan(offsets_[v], offsets_[v + 1] - offsets_[v]);
    }

private:
    std::vector<int> offsets_;     // the neighbors of v start at targets_[offsets_[v]]
    std::vector<int> targets_;     // the neighbors of all vertices, one vertex after the other
};

int main() {
    const std::vector<Edge> edges{{0, 1}, {3, 2}, {0, 2}, {1, 3}, {3, 0}, {3, 4}};
    const Graph graph(5, edges);

    for (int v = 0; v < graph.vertex_count(); ++v) {
        std::cout << v << " ->";
        for (int w : graph.neighbors(v)) std::cout << ' ' << w;
        std::cout << '\n';
    }
}
// Output:
// 0 -> 1 2
// 1 -> 3
// 2 ->
// 3 -> 2 0 4
// 4 ->
```

- **Pass 1 counts.** The count of vertex `v` goes to `offsets_[v + 1]`. After adding up, `offsets_[v]` is the number of edges of all vertices before `v`, which is exactly where the edges of `v` start.
- **Pass 2 places.** `next[v]` is the next free position of `v`. Edges of one vertex keep their input order.
- **`neighbors()` returns a `std::span`.** Callers can loop over it without knowing how the graph is stored. The span refers to the graph's memory, so the graph must outlive it.

For an undirected graph, store each edge twice, once at each end. If there can be more than two billion edges, use `std::int64_t` for the offsets.

### Q2: What does CSR save compared to a vector of vectors?

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

struct Edge {
    int from, to;
};

struct Lists {                                     // one vector per vertex
    std::vector<std::vector<int>> rows;
    Lists(int vertex_count, std::span<const Edge> edges) : rows(vertex_count) {
        for (const Edge& e : edges) rows[e.from].push_back(e.to);
    }
    int vertex_count() const { return static_cast<int>(rows.size()); }
    std::span<const int> neighbors(int v) const { return rows[v]; }
    std::size_t bytes() const {
        std::size_t sum = rows.size() * sizeof(rows[0]);
        for (const auto& row : rows) sum += row.capacity() * sizeof(int);
        return sum;
    }
};

struct Csr {                                       // compressed sparse rows, as in Q1
    std::vector<int> offsets, targets;
    Csr(int vertex_count, std::span<const Edge> edges) : offsets(vertex_count + 1), targets(edges.size()) {
        for (const Edge& e : edges) ++offsets[e.from + 1];
        for (int v = 0; v < vertex_count; ++v) offsets[v + 1] += offsets[v];
        std::vector<int> next(offsets.begin(), offsets.end() - 1);
        for (const Edge& e : edges) targets[next[e.from]++] = e.to;
    }
    int vertex_count() const { return static_cast<int>(offsets.size()) - 1; }
    std::span<const int> neighbors(int v) const {
        return std::span(targets).subspan(offsets[v], offsets[v + 1] - offsets[v]);
    }
    std::size_t bytes() const { return (offsets.size() + targets.size()) * sizeof(int); }
};

template <class G>
long long scan(const G& graph) {                   // touches every edge, in vertex order
    long long sum = 0;
    for (int v = 0; v < graph.vertex_count(); ++v)
        for (int w : graph.neighbors(v)) sum += w;
    return sum;
}

template <class G>
long long breadth_first(const G& graph) {          // visits the vertices in a random-looking order
    std::vector<int> distance(graph.vertex_count(), -1), queue{0};
    queue.reserve(graph.vertex_count());
    distance[0] = 0;
    long long sum = 0;
    for (std::size_t next = 0; next < queue.size(); ++next) {
        const int v = queue[next];
        sum += distance[v];
        for (int w : graph.neighbors(v))
            if (distance[w] < 0) {
                distance[w] = distance[v] + 1;
                queue.push_back(w);
            }
    }
    return sum;
}

template <class F>
double best_ms(F f) {                              // fastest of five runs
    double best = 1e300;
    for (int i = 0; i < 5; ++i) {
        const auto start = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    return best;
}

template <class G>
void measure(const char* name, int vertex_count, std::span<const Edge> edges) {
    const double build = best_ms([&] { G graph(vertex_count, edges); });
    const G graph(vertex_count, edges);
    long long sums = 0;
    const double scan_ms = best_ms([&] { sums += scan(graph); });
    const double bfs_ms = best_ms([&] { sums += breadth_first(graph); });
    std::printf("%-6s %4zu MB   build %4.0f ms   scan %5.1f ms   BFS %4.0f ms   (check: %lld)\n", name,
                graph.bytes() / 1'000'000, build, scan_ms, bfs_ms, sums);
}

int main() {
    const int vertex_count = 1'000'000;
    std::vector<Edge> edges(8'000'000);
    std::uint64_t state = 1;
    auto random_vertex = [&] {                     // a fixed generator: the same graph everywhere
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<int>((state >> 33) % vertex_count);
    };
    for (Edge& e : edges) e = {random_vertex(), random_vertex()};

    measure<Lists>("lists", vertex_count, edges);
    measure<Csr>("CSR", vertex_count, edges);
}
```

One million vertices and eight million random edges, measured on an Intel Core i5-11400H. Each time is the fastest of five, the ranges come from three program runs:

| | Clang 19 `-O2`, MSVC library: lists | CSR | g++ 11 `-O2`, libstdc++: lists | CSR |
| --- | --- | --- | --- | --- |
| Memory | 60 MB | 36 MB | 67 MB | 36 MB |
| Build and free | 1631 to 1662 ms | 122 ms | 747 to 943 ms | 117 to 124 ms |
| Read every edge | 26.4 to 27.2 ms | 10.9 to 11.5 ms | 23.6 to 23.9 ms | 9.8 to 10.0 ms |
| Breadth-first search | 113 to 114 ms | 93 to 100 ms | 112 to 116 ms | 90 to 93 ms |

- **Building** shows the largest difference, a factor of 6 to 14. A million small vectors allocate memory again and again while they grow, and each one has to be freed.
- **Memory** for the lists doesn't even include what the allocator adds to each of the million blocks.
- **Reading every edge** is more than twice as fast with CSR, because the processor loads one array from start to end.
- **Breadth-first search** gains only about 20 %. It jumps from vertex to vertex, and the scattered reads of `distance[w]` cost much more than reading the edges. CSR can't change that. If your graph has some geometry, like a road map, it helps to number the vertices so that neighbors get nearby numbers.

### Q3: How do you handle names, weights and changes?

Real input contains names, not numbers. Translate each name into an index once, when you read the input, and use only indexes from then on:

```cpp
#include <iostream>
#include <span>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

class Names {                                          // numbers the names 0, 1, 2, ... as they appear
public:
    int index_of(const std::string& name) {
        auto [it, is_new] = index_.try_emplace(name, static_cast<int>(names_.size()));
        if (is_new) names_.push_back(name);
        return it->second;
    }
    const std::string& operator[](int index) const { return names_[index]; }
    int size() const { return static_cast<int>(names_.size()); }

private:
    std::unordered_map<std::string, int> index_;
    std::vector<std::string> names_;
};

struct Road {
    int from, to, km;
};

struct Arc {                                           // what a vertex stores about one of its edges
    int to, km;
};

class RoadMap {
public:
    RoadMap(int city_count, std::span<const Road> roads) : offsets_(city_count + 1), arcs_(2 * roads.size()) {
        for (const Road& r : roads) ++offsets_[r.from + 1], ++offsets_[r.to + 1];
        for (int c = 0; c < city_count; ++c) offsets_[c + 1] += offsets_[c];
        std::vector<int> next(offsets_.begin(), offsets_.end() - 1);
        for (const Road& r : roads) {                  // a two-way road is stored once at each end
            arcs_[next[r.from]++] = {r.to, r.km};
            arcs_[next[r.to]++] = {r.from, r.km};
        }
    }
    std::span<const Arc> from(int city) const {
        return std::span(arcs_).subspan(offsets_[city], offsets_[city + 1] - offsets_[city]);
    }

private:
    std::vector<int> offsets_;
    std::vector<Arc> arcs_;
};

int main() {
    std::istringstream input("Oslo Bergen 463\n"
                             "Oslo Trondheim 494\n"
                             "Bergen Stavanger 209\n"
                             "Trondheim Bergen 630\n");
    Names cities;
    std::vector<Road> roads;
    std::string a, b;
    int km;
    while (input >> a >> b >> km) {
        const int from = cities.index_of(a), to = cities.index_of(b);
        roads.push_back({from, to, km});
    }

    const RoadMap map(cities.size(), roads);
    for (int city = 0; city < cities.size(); ++city) {
        std::cout << cities[city] << ':';
        for (const Arc& arc : map.from(city)) std::cout << ' ' << cities[arc.to] << " (" << arc.km << ')';
        std::cout << '\n';
    }
}
// Output:
// Oslo: Bergen (463) Trondheim (494)
// Bergen: Oslo (463) Stavanger (209) Trondheim (630)
// Trondheim: Oslo (494) Bergen (630)
// Stavanger: Bergen (209)
```

Weights belong next to the target, in a small struct such as `Arc`, if every algorithm reads both. If many algorithms need only the targets, put the weights into a second array with the same indexes. The scans then load only what they use.

The weakness of CSR is change: a new edge would have to move everything after it. What to do depends on how the changes arrive:

- **In batches:** keep the edge list, add to it, and rebuild. In the measurement above, rebuilding took 0.12 seconds for eight million edges.
- **Rare removals:** mark the arc as removed, for example with a negative weight, and let the algorithms skip it. Rebuild when many arcs are marked.
- **All the time:** use `std::vector<std::vector<Arc>>`. If the order of the neighbors doesn't matter, you can remove one by overwriting it with the last element and calling `pop_back()`.

---

## Notes

- Sparse matrices use the same format, and the name comes from there: a row of the matrix is a vertex, and each number that isn't zero is an edge.
- The same layout works whenever items belong to numbered groups: points in the cells of a map, words by first letter, rows by foreign key. See [Find neighbors with a k-d tree or a spatial grid](Find_neighbors_with_a_k-d_tree_or_a_spatial_grid.md).
- A bit matrix for `n` vertices needs `n * n / 8` bytes. With 32-bit targets, it is smaller than CSR once each vertex has more than `n / 32` neighbors on average.
- `offsets_[v + 1] - offsets_[v]` is the number of neighbors, without reading any of them.
- To follow edges backwards, build a second CSR with `from` and `to` exchanged.
