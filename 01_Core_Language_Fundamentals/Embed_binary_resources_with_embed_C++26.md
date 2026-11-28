# Embed binary resources with #embed (C++26)

**Category:** Core Language Fundamentals  
**Standard:** C++26 (P1967; also in C23)  
**Reference:** <https://en.cppreference.com/w/cpp/preprocessor/embed>  

---

## Topic Overview

Programs often need data baked into the executable: shaders, fonts, icons, certificates, test fixtures, default configuration. Before C++26 the options were all awkward:

- run `xxd -i file > file.h` as a build step to generate a huge array initializer;
- use linker tricks (`ld -r -b binary`, `.incbin` in inline assembly) with platform-specific symbol names;
- use Windows resource files (`.rc`), which only work on Windows;
- read the file at run time, which means deploying it and handling "file not found".

C++26 adds a preprocessor directive that does it directly:

```cpp
constexpr unsigned char icon_png[] = {
#embed "assets/icon.png"
};
```

`#embed` expands to a comma-separated list of integer literals, one per byte, so it fits anywhere a list of initializers does. Compilers implement it without actually generating text for every byte, so embedding a multi-megabyte file is fast, unlike a generated header, which can take seconds to parse.

The directive takes optional parameters:

| Parameter | Effect |
| --- | --- |
| `limit(n)` | Embed at most `n` bytes |
| `prefix(tokens)` | Tokens placed before the list, if the resource is not empty |
| `suffix(tokens)` | Tokens placed after the list, if the resource is not empty |
| `if_empty(tokens)` | Replacement if the resource is empty (or `limit(0)`) |

And `__has_embed("file")` lets `#if` test whether a resource exists and is non-empty, so code can fall back gracefully. Files are searched like `#include` (quotes search relative to the current file first), and build systems add directories with `--embed-dir` (GCC/Clang).

---

## Self-Assessment

### Q1: Embed a file, with a size limit and a fallback

This example embeds the first 16 bytes of its *own source file*, so it builds anywhere without a separate data file, and uses `__has_embed` to fall back when an optional resource is missing:

```cpp
#include <cstddef>
#include <cstdio>

constexpr unsigned char head[] = {
#embed __FILE__ limit(16)
};
static_assert(sizeof head == 16);

constexpr unsigned char optional_logo[] = {
#if __has_embed("logo.bin")
#embed "logo.bin"
#else
    0          // placeholder when the asset is not present
#endif
};

int main() {
    std::printf("first byte: '%c', %zu bytes embedded\n", head[0], sizeof head);
    std::printf("logo present: %s\n", sizeof optional_logo > 1 ? "yes" : "no");
}
// Output:
// first byte: '#', 16 bytes embedded
// logo present: no
```

Clang 19 and later accept `#embed` (in older language modes as an extension, with a warning), and GCC supports it from version 15. MSVC does not support it yet.

### Q2: Embed a text file as a null-terminated string

`#embed` produces bytes, not a string literal. To use a text file as a C string, add the terminating zero with `suffix`, and use `if_empty` so an empty file still produces a valid array:

<!-- compile: needs C++26 #embed and the data file shaders/blur.frag -->
```cpp
#include <cstdio>

constexpr char blur_shader[] = {
#embed "shaders/blur.frag" suffix(, 0) if_empty(0)
};

int main() {
    std::printf("%s\n", blur_shader);    // the shader source, printed as text
}
```

`suffix(, 0)` appends `, 0` after the last byte, and `if_empty(0)` makes the whole initializer just `0` for an empty file. The element type is `char`: each embedded value fits in `unsigned char`, and initializing a `char` array from these constants is fine on all mainstream platforms.

### Q3: How does `#embed` compare with the older approaches?

| Approach | Portable | Build cost for large files | `constexpr` access | Extra tools |
| --- | --- | --- | --- | --- |
| `#embed` (C++26) | Yes, standard | Low | Yes | None |
| `xxd -i` generated header | Yes | High: the compiler parses text for every byte | Yes | Code generator in the build |
| Linker `-b binary` / `.incbin` | Per platform | Low | No (just symbols) | Platform-specific setup |
| Windows `.rc` resources | Windows only | Low | No | Resource compiler |
| Load at run time | Yes | None | No | Deployment of the file |

Because the bytes are part of a constant expression, `#embed` also enables things none of the others can: computing a checksum of the asset at compile time with `static_assert`, parsing an embedded configuration in a `consteval` function, or rejecting a malformed asset during the build.

Build systems must know about embedded files. A change to `icon.png` must trigger recompilation, which works when the compiler reports the file as a dependency (GCC and Clang list embedded files in their `-MD` dependency output).

---

## Notes

- `#embed` is a preprocessor feature, so the file path must be known when the file is compiled. It cannot depend on run-time values or template parameters.
- C++26 also adds `std::define_static_array` with reflection, which pairs well with `#embed` for turning embedded data into `std::span`s.
- Large embedded arrays increase binary size and link time. Compress big assets and decompress at startup if size matters.
- `__has_embed` evaluates to `__STDC_EMBED_FOUND__` (1) or `__STDC_EMBED_EMPTY__` (2) when the resource exists, and `__STDC_EMBED_NOT_FOUND__` (0) when it does not.
