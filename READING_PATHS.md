# Reading Paths

The guide has no required order: every topic stands on its own. If you prefer a guided route, each path below picks topics from across the categories and orders them so that each builds on the ones before it.

## Senior interview preparation

The questions that come up in senior C++ interviews: value categories and ownership, object layout, exception safety, undefined behaviour, the memory model, and implementing standard components yourself.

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
8. [Use -fsanitize=thread (ThreadSanitizer) to detect data races systematically](18_Tooling_and_Debugging/Use_-fsanitizethread_ThreadSanitizer_to_detect_data_races_systematically.md)
9. [Understand the coroutine model: promise_type, coroutine_handle, and suspension](16_Coroutines_Cpp20/Understand_the_coroutine_model_promise_type_coroutine_handle_and_suspension.md)
10. [Understand the sender/receiver model: what a sender is and what a receiver is](19_Std_Execution_and_Senders_Receivers/Understand_the_senderreceiver_model_what_a_sender_is_and_what_a_receiver_is.md)
11. [Use starts_on, continues_on, and on to control where senders run](19_Std_Execution_and_Senders_Receivers/Use_starts_on_continues_on_and_on_to_control_where_senders_run.md)
12. [Understand structured concurrency with counting_scope and spawn](19_Std_Execution_and_Senders_Receivers/Understand_structured_concurrency_with_counting_scope_and_spawn.md)
13. [Write coroutines with std::execution::task (C++26)](19_Std_Execution_and_Senders_Receivers/Write_coroutines_with_stdexecutiontask_C++26.md)
14. [Use OpenMP for CPU parallel loops and tasks](10_Concurrency_and_Parallelism/Use_OpenMP_for_CPU_parallel_loops_and_tasks.md)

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

For a complete list of topics, see [INDEX.md](INDEX.md).
