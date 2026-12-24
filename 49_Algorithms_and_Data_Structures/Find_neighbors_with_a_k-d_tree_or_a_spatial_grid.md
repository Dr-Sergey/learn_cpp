# Find neighbors with a k-d tree or a spatial grid

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/K-d_tree>  

---

## Topic Overview

Which charging station is closest? Which particles touch each other? Which players are near this explosion? Checking every point answers these questions, but the time grows with the number of points, for every single query. A sorted array doesn't help either, because two points can be close in one coordinate and far apart in the other.

There are two basic ways to divide the space:

| | Uniform grid | k-d tree |
| --- | --- | --- |
| Idea | Cells of the same size, each with a list of its points | Split the points at the median, first by x, then by y, and so on |
| Build | O(n), two passes over the points | O(n log n) |
| Adapts to crowded and empty areas | No | Yes |
| Best for | Points that are spread evenly, searches with a fixed radius, points that move all the time | Uneven data, "the closest point", three or more dimensions |

Both can be stored without any pointers. The tree on this page is nothing but the array of points in a clever order.

---

## Self-Assessment

### Q1: Find the closest point with a k-d tree

```cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <utility>
#include <vector>

using Point = std::array<int, 2>;                                // x and y in meters

long long squared_distance(const Point& a, const Point& b) {
    const long long dx = a[0] - b[0], dy = a[1] - b[1];
    return dx * dx + dy * dy;                                    // no square root needed to compare distances
}

class KdTree {
public:
    explicit KdTree(std::vector<Point> points) : points_(std::move(points)) { build(0, points_.size(), 0); }

    Point nearest(const Point& target) const {                   // the tree must not be empty
        Best best;
        search(0, points_.size(), 0, target, best);
        return best.point;
    }
    mutable long long visited = 0;                               // for this example only

private:
    struct Best {
        Point point{};
        long long distance = std::numeric_limits<long long>::max();
    };

    // Puts the median of [first, last) in the middle, smaller points before it, larger ones after it.
    // Both halves are then divided the same way, by the other coordinate.
    void build(std::size_t first, std::size_t last, int axis) {
        if (last - first < 2) return;
        const std::size_t middle = first + (last - first) / 2;
        const auto at = [&](std::size_t i) { return points_.begin() + static_cast<std::ptrdiff_t>(i); };
        std::ranges::nth_element(at(first), at(middle), at(last), {},
                                 [axis](const Point& p) { return std::pair(p[axis], p[1 - axis]); });
        build(first, middle, 1 - axis);
        build(middle + 1, last, 1 - axis);
    }

    void search(std::size_t first, std::size_t last, int axis, const Point& target, Best& best) const {
        if (first == last) return;
        ++visited;
        const std::size_t middle = first + (last - first) / 2;
        const Point& p = points_[middle];
        if (const long long d = squared_distance(p, target); d < best.distance) best = {p, d};

        const long long gap = target[axis] - p[axis];            // distance to the dividing line
        if (gap < 0) {
            search(first, middle, 1 - axis, target, best);       // the side with the target first
            if (gap * gap < best.distance) search(middle + 1, last, 1 - axis, target, best);
        } else {
            search(middle + 1, last, 1 - axis, target, best);
            if (gap * gap < best.distance) search(first, middle, 1 - axis, target, best);
        }
    }

    std::vector<Point> points_;
};

int main() {
    std::uint64_t state = 1;
    auto random_point = [&] {                                    // a fixed generator: the same points everywhere
        state = state * 6364136223846793005u + 1442695040888963407u;
        return Point{static_cast<int>((state >> 44) % 100'000), static_cast<int>((state >> 24) % 100'000)};
    };
    for (int count : {1'000, 100'000}) {
        std::vector<Point> points(count);
        std::ranges::generate(points, random_point);
        const KdTree tree(points);

        int wrong = 0;
        for (int i = 0; i < 100; ++i) {
            const Point target = random_point();
            long long expected = std::numeric_limits<long long>::max();
            for (const Point& p : points) expected = std::min(expected, squared_distance(p, target));
            wrong += squared_distance(tree.nearest(target), target) != expected;
        }
        std::cout << count << " points: " << tree.visited / 100 << " visited per query, " << wrong << " wrong\n";
    }
}
// Output:
// 1000 points: 15 visited per query, 0 wrong
// 100000 points: 23 visited per query, 0 wrong
```

