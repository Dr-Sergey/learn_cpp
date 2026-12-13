# Use AddressSanitizer and LeakSanitizer to find memory errors

**Category:** Tooling and Debugging  
**Standard:** Not version-specific  
**Reference:** <https://clang.llvm.org/docs/AddressSanitizer.html>  

---

## Topic Overview

AddressSanitizer (ASan) is compiler instrumentation that checks every memory access at run time. A heap overflow or a use-after-free in a normal build may corrupt memory silently and crash much later, far from the bug, or never. Under ASan the program stops at the faulty access and prints where it happened, which allocation it hit, and where that memory was allocated and freed.

The bugs ASan finds are the same classes attackers exploit, which is why it is the first tool to reach for in security work as well as in everyday testing:

| Bug class | CWE | Found by |
| --- | --- | --- |
| Heap buffer overflow | CWE-122 | ASan |
| Stack buffer overflow | CWE-121 | ASan |
| Use-after-free | CWE-416 | ASan |
| Use-after-return | CWE-562 | ASan, with `detect_stack_use_after_return=1` |
| Double free | CWE-415 | ASan |
| Memory leak | CWE-401 | LeakSanitizer (part of ASan) |

Building with it takes one flag, at compile and link time:

```bash
clang++ -g -fsanitize=address -fno-omit-frame-pointer prog.cpp -o prog   # g++ accepts the same flags
./prog
cl /fsanitize=address /Zi prog.cpp                                       # MSVC
```

A typical slowdown is about 2x, small enough to run a whole test suite. Valgrind's Memcheck finds an overlapping set of bugs without recompiling, but is commonly an order of magnitude slower.

ASan is one of a family of sanitizers, each aimed at a different bug class. They are covered in separate topics:

| Sanitizer | Flag | Finds | Combines with |
| --- | --- | --- | --- |
| AddressSanitizer | `-fsanitize=address` | Out-of-bounds access, use-after-free, double free, leaks | UBSan |
| UndefinedBehaviorSanitizer | `-fsanitize=undefined` | Signed overflow, bad shifts, misalignment, null dereference | any of the others |
| MemorySanitizer (Clang only) | `-fsanitize=memory` | Reads of uninitialized memory | UBSan |
| ThreadSanitizer | `-fsanitize=thread` | Data races, lock-order inversions | UBSan |

`-fsanitize=address,undefined` is the most useful everyday build. ASan, MSan and TSan exclude each other (Q3 explains why), so each needs its own build.

---

## Self-Assessment

### Q1: Find a heap buffer overflow and a use-after-free

An off-by-one write past a heap array often appears to work in a normal build: the stray write lands in allocator padding or in an unused neighbour. ASan reports it at the write itself:

<!-- compile: norun: writes past the end of a heap array on purpose; run it under ASan -->
```cpp
#include <iostream>

void fill_buffer(int* buf, int size) {
    for (int i = 0; i <= size; ++i)   // BUG: should be i < size
        buf[i] = i * 10;
}

int main() {
    const int n = 10;
    int* data = new int[n];
    fill_buffer(data, n);             // writes data[10]
    std::cout << data[0] << '\n';
    delete[] data;
}
```

Built with `g++ -g -fsanitize=address -fno-omit-frame-pointer` on Linux, the run stops with this report (trimmed; addresses and the process ID vary):

```text
==518==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x504000000038 ...
WRITE of size 4 at 0x504000000038 thread T0
    #0 0x6191a687f35f in fill_buffer(int*, int) overflow.cpp:5
    #1 0x6191a687f3a3 in main overflow.cpp:11

0x504000000038 is located 0 bytes to the right of 40-byte region [0x504000000010,0x504000000038)
allocated by thread T0 here:
    #0 0x7dbfb50b6357 in operator new[](unsigned long)
    #1 0x6191a687f38e in main overflow.cpp:10

SUMMARY: AddressSanitizer: heap-buffer-overflow overflow.cpp:5 in fill_buffer(int*, int)
```

Read it top down: the kind of error, the access (a 4-byte write), the stack of the faulting access, and the position relative to the nearest allocation ("0 bytes to the right of 40-byte region", meaning the first byte after the array), followed by where that allocation was made.

A use-after-free is reported the same way, with one more stack: where the memory was freed. ASan can do this because freed memory is not reused immediately. It stays poisoned in a *quarantine*, so a stale pointer cannot silently read a newer object:

<!-- compile: norun: reads freed memory on purpose; run it under ASan -->
```cpp
#include <iostream>

int main() {
    int* ptr = new int(42);
    std::cout << "Value: " << *ptr << '\n';
    delete ptr;
    std::cout << "After free: " << *ptr << '\n';   // BUG: use after free
}
```

```text
==525==ERROR: AddressSanitizer: heap-use-after-free on address 0x502000000010 ...
READ of size 4 at 0x502000000010 thread T0
    #0 0x5fc519bc243a in main uaf.cpp:7

0x502000000010 is located 0 bytes inside of 4-byte region [0x502000000010,0x502000000014)
freed by thread T0 here:
    #0 0x7080302b724f in operator delete(void*, unsigned long)
    #1 0x5fc519bc23e6 in main uaf.cpp:6

previously allocated by thread T0 here:
    #0 0x7080302b61e7 in operator new(unsigned long)
    #1 0x5fc519bc231e in main uaf.cpp:4
```

