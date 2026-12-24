# Sort files larger than memory

**Category:** Algorithms and Data Structures  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/External_sorting>  

---

## Topic Overview

How do you sort 100 GB of log lines with 1 GB of memory? You could map the file into memory and sort pointers to the lines. But then each comparison reads two lines from anywhere in the file, and the system spends its time loading pages. *External sorting* reads and writes files only from start to end:

1. **Make runs.** Read as much as fits into memory, sort it, and write it to a temporary file. Repeat until the input is used up. Each sorted file is called a *run*.
2. **Merge.** Open all runs at once. Repeatedly take the smallest of their first elements and append it to the output.

```text
input   7 3 9 | 1 8 2 | 6 4 5          memory for three values
runs    3 7 9   1 2 8   4 5 6
merge   1 2 3 4 5 6 7 8 9              needs only the first value of each run
```

Databases do the same when a query with `ORDER BY` doesn't fit into memory, and so does the `sort` command.

---

## Self-Assessment

### Q1: Sort the lines of a file with limited memory

```cpp
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <queue>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class TemporaryFile {                                            // deleted at the end, also after an exception
public:
    explicit TemporaryFile(const std::string& name)
        : path_((std::filesystem::temp_directory_path() / name).string()) {}
    TemporaryFile(TemporaryFile&& other) noexcept : path_(std::exchange(other.path_, {})) {}
    ~TemporaryFile() {
        if (!path_.empty()) std::remove(path_.c_str());
    }
    const std::string& path() const { return path_; }

private:
    std::string path_;
};

void write_lines(const std::string& path, const std::vector<std::string>& lines) {
    std::ofstream out(path);
    for (const std::string& line : lines) out << line << '\n';
    if (!out.flush()) throw std::runtime_error("can't write " + path);        // the disk may be full
}

// Sorts the lines of a file, keeping only about `memory` bytes of text in memory. Returns the number of runs.
std::size_t sort_file(const std::string& input, const std::string& output, std::size_t memory) {
    std::ifstream in(input);
    if (!in) throw std::runtime_error("can't read " + input);

    // Phase 1: sort as much as fits into memory, write it to a temporary file, repeat.
    std::vector<TemporaryFile> runs;
    std::vector<std::string> lines;
    std::size_t used = 0;
    auto finish_run = [&] {
        std::ranges::sort(lines);
        runs.emplace_back("sort_run_" + std::to_string(runs.size()) + ".txt");
        write_lines(runs.back().path(), lines);
        lines.clear();
        used = 0;
    };
    for (std::string line; std::getline(in, line);) {
        used += line.size() + sizeof(line);
        lines.push_back(std::move(line));
        if (used >= memory) finish_run();
    }
    if (!lines.empty()) finish_run();

    // Phase 2: merge. Only the first unread line of each run is in memory.
    std::vector<std::ifstream> files;
    using Entry = std::pair<std::string, std::size_t>;           // line, run
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> next;
    auto read_from = [&](std::size_t run) {
        std::string line;
        if (std::getline(files[run], line)) next.emplace(std::move(line), run);
    };
    for (std::size_t run = 0; run < runs.size(); ++run) {
        files.emplace_back(runs[run].path());
        read_from(run);
    }
    std::ofstream out(output);
    while (!next.empty()) {
        const auto [line, run] = next.top();
        next.pop();
        out << line << '\n';
        read_from(run);
    }
    if (!out.flush()) throw std::runtime_error("can't write " + output);
    files.clear();                                               // Windows can't delete a file that is still open
    return runs.size();
}

int main() {
    const TemporaryFile input("sort_input.txt"), output("sort_output.txt");
    std::vector<std::string> lines;
    std::uint32_t state = 1;
    for (int i = 0; i < 20'000; ++i) {
        state = state * 1664525u + 1013904223u;
        lines.push_back("user" + std::to_string(state >> 8) + ",login");
    }
    write_lines(input.path(), lines);

    const std::size_t runs = sort_file(input.path(), output.path(), 100'000);

    std::ranges::sort(lines);
    std::ifstream result(output.path());
    std::size_t same = 0;
    for (std::string line; std::getline(result, line);) same += same < lines.size() && line == lines[same];
    std::cout << runs << " runs, " << same << " of " << lines.size() << " lines in the right place\n";
}
// Output:
// 10 runs, 20000 of 20000 lines in the right place
```

