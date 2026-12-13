# Use a units library (mp-units) for compile-time dimensional analysis

**Category:** Numerics and Floating Point  
**Standard:** C++20  
**Reference:** <https://mpusz.github.io/mp-units/>  

---

## Topic Overview

A `double` called `distance` says nothing about whether it holds metres, kilometres or miles. Unit mistakes compile silently and fail in production. The best-known example is NASA's Mars Climate Orbiter, lost in 1999: one piece of ground software reported thruster impulse in pound-force seconds, while the navigation software read it as newton-seconds, a factor of about 4.45.

Dimensional analysis in the type system turns such mistakes into compile errors. A *quantity* type carries its *dimension* (length, time, length per time, ...) and its *unit* (metre, kilometre, ...) in its type, so that:

- adding a length to a time does not compile,
- multiplying and dividing quantities produces the right derived dimension automatically (length / time is a speed),
- converting between units of the same dimension is explicit, or exact and automatic,
- all of it is resolved at compile time, so a quantity is just a number at run time.

| Library | Standard | Notes |
| --- | --- | --- |
| **mp-units** | C++20 | concepts and class-type template parameters; the basis of the standardization proposal P3045 |
| Au (Aurora) | C++14 | single-header option, focused on safe conversions and readable errors |
| Boost.Units | C++03/11 | the original, heavyweight, mature |
| nholthaus/units | C++14 | header-only, simple |

C++26 has no units library. P3045 ("Quantities and units library") is under review for a later standard.

---

## Self-Assessment

### Q1: Build a minimal dimension-checked quantity type to see how it works

The core idea fits in a few templates. The dimension is a set of exponents in the type (here length, mass and time), and the operators combine the exponents:

```cpp
#include <cstdio>

// A quantity carries its dimension in its type: the exponents of length, mass and time.
template <int L, int M, int T>
struct Quantity {
    double value;                                   // always in SI base units
    constexpr explicit Quantity(double v) : value(v) {}
};

template <int L, int M, int T>
constexpr Quantity<L, M, T> operator+(Quantity<L, M, T> a, Quantity<L, M, T> b) {
    return Quantity<L, M, T>(a.value + b.value);
}

template <int L1, int M1, int T1, int L2, int M2, int T2>
constexpr Quantity<L1 + L2, M1 + M2, T1 + T2> operator*(Quantity<L1, M1, T1> a, Quantity<L2, M2, T2> b) {
    return Quantity<L1 + L2, M1 + M2, T1 + T2>(a.value * b.value);
}

template <int L1, int M1, int T1, int L2, int M2, int T2>
constexpr Quantity<L1 - L2, M1 - M2, T1 - T2> operator/(Quantity<L1, M1, T1> a, Quantity<L2, M2, T2> b) {
    return Quantity<L1 - L2, M1 - M2, T1 - T2>(a.value / b.value);
}

using Length       = Quantity<1, 0, 0>;
using Mass         = Quantity<0, 1, 0>;
using Time         = Quantity<0, 0, 1>;
using Speed        = Quantity<1, 0, -1>;
using Acceleration = Quantity<1, 0, -2>;
using Force        = Quantity<1, 1, -2>;
using Impulse      = Quantity<1, 1, -1>;

constexpr Length  operator""_m(long double v)  { return Length(static_cast<double>(v)); }
constexpr Length  operator""_km(long double v) { return Length(static_cast<double>(v) * 1000.0); }
constexpr Time    operator""_s(long double v)  { return Time(static_cast<double>(v)); }
constexpr Time    operator""_h(long double v)  { return Time(static_cast<double>(v) * 3600.0); }
constexpr Mass    operator""_kg(long double v) { return Mass(static_cast<double>(v)); }
constexpr Impulse operator""_lbf_s(long double v) { return Impulse(static_cast<double>(v) * 4.4482216152605); }

int main() {
    Speed v = 120.0_km / 1.5_h;
    std::printf("average speed: %.2f m/s\n", v.value);

    Acceleration g = 9.81_m / (1.0_s * 1.0_s);
    Force weight = 80.0_kg * g;
    std::printf("weight: %.1f N\n", weight.value);

    Impulse thrust = 100.0_lbf_s;                   // converted to newton-seconds once, at the boundary
    std::printf("impulse: %.1f N*s\n", thrust.value);
}
// Output:
// average speed: 22.22 m/s
// weight: 784.8 N
// impulse: 444.8 N*s
```

Adding a length to a time now fails to compile. With `Length nonsense = 3.0_m + 2.0_s;` Clang 19 reports:

