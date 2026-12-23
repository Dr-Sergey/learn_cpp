# Move a hand-written Makefile or `.vcxproj` build to target-based CMake

**Category:** Modernizing Legacy Code  
**Standard:** Not version-specific  
**Reference:** <https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html>  

---

## Topic Overview

A build that has grown for fifteen years contains decisions that nobody remembers: a flag for one file, a library that must come last, a header that a script writes. The new `CMakeLists.txt` compiles on the first day without them, and the program is subtly different.

So don't translate the Makefile. **Translate what it does**, and compare the result:

1. **Capture the commands that the old build runs** (Q1).
2. **Write the targets**: one per library or executable, with its sources, include directories, options and dependencies.
3. **Compare the commands of the two builds**, file by file, until every difference is either gone or intended (Q2).
4. **Keep both builds for a while.** Let CI run both, and add new files to both.
5. **Delete the old one** when the new one has shipped a release.

Change nothing else on the way. A higher `-std` level, `-Wall` or a newer library are good ideas for later commits. If the program behaves differently after this one, the build must be the only suspect.

This topic is about getting an existing build across. For how a good `CMakeLists.txt` looks, see [the topic on modern targets](../18_Tooling_and_Debugging/Use_CMake_modern_targets_and_avoid_directory-level_commands.md).

---

## Self-Assessment

### Q1: How do you find out what the old build really does?

Ask it. This Makefile is short, and still has a surprise in it:

```make
CXX      := g++
CXXFLAGS := -std=c++14 -O2 -DNDEBUG -Wall -Iinclude

app: main.o packet.o
	$(CXX) -o $@ $^ -pthread

# packet.cpp reads structs directly out of a byte buffer
packet.o: CXXFLAGS += -fno-strict-aliasing

%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
```

`make -nB` prints every command without running it. `-B` pretends that all files are out of date:

```text
$ make -nB
g++ -std=c++14 -O2 -DNDEBUG -Wall -Iinclude -c src/main.cpp -o main.o
g++ -std=c++14 -O2 -DNDEBUG -Wall -Iinclude -fno-strict-aliasing -c src/packet.cpp -o packet.o
g++ -o app main.o packet.o -pthread
```

That is the specification of the new build. `packet.cpp` has a flag of its own, which is easy to miss when you read the Makefile, and impossible to miss here.

For a `.vcxproj`, build it once in Visual Studio or with MSBuild. The commands are then in `CL.command.1.tlog`, in the directory for intermediate files. It's a UTF-16 text file. For a small project with one property sheet, it says (shortened):

```text
/c /IINCLUDE /Zi /W3 /O2 /GL /D NDEBUG /D _UNICODE /D UNICODE /EHsc /MT /Zp4 /GS /fp:precise ... SRC\PACKET.CPP
```

The project file doesn't mention `/MT` or `/Zp4`. They come from the property sheet, `company.props`. The command shows what applies in the end, wherever it was set.

### Q2: How do you know that the new build does the same?

CMake writes its commands to a file as well. Configure with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` and the Makefile or Ninja generator, and look at `compile_commands.json`. A first version that looks complete:

```cmake
cmake_minimum_required(VERSION 3.20)
project(meter LANGUAGES CXX)

find_package(Threads REQUIRED)
add_executable(app src/main.cpp src/packet.cpp)
target_include_directories(app PRIVATE include)
target_compile_features(app PRIVATE cxx_std_14)
target_compile_options(app PRIVATE -Wall)
target_link_libraries(app PRIVATE Threads::Threads)
```

This program compares the two sets of commands. Without arguments, it uses the ones from this example:

```cpp
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>

using Flags = std::set<std::string>;
using Build = std::map<std::string, Flags>;             // source file -> its flags