- **Temporary files clean up after themselves.** `TemporaryFile` deletes its file in the destructor, so nothing is left behind if an exception ends the function early. It must be possible to move it, because the vector moves its elements when it grows, but the old object must not delete the file.
- **Every write is checked.** Sorting a large file can fill the disk. `flush()` makes the stream write its data, and only then does the test show whether it worked.
- **Memory is estimated.** The limit counts the text and the string objects. The allocator and the vector's spare capacity come on top, so leave some room.
- **The merge holds one line per run**, plus the buffers of the file streams.

In a real program, use a unique name for the temporary files, for example with the process ID. Two programs that run at the same time would otherwise overwrite each other's runs.

### Q2: How many passes does it take, and what limits the speed?

With `M` bytes of memory, the first phase makes `N / M` runs for an input of `N` bytes. The merge needs a read buffer for each run. So with buffers of `B` bytes, one pass can merge `M / B` runs. Take 1 GB of memory and buffers of 1 MB: one pass merges 1000 runs of 1 GB each. That is enough for a terabyte, so two phases are nearly always sufficient. If there are more runs, or if the system limits the number of open files, merge groups of runs first, and then the results.

This program merges 64 sorted files with different buffer sizes, and with two ways to find the smallest value:

<!-- compile: flags -O2 -->
```cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <vector>

using File = std::unique_ptr<std::FILE, decltype([](std::FILE* f) { std::fclose(f); })>;

File open(const std::string& path, const char* mode) {
    File file(std::fopen(path.c_str(), mode));
    std::setvbuf(file.get(), nullptr, _IONBF, 0);                // no second buffer: every fread is a system call
    return file;
}

constexpr std::uint64_t finished = UINT64_MAX;

class RunReader {                                                // a sorted file of 32-bit numbers
public:
    RunReader(const std::string& path, std::size_t buffer_bytes) : file_(open(path, "rb")), buffer_(buffer_bytes / 4) {}
    std::uint64_t next(std::uint64_t run) {                      // value and run in one number, easy to compare
        if (position_ == count_) {
            count_ = std::fread(buffer_.data(), 4, buffer_.size(), file_.get());
            position_ = 0;
            if (count_ == 0) return finished;
        }
        return std::uint64_t{buffer_[position_++]} << 32 | run;
    }

private:
    File file_;
    std::vector<std::uint32_t> buffer_;
    std::size_t position_ = 0, count_ = 0;
};

template <class Visit>
void merge_with_queue(std::vector<RunReader>& runs, Visit visit) {
    std::priority_queue<std::uint64_t, std::vector<std::uint64_t>, std::greater<>> queue;
    for (std::size_t run = 0; run < runs.size(); ++run) queue.push(runs[run].next(run));
    while (queue.top() != finished) {
        const std::uint64_t entry = queue.top();
        queue.pop();
        visit(static_cast<std::uint32_t>(entry >> 32));
        const std::uint32_t run = static_cast<std::uint32_t>(entry);
        queue.push(runs[run].next(run));
    }
}

class LoserTree {                                                // each inner node remembers who lost the match there
public:
    explicit LoserTree(const std::vector<std::uint64_t>& players) : losers_(players.size()) { winner = play(1, players); }
    void replace_winner(std::uint64_t entry) {                   // repeat only the matches of the old winner
        for (std::size_t node = (static_cast<std::uint32_t>(winner) + losers_.size()) / 2; node > 0; node /= 2) {
            const std::uint64_t other = losers_[node];
            losers_[node] = std::max(entry, other);
            entry = std::min(entry, other);
        }
        winner = entry;
    }
    std::uint64_t winner;

private:
    std::uint64_t play(std::size_t node, const std::vector<std::uint64_t>& players) {
        if (node >= players.size()) return players[node - players.size()];
        const std::uint64_t a = play(2 * node, players), b = play(2 * node + 1, players);
        losers_[node] = std::max(a, b);
        return std::min(a, b);
    }
    std::vector<std::uint64_t> losers_;
};

template <class Visit>
void merge_with_loser_tree(std::vector<RunReader>& runs, Visit visit) {
    std::vector<std::uint64_t> first;
    for (std::size_t run = 0; run < runs.size(); ++run) first.push_back(runs[run].next(run));
    LoserTree tree(first);
    while (tree.winner != finished) {
        visit(static_cast<std::uint32_t>(tree.winner >> 32));
        const std::uint32_t run = static_cast<std::uint32_t>(tree.winner);
        tree.replace_winner(runs[run].next(run));
    }
}

int main() {
    constexpr std::size_t run_count = 64, run_values = 250'000;  // 64 sorted files of 1 MB each
    std::vector<std::string> paths;
    std::uint32_t state = 1;
    for (std::size_t run = 0; run < run_count; ++run) {
        std::vector<std::uint32_t> values(run_values);
        for (std::uint32_t& v : values) v = state = state * 1664525u + 1013904223u;
        std::ranges::sort(values);
        paths.push_back((std::filesystem::temp_directory_path() / ("merge_run_" + std::to_string(run))).string());
        std::fwrite(values.data(), 4, values.size(), open(paths.back(), "wb").get());
    }

    auto measure = [&](std::size_t buffer_bytes, auto merge) {
        double best = 1e300;
        for (int repeat = 0; repeat < 3; ++repeat) {
            const auto start = std::chrono::steady_clock::now();
            std::vector<RunReader> runs;
            for (const std::string& path : paths) runs.emplace_back(path, buffer_bytes);
            std::uint32_t previous = 0;
            std::size_t count = 0;
            bool sorted = true;
            merge(runs, [&](std::uint32_t value) {               // the result is checked instead of written
                sorted &= previous <= value;
                previous = value;
                ++count;
            });
            best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count());
            if (!sorted || count != run_count * run_values) std::puts("WRONG");
        }
        return best / (run_count * run_values);
    };
    for (std::size_t kilobytes : {1, 4, 64, 1024}) {
        const double queue = measure(kilobytes * 1024, [](auto& runs, auto visit) { merge_with_queue(runs, visit); });
        const double tree = measure(kilobytes * 1024, [](auto& runs, auto visit) { merge_with_loser_tree(runs, visit); });
        std::printf("%4zu KB per run:  priority_queue %4.1f ns   loser tree %4.1f ns per value\n", kilobytes, queue, tree);
    }
    for (const std::string& path : paths) std::remove(path.c_str());
}
```

