# Write structure-aware fuzzers with FuzzedDataProvider and custom mutators

**Category:** Testing and Verification  
**Standard:** C++20  
**Reference:** <https://github.com/google/fuzzing/blob/master/docs/structure-aware-fuzzing.md>  

---

## Topic Overview

A plain fuzz target treats its input as an opaque byte string, and the fuzzer mutates bytes. Coverage feedback and comparison tracing get it surprisingly far: magic numbers, keywords and length fields are usually discovered in seconds. Some input structure, however, defeats byte mutation completely:

- **Checksums and hashes.** Changing one payload byte invalidates the frame, so almost every mutant is rejected by the first check.
- **Grammars.** A SQL statement or a nested JSON document must be valid all the way through before the interesting code runs.
- **API sequences.** Bugs in a container or a state machine appear only after a particular sequence of calls.

*Structure-aware* fuzzing keeps coverage guidance but makes the inputs respect that structure:

| Technique | Use it for | Setup |
| --- | --- | --- |
| `FuzzedDataProvider` | turning bytes into typed values: integers in a range, enums, strings, call sequences | one header, ships with Clang |
| Custom mutator (`LLVMFuzzerCustomMutator`) | formats with checksums, compression, encryption, length fields that must agree | a function in the target |
| Grammar generation (libprotobuf-mutator, AFL++ grammar mutators) | languages and deeply nested formats | a schema plus a converter |

The fuzz targets in this topic are ordinary libFuzzer targets, built with `clang++ -g -O1 -fsanitize=fuzzer,address`.

---

## Self-Assessment

### Q1: Drive an API with FuzzedDataProvider and check it against a reference model

`FuzzedDataProvider` (`<fuzzer/FuzzedDataProvider.h>`) consumes the input as a stream of typed values, which makes the input a program: which operation, with which argument. Run the same operations on a trusted *reference model* and compare the results after every step. This is differential fuzzing, and it finds logic bugs, not only crashes. Here the code under test is a set stored as a sorted vector, and the model is `std::set`:

```cpp
#include <fuzzer/FuzzedDataProvider.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <vector>

// Code under test: a set of ints stored as a sorted vector.
class SortedVecSet {
public:
    bool insert(int v) {
        auto it = std::lower_bound(items_.begin(), items_.end(), v);
        if (it != items_.end() && *it == v) return false;
        items_.insert(it, v);
        return true;
    }
    bool erase(int v) {
        auto it = std::lower_bound(items_.begin(), items_.end(), v);
        if (it == items_.end()) return false;        // BUG: does not check *it == v
        items_.erase(it);
        return true;
    }
    bool contains(int v) const { return std::binary_search(items_.begin(), items_.end(), v); }
    std::size_t size() const { return items_.size(); }
private:
    std::vector<int> items_;
};

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    FuzzedDataProvider fdp(data, size);
    SortedVecSet set;
    std::set<int> model;                                    // reference implementation
    while (fdp.remaining_bytes() > 0) {
        int v = fdp.ConsumeIntegralInRange<int>(-8, 8);     // small range: values repeat
        switch (fdp.ConsumeIntegralInRange<int>(0, 2)) {
        case 0: if (set.insert(v) != model.insert(v).second) std::abort(); break;
        case 1: if (set.erase(v) != (model.erase(v) == 1)) std::abort(); break;
        case 2: if (set.contains(v) != model.contains(v)) std::abort(); break;
        }
        if (set.size() != model.size()) std::abort();
    }
    return 0;
}
```

With Clang 19 and `-seed=1`, libFuzzer aborted after 40 executions on the 4-byte input `04 00 f9 0a`. Decoded with the same `FuzzedDataProvider` calls, that input means "insert 2, then erase -8". The vector's `erase(-8)` found `lower_bound(-8)` at the element 2, erased it and returned `true`, while the model correctly returned `false`.

Two choices made this fast. The value range `-8..8` makes repeated values likely, so erase and contains hit existing elements. And every result is compared, so a wrong answer is caught at the step where it happens, before it can turn into a crash or disappear. `FuzzedDataProvider` takes integral values from the end of the buffer and bytes and strings from the front. That keeps small mutations local: changing one byte changes one value, not the whole sequence.

### Q2: Keep checksums valid with a custom mutator

This frame format ends with a 32-bit FNV-1a hash of the payload, and frames with a wrong hash are dropped before any parsing. A byte mutation has about a one in four billion (2^32) chance of producing a valid hash, and comparison tracing cannot invert a hash function:

```cpp
#include <cstddef>
#include <cstdint>
#include <cstring>

// Frame layout: [payload bytes...][4-byte FNV-1a hash of the payload]
std::uint32_t fnv1a(const std::uint8_t* p, std::size_t n) {
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

char g_name[8];

void handle_command(const std::uint8_t* p, std::size_t n) {
    if (n > 1 && p[0] == 'N')                 // "N<name>": set the device name
        std::memcpy(g_name, p + 1, n - 1);    // BUG: no check that n - 1 <= sizeof g_name
}

bool parse_frame(const std::uint8_t* data, std::size_t size) {
    if (size < 5) return false;
    std::size_t n = size - 4;
    std::uint32_t stored;
    std::memcpy(&stored, data + n, 4);
    if (stored != fnv1a(data, n)) return false;   // corrupt frame: rejected
    handle_command(data, n);
    return true;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    parse_frame(data, size);
    return 0;
}

extern "C" std::size_t LLVMFuzzerMutate(std::uint8_t* data, std::size_t size, std::size_t max_size);

// Mutate only the payload with libFuzzer's own mutators, then append a valid hash.
extern "C" std::size_t LLVMFuzzerCustomMutator(std::uint8_t* data, std::size_t size,
                                               std::size_t max_size, unsigned int) {
    if (max_size < 5) return 0;
    std::size_t n = size > 4 ? size - 4 : 0;
    if (n == 0) { data[0] = 0; n = 1; }
    n = LLVMFuzzerMutate(data, n, max_size - 4);
    std::uint32_t h = fnv1a(data, n);
    std::memcpy(data + n, &h, 4);
    return n + 4;
}
```

