# Build an HTTP server, part 1: parse HTTP/1.1 requests incrementally

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://www.rfc-editor.org/rfc/rfc9112>  

---

## Topic Overview

The final project is a small HTTP/1.1 server, in three parts:

1. **Parsing** (this part): turn the bytes that arrive on a connection into request objects.
2. **Routing and responses**: dispatch requests to handlers by method and path, with path parameters, and write well-formed responses with keep-alive rules.
3. **Serving**: sockets, a thread pool, keep-alive connections, and a graceful shutdown.

The parser has to cope with how TCP actually delivers data: as a *byte stream*, not as messages. One `recv` may return half a header line, the rest of a body plus the start of the next request, or a single byte. So the parser is *incremental*. It is fed whatever has arrived, keeps state between calls, and reports `incomplete`, `complete` or `error`. It never blocks and never assumes a request arrives in one piece.

An HTTP/1.1 request is text lines ending in CRLF, then an optional body whose length comes from `Content-Length`:

```text
POST /notes HTTP/1.1\r\n            request line: method, target, version
Host: example.com\r\n               header fields: name ":" value
Content-Length: 11\r\n
\r\n                                an empty line ends the headers
hello world                         exactly Content-Length bytes of body
```

---

## Self-Assessment

### Q1: Implement an incremental request parser with limits

