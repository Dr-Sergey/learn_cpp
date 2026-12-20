# Generate `.pyi` type stubs for C++ extension modules

**Category:** Interoperability  
**Standard:** Not version-specific  
**Reference:** <https://typing.python.org/en/latest/spec/distributing.html>  

---

## Topic Overview

To static tools, a compiled extension module is a black box. mypy, pyright and IDE autocompletion read Python *source*. A `.pyd` or `.so` file has none. Run on code that uses your extension, mypy just gives up:

```text
use_vecmath.py:1: error: Skipping analyzing "vecmath": module is installed, but missing library stubs or py.typed marker  [import-untyped]
```

Every call into the module is then typed `Any`: no autocompletion, no parameter hints, no type errors caught. Users of your carefully typed C++ API get a worse experience than users of a plain Python package.

The fix is a **stub file**: a `.pyi` file next to the extension that declares its classes and functions with type annotations and no bodies. Stubs for extensions are generated from the built module itself. pybind11 and nanobind both put a full signature in every function's docstring, and a stub generator imports the module and turns those signatures into Python declarations:

| Binding library | Stub generator |
| --- | --- |
| pybind11 | `pybind11-stubgen` (separate package): `python -m pybind11_stubgen mymodule -o out` |
| nanobind | Built in: `python -m nanobind.stubgen -m mymodule`, or the `nanobind_add_stub()` CMake function |

A generated stub is only as good as the bindings it comes from: missing argument names become `arg0`, and C++ default values that have no Python spelling become `...`. To ship stubs, put them in the package with a `py.typed` marker (PEP 561). To keep them correct, check them against the module in CI.

Versions used below: pybind11 3.0.4, pybind11-stubgen 3.0.0, nanobind 3.1.0, mypy 2.5.0, CPython 3.11 and 3.12 on Windows. Every output was produced by running the shown code.

---

## Self-Assessment

### Q1: Generate a stub for a pybind11 module and read what it tells you about the bindings

**Answer:**

A small module, bound the quick way, with no argument names or docstrings:

```cpp
#include <pybind11/pybind11.h>
#include <pybind11/native_enum.h>
#include <pybind11/stl.h>
#include <optional>
#include <vector>

namespace py = pybind11;

enum class Unit { mm, inch };

struct Circle {
    double radius;
    explicit Circle(double r) : radius(r) {}
    double area() const { return 3.141592653589793 * radius * radius; }
};

double total_area(const std::vector<Circle>& circles) {
    double sum = 0;
    for (const auto& c : circles) sum += c.area();
    return sum;
}

std::optional<Circle> largest(const std::vector<Circle>& circles) {
    if (circles.empty()) return std::nullopt;
    const Circle* best = &circles.front();
    for (const auto& c : circles)
        if (c.radius > best->radius) best = &c;
    return *best;
}

double convert(double value, Unit from, Unit to) {
    if (from == to) return value;
    return from == Unit::mm ? value / 25.4 : value * 25.4;
}

PYBIND11_MODULE(shapes, m) {
    m.doc() = "Toy geometry module.";

    py::native_enum<Unit>(m, "Unit", "enum.Enum")
        .value("mm", Unit::mm)
        .value("inch", Unit::inch)
        .finalize();

    py::class_<Circle>(m, "Circle")
        .def(py::init<double>())
        .def_readwrite("radius", &Circle::radius)
        .def("area", &Circle::area);

    m.def("total_area", &total_area);
    m.def("largest", &largest);
    m.def("convert", &convert);
}
```

pybind11 already records each signature in the docstring. `help(shapes.convert)` shows:

```text
convert(arg0: typing.SupportsFloat | typing.SupportsIndex, arg1: shapes.Unit, arg2: shapes.Unit) -> float
```

`python -m pybind11_stubgen shapes -o out` imports the module and writes `out/shapes.pyi`. Use `python -m`: the `pybind11-stubgen` launcher script does not put the current directory on `sys.path`, so it can't find a module that is only built in place.