```text
units.cpp:52:29: error: invalid operands to binary expression ('Length' (aka 'Quantity<1, 0, 0>') and 'Time' (aka 'Quantity<0, 0, 1>'))
   52 |     Length nonsense = 3.0_m + 2.0_s;
      |                       ~~~~~ ^ ~~~~~
units.cpp:11:29: note: candidate template ignored: deduced conflicting values for parameter 'L' (1 vs. 0)
```

At run time a `Quantity` is one `double`, and the operators inline to plain arithmetic. The weaknesses of this minimal version show why real libraries are bigger: every value is converted to SI base units on entry, so `0.1_km` and `100.0_m` are equal only up to rounding. There is no way to keep a value in kilometres, or to use an integer representation. Only three base dimensions exist. Two different *kinds* with the same dimension cannot be told apart, such as frequency (1/s) and radioactive activity (1/s), or torque and energy (both N·m). mp-units models all of these.

### Q2: Why do some quantities need points as well as differences?

Some scales have an arbitrary origin. 20 °C plus 20 °C is not 40 °C of anything meaningful, and "twice as warm as 20 °C" is not 40 °C. Temperature readings are *points*, and the gap between two readings is a *difference*. The same distinction separates `std::chrono::time_point` (a moment) from `std::chrono::duration` (a length of time). Encoding it in types rules out the meaningless operations:

```cpp
#include <cstdio>

struct Kelvins { double value; };                   // a temperature difference
struct Temperature { double kelvin; };              // a point on the temperature scale

constexpr Temperature celsius(double c) { return {c + 273.15}; }
constexpr double to_celsius(Temperature t) { return t.kelvin - 273.15; }

constexpr Kelvins operator-(Temperature a, Temperature b) { return {a.kelvin - b.kelvin}; }
constexpr Temperature operator+(Temperature t, Kelvins d) { return {t.kelvin + d.value}; }
constexpr Kelvins operator*(double k, Kelvins d) { return {k * d.value}; }
// deliberately no Temperature + Temperature and no double * Temperature

int main() {
    Temperature morning = celsius(12.0);
    Temperature noon = celsius(20.0);
    Kelvins rise = noon - morning;
    std::printf("rise: %.1f K\n", rise.value);
    std::printf("after twice that rise again: %.1f degC\n", to_celsius(noon + 2.0 * rise));
    std::printf("twice the absolute temperature of 20 degC: %.2f degC\n", to_celsius(Temperature{2 * noon.kelvin}));
}
// Output:
// rise: 8.0 K
// after twice that rise again: 36.0 degC
// twice the absolute temperature of 20 degC: 313.15 degC
```

The last line shows why "twice as warm" needs an absolute scale. Doubling 293.15 K gives 586.3 K, which is 313.15 °C, not 40 °C. mp-units calls points `quantity_point` and gives each one an origin (absolute zero, the ice point, an arbitrary reference). Subtracting points yields a quantity, and adding two points does not compile.

### Q3: What does the same code look like with mp-units?

<!-- compile: needs third-party library header `mp-units/systems/si.h` -->
```cpp
#include <mp-units/ostream.h>
#include <mp-units/systems/si.h>

#include <iostream>

using namespace mp_units;
using namespace mp_units::si::unit_symbols;

int main() {
    quantity distance = 120. * km;               // quantity<si::kilo<si::metre>, double>
    quantity duration = 1.5 * h;
    quantity speed = distance / duration;        // unit km/h, derived automatically
    std::cout << speed << '\n';
    std::cout << speed.in(m / s) << '\n';        // explicit conversion to another unit

    // quantity nonsense = distance + duration;  // does not compile: different dimensions
}
```

Compared with the minimal version, mp-units:

- **keeps the unit in the type** (`km`, `h`, `km/h`) and converts only when asked (`in(...)`), or implicitly when the conversion is exact and lossless. Precision is not lost by funneling everything through base units.
- **supports any representation type**, including `int`, fixed-point, or your own, and rejects truncating conversions unless they are explicit.
- **distinguishes quantity kinds** that share a dimension, such as `isq::height` and `isq::width`, or energy and torque.
- **formats** with `std::format` and iostreams, including unit symbols.
- **produces errors** that name dimensions and units rather than template exponents, thanks to concepts.

The cost is compile time and a C++20 compiler. Unit-safe types pay off most at module boundaries (sensor input, network protocols, physics engines, finance with currencies), which is also where unit bugs enter a program.

---

## Notes

- Put units in types, and convert at the system boundary, as the `_lbf_s` literal does. Inside the program, the type system then keeps everything consistent.
- A quantity type costs nothing at run time. All checking happens at compile time.
- Distinguish points from differences (temperatures, times, positions). `std::chrono` already does this for time, and it is a good model.
- For new C++20 code, mp-units is the most complete option. For C++14, use Au or nholthaus/units.
- Even without a library, a strong type per unit (`struct Metres { double v; };`) catches the most common mix-ups cheaply.
