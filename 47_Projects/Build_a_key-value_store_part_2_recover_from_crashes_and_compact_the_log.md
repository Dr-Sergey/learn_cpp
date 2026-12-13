# Build a key-value store, part 2: recover from crashes and compact the log

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://riak.com/assets/bitcask-intro.pdf>  

---

## Topic Overview

Part 1 produced a log of checksummed records. This part builds the store on top of it, following the Bitcask design:

- **Writes append to the log first**, then update an in-memory index. The log is the source of truth, and the index is a cache of it.
- **Startup replays the log** in order to rebuild the index. If the log ends in a damaged record, recovery *truncates* the file to its valid prefix, so that new records are appended right after valid ones and not after garbage.
- **Compaction** reclaims space. Every overwrite and delete leaves dead records behind, so the store periodically writes only the live entries to a new file and atomically replaces the old log with it.

This version keeps values in the index for simplicity. Bitcask keeps only each key's file offset in memory and reads values from disk, which supports data sets larger than RAM.

---

## Self-Assessment

### Q1: Implement the store with replay, crash recovery and compaction

The program reuses part 1's record encoding and `read_log` unchanged, and adds the `KvStore` class:

```cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// CRC-32 (IEEE 802.3, the one used by zip, PNG and Ethernet), table-driven.
std::uint32_t crc32(std::string_view data) {
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char b : data) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

// Fixed little-endian encoding, so the file means the same thing on every machine.
void put_u32(std::string& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) out += static_cast<char>((v >> (8 * i)) & 0xFF);
}
std::uint32_t get_u32(std::string_view in) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= std::uint32_t{static_cast<unsigned char>(in[i])} << (8 * i);
    return v;
}

enum class Op : std::uint8_t { put = 1, erase = 2 };

struct Record {
    Op op;
    std::string key, value;
};

// Record layout: [crc32 of the rest][op:1][key length:4][value length:4][key][value]
std::string encode(const Record& r) {
    std::string body;
    body += static_cast<char>(r.op);
    put_u32(body, static_cast<std::uint32_t>(r.key.size()));
    put_u32(body, static_cast<std::uint32_t>(r.value.size()));
    body += r.key;
    body += r.value;
    std::string out;
    put_u32(out, crc32(body));
    return out + body;
}

struct ReadResult {
    std::vector<Record> records;
    std::size_t valid_bytes;       // length of the intact prefix of the log
    std::string stopped_because;   // empty if the whole file was valid
};

ReadResult read_log(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::string data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    ReadResult result{{}, 0, {}};
    std::size_t pos = 0;
    constexpr std::size_t header = 4 + 1 + 4 + 4;
    while (pos < data.size()) {
        std::string_view rest(data.data() + pos, data.size() - pos);
        if (rest.size() < header) { result.stopped_because = "incomplete header"; break; }
        std::uint32_t key_len = get_u32(rest.substr(5)), value_len = get_u32(rest.substr(9));
        if (key_len > (1u << 20) || value_len > (1u << 26)) { result.stopped_because = "implausible length"; break; }
        std::size_t total = header + key_len + value_len;
        if (rest.size() < total) { result.stopped_because = "incomplete record"; break; }
        if (crc32(rest.substr(4, total - 4)) != get_u32(rest)) { result.stopped_because = "checksum mismatch"; break; }
        auto op = static_cast<Op>(rest[4]);
        if (op != Op::put && op != Op::erase) { result.stopped_because = "unknown operation"; break; }
        result.records.push_back({op, std::string(rest.substr(header, key_len)),
                                  std::string(rest.substr(header + key_len, value_len))});
        pos += total;
        result.valid_bytes = pos;
    }
    return result;
}

void append(const std::filesystem::path& path, const Record& r) {
    std::ofstream out(path, std::ios::binary | std::ios::app);
    std::string bytes = encode(r);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

// ---------- the store ----------
struct StringHash {                                       // enables lookup by string_view (C++20)
    using is_transparent = void;
    std::size_t operator()(std::string_view s) const noexcept { return std::hash<std::string_view>{}(s); }
};

class KvStore {
public:
    explicit KvStore(std::filesystem::path path) : path_(std::move(path)) { recover(); }

    void put(const std::string& key, const std::string& value) {
        append(path_, {Op::put, key, value});             // log first: recorded before it becomes visible
        index_.insert_or_assign(key, value);
    }
    bool erase(std::string_view key) {
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        append(path_, {Op::erase, it->first, ""});
        index_.erase(it);
        return true;
    }
    std::optional<std::string> get(std::string_view key) const {
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        return it->second;
    }
    std::size_t size() const noexcept { return index_.size(); }
    std::uintmax_t log_bytes() const { return std::filesystem::file_size(path_); }

    // Rewrite only the live entries into a fresh log, then replace the old log in one rename.
    void compact() {
        std::filesystem::path tmp = path_;
        tmp += ".compact";
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            std::vector<std::pair<std::string, std::string>> live(index_.begin(), index_.end());
            std::sort(live.begin(), live.end());          // deterministic file contents
            for (const auto& [k, v] : live) {
                std::string bytes = encode({Op::put, k, v});
                out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            }
            out.close();
            if (!out) throw std::runtime_error("compaction write failed");
        }
        std::filesystem::rename(tmp, path_);              // replaces the old log
    }

private:
    std::filesystem::path path_;
    std::unordered_map<std::string, std::string, StringHash, std::equal_to<>> index_;

    void recover() {
        if (!std::filesystem::exists(path_)) {
            std::ofstream(path_, std::ios::binary).close();
            return;
        }
        ReadResult r = read_log(path_);
        for (const Record& rec : r.records) {             // replay in order
            if (rec.op == Op::put) index_.insert_or_assign(rec.key, rec.value);
            else index_.erase(rec.key);
        }
        if (std::uintmax_t size = std::filesystem::file_size(path_); size > r.valid_bytes) {
            std::printf("  recovery: %s, cut the log from %ju to %zu bytes\n", r.stopped_because.c_str(),
                        static_cast<std::uintmax_t>(size), r.valid_bytes);
            std::filesystem::resize_file(path_, r.valid_bytes);   // new records must follow valid ones
        }
    }
};

void show(const char* title, const KvStore& s) {
    std::printf("%s: %zu keys, log %ju bytes;", title, s.size(), static_cast<std::uintmax_t>(s.log_bytes()));
    for (const char* k : {"lang", "user:1", "user:2", "visits"}) {
        auto v = s.get(k);
        std::printf(" %s=%s", k, v ? v->c_str() : "-");
    }
    std::printf("\n");
}

int main() {
    const std::filesystem::path file = "data.log";
    std::ofstream(file, std::ios::trunc).close();                  // a fresh store for the demo
    {
        KvStore store(file);
        store.put("user:1", "Ada");
        store.put("user:2", "Linus");
        store.put("lang", "C++");
        for (int i = 1; i <= 50; ++i) store.put("visits", std::to_string(i));   // 49 superseded values
        store.erase("user:2");
        show("before restart", store);
    }

    KvStore reopened(file);                                          // replays the log
    show("after restart", reopened);

    std::uintmax_t good = reopened.log_bytes();
    append(file, {Op::put, "user:3", "Grace"});
    std::filesystem::resize_file(file, good + 7);                    // simulate a crash mid-write
    KvStore recovered(file);
    show("after crash", recovered);

    recovered.compact();
    show("after compaction", recovered);
    KvStore after_compaction(file);
    show("compacted, reopened", after_compaction);
}
// Output:
// before restart: 3 keys, log 1126 bytes; lang=C++ user:1=Ada user:2=- visits=50
// after restart: 3 keys, log 1126 bytes; lang=C++ user:1=Ada user:2=- visits=50
//   recovery: incomplete header, cut the log from 1133 to 1126 bytes
// after crash: 3 keys, log 1126 bytes; lang=C++ user:1=Ada user:2=- visits=50
// after compaction: 3 keys, log 63 bytes; lang=C++ user:1=Ada user:2=- visits=50
// compacted, reopened: 3 keys, log 63 bytes; lang=C++ user:1=Ada user:2=- visits=50
```

