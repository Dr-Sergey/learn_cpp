# Build and distribute binary wheels for a C++ extension with cibuildwheel

**Category:** Interoperability  
**Standard:** Not version-specific  
**Reference:** <https://cibuildwheel.pypa.io/>  

---

## Topic Overview

A Python package containing a C++ extension can be shipped as a source distribution (sdist), which every user compiles at `pip install` time, or as **binary wheels**, which they just unpack. Users without a C++ toolchain, which means most Windows and macOS users and many CI and Docker images, need a wheel. Without one, `pip install` either fails or starts a long compile.

A wheel is a zip file whose name states exactly where it can run:

```text
vecmath-0.1.0-cp311-cp311-win_amd64.whl
│       │     │     │     └─ platform tag: OS, architecture (and for Linux, the glibc baseline)
│       │     │     └─────── ABI tag: cp311 = CPython 3.11's ABI, cp314t = free-threaded 3.14, abi3 = Stable ABI
│       │     └───────────── Python tag: the interpreter it was built for
│       └─────────────────── version
└─────────────────────────── distribution name
```

`pip` installs only a wheel whose tags match the running interpreter. A compiled extension is tied to all three tags at once. So a package that supports five CPython versions, the free-threaded builds, and Linux, macOS and Windows on two architectures needs dozens of wheels. Each one must be built in an environment old enough that the result runs on users' machines, and must carry or avoid any shared library that users may not have.

Three tools divide up the work:

| Problem | Tool |
| --- | --- |
| Compile the extension and produce a wheel | A build backend such as **scikit-build-core** (CMake). The build setup itself is covered in [Set up a pybind11 build with CMake and scikit-build](Set_up_a_pybind11_build_with_CMake_and_scikit-build.md) |
| Make the wheel self-contained and correctly tagged | **auditwheel** (Linux), **delocate** (macOS), **delvewheel** (Windows) |
| Do both for every interpreter and platform, then test each wheel | **cibuildwheel**, run in CI |

The versions used below: scikit-build-core 1.2.1, pybind11 3.0.4, nanobind 3.1.0, cibuildwheel 4.4.0, delvewheel 1.13.4, auditwheel 6.8.2. Every command shown was run on Windows 11, or on Ubuntu 22.04 under WSL. The one exception is the GitHub Actions workflow, which cannot run locally.

---

## Self-Assessment

### Q1: Build a wheel locally. Why can't you upload it as it is?

**Answer:**

A minimal package with one pybind11 module:

```text
vecmath/
├── pyproject.toml
├── CMakeLists.txt
├── src/
│   ├── core.cpp
│   └── vecmath/
│       └── __init__.py      # from ._core import dot
└── tests/
    └── test_dot.py
```

```toml
# pyproject.toml
[build-system]
requires = ["scikit-build-core>=0.10", "pybind11>=3.0"]
build-backend = "scikit_build_core.build"

[project]
name = "vecmath"
version = "0.1.0"
requires-python = ">=3.9"

[tool.scikit-build]
wheel.packages = ["src/vecmath"]
```

```cmake
# CMakeLists.txt
cmake_minimum_required(VERSION 3.15...3.30)
project(${SKBUILD_PROJECT_NAME} LANGUAGES CXX)

set(PYBIND11_FINDPYTHON ON)
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(_core MODULE src/core.cpp)
install(TARGETS _core DESTINATION ${SKBUILD_PROJECT_NAME})
```

```cpp
// src/core.cpp
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace py = pybind11;

double dot(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size()) throw std::invalid_argument("length mismatch");
    return std::inner_product(a.begin(), a.end(), b.begin(), 0.0);
}

PYBIND11_MODULE(_core, m, py::mod_gil_not_used()) {   // stateless: safe without a GIL
    m.def("dot", &dot, py::arg("a"), py::arg("b"));
}
```

`python -m build --wheel` on Windows with CPython 3.11 produces:

```text
*** Created vecmath-0.1.0-cp311-cp311-win_amd64.whl
Successfully built vecmath-0.1.0-cp311-cp311-win_amd64.whl
```

