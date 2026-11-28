# Numerics & Floating Point

How floating-point arithmetic really behaves in C++: the IEEE 754 format and its special values, comparing results safely, what fast-math trades away, the extended types of `<stdfloat>`, fused multiply-add, summing without losing precision, and getting the same answer on every machine.

**Topics:** 7

## Contents

- [Compare floating-point values correctly with ULPs and relative tolerances](Compare_floating-point_values_correctly_with_ULPs_and_relative_tolerances.md)
- [Get reproducible floating-point results across compilers and platforms](Get_reproducible_floating-point_results_across_compilers_and_platforms.md)
- [Know what -ffast-math breaks and enable only the flags you need](Know_what_-ffast-math_breaks_and_enable_only_the_flags_you_need.md)
- [Sum floating-point values accurately with Kahan and pairwise summation](Sum_floating-point_values_accurately_with_Kahan_and_pairwise_summation.md)
- [Understand IEEE 754: representation, rounding, NaN, signed zero, and subnormals](Understand_IEEE_754_representation_rounding_NaN_signed_zero_and_subnormals.md)
- [Use <stdfloat> extended floating-point types (C++23)](Use_stdfloat_extended_floating-point_types_C++23.md)
- [Use std::fma and control floating-point contraction](Use_stdfma_and_control_floating-point_contraction.md)

## Notes

- A `double` holds about 15-17 significant decimal digits, a `float` about 6-9. Most "rounding bugs" are values like `0.1` that have no exact binary representation.
- Never compare computed floating-point values with `==`. Decide on a tolerance that matches the computation, and use relative or ULP-based comparison.
- NaN is the only value not equal to itself. `std::isnan`, not `x == NaN`, is the test.
- `-ffast-math` is a bundle of separate assumptions. Turning it on can silently break NaN checks, infinity handling and carefully ordered summations.
- The order of floating-point operations changes the result. Parallel reductions, vectorization and FMA contraction all reorder or fuse, so bit-identical results need deliberate control.