```python
"""
Toy geometry module.
"""
from __future__ import annotations
import collections.abc
import enum
import typing
__all__: list[str] = ['Circle', 'Unit', 'convert', 'largest', 'total_area']
class Unit(enum.Enum):
    inch: typing.ClassVar[Unit]
    mm: typing.ClassVar[Unit]
    @classmethod
    def __new__(cls, value):
        ...
class Circle:
    def __init__(self, arg0: typing.SupportsFloat | typing.SupportsIndex) -> None:
        ...
    def area(self) -> float:
        ...
    @property
    def radius(self) -> float:
        ...
    @radius.setter
    def radius(self, arg0: typing.SupportsFloat | typing.SupportsIndex) -> None:
        ...
def convert(arg0: typing.SupportsFloat | typing.SupportsIndex, arg1: Unit, arg2: Unit) -> float:
    ...
def largest(arg0: collections.abc.Sequence[Circle]) -> Circle | None:
    ...
def total_area(arg0: collections.abc.Sequence[Circle]) -> float:
    ...
```

The type mapping is already good. `std::vector<Circle>` parameters became `Sequence[Circle]`, because pybind11 accepts any sequence. `std::optional<Circle>` became `Circle | None`. `double` parameters became `SupportsFloat | SupportsIndex`: pybind11 3 accepts any object with `__float__` or `__index__`, and the stub says exactly that. The enum is a real `enum.Enum` subclass, thanks to pybind11 3's `py::native_enum`.

What the stub exposes is the *binding* quality:

- **`arg0`, `arg1`, `arg2`.** Callers can't tell which `Unit` is the source and which the target. Keyword arguments (`convert(10, to=Unit.inch)`) are impossible, because the parameters have no names.
- **No docstrings.** Hover help in the IDE is empty.

Both come from the binding code, not the generator, which is why reading the generated stub is a quick review of a binding layer.

### Q2: Fix the bindings so the stub is good, and compare pybind11-stubgen with nanobind's generator

**Answer:**

Name every argument, give defaults, and write docstrings:

```cpp
    py::class_<Circle>(m, "Circle", "A circle in the plane.")
        .def(py::init<double>(), py::arg("radius"))
        .def_readwrite("radius", &Circle::radius, "Radius in millimetres.")
        .def("area", &Circle::area, "Area in square millimetres.");

    m.def("total_area", &total_area, py::arg("circles"),
          "Sum of the areas of all circles.");
    m.def("largest", &largest, py::arg("circles"),
          "The circle with the largest radius, or None if the list is empty.");
    m.def("convert", &convert, py::arg("value"), py::arg("from_unit"),
          py::arg("to_unit") = Unit::mm, "Convert a length between units.");
```

Running the generator on the rebuilt module (named `shapes2` here) now reports a problem:

```text
pybind11_stubgen - [  ERROR] In shapes2.convert : Invalid expression '<Unit.mm: 0>'
pybind11_stubgen - [WARNING] Enum-like str representations were found with no matching mapping to the enum class location.
Use `--enum-class-locations` to specify full path to the following enum(s):
 - Unit
```

pybind11 writes a default value into the signature using its Python `repr()`, and the `repr` of an enum member, `<Unit.mm: 0>`, is not valid Python. The stub falls back to `to_unit: Unit = ...`. That is legal, but it hides the default. Tell the generator where the enum lives:

```text
python -m pybind11_stubgen shapes2 -o out --exit-code --enum-class-locations Unit:shapes2
```

```python
class Circle:
    """
    A circle in the plane.
    """
    def __init__(self, radius: typing.SupportsFloat | typing.SupportsIndex) -> None:
        ...
    def area(self) -> float:
        """
        Area in square millimetres.
        """
    @property
    def radius(self) -> float:
        """
        Radius in millimetres.
        """
    @radius.setter
    def radius(self, arg0: typing.SupportsFloat | typing.SupportsIndex) -> None:
        ...
def convert(value: typing.SupportsFloat | typing.SupportsIndex, from_unit: Unit, to_unit: Unit = Unit.mm) -> float:
    """
    Convert a length between units.
    """
def largest(circles: collections.abc.Sequence[Circle]) -> Circle | None:
    """
    The circle with the largest radius, or None if the list is empty.
    """
```

