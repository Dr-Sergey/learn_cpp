# Debug crashes and memory errors in C++ extensions loaded by Python

**Category:** Interoperability  
**Standard:** Not version-specific  
**Reference:** <https://docs.python.org/3/library/faulthandler.html>  

---

## Topic Overview

When C++ code in an extension module dereferences a bad pointer, there is no Python exception and no traceback. The whole interpreter dies. On Linux the shell prints `Segmentation fault (core dumped)`. On Windows, `python.exe` exits with code `-1073741819` (`0xC0000005`, access violation) and prints *nothing*. A C++ bug that corrupts memory without crashing is worse: the program carries on, and fails later somewhere unrelated, or never.

The tools are the usual C++ ones, adapted to a process whose `main()` belongs to Python:

| Tool | What it gives you | Cost |
| --- | --- | --- |
| `python -X faulthandler` | The **Python** stack at the moment of the crash | None. Always enable it in tests |
| Native debugger (gdb, lldb, Visual Studio) | The **C++** stack, locals and arguments at the crash | A debug-info build of the extension |
| Standard library hardening (`_GLIBCXX_ASSERTIONS`, `_MSVC_STL_HARDENING`) | An immediate stop at the out-of-bounds `operator[]` | Small. Usable in release builds |
| AddressSanitizer (ASan) | Reports for out-of-bounds and use-after-free accesses that do **not** crash, with C++ file and line | About 2x slower, and a special way to load it into Python |
| ThreadSanitizer (TSan) | Data races between threads that call into the extension | 5–15x slower, Linux |

The examples use one buggy module: a histogram whose `add()` doesn't check its index. They were run with pybind11 3.0.4 on Windows 11 (CPython 3.11, clang and MSVC 14.44) and on Ubuntu 22.04 under WSL (CPython 3.10, g++ 11, gdb 12.1).

```cpp
#include <pybind11/pybind11.h>
#include <cstddef>
#include <vector>

namespace py = pybind11;

struct Histogram {
    std::vector<int> bins;
    explicit Histogram(std::size_t n) : bins(n) {}
    // BUG: no bounds check.
    void add(std::size_t value) { bins[value] += 1; }
    int count(std::size_t value) const { return bins.at(value); }
};

PYBIND11_MODULE(histo, m) {
    py::class_<Histogram>(m, "Histogram")
        .def(py::init<std::size_t>(), py::arg("bins"))
        .def("add", &Histogram::add, py::arg("value"))
        .def("count", &Histogram::count, py::arg("value"));
}
```

---

## Self-Assessment

### Q1: The interpreter dies with no traceback. How do you find out which Python code triggered the crash?

**Answer:**

A script that passes one value far outside the 10 bins:

```python
import histo


def load(values):
    h = histo.Histogram(10)
    for v in values:
        h.add(v)
    return h


def main():
    load([1, 2, 3, 1_000_000_000])
    print("done")


main()
```

Run normally, on Linux you get only `Segmentation fault (core dumped)` from the shell (exit status 139). In PowerShell on Windows nothing is printed at all, and `$LASTEXITCODE` is `-1073741819`. Python's `faulthandler` module installs handlers for the fatal signals and Windows exceptions, and prints every thread's Python stack before the process dies. Turn it on with `-X faulthandler`, `PYTHONFAULTHANDLER=1`, or `faulthandler.enable()`:

```text
$ python3 -X faulthandler crash.py              # Linux, CPython 3.10
Fatal Python error: Segmentation fault

Current thread 0x000076264bb611c0 (most recent call first):
  File "/tmp/dbgw/crash.py", line 7 in load
  File "/tmp/dbgw/crash.py", line 12 in main
  File "/tmp/dbgw/crash.py", line 16 in <module>
Segmentation fault (core dumped)
```

```text
> python -X faulthandler crash.py               # Windows, CPython 3.11
Windows fatal exception: access violation

Current thread 0x000005e8 (most recent call first):
  File "...\crash.py", line 7 in load
  File "...\crash.py", line 12 in main
  File "...\crash.py", line 16 in <module>
```

Line 7 is `h.add(v)`, so the crash happened inside the C++ code behind `Histogram.add`. In a test suite that is often enough to find the bug. pytest enables faulthandler by default, so a crashing test prints this stack, not just a dead worker.

What faulthandler cannot do:

- It shows only Python frames. Which C++ line crashed, and with which arguments, needs a native debugger (Q2).
- It sees only real crashes. Memory corruption that doesn't crash produces no output at all (Q3).
- On Windows it cannot report a *fail-fast* termination (exit code `0xC0000409`), which is how MSVC's hardened standard library stops a program (Q3). The process simply ends.