// Reads compiler commands: the output of make -nB, or a compile_commands.json from CMake.
Build read_build(std::istream& in, const std::string& project) {
    Build build;
    const std::string json_key = "\"command\": \"";
    for (std::string line; std::getline(in, line);) {
        if (const auto key = line.find(json_key); key != std::string::npos) {
            const auto start = key + json_key.size();
            line = line.substr(start, line.rfind('"') - start);
        }
        for (std::size_t at; (at = line.find(project + "/")) != std::string::npos;) line.erase(at, project.size() + 1);

        std::istringstream words(line);
        std::string word, source;
        Flags flags;
        words >> word;                                  // the compiler
        while (words >> word) {
            if (word == "-c") continue;
            if (word == "-o") words >> word;            // the name of the object file
            else if (word.ends_with(".cpp")) source = word;
            else flags.insert(word);
        }
        if (!source.empty()) build[source] = flags;     // a link command has no source file
    }
    return build;
}

void print_missing(const char* label, const Flags& from, const Flags& in) {
    Flags missing;
    std::ranges::set_difference(from, in, std::inserter(missing, missing.end()));
    if (missing.empty()) return;
    std::cout << "  " << label;
    for (const std::string& flag : missing) std::cout << ' ' << flag;
    std::cout << '\n';
}

int compare(const Build& old_build, const Build& new_build) {
    int different = 0;
    for (const auto& [source, old_flags] : old_build) {
        const auto found = new_build.find(source);
        if (found != new_build.end() && found->second == old_flags) continue;
        ++different;
        std::cout << source << (found == new_build.end() ? ": not in the new build\n" : "\n");
        if (found == new_build.end()) continue;
        print_missing("only old:", old_flags, found->second);
        print_missing("only new:", found->second, old_flags);
    }
    std::cout << different << " of " << old_build.size() << " files differ\n";
    return different;
}

// The commands of the example, so that the program runs without the two files.
const char* const old_commands = R"(
g++ -std=c++14 -O2 -DNDEBUG -Wall -Iinclude -c src/main.cpp -o main.o
g++ -std=c++14 -O2 -DNDEBUG -Wall -Iinclude -fno-strict-aliasing -c src/packet.cpp -o packet.o
g++ -o app main.o packet.o -pthread
)";
const char* const new_commands = R"(
  "command": "/usr/bin/c++  -I/tmp/meter/include -Wall -o CMakeFiles/app.dir/src/main.cpp.o -c /tmp/meter/src/main.cpp",
  "command": "/usr/bin/c++  -I/tmp/meter/include -Wall -o CMakeFiles/app.dir/src/packet.cpp.o -c /tmp/meter/src/packet.cpp",
)";

int main(int argc, char** argv) {
    if (argc == 4) {                                    // compare old.txt compile_commands.json project-directory
        std::ifstream old_file(argv[1]), new_file(argv[2]);
        return compare(read_build(old_file, argv[3]), read_build(new_file, argv[3])) == 0 ? 0 : 1;
    }
    std::istringstream old_text(old_commands), new_text(new_commands);
    compare(read_build(old_text, "/tmp/meter"), read_build(new_text, "/tmp/meter"));
}
// Output:
// src/main.cpp
//   only old: -DNDEBUG -O2 -std=c++14
// src/packet.cpp
//   only old: -DNDEBUG -O2 -fno-strict-aliasing -std=c++14
// 2 of 2 files differ
```

It builds, but it isn't the same program:

- **No optimization, and no `NDEBUG`.** Without `CMAKE_BUILD_TYPE`, a single-configuration generator adds neither. The `assert`s are active, for the first time in years. In this example, one of them fails and the program aborts.
- **Another language version.** `cxx_std_14` means "at least C++14". GCC 11 uses C++17 by default, so CMake adds no flag at all, and the code is compiled as C++17.
- **`-fno-strict-aliasing` is lost.** That is the dangerous one. The program probably works, until the optimizer uses its new freedom in `packet.cpp`.

The second version answers all three:

```cmake
cmake_minimum_required(VERSION 3.20)
project(meter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)                      # -std=c++14, not -std=gnu++14

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")        # CMake's own default is -O3 -DNDEBUG

