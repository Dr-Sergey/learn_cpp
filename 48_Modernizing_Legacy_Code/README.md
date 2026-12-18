# Modernizing Legacy Code

How to move an existing codebase to modern C++ without breaking it: raise the language standard in safe steps, keep mixed-standard builds linkable, pin the current behavior with tests before changing any code, and replace old idioms one kind at a time. The three-part project takes a C++03 program from 2005 to C++23 while its output stays byte-for-byte identical, then fixes its bugs as deliberate, reviewed changes.

**Topics:** 4

## Contents

- [Modernize a legacy program, part 1: pin its behavior with a golden-master test](Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md)
- [Modernize a legacy program, part 2: replace raw ownership, macros and fixed-size strings](Modernize_a_legacy_program_part_2_replace_raw_ownership_macros_and_fixed-size_strings.md)
- [Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose](Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)

## Notes

- Modernization changes how code is written, not what it does. Keep it separate from bug fixes, so that a test can check every step.
- Related topics in other categories:
  - [Recognize deprecated and removed features when reading older code](../17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md): what each old construct meant and what replaces it.
  - [Use static analysis with clang-tidy for modernization and readability checks](../18_Tooling_and_Debugging/Use_static_analysis_with_clang-tidy_for_modernization_and_readability_checks.md): the mechanical rewrites that tools can make for you.
  - [Use Approval Tests for characterization testing of legacy code](../27_Testing_and_Verification/Use_Approval_Tests_for_characterization_testing_of_legacy_code.md): a library for the golden-master workflow.
  - [Apply the Strangler Fig pattern when modernizing legacy C++ code](../31_Project_Architecture/Apply_the_Strangler_Fig_pattern_when_modernizing_legacy_C++_code.md): replacing a system piece by piece instead of rewriting it.
  - [Plan incremental migration from headers to modules](../15_Modules_and_Build_Cpp20/Plan_incremental_migration_from_headers_to_modules.md).
  - [Understand what changes break ABI in C++ libraries](../34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md): what you can't change in a library that ships as a binary.
