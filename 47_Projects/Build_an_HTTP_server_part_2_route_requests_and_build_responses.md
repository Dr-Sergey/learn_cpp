# Build an HTTP server, part 2: route requests and build responses

**Category:** Projects  
**Standard:** C++20  
**Reference:** <https://www.rfc-editor.org/rfc/rfc9110>  

---

## Topic Overview

Part 1 turned bytes into `Request` objects. This part decides what to do with them and what to send back, still without any sockets, which keeps all of it testable with plain function calls:

- **A router** maps a method and a path pattern such as `GET /notes/{id}` to a handler, and extracts path parameters. It returns 404 when no route matches the path, and 405 with an `Allow` header when the path exists but not for that method.
- **Handlers** are `std::function`s taking the request and its parameters and returning a `Response`. An exception escaping a handler becomes a 500 response instead of taking the server down.
- **Responses** are framed correctly: a status line, headers, a `Content-Length`, and a `Connection` header that follows the keep-alive rules, which differ between HTTP/1.0 and HTTP/1.1.

---

## Self-Assessment

### Q1: Implement the router, handlers and response serialization

The demo builds a tiny in-memory notes API and sends it a series of requests:

```cpp
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

bool iequals(std::string_view a, std::string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
    });
}

struct Request {                                     // as produced by part 1's parser
    std::string method, target, version;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    std::optional<std::string_view> header(std::string_view name) const {
        for (const auto& [k, v] : headers)
            if (iequals(k, name)) return v;
        return std::nullopt;
    }
};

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

int main() {
    std::map<int, std::string> notes;                                    // the application's data
    int next_id = 1;
    Router router;
    router.add("GET", "/notes", [&](const Request&, const Params&) {
        std::string list;
        for (const auto& [id, text] : notes) list += std::to_string(id) + ": " + text + "\n";
        return Response{200, {{"Content-Type", "text/plain"}}, list};
    });
    router.add("POST", "/notes", [&](const Request& req, const Params&) {
        int id = next_id++;
        notes[id] = req.body;
        return Response{201, {{"Location", "/notes/" + std::to_string(id)}}, ""};
    });
    router.add("GET", "/notes/{id}", [&](const Request&, const Params& p) {
        auto it = notes.find(std::stoi(p.at("id")));                    // stoi throws on a non-number
        if (it == notes.end()) return Response{404, {}, "no such note\n"};
        return Response{200, {{"Content-Type", "text/plain"}}, it->second + "\n"};
    });
    router.add("DELETE", "/notes/{id}", [&](const Request&, const Params& p) {
        return Response{notes.erase(std::stoi(p.at("id"))) ? 204 : 404, {}, ""};
    });
    router.add("GET", "/echo/{text}", [](const Request&, const Params& p) {
        return Response{200, {{"Content-Type", "text/plain"}}, p.at("text") + "\n"};
    });

    const Request requests[] = {
        {"POST", "/notes", "HTTP/1.1", {}, "buy milk"},
        {"POST", "/notes", "HTTP/1.1", {}, "call Ada"},
        {"GET", "/notes", "HTTP/1.1", {}, ""},
        {"DELETE", "/notes/1", "HTTP/1.1", {}, ""},
        {"GET", "/notes/1", "HTTP/1.1", {}, ""},
        {"PUT", "/notes/2", "HTTP/1.1", {}, "x"},
        {"GET", "/notes/abc", "HTTP/1.1", {}, ""},
        {"GET", "/echo/hello%20world?lang=en", "HTTP/1.0", {}, ""},
        {"GET", "/nothing/here", "HTTP/1.1", {{"Connection", "close"}}, ""},
    };
    for (const Request& req : requests) {
        Response res = router.dispatch(req);
        std::string wire = serialize(res, keep_alive(req));
        std::string first_line = wire.substr(0, wire.find("\r\n"));
        std::printf("%-6s %-28s -> %s", req.method.c_str(), req.target.c_str(), first_line.c_str());
        for (const auto& [k, v] : res.headers) std::printf(" | %s: %s", k.c_str(), v.c_str());
        std::printf(" | %s\n", keep_alive(req) ? "keep-alive" : "close");
        if (!res.body.empty()) std::printf("       %s", res.body.c_str());
    }
}
// Output:
// POST   /notes                       -> HTTP/1.1 201 Created | Location: /notes/1 | keep-alive
// POST   /notes                       -> HTTP/1.1 201 Created | Location: /notes/2 | keep-alive
// GET    /notes                       -> HTTP/1.1 200 OK | Content-Type: text/plain | keep-alive
//        1: buy milk
// 2: call Ada
// DELETE /notes/1                     -> HTTP/1.1 204 No Content | keep-alive
// GET    /notes/1                     -> HTTP/1.1 404 Not Found | keep-alive
//        no such note
// PUT    /notes/2                     -> HTTP/1.1 405 Method Not Allowed | Allow: GET, DELETE | keep-alive
//        method not allowed
// GET    /notes/abc                   -> HTTP/1.1 500 Internal Server Error | keep-alive
//        internal server error
// GET    /echo/hello%20world?lang=en  -> HTTP/1.1 200 OK | Content-Type: text/plain | close
//        hello world
// GET    /nothing/here                -> HTTP/1.1 404 Not Found | close
//        no such resource
```

