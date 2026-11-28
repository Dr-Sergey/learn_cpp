# Safety & Security

Memory safety, input validation, secure coding practices, and vulnerability prevention.

**Topics:** 20

## Contents

- [Avoid using rand() and seed cryptographic-quality randomness correctly](Avoid_using_rand_and_seed_cryptographic-quality_randomness_correctly.md)
- [Detect integer overflow before it occurs using built-in overflow checks](Detect_integer_overflow_before_it_occurs_using_built-in_overflow_checks.md)
- [Enable hardened standard library modes for bounds checking](Enable_hardened_standard_library_modes_for_bounds_checking.md)
- [Implement secure coding practices: input validation and output sanitization](Implement_secure_coding_practices_input_validation_and_output_sanitization.md)
- [Know the status of C++ safety efforts: Profiles, Safe C++, Carbon, and cppfront](Know_the_status_of_C++_safety_efforts_Profiles_Safe_C++_Carbon_and_cppfront.md)
- [Prevent format string vulnerabilities with type-safe formatting](Prevent_format_string_vulnerabilities_with_type-safe_formatting.md)
- [Prevent use-after-free with ownership discipline and lifetime analysis](Prevent_use-after-free_with_ownership_discipline_and_lifetime_analysis.md)
- [Understand and prevent buffer overflow vulnerabilities in C++ code](Understand_and_prevent_buffer_overflow_vulnerabilities_in_C++_code.md)
- [Understand and prevent race conditions in security-critical code](Understand_and_prevent_race_conditions_in_security-critical_code.md)
- [Understand integer promotion pitfalls in security-critical code](Understand_integer_promotion_pitfalls_in_security-critical_code.md)
- [Understand Spectre mitigations for C++ code](Understand_Spectre_mitigations_for_C++_code.md)
- [Use [[clang::lifetimebound]] and Clang lifetime analysis](Use_clanglifetimebound_and_Clang_lifetime_analysis.md)
- [Use __builtin_add_overflow and C++26 ckd_add for checked arithmetic](Use___builtin_add_overflow_and_C++26_ckd_add_for_checked_arithmetic.md)
- [Use CFI (Control Flow Integrity) to prevent vtable hijacking attacks](Use_CFI_Control_Flow_Integrity_to_prevent_vtable_hijacking_attacks.md)
- [Use OS entropy sources correctly: std::random_device and /dev/urandom](Use_OS_entropy_sources_correctly_stdrandom_device_and_devurandom.md)
- [Use sanitizer-driven fuzzing for security vulnerability discovery](Use_sanitizer-driven_fuzzing_for_security_vulnerability_discovery.md)
- [Use stack canaries, ASLR, and NX bits for exploit mitigation](Use_stack_canaries_ASLR_and_NX_bits_for_exploit_mitigation.md)
- [Use std::cmp_less, std::in_range, and safe integer comparison (C++20)](Use_stdcmp_less_stdin_range_and_safe_integer_comparison_C++20.md)
- [Wipe secrets from memory so the compiler cannot elide it](Wipe_secrets_from_memory_so_the_compiler_cannot_elide_it.md)
- [Write constant-time code for secret-dependent operations](Write_constant-time_code_for_secret-dependent_operations.md)

## Notes

- Buffer overflows are the most exploited C++ vulnerability - use `std::span`, `std::array`, and bounds checks instead of raw C arrays.
- Use `std::string` / `std::string_view` instead of raw `char*` for string handling - automatic memory management eliminates whole categories of bugs.
- Integer overflow on signed types is undefined behavior - use unsigned arithmetic or check before performing the operation.
- Always initialize variables - uninitialized reads are UB and a common source of vulnerabilities that attackers can exploit.
- Use RAII to prevent resource leaks that can lead to denial-of-service or exploitable states.
- Static analysis tools (Clang-Tidy, Coverity, PVS-Studio) catch security issues before deployment - integrate them into CI.
- The C++ Core Guidelines define profiles (bounds, type, lifetime) for safety enforcement across a codebase.
- `std::format` eliminates format string vulnerabilities that are present in `printf` - the format string is validated at compile time.
- Avoid `reinterpret_cast` and `void*` - they bypass the type system and enable type confusion vulnerabilities.
- Fuzz testing (libFuzzer, AFL) discovers edge cases that manual testing misses, especially in parsing and input-handling code.