(Unchanged parts omitted.) `--exit-code` makes the generator return 1 when it reports errors. The run with the invalid enum default exited with 1, so a CI job fails instead of silently shipping `= ...`. Default values of other C++ types have the same problem: if their `repr` isn't valid Python, give them one, or use `py::arg_v(name, value, "description")` and check what the generator makes of it.

The same module written with nanobind (`nb::enum_`, `nb::arg`, `def_rw`, otherwise identical) gets its stub from nanobind's own generator. Here it runs as a CMake build step:

```cmake
nanobind_add_module(shapes_nb shapes_nb.cpp)
nanobind_add_stub(shapes_nb_stub
    MODULE shapes_nb
    OUTPUT shapes_nb.pyi
    PYTHON_PATH $<TARGET_FILE_DIR:shapes_nb>
    DEPENDS shapes_nb)
```

```python
"""Toy geometry module."""

from collections.abc import Sequence
import enum


class Unit(enum.Enum):
    mm = 0

    inch = 1

class Circle:
    """A circle in the plane."""

    def __init__(self, radius: float) -> None: ...

    @property
    def radius(self) -> float:
        """Radius in millimetres."""

    @radius.setter
    def radius(self, arg: float, /) -> None: ...

    def area(self) -> float:
        """Area in square millimetres."""

def total_area(circles: Sequence[Circle]) -> float:
    """Sum of the areas of all circles."""

def largest(circles: Sequence[Circle]) -> Circle | None:
    """The circle with the largest radius, or None if the list is empty."""

def convert(value: float, from_unit: Unit, to_unit: Unit = Unit.mm) -> float:
    """Convert a length between units."""
```

nanobind knows its own types, so it needs no hints: the enum members are listed with their values, and the enum default comes out right. It spells `double` parameters as `float`, which type checkers treat as also accepting `int`, and it marks the unnamed setter argument positional-only (`/`). Either generator is fine. The binding code determines most of the quality.

For a custom type caster, the name it declares is what appears in signatures and therefore in stubs. In pybind11 that is `PYBIND11_TYPE_CASTER(T, py::detail::const_name("Color"))`, and in nanobind `NB_TYPE_CASTER(T, const_name("Color"))`. If that name is not a real Python type, the stub refers to a name that doesn't exist. Use a type the stub can resolve, such as `tuple[int, int, int]`.

### Q3: Ship the stubs in the wheel, let type checkers use them, and keep them in sync with the C++ code

**Answer:**

Type checkers look for a `.pyi` next to the module, and they trust an installed package only if it contains a `py.typed` marker file (PEP 561). For the `vecmath` package from [Build and distribute binary wheels for a C++ extension with cibuildwheel](Build_and_distribute_binary_wheels_for_a_C++_extension_with_cibuildwheel.md):

```text
src/vecmath/
├── __init__.py       # from ._core import dot
├── _core.pyi         # generated: python -m pybind11_stubgen vecmath._core -o stubs_out
└── py.typed          # empty marker
```

scikit-build-core copies everything under `wheel.packages` into the wheel, so the stub and marker end up next to the compiled module:

```text
File Name                                             Modified             Size
vecmath/__init__.py                            2026-12-20 17:53:18           42
vecmath/_core.cp311-win_amd64.pyd              2026-12-20 18:14:08       142336
vecmath/_core.pyi                              2026-12-20 18:13:56          281
vecmath/py.typed                               2026-12-20 18:13:56            0
...
```

The generated `_core.pyi`:

```python
from __future__ import annotations
import collections.abc
import typing
__all__: list[str] = ['dot']
def dot(a: collections.abc.Sequence[typing.SupportsFloat | typing.SupportsIndex], b: collections.abc.Sequence[typing.SupportsFloat | typing.SupportsIndex]) -> float:
    ...
```