Time per value in nanoseconds for 16 million values, on an Intel Core i5-11400H with an SSD. The ranges come from three program runs:

| Read buffer per run | Clang 19 `-O2`, MSVC library: `std::priority_queue` | Loser tree | g++ 11 `-O2`, libstdc++: `std::priority_queue` | Loser tree |
| --- | --- | --- | --- | --- |
| 1 KB | 32.6 to 34.1 | 14.4 to 15.6 | 29.6 to 31.6 | 11.8 to 12.5 |
| 4 KB | 28.6 to 29.4 | 10.9 to 11.7 | 28.6 to 30.0 | 11.1 to 11.2 |
| 64 KB | 27.9 to 29.6 | 10.8 to 11.9 | 27.1 to 29.7 | 11.4 to 12.4 |
| 1024 KB | 28.6 to 30.5 | 10.5 to 10.7 | 28.4 to 30.4 | 13.6 |

- **The size of the buffers hardly matters here, unless it is tiny.** The files were in the cache of the operating system, so refilling a buffer was only a system call and a copy. A hard disk changes the picture. If each refill moves the read head and takes 10 ms, reading 64 MB in pieces of 4 KB takes more than two minutes, and in pieces of 1 MB less than a second.
- **The heap is what limits the speed.** A `std::priority_queue` can't replace its top element. For each value, `pop()` moves the last element to the top and lets it sink, and `push()` lets the new one rise.
- **A loser tree is made for merging.** Each run has a fixed place, and each inner node stores the loser of the match that was played there. When the winner is replaced, only the matches on its way to the root have to be repeated. For 64 runs, these are six comparisons, and `std::min` and `std::max` need no branches for them. Here, that made the merge more than twice as fast.

