# Build a grep-like tool, part 2: search files and directories with std::filesystem

**Category:** Projects  
**Standard:** C++17  
**Reference:** <https://en.cppreference.com/w/cpp/filesystem>  

---

## Topic Overview

Part 1 turned the command line into an `Options` value. This part does the actual work:

- **Collect the files**: plain paths, plus everything under directories when `-r` is given. Unreadable entries are reported as errors rather than aborting the search.
- **Scan each file line by line** without copying lines: each line is a `std::string_view` into the file's buffer.
- **Match** with or without case sensitivity, optionally inverted (`-v`), and print matches with optional file names and line numbers, or just counts (`-c`).
- **Skip binary files**: a file with a NUL byte near the start is reported as "Binary file ... matches" instead of having its bytes printed to the terminal.
- **Return grep's exit status**: 0 if anything matched, 1 if nothing did, 2 if any error occurred.

Output goes into strings instead of straight to `stdout`. `main` prints them, while tests (part 3) inspect them.

---

## Self-Assessment

### Q1: Implement the search over files and directories

The program creates a small directory tree in the current directory and runs four searches over it:

```cpp
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

struct Options {                                  // as produced by part 1's parse_args
    std::string pattern;
    std::vector<std::string> paths;
    bool ignore_case = false, line_numbers = false, count_only = false, invert = false, recursive = false;
};

class Matcher {
public:
    explicit Matcher(const Options& o) : pattern_(o.pattern), ignore_case_(o.ignore_case), invert_(o.invert) {
        if (ignore_case_)
            for (char& c : pattern_) c = lower(c);    // lowercase the pattern once
    }
    bool matches(std::string_view line) const {
        bool found = ignore_case_
            ? std::search(line.begin(), line.end(), pattern_.begin(), pattern_.end(),
                          [](char a, char b) { return lower(a) == b; }) != line.end()
            : line.find(pattern_) != std::string_view::npos;
        return found != invert_;
    }
private:
    static char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
    std::string pattern_;
    bool ignore_case_, invert_;
};

std::optional<std::string> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream contents;
    contents << in.rdbuf();
    return contents.str();
}

bool looks_binary(std::string_view data) {        // a NUL byte near the start: not text
    return data.substr(0, 8192).find('\0') != std::string_view::npos;
}

// Scan one buffer line by line. Lines are views into the buffer: nothing is copied.
int search_text(std::string_view text, const Matcher& m, const Options& o,
                std::string_view label, std::string& out) {
    int count = 0;
    std::size_t line_number = 0;
    while (!text.empty()) {
        std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        ++line_number;
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);   // CRLF files
        if (m.matches(line)) {
            ++count;
            if (!o.count_only) {
                if (!label.empty()) out.append(label).append(":");
                if (o.line_numbers) out.append(std::to_string(line_number)).append(":");
                out.append(line).append("\n");
            }
        }
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    if (o.count_only) {
        if (!label.empty()) out.append(label).append(":");
        out.append(std::to_string(count)).append("\n");
    }
    return count;
}

std::vector<fs::path> collect_files(const Options& o, std::vector<std::string>& errors) {
    std::vector<fs::path> files;
    for (const std::string& p : o.paths) {
        std::error_code ec;
        fs::file_status st = fs::status(p, ec);
        if (!fs::exists(st)) { errors.push_back(p + ": no such file or directory"); continue; }
        if (ec) { errors.push_back(p + ": " + ec.message()); continue; }
        if (!fs::is_directory(st)) { files.emplace_back(p); continue; }
        if (!o.recursive) { errors.push_back(p + ": is a directory"); continue; }
        fs::recursive_directory_iterator it(p, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec)) files.push_back(it->path());
        if (ec) errors.push_back(p + ": " + ec.message());
    }
    std::sort(files.begin(), files.end());        // directory order is unspecified: sort for stable output
    return files;
}

// Returns the grep exit status: 0 = something matched, 1 = nothing matched, 2 = an error occurred.
int run(const Options& o, std::string& out, std::string& err) {
    Matcher matcher(o);
    std::vector<std::string> errors;
    std::vector<fs::path> files = collect_files(o, errors);
    bool show_names = o.paths.size() > 1 || o.recursive;    // like grep: name files when several are given
    int total = 0;
    for (const fs::path& f : files) {
        std::string name = f.generic_string();    // forward slashes on every platform
        std::optional<std::string> data = read_file(f);
        if (!data) { errors.push_back(name + ": cannot read"); continue; }
        if (looks_binary(*data)) {
            std::string ignored;
            if (search_text(*data, matcher, Options{o.pattern, {}, o.ignore_case}, "", ignored) > 0)
                out += "Binary file " + name + " matches\n";
            continue;
        }
        total += search_text(*data, matcher, o, show_names ? std::string_view(name) : "", out);
    }
    for (const std::string& e : errors) err += "mgrep: " + e + "\n";
    return !errors.empty() ? 2 : total > 0 ? 0 : 1;
}

void make_file(const fs::path& p, std::string_view contents) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());   // "" is not a valid directory
    std::ofstream(p, std::ios::binary).write(contents.data(), static_cast<std::streamsize>(contents.size()));
}

int main() {
    make_file("logs/app.log", "start\nERROR disk full\nretry\nerror: timeout\r\n");
    make_file("logs/old/app.1.log", "ok\nError in config\n");
    make_file("logs/core.bin", std::string_view("\x7f" "ELF\0\0error\0", 12));
    make_file("notes.txt", "buy milk\nfix error handling\ncall Ada\n");

    auto show = [](const char* command, const Options& o) {
        std::string out, err;
        int status = run(o, out, err);
        std::printf("$ %s\n%s%s[exit %d]\n", command, out.c_str(), err.c_str(), status);
    };
    show("mgrep -rn error logs", {"error", {"logs"}, false, true, false, false, true});
    show("mgrep -rci error logs", {"error", {"logs"}, true, false, true, false, true});
    show("mgrep -v error notes.txt", {"error", {"notes.txt"}, false, false, false, true});
    show("mgrep milk notes.txt missing.txt logs", {"milk", {"notes.txt", "missing.txt", "logs"}});
}
// Output:
// $ mgrep -rn error logs
// logs/app.log:4:error: timeout
// Binary file logs/core.bin matches
// [exit 0]
// $ mgrep -rci error logs
// logs/app.log:2
// Binary file logs/core.bin matches
// logs/old/app.1.log:1
// [exit 0]
// $ mgrep -v error notes.txt
// buy milk
// call Ada
// [exit 0]
// $ mgrep milk notes.txt missing.txt logs
// notes.txt:buy milk
// mgrep: missing.txt: no such file or directory
// mgrep: logs: is a directory
// [exit 2]
```

