# Embed the Python interpreter in a C++ application

**Category:** Interoperability  
**Standard:** C++17 (pybind11 2.x)  
**Reference:** <https://pybind11.readthedocs.io/en/stable/advanced/embedding.html>  

---

## Topic Overview

Python bindings (pybind11, nanobind) usually go one way: a Python program imports a C++ extension module. *Embedding* is the other direction: a C++ application starts a Python interpreter inside itself and runs Python code, for user scripting, plugins, configuration, or to reuse Python libraries (NumPy, a model written in Python) from a C++ program.

At the lowest level, the CPython C API does it in three calls:

<!-- compile: needs Python development headers (Python.h) -->
```cpp
#include <Python.h>

int main() {
    Py_Initialize();
    PyRun_SimpleString("import sys; print('embedded Python', sys.version_info[:2])");
    return Py_FinalizeEx() < 0 ? 120 : 0;
}
```

Anything more needs manual reference counting (`Py_INCREF`/`Py_DECREF`) and error checks on every call. pybind11's embedding API wraps the same interpreter with RAII and C++ types:

| Task | pybind11 |
| --- | --- |
| Start and stop the interpreter | `py::scoped_interpreter guard{};` (RAII, once per process) |
| Run code | `py::exec("...")`, `py::eval("1 + 2").cast<int>()` |
| Import modules | `py::module_::import("math").attr("sqrt")(2.0)` |
| Expose C++ to the embedded code | `PYBIND11_EMBEDDED_MODULE(name, m) { m.def(...); }` |
| Errors | Python exceptions become `py::error_already_set` in C++ |
| Threads | `py::gil_scoped_release` / `py::gil_scoped_acquire` |

Link with CMake's `pybind11::embed` target, which links `libpython`.

---

## Self-Assessment

### Q1: Give embedded scripts access to C++ functions

An embedded module is defined in C++ and importable from the scripts the application runs:

<!-- compile: needs third-party library header `pybind11/embed.h` (and Python) -->
```cpp
#include <pybind11/embed.h>
#include <iostream>
#include <string>

namespace py = pybind11;

double g_balance = 100.0;

PYBIND11_EMBEDDED_MODULE(app, m) {               // scripts do: import app
    m.def("balance", [] { return g_balance; });
    m.def("deposit", [](double amount) {
        if (amount <= 0) throw std::invalid_argument("amount must be positive");
        g_balance += amount;
    });
}

int main() {
    py::scoped_interpreter guard{};              // starts Python, stops it at scope exit

    py::exec(R"(
import app
app.deposit(25.5)
print(f"balance after script: {app.balance():.2f}")
)");

    try {
        py::exec("import app\napp.deposit(-1)");
    } catch (const py::error_already_set& e) {
        std::cout << "script error: " << e.what() << '\n';
    }

    auto sqrt = py::module_::import("math").attr("sqrt");
    std::cout << "math.sqrt(2) = " << sqrt(2.0).cast<double>() << '\n';
}
// Output:
// balance after script: 125.50
// script error: ValueError: amount must be positive
// math.sqrt(2) = 1.41421
```

pybind11 translates C++ exceptions into Python ones (`std::invalid_argument` becomes `ValueError`), and Python exceptions back into `py::error_already_set`, so errors flow naturally in both directions.

### Q2: How does the GIL affect a multi-threaded C++ host?

CPython has a Global Interpreter Lock: only one thread runs Python bytecode at a time, and a thread must hold the GIL to touch any Python object. In an embedding application that means:

<!-- compile: needs third-party library header `pybind11/embed.h` (and Python) -->
```cpp
#include <pybind11/embed.h>
#include <thread>

namespace py = pybind11;

int main() {
    py::scoped_interpreter guard{};
    py::gil_scoped_release release;              // main thread lets other threads take the GIL

    auto worker = [] {
        py::gil_scoped_acquire acquire;          // must hold the GIL to run Python
        py::exec("import time; time.sleep(0.01)");
    };                                           // GIL released when 'acquire' is destroyed
    std::thread a(worker), b(worker);
    a.join();
    b.join();
}
```

Long-running C++ work called *from* Python should release the GIL (`py::gil_scoped_release` inside the bound function) so other Python threads can run. Python 3.13 and later also offer an experimental free-threaded build without a GIL, and Python 3.12+ supports per-interpreter GILs through subinterpreters, but extension modules must explicitly support those modes.

### Q3: What are the deployment pitfalls of embedding Python?

The interpreter is not just a library. It needs its standard library and any packages your scripts import:

- **Finding the standard library.** The embedded interpreter looks for `lib/python3.X` relative to the executable or `PYTHONHOME`. Ship it alongside your application, or use the "embeddable" distribution on Windows. `PyConfig` (Python 3.8+) sets the paths explicitly instead of relying on environment variables.
- **Version coupling.** Your binary links against one Python minor version (`python312.dll`, `libpython3.12.so`). Extension modules such as NumPy must be built for the same version.
- **One interpreter per process.** `scoped_interpreter` can only be created once at a time, and re-initializing after finalizing does not work reliably with many extension modules. Create it once at startup.
- **Isolation.** Embedded scripts have full access to the file system and network. Python has no robust in-process sandbox, so run untrusted scripts in a separate process.

---

## Notes

- `py::exec` runs in the `__main__` module's namespace by default. Pass a `py::dict` as the scope to isolate scripts from each other.
- Keep `py::object`s from outliving the interpreter. Destroying one after `scoped_interpreter` ends crashes. Put them in a scope inside the interpreter's lifetime.
- nanobind does not support embedding, so choose pybind11 for this use case.
- For simple configuration, a scripting language designed for embedding (Lua, see the sol2 topic) is much lighter. Choose Python when you need its libraries.
