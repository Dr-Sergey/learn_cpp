# Find heap corruption and leaks on Windows with the CRT debug heap

**Category:** Debugging Advanced Techniques  
**Standard:** Not version-specific (MSVC debug C runtime)  
**Reference:** <https://learn.microsoft.com/en-us/cpp/c-runtime-library/crt-debug-heap-details>  

---

## Topic Overview

Every MSVC program built against the **debug C runtime** (`/MDd` or `/MTd`, the default for Debug configurations in Visual Studio) uses a debug version of `malloc`, `free`, `new` and `delete`. It costs memory and time, but it gives you a heap checker for free, without any extra tools:

| Feature | What it does |
| --- | --- |
| Guard bytes | 4 bytes of `0xFD` before and after every block; overwriting them is reported as heap corruption |
| Fill patterns | New blocks are filled with `0xCD`, freed blocks with `0xDD`; uninitialized stack memory with `/RTC` is `0xCC` |
| Allocation numbers | Every allocation gets a sequence number, `{116}`, that you can break on |
| Leak report | Blocks still allocated at exit are listed with size, contents and allocation number |
| Consistency checks | `_CrtCheckMemory()` walks the whole heap, on demand or on every allocation |

Recognising the fill patterns is useful on its own: a pointer value of `0xCDCDCDCD...` in the debugger means "read from uninitialized heap memory", and `0xDDDDDDDD...` means "used after free".

The `_Crt*` functions are macros that compile to nothing in release builds (when `_DEBUG` is not defined), so the setup code can stay in the program permanently. For release builds, use AddressSanitizer (`/fsanitize=address`, MSVC 2019 16.9 and later) or PageHeap instead.

---

## Self-Assessment

### Q1: Report a heap overflow and a leak to the console

By default the debug CRT reports problems in a dialog box, which is useless in tests and CI. Redirect every report type to `stderr`, turn on leak checking at exit, and the reports become ordinary output:

<!-- compile: norun: needs the MSVC debug runtime (cl /MDd); output verified with MSVC 19.44 -->
```cpp
// Build with the debug CRT: cl /EHsc /MDd /Zi crtdbg.cpp
// In release CRT builds the _Crt* calls compile to nothing.
#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

int main() {
    // Send every report to stderr instead of popping up a dialog box
    for (int type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(type, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
    }
    // Track allocations, and report leaks automatically at exit
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);

    char* name = static_cast<char*>(std::malloc(8));
    std::memcpy(name, "overflow", 9);           // 9 bytes including '\0': one too many
    std::printf("heap check after the overflow: %s\n",
                _CrtCheckMemory() ? "ok" : "CORRUPTED");

    int* leaked = new int[4]{1, 2, 3, 4};       // never deleted
    (void)leaked;
    std::free(name);
    std::printf("exiting\n");
}
```

Output (stdout, then stderr):

```text
heap check after the overflow: CORRUPTED
exiting
HEAP CORRUPTION DETECTED: after Normal block (#114) at 0x000002BFE8DEE820.
CRT detected that the application wrote to memory after end of heap buffer.
Normal located at 0x000002BFE8DEE820 is 8 bytes long.
HEAP CORRUPTION DETECTED: after Normal block (#114) at 0x000002BFE8DEE820.
CRT detected that the application wrote to memory after end of heap buffer.
Detected memory leaks!
Dumping objects ->
{116} normal block at 0x000002BFE8DEE140, 16 bytes long.
 Data: <                > 01 00 00 00 02 00 00 00 03 00 00 00 04 00 00 00 
Object dump complete.
```

The overflow is reported twice: once by the explicit `_CrtCheckMemory()` and again when `free` checks the block's guard bytes. The leak report shows the leaked `int[4]` with its contents, which is often enough to recognise it. Note that the corruption is only detected when the heap is *checked*, here at `free`, which may be far from the faulty write.

### Q2: Find out where a leaked or corrupted block was allocated