```text
$ python -m zipfile -l dist/vecmath-0.1.0-cp311-cp311-win_amd64.whl
File Name                                             Modified             Size
vecmath/__init__.py                            2026-12-20 17:53:18           42
vecmath/_core.cp311-win_amd64.pyd              2026-12-20 18:09:02       142336
vecmath-0.1.0.dist-info/METADATA               2026-12-20 18:09:04           75
vecmath-0.1.0.dist-info/WHEEL                  2026-12-20 18:09:04          105
vecmath-0.1.0.dist-info/RECORD                 2026-12-20 18:09:04          371
```

This wheel installs and works on your machine. It has three problems as a release artifact.

**1. It only fits one interpreter.** `cp311-cp311` means CPython 3.11 only. Python 3.12 users can't install it, and neither can free-threaded 3.14t users.

**2. On Windows, it depends on a DLL that Python does not ship.** CPython bundles `vcruntime140.dll` and `vcruntime140_1.dll`, but not the C++ standard library DLL. `delvewheel show` lists what the extension needs:

```text
$ delvewheel show dist/vecmath-0.1.0-cp311-cp311-win_amd64.whl
Analyzing vecmath-0.1.0-cp311-cp311-win_amd64.whl

The following DLLs will be copied into the wheel.
    msvcp140.dll (C:\Windows\system32\msvcp140.dll)

The following DLLs are assumed to be present in the end user's environment and will not be copied into the wheel.
    api-ms-win-crt-convert-l1-1-0.dll
    ...
    kernel32.dll
    python311.dll
    vcruntime140.dll
    vcruntime140_1.dll
```

On a machine without the Visual C++ Redistributable, `import vecmath` fails with `ImportError: DLL load failed`. `delvewheel repair` copies `msvcp140.dll` into a `vecmath.libs/` folder under a hashed name, so it can't clash with another package's copy. It also patches `__init__.py` to add that folder to the DLL search path.

**3. On Linux, it is tied to your distribution's glibc and libstdc++.** The same project built with `pip wheel .` on Ubuntu 22.04 (g++ 11, glibc 2.35) is tagged `linux_x86_64`. PyPI rejects that tag, because it promises nothing about which distributions the wheel runs on. `auditwheel show` reports what it really needs:

```text
$ auditwheel show dist/vecmath-0.1.0-cp310-cp310-linux_x86_64.whl

vecmath-0.1.0-cp310-cp310-linux_x86_64.whl is consistent with the
following platform tag: "manylinux_2_34_x86_64".

The wheel references external versioned symbols in these
system-provided shared libraries: libc.so.6 with versions
{'GLIBC_2.2.5', 'GLIBC_2.4', 'GLIBC_2.14', 'GLIBC_2.32'},
libgcc_s.so.1 with versions {'GCC_3.3.1', 'GCC_3.0'}, libstdc++.so.6
with versions {'CXXABI_1.3.2', 'CXXABI_1.3.13', 'GLIBCXX_3.4',
'CXXABI_1.3.9', 'CXXABI_1.3', 'CXXABI_1.3.3', 'CXXABI_1.3.5',
'GLIBCXX_3.4.21', 'GLIBCXX_3.4.11', 'GLIBCXX_3.4.29',
'GLIBCXX_3.4.20', 'GLIBCXX_3.4.18'}

This constrains the platform tag to "manylinux_2_34_x86_64". In order
to achieve a more compatible tag, you would need to recompile a new
wheel from source on a system with earlier versions of these
libraries, such as a recent manylinux image.
```

Symbol versions only go up. A binary linked against glibc 2.35 and GCC 11's libstdc++ (`GLIBCXX_3.4.29`) refuses to load on a system with older libraries. A wheel built on your laptop would exclude every user on, say, a RHEL 8 era distribution. The fix is to build inside an old **manylinux** container (for example `manylinux_2_28`, based on AlmaLinux 8, which has glibc 2.28). The container ships a modern GCC that links the newer parts of libstdc++ statically, so the result only requires glibc 2.28. Then `auditwheel repair` copies any remaining non-system libraries into the wheel and retags it.

