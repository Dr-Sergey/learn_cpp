# Build an HTTP server, part 3: serve connections on a thread pool and shut down cleanly

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://www.rfc-editor.org/rfc/rfc9112#section-9>  

---

## Topic Overview

Parts 1 and 2 built everything HTTP-specific without touching the network: a parser that accepts bytes in chunks of any size, and a router that turns a `Request` into a `Response`. This part connects them to real TCP connections and adds what turns them into a server:

- **A small socket layer**: a move-only RAII `Socket`, plus `send_all` and `receive`, over the BSD sockets API. The differences between Winsock and POSIX sockets are kept in one `#ifdef` block.
- **A fixed-size thread pool** built from `std::jthread` and `std::condition_variable_any`. The main thread accepts connections and queues them, and each of four workers serves one connection at a time.
- **A connection loop** that receives bytes, feeds the parser, dispatches complete requests and sends the responses. It repeats while the connection is kept alive, including for requests that a client pipelined into a single write.
- **A clean shutdown.** `POST /shutdown`, Ctrl+C or SIGTERM makes the server stop accepting connections, finish the ones it already accepted, and exit.

---

## Self-Assessment

### Q1: Put the parser, the router and sockets together into a working server

The program below is complete. Part 1's parser and part 2's routing and response code are included unchanged, and the new code starts at the `// ---------- sockets` comment. It builds without warnings with g++ 11 on Linux (`g++ -std=c++20 -Wall -Wextra -pthread server.cpp -o server`), and with Clang 19 (`-Wall -Wextra`) and MSVC (`cl /std:c++20 /W4 /EHsc server.cpp`) on Windows. The `#pragma comment(lib, "ws2_32.lib")` line links Winsock for MSVC and Clang. MinGW's GCC ignores that pragma and needs `-lws2_32`.

