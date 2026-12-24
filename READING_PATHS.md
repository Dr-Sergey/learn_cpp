# Reading Paths

The guide has no required order: every topic stands on its own. If you prefer a guided route, each path below picks topics from across the categories and orders them so that each builds on the ones before it.

## After your first C++ course

For readers who have finished an introductory course or book: the rules and habits that introductory material often skips, from object lifetimes and ownership to the compilation model, undefined behavior and the tools that catch it, ending with the first part of a multi-part project.

1. [Understand object lifetime and the four storage durations](03_Memory_and_Ownership/Understand_object_lifetime_and_the_four_storage_durations.md)
2. [Understand RAII and Apply It to All Resource Types](03_Memory_and_Ownership/Understand_RAII_and_apply_it_to_all_resource_types.md)
3. [Know the Rules of the Rule of Zero, Rule of Three, and Rule of Five](03_Memory_and_Ownership/Know_the_rules_of_the_Rule_of_Zero_Rule_of_Three_and_Rule_of_Five.md)
4. [Use std::unique_ptr as the Default Ownership Smart Pointer](03_Memory_and_Ownership/Use_stdunique_ptr_as_the_default_ownership_smart_pointer.md)
5. [Understand std::move and Why It Does Not Actually Move Anything](04_Move_Semantics_and_Value_Categories/Understand_stdmove_and_why_it_does_not_actually_move_anything.md)
6. [Write const-correct code throughout](17_Best_Practices_and_Idioms/Write_const-correct_code_throughout.md)
7. [Organize code with namespaces: unnamed, inline, nested, and aliases](01_Core_Language_Fundamentals/Organize_code_with_namespaces_unnamed_inline_nested_and_aliases.md)
8. [Use std::vector correctly: reserve, emplace_back, and iterator invalidation](07_Standard_Library_Containers/Use_stdvector_correctly_reserve_emplace_back_and_iterator_invalidation.md)
9. [Prefer standard algorithms over hand-rolled loops](08_Standard_Library_Algorithms/Prefer_standard_algorithms_over_hand-rolled_loops.md)
10. [Use std::string_view to avoid unnecessary string copies in APIs](07_Standard_Library_Containers/Use_stdstring_view_to_avoid_unnecessary_string_copies_in_APIs.md)
11. [Read input robustly with iostreams: stream state, getline, and the eof() loop bug](09_Standard_Library_Utilities/Read_input_robustly_with_iostreams_stream_state_getline_and_the_eof_loop_bug.md)
12. [Do file I/O correctly: text vs binary mode, error checks, and buffering](09_Standard_Library_Utilities/Do_file_IO_correctly_text_vs_binary_mode_error_checks_and_buffering.md)
13. [Know when to use exceptions vs error codes vs std::expected](11_Error_Handling/Know_when_to_use_exceptions_vs_error_codes_vs_stdexpected.md)
14. [Understand the translation phases from preprocessing to linking](45_Compilation_Model_and_Linking/Understand_the_translation_phases_from_preprocessing_to_linking.md)
15. [Diagnose linker errors: undefined reference, multiple definition, and ODR violations](45_Compilation_Model_and_Linking/Diagnose_linker_errors_undefined_reference_multiple_definition_and_ODR_violations.md)
16. [Understand and prevent undefined behavior (UB)](17_Best_Practices_and_Idioms/Understand_and_prevent_undefined_behavior_UB.md)
17. [Use AddressSanitizer and LeakSanitizer to find memory errors](18_Tooling_and_Debugging/Use_AddressSanitizer_and_LeakSanitizer_to_find_memory_errors.md)
18. [Build a grep-like tool, part 1: parse arguments and report errors with std::expected](47_Projects/Build_a_grep-like_tool_part_1_parse_arguments_and_report_errors_with_stdexpected.md)

## Senior interview preparation

The questions that come up in senior C++ interviews: value categories and ownership, object layout, exception safety, undefined behaviour, the memory model, implementing standard components yourself, and the graph algorithms behind many coding questions.