All three problems have the same answer: build each wheel in a controlled environment, repair it, and test the repaired wheel on a clean interpreter. Doing that for every interpreter on every platform is cibuildwheel's job.

### Q2: Configure cibuildwheel to build, repair and test every wheel, and run it in CI

**Answer:**

Add a `[tool.cibuildwheel]` table to the same `pyproject.toml`:

```toml
[tool.cibuildwheel]
skip = ["*-win32", "*-manylinux_i686", "*-musllinux_*"]
test-requires = ["pytest"]
test-sources = ["tests"]
test-command = "python -m pytest tests"
```

That is the whole configuration, because cibuildwheel 4.4's defaults already do the rest:

- **Which builds.** Every CPython that `requires-python` allows. For `>=3.9` on Windows x64 that is `cp39` through `cp315`, plus the free-threaded `cp314t` and `cp315t` (`cibuildwheel --print-build-identifiers` lists them). `skip` removes 32-bit Windows, 32-bit Linux and musl Linux. Delete the musl entry if you want Alpine users to get wheels.
- **Where.** On Linux each build runs in a `manylinux_2_28` container (the default `manylinux-x86_64-image`). On Windows and macOS it uses official python.org installers, downloaded into a cache.
- **Repair.** The default `repair-wheel-command` is `auditwheel repair` on Linux, `delocate-wheel` on macOS and `delvewheel repair` on Windows.
- **Test.** Each repaired wheel is installed into a fresh virtual environment, and `test-command` runs in a temporary directory into which `test-sources` were copied. Tests therefore import the installed wheel, never the source tree. A missing DLL or a wrong tag fails the test instead of reaching users.

Running it locally on Windows for two identifiers, `cibuildwheel --only cp312-win_amd64` and then `--only cp314t-win_amd64` (abridged):

```text
Repairing wheel...
+ delvewheel repair -w ...\repaired_wheel -v ...\built_wheel\vecmath-0.1.0-cp312-cp312-win_amd64.whl
...
+ python -m pytest tests
platform win32 -- Python 3.12.10, pytest-9.2.0, pluggy-1.7.0
collected 2 items

tests\test_dot.py ..                                                     [100%]

============================== 2 passed in 0.05s ==============================
...
  cp312-win_amd64: vecmath-0.1.0-cp312-cp312-win_amd64.whl 250.7 kB in 2 minutes
...
  cp314t-win_amd64: vecmath-0.1.0-cp314-cp314t-win_amd64.whl 265.1 kB in a minute
```

The repaired cp312 wheel now contains `vecmath.libs/msvcp140-0f885b509a685d2bbfa652fed26b5fb3.dll`. The free-threaded wheel needed no extra configuration. scikit-build-core detected the free-threaded interpreter and built for its ABI, and the module imported without re-enabling the GIL, because `core.cpp` declares `py::mod_gil_not_used()`.

In CI, a matrix gives each operating system its own runner. Linux builds need Docker, which GitHub's Ubuntu runners provide. The workflow below follows the layout documented by cibuildwheel. It was not run here: only its cibuildwheel step was, locally, as shown above.

```yaml
# .github/workflows/wheels.yml
name: wheels

on:
  pull_request:
  release:
    types: [published]

jobs:
  build_wheels:
    name: wheels on ${{ matrix.os }}
    runs-on: ${{ matrix.os }}
    strategy:
      matrix:
        os: [ubuntu-latest, ubuntu-24.04-arm, windows-latest, macos-latest]
    steps:
      - uses: actions/checkout@v4
      - uses: pypa/cibuildwheel@v4.4.0
      - uses: actions/upload-artifact@v4
        with:
          name: cibw-wheels-${{ matrix.os }}
          path: ./wheelhouse/*.whl

  build_sdist:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - run: pipx run build --sdist
      - uses: actions/upload-artifact@v4
        with:
          name: cibw-sdist
          path: dist/*.tar.gz

  publish:
    needs: [build_wheels, build_sdist]
    if: github.event_name == 'release'
    runs-on: ubuntu-latest
    environment: pypi
    permissions:
      id-token: write          # PyPI trusted publishing: no API token stored
    steps:
      - uses: actions/download-artifact@v4
        with:
          pattern: cibw-*
          path: dist
          merge-multiple: true
      - uses: pypa/gh-action-pypi-publish@release/v1
```

