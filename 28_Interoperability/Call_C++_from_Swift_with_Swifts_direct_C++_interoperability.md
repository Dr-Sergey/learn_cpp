# Call C++ from Swift with Swift's direct C++ interoperability

**Category:** Interoperability  
**Standard:** C++17 or later on the C++ side; Swift 5.9+  
**Reference:** <https://www.swift.org/documentation/cxx-interop/>  

---

## Topic Overview

Most language bridges go through a C ABI: you write `extern "C"` wrapper functions, pass opaque handles, and convert strings and containers by hand. Swift 5.9 (2023) added *direct* C++ interoperability instead. The Swift compiler embeds Clang, reads your C++ headers, and imports C++ functions, classes, templates instantiations and standard library types as Swift declarations, with no wrapper layer.

The pieces:

| Piece | Purpose |
| --- | --- |
| A Clang **module map** (`module.modulemap`) | Names a set of C++ headers as a module Swift can `import` |
| `-cxx-interoperability-mode=default` (swiftc), or `.interoperabilityMode(.Cxx)` in `Package.swift` | Turns C++ interop on for a Swift target |
| Annotations from `<swift/bridging>` | Tell Swift how to treat C++ types it cannot classify automatically |

How C++ types appear in Swift:

| C++ | Imported as |
| --- | --- |
| Free functions, member functions, overloads | Swift functions and methods |
| Copyable class/struct types | Swift *value* types: copies call the C++ copy constructor, destruction calls the destructor |
| `std::string`, `std::vector<T>`, `std::map`, `std::optional`, `std::span` | Usable directly, with conversions such as `String(cxxString)` |
| Types annotated `SWIFT_SHARED_REFERENCE(retain, release)` | Swift *reference* types, with your retain/release functions doing the counting |
| `SWIFT_IMMORTAL_REFERENCE` types | Reference types that are never freed by Swift (singletons, arenas) |
| Move-only C++ types | Non-copyable Swift types (in recent Swift versions) |

The reverse direction also works. Swift can generate a C++ header (`-emit-clang-header-path`) that exposes Swift functions and types to C++.

---

## Self-Assessment

### Q1: Expose a small C++ library to Swift

The C++ side is ordinary code:

<!-- compile: fragment: header for Swift interop -->
```cpp
// geometry.h
#pragma once
#include <string>
#include <vector>

struct Point { double x = 0, y = 0; };

class Polygon {
public:
    void add(Point p) { points_.push_back(p); }
    double perimeter() const;
    std::string describe() const;
private:
    std::vector<Point> points_;
};
```

A module map makes it importable:

```text
// module.modulemap
module Geometry {
    header "geometry.h"
    requires cplusplus
    export *
}
```

And Swift uses the types directly:

```swift
// main.swift, built with: swiftc -cxx-interoperability-mode=default -I . main.swift geometry.o
import Geometry

var poly = Polygon()
poly.add(Point(x: 0, y: 0))
poly.add(Point(x: 3, y: 0))
poly.add(Point(x: 3, y: 4))
print(poly.perimeter())            // 12.0
print(String(poly.describe()))     // std::string converted to a Swift String
```

`Polygon` is imported as a Swift value type, so `var copy = poly` really copies the C++ object, including its `std::vector`.

### Q2: Which C++ types need annotations, and why?

Swift must decide whether each imported type has value semantics (copied on assignment) or reference semantics (shared). It infers value semantics for copyable types, which is wrong for types that represent *identity*, typically objects that are reference-counted or managed elsewhere:

<!-- compile: fragment: needs <swift/bridging> from the Swift toolchain -->
```cpp
#include <swift/bridging>

class Texture {
public:
    static Texture* load(const char* path);
    int width() const;
    // ...
} SWIFT_SHARED_REFERENCE(texture_retain, texture_release);

void texture_retain(Texture*);
void texture_release(Texture*);

// A view type that points into other memory: Swift must not assume it owns anything
class PixelView { /* pointer + size */ } SWIFT_SELF_CONTAINED;
```

With `SWIFT_SHARED_REFERENCE`, `let t = Texture.load("a.png")` gives a Swift class reference, and Swift calls `texture_retain`/`texture_release` as references are copied and dropped. Pointer-like types that do not own their data are dangerous to treat as values, which is why Swift is conservative with them. Some APIs returning such types are only usable once you annotate them.

### Q3: What are the current limitations?

C++ interoperability is usable in production (Apple uses it in its own frameworks), but some C++ features have no clean Swift equivalent:

- Templates are only usable when instantiated. Swift can use `std::vector<Point>`, but it cannot write new generic code over arbitrary C++ templates.
- Exceptions cannot cross into Swift. A C++ function called from Swift must not throw, so wrap throwing APIs in functions that return an error value.
- Virtual functions on value types and some move-only patterns have restrictions. Polymorphic class hierarchies are best exposed as reference types.
- The C++ standard library version and compiler flags must match what Swift's embedded Clang expects. On Linux, use the toolchain's Clang to build the C++ code.

For Apple platforms this is now the simplest way to share C++ code with Swift. On Android and Windows, the same interop works in recent Swift toolchains, though tooling is less mature.

---

## Notes

- Before Swift 5.9, the route was an Objective-C++ (`.mm`) wrapper exposing C++ to Swift through Objective-C classes. That still works and is common in older iOS and macOS projects.
- Swift Package Manager targets can contain C++ sources directly. Set `cxxSettings` for the C++ flags and `swiftSettings: [.interoperabilityMode(.Cxx)]` for the Swift targets that import them.
- Prefer passing large C++ objects by `const&` in the APIs Swift calls. Swift's value semantics otherwise copy them more often than C++ code would.
- Check the Swift version's interop status page before relying on a feature: the set of supported C++ constructs grows with each release.