The output is identical on Windows (Clang, MSVC library) and Linux (g++), including the paths, and the Linux build runs clean under AddressSanitizer and UndefinedBehaviorSanitizer. Three details make that portability work:

- **Directory iteration order is unspecified**, and it does differ between file systems. `collect_files` sorts the paths, so the output order is stable.
- **`generic_string()` prints `/` as the separator** on Windows too.
- **Lines ending in `\r\n` are handled explicitly.** The file is read in binary mode, so a Windows-style line keeps its `'\r'` unless the scanner strips it, as it does for `logs/app.log`'s last line.

### Q2: How should a command-line tool handle file system errors?

`std::filesystem` reports errors in two ways. Most functions throw `std::filesystem::filesystem_error`, and each also has an overload taking a `std::error_code&` that reports through that argument instead. A tool that processes many paths should use the `error_code` overloads. One unreadable directory deep inside a tree must not abort the whole search, and exceptions would make "report and continue" awkward. So:

- `fs::status(p, ec)` classifies each operand. A path that doesn't exist is reported with a fixed message, while other failures use `ec.message()`, the operating system's description.
- `recursive_directory_iterator` is constructed with `skip_permission_denied` and advanced with `increment(ec)`, so a directory the user cannot read is skipped instead of ending the walk with an exception.
- Every problem becomes one line on the error stream and the run ends with status 2, but the remaining files are still searched, which is what `grep` users expect.

Writing this demo uncovered one exception that is easy to miss. `fs::create_directories(p.parent_path())` for a plain file name like `notes.txt` passes an *empty* path, and libstdc++ throws `filesystem_error` ("Invalid argument") for it. Guarding with `p.has_parent_path()` fixed it. Throwing overloads used deep inside a tool turn small surprises like that into crashes.

Compare error codes with portable conditions, not with platform numbers. `ec == std::errc::no_such_file_or_directory` works on every platform, while the raw `ec.value()` is `ENOENT` (2) on POSIX and `ERROR_FILE_NOT_FOUND` (2) or `ERROR_PATH_NOT_FOUND` (3) on Windows.

### Q3: Why scan whole-file buffers with string_view instead of reading lines with getline?

`std::getline` into a `std::string` copies every line into a buffer and may allocate whenever a line is longer than any before it. Reading the whole file at once and walking it with `std::string_view` touches each byte once and allocates nothing per line, because a line is only a pointer and a length into the buffer. Only matching lines are appended to the output.

The trade-off is memory: the whole file must fit. Real `grep` implementations read large fixed-size blocks and handle a line that spans two blocks. A file can also be memory-mapped (`mmap`, `MapViewOfFile`; see the Networking & I/O topic on memory-mapped files), so that the operating system pages it in on demand and the scanner still sees one contiguous range of characters.

Exercises:

- Add `-l` (print only the names of files with a match), and stop reading a file at its first match.
- Add `--include=*.log`. Matching a file name against a simple glob pattern is a nice small recursive function.
- Make `-i` work for non-ASCII text. `std::tolower` on single bytes cannot do it for UTF-8. Look at the Text, Strings & Unicode topics for what a correct solution needs.

---

## Notes

- Use the `std::error_code` overloads of `std::filesystem` in tools that process many paths: report each failure and keep going.
- Sort directory listings before producing output, because iteration order is unspecified.
- Use `generic_string()` for paths shown to users or compared in tests. It gives the same separators on every platform.
- Read files in binary mode and handle `\r\n` explicitly, so behavior does not depend on the platform's text mode.
- Detect binary files (a NUL byte near the start is the usual heuristic) instead of printing their bytes.