- **`std::nth_element` builds the tree.** It puts the median in the middle, everything smaller before it and everything larger after it, in linear time on average. The middle of each range is the node, and the two halves are its children. So the tree needs no links and no extra memory.
- **The search goes to the side of the target first.** That quickly finds a point that is close.
- **Then it skips what it can.** `gap` is the distance to the dividing line. If the best point so far is closer than that line, nothing on the other side can be better, and all points there are skipped at once.

With 1000 points, a query visits 15 of them on average, and with 100,000 points only 23. The test compares the distances and not the points, because two points can be equally close.

### Q2: Find all points within a radius with a grid

If the search radius is known in advance, make the cells exactly that wide. All neighbors of a point are then in its own cell or in one of the eight around it:

```cpp
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

struct Point {
    int x, y;
};

class Grid {                                                     // square cells, as wide as the search radius
public:
    Grid(const std::vector<Point>& points, int width, int height, int radius)
        : radius_(radius), columns_(width / radius + 1), rows_(height / radius + 1),
          offsets_(columns_ * rows_ + 1), points_(points.size()) {
        for (const Point& p : points) ++offsets_[cell_of(p) + 1];
        for (std::size_t c = 1; c < offsets_.size(); ++c) offsets_[c] += offsets_[c - 1];
        std::vector<int> next(offsets_.begin(), offsets_.end() - 1);
        for (const Point& p : points) points_[next[cell_of(p)]++] = p;       // the points of a cell lie side by side
    }

    template <class Visit>
    void for_each_near(const Point& center, Visit visit) const { // all points within the radius
        const int column = center.x / radius_, row = center.y / radius_;
        for (int r = std::max(row - 1, 0); r <= std::min(row + 1, rows_ - 1); ++r) {
            const int first = r * columns_ + std::max(column - 1, 0), last = r * columns_ + std::min(column + 1, columns_ - 1);
            for (int i = offsets_[first]; i < offsets_[last + 1]; ++i) {     // up to three cells in one go
                const long long dx = points_[i].x - center.x, dy = points_[i].y - center.y;
                if (dx * dx + dy * dy <= static_cast<long long>(radius_) * radius_) visit(points_[i]);
            }
        }
    }

private:
    int cell_of(const Point& p) const { return p.y / radius_ * columns_ + p.x / radius_; }
    int radius_, columns_, rows_;
    std::vector<int> offsets_;                                   // compressed sparse rows: cell -> points
    std::vector<Point> points_;
};

int main() {
    std::vector<Point> points(5'000);
    std::uint64_t state = 1;
    for (Point& p : points) {
        state = state * 6364136223846793005u + 1442695040888963407u;
        p = {static_cast<int>((state >> 44) % 10'000), static_cast<int>((state >> 24) % 10'000)};
    }
    const Grid grid(points, 10'000, 10'000, 200);

    long long pairs = 0, expected = 0;
    for (const Point& a : points) {
        grid.for_each_near(a, [&](const Point&) { ++pairs; });
        for (const Point& b : points) {
            const long long dx = a.x - b.x, dy = a.y - b.y;
            expected += dx * dx + dy * dy <= 200 * 200;
        }
    }
    std::cout << pairs << " neighbors found, " << expected << " expected\n";
}
// Output:
// 35830 neighbors found, 35830 expected
```

- **The grid is a graph in compressed sparse rows.** Cells take the place of vertices, and points take the place of neighbors. Building it takes two passes over the points and three allocations, no matter how many cells there are.
- **Cells in the same row are adjacent in memory.** So the inner loop reads three cells in one go.
- **Rebuilding is cheap.** In a simulation, the points move in every step. Building a new grid each time is usually simpler and faster than updating the old one.

For an unlimited area, compute a hash value from the row and the column and use it as the cell number. Then only the cells that contain points need memory. Different cells can share a number. The distance check removes points from the wrong cell, but if two of the nine cells of one query share a number, visit it only once, or you will find the same points twice.

### Q3: Which one is faster?

This program looks for the closest point among 500,000, once with points that are spread evenly, and once with points in 50 dense clusters, like the inhabitants of towns. The grid has cells for two points on average, and searches in growing rings around the target:

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <numbers>
#include <utility>
#include <vector>

