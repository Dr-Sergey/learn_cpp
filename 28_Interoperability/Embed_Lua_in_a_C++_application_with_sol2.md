# Embed Lua in a C++ application with sol2

**Category:** Interoperability  
**Standard:** C++17 (sol2 v3)  
**Reference:** <https://sol2.readthedocs.io/>  

---

## Topic Overview

Embedding a scripting language lets users and designers change behaviour without recompiling: game logic, configuration with real expressions, plugins, test scenarios. Lua is a popular choice for embedding because the interpreter is small (a few hundred KB), fast to start, written in portable C, and designed from the start to be driven from a host program.

Lua's C API works through a virtual stack: push arguments, call, read results, pop. It is precise but verbose and error-prone. **sol2** is a header-only C++17 binding library that turns that stack manipulation into ordinary C++:

| Task | sol2 |
| --- | --- |
| Create an interpreter | `sol::state lua; lua.open_libraries(sol::lib::base, sol::lib::math);` |
| Run code | `lua.script("x = 1 + 2")`, `lua.script_file("init.lua")` |
| Read and write globals | `int x = lua["x"]; lua["speed"] = 2.5;` |
| Expose a C++ function | `lua.set_function("clamp", &clamp);` (or a lambda) |
| Expose a C++ class | `lua.new_usertype<Vec2>("Vec2", ...)` |
| Call a Lua function | `sol::function f = lua["on_update"]; f(dt);` |
| Catch script errors | `sol::protected_function` and `sol::protected_function_result` |

sol2 works with Lua 5.1 to 5.4 and LuaJIT.

---

## Self-Assessment

### Q1: Expose a C++ class to scripts and call script functions from C++

<!-- compile: needs third-party library header `sol/sol.hpp` (and Lua) -->
```cpp
#define SOL_ALL_SAFETIES_ON 1
#include <sol/sol.hpp>
#include <cmath>
#include <iostream>

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    float length() const { return std::sqrt(x * x + y * y); }
};

int main() {
    sol::state lua;
    lua.open_libraries(sol::lib::base, sol::lib::math);

    lua.new_usertype<Vec2>("Vec2",
        sol::constructors<Vec2(), Vec2(float, float)>(),
        "x", &Vec2::x,
        "y", &Vec2::y,
        "length", &Vec2::length,
        sol::meta_function::addition, [](const Vec2& a, const Vec2& b) { return Vec2{a.x + b.x, a.y + b.y}; });

    lua.script(R"(
        function step(pos, vel, dt)
            return pos + Vec2.new(vel.x * dt, vel.y * dt)
        end
    )");

    sol::function step = lua["step"];
    Vec2 pos = step(Vec2{0, 0}, Vec2{3, 4}, 2.0f);
    std::cout << pos.x << ", " << pos.y << " length " << pos.length() << '\n';
}
// Output:
// 6, 8 length 10
```

`SOL_ALL_SAFETIES_ON` adds type checks on every conversion, so a script that passes a string where a `Vec2` is expected raises a Lua error instead of corrupting memory. Keep it on unless profiling shows the checks matter.

### Q2: Run untrusted or buggy scripts without crashing the host

`lua.script` throws a `sol::error` when the script fails. For scripts you do not control, use protected calls, which return a result object you can inspect, and limit what the script can reach:

<!-- compile: needs third-party library header `sol/sol.hpp` (and Lua) -->
```cpp
#include <sol/sol.hpp>
#include <iostream>

int main() {
    sol::state lua;
    lua.open_libraries(sol::lib::base);          // no io, os, package, debug: no file access

    auto result = lua.safe_script("return 10 / undefined_variable",
                                  sol::script_pass_on_error);
    if (!result.valid()) {
        sol::error err = result;
        std::cout << "script failed: " << err.what() << '\n';
    }

    lua.script("function risky(n) if n > 3 then error('too big') end return n * 2 end");
    sol::protected_function risky = lua["risky"];
    for (int n : {2, 5}) {
        sol::protected_function_result r = risky(n);
        if (r.valid()) std::cout << "risky(" << n << ") = " << int(r) << '\n';
        else           std::cout << "risky(" << n << ") failed: " << sol::error(r).what() << '\n';
    }
}
// Output (message details vary by Lua version):
// script failed: [string "..."]:1: attempt to perform arithmetic on a nil value (global 'undefined_variable')
// risky(2) = 4
// risky(5) failed: [string "..."]:1: too big
```

Opening only the libraries a script needs is the main sandboxing tool. To limit run time as well, install a hook with `lua_sethook` that aborts after a number of instructions, and limit memory with a custom allocator passed to `sol::state`.

### Q3: What should cross the C++/Lua boundary, and what should not?

The boundary has a cost. Every call converts arguments and checks types. Good designs keep it coarse:

- Expose high-level operations (`spawn_enemy(kind, x, y)`), not per-pixel or per-vertex work. Hot loops belong in C++.
- Pass simple values and a few usertypes. Converting large tables to `std::vector` on every call copies everything.
- Do not let Lua keep raw pointers to C++ objects whose lifetime C++ controls. Expose objects through `std::shared_ptr` (sol2 supports it as a usertype holder) or handles that C++ validates on each call.
- One `sol::state` per thread. A Lua state is not thread-safe, so for parallel scripting, create several states.

For interactive tooling, LuaJIT's FFI is an alternative that lets scripts call C functions directly, which is fast but bypasses sol2's safety checks.

---

## Notes

- `sol::state` closes the Lua state in its destructor. Destroy all `sol::function`, `sol::table` and similar references first, since they point into the state.
- Lua numbers are `double` (5.3+ also has 64-bit integers). Be explicit when passing values that must stay integers.
- Alternatives: LuaBridge3 (smaller), the plain Lua C API (no dependency), and other embeddable languages such as Python (heavier), JavaScript via QuickJS, Wren, or AngelScript.
- Ship scripts as text for moddability, or precompile them to bytecode with `luac` to hide source and speed up loading.