<!-- compile: norun: a server: it waits for connections until it is told to stop -->
```cpp
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <condition_variable>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

// ---------- request parsing: part 1, unchanged ----------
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

// ---------- routing and responses: part 2, unchanged ----------
struct Response {
    int status = 200;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
};

const char* reason(int status) {
    switch (status) {
    case 200: return "OK";
    case 201: return "Created";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 413: return "Content Too Large";
    case 431: return "Request Header Fields Too Large";
    case 501: return "Not Implemented";
    case 505: return "HTTP Version Not Supported";
    default:  return "Internal Server Error";
    }
}

// HTTP/1.1 connections stay open unless a side says "close"; HTTP/1.0 ones close unless asked to stay.
bool keep_alive(const Request& r) {
    std::optional<std::string_view> c = r.header("Connection");
    if (r.version == "HTTP/1.0") return c && iequals(*c, "keep-alive");
    return !(c && iequals(*c, "close"));
}

std::string serialize(const Response& res, bool keep) {
    std::string out = "HTTP/1.1 " + std::to_string(res.status) + " " + reason(res.status) + "\r\n";
    for (const auto& [k, v] : res.headers) out += k + ": " + v + "\r\n";
    if (res.status != 204) out += "Content-Length: " + std::to_string(res.body.size()) + "\r\n";
    out += keep ? "Connection: keep-alive\r\n\r\n" : "Connection: close\r\n\r\n";
    return out + res.body;
}

std::optional<std::string> percent_decode(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') { out += s[i]; continue; }
        if (i + 2 >= s.size() || !std::isxdigit(static_cast<unsigned char>(s[i + 1])) ||
            !std::isxdigit(static_cast<unsigned char>(s[i + 2])))
            return std::nullopt;
        out += static_cast<char>(std::stoi(std::string(s.substr(i + 1, 2)), nullptr, 16));
        i += 2;
    }
    return out;
}

std::vector<std::string_view> split_path(std::string_view path) {
    std::vector<std::string_view> parts;
    while (!path.empty()) {
        if (path.front() == '/') { path.remove_prefix(1); continue; }
        std::size_t end = path.find('/');
        parts.push_back(path.substr(0, end));
        path.remove_prefix(end == std::string_view::npos ? path.size() : end);
    }
    return parts;
}

using Params = std::map<std::string, std::string, std::less<>>;
using Handler = std::function<Response(const Request&, const Params&)>;

class Router {
public:
    void add(std::string method, std::string_view pattern, Handler handler) {
        std::vector<std::string> segments;
        for (std::string_view s : split_path(pattern)) segments.emplace_back(s);
        routes_.push_back({std::move(method), std::move(segments), std::move(handler)});
    }

    Response dispatch(const Request& req) const {
        std::string_view target = req.target;
        std::string_view path = target.substr(0, target.find('?'));       // the query is handled by handlers
        std::vector<std::string> segments;
        for (std::string_view raw : split_path(path)) {
            std::optional<std::string> decoded = percent_decode(raw);
            if (!decoded) return {400, {}, "bad percent-encoding\n"};
            segments.push_back(std::move(*decoded));
        }

        std::string allowed;                                             // methods of routes whose path matched
        for (const Route& route : routes_) {
            Params params;
            if (!matches(route, segments, params)) continue;
            if (route.method != req.method) {
                allowed += (allowed.empty() ? "" : ", ") + route.method;
                continue;
            }
            try {
                return route.handler(req, params);
            } catch (const std::exception&) {                            // a bug in one handler is not a crash
                // A real server logs the exception for operators, but never sends internals to clients.
                return {500, {}, "internal server error\n"};
            }
        }
        if (!allowed.empty()) return {405, {{"Allow", allowed}}, "method not allowed\n"};
        return {404, {}, "no such resource\n"};
    }

private:
    struct Route {
        std::string method;
        std::vector<std::string> segments;                               // literal, or "{name}"
        Handler handler;
    };
    std::vector<Route> routes_;

    static bool matches(const Route& route, const std::vector<std::string>& segments, Params& params) {
        if (route.segments.size() != segments.size()) return false;
        for (std::size_t i = 0; i < segments.size(); ++i) {
            const std::string& pat = route.segments[i];
            if (pat.size() > 2 && pat.front() == '{' && pat.back() == '}') params[pat.substr(1, pat.size() - 2)] = segments[i];
            else if (pat != segments[i]) return false;
        }
        return true;
    }
};

// ---------- sockets: the small portable layer the server needs ----------
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using socket_t = SOCKET;
constexpr socket_t no_socket = INVALID_SOCKET;
void close_socket(socket_t s) { closesocket(s); }
bool interrupted() { return false; }

struct NetworkInit {                                  // Winsock must be started before the first socket call
    NetworkInit() { WSADATA wsa; if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) throw std::runtime_error("WSAStartup failed"); }
    ~NetworkInit() { WSACleanup(); }
};
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
constexpr socket_t no_socket = -1;
void close_socket(socket_t s) { ::close(s); }
bool interrupted() { return errno == EINTR; }         // a signal handler ran on this thread during the call

struct NetworkInit {                                  // sending to a peer that has gone raises SIGPIPE, which
    NetworkInit() { std::signal(SIGPIPE, SIG_IGN); }  // kills the process; ignored, send() just fails
};
#endif

class Socket {                                        // owns one socket; move-only
public:
    explicit Socket(socket_t s = no_socket) noexcept : s_(s) {}
    Socket(Socket&& o) noexcept : s_(std::exchange(o.s_, no_socket)) {}
    Socket& operator=(Socket&& o) noexcept { if (this != &o) { reset(); s_ = std::exchange(o.s_, no_socket); } return *this; }
    ~Socket() { reset(); }
    void reset() noexcept { if (s_ != no_socket) close_socket(std::exchange(s_, no_socket)); }
    socket_t get() const noexcept { return s_; }
    explicit operator bool() const noexcept { return s_ != no_socket; }
private:
    socket_t s_;
};

bool send_all(const Socket& s, std::string_view data) {
    while (!data.empty()) {
        auto n = ::send(s.get(), data.data(), static_cast<int>(data.size()), 0);
        if (n < 0 && interrupted()) continue;
        if (n <= 0) return false;
        data.remove_prefix(static_cast<std::size_t>(n));
    }
    return true;
}

// Bytes received; 0 when the peer closed the connection; negative on error or when the timeout expired.
int receive(const Socket& s, char* buffer, int size) {
    while (true) {
        auto n = ::recv(s.get(), buffer, size, 0);
        if (n < 0 && interrupted()) continue;
        return static_cast<int>(n);
    }
}

void set_receive_timeout(const Socket& s, int seconds) {
#ifdef _WIN32
    DWORD ms = static_cast<DWORD>(seconds) * 1000;
    setsockopt(s.get(), SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&ms), sizeof ms);
#else
    timeval tv{seconds, 0};
    setsockopt(s.get(), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
#endif
}

// ---------- a fixed-size thread pool ----------
class ThreadPool {
public:
    explicit ThreadPool(unsigned threads) {
        for (unsigned i = 0; i < threads; ++i)
            workers_.emplace_back([this](std::stop_token stop) { work(stop); });
    }
    void submit(std::function<void()> job) {
        { std::lock_guard lock(mutex_); jobs_.push(std::move(job)); }
        ready_.notify_one();
    }
    // ~ThreadPool: each jthread requests stop and joins. A worker that sees the stop request still
    // takes queued jobs; it exits only when the queue is empty.

private:
    void work(std::stop_token stop) {
        while (true) {
            std::function<void()> job;
            {
                std::unique_lock lock(mutex_);
                if (!ready_.wait(lock, stop, [&] { return !jobs_.empty(); })) return;   // stopped and no work left
                job = std::move(jobs_.front());
                jobs_.pop();
            }
            job();
        }
    }
    std::mutex mutex_;
    std::condition_variable_any ready_;
    std::queue<std::function<void()>> jobs_;
    std::vector<std::jthread> workers_;           // declared last: joined before the queue is destroyed
};

// ---------- one connection: parse, route, respond, repeat while keep-alive ----------
std::atomic<bool> running{true};
std::atomic<int> requests_served{0};
static_assert(std::atomic<bool>::is_always_lock_free);   // lock-free atomics may be used in a signal handler

extern "C" void on_stop_signal(int sig) {         // Ctrl+C (SIGINT) or a service manager's SIGTERM
    running = false;                              // the first one: finish in-flight work, then exit
    std::signal(sig, SIG_DFL);                    // a second one terminates the process at once
}

void serve(Socket client, const Router& router) {
    set_receive_timeout(client, 5);               // idle keep-alive connections are closed after 5 s
    RequestParser parser;
    Status status = Status::incomplete;
    char buffer[4096];
    while (true) {
        if (status == Status::incomplete) {
            int n = receive(client, buffer, sizeof buffer);
            if (n <= 0) return;                   // closed by the client, timed out, or failed
            status = parser.feed(std::string_view(buffer, static_cast<std::size_t>(n)));
            continue;
        }
        if (status == Status::error) {            // answer malformed requests, then close
            send_all(client, serialize({parser.error_status(), {}, parser.error_reason() + "\n"}, false));
            return;
        }
        const Request& request = parser.request();
        Response response = router.dispatch(request);
        ++requests_served;
        bool keep = keep_alive(request) && running.load();
        if (!send_all(client, serialize(response, keep)) || !keep) return;
        status = parser.next();                   // a pipelined request may already be buffered
    }
}

int main(int argc, char** argv) {
    unsigned short port = argc > 1 ? static_cast<unsigned short>(std::stoi(argv[1])) : 8080;
    NetworkInit network;
    std::signal(SIGINT, on_stop_signal);
    std::signal(SIGTERM, on_stop_signal);

    Router router;
    router.add("GET", "/hello", [](const Request&, const Params&) {
        return Response{200, {{"Content-Type", "text/plain"}}, "hello\n"};
    });
    router.add("GET", "/echo/{text}", [](const Request&, const Params& p) {
        return Response{200, {{"Content-Type", "text/plain"}}, p.at("text") + "\n"};
    });
    router.add("POST", "/shutdown", [](const Request&, const Params&) {
        running = false;                          // the accept loop notices within 200 ms
        return Response{200, {{"Content-Type", "text/plain"}}, "shutting down\n"};
    });

    Socket listener(::socket(AF_INET, SOCK_STREAM, 0));
#ifndef _WIN32
    int yes = 1;                                  // restart at once even while old connections sit in TIME_WAIT
    setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
#endif                                            // (on Windows this option would let another socket steal the port)
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);                   // 127.0.0.1 only
    if (!listener || ::bind(listener.get(), reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 ||
        ::listen(listener.get(), SOMAXCONN) != 0) {
        std::fprintf(stderr, "cannot listen on port %u\n", port);
        return 1;
    }
    std::printf("listening on http://127.0.0.1:%u\n", port);
    std::fflush(stdout);

    {
        ThreadPool pool(4);
        while (running) {
            fd_set readable;                      // wait at most 200 ms, so the loop sees `running` change
            FD_ZERO(&readable);
            FD_SET(listener.get(), &readable);
            timeval tv{0, 200'000};
            if (::select(static_cast<int>(listener.get()) + 1, &readable, nullptr, nullptr, &tv) <= 0) continue;
            Socket client(::accept(listener.get(), nullptr, nullptr));
            if (!client) continue;
            auto shared = std::make_shared<Socket>(std::move(client));   // std::function needs a copyable job
            pool.submit([shared, &router] { serve(std::move(*shared), router); });
        }
        listener.reset();                         // new clients are refused from now on
        std::printf("stopping: finishing open connections\n");
        std::fflush(stdout);
    }                                             // ~ThreadPool joins the workers: in-flight requests finish

    std::printf("stopped; requests served: %d\n", requests_served.load());
}
```