### Q2: Get the C++ stack and arguments at the crash with a native debugger

**Answer:**

Build the extension with debug information. The examples use `-g -O0`. With scikit-build-core, set `cmake.build-type = "RelWithDebInfo"` or `"Debug"`. On Windows, keep the `.pdb` next to the `.pyd`. Then run the *interpreter* under the debugger, with your script as its argument:

```text
$ gdb -q --args python3 crash.py
(gdb) run
...
Program received signal SIGSEGV, Segmentation fault.
Histogram::add (this=0x555555bfcb50, value=1000000000) at histo.cpp:11
11	    void add(std::size_t value) { bins[value] += 1; }
(gdb) bt
#0  Histogram::add (this=0x555555bfcb50, value=1000000000) at histo.cpp:11
#1  0x00007ffff7810f6d in pybind11::cpp_function::cpp_function<void, Histogram, unsigned long, ...>(...)::{lambda(Histogram*, unsigned long)#1}::operator()(Histogram*, unsigned long) const (...) at .../pybind11/pybind11.h:333
#2  0x00007ffff78292f1 in pybind11::detail::argument_loader<Histogram*, unsigned long>::call_impl<...>(...) at .../pybind11/cast.h:2195
...
#6  0x00007ffff77fd113 in pybind11::cpp_function::dispatcher (self=<...>, args_in_arr=0x7ffff7b6a0c8, nargsf=2, kwnames_in=0x0) at .../pybind11/pybind11.h:1209
#7  0x00005555556d250f in ?? ()
#8  0x00005555556ec606 in ?? ()
#9  0x00005555556ce763 in _PyEval_EvalFrameDefault ()
#10 0x00005555556df1bc in _PyFunction_Vectorcall ()
...
```

(Long template names shortened.) Read the stack in three layers:

- **Your code**: frame #0, with the arguments: `value=1000000000` into a 10-element vector. That is the bug.
- **The binding layer**: frames #1–#6. Each pybind11 call goes through `cpp_function::dispatcher`, which converts arguments and calls your function. A crash *inside* these frames usually means a binding problem, such as a dangling `self` or a wrong holder (see [Control object lifetime in pybind11 with return value policies, keep_alive and holders](Control_object_lifetime_in_pybind11_with_return_value_policies_keep_alive_and_holders.md)).
- **The interpreter**: frames #7 and up, `_PyEval_EvalFrameDefault` and friends. Without CPython's debug symbols some show as `??`.

CPython ships a gdb extension (`python3.X-gdb.py`, packaged with `python3.X-dbg` on Debian/Ubuntu) that adds `py-bt`, `py-list` and `py-locals` to show the Python frames inside gdb. It needs CPython's debug symbols. Without them, as on the machine used here, `py-bt` printed only `(unable to read python frame information)`. In that case use the faulthandler output from Q1 for the Python side, and gdb for the C++ side. Together they give the complete picture.

On other platforms the recipe is the same: start the interpreter under the debugger, or attach to a running one.

- **macOS**: `lldb -- python3 crash.py`, then `run` and `bt`.
- **Windows**: in Visual Studio, set `python.exe` as the program to debug with your script as its argument, or attach to a running `python.exe` (Debug → Attach to Process). The extension's `.pdb` must be next to the `.pyd`. With the Python workload installed, Visual Studio also offers mixed-mode Python/native debugging.
- **Crashes that happen only in CI or on a user's machine**: enable core dumps (`ulimit -c unlimited` on Linux) and open the dump later with `gdb python3 core`.

### Q3: The bug doesn't crash. How do you catch out-of-bounds writes and data races in an extension?

**Answer:**

An off-by-one is the more common form of the same bug:

```python
import histo

h = histo.Histogram(10)
for v in range(11):          # BUG: 0..10, but the bins are 0..9
    h.add(v)
print("count(9) =", h.count(9))
```

On Windows this printed `count(9) = 1` and exited normally: the write past the end landed in heap padding. On Linux it printed the same line, then died at exit, far from the bug:

```text
count(9) = 1
munmap_chunk(): invalid pointer
Aborted (core dumped)
```

Neither run points at `Histogram::add`. Three tools do, in increasing order of power.

**1. Standard library hardening.** Bounds checks in `operator[]` and similar functions, cheap enough for release builds:

```text
$ g++ -O2 -D_GLIBCXX_ASSERTIONS ... histo.cpp      # libstdc++
$ stdbuf -o0 python3 overflow.py
/usr/include/c++/11/bits/stl_vector.h:1045: std::vector<_Tp, _Alloc>::reference std::vector<_Tp, _Alloc>::operator[](std::vector<_Tp, _Alloc>::size_type) [with _Tp = int; _Alloc = std::allocator<int>; std::vector<_Tp, _Alloc>::reference = int&; std::vector<_Tp, _Alloc>::size_type = long unsigned int]: Assertion '__n < this->size()' failed.
Aborted (core dumped)
```

The process now stops at the first bad index. With GCC 11, libstdc++ writes the assertion message to *stdout*, so when output goes to a pipe the message is lost in the abort unless stdout is unbuffered (`stdbuf -o0` here). MSVC's equivalent is `/D_MSVC_STL_HARDENING=1`. It replaced the old `_CONTAINER_DEBUG_LEVEL`, which the 14.44 headers reject with an error. It stopped the same script with exit code `0xC0000409` (fail fast), and printed no message, even under `-X faulthandler`. To see where it stopped, run it under a debugger. libc++ has `_LIBCPP_HARDENING_MODE` for the same purpose. Hardening checks only standard library preconditions. A raw pointer overrun goes unnoticed.

**2. AddressSanitizer** finds out-of-bounds and use-after-free accesses on any memory, and reports where the memory was allocated. The complication is that `python3` itself is not built with ASan. On Linux, build the extension with `-fsanitize=address` and preload the runtime when starting Python:

```text
$ g++ -std=c++17 -g -O1 -fsanitize=address -fno-omit-frame-pointer -shared -fPIC \
      $(python3 -m pybind11 --includes) histo.cpp -o histo$(python3-config --extension-suffix)
$ LD_PRELOAD=$(g++ -print-file-name=libasan.so) PYTHONMALLOC=malloc python3 overflow.py
=================================================================
==658==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x504000162138 at pc 0x7cf1fdc8a3bd bp 0x7fff7fa2a240 sp 0x7fff7fa2a230
READ of size 4 at 0x504000162138 thread T0
    #0 0x7cf1fdc8a3bc in Histogram::add(unsigned long) .../dbgw/histo.cpp:11
    #1 0x7cf1fdd00c23 in pybind11::cpp_function::cpp_function<void, Histogram, unsigned long, ...> .../pybind11/pybind11.h:333
    ...
    #6 0x7cf1fdcedcb1 in pybind11::cpp_function::dispatcher(_object*, _object* const*, unsigned long, _object*) .../pybind11/pybind11.h:1209
    #7 0x5fd7637c050e  (/usr/bin/python3.10+0x17e50e)
    ...

0x504000162138 is located 0 bytes to the right of 40-byte region [0x504000162110,0x504000162138)
allocated by thread T0 here:
    #0 0x7cf1fdeb61e7 in operator new(unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:99
    ...
    #7 0x7cf1fdcf937d in Histogram::Histogram(unsigned long) .../dbgw/histo.cpp:9
    ...
SUMMARY: AddressSanitizer: heap-buffer-overflow .../dbgw/histo.cpp:11 in Histogram::add(unsigned long)
```

The report names the bad access (`histo.cpp:11`, reading 4 bytes just past a 40-byte block) and where that block came from (the vector in the constructor at line 9). That is the whole bug.

- Without `LD_PRELOAD`, the instrumented module refuses to load: `ASan runtime does not come first in initial library list; you should either link runtime to your application or manually preload it with LD_PRELOAD.`
- `PYTHONMALLOC=malloc` makes CPython allocate its objects with `malloc` instead of its own pymalloc arenas, so ASan can see overruns of memory that *Python* allocated, such as buffers your extension receives from `bytes` or `bytearray` objects. This bug was in `operator new` memory, which ASan watches either way.

On Windows, MSVC's ASan works in a DLL loaded by an uninstrumented `python.exe`:

```text
> cl /std:c++17 /EHsc /MD /Zi /O1 /fsanitize=address /LD /I<pybind11 include> /I<Python include> ^
     histo.cpp /Fe:histo.cp311-win_amd64.pyd /link /LIBPATH:<Python libs>
> python overflow.py
ImportError: DLL load failed while importing histo: The specified module could not be found.
```

The instrumented module depends on `clang_rt.asan_dynamic-x86_64.dll`. Since Python 3.8, Windows extension modules no longer find their DLL dependencies through `PATH`. Copy the DLL from the MSVC `bin\Hostx64\x64` directory next to the `.pyd`, or call `os.add_dll_directory()` before the import. After that:

```text
==15284==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x11adc10a0338 at pc 0x7ff8cd1b92d3 bp 0x0022e09eeab0 sp 0x0022e09eeab8
READ of size 4 at 0x11adc10a0338 thread T0
    #0 0x7ff8cd1b92d2 in Histogram::add(unsigned __int64) ...\histo.cpp:11
    ...
    #7 0x7ff8b7eb35a7 in cfunction_vectorcall_FASTCALL_KEYWORDS \objects\methodobject.c:443
    ...
0x11adc10a0338 is located 0 bytes after 40-byte region [0x11adc10a0310,0x11adc10a0338)
```

This Python build ships its PDB files, so even the interpreter's frames (`methodobject.c:443`) were symbolized.

**3. ThreadSanitizer** finds data races, such as the shared counter from [Release the GIL in pybind11 extensions and prepare them for free-threaded Python](Release_the_GIL_in_pybind11_extensions_and_prepare_them_for_free-threaded_Python.md) that two Python threads update with the GIL released:

```cpp
#include <pybind11/pybind11.h>
#include <cstdint>

namespace py = pybind11;

std::uint64_t hits = 0;   // shared, unprotected

void hit_many(int n) {
    for (int i = 0; i < n; ++i) ++hits;
}

PYBIND11_MODULE(race, m) {
    m.def("hit_many", &hit_many, py::call_guard<py::gil_scoped_release>());
    m.def("hits", [] { return hits; });
}
```

Built with `-fsanitize=thread -O0` and run from two Python threads, each calling `hit_many(1_000_000)`, with the TSan runtime preloaded:

```text
$ setarch $(uname -m) -R env LD_PRELOAD=$(g++ -print-file-name=libtsan.so) python3 race_test.py
==================
WARNING: ThreadSanitizer: data race (pid=712)
  Read of size 8 at 0x7ffff61b6920 by thread T2:
    #0 hit_many(int) .../tsan/race.cpp:9 (race.cpython-310-x86_64-linux-gnu.so+0x3d514)
    ...
  Previous write of size 8 at 0x7ffff61b6920 by thread T1:
    #0 hit_many(int) .../tsan/race.cpp:9 (race.cpython-310-x86_64-linux-gnu.so+0x3d531)
    ...
  Location is global 'hits' of size 8 at 0x7ffff61b6920 (race.cpython-310-x86_64-linux-gnu.so+0x0000000b1920)
...
SUMMARY: ThreadSanitizer: data race .../tsan/race.cpp:9 in hit_many(int)
```

Notes from making this work:

- `setarch -R` disables address randomization. Without it, TSan on this 6.x kernel died at startup with `FATAL: ThreadSanitizer: unexpected memory mapping`.
- TSan reports only races in the interleavings it observes. Built with `-O1`, the loop compiled to a single addition, the two calls hardly overlapped, and TSan reported nothing. Give it a workload where threads really do run concurrently.
- The interpreter is not instrumented, so TSan sees only the extension's memory accesses. For thorough testing of free-threaded code, CPython can be built with `--with-thread-sanitizer`.

---

## Notes

- A C++ crash kills the interpreter without a Python traceback. Always run tests with `-X faulthandler` (pytest enables it by default) to get the Python stack.
- For the C++ stack, run `python` itself under gdb, lldb or Visual Studio, with the extension built with debug info. Frame #0 is usually your bug. Frames in `pybind11::cpp_function::dispatcher` are the binding layer.
- `py-bt` (CPython's gdb extension) needs CPython debug symbols. Without them it prints `(unable to read python frame information)`.
- Library hardening (`-D_GLIBCXX_ASSERTIONS`, `/D_MSVC_STL_HARDENING=1`, libc++ `_LIBCPP_HARDENING_MODE`) turns out-of-bounds container access into an immediate stop. It is cheap enough for release builds. MSVC's fail-fast prints nothing, so pair it with a debugger.
- ASan in an uninstrumented Python: on Linux, `LD_PRELOAD=$(g++ -print-file-name=libasan.so)`, plus `PYTHONMALLOC=malloc` to see overruns in Python-allocated memory. On Windows, MSVC `/fsanitize=address`, with `clang_rt.asan_dynamic-x86_64.dll` next to the `.pyd`, because Python 3.8+ ignores `PATH` for extension DLLs.
- TSan in Python on Linux: preload `libtsan.so`, run under `setarch -R` if the kernel's address layout trips it, and make sure the threads actually overlap.
