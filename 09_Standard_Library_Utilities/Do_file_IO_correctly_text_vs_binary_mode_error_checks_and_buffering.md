# Do file I/O correctly: text vs binary mode, error checks, and buffering

**Category:** Standard Library Utilities  
**Standard:** C++11  
**Reference:** <https://en.cppreference.com/w/cpp/io/basic_fstream>  

---

## Topic Overview

`std::ifstream`, `std::ofstream` and `std::fstream` wrap a file in a stream. They close the file automatically when they go out of scope, so they are already RAII types. Three things still need care: checking for errors at the right moments, choosing between text and binary mode, and not defeating the buffer.

| Open mode flag | Meaning |
| --- | --- |
| `std::ios::in` / `out` | open for reading / writing (`ifstream` and `ofstream` add these themselves) |
| `std::ios::trunc` | discard existing contents (the default for `ofstream` without `app`) |
| `std::ios::app` | every write goes to the end of the file |
| `std::ios::ate` | open, then seek to the end once |
| `std::ios::binary` | no newline translation (Q2) |
| `std::ios::noreplace` (C++23) | fail if the file already exists, like `fopen`'s `"x"` mode |

Where errors show up:

| Moment | How to detect it |
| --- | --- |
| opening fails (missing file, no permission) | the stream is false right after construction: `if (!in)` |
| a read fails or reaches the end | the read expression itself is false, as with any stream |
| a write fails (disk full, I/O error) | often only when the buffer is flushed. Check the stream after `flush()` or `close()` |
| why it failed | streams don't say. `std::filesystem::status`, or `errno` on most implementations, give the reason |

---

## Self-Assessment

### Q1: Read and write a whole file and check every step

Reading a whole file into a string is one line with `rdbuf()`. Writing needs an explicit `close()` and a check afterwards: data sits in the stream buffer until it is flushed, so a full disk may only be noticed at that point. The destructor also closes the file, but it cannot report failure.

```cpp
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>

std::optional<std::string> read_file(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open " + path;
        return std::nullopt;
    }
    std::ostringstream contents;
    contents << in.rdbuf();                          // copies the whole file
    if (in.bad()) {
        error = "read error in " + path;
        return std::nullopt;
    }
    return contents.str();
}

bool write_file(const std::string& path, const std::string& data, std::string& error) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot create " + path;
        return false;
    }
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    out.close();                                     // flushes: a full disk shows up here
    if (!out) {
        error = "write failed for " + path;
        return false;
    }
    return true;
}

int main() {
    std::string error;
    if (!write_file("settings.ini", "[window]\nwidth=800\n", error)) std::cout << error << '\n';

    if (auto text = read_file("settings.ini", error))
        std::cout << "read " << text->size() << " bytes\n";
    if (!read_file("missing.ini", error))
        std::cout << "error: " << error << '\n';
}
// Output:
// read 19 bytes
// error: cannot open missing.ini
```

For a precise reason ("no such file", "permission denied"), ask `std::filesystem`, which reports errors through `std::error_code`. For example, `std::filesystem::file_size(path, ec)` or `std::filesystem::status(path, ec)` give the reason in `ec.message()`. `errno` is usually set after a failed open as well, but the standard does not promise it.

For very large files, don't read everything at once. Read fixed-size chunks with `in.read(buf, n)` and use `in.gcount()` for the number of bytes actually read, since the last chunk is usually short.

### Q2: What is the difference between text and binary mode?

In *text* mode the stream translates line endings to the platform convention. On Windows, writing `'\n'` produces the two bytes `\r\n`, and reading turns `\r\n` back into `'\n'`. On POSIX systems both modes are identical. *Binary* mode passes every byte through unchanged:

```cpp
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

std::string read_bytes(const char* path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

int main() {
    { std::ofstream out("text.txt");                     out << "a\nb\n"; }
    { std::ofstream out("binary.txt", std::ios::binary); out << "a\nb\n"; }
    std::printf("text mode wrote %zu bytes, binary mode wrote %zu bytes\n",
                read_bytes("text.txt").size(), read_bytes("binary.txt").size());
}
```

Compiled with Clang against the MSVC standard library on Windows, this printed "text mode wrote 6 bytes, binary mode wrote 4 bytes". With g++ on Linux it printed 4 and 4.

Consequences:

- **Use binary mode for anything that is not text**: images, archives, serialized structures, and any file whose size or byte offsets you compute. In text mode on Windows, `tellg` offsets and byte counts don't match what was read, and a byte `0x1A` can be treated as end of file.
- **Use text mode for text that humans edit on the same platform.** When files travel between systems, prefer binary mode plus explicit handling: write `'\n'` and accept both `\n` and `\r\n` when reading. Otherwise a file written on Windows and read on Linux keeps a `'\r'` at the end of every line.
- Writing a struct with `out.write(reinterpret_cast<const char*>(&s), sizeof s)` copies padding and the machine's byte order. It works only for trivially copyable types read back by the same build. Portable formats serialize field by field with a defined byte order (see Serialization & Data Formats).

### Q3: How do you keep file and console I/O fast?

Streams buffer output and write it to the OS in large blocks. Two habits defeat the buffer:

- **`std::endl` flushes.** It writes `'\n'` *and* flushes the buffer, which costs a system call for every line. Use `'\n'`, and flush explicitly only when the data must be visible now (before a crash-prone operation, for an interactive prompt, or for a log another process tails).
- **Synchronizing with C stdio.** By default `std::cout` stays synchronized with `printf`, which on many implementations means unbuffered output. A program that uses only iostreams can turn this off.

<!-- compile: flags -O2 -->
```cpp
#include <chrono>
#include <cstdio>
#include <fstream>

template <class F>
double ms(F f) {
    auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    const int lines = 200000;
    double t_endl = ms([&] { std::ofstream out("endl.txt"); for (int i = 0; i < lines; ++i) out << i << std::endl; });
    double t_nl   = ms([&] { std::ofstream out("nl.txt");   for (int i = 0; i < lines; ++i) out << i << '\n'; });
    std::printf("std::endl: %.1f ms, newline: %.1f ms\n", t_endl, t_nl);
}
```

Writing 200,000 short lines, three runs on Windows (Clang 19, `-O2`) took 458 to 539 ms with `std::endl` and 48 to 70 ms with `'\n'`. On Linux (g++ 11, `-O2`, ext4) they took 78 to 100 ms and 9 to 13 ms. The data and the files are identical: the difference is 200,000 flushes.

For programs that read or write large amounts through the console:

```cpp
int main() {
    std::ios::sync_with_stdio(false);   // iostreams no longer synchronize with C stdio
    std::cin.tie(nullptr);              // reading from cin no longer flushes cout first
    // ... from here on, use only iostreams, not printf/scanf, for the console
}
```

Both are safe only if the program does not mix `printf` and `std::cout` for the same stream afterwards, and does not rely on prompts being flushed before input is read.

---

## Notes

- Check a stream right after opening it, and check output streams after `close()`. The destructor closes the file silently, even when the final flush failed.
- Prefer `std::filesystem` for anything about the file rather than its contents: existence, size, permissions, directories, and error reasons.
- Open binary data with `std::ios::binary`, always. On POSIX it costs nothing, and on Windows it prevents silent corruption.
- Use `'\n'`, not `std::endl`, unless you really need a flush.
- A stream owns its file handle. Move a stream (C++11) to transfer ownership. Copying is not possible.
- For formatted text output, `std::print` and `std::format` (C++23) are faster and safer than iostream formatting. Streams remain the portable way to read.