Points that bite in practice:

- **Pin the cibuildwheel version.** Each release updates its pinned build tools, manylinux images and set of Python versions. Upgrade on purpose, not by accident.
- **macOS deployment target.** Wheels are tagged with the minimum macOS they support (`MACOSX_DEPLOYMENT_TARGET`). For Intel builds, cibuildwheel 4.4 defaults to 10.9, raised to 10.13 for CPython 3.12–3.13 and 10.15 for 3.14+. `std::filesystem` needs 10.15, so a C++17 extension that uses it fails to compile against the older targets. Set the target in `[tool.cibuildwheel.macos.environment]`.
- **Third-party C++ libraries.** Build them in `before-all`, or fetch them through CMake, inside the same environment. Then the repair tool can vendor them, and on Linux they are built against the manylinux baseline too.
- **Native ARM runners** (`ubuntu-24.04-arm`, Apple silicon `macos-latest`) are much faster than emulating ARM with QEMU.

### Q3: Ship one wheel per platform for all CPython versions with the Stable ABI (abi3). What are the limits?

**Answer:**

CPython's **limited API** is a subset of the C API whose binary interface, the **Stable ABI** or `abi3`, never changes in later versions. An extension compiled against the limited API of 3.12 loads on 3.12, 3.13, 3.14, 3.15 and future versions. One wheel per platform replaces one per Python version, and old releases of your package keep working on new Pythons.

The binding library has to support it:

- **pybind11 does not.** Compiling the module above with `-DPy_LIMITED_API=0x030C0000` against pybind11 3.0.4 stops at the 20-error limit, with errors such as `member access into incomplete type 'PyTypeObject'`. pybind11 reaches into CPython internals that the limited API hides.
- **nanobind does**, for Python 3.12 and later (`STABLE_ABI` in `nanobind_add_module`). Its API mirrors pybind11's, so porting is mostly renaming (see [Use nanobind as a faster, smaller alternative to pybind11](Use_nanobind_as_a_faster_smaller_alternative_to_pybind11.md)).

The same package with nanobind:

```cpp
// src/core.cpp
#include <nanobind/nanobind.h>
#include <nanobind/stl/vector.h>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace nb = nanobind;

double dot(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size()) throw std::invalid_argument("length mismatch");
    return std::inner_product(a.begin(), a.end(), b.begin(), 0.0);
}

NB_MODULE(_core, m) {
    m.def("dot", &dot, nb::arg("a"), nb::arg("b"));
}
```

```cmake
# CMakeLists.txt
cmake_minimum_required(VERSION 3.15...3.30)
project(${SKBUILD_PROJECT_NAME} LANGUAGES CXX)

find_package(Python 3.12 REQUIRED
             COMPONENTS Interpreter Development.Module ${SKBUILD_SABI_COMPONENT})
find_package(nanobind CONFIG REQUIRED)

nanobind_add_module(_core STABLE_ABI src/core.cpp)
install(TARGETS _core DESTINATION ${SKBUILD_PROJECT_NAME})
```

```toml
# pyproject.toml (changed parts)
[build-system]
requires = ["scikit-build-core>=0.10", "nanobind>=2.2"]
build-backend = "scikit_build_core.build"

[project]
requires-python = ">=3.12"

[tool.scikit-build]
wheel.packages = ["src/vecmath"]
wheel.py-api = "cp312"          # tag as cp312-abi3 when built on CPython 3.12+

[tool.cibuildwheel]
build = ["cp312-*", "cp313-*", "cp315-*"]
skip = ["*-win32", "*-manylinux_i686", "*-musllinux_*"]
test-requires = ["pytest"]
test-sources = ["tests"]
test-command = "python -m pytest tests"
```

`SKBUILD_SABI_COMPONENT` asks CMake's FindPython for the Stable ABI library (`python3.lib` on Windows). `wheel.py-api = "cp312"` makes scikit-build-core tag the wheel `cp312-abi3`. The `build` list includes 3.13 and 3.15 only to show what cibuildwheel does with them (abridged):

