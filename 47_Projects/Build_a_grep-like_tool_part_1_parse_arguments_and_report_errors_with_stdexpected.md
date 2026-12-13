# Build a grep-like tool, part 1: parse arguments and report errors with std::expected

**Category:** Projects  
**Standard:** C++23  
**Reference:** <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/grep.html>  

---

## Topic Overview

This project builds `mgrep`, a small version of `grep`. It prints the lines of files that contain a pattern:

```text
usage: mgrep [-icnrv] PATTERN [PATH...]
  -i  ignore case            -c  print only a count of matching lines per file
  -n  prefix line numbers    -v  print lines that do NOT match
  -r  search directories recursively (default path ".")
exit status: 0 if a line matched, 1 if no line matched, 2 on error
```

The three parts:

1. **Arguments and errors** (this part): turn the command line into an `Options` value or a usage error, without printing or exiting inside the parser.
2. **Searching**: walk files and directories with `std::filesystem`, scan lines with `std::string_view`, and skip binary files.
3. **Testing and speed**: separate the search core from I/O so it can be unit-tested, and measure substring-search algorithms.

The design rule that runs through all three: **the core of the program is pure functions that return values, including errors as values.** Only `main` talks to the operating system: it reads arguments, prints, and chooses the exit status. Code built that way can be tested without files, processes or captured output, and the error paths are as easy to test as the success paths.

---

## Self-Assessment

### Q1: Parse the command line into an Options struct, or a usage error

