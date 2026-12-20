# Control object lifetime in pybind11 with return value policies, keep_alive and holders

**Category:** Interoperability  
**Standard:** C++14  
**Reference:** <https://pybind11.readthedocs.io/en/stable/advanced/functions.html#return-value-policies>  

---

## Topic Overview

A C++ object that crosses into Python is governed by two ownership systems: Python's reference counting and garbage collector, and whatever ownership C++ had in mind (a member, a `unique_ptr`, a registry, a stack frame). pybind11 cannot read your mind. When a bound function returns a pointer or a reference, or when C++ keeps a pointer to an object that Python created, the binding has to say who owns what. If it says nothing, pybind11 applies defaults. These defaults are reasonable for values but often wrong for references and raw pointers. The result is a dangling reference or a double free: the most common way a pybind11 module crashes the interpreter.

You have three tools:

| Tool | What it decides | Typical use |
| --- | --- | --- |
| **Return value policy** | What Python does with a returned pointer or reference: copy it, move it, take ownership, or just view it | Methods returning `T&`, `T*` or `const T&` |
| **`py::keep_alive<Nurse, Patient>`** | Python keeps the *patient* object alive for as long as the *nurse* object is alive | C++ stores a raw pointer to an argument |
| **Holder type** | The smart pointer that owns the C++ object inside each Python wrapper | Shared ownership between C++ and Python, or moving ownership into C++ |

The return value policies (from `pybind11/detail/common.h`):

| Policy | Python's wrapper... | Danger |
| --- | --- | --- |
| `automatic` (default) | `take_ownership` for pointers, `move` for rvalues, `copy` for lvalue references | Pointers to objects C++ still owns get deleted twice |
| `take_ownership` | Owns the object and `delete`s it when the wrapper dies | Double free if C++ also deletes it |
| `copy` | Owns a fresh copy | Changes don't reach the original |
| `move` | Owns an object move-constructed from the result | None (lifetimes are decoupled) |
| `reference` | Views the object, never deletes it | Dangling if C++ destroys it first |
| `reference_internal` | Views the object and keeps the method's `self` alive | None for members of `self` |

Every example below was built with pybind11 3.0.4 against CPython 3.11 and run. The C++ classes print from their constructors and destructors with `py::print`, so each output shows exactly when an object dies.

---

## Self-Assessment

### Q1: A method returns `Engine&` to a member. What do the default policy, `reference` and `reference_internal` each do?

**Answer:**

Bind the same accessor three times, once per policy:

```cpp
#include <pybind11/pybind11.h>

namespace py = pybind11;

struct Engine {
    int rpm = 0;
    Engine() { py::print("  Engine()"); }
    Engine(const Engine& other) : rpm(other.rpm) { py::print("  Engine(const Engine&)"); }
    ~Engine() { py::print("  ~Engine()"); }
};

struct Car {
    Engine engine;
    Car() { py::print("  Car()"); }
    ~Car() { py::print("  ~Car()"); }
    Engine& get_engine() { return engine; }
};

PYBIND11_MODULE(lifetime, m) {
    py::class_<Engine>(m, "Engine")
        .def_readwrite("rpm", &Engine::rpm);

    py::class_<Car>(m, "Car")
        .def(py::init<>())
        // Default policy for an lvalue reference: copy.
        .def("engine_copy", &Car::get_engine)
        // Non-owning view; nothing ties it to the Car.
        .def("engine_ref", &Car::get_engine, py::return_value_policy::reference)
        // Non-owning view that keeps the Car alive.
        .def("engine_internal", &Car::get_engine,
             py::return_value_policy::reference_internal);
}
```

Then exercise each one from Python:

```python
import lifetime as lt

print("1. default policy (copy)")
car = lt.Car()
e = car.engine_copy()
e.rpm = 3000
print("  car's rpm:", car.engine_internal().rpm)
del e

print("2. reference")
e = car.engine_ref()
e.rpm = 3000
print("  car's rpm:", car.engine_internal().rpm)
del car
print("  car deleted; e still exists")
del e

print("3. reference_internal")
car = lt.Car()
e = car.engine_internal()
del car
print("  car deleted; e still exists")
print("  e.rpm =", e.rpm)
del e
print("  e deleted")
```