Defining `LLVMFuzzerCustomMutator` *replaces* libFuzzer's mutation step, so the custom mutator must call `LLVMFuzzerMutate` itself. A mutator that only patches a header and returns leaves the payload unchanged forever. The pattern is always the same: strip the structure, mutate the content with `LLVMFuzzerMutate`, rebuild the structure (hash, length fields, compression), and return the new size.

The effect, measured with Clang 19 on Windows (`-seed=1`, ASan):

| Build | Executions | Result |
| --- | --- | --- |
| Without the custom mutator | 25,327,631 in 61 seconds | no crash: never got past the hash check |
| With the custom mutator | about 1,200 | `global-buffer-overflow`, WRITE of size 12, in under a second |

When two inputs should be combined in a structured way (the header of one, the payload of the other), also define `LLVMFuzzerCustomCrossOver`. It has the same contract: produce a valid output and return its size.

### Q3: Generate grammar-valid inputs with libprotobuf-mutator

For languages and nested formats, describe the structure as a protobuf message and let libprotobuf-mutator mutate *messages* instead of bytes. Every mutant is a valid message, which a converter turns into the real input format:

```protobuf
// json_value.proto
syntax = "proto3";

message JsonValue {
    oneof value {
        double number  = 1;
        string text    = 2;
        bool   boolean = 3;
        JsonArray  array  = 4;
        JsonObject object = 5;
    }
}
message JsonArray  { repeated JsonValue items = 1; }
message JsonObject { repeated Member members = 1; }
message Member     { string key = 1; JsonValue value = 2; }
```

```cpp
// json_fuzz.cpp: built against protobuf, libprotobuf-mutator and the parser under test
#include "json_value.pb.h"
#include "src/libfuzzer/libfuzzer_macro.h"   // from libprotobuf-mutator
#include "my_json/parser.h"

#include <string>

void append_json(const JsonValue& v, std::string& out);

void append_escaped(const std::string& s, std::string& out) {
    out += '"';
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;                               // control characters left raw on purpose
    }
    out += '"';
}

void append_json(const JsonValue& v, std::string& out) {
    switch (v.value_case()) {
    case JsonValue::kNumber:  out += std::to_string(v.number()); break;
    case JsonValue::kText:    append_escaped(v.text(), out); break;
    case JsonValue::kBoolean: out += v.boolean() ? "true" : "false"; break;
    case JsonValue::kArray:
        out += '[';
        for (int i = 0; i < v.array().items_size(); ++i) {
            if (i) out += ',';
            append_json(v.array().items(i), out);
        }
        out += ']';
        break;
    case JsonValue::kObject:
        out += '{';
        for (int i = 0; i < v.object().members_size(); ++i) {
            if (i) out += ',';
            append_escaped(v.object().members(i).key(), out);
            out += ':';
            append_json(v.object().members(i).value(), out);
        }
        out += '}';
        break;
    default: out += "null";
    }
}

DEFINE_PROTO_FUZZER(const JsonValue& value) {
    std::string text;
    append_json(value, text);
    if (text.size() > 64 * 1024) return;       // keep executions fast
    auto parsed = my_json::parse(text);        // must not crash or hang
    if (!parsed) return;                       // rejecting invalid input is fine
    std::string once = my_json::serialize(*parsed);
    auto reparsed = my_json::parse(once);
    if (!reparsed || my_json::serialize(*reparsed) != once)
        __builtin_trap();                      // serialize -> parse -> serialize must be stable
}
```

Design points:

- **Keep the converter total and simple.** Every message must produce *some* output. A converter bug looks like a parser bug and wastes triage time.
- **Leave deliberate holes.** Here control characters inside strings are not escaped, and non-finite numbers come out as `nan` or `inf`. So some generated documents are invalid in known, interesting ways. An overly strict generator never tests error handling.
- **Check properties, not just crashes.** The round-trip assertion turns the fuzzer into a correctness test.
- **Keep a byte-level target as well.** A generator only produces what the grammar allows. Bugs in how the parser rejects malformed input are found by raw-byte fuzzing, so run both targets.

When protobuf is too heavy a dependency, start with a dictionary of the grammar's tokens (`-dict=`). It is cheaper and often reaches much of the same code. Move to a grammar generator when coverage stops growing.

---

## Notes

- Measure, don't guess: compare `cov:` and `ft:` between the plain and the structure-aware target after the same run time.
- `FuzzedDataProvider` is header-only and has no other dependencies. `ConsumeIntegralInRange`, `ConsumeEnum`, `ConsumeBool`, `ConsumeRandomLengthString` and `PickValueInArray` cover most needs.
- A custom mutator must be deterministic for a given seed, must not allocate unboundedly, and must return a size no larger than `max_size`.
- Differential fuzzing against a reference implementation (the standard library, an older version, another library) catches wrong answers that no sanitizer can see.
- Save every crashing input as a regression test, as for any other fuzz target.