### Q3: Sort by one column, and keep the order of equal lines

Users expect that sorting by customer keeps each customer's orders sorted by day. The sort must be *stable*, and it takes two steps to get there: a stable sort for each run, and a merge that prefers the earlier run when the keys are equal:

```cpp
#include <algorithm>
#include <iostream>
#include <queue>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

struct Order {
    std::string customer;
    int day;
};

int main() {
    // Sorted by day. Now sort by customer, and keep each customer's orders in the order of the days.
    const std::vector<Order> orders{{"Moe", 1}, {"Eve", 1}, {"Ann", 2}, {"Eve", 3}, {"Ann", 4},
                                    {"Moe", 5}, {"Ann", 6}, {"Eve", 6}, {"Moe", 7}};

    std::vector<std::vector<Order>> runs;                        // stands for the files
    for (std::size_t first = 0; first < orders.size(); first += 4) {
        const std::size_t last = std::min(first + 4, orders.size());
        std::vector<Order> run(orders.begin() + static_cast<std::ptrdiff_t>(first),
                               orders.begin() + static_cast<std::ptrdiff_t>(last));
        std::ranges::stable_sort(run, {}, &Order::customer);     // 1. a stable sort for each run
        runs.push_back(std::move(run));
    }

    struct Source {
        std::size_t run, position;
    };
    auto comes_later = [&](const Source& a, const Source& b) {   // 2. equal keys: the earlier run goes first
        return std::tie(runs[a.run][a.position].customer, a.run) > std::tie(runs[b.run][b.position].customer, b.run);
    };
    std::priority_queue<Source, std::vector<Source>, decltype(comes_later)> next(comes_later);
    for (std::size_t run = 0; run < runs.size(); ++run) next.push({run, 0});
    while (!next.empty()) {
        const auto [run, position] = next.top();
        next.pop();
        const Order& order = runs[run][position];
        std::cout << order.customer << ' ' << order.day << (order.customer == "Moe" && next.empty() ? "" : ", ");
        if (position + 1 < runs[run].size()) next.push({run, position + 1});
    }
    std::cout << '\n';
}
// Output:
// Ann 2, Ann 4, Ann 6, Eve 1, Eve 3, Eve 6, Moe 1, Moe 5, Moe 7
```

The runs were cut from the input in order, so everything in run 0 stood before everything in run 1. Comparing the pair (key, run number) keeps it that way. The program in Q1 gets this for free, because `std::pair` compares the run number when the lines are equal.

For production use, a few more things are worth the effort:

- **Write the result under a temporary name and rename it at the end.** If the program stops halfway, nobody mistakes the half-written file for the result. It also makes it safe to sort a file "in place".
- **Sort the next run while the previous one is being written.** Reading, sorting and writing keep different parts of the machine busy.
- **Compress the runs.** Sorted data compresses well, and a fast method such as LZ4 often costs less time than it saves on the disk.

Before you write any of this, check whether a tool can do it. `sort -S 1G --parallel=4` handles files of any size. SQLite and DuckDB sort tables that are larger than memory.

---

## Notes

- Open files are limited: 512 streams at once by default in the Microsoft C runtime, and often 1024 file descriptors per process on Linux (`ulimit -n`).
- On Windows, an open file can't be deleted. Close the streams before the temporary files go out of scope, as `files.clear()` does.
- Reading a file with `std::ifstream` in text mode changes line endings on Windows. For binary records, open the files with `std::ios::binary`.
- If the input is almost sorted already, a heap can produce much longer runs than memory would suggest. The method is called *replacement selection*.