```text
*** Created vecmath-0.1.0-cp312-abi3-win_amd64.whl
...
Running audit command: abi3audit --strict --report ...\vecmath-0.1.0-cp312-abi3-win_amd64.whl
{... "is_abi3": true, "is_abi3_baseline_compatible": true, "baseline": "3.12", "computed": "3.12", "non_abi3_symbols": [] ...}
...
Found previously built wheel vecmath-0.1.0-cp312-abi3-win_amd64.whl, that's compatible with cp313-win_amd64. Skipping build step...
platform win32 -- Python 3.13.17, pytest-9.2.0, pluggy-1.7.0
============================== 2 passed in 0.07s ==============================
...
Found previously built wheel vecmath-0.1.0-cp312-abi3-win_amd64.whl, that's compatible with cp315-win_amd64. Skipping build step...
platform win32 -- Python 3.15.3, pytest-9.2.0, pluggy-1.7.0
============================== 2 passed in 0.07s ==============================

1 wheel produced in 3 minutes
```

One wheel was built, and the identical file passed the tests on 3.12, 3.13 and 3.15. cibuildwheel 4.4 also ran `abi3audit` on it automatically, which fails the build if the extension uses a symbol outside the declared Stable ABI version. That is the usual way to catch a stray non-limited API call.

The limits:

- **The floor is set by the binding library.** In its default "linked" mode, nanobind's `STABLE_ABI` targets 3.12. On an older interpreter its CMake code silently drops the option and builds a regular per-version extension. So Python 3.9–3.11 users get per-version wheels and 3.12+ users share the abi3 one. nanobind 3.1 also added a "split mode" (`BACKEND_MODULE`), in which the nanobind runtime comes from a separate Python package. According to its CMake code, split mode can target abi3 down to 3.10. It was not used here.
- **Free-threaded Python can't load classic abi3 wheels.** Installing the abi3 wheel into a 3.14t virtual environment fails:

  ```text
  ERROR: vecmath-0.1.0-cp312-abi3-win_amd64.whl is not a supported wheel on this platform.
  ```

  Through 3.14, free-threaded builds still need one `cp3XXt` wheel per version. Python 3.15 adds a Stable ABI variant for free-threaded builds, `abi3t` (PEP 803). In the 3.15 headers it appears as `Py_TARGET_ABI3T`, and on Windows as a `python3t.lib` import library. scikit-build-core 1.2 accepts `wheel.py-api = "cp315t"`. nanobind 3.1 supports abi3t only in split mode with `FREE_THREADED`: in linked mode it never builds a Stable ABI extension for a free-threaded interpreter.
- **Limited API code may be somewhat slower.** Some operations that the full API performs with inline macros become function calls. Measure your hot paths before and after switching.

---

## Notes

- A wheel's filename is its compatibility contract: `{name}-{version}-{python}-{abi}-{platform}.whl`. `pip` installs only matching wheels, so each CPython version, the free-threaded builds and each OS/architecture needs its own, unless you use the Stable ABI.
- Never upload wheels built on your own machine. Linux wheels pick up your glibc/libstdc++ versions (`auditwheel show` said `manylinux_2_34` for Ubuntu 22.04), and Windows wheels depend on `msvcp140.dll`, which Python does not ship.
- Repair tools vendor non-system shared libraries into the wheel: `auditwheel` (Linux), `delocate` (macOS), `delvewheel` (Windows). cibuildwheel 4.4 runs the right one by default.
- cibuildwheel builds every CPython that `requires-python` allows, including free-threaded `cp314t`/`cp315t`, tests each repaired wheel in a clean environment, and builds Linux wheels in `manylinux_2_28` containers by default.
- The Stable ABI (`abi3`) gives one wheel for all CPython versions from a floor upward. nanobind supports it from 3.12 in its default mode, pybind11 does not support it. Classic abi3 wheels do not load on free-threaded builds. Python 3.15's `abi3t` (PEP 803) closes that gap for 3.15+.
- Always publish an sdist alongside the wheels, so users on platforms you don't build for can still compile from source.
