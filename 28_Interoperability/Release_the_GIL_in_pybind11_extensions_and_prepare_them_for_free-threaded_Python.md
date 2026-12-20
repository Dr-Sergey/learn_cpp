# Release the GIL in pybind11 extensions and prepare them for free-threaded Python

**Category:** Interoperability  
**Standard:** C++14  
**Reference:** <https://pybind11.readthedocs.io/en/stable/advanced/misc.html#global-interpreter-lock-gil>  

---

## Topic Overview

In the standard CPython build, the **Global Interpreter Lock (GIL)** lets only one thread run Python at a time. Every call from Python into your extension arrives *holding* the GIL. If your C++ function then crunches numbers for a second without giving the GIL back, every other Python thread in the process waits for that second. Four Python threads calling your function don't get four times the throughput. They take turns.

The fix is to release the GIL around C++ work that touches no Python objects. The price is a strict rule: while the GIL is released, your code must not create, copy, destroy or inspect any Python object, and must not call the Python C API. To call back into Python (a progress callback, a signal check), you re-acquire the GIL first.

Since Python 3.13 there is a second build of CPython, **free-threaded Python** (`python3.13t`, `python3.14t`, ...), which has no GIL at all. Python 3.13 shipped it as experimental; Python 3.14 made it officially supported (PEP 779), still as a separate, optional build. In that build Python threads really do run your extension in parallel. Any mutable C++ state in your module that "the GIL protected" becomes a data race.

| Tool | Purpose |
| --- | --- |
| `py::gil_scoped_release` | RAII: release the GIL for the rest of the scope |
| `py::call_guard<py::gil_scoped_release>()` | Release the GIL around a whole bound function, after its arguments are converted |
| `py::gil_scoped_acquire` | RAII: re-acquire the GIL inside a released section (or on a C++-created thread) |
| `PYBIND11_MODULE(name, m, py::mod_gil_not_used())` | Declare that the module is safe without a GIL. Without it, free-threaded Python re-enables the GIL when importing it |
| `py::scoped_critical_section` | Lock a Python object on free-threaded builds. A no-op when there is a GIL |

All results below were measured on a 12-logical-CPU Windows machine with pybind11 3.0.4. The GIL build was CPython 3.11 and the free-threaded build was CPython 3.14.11. Timings vary from run to run and machine to machine. The ratios are what matter.

---

## Self-Assessment

### Q1: Show that a CPU-bound C++ function that keeps the GIL serializes Python threads, and that releasing it fixes this

**Answer:**

Bind the same pure C++ function twice, once with `py::call_guard<py::gil_scoped_release>()`:

```cpp
#include <pybind11/pybind11.h>
#include <cstdint>

namespace py = pybind11;

// Pure C++: touches no Python objects.
std::uint64_t collatz_total(std::uint64_t limit) {
    std::uint64_t total = 0;
    for (std::uint64_t n = 1; n <= limit; ++n)
        for (std::uint64_t x = n; x != 1; ++total)
            x = (x % 2 == 0) ? x / 2 : 3 * x + 1;
    return total;
}

PYBIND11_MODULE(gilwork, m) {
    m.def("total_holding_gil", &collatz_total);
    m.def("total_releasing_gil", &collatz_total,
          py::call_guard<py::gil_scoped_release>());
}
```

Time one call on one thread, then four calls on four threads:

```python
import os
import threading
import time

import gilwork

N = 1_000_000


def wall_time(fn, threads):
    workers = [threading.Thread(target=fn, args=(N,)) for _ in range(threads)]
    start = time.perf_counter()
    for w in workers:
        w.start()
    for w in workers:
        w.join()
    return time.perf_counter() - start


print("logical CPUs:", os.cpu_count())
for name in ("total_holding_gil", "total_releasing_gil"):
    fn = getattr(gilwork, name)
    one = wall_time(fn, 1)
    four = wall_time(fn, 4)
    print(f"{name}: 1 call {one:.2f} s, 4 calls on 4 threads {four:.2f} s")
```

One run on CPython 3.11, module built with `-O2`:

```text
logical CPUs: 12
total_holding_gil: 1 call 0.13 s, 4 calls on 4 threads 0.48 s
total_releasing_gil: 1 call 0.13 s, 4 calls on 4 threads 0.13 s
```

In four runs the version holding the GIL needed 0.48–0.50 s for four calls: almost exactly four times one call, because the threads ran one after another. The releasing version needed 0.13–0.16 s: the four calls ran in parallel on four cores.

`call_guard` is the simplest form. pybind11 converts the arguments, then constructs the guard, calls the function, destroys the guard (re-acquiring the GIL), and converts the result back. So argument and result conversion happen with the GIL held. When only part of a function is pure C++, put a `py::gil_scoped_release` in a nested scope instead.

Releasing has a cost. Measured with `timeit` on a function that just returns its `int` argument, a call took 162 ns without the guard and 245 ns with it. That was single-threaded. When other threads want the GIL, getting it back takes longer. Don't release around trivial functions such as getters: release where the C++ work takes at least microseconds, or may block (I/O, locks, sleeping).