Start the server in one terminal and use curl in another. This session was recorded on Linux with curl 7.81:

```text
$ curl -i http://127.0.0.1:8080/hello
HTTP/1.1 200 OK
Content-Type: text/plain
Content-Length: 6
Connection: keep-alive

hello
$ curl -i -X PUT http://127.0.0.1:8080/hello
HTTP/1.1 405 Method Not Allowed
Allow: GET
Content-Length: 19
Connection: keep-alive

method not allowed
$ curl http://127.0.0.1:8080/echo/hello%20world
hello world
$ curl http://127.0.0.1:8080/hello http://127.0.0.1:8080/echo/again
hello
again
$ curl -X POST http://127.0.0.1:8080/shutdown
shutting down
```

The server's terminal, after the last command:

```text
$ ./server
listening on http://127.0.0.1:8080
stopping: finishing open connections
stopped; requests served: 6
```

The 405 counts as a served request, because the router answered it. When curl gets two URLs for the same host, it sends both requests on one connection: with `-v`, it prints `* Re-using existing connection! (#0) with host 127.0.0.1` before the second one.

A Python script that speaks raw HTTP over sockets tested the rest. The results were the same for the Clang and MSVC builds on Windows and the g++ build on Linux:

- **Keep-alive.** Three requests went over one connection. The first two responses said `Connection: keep-alive`. The third request carried `Connection: close`, so its response said `Connection: close`, and the server closed the connection.
- **Pipelining.** Two requests sent in a single write got two responses, in order.
- **Malformed requests** got the parser's status, and then the server closed the connection:

  | Request | Response |
  | --- | --- |
  | a garbage request line | 400 Bad Request |
  | `HTTP/2.0` | 505 HTTP Version Not Supported |
  | a 10 KB header | 431 Request Header Fields Too Large |
  | `Content-Length: 2000000` | 413 Content Too Large |
  | `Transfer-Encoding: chunked` | 501 Not Implemented |