```text
1. default policy (copy)
  Engine()
  Car()
  Engine(const Engine&)
  car's rpm: 0
  ~Engine()
2. reference
  car's rpm: 3000
  ~Car()
  ~Engine()
  car deleted; e still exists
3. reference_internal
  Engine()
  Car()
  car deleted; e still exists
  e.rpm = 0
  ~Car()
  ~Engine()
  e deleted
```

Read it case by case:

1. **Default policy.** For an lvalue reference, `automatic` means `copy`. Python got its own `Engine` (note the copy constructor), so `e.rpm = 3000` changed the copy and the car still reports 0. This is safe, but it silently breaks code that expects to modify the member in place. It is also expensive for large objects.
2. **`reference`.** Python changes the real member (the car now reports 3000). But nothing ties `e` to the car: `del car` destroyed the car and its engine while `e` still points at it. Reading `e.rpm` after that line would be a use-after-free. The script deliberately stops before doing so.
3. **`reference_internal`.** `e` is still a view of the real member, but it holds a reference to the car. `del car` removes only the name: the car survives until `e` goes away, and only then do `~Car()` and `~Engine()` run.

Use `reference_internal` for any method that returns a reference or pointer into `self`. `def_readwrite` and `def_readonly` already use it for their getters: had `Car::engine` been bound with `.def_readwrite("engine", &Car::engine)`, then `car.engine.rpm = 3000` would change the real member, safely. Use plain `reference` only for objects whose lifetime is guaranteed some other way, such as a global singleton. `reference_internal` is shorthand for `reference` plus `py::keep_alive<0, 1>()`, which is the next question.

### Q2: C++ stores a raw pointer to an object passed in from Python. How does `py::keep_alive` prevent the dangling pointer?

**Answer:**

A scene keeps non-owning pointers to its nodes. In C++ the caller would be responsible for keeping the nodes alive. In Python nobody is, unless the binding says so:

```cpp
#include <pybind11/pybind11.h>
#include <string>
#include <vector>

namespace py = pybind11;

struct Node {
    std::string name;
    explicit Node(std::string n) : name(std::move(n)) { py::print("  Node(" + name + ")"); }
    ~Node() { py::print("  ~Node(" + name + ")"); }
};

// The scene stores raw pointers: it uses the nodes but does not own them.
struct Scene {
    std::vector<Node*> nodes;
    void add(Node* n) { nodes.push_back(n); }
    std::size_t size() const { return nodes.size(); }
};

PYBIND11_MODULE(keepalive, m) {
    py::class_<Node>(m, "Node").def(py::init<std::string>());

    py::class_<Scene>(m, "Scene")
        .def(py::init<>())
        .def("add", &Scene::add)              // BUG: nothing keeps the node alive
        .def("__len__", &Scene::size);
}
```

```python
import keepalive as ka

s = ka.Scene()
s.add(ka.Node("a"))
print("  after add, scene has", len(s), "node(s)")
del s
print("  scene deleted")
```

```text
  Node(a)
  ~Node(a)
  after add, scene has 1 node(s)
  scene deleted
```

The temporary `Node("a")` had no Python name, so its reference count dropped to zero as soon as `add` returned. Python destroyed it, and the scene now holds a pointer to freed memory. Any later traversal of `nodes` is undefined behavior.

The fix is one call policy:

```cpp
.def("add", &Scene::add, py::keep_alive<1, 2>())
```

```text
  Node(a)
  after add, scene has 1 node(s)
  ~Node(a)
  scene deleted
```

`keep_alive<Nurse, Patient>` numbers the call's arguments from 1. For a method, argument 1 is `self` and argument 2 is the first real parameter. Index 0 is the return value. `keep_alive<1, 2>` means "while the scene (1) is alive, keep the node (2) alive". The node now dies only when the scene does.

Know the limits:

- `keep_alive` is one-way and only grows. Removing a node from the C++ vector does not release Python's reference: the node lives until the scene dies. A scene that adds and removes many nodes over its life accumulates them.
- It works on constructors too: `.def(py::init<Node*>(), py::keep_alive<1, 2>())`.
- The nurse must be either a pybind11-registered type, in which case pybind11 records the patient in that instance's internal list, or an object that supports weak references, in which case pybind11 attaches a weak-reference callback.

When you control the C++ API, a better fix is to make the ownership explicit in the types: store `std::shared_ptr<Node>` and use a holder that supports it (Q3). Then neither side can destroy a node the other still uses.

### Q3: A registry owns its objects and returns raw pointers. Why does the default binding crash, and how do holders fix it?

**Answer:**

This is the classic pybind11 double free. The registry owns each `Widget` through a `unique_ptr` and hands out a raw pointer:

```cpp
#include <pybind11/pybind11.h>
#include <map>
#include <memory>
#include <string>

namespace py = pybind11;

struct Widget {
    std::string name;
    explicit Widget(std::string n) : name(std::move(n)) { py::print("  Widget(" + name + ")"); }
    ~Widget() { py::print("  ~Widget(" + name + ")"); }
};

// The registry owns its widgets and hands out raw pointers.
struct Registry {
    std::map<std::string, std::unique_ptr<Widget>> items;
    Widget* create(const std::string& name) {
        auto& slot = items[name];
        slot = std::make_unique<Widget>(name);
        return slot.get();
    }
};

PYBIND11_MODULE(holders, m) {
    py::class_<Widget>(m, "Widget").def_readonly("name", &Widget::name);

    py::class_<Registry>(m, "Registry")
        .def(py::init<>())
        // BUG: the default policy for a returned pointer is take_ownership.
        .def("create", &Registry::create);
}
```

```python
import holders

reg = holders.Registry()
w = reg.create("a")
print("  got", w.name)
del w
print("  Python dropped its reference; the registry still holds 'a'")
del reg
print("  registry deleted")
```

Run in a terminal with `python -X faulthandler holders_test.py` on Windows:

```text
  Widget(a)
  got a
  ~Widget(a)
  Python dropped its reference; the registry still holds 'a'
  ~Widget()
Windows fatal exception: code 0xc0000374

Current thread 0x000020a8 (most recent call first):
  File "...\holders_test.py", line 8 in <module>
```

For a returned pointer, `automatic` means `take_ownership`. Python's wrapper took ownership of an object the registry still owned. `del w` ran `~Widget(a)`. When the registry died, its `unique_ptr` destroyed the same object again: `~Widget()` prints an empty name because the string was already destroyed. Windows then stopped the process with exception `0xc0000374`, heap corruption. On Linux the same bug typically ends in `free(): double free detected` or a segfault.

There are two correct fixes, depending on who should own the widget.

**C++ keeps sole ownership.** Return a view: `.def("create", &Registry::create, py::return_value_policy::reference_internal)`. Python then never deletes the widget, and the registry stays alive while any widget wrapper exists. The remaining risk is C++ itself deleting a widget, for example in a `remove` method, while Python still holds it. If the registry can do that, you need the second fix.

**Ownership is shared.** Make the C++ API say so with `std::shared_ptr`, and give the Python wrapper a holder that understands it. pybind11 3.0 added `py::smart_holder` (spelled `py::classh<T>` for short). It accepts `unique_ptr` and `shared_ptr` in both directions, and it supports moving ownership from Python into C++:

```cpp
#include <pybind11/pybind11.h>
#include <map>
#include <memory>
#include <string>

namespace py = pybind11;

struct Widget {
    std::string name;
    explicit Widget(std::string n) : name(std::move(n)) { py::print("  Widget(" + name + ")"); }
    ~Widget() { py::print("  ~Widget(" + name + ")"); }
};

// Shared ownership: the registry and Python each hold a std::shared_ptr.
struct Registry {
    std::map<std::string, std::shared_ptr<Widget>> items;
    std::shared_ptr<Widget> create(const std::string& name) {
        auto w = std::make_shared<Widget>(name);
        items[name] = w;
        return w;
    }
    void remove(const std::string& name) { items.erase(name); }
};

// Python hands a Widget to C++ for good: unique_ptr by value.
std::unique_ptr<Widget> g_sink;
void take(std::unique_ptr<Widget> w) { g_sink = std::move(w); }

PYBIND11_MODULE(holders2, m) {
    py::classh<Widget>(m, "Widget")          // py::class_<Widget, py::smart_holder>
        .def(py::init<std::string>())
        .def_readonly("name", &Widget::name);

    py::class_<Registry>(m, "Registry")
        .def(py::init<>())
        .def("create", &Registry::create)
        .def("remove", &Registry::remove);

    m.def("take", &take);
    m.def("drop_sink", [] { g_sink.reset(); });
}
```

