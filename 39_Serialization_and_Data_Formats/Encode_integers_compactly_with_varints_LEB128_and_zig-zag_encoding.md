# Encode integers compactly with varints (LEB128) and zig-zag encoding

**Category:** Serialization and Data Formats  
**Standard:** C++20  
**Reference:** <https://protobuf.dev/programming-guides/encoding/>  

---

## Topic Overview

Most integers in real data are small: lengths, counts, enum values, deltas between timestamps. Writing every one of them as a fixed 4 or 8 bytes wastes most of the space. A *variable-length integer* (varint) spends one byte on small values and more only when needed. The format used by Protocol Buffers, WebAssembly, DWARF debug info and many others is **LEB128** (Little-Endian Base 128):

- Split the value into groups of 7 bits, least significant group first.
- Write each group as one byte, and set the high bit (`0x80`) on every byte except the last, meaning "more bytes follow".

| Value | Bytes needed | Encoding |
| --- | --- | --- |
| 0-127 | 1 | `0xxxxxxx` |
| 128-16,383 | 2 | `1xxxxxxx 0xxxxxxx` |
| up to 2^21 - 1 | 3 | |
| `UINT32_MAX` | 5 | |
| `UINT64_MAX` | 10 | the 10th byte carries only 1 bit |

Varints have a weakness: negative numbers. In two's complement, -1 is all ones, so it takes the maximum 10 bytes. **Zig-zag encoding** fixes that by interleaving negative and positive values (0, -1, 1, -2, 2, ... map to 0, 1, 2, 3, 4, ...) before the varint step, so values close to zero stay short whatever their sign. Protocol Buffers uses plain varints for `int32`/`int64`/`uint*` fields and zig-zag for `sint32`/`sint64`.

The trade-off is speed and random access: a varint must be decoded byte by byte, and you cannot jump to the n-th integer in a buffer without decoding everything before it.

---

## Self-Assessment

### Q1: Implement an LEB128 encoder and show the encodings

```cpp
#include <cstdint>
#include <cstdio>
#include <vector>

// Unsigned LEB128 ("varint" in Protocol Buffers): 7 bits per byte,
// least significant group first, high bit set on every byte but the last.
void put_varint(std::vector<std::uint8_t>& out, std::uint64_t v) {
    while (v >= 0x80) {
        out.push_back(static_cast<std::uint8_t>(v | 0x80));  // low 7 bits + "more" flag
        v >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(v));            // last byte: flag clear
}

void dump(const char* label, std::uint64_t v) {
    std::vector<std::uint8_t> buf;
    put_varint(buf, v);
    std::printf("%-22s -> %zu byte%s:", label, buf.size(), buf.size() == 1 ? " " : "s");
    for (auto b : buf) std::printf(" %02X", b);
    std::printf("\n");
}

int main() {
    dump("1", 1);
    dump("127", 127);
    dump("128", 128);
    dump("300", 300);
    dump("16383", 16383);
    dump("16384", 16384);
    dump("UINT32_MAX", UINT32_MAX);
    dump("UINT64_MAX", UINT64_MAX);
}
```

Output:

```text
1                      -> 1 byte : 01
127                    -> 1 byte : 7F
128                    -> 2 bytes: 80 01
300                    -> 2 bytes: AC 02
16383                  -> 2 bytes: FF 7F
16384                  -> 3 bytes: 80 80 01
UINT32_MAX             -> 5 bytes: FF FF FF FF 0F
UINT64_MAX             -> 10 bytes: FF FF FF FF FF FF FF FF FF 01
```

Read `300` (binary `1 0010 1100`) backwards from the bytes: `AC` is `1 0101100`, so "more follows" and the low 7 bits are `0101100`; `02` is `0 0000010`, the last byte, contributing `0000010`. Putting the groups back in order gives `0000010 0101100` = 300. This is the same example the Protocol Buffers encoding guide uses.

### Q2: Why do negative numbers need zig-zag encoding?

Cast to unsigned, a small negative number has all its high bits set, so a plain varint needs all 10 bytes. Zig-zag moves the sign into the lowest bit:

```cpp
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

// Zig-zag maps signed to unsigned so that small magnitudes stay small:
// 0 -> 0, -1 -> 1, 1 -> 2, -2 -> 3, 2 -> 4, ...
constexpr std::uint64_t zigzag_encode(std::int64_t n) {
    // (n << 1) moves the magnitude up; (n >> 63) is all ones for negatives.
    // Shift as unsigned: left-shifting a negative signed value was UB before C++20.
    return (static_cast<std::uint64_t>(n) << 1) ^ static_cast<std::uint64_t>(n >> 63);
}
constexpr std::int64_t zigzag_decode(std::uint64_t z) {
    return static_cast<std::int64_t>((z >> 1) ^ (~(z & 1) + 1));
}

std::size_t varint_size(std::uint64_t v) {
    std::size_t n = 1;
    while (v >= 0x80) { v >>= 7; ++n; }
    return n;
}

static_assert(zigzag_encode(0) == 0 && zigzag_encode(-1) == 1 && zigzag_encode(1) == 2);
static_assert(zigzag_decode(zigzag_encode(std::numeric_limits<std::int64_t>::min()))
              == std::numeric_limits<std::int64_t>::min());

int main() {
    for (std::int64_t n : {0LL, -1LL, 1LL, -2LL, 63LL, -64LL, 64LL, -1000LL}) {
        std::uint64_t z = zigzag_encode(n);
        std::printf("%6lld -> zigzag %4llu: %zu byte(s); as plain two's complement: %zu byte(s)\n",
                    static_cast<long long>(n), static_cast<unsigned long long>(z),
                    varint_size(z), varint_size(static_cast<std::uint64_t>(n)));
    }
}
```

