# Call native C++ from C# with P/Invoke and C++/CLI

**Category:** Interoperability  
**Standard:** Not version-specific (.NET 7+ for `LibraryImport`)  
**Reference:** <https://learn.microsoft.com/dotnet/standard/native-interop/>  

---

## Topic Overview

.NET code reaches native C++ in two main ways:

| Approach | How | Platforms | Best for |
| --- | --- | --- | --- |
| **P/Invoke** | C# declares `extern` methods; the runtime loads a native library and marshals arguments | Windows, Linux, macOS | Calling a C-style API exported from a `.dll`/`.so`/`.dylib` |
| **C++/CLI** | A C++ dialect (`/clr`) that can use .NET types and native C++ in the same file | Windows only | Wrapping a large C++ API in a .NET class library |
| COM interop | The C++ side implements COM interfaces | Windows | Existing COM components |
| Source generators (e.g. CppSharp, ClangSharp) | Generate P/Invoke declarations from headers | All | Large C APIs |

P/Invoke works through a C ABI, so the C++ side exports `extern "C"` functions using only C-compatible types: integers, floating point, pointers, plain structs, and function pointers for callbacks. C++ classes, exceptions, `std::string` and templates never cross the boundary directly.

```cpp
// native/api.h: the boundary, in C terms
#ifdef _WIN32
#  define API extern "C" __declspec(dllexport)
#else
#  define API extern "C" __attribute__((visibility("default")))
#endif

API int    nm_add(int a, int b);
API double nm_mean(const double* values, int count);
API int    nm_greeting(const char* name, char* out, int out_size);  // UTF-8 in/out
```

---

## Self-Assessment

### Q1: Call the native functions from C# with `LibraryImport`

Since .NET 7, `[LibraryImport]` generates the marshalling code at compile time (the older `[DllImport]` does it at run time). The declarations must be `static partial`:

```csharp
using System.Runtime.InteropServices;

static partial class Native
{
    [LibraryImport("native")]                       // native.dll / libnative.so / libnative.dylib
    public static partial int nm_add(int a, int b);

    [LibraryImport("native")]
    public static partial double nm_mean(double[] values, int count);

    [LibraryImport("native", StringMarshalling = StringMarshalling.Utf8)]
    public static partial int nm_greeting(string name, byte[] output, int outputSize);
}

class Program
{
    static void Main()
    {
        System.Console.WriteLine(Native.nm_add(2, 3));                        // 5
        System.Console.WriteLine(Native.nm_mean(new[] { 1.0, 2.0, 6.0 }, 3)); // 3
        var buffer = new byte[64];
        int n = Native.nm_greeting("Ada", buffer, buffer.Length);
        System.Console.WriteLine(System.Text.Encoding.UTF8.GetString(buffer, 0, n));
    }
}
```

Arrays of blittable types like `double[]` are pinned and passed as pointers without copying. Strings are the classic trap: .NET strings are UTF-16, so say which encoding the native side expects. `StringMarshalling.Utf8` matches `const char*` APIs that use UTF-8.

### Q2: Pass a callback from C# into C++

Native code can call back into managed code through a function pointer. C# 9's unmanaged function pointers, combined with `[UnmanagedCallersOnly]`, avoid delegate allocations and keep the calling convention explicit:

<!-- compile: fragment: native side of a callback API -->
```cpp
// native side
using progress_fn = void (*)(int percent, void* user);
API void nm_process(progress_fn on_progress, void* user) {
    for (int p = 0; p <= 100; p += 25) on_progress(p, user);
}
```

```csharp
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

static unsafe partial class Native
{
    [LibraryImport("native")]
    public static partial void nm_process(delegate* unmanaged[Cdecl]<int, nint, void> cb, nint user);

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    static void OnProgress(int percent, nint user) => System.Console.WriteLine($"{percent}%");

    public static void Run() => nm_process(&OnProgress, 0);
}
```

Exceptions must not escape either direction. A C++ exception unwinding into .NET, or a .NET exception thrown inside `OnProgress`, terminates the process or corrupts state. Catch everything at the boundary and translate it into error codes.

### Q3: When is C++/CLI the better choice?

When the C++ API is large and object-oriented, and only Windows matters. C++/CLI can wrap native classes in managed `ref class`es, and convert types with `msclr::interop::marshal_as`, without flattening everything into C functions:

<!-- compile: fragment: C++/CLI (compile with /clr) -->
```cpp
// Wrapper.cpp, compiled with /clr into a .NET assembly
#include <msclr/marshal_cppstd.h>
#include "image_lib.h"          // native C++ class ImageProcessor

public ref class ManagedProcessor {
public:
    ManagedProcessor() : impl_(new ImageProcessor()) {}
    ~ManagedProcessor() { this->!ManagedProcessor(); }   // Dispose()
    !ManagedProcessor() { delete impl_; impl_ = nullptr; }  // finalizer

    System::String^ Describe(System::String^ path) {
        std::string native_path = msclr::interop::marshal_as<std::string>(path);
        return gcnew System::String(impl_->describe(native_path).c_str());
    }
private:
    ImageProcessor* impl_;      // a managed class can hold a native pointer
};
```

C# code then uses `ManagedProcessor` like any .NET class, including `using` for deterministic cleanup. The costs are real: C++/CLI is Windows-only, needs the MSVC toolchain, lags behind the newest C++ standards, and every wrapper method is hand-written. For cross-platform .NET, prefer a C API plus P/Invoke.

---

## Notes

- Mark native structs passed by value with `[StructLayout(LayoutKind.Sequential)]` in C#, and keep their C++ counterparts standard-layout with fixed-width members.
- Library loading: `NativeLibrary.SetDllImportResolver` lets you choose the native library path at run time, which helps when shipping per-platform binaries.
- Ownership must be explicit at the boundary. If native code allocates memory returned to C#, export a matching `nm_free` function rather than letting C# free it.
- Calls through P/Invoke cost tens of nanoseconds each. Batch work into fewer, larger calls for hot paths.
