# Understand the libstdc++ dual ABI and `_GLIBCXX_USE_CXX11_ABI`

**Category:** ABI and Binary Compatibility  
**Standard:** C++11 and later (libstdc++ since GCC 5)  
**Reference:** <https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_dual_abi.html>  

---

## Topic Overview

C++11 changed the rules for two standard types in ways that the old GCC implementations could not satisfy: `std::string` may no longer be copy-on-write (reference counted), and `std::list::size()` must be O(1). Fixing both changed the *layout* of the types, which breaks binary compatibility. GCC 5 therefore shipped libstdc++ with **two ABIs side by side**, selected per translation unit by a macro:

| | `_GLIBCXX_USE_CXX11_ABI=1` (default since GCC 5) | `_GLIBCXX_USE_CXX11_ABI=0` (old ABI) |
| --- | --- | --- |
| `std::string` | Short-string optimization, 32 bytes on x86-64 | Copy-on-write, one pointer (8 bytes) |
| `std::list<int>` | Stores its size, 24 bytes | No size member, 16 bytes |
| Mangled type names | `std::__cxx11::basic_string<...>` | `std::basic_string<...>` (`Ss`) |
| Also affected | `std::locale` facets, `std::ios_base::failure` and other types that contain strings | |

The new types live in an inline namespace, `std::__cxx11`, so a function taking `const std::string&` gets a different mangled name in each ABI. Mixing object files compiled with different settings therefore often fails at link time, which is the good outcome. The dangerous case is when it does *not* fail: a user-defined type that contains a `std::string` mangles the same in both ABIs, so code built with different settings links silently and then misreads the object.

The setting matters whenever you link against prebuilt C++ binaries: vendor SDKs, libraries built on old distributions (CentOS 7's devtoolset compilers defaulted to the old ABI), or plugins loaded into a host application. Everything that passes standard library types across a binary boundary must agree.

---

## Self-Assessment

### Q1: Show how the two ABIs mangle the same function

```cpp
// lib.cpp
#include <string>
std::string greet(const std::string& name) { return "hello, " + name; }
```

Compiled both ways with GCC 11 on Linux:

```bash
g++ -c lib.cpp -o lib_new.o                               # default: new ABI
g++ -c -D_GLIBCXX_USE_CXX11_ABI=0 lib.cpp -o lib_old.o    # old ABI
nm lib_new.o | grep greet
nm lib_old.o | grep greet
nm -C lib_new.o | grep greet
nm -C lib_old.o | grep greet
```

```text
0000000000000000 T _Z5greetRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE
0000000000000000 T _Z5greetRKSs
0000000000000000 T greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
0000000000000000 T greet(std::string const&)
```

An application compiled with the default ABI cannot link against `lib_old.o`:

```text
/usr/bin/ld: /tmp/ccZsSKiI.o: in function `main':
app.cpp:(.text+0x51): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

When you see `std::__cxx11` in an undefined-reference error, look for a library built with `_GLIBCXX_USE_CXX11_ABI=0`.

The return type is covered too. Return types are not normally part of a mangled name, so GCC adds an ABI tag to functions that *return* a new-ABI type: `std::string make_name(int)` becomes `make_name[abi:cxx11](int)` (`_Z9make_nameB5cxx11i`) in the new ABI and plain `_Z9make_namei` in the old one, so that mismatch fails at link time as well.

### Q2: Show a mismatch that links and then misbehaves

A struct that merely *contains* a `std::string` has the same mangled name in both ABIs, because the name of `Holder` does not mention the string:

<!-- compile: needs `holder_size` from a library built with the old ABI (see the commands below) -->
```cpp
// hold_app.cpp, compiled with the default (new) ABI
#include <cstdio>
#include <string>
struct Holder { std::string s; };
int holder_size(const Holder& h);           // defined in a library built with the old ABI
int main() {
    Holder h{"twelve chars"};
    std::printf("size seen by the library: %d (expected %zu)\n", holder_size(h), h.s.size());
}
```

```cpp
// ret.cpp, compiled with -D_GLIBCXX_USE_CXX11_ABI=0
#include <string>
struct Holder { std::string s; };
int holder_size(const Holder& h) { return (int)h.s.size(); }
```

```bash
g++ -c -D_GLIBCXX_USE_CXX11_ABI=0 ret.cpp -o r0.o
nm r0.o | grep holder_size        # _Z11holder_sizeRK6Holder - same name in both ABIs
g++ hold_app.cpp r0.o -o mixed && ./mixed
```

```text
size seen by the library: 0 (expected 12)
```

The program links without a warning and silently computes the wrong answer, because the library reads a 32-byte new-ABI string as an 8-byte copy-on-write string. With other data it can just as well crash. This is an ODR violation: the program contains two different definitions of `Holder`. No compiler flag detects it at link time; the defence is a build-wide rule that everything uses the same setting.

### Q3: How do you handle a prebuilt library that uses the old ABI?

1. **Find out which ABI it uses.** `nm -C libfoo.so | grep -c __cxx11` counts new-ABI symbols. A library that exports functions taking strings but has no `__cxx11` symbols was built with the old ABI.
2. **Best: get a rebuilt library.** Every supported GCC since 5 defaults to the new ABI, and many distributions rebuilt everything for it in 2015-2016.
3. **Otherwise, build your whole program with the old ABI.** Add `-D_GLIBCXX_USE_CXX11_ABI=0` to *every* translation unit (in CMake: `add_compile_definitions(_GLIBCXX_USE_CXX11_ABI=0)`), including all other C++ dependencies you build from source. libstdc++ itself contains both ABIs, so this works with any GCC version from 5 on.
4. **Or isolate it behind a C interface.** Wrap the library in a thin shim compiled with the old ABI that exposes only `extern "C"` functions with plain types (`const char*`, sizes, opaque handles). The rest of your code then uses the default ABI and never sees the old types.

The macro only affects libstdc++. libc++ has a single ABI for these types (it never used copy-on-write strings), and the MSVC STL changes its ABI only between major toolset generations.

---

## Notes

- The size differences in the table were measured with GCC 11 on x86-64 Linux: `sizeof(std::string)` is 32 with the new ABI and 8 with the old one, and `sizeof(std::list<int>)` is 24 and 16.
- Setting the macro differently in different translation units of one program is allowed, but only safe if no standard library type affected by it crosses between them, which is very hard to guarantee. Treat it as a whole-program setting.
- `-Wabi-tag` makes GCC warn when a type uses a tagged type without being tagged itself, which is exactly the `Holder` situation in Q2: `warning: 'Holder' does not have the "cxx11" ABI tag that 'std::string' ... (used in the type of 'Holder::s') has [-Wabi-tag]`. It is noisy for ordinary code, but useful on the headers of a library you distribute in binary form.
- Red Hat's Developer Toolset compilers, used for RHEL/CentOS 7 and the CentOS-based `manylinux` images up to `manylinux2014`, always build with the old ABI, because they must stay compatible with the system's old libstdc++. Binaries from those environments, including many Python wheels with C++ extensions, therefore use the old ABI.