g++ and Clang produce the same output, and the g++ build runs clean under AddressSanitizer and UndefinedBehaviorSanitizer.

### Q2: What makes the routing rules correct?

- **Split, then decode.** The path is split on `/` first, and each segment is percent-decoded afterwards. So `%2F` inside a segment becomes a literal `/` in that segment's *value* and never a separator. Decoding first would let a client change how the path is split, a classic source of access-control bypasses. A malformed escape such as `%zz` is a 400.
- **404 versus 405.** If some route matches the path but none matches the method, the resource exists, so the answer is 405 Method Not Allowed, with an `Allow` header listing the valid methods (`GET, DELETE` for `/notes/2`). Clients and tools rely on the distinction.
- **The query string is not part of route matching.** `?lang=en` is split off before matching, and handlers that need it parse it themselves.
- **A failing handler produces a 500, not a crash.** `std::stoi("abc")` throws, and the router turns that into "500 Internal Server Error" with a generic body. An earlier version of this demo put `e.what()` into the response body, and the output differed by platform: the MSVC library's message was "invalid stoi argument" and libstdc++'s was "stoi". Exception messages are implementation details, and sending them to clients leaks internals. Log them on the server, and send a generic message.

### Q3: How are responses framed, and when does a connection stay open?

On a persistent connection, the client must know exactly where one response ends and the next begins:

- **Every response carries a `Content-Length`** that matches the body, except 204 No Content and 304 Not Modified, which have no body. The alternative, chunked encoding, is the other option for streaming.
- **Keep-alive defaults differ by version.** An HTTP/1.1 connection stays open unless either side sends `Connection: close`. An HTTP/1.0 connection closes after each response unless the client asked for `Connection: keep-alive`. That is why the HTTP/1.0 `/echo` request and the request carrying `Connection: close` both get `Connection: close`.
- **Status codes carry meaning**: 201 with a `Location` header for a created resource, 204 for a successful deletion with nothing to return, 4xx for client errors and 5xx for server errors.

Missing pieces to add as exercises: a `Date` header (RFC 9110 requires origin servers with a clock to send one in 2xx, 3xx and 4xx responses), `HEAD` support (the same headers as `GET` but no body), and parsing the query string into a parameter map.

---

## Notes

- Keep routing and response building free of sockets, so they can be tested with plain function calls.
- Split the path on `/` before percent-decoding segments, and reject malformed escapes with 400.
- Return 405 with an `Allow` header when the path exists but the method doesn't, and 404 only when no route matches the path.
- Turn handler exceptions into 500 responses with a generic body. Exception text is implementation-specific and leaks internals.
- Always frame bodies with `Content-Length` (or chunked encoding), and apply the HTTP/1.0 and HTTP/1.1 keep-alive defaults.
