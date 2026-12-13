# Use CMakePresets.json for reproducible, shareable build configurations

**Category:** Build Systems and CI  
**Standard:** Not version-specific  
**Reference:** <https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html>  

---

## Topic Overview

Without presets, every developer and every CI script carries its own command line: `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_TOOLCHAIN_FILE=... -DFOO=ON`. The lines drift apart, and "works on my machine" follows. `CMakePresets.json`, committed next to the top-level `CMakeLists.txt`, names each configuration once, and everyone uses it by name:

```bash
cmake --list-presets          # what is available on this machine
cmake --preset debug          # configure
cmake --build --preset debug  # build
ctest --preset debug          # test
cmake --workflow --preset dev # configure, build and test in one command (schema version 6)
```

| Preset kind | Describes | Schema version |
| --- | --- | --- |
| `configurePresets` | generator, build directory, cache variables, toolchain file, environment | 1 (CMake 3.19) |
| `buildPresets` | which configure preset, configuration, targets, parallel jobs | 2 (CMake 3.20) |
| `testPresets` | CTest options: output, filters, parallelism, what to do when no tests run | 2 (CMake 3.20) |
| `packagePresets`, `workflowPresets` | CPack runs, and sequences of the other presets | 6 (CMake 3.25) |

Other features arrived along the way: `condition` (only offer a preset on some hosts) and `toolchainFile` in version 3 (CMake 3.21), and `include` (split presets over several files) in version 4 (CMake 3.23). Pick the lowest version that has what you need, because it is also the minimum CMake version your users must install. Visual Studio, VS Code's CMake Tools and CLion read the same file and show the presets in their UI.

---

## Self-Assessment

### Q1: Write presets for debug, release and sanitizer builds that share a common base

Put shared settings in a *hidden* base preset and inherit from it. Hidden presets cannot be selected and are not listed. They exist only to be inherited:

```json
{
  "version": 6,
  "cmakeMinimumRequired": { "major": 3, "minor": 25, "patch": 0 },
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/build/${presetName}",
      "cacheVariables": {
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON"
      }
    },
    {
      "name": "debug",
      "displayName": "Debug",
      "inherits": "base",
      "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" }
    },
    {
      "name": "release",
      "displayName": "Release",
      "inherits": "base",
      "cacheVariables": { "CMAKE_BUILD_TYPE": "Release" }
    },
    {
      "name": "asan",
      "displayName": "Debug with ASan and UBSan",
      "inherits": "debug",
      "condition": { "type": "notEquals", "lhs": "${hostSystemName}", "rhs": "Windows" },
      "cacheVariables": {
        "CMAKE_CXX_FLAGS": "-fsanitize=address,undefined -fno-omit-frame-pointer"
      }
    },
    {
      "name": "windows-msvc",
      "displayName": "Release with MSVC",
      "inherits": "release",
      "condition": { "type": "equals", "lhs": "${hostSystemName}", "rhs": "Windows" },
      "cacheVariables": { "CMAKE_CXX_COMPILER": "cl" }
    }
  ],
  "buildPresets": [
    { "name": "debug", "configurePreset": "debug" },
    { "name": "release", "configurePreset": "release" }
  ],
  "testPresets": [
    {
      "name": "debug",
      "configurePreset": "debug",
      "output": { "outputOnFailure": true },
      "execution": { "noTestsAction": "error" }
    }
  ],
  "workflowPresets": [
    {
      "name": "dev",
      "steps": [
        { "type": "configure", "name": "debug" },
        { "type": "build", "name": "debug" },
        { "type": "test", "name": "debug" }
      ]
    }
  ]
}
```

Things to notice:

- `binaryDir` uses the `${presetName}` macro, so every preset builds into its own directory (`build/debug`, `build/release`). Switching configurations never pollutes another build.
- `asan` inherits from `debug`, which inherits from `base`. Inheritance chains are allowed, and a child's `cacheVariables` are merged with its parents'.
- `condition` hides presets that make no sense on the current host. On Windows, CMake 3.30's `cmake --list-presets=all` for this file shows `debug`, `release` and `windows-msvc` (the hidden `base` and the non-Windows `asan` are left out), followed by the two build presets, the test preset and the `dev` workflow.
- `"noTestsAction": "error"` makes `ctest` fail when no tests were found, which catches a broken test registration that would otherwise pass silently.

### Q2: Run the whole pipeline with one command, locally and in CI

A workflow preset chains configure, build and test (and package) presets. CI and developers then run the same sequence with the same settings:

```bash
cmake --workflow --preset dev
```

For the file above and a project with one test, CMake 3.30 runs the three steps in order, reporting `Executing workflow step 2 of 3: build preset "debug"` and so on, and ends with CTest's `100% tests passed, 0 tests failed out of 1`. The workflow stops at the first failing step and returns its exit code, so a CI job needs no extra scripting:

```yaml
# .github/workflows/ci.yml
jobs:
  build:
    strategy:
      matrix:
        os: [ubuntu-24.04, windows-2022, macos-14]
    runs-on: ${{ matrix.os }}
    steps:
      - uses: actions/checkout@v4
      - run: cmake --workflow --preset dev
```

Because the CI job contains no build flags, there is no second copy of the configuration that can drift. Changing a flag means changing `CMakePresets.json`, and the change is reviewed like code.

Choose the compiler the same way: set `CMAKE_CXX_COMPILER` in a preset, or point `toolchainFile` at a toolchain file stored under `${sourceDir}`. A preset that relies on whatever compiler happens to be first in `PATH` is not reproducible.

### Q3: Let developers customize locally without changing the shared file

`CMakeUserPresets.json` sits next to `CMakePresets.json`, uses the same format, and automatically sees all shared presets. It is for one machine: local paths, a different generator, extra warnings. Keep it out of version control:

```json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "my-debug",
      "inherits": "debug",
      "cacheVariables": {
        "CMAKE_PREFIX_PATH": "C:/dev/qt/6.8.0/msvc2022_64",
        "MYAPP_ENABLE_EXPERIMENTS": "ON"
      },
      "environment": { "CCACHE_DIR": "D:/ccache" }
    }
  ],
  "buildPresets": [
    { "name": "my-debug", "configurePreset": "my-debug", "jobs": 12 }
  ]
}
```

```gitignore
CMakeUserPresets.json
build/
```

The division of labor: `CMakePresets.json` holds everything the project needs to build the same way everywhere (generator, standard options, sanitizer and release configurations, toolchain files inside the repository). `CMakeUserPresets.json` holds what depends on one machine (install locations, cache directories, job counts). If a user preset starts to look generally useful, move it into the shared file.

---

## Notes

- `${sourceDir}`, `${presetName}`, `${hostSystemName}` (`Windows`, `Linux`, `Darwin`), `$env{NAME}` and `$penv{NAME}` are the macros you will use most. Conditions are evaluated when the presets are read, not at build time.
- Condition types: `const`, `equals`, `notEquals`, `inList`, `notInList`, `matches`, `notMatches`, `anyOf`, `allOf` and `not`. They combine into rules such as "Linux and not ARM".
- For multi-config generators (Visual Studio, Ninja Multi-Config), set the configuration in the *build* preset (`"configuration": "Release"`), not with `CMAKE_BUILD_TYPE`.
- `include` (version 4) splits a large file, for example per platform. Included files may not redefine presets.
- A `vendor` object holds tool-specific settings that CMake ignores, such as IDE options.
- Run `cmake --list-presets=all` in CI once, to catch a syntax error or an unknown inherited preset early.