### Q2: What must not happen while the GIL is released? Show the mistake, the debug check that catches it, and how to call back into Python safely

**Answer:**

Anything that changes a Python reference count, or calls the C API, needs the GIL. That includes copying a `py::object`, indexing a `py::list`, `cast<>()`, raising a Python exception, and calling a Python function. Here is the mistake next to the two correct patterns:

```cpp
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <vector>

namespace py = pybind11;

// WRONG: reads a Python list after giving up the GIL.
double total_wrong(const py::list& values) {
    py::gil_scoped_release release;
    double total = 0;
    for (std::size_t i = 0; i < values.size(); ++i)
        total += values[i].cast<double>();      // values[i] takes a new reference
    return total;
}

// RIGHT: pybind11 converts the list to std::vector while it still holds
// the GIL; call_guard releases it only around the C++ body.
double total(const std::vector<double>& values) {
    double sum = 0;
    for (double v : values) sum += v;
    return sum;
}

// Calling back into Python from a released section: re-acquire first.
double total_with_progress(const std::vector<double>& values,
                           const py::function& progress) {
    py::gil_scoped_release release;
    double sum = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        sum += values[i];
        if ((i + 1) % 250'000 == 0) {
            py::gil_scoped_acquire acquire;
            if (PyErr_CheckSignals() != 0)       // Ctrl+C pressed?
                throw py::error_already_set();
            progress(i + 1);
        }
    }
    return sum;
}

PYBIND11_MODULE(gilrules, m) {
    m.def("total_wrong", &total_wrong);
    m.def("total", &total, py::call_guard<py::gil_scoped_release>());
    m.def("total_with_progress", &total_with_progress);
}
```

```python
import gilrules

data = [1.0] * 1_000_000
print("total:", gilrules.total(data))
print("with progress:",
      gilrules.total_with_progress(data, lambda n: print("  progress", n)))
try:
    gilrules.total_wrong(data)
except RuntimeError as e:
    print("RuntimeError:", e)
```

Built without `NDEBUG` (a debug build), the output is:

```text
total: 1000000.0
  progress 250000
  progress 500000
  progress 750000
  progress 1000000
with progress: 1000000.0
pybind11::handle::inc_ref() is being called while the GIL is either not held or invalid. Please see https://pybind11.readthedocs.io/en/stable/advanced/misc.html#common-sources-of-global-interpreter-lock-errors for debugging advice.
If you are convinced there is no bug in your code, you can #define PYBIND11_NO_ASSERT_GIL_HELD_INCREF_DECREF to disable this check. In that case you have to ensure this #define is consistently used for all translation units linked into a given pybind11 extension, otherwise there will be ODR violations. The failing pybind11::handle::inc_ref() call was triggered on a float object.
RuntimeError: pybind11::handle::inc_ref() PyGILState_Check() failure.
```

pybind11 checks for the GIL in `inc_ref()`/`dec_ref()` whenever `NDEBUG` is not defined. `values[i]` produced a new reference to the list element (a `float`), and the check caught it. **In a release build (`-DNDEBUG`) the check is compiled out.** The same module then printed `1000.0` for a 1000-element list, as if nothing were wrong. It only works by luck: another thread holding the GIL could be changing the list or its reference counts at the same moment. Run your test suite against a debug build of the extension.

Three patterns keep you safe:

1. **Convert first, compute later.** Take `std::vector<double>`, `std::string` or a NumPy buffer pointer as parameters. pybind11 converts them before `call_guard` releases the GIL. A pointer into a NumPy array stays valid while the array is alive, and the caller's reference keeps it alive for the duration of the call.
2. **Re-acquire for callbacks.** `py::gil_scoped_acquire` blocks until this thread gets the GIL, so do it rarely: here every 250,000 elements, not on every iteration.
3. **Check for Ctrl+C while you hold it.** A long C++ loop never returns to the interpreter, so KeyboardInterrupt cannot be delivered. `PyErr_CheckSignals()` runs the pending signal handlers. If it returns non-zero, throw `py::error_already_set` and the `KeyboardInterrupt` propagates to Python.

`py::function` arguments and `std::function` parameters converted by `pybind11/functional.h` hold a Python reference. Destroying them also needs the GIL. Don't copy or destroy them inside the released section. Taking them by `const&`, as above, avoids both.

### Q3: How do you make an extension work on free-threaded Python, and what bugs does that expose?

**Answer:**

Take a module with two shared counters, one plain and one atomic. With a GIL, Python calls into the module one at a time, so `++plain_hits` looks safe:

```cpp
#include <pybind11/pybind11.h>
#include <atomic>
#include <cstdint>

namespace py = pybind11;

std::uint64_t plain_hits = 0;                // shared and unprotected: BUG
std::atomic<std::uint64_t> atomic_hits{0};   // shared and safe

PYBIND11_MODULE(counter, m, py::mod_gil_not_used()) {
    m.def("hit_plain", [] { ++plain_hits; });
    m.def("hit_atomic", [] { atomic_hits.fetch_add(1, std::memory_order_relaxed); });
    m.def("counts", [] { return py::make_tuple(plain_hits, atomic_hits.load()); });
}
```

