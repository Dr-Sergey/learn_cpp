# Modernizing Legacy Code

How to move an existing codebase to modern C++ without breaking it: pin the current behavior with tests, get the build free of warnings, raise the language standard in safe steps, and then replace old idioms one kind at a time, from casts, macros and owning raw pointers to error codes, `printf`, threads and Boost. The three-part project takes a C++03 program from 2005 to C++23 while its output stays byte-for-byte identical, then fixes its bugs as deliberate, reviewed changes.

**Topics:** 15

## Contents

- [Break dependencies in legacy code with link, preprocessor, object and template seams](Break_dependencies_in_legacy_code_with_link_preprocessor_object_and_template_seams.md)
- [Find raw pointer arithmetic with `-Wunsafe-buffer-usage` and move it to `std::span`](Find_raw_pointer_arithmetic_with_-Wunsafe-buffer-usage_and_move_it_to_stdspan.md)
- [Get a legacy build free of warnings gradually: record a baseline, allow no new ones](Get_a_legacy_build_free_of_warnings_gradually_record_a_baseline_allow_no_new_ones.md)
- [Migrate Boost and home-grown types to `std` where the semantics differ](Migrate_Boost_and_home-grown_types_to_std_where_the_semantics_differ.md)
- [Migrate error codes and out-parameters to `std::expected` while old callers keep compiling](Migrate_error_codes_and_out-parameters_to_stdexpected_while_old_callers_keep_compiling.md)
- [Modernize a legacy program, part 1: pin its behavior with a golden-master test](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md)
- [Modernize a legacy program, part 2: replace raw ownership, macros and fixed-size strings](Modernize_a_legacy_program_part_2_replace_raw_ownership_macros_and_fixed-size_strings.md)
- [Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose](Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md)
- [Move a hand-written Makefile or `.vcxproj` build to target-based CMake](Move_a_hand-written_Makefile_or_vcxproj_build_to_target-based_CMake.md)
- [Move from `printf` and stream manipulators to `std::format` and `std::print`](Move_from_printf_and_stream_manipulators_to_stdformat_and_stdprint.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
- [Replace C-style casts and find the ones that act as `reinterpret_cast`](Replace_C-style_casts_and_find_the_ones_that_act_as_reinterpret_cast.md)
- [Replace macros with `constexpr`, templates and `enum class`, and know which ones must stay](Replace_macros_with_constexpr_templates_and_enum_class_and_know_which_ones_must_stay.md)
- [Replace owning raw pointers with `std::unique_ptr` without a big-bang rewrite](Replace_owning_raw_pointers_with_stdunique_ptr_without_a_big-bang_rewrite.md)
- [Replace platform threads, `volatile` flags and hand-rolled double-checked locking](Replace_platform_threads_volatile_flags_and_hand-rolled_double-checked_locking.md)

## Notes

- Modernization changes how code is written, not what it does. Keep it separate from bug fixes, so that a test can check every step.
- The [reading path for legacy code](../READING_PATHS.md#modernizing-a-legacy-codebase) puts these topics in the order of the work.
- Related topics in other categories:
  - [Recognize deprecated and removed features when reading older code](../17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md): what each old construct meant and what replaces it.
  - [Use static analysis with clang-tidy for modernization and readability checks](../18_Tooling_and_Debugging/Use_static_analysis_with_clang-tidy_for_modernization_and_readability_checks.md): the mechanical rewrites that tools can make for you.
  - [Use Approval Tests for characterization testing of legacy code](../27_Testing_and_Verification/Use_Approval_Tests_for_characterization_testing_of_legacy_code.md): a library for the golden-master workflow.
  - [Apply the Strangler Fig pattern when modernizing legacy C++ code](../31_Project_Architecture/Apply_the_Strangler_Fig_pattern_when_modernizing_legacy_C++_code.md): replacing a system piece by piece instead of rewriting it.
  - [Plan incremental migration from headers to modules](../15_Modules_and_Build_Cpp20/Plan_incremental_migration_from_headers_to_modules.md).
  - [Understand what changes break ABI in C++ libraries](../34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md): what you can't change in a library that ships as a binary.
