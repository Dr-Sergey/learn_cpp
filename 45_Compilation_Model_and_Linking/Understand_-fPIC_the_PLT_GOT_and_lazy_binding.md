# Understand -fPIC, the PLT/GOT, and lazy binding

**Category:** Compilation Model and Linking  
**Standard:** Not version-specific (ELF platforms; Windows equivalents noted)  
**Reference:** <https://www.akkadia.org/drepper/dsohowto.pdf>  

---

## Topic Overview

A shared library can be loaded at a different address in every process, and with ASLR, at a different address on every run. Its code must therefore work without knowing absolute addresses. That is *position-independent code* (PIC), produced by `-fPIC`. Position-independent executables (`-fPIE`, the default on modern Linux distributions) apply the same idea to the main program so it can be randomized too.

PIC reaches anything outside the current library through two tables that the dynamic loader fills in:

| Table | Holds | Used for |
| --- | --- | --- |
| GOT (Global Offset Table) | Addresses of global variables and functions, filled in at load time | `mov rax, [rip + x@GOTPCREL]`, then load or store through `rax` |
| PLT (Procedure Linkage Table) | Small stubs that jump through GOT entries | `call foo@PLT` for functions that may live in another library |

The code itself only uses addresses relative to the instruction pointer, so it can stay read-only and be shared between processes. Only the data tables differ per process.

```text
Call to an external function from PIC (x86-64):

  your code:   call  foo@PLT
  PLT stub:    jmp   [rip + foo@GOT]     ; indirect jump through the GOT
  GOT entry:   address of foo            ; written by the dynamic loader
```

### Lazy binding

With lazy binding, each GOT entry for a function initially points back into a resolver. The first call to `foo` runs the resolver, which looks up the real address, patches the GOT and jumps there. Later calls go straight through. This makes startup faster for programs that call only a few of their library functions.

Most hardened builds turn it off. `-Wl,-z,now` resolves every symbol at startup, and full RELRO (`-Wl,-z,relro,-z,now`) then makes the GOT read-only. An attacker can no longer overwrite a GOT entry to redirect a call, and a missing symbol fails at startup instead of in the middle of a run.

---

## Self-Assessment

### Q1: Why do functions in a shared library call even their *own* exported functions through the PLT?

Because of *symbol interposition*. ELF lets the executable or an earlier-loaded library (for example, one injected with `LD_PRELOAD`) provide a definition that replaces the library's own. To honour that, a call from `libfoo.so` to its own exported function `helper()` must go through the PLT, in case `helper` was interposed. That also means the compiler cannot inline it or assume anything about it.

Three ways to get direct calls back:

```bash
# Hide everything not explicitly exported: hidden symbols cannot be interposed
g++ -fPIC -fvisibility=hidden -shared ...    # plus __attribute__((visibility("default"))) on the API

# Tell the compiler not to honour interposition for symbols defined in this library
g++ -fPIC -fno-semantic-interposition ...

# Bind references to the library's own symbols at link time
g++ -shared -Wl,-Bsymbolic-functions ...
```

Hidden visibility is the best of these, because it also shrinks the dynamic symbol table and the library's ABI surface.

### Q2: Show the difference in generated code

Compile the same function with and without `-fPIC` and compare the assembly:

<!-- compile: fragment: compare generated assembly -->
```cpp
extern int counter;          // defined in some other module
int bump() { return ++counter; }
```

```text
g++ -O2 -S (non-PIC, may be linked into the executable):
    mov  eax, DWORD PTR counter[rip]        ; direct RIP-relative access
    add  eax, 1
    mov  DWORD PTR counter[rip], eax

g++ -O2 -fPIC -S (shared library):
    mov  rdx, QWORD PTR counter@GOTPCREL[rip]   ; load the address from the GOT
    mov  eax, DWORD PTR [rdx]
    add  eax, 1
    mov  DWORD PTR [rdx], eax
```

The PIC version needs one extra load to fetch the variable's address. On x86-64 that costs little, since RIP-relative addressing makes PIC nearly free. On 32-bit x86, which has no RIP-relative addressing, PIC cost a whole register and was noticeably slower. That history is the origin of the advice "don't use `-fPIC` unless you must".

### Q3: What is the Windows equivalent?

Windows DLLs work differently but solve the same problem:

- DLL code is not position-independent in the ELF sense. If a DLL cannot load at its preferred base address, the loader *relocates* it by patching absolute addresses, which makes those pages private to the process.
- Calls into another DLL go through the **Import Address Table** (IAT), the equivalent of the GOT. Each imported function has a pointer named `__imp_foo`.
- Declaring a function `__declspec(dllimport)` lets the compiler call it directly through the IAT (`call [__imp_foo]`). Without it, the linker generates a small jump stub, the equivalent of a PLT entry.
- There is no symbol interposition: a DLL's internal calls always bind to its own functions, and only symbols explicitly exported with `__declspec(dllexport)` or a `.def` file are visible at all.

That last point is why porting a library from Linux to Windows usually surfaces missing exports, and why `-fvisibility=hidden` on Linux makes the two platforms behave alike.

---

## Notes

- Static libraries that will be linked into shared libraries must be compiled with `-fPIC` too. Otherwise the link fails with "relocation R_X86_64_32 ... can not be used when making a shared object; recompile with -fPIC". CMake's `POSITION_INDEPENDENT_CODE ON` sets it.
- `-fno-plt` makes calls to external functions use the GOT directly (`call [rip + foo@GOTPCREL]`), skipping the PLT stub. It pairs naturally with `-z now`.
- `checksec` or `readelf -d` / `readelf -l` show whether a binary is PIE and uses full RELRO and BIND_NOW.
- `LD_BIND_NOW=1` forces immediate binding at run time without relinking. It is useful to find missing symbols during testing.
