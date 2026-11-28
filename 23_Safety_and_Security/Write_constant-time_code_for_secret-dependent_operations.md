# Write constant-time code for secret-dependent operations

**Category:** Safety and Security  
**Standard:** Not version-specific  
**Reference:** <https://www.bearssl.org/constanttime.html>  

---

## Topic Overview

A *timing side channel* leaks a secret through how long code takes to run. The textbook case is comparing a secret (a password hash, a MAC, an API token) with `memcmp` or `==`. They return as soon as they find a difference, so a wrong guess that matches the first 10 bytes takes slightly longer than one that matches none. An attacker who can measure response times, even remotely across a network with enough samples, can recover the secret one byte at a time.

*Constant-time* code means the sequence of instructions executed and memory addresses accessed do not depend on secret data. Three rules cover most cases:

| Rule | Leaks | Instead |
| --- | --- | --- |
| No branches on secrets | `if (key[i] != guess[i]) return false;` | Accumulate differences with `|=` and decide once at the end |
| No secret-dependent memory addresses | `table[secret_byte]` (cache timing) | Scan the whole table and select with masks, or use bitsliced/arithmetic implementations |
| No variable-time instructions on secrets | Division and modulo, and on some CPUs multiplication | Avoid them, or use a constant-time library routine |

Writing such code correctly is hard, because the *compiler* may turn branch-free source into branches, or exit a loop early when it can prove the result is already decided. For real cryptography, use a vetted library (libsodium, BoringSSL, OpenSSL's `CRYPTO_memcmp`) rather than writing your own. But every application developer needs to know rule 1, because secret comparisons appear in ordinary code: session tokens, webhook signatures, password reset codes.

---

## Self-Assessment

### Q1: Write a constant-time comparison for secrets

The comparison looks at every byte regardless of where the first difference is, and combines all differences into one value before deciding:

```cpp
#include <cstddef>
#include <cstdio>
#include <span>

// Returns true if a and b are equal. Running time depends only on the length.
bool constant_time_equal(std::span<const unsigned char> a, std::span<const unsigned char> b) {
    if (a.size() != b.size()) return false;      // lengths of MACs/tokens are not secret
    volatile unsigned char diff = 0;             // volatile: discourage early-exit optimization
    for (std::size_t i = 0; i < a.size(); ++i)
        diff = diff | static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

int main() {
    const unsigned char expected[] = {0x3a, 0x91, 0x07, 0xc4, 0x55, 0x10};
    const unsigned char guess1[]   = {0x3a, 0x91, 0x07, 0xc4, 0x55, 0x10};
    const unsigned char guess2[]   = {0x00, 0x91, 0x07, 0xc4, 0x55, 0x10};
    std::printf("%d %d\n", constant_time_equal(expected, guess1), constant_time_equal(expected, guess2));
}
// Output:
// 1 0
```

`volatile` here is a pragmatic barrier, not a guarantee. It stops the compiler from noticing that it could stop once `diff` is non-zero. Libraries use similar tricks, or inline assembly, and they verify the generated machine code. Never use `std::memcmp`, `std::equal`, `==` on `std::string`, or `std::ranges::equal` for secrets: all of them may return early.

### Q2: Select between two values without branching on a secret

Many constant-time algorithms need "if secret bit, take `a`, else `b`". Compute a mask that is all ones or all zeros from the bit, and select with bitwise operations:

```cpp
#include <cstdint>
#include <cstdio>

// bit must be 0 or 1. Returns a if bit == 1, else b, with no data-dependent branch.
std::uint32_t ct_select(std::uint32_t bit, std::uint32_t a, std::uint32_t b) {
    std::uint32_t mask = 0u - bit;               // 1 -> 0xFFFFFFFF, 0 -> 0x00000000
    return (a & mask) | (b & ~mask);
}

// Reads table[index] without the memory address depending on index.
std::uint32_t ct_lookup(const std::uint32_t* table, std::uint32_t size, std::uint32_t index) {
    std::uint32_t result = 0;
    for (std::uint32_t i = 0; i < size; ++i) {
        std::uint32_t is_match = static_cast<std::uint32_t>(i == index);   // 0 or 1
        result |= table[i] & (0u - is_match);
    }
    return result;
}

int main() {
    const std::uint32_t sbox[4] = {0xA, 0xB, 0xC, 0xD};
    std::printf("%X %X %X\n", ct_select(1, 0xAAAA, 0x5555), ct_select(0, 0xAAAA, 0x5555),
                ct_lookup(sbox, 4, 2));
}
// Output:
// AAAA 5555 C
```

`ct_lookup` touches every entry, so the cache lines accessed are the same for every `index`. It is O(n) instead of O(1), which is the price of not leaking the index through the cache, and the reason AES implementations use hardware instructions (AES-NI) or bitslicing instead of table lookups.

### Q3: How do you check that compiled code is really constant-time?

Reading the source is not enough. Check the binary or measure:

- **Inspect the assembly** of the critical function (Compiler Explorer, `objdump -d`) for conditional branches that depend on secret data. Re-check after changing compilers or flags.
- **Valgrind-based checking** (ctgrind, and the technique in BoringSSL's `CONSTTIME_SECRET`): mark secret memory as "uninitialized" with Memcheck client requests. Memcheck then reports every branch or memory index that depends on it.
- **Statistical timing tests** such as dudect run the function with two classes of inputs many times and test whether the timing distributions differ.
- **Formal tools** (for example ct-verif and Binsec/Rel) prove the property for a given binary.

And keep secrets out of logging, exceptions and error messages. A different error for "wrong user" and "wrong password" is the same leak as an early-exit comparison, just easier to exploit.

---

## Notes

- Use a library primitive when one exists: `CRYPTO_memcmp` (OpenSSL/BoringSSL), `sodium_memcmp` (libsodium), `crypto/subtle.ConstantTimeCompare` in Go-based services, `hmac.compare_digest` in Python tools.
- Comparing hashes of the inputs (for example HMACs of both sides with a random key) is another way to make an early-exit comparison safe, because the attacker cannot control the bytes being compared.
- Compilers have no portable "do not optimize this into a branch" flag. That is why cryptographic libraries verify their builds.
- Branch prediction and speculative execution create further leaks. See the topic on Spectre mitigations.