1. [Understand the Five Value Categories: lvalue, rvalue, xvalue, prvalue, glvalue](04_Move_Semantics_and_Value_Categories/Understand_the_five_value_categories_lvalue_rvalue_xvalue_prvalue_glvalue.md)
2. [Understand std::move and Why It Does Not Actually Move Anything](04_Move_Semantics_and_Value_Categories/Understand_stdmove_and_why_it_does_not_actually_move_anything.md)
3. [Master Perfect Forwarding with std::forward and Universal References](04_Move_Semantics_and_Value_Categories/Master_perfect_forwarding_with_stdforward_and_universal_references.md)
4. [Know the Rules of the Rule of Zero, Rule of Three, and Rule of Five](03_Memory_and_Ownership/Know_the_rules_of_the_Rule_of_Zero_Rule_of_Three_and_Rule_of_Five.md)
5. [Understand RAII and Apply It to All Resource Types](03_Memory_and_Ownership/Understand_RAII_and_apply_it_to_all_resource_types.md)
6. [Know When `shared_ptr` Is Appropriate and Understand Its Overhead](03_Memory_and_Ownership/Know_when_shared_ptr_is_appropriate_and_understand_its_overhead.md)
7. [Understand how virtual function tables (vtables) are laid out in memory](01_Core_Language_Fundamentals/Understand_how_virtual_function_tables_vtables_are_laid_out_in_memory.md)
8. [Understand object slicing and how to prevent it](12_Modern_OOP_Patterns/Understand_object_slicing_and_how_to_prevent_it.md)
9. [Understand iterator invalidation rules for all standard containers](07_Standard_Library_Containers/Understand_iterator_invalidation_rules_for_all_standard_containers.md)
10. [Write correct exception-safe code using RAII and strong/basic guarantees](11_Error_Handling/Write_correct_exception-safe_code_using_RAII_and_strongbasic_guarantees.md)
11. [Understand How Compilers Exploit UB for Optimization](35_Undefined_Behavior_Deep_Dive/Understand_how_compilers_exploit_UB_for_optimization.md)
12. [Understand the C++ memory model and happens-before relationships](10_Concurrency_and_Parallelism/Understand_the_C++_memory_model_and_happens-before_relationships.md)
13. [Understand SFINAE and Know When to Replace It with Concepts](05_Templates_and_Generic_Programming/Understand_SFINAE_and_know_when_to_replace_it_with_Concepts.md)
14. [Implement std::vector: growth policy, strong guarantee, and uninitialized storage](46_Build_It_Yourself/Implement_stdvector_growth_policy_strong_guarantee_and_uninitialized_storage.md)
15. [Implement unique_ptr and shared_ptr with a control block and weak count](46_Build_It_Yourself/Implement_unique_ptr_and_shared_ptr_with_a_control_block_and_weak_count.md)
16. [Implement std::function with small-buffer optimization](46_Build_It_Yourself/Implement_stdfunction_with_small-buffer_optimization.md)
17. [Implement an LRU cache with O(1) operations](46_Build_It_Yourself/Implement_an_LRU_cache_with_O1_operations.md)
18. [Search graphs with iterative BFS and DFS](49_Algorithms_and_Data_Structures/Search_graphs_with_iterative_BFS_and_DFS.md)
19. [Order dependencies with topological sort and report cycles](49_Algorithms_and_Data_Structures/Order_dependencies_with_topological_sort_and_report_cycles.md)
20. [Find shortest paths with Dijkstra and A*](49_Algorithms_and_Data_Structures/Find_shortest_paths_with_Dijkstra_and_A-star.md)
21. [Group elements with union-find](49_Algorithms_and_Data_Structures/Group_elements_with_union-find.md)

## Modern C++ for C programmers

For developers fluent in C: the C++ features that replace manual resource management, raw arrays and macros, and how C and C++ code fit together.

