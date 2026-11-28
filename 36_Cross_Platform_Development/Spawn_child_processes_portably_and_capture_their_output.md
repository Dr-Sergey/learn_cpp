# Spawn child processes portably and capture their output

**Category:** Cross Platform Development  
**Standard:** Not version-specific (POSIX `posix_spawn`, Win32 `CreateProcessW`)  
**Reference:** <https://man7.org/linux/man-pages/man3/posix_spawn.3.html>  

---

## Topic Overview

Starting another program is one of the least portable things a C++ program does. The standard library only offers `std::system(const char*)`, which runs a command through the shell and returns its exit status, and nothing to capture output, pass arguments safely, or wait asynchronously. The underlying APIs differ completely between platforms:

| Need | POSIX | Windows |
| --- | --- | --- |
| Start a program | `posix_spawn`, or `fork` + `execve` | `CreateProcessW` |
| Arguments | An array of strings (`argv`); no quoting | One command-line string; the child re-parses it |
| Capture output | `pipe` + `posix_spawn_file_actions_adddup2` | `CreatePipe` + `STARTUPINFO` handles |
| Wait for exit | `waitpid` | `WaitForSingleObject` + `GetExitCodeProcess` |
| Quick and simple | `popen` | `_popen` |

Libraries hide the differences: **Boost.Process** (v2 since Boost 1.80), **reproc**, **subprocess.h**, Qt's `QProcess`, and Poco's `Process`. Use one of them for anything beyond a trivial command.

Two rules apply everywhere:

1. **Never build a shell command from untrusted input.** `std::system(("convert " + filename).c_str())` lets a file named `"x; rm -rf ~"` run arbitrary commands. Pass the program and arguments separately so no shell is involved.
2. **Drain pipes while the child runs.** A pipe buffer holds only a few KB to 64 KB. A child writing more output than that blocks until you read, and if you wait for it to exit before reading, both processes wait forever.

---

## Self-Assessment

### Q1: Capture a simple command's output with `popen`

For a fixed command with no untrusted parts, `popen` (`_popen` on Windows) is the shortest portable way to read a child's output:

```cpp
#include <cstdio>
#include <string>

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

std::string run_and_capture(const char* command, int& exit_code) {
    std::string output;
    FILE* pipe = popen(command, "r");
    if (!pipe) { exit_code = -1; return output; }
    char buf[256];
    while (std::fgets(buf, sizeof buf, pipe)) output += buf;   // read while it runs
    exit_code = pclose(pipe);                                  // waits for the child
    return output;
}

int main() {
    int code = 0;
    std::string out = run_and_capture("echo hello from a child process", code);
    std::printf("[%s] exit=%d\n", out.substr(0, out.find_first_of("\r\n")).c_str(), code);
}
// Output:
// [hello from a child process] exit=0
```

`popen` still goes through the shell (`/bin/sh -c`, or `cmd.exe /c` on Windows), so it has the same injection risk as `std::system`, and the exit status format differs: POSIX returns a `waitpid` status that needs `WEXITSTATUS`, Windows the exit code itself. It is fine for tools and tests, not for code that handles user input.

### Q2: Start a program safely with `posix_spawn` and read its output

`posix_spawn` takes the program and an argument vector, with no shell. File actions connect the child's stdout to a pipe:

<!-- compile: needs POSIX (spawn.h, sys/wait.h) -->
```cpp
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdio>
#include <string>
#include <vector>

extern char** environ;

int run(const std::vector<std::string>& args, std::string& out) {
    int fds[2];
    if (pipe(fds) != 0) return -1;

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);   // child stdout -> pipe
    posix_spawn_file_actions_addclose(&actions, fds[0]);

    std::vector<char*> argv;
    for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);

    pid_t pid;
    int rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);                                   // parent keeps only the read end
    if (rc != 0) { close(fds[0]); return -1; }

    char buf[4096];
    for (ssize_t n; (n = read(fds[0], buf, sizeof buf)) > 0;) out.append(buf, n);
    close(fds[0]);

    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int main() {
    std::string out;
    int code = run({"ls", "-l", "a file name with spaces; rm -rf ~"}, out);   // safe: no shell
    std::printf("exit %d, %zu bytes of output\n", code, out.size());
}
// Output (Linux; the first line is ls writing to stderr, which was not redirected):
// ls: cannot access 'a file name with spaces; rm -rf ~': No such file or directory
// exit 2, 0 bytes of output
```

The suspicious-looking argument is passed to `ls` as one literal file name. Nothing interprets it. Prefer `posix_spawn` over `fork` + `exec` in multi-threaded programs: after `fork`, only async-signal-safe functions may be called in the child until `exec`, and it is easy to break that rule by accident (for example by allocating memory).

### Q3: Why is passing arguments safely harder on Windows?

Windows processes receive one command-line *string*, and each program parses it itself. Most use the Microsoft C runtime's rules, where quotes and backslashes interact in surprising ways (a `\"` sequence, or backslashes before a closing quote). To pass an argument vector safely to `CreateProcessW`, each argument must be quoted with exactly those rules, and a program using different parsing rules may still split it differently. `cmd.exe` adds a second layer with its own metacharacters (`&`, `|`, `^`, `%`), so never route untrusted arguments through `cmd /c`.

This is the strongest reason to use a library such as Boost.Process or reproc, which implement the quoting correctly. Also remember to pass `CREATE_NO_WINDOW` for console children of a GUI application, to mark only the intended handles as inheritable, and to close your copy of the pipe's write end so `ReadFile` reports end-of-file when the child exits.

---

## Notes

- Boost.Process v2: `boost::process::v2::process proc(ctx, exe, {"arg1", "arg2"}, process_stdio{{}, pipe, {}});` combines spawning with Asio for asynchronous I/O.
- To read both stdout and stderr without deadlocks, read them concurrently: in two threads, with `poll`, or by merging stderr into stdout when separation is not needed.
- Child processes inherit open file descriptors on POSIX unless they are marked close-on-exec (`O_CLOEXEC`, `pipe2(fds, O_CLOEXEC)`). Leaked descriptors keep pipes and sockets open unexpectedly.
- Exit codes are only 8 bits on POSIX. Use them for success or failure categories, and use output or files for anything richer.