```cpp
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct Request {
    std::string method, target, version;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;

    std::optional<std::string_view> header(std::string_view name) const;
};

bool iequals(std::string_view a, std::string_view b) {             // header names are case-insensitive
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
    });
}

std::optional<std::string_view> Request::header(std::string_view name) const {
    for (const auto& [k, v] : headers)
        if (iequals(k, name)) return v;
    return std::nullopt;
}

enum class Status { incomplete, complete, error };

// Feed bytes as they arrive from the network, in chunks of any size.
class RequestParser {
public:
    Status feed(std::string_view data) {
        if (state_ == State::failed) return Status::error;
        buffer_.append(data);
        return advance();
    }
    // Start the next request; bytes already received beyond the last request are kept (pipelining).
    Status next() {
        request_ = Request{};
        state_ = State::request_line;
        return advance();
    }
    const Request& request() const { return request_; }
    int error_status() const { return error_status_; }
    const std::string& error_reason() const { return error_reason_; }

private:
    enum class State { request_line, headers, body, done, failed };
    static constexpr std::size_t max_header_bytes = 8 * 1024;
    static constexpr std::size_t max_body_bytes = 1024 * 1024;

    State state_ = State::request_line;
    std::string buffer_;                          // received but not yet consumed bytes
    std::size_t header_bytes_ = 0;
    std::size_t content_length_ = 0;
    Request request_;
    int error_status_ = 0;
    std::string error_reason_;

    Status fail(int status, std::string reason) {
        state_ = State::failed;
        error_status_ = status;
        error_reason_ = std::move(reason);
        return Status::error;
    }

    // Takes one line (without its CRLF, or a bare LF) off the buffer, if a whole line has arrived.
    std::optional<std::string> take_line() {
        std::size_t end = buffer_.find('\n');
        if (end == std::string::npos) return std::nullopt;
        std::string line = buffer_.substr(0, end);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        buffer_.erase(0, end + 1);
        header_bytes_ += end + 1;
        return line;
    }

    Status advance() {
        while (true) {
            if (state_ == State::request_line || state_ == State::headers) {
                if (header_bytes_ + buffer_.size() > max_header_bytes && buffer_.find('\n') == std::string::npos)
                    return fail(431, "request header fields too large");
                std::optional<std::string> line = take_line();
                if (!line) return Status::incomplete;
                if (header_bytes_ > max_header_bytes) return fail(431, "request header fields too large");
                Status s = state_ == State::request_line ? request_line(*line) : header_line(*line);
                if (s != Status::incomplete) return s;
            } else if (state_ == State::body) {
                if (buffer_.size() < content_length_) return Status::incomplete;
                request_.body = buffer_.substr(0, content_length_);
                buffer_.erase(0, content_length_);
                state_ = State::done;
            } else {
                return state_ == State::done ? Status::complete : Status::error;
            }
        }
    }

    Status request_line(const std::string& line) {
        if (line.empty()) return Status::incomplete;          // tolerate blank lines between requests
        std::size_t a = line.find(' '), b = line.rfind(' ');
        if (a == std::string::npos || a == b) return fail(400, "malformed request line");
        request_.method = line.substr(0, a);
        request_.target = line.substr(a + 1, b - a - 1);
        request_.version = line.substr(b + 1);
        if (request_.target.empty() || request_.target.find(' ') != std::string::npos) return fail(400, "malformed request line");
        if (request_.version != "HTTP/1.1" && request_.version != "HTTP/1.0") return fail(505, "HTTP version not supported");
        state_ = State::headers;
        header_bytes_ = 0;
        return Status::incomplete;
    }

    Status header_line(const std::string& line) {
        if (line.empty()) return end_of_headers();
        std::size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) return fail(400, "malformed header line");
        std::string name = line.substr(0, colon);
        if (name.back() == ' ' || name.back() == '\t') return fail(400, "whitespace before ':' in header");
        std::string_view value(line);
        value.remove_prefix(colon + 1);
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.remove_prefix(1);
        while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.remove_suffix(1);
        request_.headers.emplace_back(std::move(name), std::string(value));
        return Status::incomplete;
    }

    Status end_of_headers() {
        if (request_.header("Transfer-Encoding")) {
            if (request_.header("Content-Length")) return fail(400, "both Transfer-Encoding and Content-Length");
            return fail(501, "Transfer-Encoding not implemented");
        }
        std::optional<std::string_view> length;
        for (const auto& [k, v] : request_.headers) {          // every Content-Length must agree
            if (!iequals(k, "Content-Length")) continue;
            if (length && *length != v) return fail(400, "conflicting Content-Length headers");
            length = v;
        }
        content_length_ = 0;
        if (length) {
            auto [end, ec] = std::from_chars(length->data(), length->data() + length->size(), content_length_);
            if (ec != std::errc{} || end != length->data() + length->size()) return fail(400, "invalid Content-Length");
            if (content_length_ > max_body_bytes) return fail(413, "content too large");
        }
        state_ = State::body;
        return Status::incomplete;                             // advance() continues with the body
    }
};

void report(const char* title, RequestParser& p, Status s) {
    if (s == Status::error) {
        std::printf("%-30s -> %d %s\n", title, p.error_status(), p.error_reason().c_str());
    } else if (s == Status::complete) {
        const Request& r = p.request();
        std::printf("%-30s -> %s %s %s, %zu headers, body \"%s\"\n", title, r.method.c_str(), r.target.c_str(),
                    r.version.c_str(), r.headers.size(), r.body.c_str());
    } else {
        std::printf("%-30s -> incomplete, waiting for more bytes\n", title);
    }
}

int main() {
    const std::string post =
        "POST /notes HTTP/1.1\r\nHost: example.com\r\nContent-Type: text/plain\r\nContent-Length: 11\r\n\r\nhello world";

    RequestParser chunked;                                     // bytes arrive 7 at a time
    Status s = Status::incomplete;
    int feeds = 0;
    for (std::size_t i = 0; i < post.size() && s == Status::incomplete; i += 7, ++feeds)
        s = chunked.feed(std::string_view(post).substr(i, 7));
    std::printf("complete after %d reads of 7 bytes\n", feeds);
    report("POST in 7-byte pieces", chunked, s);

    RequestParser pipelined;                                   // two requests in one read
    report("first of two pipelined", pipelined, pipelined.feed("GET /a HTTP/1.1\r\nHost: x\r\n\r\nGET /b HTTP/1.1\r\nHost: x\r\n\r\n"));
    report("second of two pipelined", pipelined, pipelined.next());

    RequestParser partial;
    report("body still arriving", partial, partial.feed("POST /x HTTP/1.1\r\nContent-Length: 5\r\n\r\nab"));

    const std::pair<const char*, std::string> bad[] = {
        {"no version", "GET /\r\n\r\n"},
        {"HTTP/2.0 request line", "GET / HTTP/2.0\r\n\r\n"},
        {"space before colon", "GET / HTTP/1.1\r\nHost : x\r\n\r\n"},
        {"conflicting lengths", "POST / HTTP/1.1\r\nContent-Length: 3\r\ncontent-length: 4\r\n\r\nabcd"},
        {"chunked body", "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n"},
        {"huge header", "GET / HTTP/1.1\r\nX-Big: " + std::string(9000, 'a') + "\r\n\r\n"},
    };
    for (const auto& [title, text] : bad) {
        RequestParser p;
        report(title, p, p.feed(text));
    }
}
// Output:
// complete after 15 reads of 7 bytes
// POST in 7-byte pieces          -> POST /notes HTTP/1.1, 3 headers, body "hello world"
// first of two pipelined         -> GET /a HTTP/1.1, 1 headers, body ""
// second of two pipelined        -> GET /b HTTP/1.1, 1 headers, body ""
// body still arriving            -> incomplete, waiting for more bytes
// no version                     -> 400 malformed request line
// HTTP/2.0 request line          -> 505 HTTP version not supported
// space before colon             -> 400 whitespace before ':' in header
// conflicting lengths            -> 400 conflicting Content-Length headers
// chunked body                   -> 501 Transfer-Encoding not implemented
// huge header                    -> 431 request header fields too large
```