1. [Understand RAII and Apply It to All Resource Types](03_Memory_and_Ownership/Understand_RAII_and_apply_it_to_all_resource_types.md)
2. [Use std::unique_ptr as the Default Ownership Smart Pointer](03_Memory_and_Ownership/Use_stdunique_ptr_as_the_default_ownership_smart_pointer.md)
3. [Use nullptr instead of NULL or 0 for null pointers](01_Core_Language_Fundamentals/Use_nullptr_instead_of_NULL_or_0_for_null_pointers.md)
4. [Master brace-initialization and the uniform initialization syntax](01_Core_Language_Fundamentals/Master_brace-initialization_and_the_uniform_initialization_syntax.md)
5. [Understand scoped enums (enum class) and their advantages](01_Core_Language_Fundamentals/Understand_scoped_enums_enum_class_and_their_advantages.md)
6. [Understand the difference between static_cast, reinterpret_cast, const_cast, and dynamic_cast](01_Core_Language_Fundamentals/Understand_the_difference_between_static_cast_reinterpret_cast_const_cast_and_dy.md)
7. [Use std::vector correctly: reserve, emplace_back, and iterator invalidation](07_Standard_Library_Containers/Use_stdvector_correctly_reserve_emplace_back_and_iterator_invalidation.md)
8. [Use std::string_view to avoid unnecessary string copies in APIs](07_Standard_Library_Containers/Use_stdstring_view_to_avoid_unnecessary_string_copies_in_APIs.md)
9. [Use std::span (C++20) to Pass Non-Owning Views to Contiguous Memory](03_Memory_and_Ownership/Use_stdspan_C++20_to_pass_non-owning_views_to_contiguous_memory.md)
10. [Prefer standard algorithms over hand-rolled loops](08_Standard_Library_Algorithms/Prefer_standard_algorithms_over_hand-rolled_loops.md)
11. [Write `constexpr` Functions That Work Both at Compile Time and Runtime](06_Compile_Time_Programming/Write_constexpr_functions_that_work_both_at_compile_time_and_runtime.md)
12. [Use `std::optional` Correctly as a Nullable Value Type](02_Type_System_and_Deduction/Use_stdoptional_correctly_as_a_nullable_value_type.md)
13. [Use the preprocessor well: X-macros, `__VA_OPT__`, and include guards](45_Compilation_Model_and_Linking/Use_the_preprocessor_well_X-macros___VA_OPT___and_include_guards.md)
14. [Understand the translation phases from preprocessing to linking](45_Compilation_Model_and_Linking/Understand_the_translation_phases_from_preprocessing_to_linking.md)
15. [Diagnose linker errors: undefined reference, multiple definition, and ODR violations](45_Compilation_Model_and_Linking/Diagnose_linker_errors_undefined_reference_multiple_definition_and_ODR_violations.md)
16. [Understand C interop: extern C, name mangling, and calling conventions](28_Interoperability/Understand_C_interop_extern_C_name_mangling_and_calling_conventions.md)

## Coming from Rust

For Rust programmers: how ownership, moves, enums, traits, iterators and Cargo map onto C++, and where C++ gives no compile-time guarantee, so that tools, tests and discipline have to provide it.

1. [Understand RAII and Apply It to All Resource Types](03_Memory_and_Ownership/Understand_RAII_and_apply_it_to_all_resource_types.md)
2. [Use std::unique_ptr as the Default Ownership Smart Pointer](03_Memory_and_Ownership/Use_stdunique_ptr_as_the_default_ownership_smart_pointer.md)
3. [Understand std::move and Why It Does Not Actually Move Anything](04_Move_Semantics_and_Value_Categories/Understand_stdmove_and_why_it_does_not_actually_move_anything.md)
4. [Understand Moved-From State Guarantees in the Standard Library](04_Move_Semantics_and_Value_Categories/Understand_moved-from_state_guarantees_in_the_standard_library.md)
5. [Understand Dangling Pointers vs Dangling References — UB in Both Cases](03_Memory_and_Ownership/Understand_dangling_pointers_vs_dangling_references_UB_in_both_cases.md)
6. [Use [[clang::lifetimebound]] and Clang lifetime analysis](23_Safety_and_Security/Use_clanglifetimebound_and_Clang_lifetime_analysis.md)
7. [Understand and prevent undefined behavior (UB)](17_Best_Practices_and_Idioms/Understand_and_prevent_undefined_behavior_UB.md)
8. [Use `std::variant` and `std::visit` for Type-Safe Unions](02_Type_System_and_Deduction/Use_stdvariant_and_stdvisit_for_type-safe_unions.md)
9. [Implement pattern matching manually with std::visit + overload sets](42_Functional_Programming_Patterns/Implement_pattern_matching_manually_with_stdstdvisit_overload_sets.md)
10. [Know when and how to use std::expected (C++23)](02_Type_System_and_Deduction/Know_when_and_how_to_use_stdexpected_C++23.md)
11. [Use std::expected monadic operations: transform, and_then, or_else](11_Error_Handling/Use_stdexpected_monadic_operations_transform_and_then_or_else.md)
12. [Understand Concepts (C++20) as named type constraints](02_Type_System_and_Deduction/Understand_Concepts_C++20_as_named_type_constraints.md)
13. [Write Type-Erased Wrappers Using Templates](05_Templates_and_Generic_Programming/Write_type-erased_wrappers_using_templates.md)
14. [Use range adaptors: filter, transform, take, drop, and their composition](14_Ranges_Cpp20/Use_range_adaptors_filter_transform_take_drop_and_their_composition.md)
15. [Understand the C++ memory model and happens-before relationships](10_Concurrency_and_Parallelism/Understand_the_C++_memory_model_and_happens-before_relationships.md)
16. [Use ThreadSanitizer and stress tests to find data races](18_Tooling_and_Debugging/Use_ThreadSanitizer_and_stress_tests_to_find_data_races.md)
17. [Use vcpkg or Conan for C++ dependency management](18_Tooling_and_Debugging/Use_vcpkg_or_Conan_for_C++_dependency_management.md)
18. [Understand C++20 modules and how they replace header files](15_Modules_and_Build_Cpp20/Understand_C++20_modules_and_how_they_replace_header_files.md)

