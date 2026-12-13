# Testing & Verification

Testing C++ code and verifying it beyond tests: unit-test frameworks (Google Test, Catch2, doctest), fixtures, parameterized and table-driven tests, test doubles and mocking, testing templates and error paths, integration and contract tests, CTest and coverage, property-based testing, structure-aware fuzzing, mutation testing, approval tests for legacy code, sanitizers in CI, static analysis and bounded model checking, and benchmarks that guard performance budgets. Testing embedded targets is covered in Testing Embedded Systems.

**Topics:** 28

## Contents

- [Apply test-driven development (TDD) workflow in C++](Apply_test-driven_development_TDD_workflow_in_C++.md)
- [Avoid misleading micro-benchmarks when measuring optimizations](Avoid_misleading_micro-benchmarks_when_measuring_optimizations.md)
- [Design contract tests for API boundaries between modules](Design_contract_tests_for_API_boundaries_between_modules.md)
- [Master Google Mock - matchers, actions, and expectations](Master_Google_Mock_-_matchers_actions_and_expectations.md)
- [Measure and enforce code coverage with gcov, lcov, and llvm-cov](Measure_and_enforce_code_coverage_with_gcov_lcov_and_llvm-cov.md)
- [Prove properties with CBMC bounded model checking](Prove_properties_with_CBMC_bounded_model_checking.md)
- [Set up Google Test and Google Mock in a CMake project](Set_up_Google_Test_and_Google_Mock_in_a_CMake_project.md)
- [Set up integration testing of C++ code with Python using pybind11](Set_up_integration_testing_of_C++_code_with_Python_using_pybind11.md)
- [Test error handling paths - exceptions, error codes, and edge cases](Test_error_handling_paths_-_exceptions_error_codes_and_edge_cases.md)
- [Test private implementation details vs testing through public interfaces](Test_private_implementation_details_vs_testing_through_public_interfaces.md)
- [Test template-heavy code with explicit instantiation and type lists](Test_template-heavy_code_with_explicit_instantiation_and_type_lists.md)
- [Understand test doubles: fakes, stubs, spies, and mocks and when to use each](Understand_test_doubles_fakes_stubs_spies_and_mocks_and_when_to_use_each.md)
- [Understand test isolation and avoid shared mutable state in test suites](Understand_test_isolation_and_avoid_shared_mutable_state_in_test_suites.md)
- [Use Approval Tests for characterization testing of legacy code](Use_Approval_Tests_for_characterization_testing_of_legacy_code.md)
- [Use benchmark-driven development: set and enforce performance budgets](Use_benchmark-driven_development_set_and_enforce_performance_budgets.md)
- [Use Catch2 as a lightweight alternative to Google Test](Use_Catch2_as_a_lightweight_alternative_to_Google_Test.md)
- [Use CTest and CMake testing infrastructure effectively](Use_CTest_and_CMake_testing_infrastructure_effectively.md)
- [Use Google Mock (gMock) for dependency injection and behavior verification](Use_Google_Mock_gMock_for_dependency_injection_and_behavior_verification.md)
- [Use mutation testing with Mull to measure test suite quality](Use_mutation_testing_with_Mull_to_measure_test_suite_quality.md)
- [Use property-based testing with RapidCheck to find edge cases](Use_property-based_testing_with_RapidCheck_to_find_edge_cases.md)
- [Use sanitizer-driven testing as part of the CI pipeline](Use_sanitizer-driven_testing_as_part_of_the_CI_pipeline.md)
- [Use test fixtures for shared setup and teardown in Google Test](Use_test_fixtures_for_shared_setup_and_teardown_in_Google_Test.md)
- [Use the Clang Static Analyzer for path-sensitive bug finding](Use_the_Clang_Static_Analyzer_for_path-sensitive_bug_finding.md)
- [Use trompeloeil for header-only mocking with Catch2 or doctest](Use_trompeloeil_for_header-only_mocking_with_Catch2_or_doctest.md)
- [Write effective unit tests with Arrange-Act-Assert pattern](Write_effective_unit_tests_with_Arrange-Act-Assert_pattern.md)
- [Write integration tests for multi-component systems in C++](Write_integration_tests_for_multi-component_systems_in_C++.md)
- [Write parameterized tests for table-driven test cases](Write_parameterized_tests_for_table-driven_test_cases.md)
- [Write structure-aware fuzzers with FuzzedDataProvider and custom mutators](Write_structure-aware_fuzzers_with_FuzzedDataProvider_and_custom_mutators.md)

## Notes

- Test behavior through public interfaces. Tests that pin down implementation details break on every refactoring and protect nothing.
- Structure each test as Arrange, Act, Assert, and name it after the scenario and the expected outcome.
- Inject time, randomness, I/O and other dependencies, so tests are fast, deterministic and independent of each other.
- Prefer fakes and simple stubs. Use mocks with call expectations only where the interaction itself is the behavior being tested.
- Test error paths as deliberately as the success path: most bugs that reach production live there.
- Coverage shows what was never executed. It does not show what was checked. Mutation testing measures whether the tests would notice a bug.
- Run the test suite under ASan and UBSan in CI, and under TSan for concurrent code. Fuzz every parser of untrusted input.
- Budgets that can be counted (allocations, operation counts) belong in unit tests. Timing budgets need benchmark jobs that compare against a baseline on the same machine.