The allocation number is the key. If a program behaves deterministically, the same block gets the same number on every run, so you can stop when it is allocated:

<!-- compile: fragment: debug CRT calls -->
```cpp
_CrtSetBreakAlloc(116);      // break into the debugger when allocation {116} is made
```

Run under the Visual Studio debugger, and it stops inside the allocation, with the call stack showing who made it. You can also set the number without recompiling: in the Watch window, set `{,,ucrtbased.dll}_crtBreakAlloc` to 116 at the start of the run.

For allocations made with `malloc`, defining `_CRTDBG_MAP_ALLOC` before the CRT headers adds file and line to the report:

<!-- compile: norun: needs the MSVC debug runtime (cl /MDd); output verified with MSVC 19.44 -->
```cpp
#define _CRTDBG_MAP_ALLOC          // must come before the CRT headers
#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>

int main() {
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);

    void* a = std::malloc(32);     // leaked, allocated with malloc
    int* b = new int(7);           // leaked, allocated with new
    (void)a; (void)b;
    std::printf("exiting\n");
}
```

```text
exiting
Detected memory leaks!
Dumping objects ->
{115} normal block at 0x0000020E3202A2E0, 4 bytes long.
 Data: <    > 07 00 00 00 
crtmap.cpp(11) : {114} normal block at 0x0000020E3203A430, 32 bytes long.
 Data: <                > CD CD CD CD CD CD CD CD CD CD CD CD CD CD CD CD 
Object dump complete.
```

The `malloc` leak shows `crtmap.cpp(11)`, the `new` leak does not: the macro only redirects the C allocation functions. (MFC's `DEBUG_NEW` and similar macros do the same for `new`, at the cost of redefining `new` in every file.) The 32-byte block also shows the `0xCD` pattern: it was never written.

### Q3: How do you catch corruption closer to the write that caused it?

The debug heap only notices a damaged guard byte when it looks, so turn up how often it looks:

<!-- compile: fragment: debug CRT flags -->
```cpp
int flags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);   // read the current flags
flags |= _CRTDBG_CHECK_ALWAYS_DF;     // check the whole heap on EVERY alloc and free (slow)
flags |= _CRTDBG_DELAY_FREE_MEM_DF;   // keep freed blocks, filled with 0xDD, to catch use-after-free
_CrtSetDbgFlag(flags);

// Or check manually around a suspicious region:
_ASSERTE(_CrtCheckMemory());
```

`_CRTDBG_CHECK_ALWAYS_DF` can slow a program down by orders of magnitude, so enable it only while hunting. A middle ground is `_CRTDBG_CHECK_EVERY_1024_DF` (and the 16 and 128 variants), which checks on every 1024th allocation; once a check fails, the faulty write happened since the previous one.

For bugs the debug heap cannot localise, use a tool that detects the bad access *at the moment it happens*:

- **AddressSanitizer** (`cl /fsanitize=address /Zi`): reports the faulting instruction and the allocation stack, works in release builds, and is the first choice today.
- **PageHeap** (`gflags /p /enable app.exe /full`, from the Debugging Tools for Windows): puts every allocation at the end of its own page with an inaccessible page after it, so an overflow crashes immediately in the debugger. It uses a lot of memory, so enable it for one program at a time.

---

## Notes

- The debug CRT is not redistributable and must not ship to customers; it exists for development builds.
- Mixing runtimes breaks the debug heap: memory allocated by a DLL built with `/MDd` must be freed by the same runtime. Mismatched `/MD` and `/MDd` modules produce exactly the kind of "corruption" reports that are hard to explain.
- The leak report runs after `main` returns and after static destructors. Objects intentionally kept alive until exit (singletons, caches) therefore appear as leaks; free them at exit in debug builds, or accept the noise and compare reports between runs.
- `_CrtDumpMemoryLeaks()` prints the report on demand, and `_CrtMemCheckpoint` / `_CrtMemDifference` compare two heap states, which lets a test assert that one operation does not leak.
