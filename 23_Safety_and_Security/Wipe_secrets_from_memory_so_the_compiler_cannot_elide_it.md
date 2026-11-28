# Wipe secrets from memory so the compiler cannot elide it

**Category:** Safety and Security  
**Standard:** Not version-specific  
**Reference:** <https://www.usenix.org/conference/usenixsecurity17/technical-sessions/presentation/yang>  

---

## Topic Overview

Keys, passwords and session tokens should not linger in memory after use: a later bug (an out-of-bounds read like Heartbleed), a crash dump, a swap file or a debugger can expose them. The obvious fix is to overwrite the buffer before it goes away:

```cpp
void handle_login() {
    char password[64];
    read_password(password, sizeof password);
    check(password);
    std::memset(password, 0, sizeof password);   // may be removed by the optimizer!
}
```

The optimizer is allowed to delete that `memset`. After it, `password` is never read again, so the store is "dead": it has no observable effect under the as-if rule. GCC and Clang remove such dead stores routinely at `-O2`. The same happens for zeroing in a destructor just before `delete`, or before `free`.

You need a wipe that the compiler must keep:

| Function | Platform |
| --- | --- |
| `explicit_bzero(p, n)` | glibc 2.25+, musl, BSDs |
| `memset_s(p, n, 0, n)` | C11 Annex K (optional): macOS, some others. Not glibc, not MSVC |
| `SecureZeroMemory(p, n)` / `RtlSecureZeroMemory` | Windows |
| `memset_explicit(p, 0, n)` | C23 |
| `OPENSSL_cleanse(p, n)`, `sodium_memzero(p, n)` | OpenSSL, libsodium (portable) |

Wiping the variable you know about is only half the problem. Copies made along the way also hold the secret: the old buffer of a `std::string` or `std::vector` that reallocated, temporaries, registers spilled to the stack, and pages written to swap.

---

## Self-Assessment

### Q1: Write a portable secure-zero function

Where no library function is available, writing through a `volatile` pointer forces every store to happen, and a compiler barrier stops the stores from being reordered past the end of the function:

```cpp
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstring>

void secure_zero(void* p, std::size_t n) noexcept {
#if defined(_WIN32)
    volatile unsigned char* q = static_cast<volatile unsigned char*>(p);
    while (n--) *q++ = 0;                       // (SecureZeroMemory does the same)
#elif defined(__GLIBC__) || defined(__OpenBSD__) || defined(__FreeBSD__)
    explicit_bzero(p, n);
#else
    volatile unsigned char* q = static_cast<volatile unsigned char*>(p);
    while (n--) *q++ = 0;
#endif
    std::atomic_signal_fence(std::memory_order_seq_cst);   // compiler barrier
}

int main() {
    char key[16];
    std::memcpy(key, "super-secret-key", 16);
    secure_zero(key, sizeof key);
    int nonzero = 0;
    for (char c : key) nonzero += (c != 0);
    std::printf("nonzero bytes after wipe: %d\n", nonzero);
}
// Output:
// nonzero bytes after wipe: 0
```

The test at the end reads the buffer, which would keep even a plain `memset` alive. That is exactly why "I checked in a debugger and it was zeroed" proves nothing: inspecting the memory makes the store observable. Verify by looking at the optimized assembly of the function that wipes and then returns.

### Q2: Wrap secrets in a type that wipes itself

Making the wipe automatic removes the chance of forgetting it on an early return or an exception:

```cpp
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>

template <std::size_t N>
class SecretBytes {
public:
    SecretBytes() = default;
    SecretBytes(const SecretBytes&) = delete;             // no accidental copies
    SecretBytes& operator=(const SecretBytes&) = delete;
    ~SecretBytes() { wipe(); }

    unsigned char* data() noexcept { return bytes_.data(); }
    constexpr std::size_t size() const noexcept { return N; }
    void wipe() noexcept {
        volatile unsigned char* p = bytes_.data();
        for (std::size_t i = 0; i < N; ++i) p[i] = 0;
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }

private:
    std::array<unsigned char, N> bytes_{};
};

int main() {
    SecretBytes<32> key;
    for (std::size_t i = 0; i < key.size(); ++i) key.data()[i] = static_cast<unsigned char>(i);
    std::printf("key[5] = %d before wipe\n", key.data()[5]);
}   // destructor wipes the 32 bytes
// Output:
// key[5] = 5 before wipe
```

Copying is deleted because every copy is another place the secret lives. Storage is a fixed `std::array`, because a growing `std::vector` or `std::string` frees old buffers *without* wiping them on reallocation, and short strings live inside the object (SSO) where a custom allocator never sees them. libsodium's `sodium_malloc` goes further, putting secrets in guarded pages that are also excluded from swap and core dumps.

### Q3: Where else do copies of secrets end up?

- **Swap and hibernation files.** Lock the pages with `mlock` (POSIX) or `VirtualLock` (Windows) so they are never written to disk. Limits on locked memory are low by default, so lock only small secret buffers.
- **Core dumps and crash reports.** Exclude secret pages with `madvise(p, n, MADV_DONTDUMP)` on Linux, or disable core dumps for the process (`prctl(PR_SET_DUMPABLE, 0)`).
- **Registers and stack spill slots** inside cryptographic routines. Only the library implementing the algorithm can clean those, which is another reason to use a vetted library.
- **Logs, exception messages and `std::format` buffers.** Never format secrets. Give secret types a formatter that prints `***`.
- **Language and library copies**: passing by value, returning by value from functions that do not use copy elision, and `std::string` concatenation all create copies you did not intend.

A wipe reduces how long a secret is exposed. It is not a substitute for not copying it in the first place.

---

## Notes

- `volatile` stores cannot be removed or merged by the compiler, but `volatile` says nothing about other threads or hardware caches. For wiping, that is fine: the goal is only that the stores happen.
- Link-time optimization can see through wrapper functions, so make sure the actual stores are `volatile` (or call a library function the optimizer cannot inline).
- C++ has no standard secure-wipe function yet. C23's `memset_explicit` is the closest standard tool, and the C++ standard library may adopt it from C.
- Sanitizers like MemorySanitizer can flag reads of wiped-then-freed memory, which helps find code that uses secrets after cleanup.