- **Concurrency.** 200 requests from 20 client threads, each request on a new connection, all got 200 OK.
- **Sanitizers.** On Linux, the whole test run was clean under ThreadSanitizer, and under AddressSanitizer combined with UndefinedBehaviorSanitizer.

### Q2: How do the thread pool and the connection loop work, and where does this design reach its limits?

**The pool:**

- **Accepting and serving are separate.** The main thread only accepts connections. Each accepted socket becomes a job in the pool's queue, and the worker that takes the job owns that connection for its whole life, across all its keep-alive requests.
- **Jobs hold the socket through a `std::shared_ptr`.** `std::function` requires a copyable callable, but `Socket` is move-only. C++23's [`std::move_only_function`](../04_Move_Semantics_and_Value_Categories/Use_stdmove_only_function_C++23_for_non-copyable_callable_wrappers.md) removes the need for this workaround.
- **Workers wait on a stop token, not a flag.** A worker sleeps in `condition_variable_any::wait(lock, stop_token, predicate)`, which returns when a job arrives or when a stop is requested, so the pool needs no shutdown flag of its own ([`std::jthread` and stop tokens](../10_Concurrency_and_Parallelism/Use_stdjthread_and_stop_tokens_C++20_for_cooperative_cancellation.md)).
- **Queued connections are still served after a stop.** After a stop request, that `wait` returns the predicate's value without sleeping, so a worker keeps taking jobs until the queue is empty. This was checked on Linux by occupying all four workers with idle connections, queueing a fifth connection, and then sending SIGINT. The fifth request was answered 4.60 s later, as soon as a worker came free, with `Connection: close`.
- **Member order matters.** `workers_` is declared last, so it is destroyed first. Each `std::jthread` then requests stop and joins while the mutex, condition variable and queue it uses still exist. If `workers_` were declared first, it would be destroyed last, and the threads would still be running while those members were destroyed.