## Coming from Java or C#

For Java and C# programmers: value semantics and deterministic destruction instead of garbage collection, how templates differ from generics, and the compilation model behind headers and linking.

1. [Understand object lifetime and the four storage durations](03_Memory_and_Ownership/Understand_object_lifetime_and_the_four_storage_durations.md)
2. [Understand RAII and Apply It to All Resource Types](03_Memory_and_Ownership/Understand_RAII_and_apply_it_to_all_resource_types.md)
3. [Know the Rules of the Rule of Zero, Rule of Three, and Rule of Five](03_Memory_and_Ownership/Know_the_rules_of_the_Rule_of_Zero_Rule_of_Three_and_Rule_of_Five.md)
4. [Use std::unique_ptr as the Default Ownership Smart Pointer](03_Memory_and_Ownership/Use_stdunique_ptr_as_the_default_ownership_smart_pointer.md)
5. [Know When `shared_ptr` Is Appropriate and Understand Its Overhead](03_Memory_and_Ownership/Know_when_shared_ptr_is_appropriate_and_understand_its_overhead.md)
6. [Understand object slicing and how to prevent it](12_Modern_OOP_Patterns/Understand_object_slicing_and_how_to_prevent_it.md)
7. [Use override and final explicitly on virtual functions](12_Modern_OOP_Patterns/Use_override_and_final_explicitly_on_virtual_functions.md)
8. [Use abstract interfaces with pure virtual destructors correctly](12_Modern_OOP_Patterns/Use_abstract_interfaces_with_pure_virtual_destructors_correctly.md)
9. [Write const-correct code throughout](17_Best_Practices_and_Idioms/Write_const-correct_code_throughout.md)
10. [Understand Template Instantiation and Its Compile-Time Cost](05_Templates_and_Generic_Programming/Understand_template_instantiation_and_its_compile-time_cost.md)
11. [Understand Concepts (C++20) as named type constraints](02_Type_System_and_Deduction/Understand_Concepts_C++20_as_named_type_constraints.md)
12. [Write correct exception-safe code using RAII and strong/basic guarantees](11_Error_Handling/Write_correct_exception-safe_code_using_RAII_and_strongbasic_guarantees.md)
13. [Understand lambda capture modes: by value, by reference, and init-captures](13_Lambda_and_Functional/Understand_lambda_capture_modes_by_value_by_reference_and_init-captures.md)
14. [Understand iterator invalidation rules for all standard containers](07_Standard_Library_Containers/Understand_iterator_invalidation_rules_for_all_standard_containers.md)
15. [Understand the translation phases from preprocessing to linking](45_Compilation_Model_and_Linking/Understand_the_translation_phases_from_preprocessing_to_linking.md)
16. [Understand the C++ memory model and happens-before relationships](10_Concurrency_and_Parallelism/Understand_the_C++_memory_model_and_happens-before_relationships.md)
17. [Apply the Dependency Inversion Principle with abstract interfaces and dependency injection](29_OOP_Design/Apply_the_Dependency_Inversion_Principle_with_abstract_interfaces_and_dependency.md)

## Performance engineering

From measuring to optimizing: profiling, the CPU features that decide speed, memory and allocation behaviour, compiler optimizations, and floating-point trade-offs.