```python
import holders2 as h

reg = h.Registry()
w = reg.create("a")
reg.remove("a")
print("  registry dropped 'a'; Python still has", w.name)
del w
print("  Python dropped 'a'")

v = h.Widget("b")
h.take(v)
print("  ownership moved to C++")
try:
    print(v.name)
except ValueError as e:
    print("  ValueError:", e)
h.drop_sink()
```

```text
  Widget(a)
  registry dropped 'a'; Python still has a
  ~Widget(a)
  Python dropped 'a'
  Widget(b)
  ownership moved to C++
  ValueError: Missing value for wrapped C++ type `Widget`: Python instance was disowned.
  ~Widget(b)
```

The widget now dies when its *last* owner lets go, whichever side that is. Passing a `unique_ptr` by value moves the object into C++ and leaves the Python wrapper empty, and pybind11 reports a clear error instead of touching freed memory.

The holder must match what the C++ API uses. With the classic default holder, `py::class_<Widget>`, which is a `std::unique_ptr<Widget>`, this same module compiles. But it behaves very differently:

```text
  Widget(a)
  ~Widget(a)
  registry dropped 'a'; Python still has 
  Python dropped 'a'
  Widget(b)
Traceback (most recent call last):
  File "...\holders3_test.py", line 11, in <module>
    h.take(v)
RuntimeError: Passing `std::unique_ptr<T>` from Python to C++ requires `py::class_<T, py::smart_holder>` (with T = Widget)
```

Passing a `unique_ptr` is rejected cleanly. But the `shared_ptr` returned by `create` was not shared with Python: `reg.remove("a")` destroyed the widget while `w` still referred to it. In this run `w.name` read freed memory and came back empty. Nothing warned about it. If any function returns or accepts `std::shared_ptr<T>`, bind `T` with `py::classh<T>` (pybind11 3) or `py::class_<T, std::shared_ptr<T>>`, consistently across every module that exposes `T`.

---

## Notes

- The default policy depends on the return type: pointers get `take_ownership`, lvalue references get `copy`, and by-value or rvalue results get `move`. Returning by value is always safe. Returning `T*` to anything C++ still owns needs an explicit policy.
- `reference_internal` = `reference` + `keep_alive<0, 1>`. Use it for accessors that return parts of `self`. `def_readwrite` and `def_readonly` getters already use it.
- `keep_alive<Nurse, Patient>` counts `self` as argument 1 and the return value as 0. It keeps the patient alive until the nurse dies, even if C++ stops using the patient earlier.
- `py::classh<T>` (pybind11 3.0+) is the most flexible holder: it accepts `unique_ptr` and `shared_ptr` both ways and can move ownership from Python into C++. For Python subclasses of a C++ class (trampolines) passed to C++ and kept there, also derive the trampoline from `py::trampoline_self_life_support`, so the Python part of the object stays alive.
- A holder mismatch (returning `std::shared_ptr<T>` while `T` uses the default `unique_ptr` holder) compiled and silently dangled in pybind11 3.0.4. Choose the holder per class and use it everywhere `T` is bound.
- Objects that are not heap-allocated, such as statics, members and stack objects, must never be returned with `take_ownership`. Python would call `delete` on memory that `new` never returned.
- Run new bindings under `python -X faulthandler` and with the instrumented builds described in [Debug crashes and memory errors in C++ extensions loaded by Python](Debug_crashes_and_memory_errors_in_C++_extensions_loaded_by_Python.md). Lifetime bugs often look fine until the garbage collector runs at the wrong moment.