Three stacks (use, free, allocation) are usually enough to fix the bug without a debugger. Both programs exit with a non-zero status, so a test run under ASan fails as soon as one of these errors happens.

### Q2: Detect memory leaks with LeakSanitizer

LeakSanitizer (LSan) is part of ASan. It runs when the program exits, scans the stacks, registers and globals for pointers into the heap, and reports every block nothing points to. On x86-64 Linux it is on by default in ASan builds. Elsewhere set `ASAN_OPTIONS=detect_leaks=1` where the platform supports it, or build with `-fsanitize=leak` to get the leak checker alone.

```cpp
#include <iostream>
#include <string>

struct Connection {
    std::string host;
    int port;
    Connection(std::string h, int p) : host(std::move(h)), port(p) {}
};

void handle_request() {
    Connection* conn = new Connection("db.example.com", 5432);   // BUG: never deleted
    std::cout << "using " << conn->host << ':' << conn->port << '\n';
}

int main() {
    for (int i = 0; i < 3; ++i)
        handle_request();
}
// Output:
// using db.example.com:5432
// using db.example.com:5432
// using db.example.com:5432
```

The program's own result looks fine. At exit, LeakSanitizer adds this report (from `g++ -g -fsanitize=address` on Linux, trimmed):

```text
==628==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 120 byte(s) in 3 object(s) allocated from:
    #0 0x7d7034eb61e7 in operator new(unsigned long)
    #1 0x5e517bf8f67f in handle_request() leak.cpp:11
    #2 0x5e517bf8f85a in main leak.cpp:17

SUMMARY: AddressSanitizer: 120 byte(s) leaked in 3 allocation(s).
```

Each `Connection` is 40 bytes with libstdc++ (a 32-byte `std::string` plus the `int` and padding), so three of them are 120 bytes. A *direct* leak is a block nothing points to. An *indirect* leak is a block that is reachable only from leaked blocks: if the strings had been long enough to allocate, their character buffers would be listed as indirect leaks. Fix the direct leaks and the indirect ones usually disappear. Here the fix is ownership: `auto conn = std::make_unique<Connection>(...)`.

### Q3: How does ASan's shadow memory work, and why can't it be combined with TSan or MSan?

ASan reserves a *shadow* region of the address space with one byte for every 8 bytes of application memory. The shadow byte says how much of those 8 bytes may be accessed:

| Shadow value | Meaning |
| --- | --- |
| `00` | all 8 bytes addressable |
| `01` to `07` | only the first 1 to 7 bytes addressable |
| `fa` | heap redzone (around every heap block) |
| `fd` | freed heap memory |
| `f1`, `f2`, `f3` | stack left, middle and right redzones |
| `f5` | stack memory of a function that has returned |
| `f8` | stack variable used after its scope ended |
| `f9` | redzone around a global |

The compiler inserts a check before every load and store. In outline:

```cpp
// conceptual check for an access of `size` bytes at `addr`
signed char shadow = *reinterpret_cast<signed char*>((addr >> 3) + shadow_offset);
if (shadow != 0 && ((addr & 7) + size - 1) >= shadow)
    report_error(addr, size);
```

The heap overflow report in Q1 ends with the shadow bytes around the faulting address, and they show exactly this layout. The 40-byte array is five `00` bytes surrounded by `fa` redzones, and the bracket marks the shadow byte of the address that was written:

```text
=>0x0a087fff8000: fa fa 00 00 00 00 00[fa]fa fa fa fa fa fa fa fa
```

The redzones make every block bigger, the quarantine keeps freed memory poisoned for a while, and the shadow itself takes an eighth of the address space. That is why ASan uses noticeably more memory than a normal build, roughly 2-3x in typical programs.

The sanitizers cannot share a process because each one takes over the same machinery. ASan replaces `malloc` and `free` with its own allocator and maps its shadow at fixed addresses. MSan keeps a bit-precise shadow of every byte, and TSan keeps several shadow words of access history per 8 bytes, each at its own fixed location and each with its own allocator. Their address-space layouts overlap, so the runtimes are mutually exclusive. UBSan inserts local checks and needs neither a shadow nor an allocator, so it combines with any of them:

| Combination | Works? |
| --- | --- |
| ASan + UBSan | Yes, the usual choice |
| TSan + UBSan | Yes |
| MSan + UBSan | Yes (Clang only) |
| ASan + TSan, ASan + MSan, TSan + MSan | No |

In CI this becomes a matrix of separate builds: one ASan+UBSan job, one TSan job, and, for code that handles untrusted input and can be built entirely with Clang, an MSan job.

---

## Notes

- GCC, Clang and MSVC (`/fsanitize=address`) all support ASan. LeakSanitizer is built into ASan on Linux. Support on other platforms varies, and MSVC's ASan has no leak checker.
- Always add `-g` and `-fno-omit-frame-pointer`, so stack traces have file names, line numbers and every frame. `-O1` keeps runs fast and the traces readable.
- ASan does not see reads of uninitialized memory (use MemorySanitizer) or data races (use ThreadSanitizer).
- `ASAN_OPTIONS=detect_stack_use_after_return=1` also catches use of a returned function's stack frame. The default has changed between compiler versions, so set it explicitly when you rely on it.
- Combine ASan with fuzzing: the fuzzer finds inputs that reach the bug, and ASan turns silent corruption into a crash the fuzzer can see.
- An ASan build only checks code that runs. Its value grows with test coverage.
