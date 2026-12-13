# Build a key-value store, part 3: concurrent readers and durable writes

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://en.cppreference.com/w/cpp/thread/shared_mutex>  

---

## Topic Overview

Parts 1 and 2 built a crash-tolerant store for a single thread. Real stores serve many readers while writes happen, and they promise that an acknowledged write survives a power failure. This part addresses both:

- **Concurrency.** A `std::shared_mutex` lets any number of readers look up values at the same time, while a writer gets exclusive access for the short moment it appends to the log and updates the index. Readers never see a half-applied write.
- **Durability.** A write passes through three layers: the C library's buffer, the operating system's page cache, and the storage device. `fflush` only moves data from the first to the second. Surviving power loss requires `fsync` (POSIX) or `_commit`/`FlushFileBuffers` (Windows), which standard C++ cannot express. The cost of that call shapes the design of every database.

---

## Self-Assessment

### Q1: Make the store safe for concurrent readers and a writer

```cpp
#include <atomic>
#include <cstdio>
#include <functional>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#include <io.h>                                      // _commit, _fileno
#else
#include <unistd.h>                                  // fsync, fileno
#endif

// The log from parts 1 and 2, reduced to what this part needs: an open append-only file.
class LogFile {
public:
    explicit LogFile(const char* path) : file_(std::fopen(path, "ab")) {
        if (!file_) throw std::runtime_error("cannot open log");
    }
    ~LogFile() { std::fclose(file_); }
    LogFile(const LogFile&) = delete;
    LogFile& operator=(const LogFile&) = delete;

    void append(std::string_view record) {
        if (std::fwrite(record.data(), 1, record.size(), file_) != record.size()) throw std::runtime_error("write failed");
    }
    void flush() {                                   // C buffer -> operating system
        if (std::fflush(file_) != 0) throw std::runtime_error("flush failed");
    }
    void sync() {                                    // operating system -> stable storage
        flush();
#ifdef _WIN32
        int rc = _commit(_fileno(file_));
#else
        int rc = fsync(fileno(file_));
#endif
        if (rc != 0) throw std::runtime_error("sync failed");
    }

private:
    std::FILE* file_;
};

struct StringHash {                                  // transparent: enables find(std::string_view)
    using is_transparent = void;
    std::size_t operator()(std::string_view s) const noexcept { return std::hash<std::string_view>{}(s); }
};

class ConcurrentStore {
public:
    explicit ConcurrentStore(const char* path) : log_(path) {}

    void put(const std::string& key, const std::string& value) {
        std::unique_lock lock(mutex_);               // one writer at a time, and no readers meanwhile
        log_.append(key + '=' + value + '\n');       // simplified record format for this part
        log_.flush();
        index_.insert_or_assign(key, value);
    }

    std::optional<std::string> get(std::string_view key) const {
        std::shared_lock lock(mutex_);               // many readers at once
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        return it->second;                           // copy out while still holding the lock
    }

private:
    mutable std::shared_mutex mutex_;
    LogFile log_;
    std::unordered_map<std::string, std::string, StringHash, std::equal_to<>> index_;
};

int main() {
    std::fclose(std::fopen("concurrent.log", "wb"));  // start with an empty log
    ConcurrentStore store("concurrent.log");
    store.put("counter", "0");

    constexpr int writes = 2000;
    std::atomic<bool> done{false};
    std::atomic<long> reads{0};
    std::atomic<bool> went_backwards{false};

    std::vector<std::thread> readers;
    for (int r = 0; r < 3; ++r)
        readers.emplace_back([&] {
            long last = 0;
            while (!done.load()) {
                long now = std::stol(*store.get("counter"));
                if (now < last) went_backwards = true;   // a reader must never see time run backwards
                last = now;
                reads.fetch_add(1, std::memory_order_relaxed);
            }
        });

    std::thread writer([&] {
        for (int i = 1; i <= writes; ++i) store.put("counter", std::to_string(i));
        done = true;
    });

    writer.join();
    for (auto& t : readers) t.join();
    std::printf("final counter: %s\n", store.get("counter")->c_str());
    std::printf("readers made reads while writing: %s\n", reads.load() > 0 ? "yes" : "no");
    std::printf("a reader ever saw the counter go backwards: %s\n", went_backwards.load() ? "yes" : "no");
}
// Output:
// final counter: 2000
// readers made reads while writing: yes
// a reader ever saw the counter go backwards: no
```

Three reader threads hammer `get` while one writer performs 2,000 updates. No reader ever sees the counter decrease, and the final value is exact. The program runs clean under ThreadSanitizer (g++ on Linux), which would report any read of the index not ordered against the writer.

The details that make it correct:

- **`std::unique_lock` for writes, `std::shared_lock` for reads.** A writer waits until current readers leave, and new readers wait while it writes.
- **The log append and the index update happen under the same lock**, so the order of records in the log is the order of updates in memory. Recovery (part 2) therefore reproduces exactly the state readers observed.
- **`get` copies the value out while holding the lock.** Returning a reference or a `string_view` into the map would let the caller read it after the lock is released, while a writer replaces or frees it.
- **The transparent `StringHash`** is required for `find(std::string_view)`. With `std::hash<std::string_view>`, which has no `is_transparent` member, the heterogeneous `find` is disabled, and both libstdc++ and the MSVC library reject the call.

### Q2: What does it cost to make every write durable?

```cpp
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

void sync_to_disk(std::FILE* f) {
    std::fflush(f);
#ifdef _WIN32
    if (_commit(_fileno(f)) != 0) throw std::runtime_error("sync failed");
#else
    if (fsync(fileno(f)) != 0) throw std::runtime_error("sync failed");
#endif
}

template <class F>
double ms(F f) {
    auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    constexpr int records = 200;
    constexpr std::string_view record = "user:42=a value of moderate size, about sixty bytes long\n";
    std::FILE* f = std::fopen("durability.log", "wb");

    double flushed = ms([&] {
        for (int i = 0; i < records; ++i) { std::fwrite(record.data(), 1, record.size(), f); std::fflush(f); }
    });
    double synced = ms([&] {
        for (int i = 0; i < records; ++i) { std::fwrite(record.data(), 1, record.size(), f); sync_to_disk(f); }
    });
    double grouped = ms([&] {
        for (int i = 0; i < records; ++i) std::fwrite(record.data(), 1, record.size(), f);
        sync_to_disk(f);                                   // group commit: one sync for the batch
    });
    std::fclose(f);
    std::printf("%d records, flush each:  %8.2f ms\n", records, flushed);
    std::printf("%d records, sync each:   %8.2f ms\n", records, synced);
    std::printf("%d records, one sync:    %8.2f ms\n", records, grouped);
}
```

Three runs on Windows (NTFS) and on Linux (ext4 inside WSL2, on the same machine):

| 200 records | Windows | Linux (WSL2) |
| --- | --- | --- |
| `fflush` after each | 0.47 to 0.97 ms | 0.08 to 0.09 ms |
| sync after each | 73.50 to 105.71 ms | 237.87 to 265.54 ms |
| one sync for all 200 (group commit) | 0.40 to 0.55 ms | 1.17 to 1.30 ms |

Each sync waits for the device to confirm that the data is stored, which took roughly 0.4 to 0.5 ms here on Windows and about 1.2 ms under WSL2. That is hundreds of times longer than handing the data to the operating system. Syncing once for the whole batch cost about as much as a *single* sync. That observation is the basis of *group commit*: a store collects the writes that arrive while a sync is in progress and acknowledges all of them with the next sync. Throughput then scales with batch size instead of being capped at one write per sync.

### Q3: What durability guarantee does the store actually give, and how do production systems strengthen it?

With only `fflush`, an acknowledged write survives a *process* crash (the data is in the operating system's cache) but not a power failure or kernel crash. To promise more:

| Technique | What it guarantees |
| --- | --- |
| `fsync`/`_commit` before acknowledging each write | the write survives power loss. It costs one device round trip per write |
| group commit | the same guarantee for every write in a batch, for one round trip per batch |
| `fsync` the *directory* after creating or renaming a file (POSIX) | the file's existence and new name survive, which compaction's rename (part 2) relies on |
| checksums and append-only files (part 1) | a torn or reordered write is detected and cut off, never misread |
| `O_DIRECT`/`FILE_FLAG_NO_BUFFERING`, or `fdatasync` | less double buffering, or a sync without metadata updates. Tuning, not correctness |

Two further cautions. Some storage stacks acknowledge a flush before the data is truly persistent (volatile write caches without power-loss protection, some virtualized disks). Durability is only as strong as the weakest layer, so databases document which settings they rely on. And an error from `fsync` cannot simply be retried: on Linux, a failed `fsync` may have already discarded the dirty pages, so the safe response is to treat the data as lost and recover from the log.

Where to go from here: a production-grade store adds memory-mapped or block-based reads, a hint file so startup does not replay the whole log (Bitcask), sorted runs and compaction levels for range queries (LSM trees, as in LevelDB and RocksDB), and replication. SQLite, LMDB and RocksDB are the usual choices instead of writing your own.

---

## Notes

- Guard the index with a `std::shared_mutex`: shared locks for reads, an exclusive lock for the log append plus the index update.
- Copy values out under the lock. Never return references or views into data a writer may change.
- `fflush` reaches the operating system, `fsync`/`_commit` reaches the device. Only the second survives power loss, and it costs a device round trip.
- Group commit amortizes one sync over many writes. It is how databases combine durability with throughput.
- Test concurrent code under ThreadSanitizer and test crash recovery by damaging files. Both kinds of bug are invisible in ordinary runs.