**The connection loop** acts on the parser's three results:

- **`incomplete`**: receive more bytes and feed them to the parser.
- **`error`**: the request cannot be framed, so nothing after it in the byte stream can be trusted. Send the parser's status (400, 413, 431, 501 or 505) with `Connection: close`, and drop the connection.
- **`complete`**: dispatch the request and send the response. If the connection stays open, call `parser.next()`. It can return `complete` again at once, when the client pipelined several requests into one write.

**Timeouts.** A receive timeout (`SO_RCVTIMEO`) of 5 seconds ends a `recv` that gets nothing. Without it, a client that connects and never sends a byte would hold a worker forever.

**The limit.** With blocking sockets, a connection occupies a thread even while it is idle. With four workers and four idle keep-alive connections open, a new request waited about 5 seconds (4.98–5.10 s across the runs), until the idle connections timed out. Throughput is not the problem: 200 short requests on fresh connections took 0.02–0.03 s on Windows and 0.06 s on Linux. A bigger pool only moves the limit, because thousands of mostly idle connections would need thousands of threads. Servers that handle many connections instead wait for events on all their sockets at once: with `epoll` (Linux), `kqueue` (BSD and macOS), I/O completion ports (Windows) or `io_uring` (Linux). They usually do this through a library such as Asio ([Use Asio for async TCP networking with coroutines](../22_Networking_and_IO/Use_Asio_for_async_TCP_networking_with_coroutines.md)). [Implement a single-threaded event loop that schedules coroutines](../46_Build_It_Yourself/Implement_a_single-threaded_event_loop_that_schedules_coroutines.md) builds the scheduling side of that design.

### Q3: What does a clean shutdown take, and which platform differences matter?

**One flag, three triggers.**

- **The triggers.** The `/shutdown` handler runs on a worker thread. A signal handler covers SIGINT (Ctrl+C) and SIGTERM (sent by `kill` and by service managers such as systemd). All three store `false` in one `std::atomic<bool>`.
- **What a signal handler may do.** Very little is safe in a signal handler ([Handle POSIX signals safely](../36_Cross_Platform_Development/Handle_POSIX_signals_safely_with_async-signal-safe_code.md)). Storing to a lock-free atomic is allowed, and the `static_assert` checks that the atomic is lock-free. Locking a mutex, allocating memory and calling `printf` are not allowed. On Windows, the C runtime runs the handler on a thread it creates for the console event.
- **A second Ctrl+C stops the server at once.** Before it returns, the handler resets its signal to the default action. Calling `std::signal` with the number of the signal being handled is one of the few library calls a handler may make. The second Ctrl+C was tested on both systems. On Windows, the server ended with exit code 0xC000013A (STATUS_CONTROL_C_EXIT). On Linux, SIGINT killed it.