1. [Profile before optimizing and use data-driven optimization](17_Best_Practices_and_Idioms/Profile_before_optimizing_and_use_data-driven_optimization.md)
2. [Use Quick Bench or Google Benchmark for micro-benchmarking](18_Tooling_and_Debugging/Use_Quick_Bench_or_Google_Benchmark_for_micro-benchmarking.md)
3. [Use perf flamegraphs for visual CPU profiling](18_Tooling_and_Debugging/Use_perf_flamegraphs_for_visual_CPU_profiling.md)
4. [Apply data-oriented design for cache-friendly data structures](17_Best_Practices_and_Idioms/Apply_data-oriented_design_for_cache-friendly_data_structures.md)
5. [Understand CPU branch prediction and how code structure affects it](21_Performance_and_CPU_Architecture/Understand_CPU_branch_prediction_and_how_code_structure_affects_it.md)
6. [Understand loop vectorization and how to write vectorization-friendly code](21_Performance_and_CPU_Architecture/Understand_loop_vectorization_and_how_to_write_vectorization-friendly_code.md)
7. [Use std::simd (C++26) for portable data-parallel vectorization](21_Performance_and_CPU_Architecture/Use_stdsimd_C++26_for_portable_data-parallel_vectorization.md)
8. [Avoid false sharing with cache-line padding in concurrent data structures](10_Concurrency_and_Parallelism/Avoid_false_sharing_with_cache-line_padding_in_concurrent_data_structures.md)
9. [Profile and optimize memory allocation patterns with tcmalloc, jemalloc, mimalloc](21_Performance_and_CPU_Architecture/Profile_and_optimize_memory_allocation_patterns_with_tcmalloc_jemalloc_mimalloc.md)
10. [Understand std::pmr::monotonic_buffer_resource and Arena Allocation](03_Memory_and_Ownership/Understand_stdpmrmonotonic_buffer_resource_and_arena_allocation.md)
11. [Know When to Mark Functions `noexcept` and Its Performance Implications](04_Move_Semantics_and_Value_Categories/Know_when_to_mark_functions_noexcept_and_understand_its_performance_implications.md)
12. [Use link-time optimization (LTO) to enable cross-TU inlining and devirtualization](18_Tooling_and_Debugging/Use_link-time_optimization_LTO_to_enable_cross-TU_inlining_and_devirtualization.md)
13. [Use profile-guided optimization (PGO) for data-driven compiler optimization](18_Tooling_and_Debugging/Use_profile-guided_optimization_PGO_for_data-driven_compiler_optimization.md)
14. [Know what -ffast-math breaks and enable only the flags you need](43_Numerics_and_Floating_Point/Know_what_-ffast-math_breaks_and_enable_only_the_flags_you_need.md)
15. [Avoid Memory Allocation in Hot Paths](38_Low_Latency_and_Real_Time/Avoid_memory_allocation_in_hot_paths.md)
16. [Measure Tail Latency (p99/p99.9) Accurately](38_Low_Latency_and_Real_Time/Measure_tail_latency_p99_p999_accurately.md)

## Concurrency, from threads to senders

The memory model first, then the standard synchronization tools, lock-free techniques, coroutines and C++26's sender/receiver model.

1. [Understand the C++ memory model and happens-before relationships](10_Concurrency_and_Parallelism/Understand_the_C++_memory_model_and_happens-before_relationships.md)
2. [Use std::mutex, std::lock_guard, and std::unique_lock correctly](10_Concurrency_and_Parallelism/Use_stdmutex_stdlock_guard_and_stdunique_lock_correctly.md)
3. [Use std::condition_variable for thread synchronization](10_Concurrency_and_Parallelism/Use_stdcondition_variable_for_thread_synchronization.md)
4. [Use std::jthread and stop tokens (C++20) for cooperative cancellation](10_Concurrency_and_Parallelism/Use_stdjthread_and_stop_tokens_C++20_for_cooperative_cancellation.md)
5. [Use std::atomic for lock-free operations on simple types](10_Concurrency_and_Parallelism/Use_stdatomic_for_lock-free_operations_on_simple_types.md)
6. [Use relaxed atomics correctly for counters and statistics](10_Concurrency_and_Parallelism/Use_relaxed_atomics_correctly_for_counters_and_statistics.md)
7. [Understand the ABA problem in lock-free programming](10_Concurrency_and_Parallelism/Understand_the_ABA_problem_in_lock-free_programming.md)
8. [Use ThreadSanitizer and stress tests to find data races](18_Tooling_and_Debugging/Use_ThreadSanitizer_and_stress_tests_to_find_data_races.md)
9. [Understand the coroutine model: promise_type, coroutine_handle, and suspension](16_Coroutines_Cpp20/Understand_the_coroutine_model_promise_type_coroutine_handle_and_suspension.md)
10. [Understand the sender/receiver model: what a sender is and what a receiver is](19_Std_Execution_and_Senders_Receivers/Understand_the_senderreceiver_model_what_a_sender_is_and_what_a_receiver_is.md)
11. [Use starts_on, continues_on, and on to control where senders run](19_Std_Execution_and_Senders_Receivers/Use_starts_on_continues_on_and_on_to_control_where_senders_run.md)
12. [Understand structured concurrency with counting_scope and spawn](19_Std_Execution_and_Senders_Receivers/Understand_structured_concurrency_with_counting_scope_and_spawn.md)
13. [Write coroutines with std::execution::task (C++26)](19_Std_Execution_and_Senders_Receivers/Write_coroutines_with_stdexecutiontask_C++26.md)
14. [Use OpenMP for CPU parallel loops and tasks](10_Concurrency_and_Parallelism/Use_OpenMP_for_CPU_parallel_loops_and_tasks.md)

## Embedded developer

For firmware and embedded developers: what C++ costs on small targets, how to work without a heap or exceptions, hardware access and interrupts, building and linking for bare metal, and testing on the host and on the target.

