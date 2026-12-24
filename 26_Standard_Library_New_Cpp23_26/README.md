# Standard Library — New in C++23/26

C++23 and C++26 added a lot of genuinely useful library features - not just language tweaks, but new containers, new formatting power, new concurrency tools, and new ways to write safer abstractions. This folder covers the ones worth knowing. One page looks further ahead, to the first features adopted for C++29.

**Topics:** 15

## Contents

- [See what C++29 has adopted so far](See_what_C++29_has_adopted_so_far.md)
- [Understand Compile-Time Format Checking with `std::basic_format_string`](Understand_compile-time_format_checking_with_stdbasic_format_string.md)
- [Understand std::hazard_pointer for lock-free memory reclamation](Understand_stdhazard_pointer_for_lock-free_memory_reclamation.md)
- [Use `std::copyable_function` (C++26) as a `std::function` Replacement](Use_stdcopyable_function_C++26_as_a_std_function_replacement.md)
- [Use `std::optional<T&>` (C++26) for optional references](Use_stdoptionalT_C++26_for_optional_references.md)
- [Use `std::to_underlying` (C++23) for Safe Enum-to-Integer Conversion](Use_stdto_underlying_C++23_for_safe_enum_to_integer_conversion.md)
- [Use `std::unreachable()` (C++23) to Mark Impossible Code Paths](Use_stdunreachable_C++23_to_mark_impossible_code_paths.md)
- [Use Formatted Ranges Output with `std::format` (C++23)](Use_formatted_ranges_output_with_stdformat_C++23.md)
- [Use saturation arithmetic (add_sat, saturate_cast) C++26 for clamped integer math](Use_saturation_arithmetic_add_sat_and_saturate_cast_C++26_for_clamped_integer_math.md)
- [Use std::constant_wrapper (C++26) to pass compile-time constants as values](Use_stdconstant_wrapper_C++26_to_pass_compile-time_constants_as_values.md)
- [Use std::debugging utilities (C++26): breakpoint and is_debugger_present](Use_stddebugging_utilities_C++26_breakpoint_and_is_debugger_present.md)
- [Use std::flat_map and flat_set in depth: construction, merge, and extract](Use_stdflat_map_and_flat_set_in_depth_construction_merge_and_extract.md)
- [Use std::indirect and std::polymorphic for value-semantic polymorphism](Use_stdindirect_and_stdpolymorphic_for_value-semantic_polymorphism.md)
- [Use std::rcu (Read-Copy-Update) for scalable read-heavy data structures](Use_stdrcu_Read-Copy-Update_for_scalable_read-heavy_data_structures.md)
- [Use std::text_encoding (C++26) for portable encoding detection](Use_stdtext_encoding_C++26_for_portable_encoding_detection.md)

## Notes

- `std::expected` (C++23) is the standard way to return a value or an error without exceptions.
- `std::flat_map` / `std::flat_set` (C++23) store elements in contiguous memory for better cache performance.
- `std::generator` (C++23) is the standard coroutine-based lazy sequence generator.
- `std::print` / `std::println` (C++23) provide Python-like formatted output.
- `std::ranges::to` (C++23) materializes lazy ranges into concrete containers.
- `std::mdspan` (C++23) provides multi-dimensional non-owning views over contiguous data.
- `std::stacktrace` (C++23) captures call stacks programmatically for diagnostics.
- `import std;` (C++23) imports the entire standard library as a named module.
- `std::views::zip` and `std::views::enumerate` (C++23) add missing range adaptors.
- Static reflection and `std::execution` are the headline features coming in C++26.
