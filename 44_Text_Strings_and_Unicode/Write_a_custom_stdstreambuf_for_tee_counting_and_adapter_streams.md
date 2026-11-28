# Write a custom std::streambuf for tee, counting, and adapter streams

**Category:** Text Strings and Unicode  
**Standard:** C++98  
**Reference:** <https://en.cppreference.com/w/cpp/io/basic_streambuf>  

---

## Topic Overview

An `std::ostream` or `std::istream` does no I/O itself. It formats values and hands characters to a *stream buffer*, an object derived from `std::streambuf`, which decides where the characters actually go. Replacing the stream buffer is how you send `<<` output to a socket, a logging system, two destinations at once, or a compressor, while all existing code that writes to an `std::ostream&` keeps working.

A stream buffer owns an optional put area (for output) and get area (for input), described by three pointers each. The stream writes into the put area directly, and only calls your virtual functions when it is full or missing:

| Virtual function | Called when | You must |
| --- | --- | --- |
| `overflow(int_type ch)` | The put area is full or absent | Consume `ch` (unless it is `eof()`); return `ch`, or `eof()` on failure |
| `xsputn(const char*, streamsize n)` | Writing a block (optional) | Consume `n` characters efficiently; return how many were written |
| `sync()` | `flush()` or `std::endl` | Push buffered data to the destination; return 0 on success |
| `underflow()` | The get area is empty | Refill it and return the next character without consuming it, or `eof()` |
| `uflow()` | Reading one character (defaults to `underflow` then advance) | Usually leave the default |

The simplest output buffer has no put area at all, so every character goes to `overflow`. That is slow for large volumes but fine for wrappers, and it is the clearest way to start.

---

## Self-Assessment

### Q1: Write a tee buffer that copies output to two streams

A tee buffer forwards every character to two other stream buffers. Install it in an `std::ostream` and anything written there appears in both places:

```cpp
#include <algorithm>
#include <iostream>
#include <sstream>
#include <streambuf>

class TeeBuf : public std::streambuf {
public:
    TeeBuf(std::streambuf* a, std::streambuf* b) : a_(a), b_(b) {}

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
            return traits_type::not_eof(ch);
        const char c = traits_type::to_char_type(ch);
        const bool ok_a = !traits_type::eq_int_type(a_->sputc(c), traits_type::eof());
        const bool ok_b = !traits_type::eq_int_type(b_->sputc(c), traits_type::eof());
        return (ok_a && ok_b) ? ch : traits_type::eof();
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        const std::streamsize na = a_->sputn(s, n), nb = b_->sputn(s, n);
        return std::min(na, nb);                        // block writes, not char by char
    }
    int sync() override {
        return (a_->pubsync() == 0 && b_->pubsync() == 0) ? 0 : -1;
    }

private:
    std::streambuf* a_;
    std::streambuf* b_;
};

int main() {
    std::ostringstream log;
    TeeBuf tee(std::cout.rdbuf(), log.rdbuf());
    std::ostream both(&tee);

    both << "answer = " << 42 << '\n';
    both << "pi ~ " << 3.14159 << std::endl;      // endl triggers sync()

    std::cout << "--- captured in the log ---\n" << log.str();
}
// Output:
// answer = 42
// pi ~ 3.14159
// --- captured in the log ---
// answer = 42
// pi ~ 3.14159
```

The tee does not own either destination. The `ostream` stores a pointer to the buffer, so the buffer must outlive the stream that uses it.

### Q2: Count lines and bytes while prefixing each line

A buffer can transform output as it passes through. This one counts bytes and lines, and inserts a prefix at the start of each line. That is useful for indenting nested output or tagging log lines with a component name:

```cpp
#include <iostream>
#include <streambuf>
#include <string>

class PrefixBuf : public std::streambuf {
public:
    PrefixBuf(std::streambuf* dest, std::string prefix)
        : dest_(dest), prefix_(std::move(prefix)) {}
    std::size_t bytes() const { return bytes_; }
    std::size_t lines() const { return lines_; }

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (at_line_start_) {
            dest_->sputn(prefix_.data(), static_cast<std::streamsize>(prefix_.size()));
            at_line_start_ = false;
        }
        const char c = traits_type::to_char_type(ch);
        ++bytes_;
        if (c == '\n') { ++lines_; at_line_start_ = true; }
        return dest_->sputc(c);
    }
    int sync() override { return dest_->pubsync(); }

private:
    std::streambuf* dest_;
    std::string prefix_;
    bool at_line_start_ = true;
    std::size_t bytes_ = 0, lines_ = 0;
};

int main() {
    PrefixBuf buf(std::cout.rdbuf(), "[net] ");
    std::ostream net(&buf);
    net << "connecting to " << "example.org" << '\n'
        << "connected in " << 12 << " ms\n";
    std::cout << "wrote " << buf.bytes() << " bytes in " << buf.lines() << " lines\n";
}
// Output:
// [net] connecting to example.org
// [net] connected in 12 ms
// wrote 45 bytes in 2 lines
```

Because this class does not override `xsputn`, the default implementation calls `overflow` once per character, so the prefix logic sees every character. If you add a block-write override for speed, it must scan for newlines too.

### Q3: Read from an existing memory buffer without copying it

For input, set the get area to point at existing memory with `setg(begin, current, end)`. The stream then reads directly from it, and `underflow` only runs at the end, where returning `eof()` ends the stream:

```cpp
#include <iostream>
#include <streambuf>
#include <string>
#include <string_view>

class ViewBuf : public std::streambuf {
public:
    explicit ViewBuf(std::string_view data) {
        char* p = const_cast<char*>(data.data());   // get area is read-only in practice
        setg(p, p, p + data.size());
    }
protected:
    int_type underflow() override { return traits_type::eof(); }   // nothing more to read
};

int main() {
    constexpr std::string_view config = "width 640\nheight 480\ndepth 24\n";
    ViewBuf buf(config);
    std::istream in(&buf);

    std::string key;
    int value = 0, total = 0;
    while (in >> key >> value) {
        std::cout << key << " = " << value << '\n';
        total += value;
    }
    std::cout << "sum " << total << '\n';
}
// Output:
// width = 640
// height = 480
// depth = 24
// sum 1144
```

The `const_cast` is only safe because the stream never writes into the get area unless you call `putback` with a different character. C++23 added `std::ispanstream`, which does this for you over a `std::span<const char>`. Prefer it when available, and keep custom input buffers for sources the standard does not cover, such as a decompressor or a socket.

---

## Notes

- Override `xsputn` for performance in buffers that forward data in blocks. The default sends one character at a time through `overflow`.
- For buffered output, allocate an array, call `setp(begin, end)`, and in `overflow` and `sync` flush `pbase()` to `pptr()` before resetting the put area.
- Swapping buffers with `std::cout.rdbuf(&mybuf)` redirects all `std::cout` output, including from code you do not control. Restore the old pointer before `mybuf` is destroyed.
- Stream buffers are not thread-safe. Use one per thread, or wrap the final destination with `std::osyncstream`.