1. [Understand Freestanding vs Hosted C++ Implementations](33_Embedded_and_Constrained_Systems/Understand_freestanding_vs_hosted_C++_implementations.md)
2. [Use C++ on ARM Cortex-M and RISC-V Microcontrollers](33_Embedded_and_Constrained_Systems/Use_C++_on_ARM_Cortex-M_and_RISC-V_microcontrollers.md)
3. [Understand C++ exception table overhead and when to use -fno-exceptions](33_Embedded_and_Constrained_Systems/Understand_Cpp_exception_table_overhead_and_when_to_use_fno-exceptions.md)
4. [Use Static Allocation Strategies Without Heap](33_Embedded_and_Constrained_Systems/Use_static_allocation_strategies_without_heap.md)
5. [Use std::inplace_vector (C++26) for heap-free containers in embedded](33_Embedded_and_Constrained_Systems/Use_stdstdinplace_vector_Cpp26_for_heap-free_containers_in_embedded.md)
6. [Design Hardware Register Abstractions with volatile and MMIO](33_Embedded_and_Constrained_Systems/Design_hardware_register_abstractions_with_volatile_and_MMIO.md)
7. [Know how volatile differs from atomic and when each is appropriate](01_Core_Language_Fundamentals/Know_how_volatile_differs_from_atomic_and_when_each_is_appropriate.md)
8. [Design Interrupt-Safe C++ Patterns for ISR Contexts](33_Embedded_and_Constrained_Systems/Design_interrupt-safe_C++_patterns_for_ISR_contexts.md)
9. [Use `std::array` with `constexpr` to Generate Lookup Tables at Compile Time](06_Compile_Time_Programming/Use_stdarray_with_constexpr_to_generate_lookup_tables_at_compile_time.md)
10. [Implement Fixed-Point Arithmetic Without Floating Point](33_Embedded_and_Constrained_Systems/Implement_fixed-point_arithmetic_without_floating_point.md)
11. [Analyze Stack Usage and Enforce Static Memory Budgets](33_Embedded_and_Constrained_Systems/Analyze_stack_usage_and_enforce_static_memory_budgets.md)
12. [Write Bare-Metal Startup Code and Linker Scripts for C++](33_Embedded_and_Constrained_Systems/Write_bare-metal_startup_code_and_linker_scripts_for_C++.md)
13. [Set up cross-compilation with CMake toolchain files](24_Build_Systems_and_CI/Set_up_cross-compilation_with_CMake_toolchain_files.md)
14. [Use Bloaty McBloatface to analyze binary size contributors](18_Tooling_and_Debugging/Use_Bloaty_McBloatface_to_analyze_binary_size_contributors.md)
15. [Test embedded C++ code on host with hardware abstraction layers](30_Testing_Embedded_Systems/Test_embedded_C++_code_on_host_with_hardware_abstraction_layers.md)
16. [Set up cross-compilation testing with QEMU for ARM targets](30_Testing_Embedded_Systems/Set_up_cross-compilation_testing_with_QEMU_for_ARM_targets.md)
17. [Know MISRA C++ and AUTOSAR C++ Coding Standards](33_Embedded_and_Constrained_Systems/Know_MISRA_C++_and_AUTOSAR_C++_coding_standards.md)

## Library author

For people who publish C++ libraries: interfaces that are hard to misuse, customization points, error-handling and noexcept boundaries, ABI stability, evolving and deprecating an API, and packaging and documenting the result.