```python
import sys
import threading

import counter

print("GIL enabled:", sys._is_gil_enabled())

THREADS, CALLS = 4, 1_000_000


def worker():
    for _ in range(CALLS):
        counter.hit_plain()
        counter.hit_atomic()


workers = [threading.Thread(target=worker) for _ in range(THREADS)]
for w in workers:
    w.start()
for w in workers:
    w.join()

plain, atomic = counter.counts()
print(f"expected {THREADS * CALLS}, plain {plain}, atomic {atomic}")
```

**Step 1: declare support.** First, build the module *without* `py::mod_gil_not_used()` and import it in Python 3.14t:

```text
<frozen importlib._bootstrap>:496: RuntimeWarning: The global interpreter lock (GIL) has been enabled to load module 'counter', which has not declared that it can run safely without the GIL. To override this behavior and keep the GIL disabled (at your own risk), run with PYTHON_GIL=0 or -Xgil=0.
GIL enabled: True
expected 4000000, plain 4000000, atomic 4000000
```

The interpreter protected you: an undeclared module turns the GIL back on for the whole process, and everything is serialized again. The result is correct, but it is no faster than the standard build.

**Step 2: find the races.** With `py::mod_gil_not_used()`, as in the listing above, the GIL stays off. Three runs:

```text
GIL enabled: False
expected 4000000, plain 3965560, atomic 4000000
GIL enabled: False
expected 4000000, plain 3972687, atomic 4000000
GIL enabled: False
expected 4000000, plain 3972042, atomic 4000000
```

Four Python threads now call `hit_plain` simultaneously, and about 30,000 of the four million increments are lost on each run. `++plain_hits` is a load, an add and a store, and two threads interleave them. The atomic counter is exact. `mod_gil_not_used()` is a promise that **you** have made every piece of mutable C++ state in the module thread-safe: global caches, lazily initialized singletons, counters, and objects that several Python threads can reach. The tools are the usual C++ ones: `std::atomic`, `std::mutex`, `std::call_once`, or immutable data.

The bug is not new. Code inside a `gil_scoped_release` section can race in exactly the same way in the standard build. Free-threading just removes the lock everywhere at once.

What carries over from Q1: the `total_holding_gil` function, rebuilt with `py::mod_gil_not_used()` for 3.14t, now scales without any release:

```text
logical CPUs: 12
total_holding_gil: 1 call 0.13 s, 4 calls on 4 threads 0.13 s
total_releasing_gil: 1 call 0.13 s, 4 calls on 4 threads 0.14 s
```

Keep the `call_guard`s anyway. The same source still builds for the standard interpreter, where they matter.

Practical checklist:

- **Build for the `t` ABI.** A free-threaded interpreter loads only extensions built for it (on Windows the suffix is `.cp314t-win_amd64.pyd`), so wheels need separate `cp314t` builds. On Windows, `pyconfig.h` does not define `Py_GIL_DISABLED` itself: the build must pass `-DPy_GIL_DISABLED=1`. Without it, the headers ask for the GIL-enabled import library, and the link fails with `LNK1104: cannot open file 'python314.lib'`. If a regular `python314.lib` happens to be on the library path, the link can instead succeed against the wrong ABI.
- **Protect shared Python objects too.** Two threads mutating the same `py::list` or `py::dict` from C++ need a lock. `py::scoped_critical_section guard(obj);` locks `obj` on free-threaded builds and compiles to nothing when there is a GIL.
- **Test both modes.** Run the test suite on `python3.14t` with many threads. `PYTHON_GIL=1` forces the GIL back on for comparison: with it, the same declared module counted all 4,000,000 plain hits. Thread sanitizer builds (see [Debug crashes and memory errors in C++ extensions loaded by Python](Debug_crashes_and_memory_errors_in_C++_extensions_loaded_by_Python.md)) find races that rarely show up in results.

---

## Notes

- Every call into an extension starts with the GIL held. Release it (`py::call_guard<py::gil_scoped_release>()` or a scoped `py::gil_scoped_release`) around C++ work that takes microseconds or more, or that may block.
- While the GIL is released: no `py::object` copies or destruction, no `cast`, no list or dict access, no Python exceptions or calls. Convert arguments to C++ types first. pybind11 does that before a `call_guard` takes effect.
- pybind11's GIL assertion in `inc_ref`/`dec_ref` exists only without `NDEBUG`. A release build silently runs the broken code, so test against a debug build.
- Re-acquire with `py::gil_scoped_acquire` to call Python callbacks, and call `PyErr_CheckSignals()` in long loops so Ctrl+C works.
- Free-threaded CPython (3.13 experimental, officially supported since 3.14) re-enables the GIL for any module that does not declare `py::mod_gil_not_used()`, and warns about it.
- Declaring `py::mod_gil_not_used()` makes every unprotected mutable C++ global a data race. In the measurement above, a plain counter lost about 30,000 of 4,000,000 increments.
- Free-threaded builds need their own binaries (`cp313t`, `cp314t` tags). See [Build and distribute binary wheels for a C++ extension with cibuildwheel](Build_and_distribute_binary_wheels_for_a_C++_extension_with_cibuildwheel.md).