`parse_args` takes the arguments as a span of `std::string_view` (no copies, and no dependence on `argv`'s `char**` form) and returns `std::expected<Options, UsageError>`. The test is a table of command lines:

```cpp
#include <cstdio>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct Options {
    std::string pattern;
    std::vector<std::string> paths;          // empty: read standard input
    bool ignore_case = false;                // -i
    bool line_numbers = false;               // -n
    bool count_only = false;                 // -c
    bool invert = false;                     // -v
    bool recursive = false;                  // -r
};

struct UsageError {
    std::string message;
};

constexpr const char* usage = "usage: mgrep [-icnrv] PATTERN [PATH...]";

std::expected<Options, UsageError> parse_args(std::span<const std::string_view> args) {
    Options opt;
    std::vector<std::string_view> positional;
    bool options_done = false;
    for (std::string_view arg : args) {
        if (!options_done && arg == "--") {          // everything after "--" is positional
            options_done = true;
            continue;
        }
        if (!options_done && arg.size() > 1 && arg.front() == '-') {
            for (char flag : arg.substr(1)) {        // allow combined flags such as -in
                switch (flag) {
                case 'i': opt.ignore_case = true; break;
                case 'n': opt.line_numbers = true; break;
                case 'c': opt.count_only = true; break;
                case 'v': opt.invert = true; break;
                case 'r': opt.recursive = true; break;
                default:
                    return std::unexpected(UsageError{"unknown option '-" + std::string(1, flag) + "'"});
                }
            }
            continue;
        }
        positional.push_back(arg);
    }
    if (positional.empty()) return std::unexpected(UsageError{"missing PATTERN"});
    if (positional.front().empty()) return std::unexpected(UsageError{"PATTERN must not be empty"});
    opt.pattern = positional.front();
    for (std::string_view path : std::span(positional).subspan(1)) opt.paths.emplace_back(path);
    if (opt.recursive && opt.paths.empty()) opt.paths.emplace_back(".");
    if (opt.count_only && opt.line_numbers) return std::unexpected(UsageError{"-c and -n cannot be combined"});
    return opt;
}

std::string describe(const Options& o) {
    std::string flags;
    for (auto [on, c] : {std::pair{o.ignore_case, 'i'}, {o.count_only, 'c'}, {o.line_numbers, 'n'},
                         {o.recursive, 'r'}, {o.invert, 'v'}})
        if (on) flags += c;
    std::string s = "pattern '" + o.pattern + "'";
    if (!flags.empty()) s += " flags " + flags;
    s += o.paths.empty() ? " from stdin" : " in";
    for (const auto& p : o.paths) s += " " + p;
    return s;
}

int main() {
    const std::vector<std::vector<std::string_view>> cases = {
        {"-n", "error", "app.log"},
        {"-iv", "debug", "a.log", "b.log"},
        {"-r", "TODO"},
        {"--", "-v"},
        {"-x", "foo"},
        {"-cn", "foo", "x.txt"},
        {},
    };
    for (const auto& args : cases) {
        std::string line = "mgrep";
        for (std::string_view a : args) line += " " + std::string(a);
        auto result = parse_args(args);
        std::printf("%-30s -> %s%s\n", line.c_str(), result ? "" : "error: ",
                    result ? describe(*result).c_str() : result.error().message.c_str());
    }
    std::printf("%s\n", usage);
}
// Output:
// mgrep -n error app.log         -> pattern 'error' flags n in app.log
// mgrep -iv debug a.log b.log    -> pattern 'debug' flags iv in a.log b.log
// mgrep -r TODO                  -> pattern 'TODO' flags r in .
// mgrep -- -v                    -> pattern '-v' from stdin
// mgrep -x foo                   -> error: unknown option '-x'
// mgrep -cn foo x.txt            -> error: -c and -n cannot be combined
// mgrep                          -> error: missing PATTERN
// usage: mgrep [-icnrv] PATTERN [PATH...]
```

The parser follows the POSIX utility conventions. Short flags can be combined (`-iv`), `--` ends option processing so that a pattern starting with `-` can be searched for, and `-r` without a path means the current directory. Contradictory options are rejected at parse time, before any file is opened.

### Q2: Why return std::expected instead of printing and exiting inside the parser?

A parser that calls `std::fprintf(stderr, ...)` and `std::exit(2)` on bad input works, but it can only be tested by running the whole program as a separate process and checking its output and exit status. Returning the error as a value keeps the decision with the caller:

- **The table test above is the whole test suite for argument handling.** Each case is one line. Bad inputs are checked as easily as good ones, and nothing touches the process.
- **`main` is the single place that maps outcomes to exit statuses** and decides what goes to `stdout` (results) and what goes to `stderr` (diagnostics). Later parts add file errors to the same scheme.
- **The error type can grow** (an enum code, the offending argument, a suggestion) without changing callers that only print `message`.

`std::exit` inside a library function also skips the destructors of every local object on the stack (see the topic on what runs before and after `main`). Returning an error up the call chain lets RAII clean up normally.

Exceptions would be a reasonable alternative, since a usage error happens at most once per run and cost is irrelevant. `std::expected` makes the possible failure part of the function's type, which documents it and forces callers to look at it. For an operation whose failure is an ordinary, expected outcome, that is the better fit.

### Q3: How does main connect argv to the parser?

```cpp
int main(int argc, char** argv) {
    std::vector<std::string_view> args(argv + 1, argv + argc);   // views; argv lives until exit
    auto options = parse_args(args);
    if (!options) {
        std::fprintf(stderr, "mgrep: %s\n%s\n", options.error().message.c_str(), usage);
        return 2;                                                // grep's convention for errors
    }
    // Part 2: run the search, then return 0 if anything matched and 1 otherwise.
}
```

Points worth getting right early:

- **Exit statuses carry meaning.** Shell scripts write `if mgrep -q pattern file; then ...`, so 0 must mean "found" and 1 must mean "not found", with errors distinguishable as 2.
- **Results go to `stdout`, diagnostics to `stderr`.** Otherwise `mgrep x *.log > hits.txt` would put error messages into the results file.
- **On Windows, `argv` is in the ANSI code page**, so a non-ASCII pattern or path may arrive damaged. Use `wmain`/`GetCommandLineW`, or set the process code page to UTF-8 through the application manifest (`activeCodePage`, supported since Windows 10 version 1903).
- **Hand-written parsing suits a small, fixed set of flags.** For long options, values (`--max-count=5`), subcommands and generated help, use a library such as CLI11 (see the Project Architecture topic on it).

Exercise: add `-m NUM` (stop after NUM matching lines). It takes a value, so the loop must read the *next* argument and report a missing or non-numeric value. Use `std::from_chars` and extend the test table with the new error cases.

---

## Notes

- Keep argument parsing a pure function: arguments in, `std::expected<Options, Error>` out. Test it with a table of command lines.
- Only `main` prints diagnostics and chooses the exit status. Library code returns errors.
- Follow the platform conventions: combined short flags, `--` to end options, results on `stdout`, errors on `stderr`, and meaningful exit statuses.
- `std::span<const std::string_view>` accepts `argv` (through a vector of views) as well as test data, without copying strings.
- Reject contradictory options at parse time, before any work starts.