find_package(Threads REQUIRED)
add_executable(app src/main.cpp src/packet.cpp)
target_include_directories(app PRIVATE include)
target_compile_options(app PRIVATE -Wall)
target_link_libraries(app PRIVATE Threads::Threads)

# packet.cpp reads structs directly out of a byte buffer
set_source_files_properties(src/packet.cpp PROPERTIES COMPILE_OPTIONS -fno-strict-aliasing)
```

Now the program reports `0 of 2 files differ`. There is an even better test. Build both with the same compiler, and compare the object files with `cmp`. Here they are identical, byte for byte. That works when the code doesn't use `__FILE__` or `__DATE__` and has no debug information.

If you'd rather keep the build type out of `CMakeLists.txt`, [put it into a preset](../24_Build_Systems_and_CI/Use_CMakePresetsjson_for_reproducible_shareable_build_configurations.md).

### Q3: Which differences do the flags not show, or show only on Windows?

| Trap | What happens | What to do |
| --- | --- | --- |
| `Release` has its own idea of optimization | CMake uses `-O3 -DNDEBUG` for GCC and Clang, and the old build had `-O2` | Set `CMAKE_CXX_FLAGS_RELEASE`, and try `-O3` later |
| `CMAKE_CXX_STANDARD 14` alone | You get `-std=gnu++14`, with GNU extensions | `set(CMAKE_CXX_EXTENSIONS OFF)` |
| CMake passes absolute paths | `__FILE__` in logs and asserts becomes `/tmp/meter/src/packet.cpp` instead of `src/packet.cpp` | `-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=` |
| `CXXFLAGS` in the environment | `make` reads it every time. CMake reads it in the first configuration and remembers it | Put required flags into `CMakeLists.txt` |
| A header that is written during the build | `fatal error: version.h: No such file or directory` | List the header among the sources, as below |
| The order of static libraries | By hand: `undefined reference` when it's wrong | Say which library needs which, and CMake works out the order |
| `/MT` in the old project, and CMake's default `/MD` | `error LNK2038: mismatch detected for 'RuntimeLibrary'` as soon as an old library is linked | `set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")` |
| `/Zp4`, `UNICODE` and `/GL` from a property sheet | They're gone. Without `/Zp4`, structures have another size, and nobody reports it | Compare the `.tlog` file, and set them on the target |

The row about `/Zp4` deserves a second look. A `struct` with a `char` and a `double` has 12 bytes with that flag and 16 without. A program that writes such a structure to a file can no longer read its old files, and every compiler message is the same as before.

For generated files and libraries, CMake needs to know the dependencies that the Makefile expressed by order:

```cmake
add_library(core STATIC core.cpp)
add_library(util STATIC util.cpp)
target_link_libraries(util PUBLIC core)              # util calls core

add_custom_command(
    OUTPUT version.h
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=version.h -P ${CMAKE_CURRENT_SOURCE_DIR}/version.cmake
    DEPENDS version.cmake)

add_executable(app main.cpp ${CMAKE_CURRENT_BINARY_DIR}/version.h)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(app PRIVATE util)
```

`app` names only `util`, and the link command contains `libutil.a libcore.a`, in the right order. The custom command runs because `version.h` is listed as a source of `app`. If it isn't, CMake never runs the command, and the compiler can't find the header.

When the new build is the only one, the next steps get easier: raising the warning level for one target, or [the `-std` level for one library](Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md).

---

## Notes

- Take the old build's commands as the specification, not its Makefile. `make -nB` prints them, and MSBuild writes them to `CL.command.1.tlog`.
- Compare the flags of every source file with `compile_commands.json`. Per-file flags and property sheets are what gets lost.
- Set the build type, the standard and the extensions explicitly. The defaults of CMake aren't those of your Makefile.
- `target_compile_features(... cxx_std_14)` is a minimum. It doesn't stop a compiler from using C++17.
- If the object files of both builds are identical, you are done.
- Keep every other improvement for a later commit.
