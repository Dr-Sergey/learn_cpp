# Choose between static and shared libraries and understand link order

**Category:** Compilation Model and Linking  
**Standard:** Not version-specific  
**Reference:** <https://sourceware.org/binutils/docs/ld/Options.html>  

---

## Topic Overview

A library is either copied into your program at link time or loaded when the program runs:

| | Static library | Shared library |
| --- | --- | --- |
| File | `libfoo.a` (Unix), `foo.lib` (Windows) | `libfoo.so`, `libfoo.dylib`, `foo.dll` (+ `foo.lib` import library) |
| What it is | An archive of object files | A complete linked image |
| Linked | Needed objects are copied into the executable | Symbols are resolved by the dynamic loader at startup or on first use |
| Deployment | One self-contained binary | The library must be found at run time (`RPATH`, `PATH`, `LD_LIBRARY_PATH`) |
| Updates | Relink every program to pick up a fix | Replace the library; every program gets the fix |
| Size | Each program carries its own copy | One copy on disk and in memory, shared by processes |
| Optimization | LTO across the library boundary is possible | Calls go through indirection; no inlining across the boundary |
| ABI concerns | None between program and library | The library's ABI must stay compatible across versions |

Static linking suits applications you ship as a unit, command-line tools and containers. Shared libraries suit plugin systems, system-wide components and anything updated independently of its users.

### How the GNU linker reads static libraries

GNU `ld` and gold process the command line once, left to right. For a static archive, they extract only the object files that define a symbol that is *currently* undefined, and they do not go back. So a library must come *after* the objects that use it:

```bash
g++ main.o -lgeometry -o app     # OK: main.o needs Geometry, then the archive provides it
g++ -lgeometry main.o -o app     # error: nothing was undefined yet when -lgeometry was read
```

If two archives depend on each other, list one twice or wrap both in a group, which makes the linker rescan until nothing new resolves:

```bash
g++ main.o -Wl,--start-group -lparser -llexer -Wl,--end-group -o app
```

LLVM's lld and MSVC's `link.exe` do not have this restriction. They remember the symbols of every archive they have seen, so order rarely matters there. Code that links with lld can still fail with GNU ld.

---

## Self-Assessment

### Q1: Why does a self-registering plugin disappear when linked from a static library?

A common pattern registers implementations through the constructor of a global object:

<!-- compile: fragment: illustrates static-library linking -->
```cpp
// png_codec.cpp, built into libcodecs.a
namespace {
    struct Register {
        Register() { codec_registry().add("png", make_png_codec); }
    } registrar;   // runs at startup... if this object file is linked at all
}
```

Nothing in `main.o` refers to any symbol in `png_codec.o`, so the linker never extracts it from the archive, and the registration never happens. The program links and runs, but the "png" codec is missing. Fixes:

- Link the whole archive: `-Wl,--whole-archive -lcodecs -Wl,--no-whole-archive` (GNU), `-Wl,-force_load,libcodecs.a` (Apple), `/WHOLEARCHIVE:codecs.lib` (MSVC). In CMake 3.24+: `target_link_libraries(app PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,codecs>")`.
- Use an object library in CMake (`add_library(codecs OBJECT ...)`), so the objects are linked directly instead of through an archive.
- Make the registration explicit: call `register_png_codec()` from `main`.

### Q2: What is `--as-needed`, and how can it break a link that used to work?

With `--as-needed`, which Ubuntu and several other distributions enable by default, the linker records a shared library as a dependency (`DT_NEEDED`) only if something *before it* on the command line uses one of its symbols. So the same ordering rule as for archives now applies to shared libraries:

```bash
g++ -lcurl main.o -o app     # with --as-needed: libcurl is dropped, then main.o's
                             # curl_easy_init is undefined
g++ main.o -lcurl -o app     # correct order
```

You can see which libraries a binary actually depends on with `readelf -d app | grep NEEDED` or `ldd app`. CMake avoids the problem because it orders libraries from the dependency graph you declare with `target_link_libraries`. That is one more reason to describe dependencies on targets rather than hand-writing link flags.

### Q3: How does a program find its shared libraries at run time?

The dynamic loader searches a sequence of places. On Linux, roughly:

1. `DT_RPATH` in the executable (legacy; ignored if `DT_RUNPATH` is present)
2. `LD_LIBRARY_PATH`
3. `DT_RUNPATH` in the executable or the library that needs the dependency
4. The system cache (`/etc/ld.so.cache`, built by `ldconfig`) and default directories (`/lib`, `/usr/lib`)

For relocatable installs, embed a path relative to the executable with `$ORIGIN`:

```bash
g++ main.o -L./lib -lgeometry -Wl,-rpath,'$ORIGIN/../lib' -o bin/app
readelf -d bin/app | grep -E 'RUNPATH|RPATH'
```

Windows searches the executable's directory, then system directories, then `PATH`. macOS uses install names (`@rpath`, `@loader_path`) recorded in each library. In all cases, a "works on my machine" failure usually means the library was found through a developer-only path, such as `LD_LIBRARY_PATH` or the build directory.

---

## Notes

- `-static` links everything statically, including the C library. With glibc this has caveats (DNS lookup and locale loading still want shared libraries). Musl-based toolchains are the usual choice for fully static Linux binaries.
- Mixing: you can link some libraries statically and others dynamically. `-Wl,-Bstatic -lfoo -Wl,-Bdynamic` switches mode for the libraries in between.
- A static library carries no dependency information. Users must also link everything *it* depends on, which is why CMake's `INTERFACE` and `PUBLIC` link dependencies matter for static targets.
- Shared libraries should hide internal symbols (`-fvisibility=hidden` plus explicit exports). That shrinks load time and the exported ABI you must keep stable.