The 100-byte request fed 7 bytes at a time completes on the 15th read, exactly when its last body byte arrives. Two pipelined requests delivered in one read are parsed one after the other, with `next()` reusing the bytes left in the buffer. A body that has not fully arrived leaves the parser waiting. The output is the same with g++ and with Clang, and the g++ build runs clean under AddressSanitizer and UndefinedBehaviorSanitizer.

### Q2: Why must a parser reject some requests that look harmless?

Several of the rejected inputs are about *request smuggling*. When a proxy and a server parse the same bytes differently, an attacker can hide a second request inside the first: the proxy forwards what it thinks is one request, and the server sees two. RFC 9112 closes these gaps, and the parser follows it:

- **Whitespace between a header name and the colon** (`Host : x`) must be rejected with 400. Some parsers trim it and others don't, so one component would see a header that another ignores.
- **Conflicting `Content-Length` values** (`3` and `4`) must be rejected. Which one wins would decide where the body ends, and therefore where the next request begins.
- **`Transfer-Encoding` together with `Content-Length`** is rejected here. The RFC lets the encoding take precedence, but rejecting is safer for a server that does not implement chunked bodies anyway, which is why plain `chunked` gets 501 Not Implemented.

Other limits protect resources: a 431 for header sections larger than 8 KB (checked *while* receiving, so a client cannot make the server buffer endless data without a newline), and a 413 for bodies over 1 MB. Each rejection uses the status code that tells a client exactly what went wrong.

### Q3: How should parser state and buffers be organized?

The parser is a state machine (request line, headers, body, done or failed) over a buffer of received but unconsumed bytes:

- **Consume as you go.** Each complete line is removed from the buffer when parsed, so whatever remains after a request completes is the beginning of the next one. That makes pipelining fall out naturally.
- **Tolerate what the RFC allows, reject what it forbids.** Recipients may accept a bare LF as a line ending and may ignore blank lines before a request line, so the parser does both. It never guesses at malformed input.
- **Header names are case-insensitive**, so `Content-Length` and `content-length` are the same field. That is how the conflicting-lengths case is caught.
- **Allocation is bounded by the limits.** The buffer holds at most one header section plus one body, and nothing grows without bound.

A production parser goes further: it avoids copying by storing headers as `std::string_view` into the receive buffer (with care about the buffer's lifetime), decodes chunked bodies, and limits the number of headers as well as their size. llhttp (Node.js) and picohttpparser are well-tested C parsers to study, or to use instead.

Exercise: implement `Transfer-Encoding: chunked`. The body becomes a sequence of `size-in-hex CRLF data CRLF` chunks, ended by a zero-size chunk. Add a test that feeds it one byte at a time.

---

## Notes

- TCP delivers a byte stream. Parse incrementally: accept any chunk size, keep state, and report incomplete, complete or error.
- Keep unconsumed bytes in the parser after a request completes. They are the start of the next pipelined request.
- Reject what RFC 9112 forbids (whitespace before the colon, conflicting `Content-Length`, ambiguous framing) to prevent request smuggling.
- Bound header and body sizes, and check the header limit while bytes are still arriving.
- Map each failure to its precise status code: 400, 413, 431, 501 or 505.