using Point = std::array<float, 2>;                              // both coordinates between 0 and 1

float squared_distance(const Point& a, const Point& b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1];
    return dx * dx + dy * dy;
}

class KdTree {                                                   // as in Q1
public:
    explicit KdTree(std::vector<Point> points) : points_(std::move(points)) { build(0, points_.size(), 0); }
    float nearest(const Point& target) const {
        float best = std::numeric_limits<float>::max();
        search(0, points_.size(), 0, target, best);
        return best;
    }

private:
    void build(std::size_t first, std::size_t last, int axis) {
        if (last - first < 2) return;
        const std::size_t middle = first + (last - first) / 2;
        std::nth_element(points_.data() + first, points_.data() + middle, points_.data() + last,
                         [axis](const Point& a, const Point& b) { return a[axis] < b[axis]; });
        build(first, middle, 1 - axis);
        build(middle + 1, last, 1 - axis);
    }
    void search(std::size_t first, std::size_t last, int axis, const Point& target, float& best) const {
        if (first == last) return;
        const std::size_t middle = first + (last - first) / 2;
        const Point& p = points_[middle];
        best = std::min(best, squared_distance(p, target));
        const float gap = target[axis] - p[axis];
        if (gap < 0) {
            search(first, middle, 1 - axis, target, best);
            if (gap * gap < best) search(middle + 1, last, 1 - axis, target, best);
        } else {
            search(middle + 1, last, 1 - axis, target, best);
            if (gap * gap < best) search(first, middle, 1 - axis, target, best);
        }
    }
    std::vector<Point> points_;
};

class Grid {                                                     // about two points per cell on average
public:
    explicit Grid(const std::vector<Point>& points)
        : side_(static_cast<int>(std::sqrt(points.size() / 2.0)) + 1), offsets_(side_ * side_ + 1), points_(points.size()) {
        for (const Point& p : points) ++offsets_[cell_of(p) + 1];
        for (std::size_t c = 1; c < offsets_.size(); ++c) offsets_[c] += offsets_[c - 1];
        std::vector<int> next(offsets_.begin(), offsets_.end() - 1);
        for (const Point& p : points) points_[next[cell_of(p)]++] = p;
    }
    float nearest(const Point& target) const {                   // look at rings of cells around the target
        float best = std::numeric_limits<float>::max();
        const int column = coordinate(target[0]), row = coordinate(target[1]);
        for (int ring = 0; ring < side_; ++ring) {
            for (int r = std::max(row - ring, 0); r <= std::min(row + ring, side_ - 1); ++r) {
                const bool edge = r == row - ring || r == row + ring;
                for (int c = column - ring; c <= column + ring; c += edge || ring == 0 ? 1 : 2 * ring)
                    if (c >= 0 && c < side_)
                        for (int i = offsets_[r * side_ + c]; i < offsets_[r * side_ + c + 1]; ++i)
                            best = std::min(best, squared_distance(points_[i], target));
            }
            const float safe = static_cast<float>(ring) / static_cast<float>(side_);
            if (best <= safe * safe) break;                      // every cell outside is farther away than this
        }
        return best;
    }

private:
    int coordinate(float v) const { return std::min(static_cast<int>(v * static_cast<float>(side_)), side_ - 1); }
    int cell_of(const Point& p) const { return coordinate(p[1]) * side_ + coordinate(p[0]); }
    int side_;
    std::vector<int> offsets_;
    std::vector<Point> points_;
};