**The shutdown sequence:**

1. The accept loop waits in `select` for at most 200 ms at a time, so it notices the flag within 200 ms. On Linux, a signal also interrupts `select`, so the loop notices it at once.
2. The listening socket is closed, so new clients are refused from then on.
3. Leaving the block destroys the pool, which joins the workers. Each worker finishes the connection it is serving. The next response on that connection says `Connection: close`, because `keep` also depends on `running`.
4. `main` prints the total and returns.

**How long it takes.** With no connections open, the server exited 0.20 s after the shutdown request on Windows and 0.22 s after it on Linux. That delay is the `select` timeout, and after a SIGINT on Linux the server exited at once. With an idle keep-alive connection left open, the server waited for that connection's receive timeout: 5.00 s on Windows and 5.14 s on Linux. When the client sent another request on that connection during the shutdown, the response said `Connection: close`. The server then exited as soon as the connection closed. A production server would also keep track of its open connections and close the idle ones when the shutdown starts, instead of waiting for their timeouts.

**Platform differences that the code handles:**

- **Setup and names.** Winsock must be started with `WSAStartup` and stopped with `WSACleanup`, which the RAII `NetworkInit` does. Its sockets are `SOCKET` handles closed with `closesocket`, not `int` descriptors closed with `close`. The receive timeout is a `DWORD` in milliseconds, not a `timeval`.
- **SIGPIPE (POSIX).** Sending on a connection that the peer has closed raises SIGPIPE, and its default action terminates the process. Any client that hangs up during a response could kill the server. `NetworkInit` ignores the signal, so the `send` fails with `EPIPE` instead. On Linux, passing the `MSG_NOSIGNAL` flag to `send` is an alternative.
- **EINTR (POSIX).** Suppose a signal handler runs on a thread that is blocked in `recv` on a socket with a receive timeout. According to Linux's signal(7) manual page, the `recv` then fails with `EINTR` and does not restart, even if the handler was installed with `SA_RESTART`. `receive` and `send_all` retry in that case.
- **`SO_REUSEADDR` means different things.**
  - **On Linux.** When the server closes connections, they stay in the TIME-WAIT state for a while. Without `SO_REUSEADDR`, an immediate restart failed with "cannot listen on port" while four of those connections remained. With the option set, the restart worked.
  - **On Windows.** The restart worked without the option. With the option set, a second copy of the server started listening on the same port while the first was still running. Windows' `SO_REUSEADDR` lets a socket bind to a port that another socket is using, and `SO_EXCLUSIVEADDRUSE` is the option that prevents this.
  - **So the code sets it on POSIX only.**

The listener binds to 127.0.0.1, so only programs on the same machine can connect. The unauthenticated `/shutdown` route exists only to make the demo easy to test. A server that other machines can reach must not let any client stop it.

Exercises:

- Limit the length of the queue, and answer 503 Service Unavailable when it is full.
- Close idle keep-alive connections when the shutdown starts, instead of waiting for their timeouts.
- Log each request with its status and how long it took.
- Replace the `shared_ptr` workaround with `std::move_only_function`.

---

## Notes

- Keep the protocol code (the parser and the router) free of sockets. The server loop only moves bytes between the network and those components.
- Use RAII for sockets and for Winsock setup, and keep the platform differences in one place.
- With blocking sockets, each connection occupies a thread, even while it is idle. Set receive timeouts. When connections are many and mostly idle, use an event-driven design (epoll, kqueue, IOCP, io_uring, or a library such as Asio).
- Declare a pool's threads after the members they use, so the threads are joined before those members are destroyed.
- To shut down cleanly:
  - Stop accepting new connections.
  - Let the accepted connections finish, with `Connection: close` on their last responses.
  - Then join the workers.
- A signal handler should only store to lock-free atomics.
- On POSIX, ignore SIGPIPE and retry calls that fail with EINTR. Set `SO_REUSEADDR` on POSIX but not on Windows, where it lets another socket take over the port.