1. [Design minimal, hard-to-misuse C++ APIs following Scott Meyers' principles](40_API_and_Library_Design/Design_minimal_hard-to-misuse_Cpp_APIs_following_Scott_Meyers_principles.md)
2. [Write Concepts-constrained library interfaces with good diagnostics](40_API_and_Library_Design/Write_Concepts-constrained_library_interfaces_with_good_diagnostics.md)
3. [Provide customization points via ADL, tag_invoke, or CPO patterns](40_API_and_Library_Design/Provide_customization_points_via_ADL_tag_invoke_or_CPO_patterns.md)
4. [Know argument-dependent lookup (ADL) and its implications](01_Core_Language_Fundamentals/Know_argument-dependent_lookup_ADL_and_its_implications.md)
5. [Design exception-safe vs noexcept library boundaries](40_API_and_Library_Design/Design_exception-safe_vs_noexcept_library_boundaries.md)
6. [Provide noexcept guarantees on move operations for container compatibility](40_API_and_Library_Design/Provide_noexcept_guarantees_on_move_operations_for_container_compatibility.md)
7. [Design allocator-aware containers and types](40_API_and_Library_Design/Design_allocator-aware_containers_and_types.md)
8. [Test API usability with compile-fail tests using static_assert and SFINAE](40_API_and_Library_Design/Test_API_usability_with_compile-fail_tests_using_static_assert_and_SFINAE.md)
9. [Apply Hyrum's Law and understand implicit API contracts](40_API_and_Library_Design/Apply_Hyrums_Law_and_understand_implicit_API_contracts.md)
10. [Deprecate and remove library APIs safely with `[[deprecated]]` and `= delete`](40_API_and_Library_Design/Deprecate_and_remove_library_APIs_safely_with_deprecated_and_delete.md)
11. [Understand What Changes Break ABI in C++ Libraries](34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md)
12. [Use the Pimpl idiom for ABI stability and compilation firewall](29_OOP_Design/Use_the_Pimpl_idiom_for_ABI_stability_and_compilation_firewall.md)
13. [Use Inline Namespace Versioning for ABI Evolution](34_ABI_and_Binary_Compatibility/Use_inline_namespace_versioning_for_ABI_evolution.md)
14. [Control Symbol Visibility for Shared Libraries](34_ABI_and_Binary_Compatibility/Control_symbol_visibility_for_shared_libraries.md)
15. [Choose between header-only, compiled, and module-based library distribution](40_API_and_Library_Design/Choose_between_header-only_compiled_and_module-based_library_distribution.md)
16. [Understand and use CMake's install() and export() for library distribution](24_Build_Systems_and_CI/Understand_and_use_CMakes_install_and_export_for_library_distribution.md)
17. [Use `__cpp_*` Feature Test Macros to Detect Standard Library Features](06_Compile_Time_Programming/Use___cpp__feature_test_macros_to_detect_standard_library_features.md)
18. [Generate documentation with Doxygen, Standardese, or hdoc](40_API_and_Library_Design/Generate_documentation_with_Doxygen_Standardese_or_hdoc.md)

## Modernizing a legacy codebase

For anyone responsible for old code that has to keep working. The order is the order of the work: pin the behavior with tests, get the build under control, raise the standard, and only then replace the old idioms, one kind at a time. A three-part project does all of it with one small program. Its first part opens the path, and the other two follow once you know the single steps.

1. [Modernize a legacy program, part 1: pin its behavior with a golden-master test](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md)
2. [Break dependencies in legacy code with link, preprocessor, object and template seams](48_Modernizing_Legacy_Code/Break_dependencies_in_legacy_code_with_link_preprocessor_object_and_template_seams.md)
3. [Use Approval Tests for characterization testing of legacy code](27_Testing_and_Verification/Use_Approval_Tests_for_characterization_testing_of_legacy_code.md)
4. [Move a hand-written Makefile or `.vcxproj` build to target-based CMake](48_Modernizing_Legacy_Code/Move_a_hand-written_Makefile_or_vcxproj_build_to_target-based_CMake.md)
5. [Get a legacy build free of warnings gradually: record a baseline, allow no new ones](48_Modernizing_Legacy_Code/Get_a_legacy_build_free_of_warnings_gradually_record_a_baseline_allow_no_new_ones.md)
6. [Use AddressSanitizer and LeakSanitizer to find memory errors](18_Tooling_and_Debugging/Use_AddressSanitizer_and_LeakSanitizer_to_find_memory_errors.md)
7. [Recognize deprecated and removed features when reading older code](17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md)
8. [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
9. [Use static analysis with clang-tidy for modernization and readability checks](18_Tooling_and_Debugging/Use_static_analysis_with_clang-tidy_for_modernization_and_readability_checks.md)
10. [Replace C-style casts and find the ones that act as `reinterpret_cast`](48_Modernizing_Legacy_Code/Replace_C-style_casts_and_find_the_ones_that_act_as_reinterpret_cast.md)
11. [Replace macros with `constexpr`, templates and `enum class`, and know which ones must stay](48_Modernizing_Legacy_Code/Replace_macros_with_constexpr_templates_and_enum_class_and_know_which_ones_must_stay.md)
12. [Replace owning raw pointers with `std::unique_ptr` without a big-bang rewrite](48_Modernizing_Legacy_Code/Replace_owning_raw_pointers_with_stdunique_ptr_without_a_big-bang_rewrite.md)
13. [Find raw pointer arithmetic with `-Wunsafe-buffer-usage` and move it to `std::span`](48_Modernizing_Legacy_Code/Find_raw_pointer_arithmetic_with_-Wunsafe-buffer-usage_and_move_it_to_stdspan.md)
14. [Migrate error codes and out-parameters to `std::expected` while old callers keep compiling](48_Modernizing_Legacy_Code/Migrate_error_codes_and_out-parameters_to_stdexpected_while_old_callers_keep_compiling.md)
15. [Move from `printf` and stream manipulators to `std::format` and `std::print`](48_Modernizing_Legacy_Code/Move_from_printf_and_stream_manipulators_to_stdformat_and_stdprint.md)
16. [Replace platform threads, `volatile` flags and hand-rolled double-checked locking](48_Modernizing_Legacy_Code/Replace_platform_threads_volatile_flags_and_hand-rolled_double-checked_locking.md)
17. [Migrate Boost and home-grown types to `std` where the semantics differ](48_Modernizing_Legacy_Code/Migrate_Boost_and_home-grown_types_to_std_where_the_semantics_differ.md)
18. [Modernize a legacy program, part 2: replace raw ownership, macros and fixed-size strings](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_2_replace_raw_ownership_macros_and_fixed-size_strings.md)
19. [Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md)
20. [Plan Incremental Migration from Headers to Modules](15_Modules_and_Build_Cpp20/Plan_incremental_migration_from_headers_to_modules.md)
21. [Apply the Strangler Fig pattern when modernizing legacy C++ code](31_Project_Architecture/Apply_the_Strangler_Fig_pattern_when_modernizing_legacy_C++_code.md)

## A tour of C++26

The features that define C++26: reflection, contracts, std::execution, new library types and a set of smaller language improvements.

1. [Understand static reflection with the ^^ operator and std::meta](20_Reflection_Cpp26/Understand_static_reflection_with_the_operator_and_stdmeta.md)
2. [Understand the splice operator [: :] for injecting reflections back into code](20_Reflection_Cpp26/Understand_the_splice_operator_for_injecting_reflections_back_into_code.md)
3. [Use C++26 contracts: pre, post, and contract_assert](11_Error_Handling/Use_C++26_contracts_pre_post_and_contract_assert.md)
4. [Write coroutines with std::execution::task (C++26)](19_Std_Execution_and_Senders_Receivers/Write_coroutines_with_stdexecutiontask_C++26.md)
5. [Use parallel_scheduler (C++26) for system-wide parallel execution](19_Std_Execution_and_Senders_Receivers/Use_parallel_scheduler_C++26_for_system-wide_parallel_execution.md)
6. [Use std::simd (C++26) for portable data-parallel vectorization](21_Performance_and_CPU_Architecture/Use_stdsimd_C++26_for_portable_data-parallel_vectorization.md)
7. [Know std::inplace_vector (C++26) for fixed-capacity, stack-allocated vectors](07_Standard_Library_Containers/Know_stdinplace_vector_C++26_for_fixed-capacity_stack-allocated_vectors.md)
8. [Know std::hive (C++26) for stable-address, high-throughput element storage](07_Standard_Library_Containers/Know_stdhive_C++26_for_stable-address_high-throughput_element_storage.md)
9. [Use std::indirect and std::polymorphic for value-semantic polymorphism](26_Standard_Library_New_Cpp23_26/Use_stdindirect_and_stdpolymorphic_for_value-semantic_polymorphism.md)
10. [Use std::optional<T&> (C++26) for optional references](26_Standard_Library_New_Cpp23_26/Use_stdoptionalT_C++26_for_optional_references.md)
11. [Use `std::function_ref` (C++26) as a Lightweight Non-Owning Callable](05_Templates_and_Generic_Programming/Use_stdfunction_ref_C++26_as_a_lightweight_non-owning_callable.md)
12. [Embed binary resources with #embed (C++26)](01_Core_Language_Fundamentals/Embed_binary_resources_with_embed_C++26.md)
13. [Use structured binding packs and structured bindings as conditions (C++26)](01_Core_Language_Fundamentals/Use_structured_binding_packs_and_structured_bindings_as_conditions_C++26.md)
14. [Use = delete("reason") and user-generated static_assert messages (C++26)](01_Core_Language_Fundamentals/Use_delete_with_a_reason_and_user-generated_static_assert_messages_C++26.md)
15. [Use trivial unions and constexpr placement new (C++26)](06_Compile_Time_Programming/Use_trivial_unions_and_constexpr_placement_new_C++26.md)
16. [Know the [[indeterminate]] attribute (C++26) for uninitialized variables](01_Core_Language_Fundamentals/Know_the_indeterminate_attribute_Cpp26_for_uninitialized_variables.md)
17. [Enable hardened standard library modes for bounds checking](23_Safety_and_Security/Enable_hardened_standard_library_modes_for_bounds_checking.md)
18. [See what C++29 has adopted so far](26_Standard_Library_New_Cpp23_26/See_what_C++29_has_adopted_so_far.md)

For a complete list of topics, see [INDEX.md](INDEX.md).
