# Build a key-value store, part 1: an append-only log with checksummed records

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://en.wikipedia.org/wiki/Cyclic_redundancy_check>  

---

## Topic Overview

This project builds a small persistent key-value store, `put(key, value)`, `get(key)` and `erase(key)`, that survives crashes. It is the core design of Bitcask and of the write-ahead logs in databases:

1. **The log** (this part): every change is *appended* to a file as a self-checking record. Existing bytes are never overwritten, so a crash can only damage the end of the file.
2. **The store**: an in-memory index rebuilt by replaying the log at startup, truncation of a damaged tail, and compaction to reclaim space.
3. **Concurrency and durability**: readers and a writer sharing the store safely, and what it takes to make a write survive power loss.

An append-only log makes crash recovery simple: after a crash the file is a valid log followed, at worst, by one partially written record. The recovery job is to find exactly where the valid prefix ends, so every record carries its length and a checksum:

```text
offset  0       4    5            9            13       13+k        13+k+v
        [crc32][op] [key length] [value length] [key...] [value...]
         |      └──────────── covered by the crc32 ────────────────┘
         └ little-endian u32, like every number in the file
```

---

## Self-Assessment

### Q1: Encode, append and read back checksummed records, and detect damage

```cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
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

void show(const char* title, const std::filesystem::path& path) {
    ReadResult r = read_log(path);
    std::printf("%s: %zu records, %zu of %ju bytes valid%s%s\n", title, r.records.size(), r.valid_bytes,
                static_cast<std::uintmax_t>(std::filesystem::file_size(path)),
                r.stopped_because.empty() ? "" : ", stopped: ", r.stopped_because.c_str());
    for (const Record& rec : r.records)
        std::printf("  %s %s%s%s\n", rec.op == Op::put ? "put" : "erase", rec.key.c_str(),
                    rec.op == Op::put ? " = " : "", rec.value.c_str());
}

int main() {
    std::printf("crc32(\"123456789\") = %08x\n", crc32("123456789"));   // the standard check value

    const std::filesystem::path log = "store.log";
    std::ofstream(log, std::ios::binary | std::ios::trunc).close();      // start empty
    append(log, {Op::put, "user:1", "Ada"});
    append(log, {Op::put, "user:2", "Linus"});
    append(log, {Op::erase, "user:1", ""});
    show("intact log", log);

    auto size = std::filesystem::file_size(log);
    append(log, {Op::put, "user:3", "Grace"});
    std::filesystem::resize_file(log, size + 10);                         // a crash in the middle of a write
    show("torn last write", log);

    std::filesystem::resize_file(log, size);
    {
        std::fstream f(log, std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(43);                                                      // one flipped byte in record 2's value
        f.put('X');
    }
    show("corrupted record", log);
}
// Output:
// crc32("123456789") = cbf43926
// intact log: 3 records, 65 of 65 bytes valid
//   put user:1 = Ada
//   put user:2 = Linus
//   erase user:1
// torn last write: 3 records, 65 of 75 bytes valid, stopped: incomplete header
//   put user:1 = Ada
//   put user:2 = Linus
//   erase user:1
// corrupted record: 1 records, 22 of 65 bytes valid, stopped: checksum mismatch
//   put user:1 = Ada
```

The first line checks the CRC implementation against the standard check value, `cbf43926` for the ASCII string `123456789`. The demo then simulates two failures. In the *torn write*, only 10 bytes of the fourth record reached the file, so the reader keeps the 65 valid bytes and reports where the damage starts. In the *corrupted record*, one byte inside the second record's value was changed, the checksum no longer matches, and reading stops after the first record. Windows and Linux produce identical files and identical output, because every number is encoded explicitly.

### Q2: Why an explicit byte format instead of writing structs, and why a checksum?

Writing a struct with `out.write(reinterpret_cast<const char*>(&header), sizeof header)` is shorter, but the file would then depend on the compiler and the machine:

- **Byte order.** The same `std::uint32_t` is stored differently on little- and big-endian machines.
- **Padding.** `struct { std::uint32_t crc; std::uint8_t op; std::uint32_t key_len; }` usually has three invisible padding bytes after `op`, whose contents are indeterminate and which differ in layout between ABIs.
- **Type sizes.** `long` is 4 bytes on Windows and 8 bytes on 64-bit Linux.

`put_u32` and `get_u32` write and read each byte with shifts, which is portable, unambiguous, and still fast. The file format is now a specification that any language could implement.

The checksum detects what lengths cannot. A torn write leaves a record shorter than its header claims, which the length check catches. But a crash can also leave garbage in a region the file system had already extended, and disks and controllers occasionally return wrong data. The CRC-32 over everything but itself detects any single burst error up to 32 bits and almost all random corruption. Checking the lengths for plausibility *before* using them (`implausible length`) matters as well: a corrupted length field must not make the reader allocate four gigabytes or read far past the end.

### Q3: Where must recovery stop, and why not skip a bad record and continue?

The reader stops at the *first* problem and treats everything after it as lost. Skipping a bad record and resynchronizing on the next valid-looking one is tempting, but dangerous:

- The bad record's length field is itself untrusted, so the reader doesn't know where the next record starts.
- A "record" found by scanning forward may be accidental bytes that happen to pass the checks, or a fragment of an old, superseded write.
- Most importantly, the operations are ordered. Applying a later `erase` without the `put` that came before it, or a later `put` without an earlier `erase`, produces a state that never existed.

So recovery truncates the log to its valid prefix (part 2) and accepts losing the operations after a crash point. Losing *acknowledged* operations is prevented by flushing to stable storage before acknowledging them (part 3), so that the only possible loss is the write that was in progress.

Exercise: add a magic number and a format version at the start of the file, and make `read_log` refuse files it does not recognize.

---

## Notes

- Append-only logs never overwrite existing data, so a crash can only damage the end. Recovery finds the longest valid prefix.
- Encode every number explicitly, with a fixed width and byte order. Never write raw structs to files meant to be read by another build or machine.
- Protect each record with a checksum (CRC-32 or stronger) and its own length, and check lengths for plausibility before trusting them.
- Stop at the first damaged record. Skipping ahead can replay a state that never existed.
- Test recovery by damaging files deliberately: truncate them (`std::filesystem::resize_file`) and flip bytes, exactly as the demo does.
