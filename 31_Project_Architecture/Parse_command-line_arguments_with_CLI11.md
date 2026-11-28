# Parse command-line arguments with CLI11

**Category:** Project Architecture  
**Standard:** C++11 or later (CLI11 2.x)  
**Reference:** <https://cliutils.github.io/CLI11/book/>  

---

## Topic Overview

Command-line parsing is a small problem that grows: first one flag, then options with values, defaults, validation, subcommands, environment variable fallbacks, config files and help text that must stay in sync with the code. Hand-written `argv` loops handle the first two and turn into bugs after that. The standard library has nothing for it, so most projects use a library:

| Library | Style | Notable |
| --- | --- | --- |
| **CLI11** | Bind options to variables, single header | Subcommands, validators, config files, environment variables |
| argparse (p-ranav) | Modelled on Python's argparse | Small, single header |
| cxxopts | Lightweight, getopt-like | Simple and fast to adopt |
| Boost.Program_options | Mature, part of Boost | Config files, but heavier API |
| `getopt`/`getopt_long` | POSIX C API | Not available on Windows, no help text |

CLI11 binds each option directly to a variable, so after parsing, your program's configuration is ordinary typed C++ values:

| Call | Declares |
| --- | --- |
| `app.add_option("-o,--output", path, "help")` | An option with a value |
| `app.add_option("files", inputs)` | A positional argument (a `std::vector` takes many) |
| `app.add_flag("-v,--verbose", verbose)` | A boolean flag (or a counter for `-vvv` with an `int`) |
| `->required()`, `->check(CLI::ExistingFile)`, `->check(CLI::Range(1, 64))` | Constraints and validators |
| `->envname("APP_THREADS")`, `->default_val(4)` | Environment fallback and default |
| `app.add_subcommand("push", "help")` | A subcommand with its own options |
| `CLI11_PARSE(app, argc, argv)` | Parse, print help or errors, and exit with the right code |

---

## Self-Assessment

### Q1: Write a typical tool interface with options, flags and validation

<!-- compile: needs third-party library header `CLI/CLI.hpp` -->
```cpp
#include <CLI/CLI.hpp>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    CLI::App app{"imgtool: resize and convert images"};
    argv = app.ensure_utf8(argv);                  // correct Unicode arguments on Windows

    std::vector<std::string> inputs;
    std::string output = "out";
    int threads = 4;
    int width = 0;
    bool overwrite = false;
    int verbosity = 0;

    app.add_option("inputs", inputs, "Images to process")->required()->check(CLI::ExistingFile);
    app.add_option("-o,--output", output, "Output directory")->capture_default_str();
    app.add_option("-j,--threads", threads, "Worker threads")
        ->check(CLI::Range(1, 64))->envname("IMGTOOL_THREADS")->capture_default_str();
    app.add_option("-w,--width", width, "Target width in pixels")->check(CLI::PositiveNumber);
    app.add_flag("-f,--force", overwrite, "Overwrite existing files");
    app.add_flag("-v,--verbose", verbosity, "More output (repeat for more)");

    CLI11_PARSE(app, argc, argv);                  // handles --help and errors, then returns

    std::cout << inputs.size() << " files -> " << output << " with " << threads
              << " threads, verbosity " << verbosity << '\n';
}
```

```bash
$ imgtool a.png b.png -o thumbs -w 200 -vv
2 files -> thumbs with 4 threads, verbosity 2
$ imgtool a.png -j 100
--threads: Value 100 not in range [1 - 64]
Run with --help for more information.
$ IMGTOOL_THREADS=8 imgtool a.png
1 files -> out with 8 threads, verbosity 0
```

`--help` output is generated from the same declarations, so it cannot drift out of date. `CLI11_PARSE` returns from `main` with exit code 0 for `--help` and a non-zero code for errors, which is what scripts calling the tool expect.

### Q2: Add subcommands, like `git commit` or `docker run`

Each subcommand is an `App` of its own. After parsing, check which one was selected, or attach a callback that runs it:

<!-- compile: needs third-party library header `CLI/CLI.hpp` -->
```cpp
#include <CLI/CLI.hpp>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    CLI::App app{"pkg: a tiny package manager"};
    app.require_subcommand(1);                     // exactly one subcommand

    std::string name;
    bool dry_run = false;
    auto* install = app.add_subcommand("install", "Install a package");
    install->add_option("name", name)->required();
    install->add_flag("--dry-run", dry_run);
    install->callback([&] {
        std::cout << (dry_run ? "would install " : "installing ") << name << '\n';
    });

    auto* list = app.add_subcommand("list", "List installed packages");
    list->callback([] { std::cout << "(no packages)\n"; });

    CLI11_PARSE(app, argc, argv);
}
// $ pkg install fmt --dry-run      ->  would install fmt
// $ pkg list                       ->  (no packages)
```

Options declared on the main `app` (like `--verbose`) can be given before the subcommand and are visible to all of them.

### Q3: Where should argument parsing live in a well-structured program?

At the edge, and only there. A good structure is:

1. `main` parses the command line into a plain `Options` struct, and does nothing else.
2. Validation that depends only on the arguments (ranges, file existence, mutually exclusive options) happens during parsing, so errors appear before any work starts.
3. The rest of the program takes the `Options` struct (or specific values from it) as a parameter, never `argv` or global state.

That keeps the core logic testable without spawning processes: tests construct `Options` directly. It also lets you add other front ends later, such as a config file (CLI11's `app.set_config("--config")` reads TOML or INI into the same variables) or a GUI, without touching the logic.

---

## Notes

- CLI11 is available as a single header or through vcpkg and Conan, with a CMake target `CLI11::CLI11`.
- On Windows, `argv` is in the ANSI code page by default. `app.ensure_utf8(argv)` (CLI11 2.4+) replaces it with UTF-8 arguments, which avoids mangled non-ASCII file names.
- Exit codes matter to scripts: return 0 for success, 1 or 2 for usage errors, and distinct codes for distinct failures if callers need to tell them apart.
- Keep option names stable once released. Renaming a flag breaks every script that uses the tool. Add the new name as an alias first.