Here is user code with three bugs:

```python
import vecmath

total: int = vecmath.dot([1.0, 2.0], [3.0, 4.0])
print(vecmath.dot([1.0, 2.0], "34"))
print(vecmath.dot(a=[1.0], c=[2.0]))
```

Without the stub and marker, mypy reported only the `import-untyped` error shown in the overview, and missed all three bugs. With them installed:

```text
use_vecmath.py:3: error: Incompatible types in assignment (expression has type "float", variable has type "int")  [assignment]
use_vecmath.py:4: error: Argument 2 to "dot" has incompatible type "str"; expected "Sequence[SupportsFloat | SupportsIndex]"  [arg-type]
use_vecmath.py:5: error: Unexpected keyword argument "c" for "dot"  [call-arg]
use_vecmath.py:5: note: "dot" defined in "vecmath._core"
Found 3 errors in 1 file (checked 1 source file)
```

With nanobind, the build can generate the stub at install time instead of keeping a copy in the repository:

```cmake
nanobind_add_stub(_core_stub
    INSTALL_TIME
    MODULE vecmath._core
    OUTPUT vecmath/_core.pyi
    MARKER_FILE vecmath/py.typed
    PYTHON_PATH "."
    DEPENDS _core)
```

Building with `python -m build --wheel` on CPython 3.12 put `vecmath/_core.pyi` (`def dot(a: Sequence[float], b: Sequence[float]) -> float: ...`) and `vecmath/py.typed` into the wheel. The stub step imports the freshly built module, so it cannot run when cross-compiling, for example an ARM wheel built on an x86 machine. For those builds, generate stubs on a native build and commit them.

**Keeping a committed stub correct.** A stub that lies is worse than none. When someone adds a function in C++ and forgets to regenerate, mypy rejects valid calls. mypy ships `stubtest`, which imports the real module and compares it with the stub. After `norm()` was added to `core.cpp` without updating the stub:

```text
$ python -m mypy.stubtest vecmath --allowlist stubtest-allowlist.txt
error: vecmath._core.norm is not present in stub
Stub: in file ...\site-packages\vecmath\_core.pyi
MISSING
Runtime:
<built-in method norm of pybind11_builtins.pybind11_detail_function_record_v1_msvc_md_mscver19 ob...

Found 1 error (checked 2 modules)
```

After regenerating the stub, it printed `Success: no issues found in 2 modules`. The allowlist file contains one line, `vecmath._core.__all__`. pybind11-stubgen writes an `__all__` into the stub that the runtime module doesn't define, and without the allowlist stubtest reports that as an error on every run. Run stubtest in the CI job that tests the installed wheel. An alternative check is to regenerate the stub and fail on any difference: `git diff --exit-code src/vecmath/_core.pyi`.

---

## Notes

- Type checkers and IDEs cannot see inside compiled modules. Without a `.pyi` stub, every use of the extension is `Any`, and mypy reports `import-untyped`.
- Generate stubs from the built module: `python -m pybind11_stubgen pkg._core -o out` for pybind11, `nanobind_add_stub()` or `python -m nanobind.stubgen` for nanobind.
- Stub quality comes from the bindings: name every argument (`py::arg`/`nb::arg`), write docstrings, and give default values a valid Python `repr`. Enum defaults need `--enum-class-locations` with pybind11-stubgen.
- Run pybind11-stubgen with `--exit-code` in CI, so invalid expressions fail the build instead of becoming `...`.
- Ship `_core.pyi` next to the extension and an empty `py.typed` in the package (PEP 561). scikit-build-core includes them from `wheel.packages`. nanobind's `INSTALL_TIME` stubs are generated during the build.
- Check committed stubs with `python -m mypy.stubtest pkg` against the installed wheel. Allowlist `pkg._core.__all__` when using pybind11-stubgen.