Fifty writes to `visits` and a deleted user grow the log to 1,126 bytes for three live keys. Reopening the store replays the log and reaches the same state. After a simulated crash in the middle of a write, recovery cuts off the 7-byte fragment, and the next writes will follow valid data. Compaction rewrites the three live keys into 63 bytes, and the compacted file reopens to the same state. The output is identical on Windows and Linux.

### Q2: Why must recovery truncate the log, and why replay in order?

**Truncation.** Suppose recovery only *ignored* the 7-byte fragment and the next `put` appended after it. The reader would stop at the fragment on the next startup, and everything written after the crash would silently disappear, even though each write had succeeded. Cutting the file back to the end of the last valid record (`std::filesystem::resize_file`) means appended records always follow valid ones.

**Order.** A key's current value is determined by its *last* record. Replaying `put visits=1` up to `put visits=50` in file order leaves 50. A `put` followed by an `erase` of the same key leaves nothing. Any other order gives a state that never existed. This is also why compaction may write the live entries in any order: each key appears exactly once, so the order no longer matters, and sorting them makes the file deterministic.

Two smaller details matter in the index:

- **Heterogeneous lookup.** The map is declared with a transparent hash (`StringHash`) and `std::equal_to<>`, so `get(std::string_view)` looks up without first constructing a `std::string`. Unordered containers gained this in C++20.
- **Log first, then index.** If the append throws (disk full), the index has not changed, so memory and disk still agree.

### Q3: How is compaction made safe against crashes?

Compaction must never leave a moment in which a crash destroys data. The sequence above ensures that:

1. Write the live entries to a *new* file, `data.log.compact`. The old log is untouched, so a crash here leaves the old log complete and a partial temporary file that the next compaction overwrites.
2. Close the new file and check for errors. Any write error must abort the compaction.
3. `std::filesystem::rename(tmp, path_)` replaces the old log in one step. On POSIX file systems, `rename` over an existing file is atomic: other processes and the next startup see either the complete old log or the complete new one, never a mixture. On Windows, the standard library implements it with `MoveFileExW` and `MOVEFILE_REPLACE_EXISTING`, which is the usual way to replace a file there, but its atomicity is not guaranteed as strongly.

For full crash safety across *power loss*, the new file's data must reach the disk before the rename, and on POSIX the directory must be synced after it. Otherwise the rename can be persisted before the data it points to. Standard C++ cannot express "force to disk", which is the subject of part 3.

Exercise: trigger compaction automatically when the log is more than three times larger than its live data, tracking live bytes as entries are written and overwritten.

---

## Notes

- Make the log the source of truth and rebuild the index from it at startup. Write the log first, then update the index.
- After replay, truncate the log to its valid prefix so that new records never follow a damaged one.
- Replay records in file order, since the last record of a key wins. Compaction then writes each live key once.
- Compact by writing a new file and replacing the old one with a single `rename`, so a crash at any point leaves one complete log.
- Use a transparent hash and `std::equal_to<>` to look up `std::string` keys by `std::string_view` without allocating.