Output:

```text
     0 -> zigzag    0: 1 byte(s); as plain two's complement: 1 byte(s)
    -1 -> zigzag    1: 1 byte(s); as plain two's complement: 10 byte(s)
     1 -> zigzag    2: 1 byte(s); as plain two's complement: 1 byte(s)
    -2 -> zigzag    3: 1 byte(s); as plain two's complement: 10 byte(s)
    63 -> zigzag  126: 1 byte(s); as plain two's complement: 1 byte(s)
   -64 -> zigzag  127: 1 byte(s); as plain two's complement: 10 byte(s)
    64 -> zigzag  128: 2 byte(s); as plain two's complement: 1 byte(s)
 -1000 -> zigzag 1999: 2 byte(s); as plain two's complement: 10 byte(s)
```

The cost is one bit: zig-zag needs a second byte from 64 upwards instead of from 128. So use zig-zag for fields that are often negative (deltas, offsets, temperatures) and plain varints for values that are never negative (sizes, counts, IDs). The `static_assert`s check the edge case that hand-written versions most often get wrong: `INT64_MIN` must survive the round trip.

### Q3: Decode varints from untrusted input safely

A decoder runs on bytes from a file or the network, so it must handle two kinds of malformed input without reading out of bounds: a buffer that ends while the "more" flag is still set, and an encoding that is too long for 64 bits:

```cpp
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>

enum class VarintError { truncated, too_long };

struct Decoded {
    std::uint64_t value;
    std::size_t length;     // bytes consumed
};

// Decode one varint from untrusted input. Never reads past `in`, and rejects
// encodings longer than 10 bytes or whose 10th byte carries more than 1 bit.
std::optional<Decoded> get_varint(std::span<const std::uint8_t> in, VarintError* err = nullptr) {
    std::uint64_t result = 0;
    for (std::size_t i = 0; i < in.size(); ++i) {
        std::uint8_t byte = in[i];
        if (i == 9 && byte > 0x01) {                    // bits beyond 64: invalid
            if (err) *err = VarintError::too_long;
            return std::nullopt;
        }
        result |= static_cast<std::uint64_t>(byte & 0x7F) << (7 * i);
        if ((byte & 0x80) == 0) return Decoded{result, i + 1};
        if (i == 9) break;                              // 10th byte had "more" set
    }
    if (err) *err = in.size() >= 10 ? VarintError::too_long : VarintError::truncated;
    return std::nullopt;
}

void test(const char* label, std::span<const std::uint8_t> bytes) {
    VarintError err{};
    if (auto d = get_varint(bytes, &err))
        std::printf("%-18s value %llu, %zu byte(s)\n", label,
                    static_cast<unsigned long long>(d->value), d->length);
    else
        std::printf("%-18s error: %s\n", label,
                    err == VarintError::truncated ? "truncated" : "too long");
}

int main() {
    const std::uint8_t ok[]        = {0xAC, 0x02, 0xFF};      // 300, then the next field
    const std::uint8_t truncated[] = {0xAC};                  // "more" flag, then nothing
    const std::uint8_t max64[]     = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01};
    const std::uint8_t overflow[]  = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F};
    const std::uint8_t eleven[]    = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01};
    test("AC 02 FF", ok);
    test("AC", truncated);
    test("UINT64_MAX", max64);
    test("10th byte 7F", overflow);
    test("11 bytes", eleven);
}
```

Output:

```text
AC 02 FF           value 300, 2 byte(s)
AC                 error: truncated
UINT64_MAX         value 18446744073709551615, 10 byte(s)
10th byte 7F       error: too long
11 bytes           error: too long
```

Three details matter. The loop index is bounded by `in.size()`, so truncated input cannot cause an out-of-bounds read. The shift amount never exceeds 63, because the loop stops at the 10th byte (shifting a 64-bit value by 64 or more is UB). And the 10th byte may only contribute one bit; accepting `7F` there would silently drop the extra bits. The returned length tells the caller where the next field starts. This decoder was run under AddressSanitizer and UndefinedBehaviorSanitizer with the inputs above, which is also a good first fuzzing harness.

---

## Notes

- Signed LEB128 (SLEB128, used by DWARF and WebAssembly) is a different scheme from zig-zag: it sign-extends from the last byte's bit 6 instead of moving the sign into bit 0. Do not mix them up when reading those formats.
- Many decoders also reject *overlong* encodings such as `80 00` for zero. Protocol Buffers accepts them, but a format that hashes or signs serialized bytes must have exactly one valid encoding per value, so it should reject them.
- Fast decoders avoid the byte-at-a-time loop: they load 8 bytes at once and find the end with a bit-scan on the "more" flags, or use SIMD. A simple loop is fine until profiling says otherwise; most values are a single byte, which the loop handles in one iteration.
- Varints make records variable-length. If you need random access, store an index of offsets next to the data, or use fixed-width integers for the fields you seek on.
