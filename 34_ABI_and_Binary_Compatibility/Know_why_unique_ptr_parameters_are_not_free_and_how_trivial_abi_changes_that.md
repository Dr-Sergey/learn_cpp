# Know why unique_ptr parameters are not free and how `trivial_abi` changes that

**Category:** ABI and Binary Compatibility  
**Standard:** Not version-specific (Itanium C++ ABI, MSVC x64 ABI)  
**Reference:** <https://clang.llvm.org/docs/AttributeReference.html#trivial-abi>  

---

## Topic Overview

`std::unique_ptr<T>` holds a single pointer, so it is tempting to assume that passing it by value costs the same as passing a raw `T*`. It does not, because of how the platform ABI passes class types to functions. The Itanium C++ ABI (Linux, macOS, most Unix systems) calls a class **non-trivial for the purposes of calls** if it has a non-trivial copy constructor, move constructor or destructor. Such an object is never passed in registers. Instead:

1. The caller creates the argument object in its own stack frame.
2. It passes the *address* of that object, like an invisible reference.
3. After the callee returns, the **caller** runs the destructor (and, with exceptions enabled, needs a landing pad to run it during unwinding).

`unique_ptr` has a non-trivial move constructor and destructor, so it gets this treatment. A trivially copyable struct of the same size, such as a raw pointer, `std::string_view` or `std::span`, is passed in registers.

| Parameter type | Itanium ABI (x86-64 Linux) | MSVC x64 ABI |
| --- | --- | --- |
| `T*`, `int`, 8-byte trivially copyable struct | Register | Register |
| 16-byte trivially copyable struct (`string_view`) | Two registers | Address of a caller-made copy |
| `std::unique_ptr<T>` and other non-trivial types | Address of a temporary; **caller** destroys | Address of a temporary; **callee** destroys |
| Non-trivial type marked `[[clang::trivial_abi]]` (Clang only) | Register; **callee** destroys | No change observed (clang 19) |

The cost is small per call: a store, a load and a destructor call at the call site, plus a lost tail-call opportunity. It matters in hot paths and in deep call chains that forward ownership through several layers, and it is why "zero-cost abstraction" is not quite true for smart-pointer parameters.

---

## Self-Assessment

### Q1: Compare a raw pointer parameter with a `unique_ptr` parameter

```cpp
#include <memory>
int read_raw(int* p) { return *p; }
int read_unique(std::unique_ptr<int> p) { return *p; }
```

GCC 11 with `-O2` on x86-64 Linux (`g++ -O2 -S`, demangled):

```text
read_raw(int*):
    movl    (%rdi), %eax        # the pointer arrives in %rdi
    ret
read_unique(std::unique_ptr<int, std::default_delete<int> >):
    movq    (%rdi), %rax        # %rdi is the ADDRESS of the unique_ptr...
    movl    (%rax), %eax        # ...so loading the pointer costs an extra load
    ret
```

The callee does not destroy `p`: under the Itanium ABI that is the caller's job, and it happens after `read_unique` returns. The difference in the callee is one load; the bigger costs are at the call site, shown in Q2.

### Q2: Show what `[[clang::trivial_abi]]` changes

Clang's `trivial_abi` attribute tells the compiler to pass a class in registers as if it were trivial, even though it has a non-trivial destructor or move constructor. The price is a different destruction rule: the **callee** destroys the parameter. To keep the example independent of standard library headers, here is a minimal owning pointer, once without and once with the attribute:

<!-- compile: fragment: clang-only attribute, compared with --target=x86_64-linux-gnu -->
```cpp
void release(int*);                       // stands in for delete

struct Owner {
    int* p;
    explicit Owner(int* q) : p(q) {}
    Owner(Owner&& o) : p(o.p) { o.p = nullptr; }
    ~Owner() { if (p) release(p); }
};

struct [[clang::trivial_abi]] FastOwner {
    int* p;
    explicit FastOwner(int* q) : p(q) {}
    FastOwner(FastOwner&& o) : p(o.p) { o.p = nullptr; }
    ~FastOwner() { if (p) release(p); }
};

int read_owner(Owner o);
int read_fast(FastOwner o);
int call_owner(int* q) { return read_owner(Owner(q)); }
int call_fast(int* q) { return read_fast(FastOwner(q)); }
```

The call sites, from `clang++ --target=x86_64-linux-gnu -O2 -fno-exceptions -S` (clang 19):

```text
_Z10call_ownerPi:                    # call_owner(int*)
    pushq   %rbx
    subq    $16, %rsp
    movq    %rdi, 8(%rsp)            # build the Owner in this frame
    leaq    8(%rsp), %rdi            # pass its address
    callq   _Z10read_owner5Owner@PLT
    movq    8(%rsp), %rdi            # after the call: destroy it here
    testq   %rdi, %rdi
    je      .LBB0_2
    movl    %eax, %ebx
    callq   _Z7releasePi@PLT
    movl    %ebx, %eax
    addq    $16, %rsp
    popq    %rbx
    retq
_Z9call_fastPi:                      # call_fast(int*)
    jmp     _Z9read_fast9FastOwner@PLT      # TAILCALL: the pointer stays in %rdi
```

With `trivial_abi` the whole caller becomes a tail call, and `read_fast` receives the pointer itself in `%rdi` and calls `release` before it returns. Without the attribute, the caller needs a stack slot and a destructor call after the call, which also prevents the tail call.

The callee-destroys rule is the attribute's semantic cost: the parameter is destroyed at the end of the callee instead of at the end of the caller's full-expression, so code that observed the old destruction order changes behaviour. That, and the ABI break itself, is why the standard library cannot simply add the attribute to `std::unique_ptr`. libc++ offers it as an opt-in ABI configuration (`_LIBCPP_ABI_ENABLE_UNIQUE_PTR_TRIVIAL_ABI`) for platforms that control their whole ABI, such as some operating-system vendors.

### Q3: What should an API designer take away from this?

- **Pass `unique_ptr` by value only when the function takes ownership.** That is its job, and the cost buys a clear, enforced transfer. For "use this object", pass `T&`, `const T&` or `T*`; the callee does not care how the caller owns it.
- **Pass small trivially copyable views by value.** `std::string_view` and `std::span` travel in two registers on the Itanium ABI. On the MSVC x64 ABI any struct larger than 8 bytes is passed as the address of a caller-made copy, which costs a copy but is still cheap. A 16-byte struct with `const char*` and size, compiled by clang, reads `size` directly from `%rsi` on Linux and from `8(%rcx)` on Windows.
- **Do not change parameter types of exported functions casually.** Switching a parameter between `T*` and `unique_ptr<T>`, or adding `trivial_abi` to a type, changes how it is passed. Callers compiled against the old declaration then pass arguments in the wrong place, which is an ABI break even when the source still compiles.
- **Measure before rewriting interfaces.** The overhead is a few instructions per call. It shows up in profiles only for functions called millions of times, typically small ones the compiler cannot inline across a library boundary.

---

## Notes

- The Itanium ABI rule covers copy constructors, move constructors and destructors; a type with all of them trivial (or deleted, as long as at least one copy or move constructor is usable) is passed like a C struct.
- Under the MSVC ABI the callee destroys by-value parameters of non-trivial types; with clang targeting `x86_64-pc-windows-msvc`, `read_owner` calls `release` itself, and adding `trivial_abi` produced identical code in this test.
- Returning a `unique_ptr` by value is cheap on both ABIs: the caller provides the storage (the return slot), and guaranteed copy elision means no move happens.
- Chandler Carruth's CppCon 2019 talk "There Are No Zero-cost Abstractions" walks through this exact `unique_ptr` example in more depth.