template <class F>
double best_ms(int runs, F f) {
    double best = 1e300;
    for (int i = 0; i < runs; ++i) {
        const auto start = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    return best;
}

std::uint64_t state = 1;
float random_float() {                                           // a fixed generator: the same points everywhere
    state = state * 6364136223846793005u + 1442695040888963407u;
    return static_cast<float>(state >> 40) / static_cast<float>(1 << 24);
}

int main() {
    const int count = 500'000, queries = 200'000;
    for (bool clustered : {false, true}) {
        std::vector<Point> points(count), targets(queries);
        std::vector<Point> towns(50);
        for (Point& t : towns) t = {random_float(), random_float()};
        auto random_point = [&]() -> Point {
            if (!clustered) return {random_float(), random_float()};
            const Point& town = towns[static_cast<std::size_t>(random_float() * 50)];
            const float distance = 0.002f * std::sqrt(-2 * std::log(1 - random_float()));     // normal distribution
            const float angle = 2 * std::numbers::pi_v<float> * random_float();
            return {std::clamp(town[0] + distance * std::cos(angle), 0.0f, 1.0f),
                    std::clamp(town[1] + distance * std::sin(angle), 0.0f, 1.0f)};
        };
        std::ranges::generate(points, random_point);
        std::ranges::generate(targets, random_point);

        const double tree_build = best_ms(3, [&] { KdTree tree(points); });
        const double grid_build = best_ms(3, [&] { Grid grid(points); });
        const KdTree tree(points);
        const Grid grid(points);
        std::vector<float> a(queries), b(queries);
        const double tree_ms = best_ms(5, [&] { for (int i = 0; i < queries; ++i) a[i] = tree.nearest(targets[i]); });
        const double grid_ms = best_ms(clustered ? 1 : 5, [&] { for (int i = 0; i < queries; ++i) b[i] = grid.nearest(targets[i]); });
        float sum = 0;
        const double all_us = best_ms(5, [&] {
            for (int i = 0; i < 20; ++i) {
                float best = std::numeric_limits<float>::max();
                for (const Point& p : points) best = std::min(best, squared_distance(p, targets[i]));
                sum += best;
            }
        }) * 1000 / 20;
        std::printf("%-9s k-d tree: build %3.0f ms, %4.0f ns per query   grid: build %3.0f ms, %6.0f ns per query   "
                    "all points: %.0f us per query   %s (%g)\n", clustered ? "clustered" : "uniform", tree_build,
                    tree_ms * 1e6 / queries, grid_build, grid_ms * 1e6 / queries, all_us, a == b ? "same" : "DIFFERENT", sum);
    }
}
```

Measured on an Intel Core i5-11400H. The ranges come from three program runs:

| Points |  | Clang 19 `-O2`, MSVC library | g++ 11 `-O2`, libstdc++ |
| --- | --- | --- | --- |
| Even | k-d tree, build (ms) | 89 | 68 to 71 |
| Even | k-d tree, one query (ns) | 266 to 270 | 224 to 234 |
| Even | Grid, build (ms) | 4 | 3 to 4 |
| Even | Grid, one query (ns) | 107 to 111 | 109 to 113 |
| Even | Check all points (µs) | 449 to 452 | 442 to 466 |
| Clustered | k-d tree, build (ms) | 86 | 64 to 67 |
| Clustered | k-d tree, one query (ns) | 281 to 285 | 237 to 248 |
| Clustered | Grid, build (ms) | 3 | 2 to 3 |
| Clustered | Grid, one query (ns) | 4,616 to 4,676 | 4,556 to 5,153 |
| Clustered | Check all points (µs) | 448 to 463 | 442 to 460 |

- **Points that are spread evenly:** the grid answers a query more than twice as fast, and it is built more than ten times as fast. It computes the right cell directly, instead of deciding between left and right at every level.
- **Clustered points:** the grid becomes many times slower. Most cells are empty, and a few contain hundreds of points that all have to be checked. The k-d tree doesn't care, because it divides the points and not the space.
- **Both beat checking all points**, by a factor of about 100 to 4000. That is with 500,000 points. For a few dozen, a simple loop is the fastest solution, and the simplest.

If your data is uneven and you still want a grid, use several grids with different cell sizes, or divide crowded cells again. The second idea leads to the quadtree.

---

## Notes

- Compare squared distances. The square root doesn't change the order, and it costs time.
- With many dimensions, a k-d tree has to look at almost all points, because nearly everything is close to some dividing plane. From about 10 to 20 dimensions on, use approximate methods such as HNSW, which many vector databases use.
- For points that are added and removed one by one, a quadtree or an R-tree is a better fit. An R-tree can also store rectangles, so it is common in geographic databases. `boost::geometry::index::rtree` is a tested implementation.
- Latitude and longitude are not flat coordinates. Near the poles, one degree of longitude is only a short distance. Convert the points to 3D coordinates on a sphere, or use a library for geographic data.
- To find the `k` closest points, keep the best `k` in a `std::priority_queue`, and compare `gap` with the worst of them.
