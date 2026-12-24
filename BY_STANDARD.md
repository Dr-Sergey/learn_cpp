# Topics by C++ Standard

Each topic's metadata names the standard revisions it relies on. This page lists the topics under every revision they name, newest first, so it doubles as a "what's new" tour: read the C++20 section to see what C++20 changed. A topic that spans several revisions appears under each of them.

Topics marked *Not version-specific* (tooling, architecture, techniques that work in any modern C++) are not listed: 281 of them. Use [INDEX.md](INDEX.md) to find those.

| Standard | Topics |
| --- | --- |
| [C++26](#c26) | 81 |
| [C++23](#c23) | 114 |
| [C++20](#c20) | 305 |
| [C++17](#c17) | 228 |
| [C++14](#c14) | 26 |
| [C++11](#c11) | 220 |
| [C++98 and C++03](#c98-and-c03) | 15 |
| [Not in the standard](#not-in-the-standard) | 5 |

## C++26

### Core Language Fundamentals

- [Embed binary resources with #embed (C++26)](01_Core_Language_Fundamentals/Embed_binary_resources_with_embed_C++26.md)
- [Know the [[indeterminate]] attribute (C++26) for uninitialized variables](01_Core_Language_Fundamentals/Know_the_indeterminate_attribute_Cpp26_for_uninitialized_variables.md)
- [Understand placeholder variables with _ and auto (C++26)](01_Core_Language_Fundamentals/Understand_placeholder_variables_with_auto_and_underscore_Cpp26.md)
- [Use = delete("reason") and user-generated static_assert messages (C++26)](01_Core_Language_Fundamentals/Use_delete_with_a_reason_and_user-generated_static_assert_messages_C++26.md)
- [Use structured binding packs and structured bindings as conditions (C++26)](01_Core_Language_Fundamentals/Use_structured_binding_packs_and_structured_bindings_as_conditions_C++26.md)

### Templates & Generic Programming

- [Use `std::function_ref` (C++26) as a Lightweight Non-Owning Callable](05_Templates_and_Generic_Programming/Use_stdfunction_ref_C++26_as_a_lightweight_non-owning_callable.md)

### Compile-Time Programming

- [Know constexpr exception support status and workarounds](06_Compile_Time_Programming/Know_constexpr_exception_support_status_and_workarounds.md)
- [Understand expansion statements for C++26](06_Compile_Time_Programming/Understand_expansion_statements_for_Cpp26.md)
- [Understand Pack Indexing (C++26) for Accessing Parameter Pack Elements by Index](06_Compile_Time_Programming/Understand_pack_indexing_C++26_for_accessing_parameter_pack_elements_by_index.md)
- [Use trivial unions and constexpr placement new (C++26)](06_Compile_Time_Programming/Use_trivial_unions_and_constexpr_placement_new_C++26.md)

### Standard Library — Containers

- [Know std::hive (C++26) for stable-address, high-throughput element storage](07_Standard_Library_Containers/Know_stdhive_C++26_for_stable-address_high-throughput_element_storage.md)
- [Know std::inplace_vector (C++26) for fixed-capacity, stack-allocated vectors](07_Standard_Library_Containers/Know_stdinplace_vector_C++26_for_fixed-capacity_stack-allocated_vectors.md)
- [Use std::mdspan layouts for stride-based memory access patterns](07_Standard_Library_Containers/Use_stdmdspan_layouts_for_stride-based_memory_access_patterns.md)

### Standard Library — Utilities

- [Use std::is_within_lifetime (C++26) for constexpr lifetime queries](09_Standard_Library_Utilities/Use_stdstdis_within_lifetime_Cpp26_for_constexpr_lifetime_queries.md)
- [Use std::linalg (C++26) for linear algebra operations](09_Standard_Library_Utilities/Use_stdlinalg_C++26_for_linear_algebra_operations.md)

### Concurrency & Parallelism

- [Combine Coroutines with `std::execution` for Structured Async Concurrency](10_Concurrency_and_Parallelism/Combine_coroutines_with_stdexecution_for_structured_async_concurrency.md)
- [Compare async patterns: callbacks vs futures vs coroutines vs senders/receivers](10_Concurrency_and_Parallelism/Compare_async_patterns_callbacks_vs_futures_vs_coroutines_vs_senders-receivers.md)
- [Use atomic fetch_max and fetch_min (C++26)](10_Concurrency_and_Parallelism/Use_atomic_fetch_max_and_fetch_min_C++26.md)

### Error Handling

- [Understand contract programming and assertion-based design](11_Error_Handling/Understand_contract_programming_and_assertion-based_design.md)
- [Use C++26 contracts: pre, post, and contract_assert](11_Error_Handling/Use_C++26_contracts_pre_post_and_contract_assert.md)

### Ranges (C++20)

- [Use views::cache_latest and views::as_input (C++26)](14_Ranges_Cpp20/Use_viewscache_latest_and_viewsas_input_C++26.md)
- [Use views::concat (C++26) to lazily concatenate multiple ranges](14_Ranges_Cpp20/Use_viewsconcat_C++26_to_lazily_concatenate_multiple_ranges.md)

### Best Practices & Idioms

- [Recognize deprecated and removed features when reading older code](17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md)
- [Use precondition documentation with Expects (GSL) or [[pre]] (C++26)](17_Best_Practices_and_Idioms/Use_precondition_documentation_with_Expects_GSL_or_pre_C++26.md)

### std::execution & Senders/Receivers

- [Chain senders with then, upon_error, and upon_stopped](19_Std_Execution_and_Senders_Receivers/Chain_senders_with_then_upon_error_and_upon_stopped.md)
- [Compare std::execution with coroutines and know when to combine them](19_Std_Execution_and_Senders_Receivers/Compare_stdexecution_with_coroutines_and_know_when_to_combine_them.md)
- [Implement a custom sender type satisfying the sender concept](19_Std_Execution_and_Senders_Receivers/Implement_a_custom_sender_type_satisfying_the_sender_concept.md)
- [Integrate Asio with P2300 senders via asio::execution](19_Std_Execution_and_Senders_Receivers/Integrate_Asio_with_P2300_senders_via_asioexecution.md)
- [Understand cancellation in P2300 via stop tokens and stop callbacks](19_Std_Execution_and_Senders_Receivers/Understand_cancellation_in_P2300_via_stop_tokens_and_stop_callbacks.md)
- [Understand schedulers and execution contexts in std::execution](19_Std_Execution_and_Senders_Receivers/Understand_schedulers_and_execution_contexts_in_stdexecution.md)
- [Understand structured concurrency with counting_scope and spawn](19_Std_Execution_and_Senders_Receivers/Understand_structured_concurrency_with_counting_scope_and_spawn.md)
- [Understand the sender/receiver model: what a sender is and what a receiver is](19_Std_Execution_and_Senders_Receivers/Understand_the_senderreceiver_model_what_a_sender_is_and_what_a_receiver_is.md)
- [Use parallel_scheduler (C++26) for system-wide parallel execution](19_Std_Execution_and_Senders_Receivers/Use_parallel_scheduler_C++26_for_system-wide_parallel_execution.md)
- [Use schedulers as sender factories and switch context with continues_on](19_Std_Execution_and_Senders_Receivers/Use_schedulers_as_sender_factories_and_switch_context_with_continues_on.md)
- [Use starts_on, continues_on, and on to control where senders run](19_Std_Execution_and_Senders_Receivers/Use_starts_on_continues_on_and_on_to_control_where_senders_run.md)
- [Use std::execution::bulk for parallel loop execution over a sender](19_Std_Execution_and_Senders_Receivers/Use_stdexecutionbulk_for_parallel_loop_execution_over_a_sender.md)
- [Use std::execution::just and just_error to create leaf senders](19_Std_Execution_and_Senders_Receivers/Use_stdexecutionjust_and_just_error_to_create_leaf_senders.md)
- [Use std::execution::let_value, let_error, and let_stopped for dependent senders](19_Std_Execution_and_Senders_Receivers/Use_stdexecutionlet_value_let_error_and_let_stopped_for_dependent_senders.md)
- [Use std::execution::when_all to join multiple senders](19_Std_Execution_and_Senders_Receivers/Use_stdexecutionwhen_all_to_join_multiple_senders.md)
- [Use std::this_thread::sync_wait to drive a sender pipeline synchronously](19_Std_Execution_and_Senders_Receivers/Use_stdthis_threadsync_wait_to_drive_a_sender_pipeline_synchronously.md)
- [Write a P2300-compatible thread pool scheduler from scratch](19_Std_Execution_and_Senders_Receivers/Write_a_P2300-compatible_thread_pool_scheduler_from_scratch.md)
- [Write coroutines with std::execution::task (C++26)](19_Std_Execution_and_Senders_Receivers/Write_coroutines_with_stdexecutiontask_C++26.md)

### Reflection (C++26)

- [Enumerate struct members at compile time using std::meta::members_of](20_Reflection_Cpp26/Enumerate_struct_members_at_compile_time_using_stdmetamembers_of.md)
- [Generate code from reflections using template splicing [:...]:](20_Reflection_Cpp26/Generate_code_from_reflections_using_template_splicing_.md)
- [Generate switch dispatch tables from enum reflections](20_Reflection_Cpp26/Generate_switch_dispatch_tables_from_enum_reflections.md)
- [Implement compile-time ORM and query generation via reflection](20_Reflection_Cpp26/Implement_compile-time_ORM_and_query_generation_via_reflection.md)
- [Understand static reflection with the ^^ operator and std::meta](20_Reflection_Cpp26/Understand_static_reflection_with_the_operator_and_stdmeta.md)
- [Understand the difference between compile-time and runtime reflection in C++](20_Reflection_Cpp26/Understand_the_difference_between_compile-time_and_runtime_reflection_in_C++.md)
- [Understand the limits of C++26 reflection: what is and is not reflectable](20_Reflection_Cpp26/Understand_the_limits_of_C++26_reflection_what_is_and_is_not_reflectable.md)
- [Understand the splice operator [: :] for injecting reflections back into code](20_Reflection_Cpp26/Understand_the_splice_operator_for_injecting_reflections_back_into_code.md)
- [Use Boost.PFR and Boost.Describe for reflection before C++26 compilers arrive](20_Reflection_Cpp26/Use_BoostPFR_and_BoostDescribe_for_reflection_before_C++26_compilers_arrive.md)
- [Use reflection for automatic debug printing and logging](20_Reflection_Cpp26/Use_reflection_for_automatic_debug_printing_and_logging.md)
- [Use reflection for compile-time interface checking beyond concepts](20_Reflection_Cpp26/Use_reflection_for_compile-time_interface_checking_beyond_concepts.md)
- [Use reflection to generate comparison and hash operators automatically](20_Reflection_Cpp26/Use_reflection_to_generate_comparison_and_hash_operators_automatically.md)
- [Use reflection to implement automatic enum-to-string conversion](20_Reflection_Cpp26/Use_reflection_to_implement_automatic_enum-to-string_conversion.md)
- [Use reflection to implement automatic JSON serialization](20_Reflection_Cpp26/Use_reflection_to_implement_automatic_JSON_serialization.md)
- [Use std::meta::define_aggregate to synthesize new types at compile time](20_Reflection_Cpp26/Use_stdmetadefine_class_to_synthesize_new_types_at_compile_time.md)

### Performance & CPU Architecture

- [Use std::simd (C++26) for portable data-parallel vectorization](21_Performance_and_CPU_Architecture/Use_stdsimd_C++26_for_portable_data-parallel_vectorization.md)

### Safety & Security

- [Know the status of C++ safety efforts: Profiles, Safe C++, Carbon, and cppfront](23_Safety_and_Security/Know_the_status_of_C++_safety_efforts_Profiles_Safe_C++_Carbon_and_cppfront.md)
- [Use __builtin_add_overflow and C++26 ckd_add for checked arithmetic](23_Safety_and_Security/Use___builtin_add_overflow_and_C++26_ckd_add_for_checked_arithmetic.md)

### Standard Library — New in C++23/26

- [Understand std::hazard_pointer for lock-free memory reclamation](26_Standard_Library_New_Cpp23_26/Understand_stdhazard_pointer_for_lock-free_memory_reclamation.md)
- [Use `std::copyable_function` (C++26) as a `std::function` Replacement](26_Standard_Library_New_Cpp23_26/Use_stdcopyable_function_C++26_as_a_std_function_replacement.md)
- [Use `std::optional<T&>` (C++26) for optional references](26_Standard_Library_New_Cpp23_26/Use_stdoptionalT_C++26_for_optional_references.md)
- [Use saturation arithmetic (add_sat, saturate_cast) C++26 for clamped integer math](26_Standard_Library_New_Cpp23_26/Use_saturation_arithmetic_add_sat_and_saturate_cast_C++26_for_clamped_integer_math.md)
- [Use std::constant_wrapper (C++26) to pass compile-time constants as values](26_Standard_Library_New_Cpp23_26/Use_stdconstant_wrapper_C++26_to_pass_compile-time_constants_as_values.md)
- [Use std::debugging utilities (C++26): breakpoint and is_debugger_present](26_Standard_Library_New_Cpp23_26/Use_stddebugging_utilities_C++26_breakpoint_and_is_debugger_present.md)
- [Use std::indirect and std::polymorphic for value-semantic polymorphism](26_Standard_Library_New_Cpp23_26/Use_stdindirect_and_stdpolymorphic_for_value-semantic_polymorphism.md)
- [Use std::rcu (Read-Copy-Update) for scalable read-heavy data structures](26_Standard_Library_New_Cpp23_26/Use_stdrcu_Read-Copy-Update_for_scalable_read-heavy_data_structures.md)
- [Use std::text_encoding (C++26) for portable encoding detection](26_Standard_Library_New_Cpp23_26/Use_stdtext_encoding_C++26_for_portable_encoding_detection.md)

### Testing & Verification

- [Design contract tests for API boundaries between modules](27_Testing_and_Verification/Design_contract_tests_for_API_boundaries_between_modules.md)

### Embedded & Constrained Systems

- [Use std::inplace_vector (C++26) for heap-free containers in embedded](33_Embedded_and_Constrained_Systems/Use_stdstdinplace_vector_Cpp26_for_heap-free_containers_in_embedded.md)

### Undefined Behavior Deep Dive

- [Understand forward progress and why infinite loops without side effects are UB](35_Undefined_Behavior_Deep_Dive/Understand_forward_progress_and_why_infinite_loops_without_side_effects_are_UB.md)

### Cross-Platform Development

- [Handle Unicode and Text Encoding Across Platforms](36_Cross_Platform_Development/Handle_Unicode_and_text_encoding_across_platforms.md)
- [Write Portable SIMD Code with Highway and std::simd](36_Cross_Platform_Development/Write_portable_SIMD_code_with_Highway_and_stdsimd.md)

### GPU & Heterogeneous Computing

- [Bridge std::execution with GPU Backends](37_GPU_and_Heterogeneous_Computing/Bridge_stdexecution_with_GPU_backends.md)

### Serialization & Data Formats

- [Implement compile-time-checked serialization with reflection (C++26)](39_Serialization_and_Data_Formats/Implement_compile-time-checked_serialization_with_reflection_Cpp26.md)

### API & Library Design

- [Deprecate and remove library APIs safely with `[[deprecated]]` and `= delete`](40_API_and_Library_Design/Deprecate_and_remove_library_APIs_safely_with_deprecated_and_delete.md)

### Functional Programming Patterns in C++

- [Model recursive data types such as expression trees with std::variant and a box](42_Functional_Programming_Patterns/Model_recursive_data_types_such_as_expression_trees_with_stdvariant_and_a_box.md)
- [Use continuation-passing style (CPS) with coroutines and senders](42_Functional_Programming_Patterns/Use_continuation-passing_style_CPS_with_coroutines_and_senders.md)

### Numerics & Floating Point

- [Get reproducible random numbers: engines are portable, distributions are not](43_Numerics_and_Floating_Point/Get_reproducible_random_numbers_engines_are_portable_distributions_are_not.md)

### Modernizing Legacy Code

- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)

## C++23

### Core Language Fundamentals

- [Know the lifetime extension rules for temporaries bound to const references](01_Core_Language_Fundamentals/Know_the_lifetime_extension_rules_for_temporaries_bound_to_const_references.md)
- [Understand how to read complex C++ type declarations](01_Core_Language_Fundamentals/Understand_how_to_read_complex_C++_type_declarations.md)
- [Understand multidimensional subscript operator[] (C++23)](01_Core_Language_Fundamentals/Understand_multidimensional_subscript_operator_C++23.md)
- [Understand static operator() and static operator[] (C++23)](01_Core_Language_Fundamentals/Understand_static_operator_and_static_operator_Cpp23.md)
- [Understand the lookup rules for operator overloads and ADL interaction](01_Core_Language_Fundamentals/Understand_the_lookup_rules_for_operator_overloads_and_ADL_interaction.md)

### Type System & Deduction

- [Know when and how to use std::expected (C++23)](02_Type_System_and_Deduction/Know_when_and_how_to_use_stdexpected_C++23.md)
- [Master auto type deduction rules and when they differ from template deduction](02_Type_System_and_Deduction/Master_auto_type_deduction_rules_and_when_they_differ_from_template_deduction.md)
- [Use `std::optional` Correctly as a Nullable Value Type](02_Type_System_and_Deduction/Use_stdoptional_correctly_as_a_nullable_value_type.md)
- [Use auto(x) for explicit decay-copy (C++23)](02_Type_System_and_Deduction/Use_autox_for_explicit_decay-copy_C++23.md)

### Memory & Ownership

- [Understand `aligned_storage`, `aligned_union`, and Their C++23 Deprecation](03_Memory_and_Ownership/Understand_aligned_storage_aligned_union_and_their_C++23_deprecation.md)
- [Use std::out_ptr and std::inout_ptr (C++23) for Smart Pointer Interop with C APIs](03_Memory_and_Ownership/Use_stdout_ptr_and_stdinout_ptr_C++23_for_smart_pointer_interop_with_C_APIs.md)
- [Use std::start_lifetime_as (C++23) for Safe Reinterpretation of Byte Arrays](03_Memory_and_Ownership/Use_stdstart_lifetime_as_C++23_for_safe_reinterpretation_of_byte_arrays.md)

### Move Semantics & Value Categories

- [Understand deducing this interaction with move semantics (C++23)](04_Move_Semantics_and_Value_Categories/Understand_deducing-this_interaction_with_move_semantics_Cpp23.md)
- [Understand Implicit Move from Return Statements (C++23 Clarification)](04_Move_Semantics_and_Value_Categories/Understand_implicit_move_from_return_statements_C++23_clarification.md)
- [Use `std::forward_like` (C++23) for Forwarding with Ownership Propagation](04_Move_Semantics_and_Value_Categories/Use_stdforward_like_C++23_for_forwarding_with_ownership_propagation.md)
- [Use std::move_only_function (C++23) for Non-Copyable Callable Wrappers](04_Move_Semantics_and_Value_Categories/Use_stdmove_only_function_C++23_for_non-copyable_callable_wrappers.md)

### Templates & Generic Programming

- [Know the Curiously Recurring Template Pattern (CRTP) and Its Uses](05_Templates_and_Generic_Programming/Know_the_Curiously_Recurring_Template_Pattern_CRTP_and_its_uses.md)
- [Use `std::common_type` to Deduce the Common Type of a Set of Types](05_Templates_and_Generic_Programming/Use_stdcommon_type_to_deduce_the_common_type_of_a_set_of_types.md)

### Compile-Time Programming

- [Understand How to Use `if consteval` (C++23) to Branch on Constant Evaluation Context](06_Compile_Time_Programming/Understand_how_to_use_if_consteval_C++23_to_branch_on_constant_evaluation_contex.md)
- [Understand immediate-escalating consteval functions (C++23)](06_Compile_Time_Programming/Understand_immediate-escalating_consteval_functions_C++23.md)

### Standard Library — Containers

- [Understand flat_map and flat_set (C++23) and when they beat std::map](07_Standard_Library_Containers/Understand_flat_map_and_flat_set_C++23_and_when_they_beat_stdmap.md)
- [Understand std::basic_string::resize_and_overwrite (C++23)](07_Standard_Library_Containers/Understand_stdstdbasic_string_resize_and_overwrite_Cpp23.md)
- [Use std::mdspan layouts for stride-based memory access patterns](07_Standard_Library_Containers/Use_stdmdspan_layouts_for_stride-based_memory_access_patterns.md)
- [Use std::string's starts_with, ends_with, and contains (C++20/23)](07_Standard_Library_Containers/Use_stdstrings_starts_with_ends_with_and_contains_C++2023.md)

### Standard Library - Algorithms

- [Use std::ranges::chunk_by (C++23) to group consecutive elements by predicate](08_Standard_Library_Algorithms/Use_stdrangeschunk_by_C++23_to_group_consecutive_elements_by_predicate.md)
- [Use std::ranges::contains (C++23) for readable element search](08_Standard_Library_Algorithms/Use_stdrangescontains_C++23_for_readable_element_search.md)
- [Use std::ranges::find_last and find_last_if (C++23)](08_Standard_Library_Algorithms/Use_stdrangesfind_last_and_find_last_if_C++23.md)
- [Use std::ranges::fold_left and fold_right (C++23)](08_Standard_Library_Algorithms/Use_stdrangesfold_left_and_fold_right_C++23.md)
- [Use std::ranges::starts_with and ends_with (C++23) for range prefix/suffix checks](08_Standard_Library_Algorithms/Use_stdrangesstarts_with_and_ends_with_C++23_for_range_prefixsuffix_checks.md)
- [Use std::ranges::to for materializing views into containers (C++23)](08_Standard_Library_Algorithms/Use_stdrangesto_for_materializing_views_into_containers_C++23.md)
- [Use std::ranges::views::zip and views::enumerate (C++23)](08_Standard_Library_Algorithms/Use_stdrangesviewszip_and_viewsenumerate_C++23.md)
- [Use std::ranges::zip_transform (C++23) for element-wise operations on multiple ranges](08_Standard_Library_Algorithms/Use_stdrangeszip_transform_C++23_for_element-wise_operations_on_multiple_ranges.md)

### Standard Library — Utilities

- [Know std::function and its performance characteristics](09_Standard_Library_Utilities/Know_stdfunction_and_its_performance_characteristics.md)
- [Use std::byteswap (C++23) and std::endian for portable endianness handling](09_Standard_Library_Utilities/Use_stdbyteswap_C++23_and_stdendian_for_portable_endianness_handling.md)
- [Use std::expected vs std::optional decision matrix](09_Standard_Library_Utilities/Use_stdstdexpected_vs_stdstdoptional_decision_matrix.md)
- [Use std::generator (C++23) as a standard coroutine range](09_Standard_Library_Utilities/Use_stdgenerator_C++23_as_a_standard_coroutine_range.md)
- [Use std::mdspan (C++23) for multi-dimensional array views](09_Standard_Library_Utilities/Use_stdmdspan_C++23_for_multi-dimensional_array_views.md)
- [Use std::optional monadic operations: transform, and_then, or_else (C++23)](09_Standard_Library_Utilities/Use_stdoptional_monadic_operations_transform_and_then_or_else_C++23.md)
- [Use std::print and std::println (C++23) for formatted output](09_Standard_Library_Utilities/Use_stdprint_and_stdprintln_C++23_for_formatted_output.md)
- [Use std::spanstream (C++23) for in-memory I/O on raw buffers](09_Standard_Library_Utilities/Use_stdspanstream_C++23_for_in-memory_IO_on_raw_buffers.md)
- [Use std::stacktrace (C++23) for diagnostic stack capture](09_Standard_Library_Utilities/Use_stdstacktrace_C++23_for_diagnostic_stack_capture.md)
- [Use std::views::as_const (C++23) to create const views of mutable ranges](09_Standard_Library_Utilities/Use_stdviewsas_const_C++23_to_create_const_views_of_mutable_ranges.md)

### Concurrency & Parallelism

- [Combine Coroutines with `std::execution` for Structured Async Concurrency](10_Concurrency_and_Parallelism/Combine_coroutines_with_stdexecution_for_structured_async_concurrency.md)
- [Use std::atomic for lock-free operations on simple types](10_Concurrency_and_Parallelism/Use_stdatomic_for_lock-free_operations_on_simple_types.md)

### Error Handling

- [Design Error Hierarchies with Error Domains for Large Codebases](11_Error_Handling/Design_error_hierarchies_with_error_domains_for_large_codebases.md)
- [Design Structured Error Propagation Across Library Boundaries](11_Error_Handling/Design_structured_error_propagation_across_library_boundaries.md)
- [Know std::expected vs Boost.Outcome vs Boost.LEAF comparison](11_Error_Handling/Know_stdstdexpected_vs_Boost.Outcome_vs_Boost.LEAF_comparison.md)
- [Know when to use exceptions vs error codes vs std::expected](11_Error_Handling/Know_when_to_use_exceptions_vs_error_codes_vs_stdexpected.md)
- [Understand the Herb Sutter deterministic exceptions proposal and its alternatives](11_Error_Handling/Understand_the_Herb_Sutter_deterministic_exceptions_proposal_and_its_alternative.md)
- [Use std::expected monadic operations: transform, and_then, or_else](11_Error_Handling/Use_stdexpected_monadic_operations_transform_and_then_or_else.md)

### Modern OOP Patterns

- [Apply the Builder pattern using method chaining and C++ return *this idiom](12_Modern_OOP_Patterns/Apply_the_Builder_pattern_using_method_chaining_and_C++_return_this_idiom.md)
- [Use deducing-this (explicit object parameter, C++23) for CRTP without templates](12_Modern_OOP_Patterns/Use_deducing-this_explicit_object_parameter_C++23_for_CRTP_without_templates.md)

### Lambda & Functional

- [Know static lambdas (C++23) and when they enable optimizations](13_Lambda_and_Functional/Know_static_lambdas_Cpp23_and_when_they_enable_optimizations.md)
- [Use std::ranges::views::adjacent and adjacent_transform (C++23)](13_Lambda_and_Functional/Use_stdrangesviewsadjacent_and_adjacent_transform_C++23.md)
- [Write a trampoline for mutual recursion between lambdas without std::function](13_Lambda_and_Functional/Write_a_trampoline_for_mutual_recursion_between_lambdas_without_stdfunction.md)
- [Write recursive lambdas using deducing-this (C++23)](13_Lambda_and_Functional/Write_recursive_lambdas_using_deducing-this_C++23.md)

### Ranges (C++20)

- [Use range adaptors: filter, transform, take, drop, and their composition](14_Ranges_Cpp20/Use_range_adaptors_filter_transform_take_drop_and_their_composition.md)
- [Use views::as_rvalue (C++23) to move elements from a range](14_Ranges_Cpp20/Use_viewsas_rvalue_C++23_to_move_elements_from_a_range.md)
- [Use views::cartesian_product (C++23) for Cartesian product of ranges](14_Ranges_Cpp20/Use_viewscartesian_product_C++23_for_Cartesian_product_of_ranges.md)
- [Use views::chunk and views::slide for windowed processing (C++23)](14_Ranges_Cpp20/Use_viewschunk_and_viewsslide_for_windowed_processing_C++23.md)
- [Use views::iota, views::repeat, and other generating views](14_Ranges_Cpp20/Use_viewsiota_viewsrepeat_and_other_generating_views.md)
- [Use views::join and views::join_with for flattening nested ranges](14_Ranges_Cpp20/Use_viewsjoin_and_viewsjoin_with_for_flattening_nested_ranges.md)
- [Use views::repeat (C++23) and build a cycle view for infinite repeating ranges](14_Ranges_Cpp20/Use_viewsrepeat_and_viewscycle_C++26_for_infinite_repeating_ranges.md)
- [Use views::stride (C++23) to sample every Nth element of a range](14_Ranges_Cpp20/Use_viewsstride_C++23_to_sample_every_Nth_element_of_a_range.md)
- [Write custom views using view_interface and range adaptors](14_Ranges_Cpp20/Write_custom_views_using_view_interface_and_range_adaptors.md)

### Modules & Build (C++20)

- [Understand C++20 modules and how they replace header files](15_Modules_and_Build_Cpp20/Understand_C++20_modules_and_how_they_replace_header_files.md)
- [Use import std; (C++23) standard library modules](15_Modules_and_Build_Cpp20/Use_import_std_C++23_standard_library_modules.md)

### Coroutines (C++20)

- [Handle Errors in Coroutines with co_await and std::expected](16_Coroutines_Cpp20/Handle_errors_in_coroutines_with_co_await_and_stdexpected.md)

### Best Practices & Idioms

- [Recognize deprecated and removed features when reading older code](17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md)
- [Use [[assume(expr)]] (C++23) to communicate assumptions to the optimizer](17_Best_Practices_and_Idioms/Use_assumeexpr_C++23_to_communicate_assumptions_to_the_optimizer.md)

### Tooling & Debugging

- [Use gdb pretty-printers for STL types](18_Tooling_and_Debugging/Use_gdb_pretty-printers_for_STL_types.md)
- [Use perf flamegraphs for visual CPU profiling](18_Tooling_and_Debugging/Use_perf_flamegraphs_for_visual_CPU_profiling.md)

### Performance & CPU Architecture

- [Apply struct packing and padding to minimize memory footprint](21_Performance_and_CPU_Architecture/Apply_struct_packing_and_padding_to_minimize_memory_footprint.md)

### Networking & I/O

- [Integrate TLS into C++ Networking with OpenSSL and Botan](22_Networking_and_IO/Integrate_TLS_into_C++_networking_with_OpenSSL_and_Botan.md)

### Safety & Security

- [Understand and prevent buffer overflow vulnerabilities in C++ code](23_Safety_and_Security/Understand_and_prevent_buffer_overflow_vulnerabilities_in_C++_code.md)

### Design Patterns - Modern Takes

- [Design a multi-stage std::expected pipeline architecture](25_Design_Patterns_Modern_Takes/Design_a_multi-stage_stdexpected_pipeline_architecture.md)
- [Use the Interpreter pattern with std::variant for an expression tree](25_Design_Patterns_Modern_Takes/Use_the_Interpreter_pattern_with_stdvariant_for_an_expression_tree.md)

### Standard Library — New in C++23/26

- [Understand Compile-Time Format Checking with `std::basic_format_string`](26_Standard_Library_New_Cpp23_26/Understand_compile-time_format_checking_with_stdbasic_format_string.md)
- [Use `std::to_underlying` (C++23) for Safe Enum-to-Integer Conversion](26_Standard_Library_New_Cpp23_26/Use_stdto_underlying_C++23_for_safe_enum_to_integer_conversion.md)
- [Use `std::unreachable()` (C++23) to Mark Impossible Code Paths](26_Standard_Library_New_Cpp23_26/Use_stdunreachable_C++23_to_mark_impossible_code_paths.md)
- [Use Formatted Ranges Output with `std::format` (C++23)](26_Standard_Library_New_Cpp23_26/Use_formatted_ranges_output_with_stdformat_C++23.md)
- [Use std::flat_map and flat_set in depth: construction, merge, and extract](26_Standard_Library_New_Cpp23_26/Use_stdflat_map_and_flat_set_in_depth_construction_merge_and_extract.md)

### AI-Assisted C++ Development

- [Use AI assistants for learning new C++ features with interactive examples](32_AI_Assisted_Development/Use_AI_assistants_for_learning_new_C++_features_with_interactive_examples.md)

### Embedded & Constrained Systems

- [Know MISRA C++ and AUTOSAR C++ Coding Standards](33_Embedded_and_Constrained_Systems/Know_MISRA_C++_and_AUTOSAR_C++_coding_standards.md)
- [Understand Freestanding vs Hosted C++ Implementations](33_Embedded_and_Constrained_Systems/Understand_freestanding_vs_hosted_C++_implementations.md)
- [Write Bare-Metal Startup Code and Linker Scripts for C++](33_Embedded_and_Constrained_Systems/Write_bare-metal_startup_code_and_linker_scripts_for_C++.md)

### Undefined Behavior Deep Dive

- [Distinguish Implementation-Defined, Unspecified, and Undefined Behavior](35_Undefined_Behavior_Deep_Dive/Distinguish_implementation-defined_unspecified_and_undefined_behavior.md)
- [Identify Common UB in Multi-Threaded Code Beyond Data Races](35_Undefined_Behavior_Deep_Dive/Identify_common_UB_in_multi-threaded_code_beyond_data_races.md)
- [Know the Complete Catalog of Undefined Behavior in C++](35_Undefined_Behavior_Deep_Dive/Know_the_complete_catalog_of_undefined_behavior_in_C++.md)
- [Know Union Type-Punning Rules and C vs C++ Differences](35_Undefined_Behavior_Deep_Dive/Know_union_type-punning_rules_and_C_vs_C++_differences.md)
- [Understand How Compilers Exploit UB for Optimization](35_Undefined_Behavior_Deep_Dive/Understand_how_compilers_exploit_UB_for_optimization.md)
- [Understand Pointer Provenance and std::launder](35_Undefined_Behavior_Deep_Dive/Understand_pointer_provenance_and_stdlaunder.md)

### Cross-Platform Development

- [Handle Endianness Detection and Byte Swapping Portably](36_Cross_Platform_Development/Handle_endianness_detection_and_byte_swapping_portably.md)

### Low Latency & Real-Time C++

- [Choose Between Busy-Spin and Sleep-Based Waiting](38_Low_Latency_and_Real_Time/Choose_between_busy-spin_and_sleep-based_waiting.md)
- [Design Lock-Free and Wait-Free Data Structures](38_Low_Latency_and_Real_Time/Design_lock-free_and_wait-free_data_structures.md)
- [Eliminate Virtual Dispatch in Hot Paths with Compile-Time Dispatch](38_Low_Latency_and_Real_Time/Eliminate_virtual_dispatch_in_hot_paths_with_compile-time_dispatch.md)

### Serialization & Data Formats

- [Handle endianness and alignment in cross-platform binary formats](39_Serialization_and_Data_Formats/Handle_endianness_and_alignment_in_cross-platform_binary_formats.md)
- [Use std::bit_cast and std::start_lifetime_as for safe binary parsing](39_Serialization_and_Data_Formats/Use_stdstdbit_cast_and_stdstdstart_lifetime_as_for_safe_binary_parsing.md)
- [Use std::spanstream and memory buffers for in-memory serialization](39_Serialization_and_Data_Formats/Use_stdstdspanstream_and_memory_buffers_for_in-memory_serialization.md)

### API & Library Design

- [Provide customization points via ADL, tag_invoke, or CPO patterns](40_API_and_Library_Design/Provide_customization_points_via_ADL_tag_invoke_or_CPO_patterns.md)

### Functional Programming Patterns in C++

- [Implement railway-oriented programming for error handling](42_Functional_Programming_Patterns/Implement_railway-oriented_programming_for_error_handling.md)
- [Use std::views pipeline as a functional transformation chain](42_Functional_Programming_Patterns/Use_stdstdviews_pipeline_as_a_functional_transformation_chain.md)

### Numerics & Floating Point

- [Use `<stdfloat>` extended floating-point types (C++23)](43_Numerics_and_Floating_Point/Use_stdfloat_extended_floating-point_types_C++23.md)

### Text, Strings & Unicode

- [Build strings efficiently with format_to, reserve, and append](44_Text_Strings_and_Unicode/Build_strings_efficiently_with_format_to_reserve_and_append.md)
- [Write custom std::formatter specializations for your own types](44_Text_Strings_and_Unicode/Write_custom_stdformatter_specializations_for_your_own_types.md)

### Projects

- [Build a grep-like tool, part 1: parse arguments and report errors with std::expected](47_Projects/Build_a_grep-like_tool_part_1_parse_arguments_and_report_errors_with_stdexpected.md)
- [Build a JSON library, part 2: parse with recursive descent and precise errors](47_Projects/Build_a_JSON_library_part_2_parse_with_recursive_descent_and_precise_errors.md)
- [Build a JSON library, part 3: serialize, round-trip numbers, and fuzz the parser](47_Projects/Build_a_JSON_library_part_3_serialize_round-trip_numbers_and_fuzz_the_parser.md)

### Modernizing Legacy Code

- [Migrate error codes and out-parameters to `std::expected` while old callers keep compiling](48_Modernizing_Legacy_Code/Migrate_error_codes_and_out-parameters_to_stdexpected_while_old_callers_keep_compiling.md)
- [Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md)
- [Move from `printf` and stream manipulators to `std::format` and `std::print`](48_Modernizing_Legacy_Code/Move_from_printf_and_stream_manipulators_to_stdformat_and_stdprint.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
- [Replace owning raw pointers with `std::unique_ptr` without a big-bang rewrite](48_Modernizing_Legacy_Code/Replace_owning_raw_pointers_with_stdunique_ptr_without_a_big-bang_rewrite.md)

### Algorithms and Data Structures

- [Order dependencies with topological sort and report cycles](49_Algorithms_and_Data_Structures/Order_dependencies_with_topological_sort_and_report_cycles.md)

## C++20

### Core Language Fundamentals

- [Know how integer promotion and usual arithmetic conversions work](01_Core_Language_Fundamentals/Know_how_integer_promotion_and_usual_arithmetic_conversions_work.md)
- [Know how operator overloading rules constrain which operators can be overloaded](01_Core_Language_Fundamentals/Know_how_operator_overloading_rules_constrain_which_operators_can_be_overloaded.md)
- [Know the initialization order of global and static local variables](01_Core_Language_Fundamentals/Know_the_initialization_order_of_global_and_static_local_variables.md)
- [Know the rules for [[no_unique_address]] and its effect on class layout](01_Core_Language_Fundamentals/Know_the_rules_for_no_unique_address_and_its_effect_on_class_layout.md)
- [Know the rules for default arguments, and why overrides don't change them](01_Core_Language_Fundamentals/Know_the_rules_for_default_arguments_and_why_overrides_dont_change_them.md)
- [Master the rules of aggregate initialization](01_Core_Language_Fundamentals/Master_the_rules_of_aggregate_initialization.md)
- [Organize code with namespaces: unnamed, inline, nested, and aliases](01_Core_Language_Fundamentals/Organize_code_with_namespaces_unnamed_inline_nested_and_aliases.md)
- [Understand aggregate CTAD and its interaction with designated initializers](01_Core_Language_Fundamentals/Understand_aggregate_CTAD_and_its_interaction_with_designated_initializers.md)
- [Understand bit fields and their portability constraints](01_Core_Language_Fundamentals/Understand_bit_fields_and_their_portability_constraints.md)
- [Understand constinit (C++20) to guarantee static initialization](01_Core_Language_Fundamentals/Understand_constinit_C++20_to_guarantee_static_initialization.md)
- [Understand explicit constructor and conversion operators](01_Core_Language_Fundamentals/Understand_explicit_constructor_and_conversion_operators.md)
- [Understand linkage: internal, external, no linkage, and module linkage](01_Core_Language_Fundamentals/Understand_linkage_internal_external_no_linkage_and_module_linkage.md)
- [Understand two-phase name lookup in templates](01_Core_Language_Fundamentals/Understand_two-phase_name_lookup_in_templates.md)
- [Use pointers to data members and member functions](01_Core_Language_Fundamentals/Use_pointers_to_data_members_and_member_functions.md)
- [Use string literals correctly: raw strings, char8_t, UTF-8, and string_view](01_Core_Language_Fundamentals/Use_string_literals_correctly_raw_strings_char8_t_UTF-8_and_string_view.md)

### Type System & Deduction

- [Know the standard type traits and how to use them in template constraints](02_Type_System_and_Deduction/Know_the_standard_type_traits_and_how_to_use_them_in_template_constraints.md)
- [Understand `std::common_reference` and Its Role in Ranges](02_Type_System_and_Deduction/Understand_stdcommon_reference_and_its_role_in_ranges.md)
- [Understand Concepts (C++20) as named type constraints](02_Type_System_and_Deduction/Understand_Concepts_C++20_as_named_type_constraints.md)
- [Understand CTAD Deduction Guides for User-Defined Class Templates](02_Type_System_and_Deduction/Understand_CTAD_deduction_guides_for_user-defined_class_templates.md)
- [Understand the Concepts Standard Library: `std::regular`, `std::semiregular`, `std::copyable`](02_Type_System_and_Deduction/Understand_the_Concepts_standard_library_stdregular_stdsemiregular_stdcopyable.md)
- [Understand the Difference Between `std::decay` and `std::remove_reference`](02_Type_System_and_Deduction/Understand_the_difference_between_stddecay_and_stdremove_reference.md)
- [Use `std::convertible_to` and `std::constructible_from` Concepts](02_Type_System_and_Deduction/Use_stdconvertible_to_and_stdconstructible_from_concepts.md)
- [Use `std::span` with Static Extent for Compile-Time Size Checking](02_Type_System_and_Deduction/Use_stdspan_with_static_extent_for_compile-time_size_checking.md)
- [Use `std::type_identity` to Prevent Deduction in Template Arguments](02_Type_System_and_Deduction/Use_stdtype_identity_to_prevent_deduction_in_template_arguments.md)

### Memory & Ownership

- [Know out-of-line allocation strategies for coroutine frames](03_Memory_and_Ownership/Know_out-of-line_allocation_strategies_for_coroutine_frames.md)
- [Understand object lifetime and the four storage durations](03_Memory_and_Ownership/Understand_object_lifetime_and_the_four_storage_durations.md)
- [Use std::assume_aligned (C++20) to Inform the Optimizer of Pointer Alignment](03_Memory_and_Ownership/Use_stdassume_aligned_C++20_to_inform_the_optimizer_of_pointer_alignment.md)
- [Use std::make_shared_for_overwrite and std::make_unique_for_overwrite (C++20)](03_Memory_and_Ownership/Use_stdstdmake_shared_for_overwrite_and_stdstdmake_unique_for_overwrite_Cpp20.md)
- [Use std::span (C++20) to Pass Non-Owning Views to Contiguous Memory](03_Memory_and_Ownership/Use_stdspan_C++20_to_pass_non-owning_views_to_contiguous_memory.md)

### Move Semantics & Value Categories

- [Understand Forwarding References vs Rvalue References Syntactically](04_Move_Semantics_and_Value_Categories/Understand_forwarding_references_vs_rvalue_references_syntactically.md)

### Templates & Generic Programming

- [Understand Class Template Specialization for Traits (Detection Idiom)](05_Templates_and_Generic_Programming/Understand_class_template_specialization_for_traits_detection_idiom.md)
- [Understand Concept Subsumption and Overload Ordering](05_Templates_and_Generic_Programming/Understand_concept_subsumption_and_overload_ordering.md)
- [Understand How to Detect Whether a Type Is a Specialization of a Template](05_Templates_and_Generic_Programming/Understand_how_to_detect_whether_a_type_is_a_specialization_of_a_template.md)
- [Understand SFINAE and Know When to Replace It with Concepts](05_Templates_and_Generic_Programming/Understand_SFINAE_and_know_when_to_replace_it_with_Concepts.md)
- [Understand Template Argument Substitution Order and Its Effect on Errors](05_Templates_and_Generic_Programming/Understand_template_argument_substitution_order_and_its_effect_on_errors.md)
- [Use `std::type_traits` to Build a Generic JSON Serializer](05_Templates_and_Generic_Programming/Use_stdtype_traits_to_build_a_generic_JSON_serializer.md)
- [Use Abbreviated Function Templates with `auto` Parameters (C++20)](05_Templates_and_Generic_Programming/Use_abbreviated_function_templates_with_auto_parameters_C++20.md)
- [Use Concepts to Constrain Return Types, Not Just Parameters](05_Templates_and_Generic_Programming/Use_concepts_to_constrain_return_types_and_not_just_parameters.md)
- [Use Non-Type Template Parameters (NTTPs) Including Class Types (C++20)](05_Templates_and_Generic_Programming/Use_non-type_template_parameters_NTTPs_including_class_types_C++20.md)

### Compile-Time Programming

- [Know constexpr exception support status and workarounds](06_Compile_Time_Programming/Know_constexpr_exception_support_status_and_workarounds.md)
- [Understand `requires` Expressions and the `requires` Clause (C++20)](06_Compile_Time_Programming/Understand_requires_expressions_and_the_requires_clause_C++20.md)
- [Understand How to Use `if consteval` (C++23) to Branch on Constant Evaluation Context](06_Compile_Time_Programming/Understand_how_to_use_if_consteval_C++23_to_branch_on_constant_evaluation_contex.md)
- [Understand immediate-escalating consteval functions (C++23)](06_Compile_Time_Programming/Understand_immediate-escalating_consteval_functions_C++23.md)
- [Use `__cpp_*` Feature Test Macros to Detect Standard Library Features](06_Compile_Time_Programming/Use___cpp__feature_test_macros_to_detect_standard_library_features.md)
- [Use `consteval` for Functions That Must Only Run at Compile Time (C++20)](06_Compile_Time_Programming/Use_consteval_for_functions_that_must_only_run_at_compile_time_C++20.md)
- [Use `constexpr` Containers and Algorithms (C++20)](06_Compile_Time_Programming/Use_constexpr_containers_and_algorithms_C++20.md)
- [Use `std::bit_width`, `std::countl_zero`, and Other Bit Utilities (C++20)](06_Compile_Time_Programming/Use_stdbit_width_stdcountl_zero_and_other_bit_utilities_C++20.md)
- [Use `std::is_constant_evaluated` (C++20) for Dual Compile/Runtime Paths](06_Compile_Time_Programming/Use_stdis_constant_evaluated_C++20_for_dual_compileruntime_paths.md)
- [Use `std::to_array` (C++20) to Deduce Array Size from Initializer](06_Compile_Time_Programming/Use_stdto_array_C++20_to_deduce_array_size_from_initializer.md)
- [Use constexpr dynamic memory allocation with transient allocation (C++20)](06_Compile_Time_Programming/Use_constexpr_dynamic_memory_allocation_with_transient_allocation_Cpp20.md)
- [Write `constexpr` Functions That Work Both at Compile Time and Runtime](06_Compile_Time_Programming/Write_constexpr_functions_that_work_both_at_compile_time_and_runtime.md)
- [Write a Compile-Time Prime Sieve as a `constexpr std::array`](06_Compile_Time_Programming/Write_a_compile-time_prime_sieve_as_a_constexpr_stdarray.md)
- [Write a Compile-Time String Parser Using `consteval`](06_Compile_Time_Programming/Write_a_compile-time_string_parser_using_consteval.md)
- [Write Compile-Time Hash Maps Using `constexpr` Arrays (Perfect Hashing)](06_Compile_Time_Programming/Write_compile-time_hash_maps_using_constexpr_arrays_perfect_hashing.md)

### Standard Library — Containers

- [Implement a custom container satisfying std::ranges::range](07_Standard_Library_Containers/Implement_a_custom_container_satisfying_stdstdrangesstdrange.md)
- [Know how to implement a custom iterator satisfying std::random_access_iterator](07_Standard_Library_Containers/Know_how_to_implement_a_custom_iterator_satisfying_stdrandom_access_iterator.md)
- [Use heterogeneous lookup in unordered containers (C++20)](07_Standard_Library_Containers/Use_heterogeneous_lookup_in_unordered_containers_C++20.md)
- [Use std::array for fixed-size stack-allocated arrays](07_Standard_Library_Containers/Use_stdarray_for_fixed-size_stack-allocated_arrays.md)
- [Use std::string's starts_with, ends_with, and contains (C++20/23)](07_Standard_Library_Containers/Use_stdstrings_starts_with_ends_with_and_contains_C++2023.md)

### Standard Library - Algorithms

- [Use binary search algorithms on sorted ranges](08_Standard_Library_Algorithms/Use_binary_search_algorithms_on_sorted_ranges.md)
- [Use erase-remove idiom and the erase_if free functions (C++20)](08_Standard_Library_Algorithms/Use_erase-remove_idiom_and_the_erase_if_free_functions_C++20.md)
- [Use std::iota for filling ranges with sequentially increasing values](08_Standard_Library_Algorithms/Use_stdiota_for_filling_ranges_with_sequentially_increasing_values.md)
- [Use std::shift_left and std::shift_right (C++20)](08_Standard_Library_Algorithms/Use_stdshift_left_and_stdshift_right_C++20.md)
- [Use std::transform with output iterator adaptors](08_Standard_Library_Algorithms/Use_stdtransform_with_output_iterator_adaptors.md)
- [Use std::transform, std::for_each, and std::generate correctly](08_Standard_Library_Algorithms/Use_stdtransform_stdfor_each_and_stdgenerate_correctly.md)
- [Use std::transform_reduce for parallel map-reduce operations](08_Standard_Library_Algorithms/Use_stdtransform_reduce_for_parallel_map-reduce_operations.md)

### Standard Library — Utilities

- [Use std::bit_cast (C++20) for safe type punning](09_Standard_Library_Utilities/Use_stdbit_cast_C++20_for_safe_type_punning.md)
- [Use std::bit_floor and bit_ceil (C++20) for power-of-two alignment](09_Standard_Library_Utilities/Use_stdbit_floor_and_bit_ceil_C++20_for_power-of-two_alignment.md)
- [Use std::byteswap (C++23) and std::endian for portable endianness handling](09_Standard_Library_Utilities/Use_stdbyteswap_C++23_and_stdendian_for_portable_endianness_handling.md)
- [Use std::chrono calendar and timezone features (C++20)](09_Standard_Library_Utilities/Use_stdstdchrono_calendar_and_timezone_features_Cpp20.md)
- [Use std::chrono for time measurement and duration arithmetic](09_Standard_Library_Utilities/Use_stdchrono_for_time_measurement_and_duration_arithmetic.md)
- [Use std::format (C++20) for type-safe string formatting](09_Standard_Library_Utilities/Use_stdformat_C++20_for_type-safe_string_formatting.md)
- [Use std::midpoint and std::lerp for safe numeric interpolation](09_Standard_Library_Utilities/Use_stdmidpoint_and_stdlerp_for_safe_numeric_interpolation.md)
- [Use std::source_location (C++20) for zero-overhead logging metadata](09_Standard_Library_Utilities/Use_stdsource_location_C++20_for_zero-overhead_logging_metadata.md)
- [Use std::ssize (C++20) to get a signed size from a container](09_Standard_Library_Utilities/Use_stdssize_C++20_to_get_a_signed_size_from_a_container.md)
- [Use std::strong_ordering, weak_ordering, partial_ordering as <=> return types](09_Standard_Library_Utilities/Use_stdstrong_ordering_weak_ordering_partial_ordering_as_return_types.md)
- [Use std::views::keys and views::values to iterate map keys or values](09_Standard_Library_Utilities/Use_stdviewskeys_and_viewsvalues_to_iterate_map_keys_or_values.md)

### Concurrency & Parallelism

- [Combine Coroutines with `std::execution` for Structured Async Concurrency](10_Concurrency_and_Parallelism/Combine_coroutines_with_stdexecution_for_structured_async_concurrency.md)
- [Compare async patterns: callbacks vs futures vs coroutines vs senders/receivers](10_Concurrency_and_Parallelism/Compare_async_patterns_callbacks_vs_futures_vs_coroutines_vs_senders-receivers.md)
- [Implement a producer-consumer queue with backpressure using counting_semaphore](10_Concurrency_and_Parallelism/Implement_a_producer-consumer_queue_with_backpressure_using_counting_semaphore.md)
- [Understand coroutine-based concurrency vs thread-based concurrency](10_Concurrency_and_Parallelism/Understand_coroutine-based_concurrency_vs_thread-based_concurrency.md)
- [Understand the cooperative cancellation model of std::stop_token](10_Concurrency_and_Parallelism/Understand_the_cooperative_cancellation_model_of_stdstop_token.md)
- [Use `std::atomic<std::shared_ptr<T>>` (C++20) for safe concurrent pointer updates](10_Concurrency_and_Parallelism/Use_stdatomicstdshared_ptrT_C++20_for_safe_concurrent_pointer_updates.md)
- [Use `std::osyncstream` (C++20) for Synchronized Output Without Interleaving](10_Concurrency_and_Parallelism/Use_stdosyncstream_C++20_for_synchronized_output_without_interleaving.md)
- [Use std::async with a thread pool pattern for task parallelism](10_Concurrency_and_Parallelism/Use_stdasync_with_a_thread_pool_pattern_for_task_parallelism.md)
- [Use std::atomic for lock-free operations on simple types](10_Concurrency_and_Parallelism/Use_stdatomic_for_lock-free_operations_on_simple_types.md)
- [Use std::atomic::wait and notify for efficient waiting (C++20)](10_Concurrency_and_Parallelism/Use_stdatomicwait_and_notify_for_efficient_waiting_C++20.md)
- [Use std::atomic_flag as the simplest lock-free primitive](10_Concurrency_and_Parallelism/Use_stdatomic_flag_as_the_simplest_lock-free_primitive.md)
- [Use std::atomic_ref for atomic access to non-atomic objects (C++20)](10_Concurrency_and_Parallelism/Use_stdatomic_ref_for_atomic_access_to_non-atomic_objects_C++20.md)
- [Use std::counting_semaphore and std::binary_semaphore (C++20)](10_Concurrency_and_Parallelism/Use_stdcounting_semaphore_and_stdbinary_semaphore_C++20.md)
- [Use std::jthread and stop tokens (C++20) for cooperative cancellation](10_Concurrency_and_Parallelism/Use_stdjthread_and_stop_tokens_C++20_for_cooperative_cancellation.md)
- [Use std::latch and std::barrier (C++20) for thread synchronization points](10_Concurrency_and_Parallelism/Use_stdlatch_and_stdbarrier_C++20_for_thread_synchronization_points.md)

### Error Handling

- [Handle errors across coroutine boundaries correctly](11_Error_Handling/Handle_errors_across_coroutine_boundaries_correctly.md)

### Modern OOP Patterns

- [Apply the Builder pattern using method chaining and C++ return *this idiom](12_Modern_OOP_Patterns/Apply_the_Builder_pattern_using_method_chaining_and_C++_return_this_idiom.md)
- [Apply the Liskov Substitution Principle and verify it in code](12_Modern_OOP_Patterns/Apply_the_Liskov_Substitution_Principle_and_verify_it_in_code.md)
- [Apply the type-erasure pattern using virtual tables and concepts](12_Modern_OOP_Patterns/Apply_the_type-erasure_pattern_using_virtual_tables_and_concepts.md)
- [Understand C++20 comparison rewriting: reversed and synthesized candidates](12_Modern_OOP_Patterns/Understand_C++20_comparison_rewriting_reversed_and_synthesized_candidates.md)
- [Understand interface segregation: prefer small focused interfaces](12_Modern_OOP_Patterns/Understand_interface_segregation_prefer_small_focused_interfaces.md)
- [Understand three-way comparison operator <=> (C++20)](12_Modern_OOP_Patterns/Understand_three-way_comparison_operator_C++20.md)
- [Use concepts to model behavioral requirements for template parameters](12_Modern_OOP_Patterns/Use_concepts_to_model_behavioral_requirements_for_template_parameters.md)
- [Use mixins through CRTP or inheritance to compose behavior](12_Modern_OOP_Patterns/Use_mixins_through_CRTP_or_inheritance_to_compose_behavior.md)

### Lambda & Functional

- [Understand lambda captures in coroutines and lifetime pitfalls](13_Lambda_and_Functional/Understand_lambda_captures_in_coroutines_and_lifetime_pitfalls.md)
- [Understand template lambdas (C++20) with explicit template parameter lists](13_Lambda_and_Functional/Understand_template_lambdas_C++20_with_explicit_template_parameter_lists.md)
- [Understand the closure type's special member functions](13_Lambda_and_Functional/Understand_the_closure_types_special_member_functions.md)
- [Use pack expansion in lambda init-captures (C++20)](13_Lambda_and_Functional/Use_pack_expansion_in_lambda_init-captures_Cpp20.md)
- [Use std::bind_front (C++20) for partial application](13_Lambda_and_Functional/Use_stdbind_front_C++20_for_partial_application.md)
- [Write higher-order functions that compose predicates](13_Lambda_and_Functional/Write_higher-order_functions_that_compose_predicates.md)
- [Write point-free style function composition using higher-order functions](13_Lambda_and_Functional/Write_point-free_style_function_composition_using_higher-order_functions.md)

### Ranges (C++20)

- [Understand range algorithms' structured return types](14_Ranges_Cpp20/Understand_range_algorithms_structured_return_types.md)
- [Understand sentinels and the split between begin/end types in ranges](14_Ranges_Cpp20/Understand_sentinels_and_the_split_between_beginend_types_in_ranges.md)
- [Understand the difference between range categories: contiguous, random-access, bidirectional, forward, input](14_Ranges_Cpp20/Understand_the_difference_between_range_categories_contiguous_random-access_bidi.md)
- [Understand the ranges concept hierarchy: range, view, viewable_range](14_Ranges_Cpp20/Understand_the_ranges_concept_hierarchy_range_view_viewable_range.md)
- [Use range adaptors: filter, transform, take, drop, and their composition](14_Ranges_Cpp20/Use_range_adaptors_filter_transform_take_drop_and_their_composition.md)
- [Use range algorithms instead of iterator-pair algorithms](14_Ranges_Cpp20/Use_range_algorithms_instead_of_iterator-pair_algorithms.md)
- [Use std::ranges::subrange for explicit iterator-sentinel pairs](14_Ranges_Cpp20/Use_stdrangessubrange_for_explicit_iterator-sentinel_pairs.md)
- [Use views::flat_map (transform + join) to flatmap ranges without intermediates](14_Ranges_Cpp20/Use_viewsflat_map_transform_+_join_to_flatmap_ranges_without_intermediates.md)
- [Use views::iota, views::repeat, and other generating views](14_Ranges_Cpp20/Use_viewsiota_viewsrepeat_and_other_generating_views.md)
- [Use views::join and views::join_with for flattening nested ranges](14_Ranges_Cpp20/Use_viewsjoin_and_viewsjoin_with_for_flattening_nested_ranges.md)
- [Use views::reverse for lazy bidirectional reversal](14_Ranges_Cpp20/Use_viewsreverse_for_lazy_bidirectional_reversal.md)
- [Use views::split for tokenizing ranges lazily](14_Ranges_Cpp20/Use_viewssplit_for_tokenizing_ranges_lazily.md)
- [Use views::transform with projection to avoid boilerplate lambdas](14_Ranges_Cpp20/Use_viewstransform_with_projection_to_avoid_boilerplate_lambdas.md)
- [Write custom views using view_interface and range adaptors](14_Ranges_Cpp20/Write_custom_views_using_view_interface_and_range_adaptors.md)

### Modules & Build (C++20)

- [Handle Modules and Traditional Headers in Mixed Codebases](15_Modules_and_Build_Cpp20/Handle_modules_and_traditional_headers_in_mixed_codebases.md)
- [Know Build System Challenges with Module Dependency Scanning](15_Modules_and_Build_Cpp20/Know_build_system_challenges_with_module_dependency_scanning.md)
- [Know Named Modules vs Header Units and When to Use Each](15_Modules_and_Build_Cpp20/Know_named_modules_vs_header_units_and_when_to_use_each.md)
- [Plan Incremental Migration from Headers to Modules](15_Modules_and_Build_Cpp20/Plan_incremental_migration_from_headers_to_modules.md)
- [Understand C++20 modules and how they replace header files](15_Modules_and_Build_Cpp20/Understand_C++20_modules_and_how_they_replace_header_files.md)
- [Understand how global module fragments work for macro dependencies](15_Modules_and_Build_Cpp20/Understand_how_global_module_fragments_work_for_macro_dependencies.md)
- [Understand Module Linkage vs External Linkage in Module Context](15_Modules_and_Build_Cpp20/Understand_module_linkage_vs_external_linkage_in_module_context.md)
- [Understand Module Ownership: Interface and Implementation Units](15_Modules_and_Build_Cpp20/Understand_module_ownership_interface_and_implementation_units.md)
- [Understand module partitions and private module fragments](15_Modules_and_Build_Cpp20/Understand_module_partitions_and_private_module_fragments.md)
- [Understand Module Reachability and Visibility Rules](15_Modules_and_Build_Cpp20/Understand_module_reachability_and_visibility_rules.md)
- [Use precompiled headers (PCH) strategically before migrating to modules](15_Modules_and_Build_Cpp20/Use_precompiled_headers_PCH_strategically_before_migrating_to_modules.md)

### Coroutines (C++20)

- [Customize Coroutine Frame Allocation with promise_type::operator new](16_Coroutines_Cpp20/Customize_coroutine_frame_allocation_with_promise_operator_new.md)
- [Customize Coroutine Traits with coroutine_traits Specialization](16_Coroutines_Cpp20/Customize_coroutine_traits_with_coroutine_traits_specialization.md)
- [Debug and inspect coroutine state with custom tooling](16_Coroutines_Cpp20/Debug_and_inspect_coroutine_state_with_custom_tooling.md)
- [Handle Errors in Coroutines with co_await and std::expected](16_Coroutines_Cpp20/Handle_errors_in_coroutines_with_co_await_and_stdexpected.md)
- [Implement a `task<T>` coroutine type from scratch](16_Coroutines_Cpp20/Implement_a_taskT_coroutine_type_from_scratch.md)
- [Implement an awaitable timer that suspends and resumes after a delay](16_Coroutines_Cpp20/Implement_an_awaitable_timer_that_suspends_and_resumes_after_a_delay.md)
- [Implement Async Generator for Asynchronous Element Production](16_Coroutines_Cpp20/Implement_async_generator_for_asynchronous_element_production.md)
- [Implement co_await for a custom awaitable type](16_Coroutines_Cpp20/Implement_co_await_for_a_custom_awaitable_type.md)
- [Implement structured concurrency with coroutine task trees](16_Coroutines_Cpp20/Implement_structured_concurrency_with_coroutine_task_trees.md)
- [Know Stackless vs Stackful Coroutines Tradeoffs](16_Coroutines_Cpp20/Know_stackless_vs_stackful_coroutines_tradeoffs.md)
- [Survey coroutine libraries: cppcoro, libunifex, folly::coro, stdexec](16_Coroutines_Cpp20/Survey_coroutine_libraries_cppcoro_libunifex_folly-coro_stdexec.md)
- [Understand co_return in coroutines and the final_suspend protocol](16_Coroutines_Cpp20/Understand_co_return_in_coroutines_and_the_final_suspend_protocol.md)
- [Understand co_yield Patterns and Lazy Generator Pipelines](16_Coroutines_Cpp20/Understand_co_yield_patterns_and_lazy_generator_pipelines.md)
- [Understand coroutine frame allocation and the Heap Allocation Elision Optimization (HALO)](16_Coroutines_Cpp20/Understand_coroutine_frame_allocation_and_the_Heap_Allocation_Elision_Optimizati.md)
- [Understand coroutine interaction with exceptions and stack unwinding](16_Coroutines_Cpp20/Understand_coroutine_interaction_with_exceptions_and_stack_unwinding.md)
- [Understand final_suspend Customization for Detached vs Awaited Tasks](16_Coroutines_Cpp20/Understand_final_suspend_customization_for_detached_vs_awaited_tasks.md)
- [Understand symmetric transfer and tail-call optimization in coroutines](16_Coroutines_Cpp20/Understand_symmetric_transfer_and_tail-call_optimization_in_coroutines.md)
- [Understand the coroutine model: promise_type, coroutine_handle, and suspension](16_Coroutines_Cpp20/Understand_the_coroutine_model_promise_type_coroutine_handle_and_suspension.md)
- [Use coroutines for async I/O and task chaining](16_Coroutines_Cpp20/Use_coroutines_for_async_IO_and_task_chaining.md)
- [Write a lazy generator using coroutines](16_Coroutines_Cpp20/Write_a_lazy_generator_using_coroutines.md)

### Best Practices & Idioms

- [Know when NOT to use templates: prefer concrete types for non-generic code](17_Best_Practices_and_Idioms/Know_when_NOT_to_use_templates_prefer_concrete_types_for_non-generic_code.md)
- [Prefer algorithms with projections over manual key extraction lambdas](17_Best_Practices_and_Idioms/Prefer_algorithms_with_projections_over_manual_key_extraction_lambdas.md)
- [Recognize deprecated and removed features when reading older code](17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md)
- [Understand the costs of header inclusion and how to minimize them](17_Best_Practices_and_Idioms/Understand_the_costs_of_header_inclusion_and_how_to_minimize_them.md)
- [Use [[nodiscard]] on types (not just functions) to enforce checked error returns](17_Best_Practices_and_Idioms/Use_nodiscard_on_types_not_just_functions_to_enforce_checked_error_returns.md)
- [Use designated initializers (C++20) for self-documenting struct initialization](17_Best_Practices_and_Idioms/Use_designated_initializers_C++20_for_self-documenting_struct_initialization.md)
- [Use named constants instead of magic numbers throughout the codebase](17_Best_Practices_and_Idioms/Use_named_constants_instead_of_magic_numbers_throughout_the_codebase.md)
- [Use structured logging with key-value pairs instead of printf-style strings](17_Best_Practices_and_Idioms/Use_structured_logging_with_key-value_pairs_instead_of_printf-style_strings.md)
- [Use the Empty Base Class Optimization (EBO) with [[no_unique_address]]](17_Best_Practices_and_Idioms/Use_the_Empty_Base_Class_Optimization_EBO_with_no_unique_address.md)
- [Use the type-safe builder pattern with designated initializers](17_Best_Practices_and_Idioms/Use_the_type-safe_builder_pattern_with_designated_initializers.md)

### Tooling & Debugging

- [Use C++ Insights (cppinsights.io) to understand compiler transformations](18_Tooling_and_Debugging/Use_C++_Insights_cppinsightsio_to_understand_compiler_transformations.md)
- [Use compiler diagnostics: -ftemplate-backtrace-limit and concept diagnostics](18_Tooling_and_Debugging/Use_compiler_diagnostics_-ftemplate-backtrace-limit_and_concept_diagnostics.md)

### Reflection (C++26)

- [Use Boost.PFR and Boost.Describe for reflection before C++26 compilers arrive](20_Reflection_Cpp26/Use_BoostPFR_and_BoostDescribe_for_reflection_before_C++26_compilers_arrive.md)

### Networking & I/O

- [Build HTTP Servers and Clients with Boost.Beast and cpp-httplib](22_Networking_and_IO/Build_HTTP_servers_and_clients_with_Boost_Beast_and_cpp-httplib.md)
- [Implement WebSocket Communication in C++ with Boost.Beast](22_Networking_and_IO/Implement_WebSocket_communication_in_C++_with_Boost_Beast.md)
- [Integrate TLS into C++ Networking with OpenSSL and Botan](22_Networking_and_IO/Integrate_TLS_into_C++_networking_with_OpenSSL_and_Botan.md)
- [Use Asio for async TCP networking with coroutines](22_Networking_and_IO/Use_Asio_for_async_TCP_networking_with_coroutines.md)
- [Use gRPC for High-Performance RPC in C++](22_Networking_and_IO/Use_gRPC_for_high_performance_RPC_in_C++.md)
- [Use Protocol Buffers and FlatBuffers for Efficient Network Serialization](22_Networking_and_IO/Use_Protocol_Buffers_and_FlatBuffers_for_efficient_network_serialization.md)

### Safety & Security

- [Implement secure coding practices: input validation and output sanitization](23_Safety_and_Security/Implement_secure_coding_practices_input_validation_and_output_sanitization.md)
- [Prevent format string vulnerabilities with type-safe formatting](23_Safety_and_Security/Prevent_format_string_vulnerabilities_with_type-safe_formatting.md)
- [Use std::cmp_less, std::in_range, and safe integer comparison (C++20)](23_Safety_and_Security/Use_stdcmp_less_stdin_range_and_safe_integer_comparison_C++20.md)

### Build Systems & CI

- [Use CMake module dependency scanning for C++20 modules](24_Build_Systems_and_CI/Use_CMake_module_dependency_scanning_for_C++20_modules.md)

### Design Patterns - Modern Takes

- [Implement the Specification pattern for composable business rules](25_Design_Patterns_Modern_Takes/Implement_the_Specification_pattern_for_composable_business_rules.md)
- [Use the Pipeline pattern with coroutines for streaming data processing](25_Design_Patterns_Modern_Takes/Use_the_Pipeline_pattern_with_coroutines_for_streaming_data_processing.md)

### Standard Library — New in C++23/26

- [Understand Compile-Time Format Checking with `std::basic_format_string`](26_Standard_Library_New_Cpp23_26/Understand_compile-time_format_checking_with_stdbasic_format_string.md)

### Testing & Verification

- [Write structure-aware fuzzers with FuzzedDataProvider and custom mutators](27_Testing_and_Verification/Write_structure-aware_fuzzers_with_FuzzedDataProvider_and_custom_mutators.md)

### Interoperability

- [Compile C++ to WebAssembly with Emscripten](28_Interoperability/Compile_C++_to_WebAssembly_with_Emscripten.md)
- [Wrap a C library with a modern C++ RAII interface](28_Interoperability/Wrap_a_C_library_with_a_modern_C++_RAII_interface.md)

### OOP Design

- [Apply the Dependency Inversion Principle with abstract interfaces and dependency injection](29_OOP_Design/Apply_the_Dependency_Inversion_Principle_with_abstract_interfaces_and_dependency.md)
- [Implement SFINAE-friendly and concept-constrained class interfaces](29_OOP_Design/Implement_SFINAE-friendly_and_concept-constrained_class_interfaces.md)

### Testing Embedded Systems

- [Test interrupt service routines (ISR) and real-time constraints](30_Testing_Embedded_Systems/Test_interrupt_service_routines_ISR_and_real-time_constraints.md)
- [Test memory-constrained embedded code with custom allocators](30_Testing_Embedded_Systems/Test_memory-constrained_embedded_code_with_custom_allocators.md)

### Project Architecture

- [Design module boundaries using C++20 modules or header-only libraries](31_Project_Architecture/Design_module_boundaries_using_C++20_modules_or_header-only_libraries.md)

### AI-Assisted C++ Development

- [Design effective prompts for C++ code - context, constraints, and examples](32_AI_Assisted_Development/Design_effective_prompts_for_C++_code_-_context_constraints_and_examples.md)

### Embedded & Constrained Systems

- [Achieve Deterministic Execution and WCET Analysis](33_Embedded_and_Constrained_Systems/Achieve_deterministic_execution_and_WCET_analysis.md)
- [Analyze Stack Usage and Enforce Static Memory Budgets](33_Embedded_and_Constrained_Systems/Analyze_stack_usage_and_enforce_static_memory_budgets.md)
- [Design Hardware Register Abstractions with volatile and MMIO](33_Embedded_and_Constrained_Systems/Design_hardware_register_abstractions_with_volatile_and_MMIO.md)
- [Design Interrupt-Safe C++ Patterns for ISR Contexts](33_Embedded_and_Constrained_Systems/Design_interrupt-safe_C++_patterns_for_ISR_contexts.md)
- [Handle Real-Time Scheduling and Priority Inversion in C++](33_Embedded_and_Constrained_Systems/Handle_real-time_scheduling_and_priority_inversion_in_C++.md)
- [Implement Fixed-Point Arithmetic Without Floating Point](33_Embedded_and_Constrained_Systems/Implement_fixed-point_arithmetic_without_floating_point.md)
- [Know MISRA C++ and AUTOSAR C++ Coding Standards](33_Embedded_and_Constrained_Systems/Know_MISRA_C++_and_AUTOSAR_C++_coding_standards.md)
- [Use C++ on ARM Cortex-M and RISC-V Microcontrollers](33_Embedded_and_Constrained_Systems/Use_C++_on_ARM_Cortex-M_and_RISC-V_microcontrollers.md)
- [Use C++ with Zephyr RTOS and FreeRTOS](33_Embedded_and_Constrained_Systems/Use_Cpp_with_Zephyr_RTOS_and_FreeRTOS.md)
- [Use Static Allocation Strategies Without Heap](33_Embedded_and_Constrained_Systems/Use_static_allocation_strategies_without_heap.md)

### ABI & Binary Compatibility

- [Design ABI-Stable C++ Library Interfaces](34_ABI_and_Binary_Compatibility/Design_ABI-stable_C++_library_interfaces.md)
- [Know MSVC ABI and Class Layout with /d1reportSingleClassLayout](34_ABI_and_Binary_Compatibility/Know_MSVC_ABI_and_class_layout_with_reportSingleClassLayout.md)
- [Understand Itanium ABI Layout Rules for Vtables, RTTI, and Exceptions](34_ABI_and_Binary_Compatibility/Understand_Itanium_ABI_layout_rules_for_vtables_RTTI_and_exceptions.md)
- [Understand What Changes Break ABI in C++ Libraries](34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md)

### Undefined Behavior Deep Dive

- [Distinguish Implementation-Defined, Unspecified, and Undefined Behavior](35_Undefined_Behavior_Deep_Dive/Distinguish_implementation-defined_unspecified_and_undefined_behavior.md)
- [Identify Common UB in Multi-Threaded Code Beyond Data Races](35_Undefined_Behavior_Deep_Dive/Identify_common_UB_in_multi-threaded_code_beyond_data_races.md)
- [Know dangling reference UB in range-based for with temporaries](35_Undefined_Behavior_Deep_Dive/Know_dangling_reference_UB_in_range-based_for_with_temporaries.md)
- [Know the Complete Catalog of Undefined Behavior in C++](35_Undefined_Behavior_Deep_Dive/Know_the_complete_catalog_of_undefined_behavior_in_C++.md)
- [Know Union Type-Punning Rules and C vs C++ Differences](35_Undefined_Behavior_Deep_Dive/Know_union_type-punning_rules_and_C_vs_C++_differences.md)
- [Understand How Compilers Exploit UB for Optimization](35_Undefined_Behavior_Deep_Dive/Understand_how_compilers_exploit_UB_for_optimization.md)
- [Understand Pointer Provenance and std::launder](35_Undefined_Behavior_Deep_Dive/Understand_pointer_provenance_and_stdlaunder.md)
- [Understand Sequencing Rules and Evaluation Order Since C++17](35_Undefined_Behavior_Deep_Dive/Understand_sequencing_rules_and_evaluation_order_since_C++17.md)

### Cross-Platform Development

- [Abstract platform-specific atomic and memory model differences](36_Cross_Platform_Development/Abstract_platform-specific_atomic_and_memory_model_differences.md)
- [Design Platform Abstraction Layers in C++](36_Cross_Platform_Development/Design_platform_abstraction_layers_in_C++.md)
- [Detect and Adapt to Library Availability Differences](36_Cross_Platform_Development/Detect_and_adapt_to_library_availability_differences.md)
- [Handle Endianness Detection and Byte Swapping Portably](36_Cross_Platform_Development/Handle_endianness_detection_and_byte_swapping_portably.md)
- [Handle Unicode and Text Encoding Across Platforms](36_Cross_Platform_Development/Handle_Unicode_and_text_encoding_across_platforms.md)
- [Manage Filesystem Path Differences Across Windows and POSIX](36_Cross_Platform_Development/Manage_filesystem_path_differences_across_Windows_and_POSIX.md)
- [Understand Threading Model Differences and std::thread Portability](36_Cross_Platform_Development/Understand_threading_model_differences_and_stdthread_portability.md)
- [Use Compiler-Specific Extensions Safely with Abstraction Macros](36_Cross_Platform_Development/Use_compiler-specific_extensions_safely_with_abstraction_macros.md)
- [Use Conditional Compilation and Feature Detection Macros](36_Cross_Platform_Development/Use_conditional_compilation_and_feature_detection_macros.md)

### GPU & Heterogeneous Computing

- [Bridge std::execution with GPU Backends](37_GPU_and_Heterogeneous_Computing/Bridge_stdexecution_with_GPU_backends.md)
- [Implement CPU-GPU task graphs for heterogeneous pipelines](37_GPU_and_Heterogeneous_Computing/Implement_CPU-GPU_task_graphs_for_heterogeneous_pipelines.md)
- [Integrate CUDA with Modern C++ for GPU Kernel Development](37_GPU_and_Heterogeneous_Computing/Integrate_CUDA_with_modern_C++_for_GPU_kernel_development.md)
- [Optimize Host-Device Data Transfer Patterns](37_GPU_and_Heterogeneous_Computing/Optimize_host-device_data_transfer_patterns.md)
- [Use SYCL and oneAPI for Portable Heterogeneous Computing](37_GPU_and_Heterogeneous_Computing/Use_SYCL_and_oneAPI_for_portable_heterogeneous_computing.md)
- [Use Unified Shared Memory for Simplified GPU Programming](37_GPU_and_Heterogeneous_Computing/Use_unified_shared_memory_for_simplified_GPU_programming.md)

### Low Latency & Real-Time C++

- [Avoid Memory Allocation in Hot Paths](38_Low_Latency_and_Real_Time/Avoid_memory_allocation_in_hot_paths.md)
- [Choose Between Busy-Spin and Sleep-Based Waiting](38_Low_Latency_and_Real_Time/Choose_between_busy-spin_and_sleep-based_waiting.md)
- [Design Lock-Free and Wait-Free Data Structures](38_Low_Latency_and_Real_Time/Design_lock-free_and_wait-free_data_structures.md)
- [Eliminate Virtual Dispatch in Hot Paths with Compile-Time Dispatch](38_Low_Latency_and_Real_Time/Eliminate_virtual_dispatch_in_hot_paths_with_compile-time_dispatch.md)
- [Implement adaptive spinning strategies: spin-then-yield-then-sleep](38_Low_Latency_and_Real_Time/Implement_adaptive_spinning_strategies_spin-then-yield-then-sleep.md)
- [Implement shared-memory IPC for inter-process low-latency communication](38_Low_Latency_and_Real_Time/Implement_shared-memory_IPC_for_inter-process_low-latency_communication.md)
- [Measure Tail Latency (p99/p99.9) Accurately](38_Low_Latency_and_Real_Time/Measure_tail_latency_p99_p999_accurately.md)
- [Pin Threads to CPU Cores and Use NUMA-Aware Allocation](38_Low_Latency_and_Real_Time/Pin_threads_to_CPU_cores_and_use_NUMA-aware_allocation.md)
- [Use Cache Warming and Prefetching in Latency-Critical Code](38_Low_Latency_and_Real_Time/Use_cache_warming_and_prefetching_in_latency_critical_code.md)
- [Use Kernel Bypass Networking (DPDK) for Ultra-Low Latency](38_Low_Latency_and_Real_Time/Use_kernel_bypass_networking_DPDK_for_ultra-low_latency.md)
- [Write Deterministic Execution Paths for Real-Time Code](38_Low_Latency_and_Real_Time/Write_deterministic_execution_paths_for_real-time_code.md)

### Serialization & Data Formats

- [Design versioned binary protocols with backward and forward compatibility](39_Serialization_and_Data_Formats/Design_versioned_binary_protocols_with_backward_and_forward_compatibility.md)
- [Encode integers compactly with varints (LEB128) and zig-zag encoding](39_Serialization_and_Data_Formats/Encode_integers_compactly_with_varints_LEB128_and_zig-zag_encoding.md)
- [Handle endianness and alignment in cross-platform binary formats](39_Serialization_and_Data_Formats/Handle_endianness_and_alignment_in_cross-platform_binary_formats.md)
- [Implement JSON serialization with nlohmann-json, simdjson, and glaze](39_Serialization_and_Data_Formats/Implement_JSON_serialization_with_nlohmann-json_simdjson_and_glaze.md)
- [Serialize and deserialize std::variant and polymorphic types](39_Serialization_and_Data_Formats/Serialize_and_deserialize_stdstdvariant_and_polymorphic_types.md)
- [Use std::bit_cast and std::start_lifetime_as for safe binary parsing](39_Serialization_and_Data_Formats/Use_stdstdbit_cast_and_stdstdstart_lifetime_as_for_safe_binary_parsing.md)

### API & Library Design

- [Choose between header-only, compiled, and module-based library distribution](40_API_and_Library_Design/Choose_between_header-only_compiled_and_module-based_library_distribution.md)
- [Design allocator-aware containers and types](40_API_and_Library_Design/Design_allocator-aware_containers_and_types.md)
- [Provide customization points via ADL, tag_invoke, or CPO patterns](40_API_and_Library_Design/Provide_customization_points_via_ADL_tag_invoke_or_CPO_patterns.md)
- [Test API usability with compile-fail tests using static_assert and SFINAE](40_API_and_Library_Design/Test_API_usability_with_compile-fail_tests_using_static_assert_and_SFINAE.md)
- [Write Concepts-constrained library interfaces with good diagnostics](40_API_and_Library_Design/Write_Concepts-constrained_library_interfaces_with_good_diagnostics.md)

### Advanced Debugging Techniques

- [Debug template instantiation errors systematically with concept diagnostics](41_Debugging_Advanced_Techniques/Debug_template_instantiation_errors_systematically_with_concept_diagnostics.md)

### Functional Programming Patterns in C++

- [Build parsers from small functions with parser combinators](42_Functional_Programming_Patterns/Build_parsers_from_small_functions_with_parser_combinators.md)
- [Use continuation-passing style (CPS) with coroutines and senders](42_Functional_Programming_Patterns/Use_continuation-passing_style_CPS_with_coroutines_and_senders.md)
- [Use std::views pipeline as a functional transformation chain](42_Functional_Programming_Patterns/Use_stdstdviews_pipeline_as_a_functional_transformation_chain.md)

### Numerics & Floating Point

- [Compare floating-point values correctly with ULPs and relative tolerances](43_Numerics_and_Floating_Point/Compare_floating-point_values_correctly_with_ULPs_and_relative_tolerances.md)
- [Sum floating-point values accurately with Kahan and pairwise summation](43_Numerics_and_Floating_Point/Sum_floating-point_values_accurately_with_Kahan_and_pairwise_summation.md)
- [Understand IEEE 754: representation, rounding, NaN, signed zero, and subnormals](43_Numerics_and_Floating_Point/Understand_IEEE_754_representation_rounding_NaN_signed_zero_and_subnormals.md)
- [Use a units library (mp-units) for compile-time dimensional analysis](43_Numerics_and_Floating_Point/Use_a_units_library_mp-units_for_compile-time_dimensional_analysis.md)

### Text, Strings & Unicode

- [Avoid std::locale pitfalls in parsing and character classification](44_Text_Strings_and_Unicode/Avoid_stdlocale_pitfalls_in_parsing_and_character_classification.md)
- [Build strings efficiently with format_to, reserve, and append](44_Text_Strings_and_Unicode/Build_strings_efficiently_with_format_to_reserve_and_append.md)
- [Handle UTF-8 correctly: code units, code points, and grapheme clusters](44_Text_Strings_and_Unicode/Handle_UTF-8_correctly_code_units_code_points_and_grapheme_clusters.md)
- [Know why std::regex is slow and when to use CTRE or RE2](44_Text_Strings_and_Unicode/Know_why_stdregex_is_slow_and_when_to_use_CTRE_or_RE2.md)
- [Write custom std::formatter specializations for your own types](44_Text_Strings_and_Unicode/Write_custom_stdformatter_specializations_for_your_own_types.md)

### Compilation Model & Linking

- [Use the preprocessor well: X-macros, `__VA_OPT__`, and include guards](45_Compilation_Model_and_Linking/Use_the_preprocessor_well_X-macros___VA_OPT___and_include_guards.md)

### Build It Yourself

- [Implement a minimal unit-test framework with self-registering tests](46_Build_It_Yourself/Implement_a_minimal_unit-test_framework_with_self-registering_tests.md)
- [Implement a single-threaded event loop that schedules coroutines](46_Build_It_Yourself/Implement_a_single-threaded_event_loop_that_schedules_coroutines.md)
- [Implement an arbitrary-precision unsigned integer (BigUint)](46_Build_It_Yourself/Implement_an_arbitrary-precision_unsigned_integer_BigUint.md)
- [Implement an intrusive doubly linked list](46_Build_It_Yourself/Implement_an_intrusive_doubly_linked_list.md)
- [Implement an LRU cache with O(1) operations](46_Build_It_Yourself/Implement_an_LRU_cache_with_O1_operations.md)
- [Implement an open-addressing Swiss-table style hash map](46_Build_It_Yourself/Implement_an_open-addressing_Swiss-table_style_hash_map.md)
- [Implement an ordered map as a red-black tree with bidirectional iterators](46_Build_It_Yourself/Implement_an_ordered_map_as_a_red-black_tree_with_bidirectional_iterators.md)
- [Implement optional and variant while preserving triviality](46_Build_It_Yourself/Implement_optional_and_variant_while_preserving_triviality.md)
- [Implement small_vector with inline storage](46_Build_It_Yourself/Implement_small_vector_with_inline_storage.md)
- [Implement std::any with small-buffer storage](46_Build_It_Yourself/Implement_stdany_with_small-buffer_storage.md)
- [Implement std::function with small-buffer optimization](46_Build_It_Yourself/Implement_stdfunction_with_small-buffer_optimization.md)
- [Implement std::tuple with empty-base optimization and structured bindings](46_Build_It_Yourself/Implement_stdtuple_with_empty-base_optimization_and_structured_bindings.md)
- [Implement std::vector: growth policy, strong guarantee, and uninitialized storage](46_Build_It_Yourself/Implement_stdvector_growth_policy_strong_guarantee_and_uninitialized_storage.md)
- [Implement unique_ptr and shared_ptr with a control block and weak count](46_Build_It_Yourself/Implement_unique_ptr_and_shared_ptr_with_a_control_block_and_weak_count.md)

### Projects

- [Build a grep-like tool, part 3: test the core and measure search algorithms](47_Projects/Build_a_grep-like_tool_part_3_test_the_core_and_measure_search_algorithms.md)
- [Build a JSON library, part 1: model values with std::variant and recursive types](47_Projects/Build_a_JSON_library_part_1_model_values_with_stdvariant_and_recursive_types.md)
- [Build a key-value store, part 1: an append-only log with checksummed records](47_Projects/Build_a_key-value_store_part_1_an_append-only_log_with_checksummed_records.md)
- [Build a key-value store, part 2: recover from crashes and compact the log](47_Projects/Build_a_key-value_store_part_2_recover_from_crashes_and_compact_the_log.md)
- [Build a key-value store, part 3: concurrent readers and durable writes](47_Projects/Build_a_key-value_store_part_3_concurrent_readers_and_durable_writes.md)
- [Build an HTTP server, part 1: parse HTTP/1.1 requests incrementally](47_Projects/Build_an_HTTP_server_part_1_parse_HTTP_1_1_requests_incrementally.md)
- [Build an HTTP server, part 2: route requests and build responses](47_Projects/Build_an_HTTP_server_part_2_route_requests_and_build_responses.md)
- [Build an HTTP server, part 3: serve connections on a thread pool and shut down cleanly](47_Projects/Build_an_HTTP_server_part_3_serve_connections_on_a_thread_pool_and_shut_down_cleanly.md)
- [Build an interpreter, part 1: tokenize and parse expressions with a Pratt parser](47_Projects/Build_an_interpreter_part_1_tokenize_and_parse_expressions_with_a_Pratt_parser.md)
- [Build an interpreter, part 2: evaluate statements with scopes and runtime errors](47_Projects/Build_an_interpreter_part_2_evaluate_statements_with_scopes_and_runtime_errors.md)
- [Build an interpreter, part 3: add functions, closures, and recursion](47_Projects/Build_an_interpreter_part_3_add_functions_closures_and_recursion.md)

### Modernizing Legacy Code

- [Break dependencies in legacy code with link, preprocessor, object and template seams](48_Modernizing_Legacy_Code/Break_dependencies_in_legacy_code_with_link_preprocessor_object_and_template_seams.md)
- [Find raw pointer arithmetic with `-Wunsafe-buffer-usage` and move it to `std::span`](48_Modernizing_Legacy_Code/Find_raw_pointer_arithmetic_with_-Wunsafe-buffer-usage_and_move_it_to_stdspan.md)
- [Migrate Boost and home-grown types to `std` where the semantics differ](48_Modernizing_Legacy_Code/Migrate_Boost_and_home-grown_types_to_std_where_the_semantics_differ.md)
- [Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md)
- [Move from `printf` and stream manipulators to `std::format` and `std::print`](48_Modernizing_Legacy_Code/Move_from_printf_and_stream_manipulators_to_stdformat_and_stdprint.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
- [Replace C-style casts and find the ones that act as `reinterpret_cast`](48_Modernizing_Legacy_Code/Replace_C-style_casts_and_find_the_ones_that_act_as_reinterpret_cast.md)
- [Replace macros with `constexpr`, templates and `enum class`, and know which ones must stay](48_Modernizing_Legacy_Code/Replace_macros_with_constexpr_templates_and_enum_class_and_know_which_ones_must_stay.md)
- [Replace platform threads, `volatile` flags and hand-rolled double-checked locking](48_Modernizing_Legacy_Code/Replace_platform_threads_volatile_flags_and_hand-rolled_double-checked_locking.md)

### Algorithms and Data Structures

- [Answer range queries with Fenwick and segment trees](49_Algorithms_and_Data_Structures/Answer_range_queries_with_Fenwick_and_segment_trees.md)
- [Estimate with Bloom filters and HyperLogLog](49_Algorithms_and_Data_Structures/Estimate_with_Bloom_filters_and_HyperLogLog.md)
- [Find neighbors with a k-d tree or a spatial grid](49_Algorithms_and_Data_Structures/Find_neighbors_with_a_k-d_tree_or_a_spatial_grid.md)
- [Find shortest paths with Dijkstra and A*](49_Algorithms_and_Data_Structures/Find_shortest_paths_with_Dijkstra_and_A-star.md)
- [Find where radix sort beats `std::sort`](49_Algorithms_and_Data_Structures/Find_where_radix_sort_beats_stdsort.md)
- [Implement a B+ tree sized to cache lines](49_Algorithms_and_Data_Structures/Implement_a_B+_tree_sized_to_cache_lines.md)
- [Search by prefix with a trie](49_Algorithms_and_Data_Structures/Search_by_prefix_with_a_trie.md)
- [Search graphs with iterative BFS and DFS](49_Algorithms_and_Data_Structures/Search_graphs_with_iterative_BFS_and_DFS.md)
- [Sort files larger than memory](49_Algorithms_and_Data_Structures/Sort_files_larger_than_memory.md)
- [Store graphs as adjacency lists or compressed sparse rows](49_Algorithms_and_Data_Structures/Store_graphs_as_adjacency_lists_or_compressed_sparse_rows.md)

## C++17

### Core Language Fundamentals

- [Know how reinterpret_cast interacts with strict aliasing](01_Core_Language_Fundamentals/Know_how_reinterpret_cast_interacts_with_strict_aliasing.md)
- [Know implicit vs explicit default, copy, and move member generation rules](01_Core_Language_Fundamentals/Know_implicit_vs_explicit_default_copy_and_move_member_generation_rules.md)
- [Know the difference between std::string::substr returning a copy vs string_view::substr returning a view](01_Core_Language_Fundamentals/Know_the_difference_between_stdstringsubstr_returning_a_copy_vs_string_viewsubst.md)
- [Know the rules of structured bindings (C++17)](01_Core_Language_Fundamentals/Know_the_rules_of_structured_bindings_C++17.md)
- [Know when and how to use __has_include for conditional compilation](01_Core_Language_Fundamentals/Know_when_and_how_to_use___has_include_for_conditional_compilation.md)
- [Organize code with namespaces: unnamed, inline, nested, and aliases](01_Core_Language_Fundamentals/Organize_code_with_namespaces_unnamed_inline_nested_and_aliases.md)
- [Understand [[fallthrough]] in switch statements and why it matters](01_Core_Language_Fundamentals/Understand_fallthrough_in_switch_statements_and_why_it_matters.md)
- [Understand inline variables (C++17) and their use in headers](01_Core_Language_Fundamentals/Understand_inline_variables_C++17_and_their_use_in_headers.md)
- [Understand the [[nodiscard]], [[maybe_unused]], [[likely]], [[unlikely]] attributes](01_Core_Language_Fundamentals/Understand_the_nodiscard_maybe_unused_likely_unlikely_attributes.md)
- [Use if-init and switch-init statements (C++17)](01_Core_Language_Fundamentals/Use_if-init_and_switch-init_statements_C++17.md)
- [Use pointers to data members and member functions](01_Core_Language_Fundamentals/Use_pointers_to_data_members_and_member_functions.md)

### Type System & Deduction

- [Know std::in_place_t and std::in_place_type_t for in-place construction](02_Type_System_and_Deduction/Know_stdin_place_t_and_stdin_place_type_t_for_in-place_construction.md)
- [Understand `std::any` and When to Prefer It Over `void*` or `variant`](02_Type_System_and_Deduction/Understand_stdany_and_when_to_prefer_it_over_void_or_variant.md)
- [Understand `std::conditional_t` for Selecting Types at Compile Time](02_Type_System_and_Deduction/Understand_stdconditional_t_for_selecting_types_at_compile_time.md)
- [Understand class template argument deduction (CTAD, C++17)](02_Type_System_and_Deduction/Understand_class_template_argument_deduction_CTAD_C++17.md)
- [Understand CTAD Deduction Guides for User-Defined Class Templates](02_Type_System_and_Deduction/Understand_CTAD_deduction_guides_for_user-defined_class_templates.md)
- [Understand the Interaction Between `auto` and `initializer_list` Deduction](02_Type_System_and_Deduction/Understand_the_interaction_between_auto_and_initializer_list_deduction.md)
- [Use `std::is_invocable` and `std::invoke_result` for Callable Trait Introspection](02_Type_System_and_Deduction/Use_stdis_invocable_and_stdinvoke_result_for_callable_trait_introspection.md)
- [Use `std::optional` Correctly as a Nullable Value Type](02_Type_System_and_Deduction/Use_stdoptional_correctly_as_a_nullable_value_type.md)
- [Use `std::variant` and `std::visit` for Type-Safe Unions](02_Type_System_and_Deduction/Use_stdvariant_and_stdvisit_for_type-safe_unions.md)

### Memory & Ownership

- [Understand `aligned_alloc` and Over-Aligned Types](03_Memory_and_Ownership/Understand_aligned_alloc_and_over-aligned_types.md)
- [Understand RAII and Apply It to All Resource Types](03_Memory_and_Ownership/Understand_RAII_and_apply_it_to_all_resource_types.md)
- [Understand std::owner_less for comparing weak_ptr in ordered containers](03_Memory_and_Ownership/Understand_stdstdowner_less_for_comparing_weak_ptr_in_ordered_containers.md)
- [Understand std::pmr::monotonic_buffer_resource and Arena Allocation](03_Memory_and_Ownership/Understand_stdpmrmonotonic_buffer_resource_and_arena_allocation.md)
- [Use std::destroy, std::construct_at, and Related Low-Level Memory Utilities (C++17/20)](03_Memory_and_Ownership/Use_stddestroy_stdconstruct_at_and_related_low-level_memory_utilities_C++1720.md)
- [Use std::pmr::string and PMR Containers to Avoid Allocator Template Proliferation](03_Memory_and_Ownership/Use_stdpmrstring_and_PMR_containers_to_avoid_allocator_template_proliferation.md)
- [Use std::pmr::unsynchronized_pool_resource for Fast Thread-Local Pool Allocation](03_Memory_and_Ownership/Use_stdpmrunsynchronized_pool_resource_for_fast_thread-local_pool_allocation.md)

### Move Semantics & Value Categories

- [Understand Guaranteed Copy Elision (prvalue materialization, C++17)](04_Move_Semantics_and_Value_Categories/Understand_guaranteed_copy_elision_prvalue_materialization_C++17.md)
- [Understand std::swap vs memberwise swap performance trade-offs](04_Move_Semantics_and_Value_Categories/Understand_stdstdswap_vs_memberwise_swap_performance_trade-offs.md)

### Templates & Generic Programming

- [Understand Class Template Specialization for Traits (Detection Idiom)](05_Templates_and_Generic_Programming/Understand_class_template_specialization_for_traits_detection_idiom.md)
- [Use `std::apply` and `std::make_from_tuple` for Tuple-Based Generic Invocation](05_Templates_and_Generic_Programming/Use_stdapply_and_stdmake_from_tuple_for_tuple-based_generic_invocation.md)
- [Use `std::conjunction`, `std::disjunction`, and `std::negation` for Compound Type Predicates](05_Templates_and_Generic_Programming/Use_stdconjunction_stddisjunction_and_stdnegation_for_compound_type_predicates.md)
- [Use Fold Expressions (C++17) to Operate on Parameter Packs](05_Templates_and_Generic_Programming/Use_fold_expressions_C++17_to_operate_on_parameter_packs.md)
- [Use Tag Dispatch for Selecting Overloads Based on Type Properties](05_Templates_and_Generic_Programming/Use_tag_dispatch_for_selecting_overloads_based_on_type_properties.md)
- [Use the Hidden-Friend Idiom to Improve Overload Resolution](05_Templates_and_Generic_Programming/Use_the_hidden-friend_idiom_to_improve_overload_resolution.md)
- [Use Variadic Templates and Parameter Packs Correctly](05_Templates_and_Generic_Programming/Use_variadic_templates_and_parameter_packs_correctly.md)
- [Write a constexpr string_view Command Dispatcher Using Template Metaprogramming](05_Templates_and_Generic_Programming/Write_a_constexpr_string_view_command_dispatcher_using_template_metaprogramming.md)
- [Write a Generic scope_exit RAII Guard Using Templates and Lambdas](05_Templates_and_Generic_Programming/Write_a_generic_scope_exit_RAII_guard_using_templates_and_lambdas.md)
- [Write Function Templates with Multiple Type Parameters](05_Templates_and_Generic_Programming/Write_function_templates_with_multiple_type_parameters.md)
- [Write Type-Erased Wrappers Using Templates](05_Templates_and_Generic_Programming/Write_type-erased_wrappers_using_templates.md)

### Compile-Time Programming

- [Generate Dispatch Tables at Compile Time Using Parameter Pack Expansion](06_Compile_Time_Programming/Generate_dispatch_tables_at_compile_time_using_parameter_pack_expansion.md)
- [Use `constexpr` Lambdas (C++17) in Compile-Time Algorithms](06_Compile_Time_Programming/Use_constexpr_lambdas_C++17_in_compile-time_algorithms.md)
- [Use `if constexpr` to Select Code Branches at Compile Time](06_Compile_Time_Programming/Use_if_constexpr_to_select_code_branches_at_compile_time.md)
- [Use `std::array` with `constexpr` to Generate Lookup Tables at Compile Time](06_Compile_Time_Programming/Use_stdarray_with_constexpr_to_generate_lookup_tables_at_compile_time.md)
- [Use `std::integral_constant` and Compile-Time Value Wrappers](06_Compile_Time_Programming/Use_stdintegral_constant_and_compile-time_value_wrappers.md)
- [Write `constexpr` Functions That Work Both at Compile Time and Runtime](06_Compile_Time_Programming/Write_constexpr_functions_that_work_both_at_compile_time_and_runtime.md)

### Standard Library — Containers

- [Use node-based containers (map, set) with merge and extract (C++17)](07_Standard_Library_Containers/Use_node-based_containers_map_set_with_merge_and_extract_C++17.md)
- [Use std::array for fixed-size stack-allocated arrays](07_Standard_Library_Containers/Use_stdarray_for_fixed-size_stack-allocated_arrays.md)
- [Use std::pmr::vector for arena-allocated vectors without template parameter changes](07_Standard_Library_Containers/Use_stdpmrvector_for_arena-allocated_vectors_without_template_parameter_changes.md)
- [Use std::string_view to avoid unnecessary string copies in APIs](07_Standard_Library_Containers/Use_stdstring_view_to_avoid_unnecessary_string_copies_in_APIs.md)
- [Use transparent comparators for heterogeneous lookup in ordered containers](07_Standard_Library_Containers/Use_transparent_comparators_for_heterogeneous_lookup_in_ordered_containers.md)
- [Use try_emplace and insert_or_assign (C++17) for map operations](07_Standard_Library_Containers/Use_try_emplace_and_insert_or_assign_C++17_for_map_operations.md)

### Standard Library - Algorithms

- [Use parallel execution policies (C++17) for algorithm parallelism](08_Standard_Library_Algorithms/Use_parallel_execution_policies_C++17_for_algorithm_parallelism.md)
- [Use std::accumulate and std::reduce with custom binary operations](08_Standard_Library_Algorithms/Use_stdaccumulate_and_stdreduce_with_custom_binary_operations.md)
- [Use std::gcd and std::lcm (C++17) for number theory in templates](08_Standard_Library_Algorithms/Use_stdgcd_and_stdlcm_C++17_for_number_theory_in_templates.md)
- [Use std::inclusive_scan and exclusive_scan for prefix sum computation](08_Standard_Library_Algorithms/Use_stdinclusive_scan_and_exclusive_scan_for_prefix_sum_computation.md)
- [Use std::sample (C++17) for random reservoir sampling](08_Standard_Library_Algorithms/Use_stdsample_C++17_for_random_reservoir_sampling.md)
- [Use std::search with Boyer-Moore searcher for fast string pattern matching](08_Standard_Library_Algorithms/Use_stdsearch_with_Boyer-Moore_searcher_for_fast_string_pattern_matching.md)
- [Use std::transform, std::for_each, and std::generate correctly](08_Standard_Library_Algorithms/Use_stdtransform_stdfor_each_and_stdgenerate_correctly.md)
- [Use std::transform_reduce for parallel map-reduce operations](08_Standard_Library_Algorithms/Use_stdtransform_reduce_for_parallel_map-reduce_operations.md)

### Standard Library — Utilities

- [Understand std::integer_sequence patterns for index tricks](09_Standard_Library_Utilities/Understand_stdstdinteger_sequence_patterns_for_index_tricks.md)
- [Use std::byte for type-safe raw memory manipulation](09_Standard_Library_Utilities/Use_stdbyte_for_type-safe_raw_memory_manipulation.md)
- [Use std::filesystem for portable file system operations (C++17)](09_Standard_Library_Utilities/Use_stdfilesystem_for_portable_file_system_operations_C++17.md)
- [Use std::hash and define custom hash specializations](09_Standard_Library_Utilities/Use_stdhash_and_define_custom_hash_specializations.md)
- [Use std::to_chars and std::from_chars for allocation-free conversions](09_Standard_Library_Utilities/Use_stdto_chars_and_stdfrom_chars_for_allocation-free_conversions.md)

### Concurrency & Parallelism

- [Avoid deadlocks with std::lock and std::scoped_lock (C++17)](10_Concurrency_and_Parallelism/Avoid_deadlocks_with_stdlock_and_stdscoped_lock_C++17.md)
- [Implement sequence locks (seqlock) for read-heavy concurrent data](10_Concurrency_and_Parallelism/Implement_sequence_locks_seqlock_for_read-heavy_concurrent_data.md)
- [Understand std::hardware_destructive_interference_size and alignment for concurrent objects](10_Concurrency_and_Parallelism/Understand_stdhardware_destructive_interference_size_and_alignment_for_concurren.md)
- [Use oneTBB for task-based parallelism](10_Concurrency_and_Parallelism/Use_oneTBB_for_task-based_parallelism.md)
- [Use std::shared_mutex for reader-writer locking](10_Concurrency_and_Parallelism/Use_stdshared_mutex_for_reader-writer_locking.md)
- [Use Taskflow for task-graph parallelism](10_Concurrency_and_Parallelism/Use_Taskflow_for_task-graph_parallelism.md)

### Error Handling

- [Design Error Hierarchies with Error Domains for Large Codebases](11_Error_Handling/Design_error_hierarchies_with_error_domains_for_large_codebases.md)
- [Design Structured Error Propagation Across Library Boundaries](11_Error_Handling/Design_structured_error_propagation_across_library_boundaries.md)
- [Know the Difference Between `noexcept` Operator and `noexcept` Specifier](11_Error_Handling/Know_the_difference_between_noexcept_operator_and_noexcept_specifier.md)
- [Understand Exception Safety in Move-Only Types](11_Error_Handling/Understand_exception_safety_in_move-only_types.md)

### Modern OOP Patterns

- [Implement an RAII lock with trylock semantics for optional ownership](12_Modern_OOP_Patterns/Implement_an_RAII_lock_with_trylock_semantics_for_optional_ownership.md)
- [Implement the Prototype pattern using virtual clone methods](12_Modern_OOP_Patterns/Implement_the_Prototype_pattern_using_virtual_clone_methods.md)
- [Understand covariant return types and their limitations with smart pointers](12_Modern_OOP_Patterns/Understand_covariant_return_types_and_their_limitations_with_smart_pointers.md)
- [Use the State pattern with std::variant for finite state machines](12_Modern_OOP_Patterns/Use_the_State_pattern_with_stdvariant_for_finite_state_machines.md)
- [Use the visitor pattern with std::variant instead of double dispatch](12_Modern_OOP_Patterns/Use_the_visitor_pattern_with_stdvariant_instead_of_double_dispatch.md)

### Lambda & Functional

- [Understand lambda capture of *this vs this (C++17)](13_Lambda_and_Functional/Understand_lambda_capture_of_this_vs_this_C++17.md)
- [Use lambda-based overload sets (the overload pattern)](13_Lambda_and_Functional/Use_lambda-based_overload_sets_the_overload_pattern.md)
- [Use std::invoke for generic callable invocation](13_Lambda_and_Functional/Use_stdinvoke_for_generic_callable_invocation.md)
- [Use std::not_fn (C++17) to negate predicates](13_Lambda_and_Functional/Use_stdnot_fn_C++17_to_negate_predicates.md)

### Best Practices & Idioms

- [Apply the Single Responsibility Principle at the function level](17_Best_Practices_and_Idioms/Apply_the_Single_Responsibility_Principle_at_the_function_level.md)
- [Prefer free functions over member functions for generic operations](17_Best_Practices_and_Idioms/Prefer_free_functions_over_member_functions_for_generic_operations.md)
- [Recognize deprecated and removed features when reading older code](17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md)
- [Use Named Return Value Optimization (NRVO) friendly code patterns](17_Best_Practices_and_Idioms/Use_Named_Return_Value_Optimization_NRVO_friendly_code_patterns.md)
- [Use std::as_const and const_cast safely](17_Best_Practices_and_Idioms/Use_stdas_const_and_const_cast_safely.md)
- [Use std::launder and understand its necessity with placement new](17_Best_Practices_and_Idioms/Use_stdlaunder_and_understand_its_necessity_with_placement_new.md)
- [Use std::numeric_limits and std::clamp for robust numeric code](17_Best_Practices_and_Idioms/Use_stdnumeric_limits_and_stdclamp_for_robust_numeric_code.md)
- [Use string_view for compile-time string operations with constexpr](17_Best_Practices_and_Idioms/Use_string_view_for_compile-time_string_operations_with_constexpr.md)
- [Use structured bindings with custom types via tuple protocol](17_Best_Practices_and_Idioms/Use_structured_bindings_with_custom_types_via_tuple_protocol.md)
- [Write self-testing code using constexpr and static_assert as documentation](17_Best_Practices_and_Idioms/Write_self-testing_code_using_constexpr_and_static_assert_as_documentation.md)
- [Write test fixtures that use RAII for resource management](17_Best_Practices_and_Idioms/Write_test_fixtures_that_use_RAII_for_resource_management.md)

### Tooling & Debugging

- [Use ThreadSanitizer and stress tests to find data races](18_Tooling_and_Debugging/Use_ThreadSanitizer_and_stress_tests_to_find_data_races.md)

### Reflection (C++26)

- [Use Boost.PFR and Boost.Describe for reflection before C++26 compilers arrive](20_Reflection_Cpp26/Use_BoostPFR_and_BoostDescribe_for_reflection_before_C++26_compilers_arrive.md)

### Performance & CPU Architecture

- [Profile and optimize memory allocation patterns with tcmalloc, jemalloc, mimalloc](21_Performance_and_CPU_Architecture/Profile_and_optimize_memory_allocation_patterns_with_tcmalloc_jemalloc_mimalloc.md)
- [Understand instruction-level parallelism (ILP) and out-of-order execution](21_Performance_and_CPU_Architecture/Understand_instruction-level_parallelism_ILP_and_out-of-order_execution.md)
- [Understand micro-architectural bottlenecks: port pressure, ROB size, store buffers](21_Performance_and_CPU_Architecture/Understand_micro-architectural_bottlenecks_port_pressure_ROB_size_store_buffers.md)
- [Understand TLB pressure and huge pages for large working sets](21_Performance_and_CPU_Architecture/Understand_TLB_pressure_and_huge_pages_for_large_working_sets.md)
- [Use Intel VTune and AMD uProf for micro-architectural profiling](21_Performance_and_CPU_Architecture/Use_Intel_VTune_and_AMD_uProf_for_micro-architectural_profiling.md)

### Networking & I/O

- [Build HTTP Servers and Clients with Boost.Beast and cpp-httplib](22_Networking_and_IO/Build_HTTP_servers_and_clients_with_Boost_Beast_and_cpp-httplib.md)
- [Implement a binary protocol framer with length-prefixed messages](22_Networking_and_IO/Implement_a_binary_protocol_framer_with_length-prefixed_messages.md)
- [Implement WebSocket Communication in C++ with Boost.Beast](22_Networking_and_IO/Implement_WebSocket_communication_in_C++_with_Boost_Beast.md)
- [Integrate TLS into C++ Networking with OpenSSL and Botan](22_Networking_and_IO/Integrate_TLS_into_C++_networking_with_OpenSSL_and_Botan.md)
- [Use gRPC for High-Performance RPC in C++](22_Networking_and_IO/Use_gRPC_for_high_performance_RPC_in_C++.md)
- [Use Protocol Buffers and FlatBuffers for Efficient Network Serialization](22_Networking_and_IO/Use_Protocol_Buffers_and_FlatBuffers_for_efficient_network_serialization.md)

### Design Patterns - Modern Takes

- [Extend a std::variant state machine with entry actions and extended state](25_Design_Patterns_Modern_Takes/Extend_a_stdvariant_state_machine_with_entry_actions_and_extended_state.md)
- [Implement an event bus using std::variant and type-indexed dispatch](25_Design_Patterns_Modern_Takes/Implement_an_event_bus_using_stdvariant_and_type-indexed_dispatch.md)

### Testing & Verification

- [Avoid misleading micro-benchmarks when measuring optimizations](27_Testing_and_Verification/Avoid_misleading_micro-benchmarks_when_measuring_optimizations.md)
- [Use benchmark-driven development: set and enforce performance budgets](27_Testing_and_Verification/Use_benchmark-driven_development_set_and_enforce_performance_budgets.md)

### Interoperability

- [Call C++ from Swift with Swift's direct C++ interoperability](28_Interoperability/Call_C++_from_Swift_with_Swifts_direct_C++_interoperability.md)
- [Embed Lua in a C++ application with sol2](28_Interoperability/Embed_Lua_in_a_C++_application_with_sol2.md)
- [Embed the Python interpreter in a C++ application](28_Interoperability/Embed_the_Python_interpreter_in_a_C++_application.md)
- [Use nanobind as a faster, smaller alternative to pybind11](28_Interoperability/Use_nanobind_as_a_faster_smaller_alternative_to_pybind11.md)
- [Write portable C++ targeting both MSVC and GCC/Clang simultaneously](28_Interoperability/Write_portable_C++_targeting_both_MSVC_and_GCCClang_simultaneously.md)

### OOP Design

- [Know when to use virtual functions vs std::variant vs CRTP for polymorphism](29_OOP_Design/Know_when_to_use_virtual_functions_vs_std-variant_vs_CRTP_for_polymorphism.md)

### Project Architecture

- [Structure a Qt application: QObject ownership, signals, and the event loop](31_Project_Architecture/Structure_a_Qt_application_QObject_ownership_signals_and_the_event_loop.md)

### Embedded & Constrained Systems

- [Achieve Deterministic Execution and WCET Analysis](33_Embedded_and_Constrained_Systems/Achieve_deterministic_execution_and_WCET_analysis.md)
- [Analyze Stack Usage and Enforce Static Memory Budgets](33_Embedded_and_Constrained_Systems/Analyze_stack_usage_and_enforce_static_memory_budgets.md)
- [Design bootloader and firmware update architecture in C++](33_Embedded_and_Constrained_Systems/Design_bootloader_and_firmware_update_architecture_in_Cpp.md)
- [Design Hardware Register Abstractions with volatile and MMIO](33_Embedded_and_Constrained_Systems/Design_hardware_register_abstractions_with_volatile_and_MMIO.md)
- [Design Interrupt-Safe C++ Patterns for ISR Contexts](33_Embedded_and_Constrained_Systems/Design_interrupt-safe_C++_patterns_for_ISR_contexts.md)
- [Handle Real-Time Scheduling and Priority Inversion in C++](33_Embedded_and_Constrained_Systems/Handle_real-time_scheduling_and_priority_inversion_in_C++.md)
- [Implement Fixed-Point Arithmetic Without Floating Point](33_Embedded_and_Constrained_Systems/Implement_fixed-point_arithmetic_without_floating_point.md)
- [Implement power management and low-power modes from C++](33_Embedded_and_Constrained_Systems/Implement_power_management_and_low-power_modes_from_Cpp.md)
- [Know ELF and hex binary layout and linker script customization](33_Embedded_and_Constrained_Systems/Know_ELF_and_hex_binary_layout_and_linker_script_customization.md)
- [Understand C++ exception table overhead and when to use -fno-exceptions](33_Embedded_and_Constrained_Systems/Understand_Cpp_exception_table_overhead_and_when_to_use_fno-exceptions.md)
- [Use C++ on ARM Cortex-M and RISC-V Microcontrollers](33_Embedded_and_Constrained_Systems/Use_C++_on_ARM_Cortex-M_and_RISC-V_microcontrollers.md)
- [Use C++ with Zephyr RTOS and FreeRTOS](33_Embedded_and_Constrained_Systems/Use_Cpp_with_Zephyr_RTOS_and_FreeRTOS.md)
- [Use Static Allocation Strategies Without Heap](33_Embedded_and_Constrained_Systems/Use_static_allocation_strategies_without_heap.md)
- [Write Bare-Metal Startup Code and Linker Scripts for C++](33_Embedded_and_Constrained_Systems/Write_bare-metal_startup_code_and_linker_scripts_for_C++.md)

### ABI & Binary Compatibility

- [Design ABI-Stable C++ Library Interfaces](34_ABI_and_Binary_Compatibility/Design_ABI-stable_C++_library_interfaces.md)
- [Know MSVC ABI and Class Layout with /d1reportSingleClassLayout](34_ABI_and_Binary_Compatibility/Know_MSVC_ABI_and_class_layout_with_reportSingleClassLayout.md)
- [Understand Itanium ABI Layout Rules for Vtables, RTTI, and Exceptions](34_ABI_and_Binary_Compatibility/Understand_Itanium_ABI_layout_rules_for_vtables_RTTI_and_exceptions.md)
- [Understand What Changes Break ABI in C++ Libraries](34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md)

### Undefined Behavior Deep Dive

- [Distinguish Implementation-Defined, Unspecified, and Undefined Behavior](35_Undefined_Behavior_Deep_Dive/Distinguish_implementation-defined_unspecified_and_undefined_behavior.md)
- [Identify Common UB in Multi-Threaded Code Beyond Data Races](35_Undefined_Behavior_Deep_Dive/Identify_common_UB_in_multi-threaded_code_beyond_data_races.md)
- [Know dangling reference UB in range-based for with temporaries](35_Undefined_Behavior_Deep_Dive/Know_dangling_reference_UB_in_range-based_for_with_temporaries.md)
- [Know null pointer dereference UB nuances: passing vs dereferencing](35_Undefined_Behavior_Deep_Dive/Know_null_pointer_dereference_UB_nuances_passing_vs_dereferencing.md)
- [Know the Complete Catalog of Undefined Behavior in C++](35_Undefined_Behavior_Deep_Dive/Know_the_complete_catalog_of_undefined_behavior_in_C++.md)
- [Know Union Type-Punning Rules and C vs C++ Differences](35_Undefined_Behavior_Deep_Dive/Know_union_type-punning_rules_and_C_vs_C++_differences.md)
- [Understand __restrict semantics and UB implications](35_Undefined_Behavior_Deep_Dive/Understand_restrict_and_restrict_semantics_and_UB_implications.md)
- [Understand How Compilers Exploit UB for Optimization](35_Undefined_Behavior_Deep_Dive/Understand_how_compilers_exploit_UB_for_optimization.md)
- [Understand Pointer Provenance and std::launder](35_Undefined_Behavior_Deep_Dive/Understand_pointer_provenance_and_stdlaunder.md)
- [Understand Sequencing Rules and Evaluation Order Since C++17](35_Undefined_Behavior_Deep_Dive/Understand_sequencing_rules_and_evaluation_order_since_C++17.md)
- [Understand signed integer overflow UB and why it enables optimizations](35_Undefined_Behavior_Deep_Dive/Understand_signed_integer_overflow_UB_and_why_it_enables_optimizations.md)

### Cross-Platform Development

- [Abstract platform-specific atomic and memory model differences](36_Cross_Platform_Development/Abstract_platform-specific_atomic_and_memory_model_differences.md)
- [Design CI matrices for cross-platform testing](36_Cross_Platform_Development/Design_CI_matrices_for_cross-platform_testing_Windows_Linux_macOS_ARM.md)
- [Design Platform Abstraction Layers in C++](36_Cross_Platform_Development/Design_platform_abstraction_layers_in_C++.md)
- [Detect and Adapt to Library Availability Differences](36_Cross_Platform_Development/Detect_and_adapt_to_library_availability_differences.md)
- [Handle DLL and SO loading differences: LoadLibrary vs dlopen](36_Cross_Platform_Development/Handle_DLL_and_SO_loading_differences_LoadLibrary_vs_dlopen.md)
- [Handle wchar_t size differences between Windows and Linux](36_Cross_Platform_Development/Handle_wchar_t_size_differences_between_Windows_and_Linux.md)
- [Manage Filesystem Path Differences Across Windows and POSIX](36_Cross_Platform_Development/Manage_filesystem_path_differences_across_Windows_and_POSIX.md)
- [Use CMake toolchain files and presets for multi-platform builds](36_Cross_Platform_Development/Use_CMake_toolchain_files_and_presets_for_multi-platform_builds.md)
- [Use Compiler-Specific Extensions Safely with Abstraction Macros](36_Cross_Platform_Development/Use_compiler-specific_extensions_safely_with_abstraction_macros.md)
- [Use Conditional Compilation and Feature Detection Macros](36_Cross_Platform_Development/Use_conditional_compilation_and_feature_detection_macros.md)

### GPU & Heterogeneous Computing

- [Design GPU-Friendly Data Structures for Coalesced Access](37_GPU_and_Heterogeneous_Computing/Design_GPU-friendly_data_structures_for_coalesced_access.md)
- [Implement CPU-GPU task graphs for heterogeneous pipelines](37_GPU_and_Heterogeneous_Computing/Implement_CPU-GPU_task_graphs_for_heterogeneous_pipelines.md)
- [Integrate CUDA with Modern C++ for GPU Kernel Development](37_GPU_and_Heterogeneous_Computing/Integrate_CUDA_with_modern_C++_for_GPU_kernel_development.md)
- [Offload Computation with OpenMP Target Directives](37_GPU_and_Heterogeneous_Computing/Offload_computation_with_OpenMP_target_directives.md)
- [Optimize Host-Device Data Transfer Patterns](37_GPU_and_Heterogeneous_Computing/Optimize_host-device_data_transfer_patterns.md)
- [Profile GPU kernels with NSight and ROCProfiler](37_GPU_and_Heterogeneous_Computing/Profile_GPU_kernels_with_NSight_and_ROCProfiler.md)
- [Run ML model inference from C++ with ONNX Runtime](37_GPU_and_Heterogeneous_Computing/Run_ML_model_inference_from_C++_with_ONNX_Runtime.md)
- [Understand GPU memory hierarchy: registers, shared memory, L1, L2, global](37_GPU_and_Heterogeneous_Computing/Understand_GPU_memory_hierarchy_registers_shared_memory_L1_L2_global.md)
- [Use CUDA Cooperative Groups for Flexible Thread Synchronization](37_GPU_and_Heterogeneous_Computing/Use_CUDA_Cooperative_Groups_for_flexible_thread_synchronization.md)
- [Use OpenCL C++ Bindings for Vendor-Neutral GPU Programming](37_GPU_and_Heterogeneous_Computing/Use_OpenCL_C++_bindings_for_vendor-neutral_GPU_programming.md)
- [Use SYCL and oneAPI for Portable Heterogeneous Computing](37_GPU_and_Heterogeneous_Computing/Use_SYCL_and_oneAPI_for_portable_heterogeneous_computing.md)
- [Use Unified Shared Memory for Simplified GPU Programming](37_GPU_and_Heterogeneous_Computing/Use_unified_shared_memory_for_simplified_GPU_programming.md)
- [Use Vulkan Compute for portable GPU computing from C++](37_GPU_and_Heterogeneous_Computing/Use_Vulkan_Compute_for_portable_GPU_computing_from_Cpp.md)

### Low Latency & Real-Time C++

- [Avoid Memory Allocation in Hot Paths](38_Low_Latency_and_Real_Time/Avoid_memory_allocation_in_hot_paths.md)
- [Configure Real-Time Scheduling (SCHED_FIFO) for C++ Threads](38_Low_Latency_and_Real_Time/Configure_real-time_scheduling_SCHED_FIFO_for_C++_threads.md)
- [Implement adaptive spinning strategies: spin-then-yield-then-sleep](38_Low_Latency_and_Real_Time/Implement_adaptive_spinning_strategies_spin-then-yield-then-sleep.md)
- [Implement shared-memory IPC for inter-process low-latency communication](38_Low_Latency_and_Real_Time/Implement_shared-memory_IPC_for_inter-process_low-latency_communication.md)
- [Know the impact of system calls on latency and how to minimize them](38_Low_Latency_and_Real_Time/Know_the_impact_of_system_calls_on_latency_and_how_to_minimize_them.md)
- [Measure Tail Latency (p99/p99.9) Accurately](38_Low_Latency_and_Real_Time/Measure_tail_latency_p99_p999_accurately.md)
- [Pin Threads to CPU Cores and Use NUMA-Aware Allocation](38_Low_Latency_and_Real_Time/Pin_threads_to_CPU_cores_and_use_NUMA-aware_allocation.md)
- [Use Cache Warming and Prefetching in Latency-Critical Code](38_Low_Latency_and_Real_Time/Use_cache_warming_and_prefetching_in_latency_critical_code.md)
- [Use io_uring for low-latency IO without syscall overhead](38_Low_Latency_and_Real_Time/Use_io_uring_for_low-latency_IO_without_syscall_overhead.md)
- [Use isolcpus and nohz_full kernel parameters for latency isolation](38_Low_Latency_and_Real_Time/Use_isolcpus_and_nohz_full_kernel_parameters_for_latency_isolation.md)
- [Use Kernel Bypass Networking (DPDK) for Ultra-Low Latency](38_Low_Latency_and_Real_Time/Use_kernel_bypass_networking_DPDK_for_ultra-low_latency.md)
- [Use mlock and Huge Pages to Prevent Page Faults](38_Low_Latency_and_Real_Time/Use_mlock_and_huge_pages_to_prevent_page_faults.md)
- [Write Deterministic Execution Paths for Real-Time Code](38_Low_Latency_and_Real_Time/Write_deterministic_execution_paths_for_real-time_code.md)

### Serialization & Data Formats

- [Design schema evolution strategies for field addition, removal, and renumbering](39_Serialization_and_Data_Formats/Design_schema_evolution_strategies_for_field_addition_removal_and_renumbering.md)
- [Design self-describing wire formats with type tags and schema fingerprints](39_Serialization_and_Data_Formats/Design_self-describing_wire_formats_with_type_tags_and_schema_fingerprints.md)
- [Design versioned binary protocols with backward and forward compatibility](39_Serialization_and_Data_Formats/Design_versioned_binary_protocols_with_backward_and_forward_compatibility.md)
- [Implement JSON serialization with nlohmann-json, simdjson, and glaze](39_Serialization_and_Data_Formats/Implement_JSON_serialization_with_nlohmann-json_simdjson_and_glaze.md)
- [Implement XML and HTML parsing with streaming SAX-style and DOM approaches](39_Serialization_and_Data_Formats/Implement_XML_and_HTML_parsing_with_streaming_SAX-style_and_DOM_approaches.md)
- [Implement zero-copy deserialization with FlatBuffers and Cap'n Proto](39_Serialization_and_Data_Formats/Implement_zero-copy_deserialization_with_FlatBuffers_and_Capn_Proto.md)
- [Serialize and deserialize std::variant and polymorphic types](39_Serialization_and_Data_Formats/Serialize_and_deserialize_stdstdvariant_and_polymorphic_types.md)
- [Serialize floating-point values without losing precision](39_Serialization_and_Data_Formats/Serialize_floating-point_values_without_losing_precision.md)
- [Use MessagePack and CBOR for compact binary serialization](39_Serialization_and_Data_Formats/Use_MessagePack_and_CBOR_for_compact_binary_serialization.md)

### API & Library Design

- [Apply Hyrum's Law and understand implicit API contracts](40_API_and_Library_Design/Apply_Hyrums_Law_and_understand_implicit_API_contracts.md)
- [Deprecate and remove library APIs safely with `[[deprecated]]` and `= delete`](40_API_and_Library_Design/Deprecate_and_remove_library_APIs_safely_with_deprecated_and_delete.md)
- [Design allocator-aware containers and types](40_API_and_Library_Design/Design_allocator-aware_containers_and_types.md)
- [Design exception-safe vs noexcept library boundaries](40_API_and_Library_Design/Design_exception-safe_vs_noexcept_library_boundaries.md)
- [Design minimal, hard-to-misuse C++ APIs following Scott Meyers' principles](40_API_and_Library_Design/Design_minimal_hard-to-misuse_Cpp_APIs_following_Scott_Meyers_principles.md)
- [Generate documentation with Doxygen, Standardese, or hdoc](40_API_and_Library_Design/Generate_documentation_with_Doxygen_Standardese_or_hdoc.md)
- [Provide forward declaration headers to reduce compile times](40_API_and_Library_Design/Provide_forward_declaration_headers_to_reduce_compile_times.md)
- [Provide noexcept guarantees on move operations for container compatibility](40_API_and_Library_Design/Provide_noexcept_guarantees_on_move_operations_for_container_compatibility.md)
- [Test API usability with compile-fail tests using static_assert and SFINAE](40_API_and_Library_Design/Test_API_usability_with_compile-fail_tests_using_static_assert_and_SFINAE.md)

### Advanced Debugging Techniques

- [Analyze core dumps and minidumps post-mortem](41_Debugging_Advanced_Techniques/Analyze_core_dumps_and_minidumps_post-mortem.md)
- [Debug across library boundaries with mixed debug/release and symbol servers](41_Debugging_Advanced_Techniques/Debug_across_library_boundaries_with_mixed_debug-release_and_symbol_servers.md)
- [Debug memory corruption with patterns, guard pages, and red zones](41_Debugging_Advanced_Techniques/Debug_memory_corruption_with_patterns_guard_pages_and_red_zones.md)
- [Debug multi-threaded deadlocks with lock-order graphs and Helgrind](41_Debugging_Advanced_Techniques/Debug_multi-threaded_deadlocks_with_lock-order_graphs_and_Helgrind.md)
- [Debug optimized code and understand inlining, tail calls, and missing frames](41_Debugging_Advanced_Techniques/Debug_optimized_code_and_understand_inlining_tail_calls_and_missing_frames.md)
- [Profile and debug build times with -ftime-trace and ClangBuildAnalyzer](41_Debugging_Advanced_Techniques/Profile_and_debug_build_times_with_ftime-trace_and_ClangBuildAnalyzer.md)
- [Remote debug embedded targets with GDB server](41_Debugging_Advanced_Techniques/Remote_debug_embedded_targets_with_GDB_server.md)
- [Use time-travel debugging with rr record and replay](41_Debugging_Advanced_Techniques/Use_time-travel_debugging_with_rr_record_and_replay.md)
- [Write custom GDB and LLDB pretty-printers for project-specific types](41_Debugging_Advanced_Techniques/Write_custom_GDB_and_LLDB_pretty-printers_for_project-specific_types.md)

### Functional Programming Patterns in C++

- [Apply the expression template pattern for lazy evaluation](42_Functional_Programming_Patterns/Apply_the_expression_template_pattern_for_lazy_evaluation.md)
- [Design pure functions and referential transparency for testability](42_Functional_Programming_Patterns/Design_pure_functions_and_referential_transparency_for_testability.md)
- [Implement pattern matching manually with std::visit + overload sets](42_Functional_Programming_Patterns/Implement_pattern_matching_manually_with_stdstdvisit_overload_sets.md)
- [Implement persistent and immutable data structures in C++](42_Functional_Programming_Patterns/Implement_persistent_and_immutable_data_structures_in_Cpp.md)
- [Model recursive data types such as expression trees with std::variant and a box](42_Functional_Programming_Patterns/Model_recursive_data_types_such_as_expression_trees_with_stdvariant_and_a_box.md)
- [Use algebraic data types with std::variant as sum type and std::tuple as product type](42_Functional_Programming_Patterns/Use_algebraic_data_types_with_stdstdvariant_as_sum_type_and_stdstdtuple_as_produ.md)

### Numerics & Floating Point

- [Sum floating-point values accurately with Kahan and pairwise summation](43_Numerics_and_Floating_Point/Sum_floating-point_values_accurately_with_Kahan_and_pairwise_summation.md)

### Text, Strings & Unicode

- [Avoid std::locale pitfalls in parsing and character classification](44_Text_Strings_and_Unicode/Avoid_stdlocale_pitfalls_in_parsing_and_character_classification.md)

### Compilation Model & Linking

- [Understand COMDAT, weak symbols, and template instantiation deduplication](45_Compilation_Model_and_Linking/Understand_COMDAT_weak_symbols_and_template_instantiation_deduplication.md)
- [Use the preprocessor well: X-macros, `__VA_OPT__`, and include guards](45_Compilation_Model_and_Linking/Use_the_preprocessor_well_X-macros___VA_OPT___and_include_guards.md)

### Build It Yourself

- [Implement std::string with the small-string optimization](46_Build_It_Yourself/Implement_stdstring_with_the_small-string_optimization.md)

### Projects

- [Build a grep-like tool, part 2: search files and directories with std::filesystem](47_Projects/Build_a_grep-like_tool_part_2_search_files_and_directories_with_stdfilesystem.md)

### Modernizing Legacy Code

- [Migrate Boost and home-grown types to `std` where the semantics differ](48_Modernizing_Legacy_Code/Migrate_Boost_and_home-grown_types_to_std_where_the_semantics_differ.md)
- [Modernize a legacy program, part 3: raise the standard, then fix bugs on purpose](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_3_raise_the_standard_then_fix_bugs_on_purpose.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
- [Replace macros with `constexpr`, templates and `enum class`, and know which ones must stay](48_Modernizing_Legacy_Code/Replace_macros_with_constexpr_templates_and_enum_class_and_know_which_ones_must_stay.md)

### Algorithms and Data Structures

- [Group elements with union-find](49_Algorithms_and_Data_Structures/Group_elements_with_union-find.md)

## C++14

### Core Language Fundamentals

- [Understand trailing return types and when they are required](01_Core_Language_Fundamentals/Understand_trailing_return_types_and_when_they_are_required.md)

### Type System & Deduction

- [Understand `decltype` and `decltype(auto)`](02_Type_System_and_Deduction/Understand_decltype_and_decltypeauto.md)
- [Use Variable Templates as Type Trait Shorthands](02_Type_System_and_Deduction/Use_variable_templates_as_type_trait_shorthands.md)

### Templates & Generic Programming

- [Use `std::common_type` to Deduce the Common Type of a Set of Types](05_Templates_and_Generic_Programming/Use_stdcommon_type_to_deduce_the_common_type_of_a_set_of_types.md)

### Compile-Time Programming

- [Use `std::array` with `constexpr` to Generate Lookup Tables at Compile Time](06_Compile_Time_Programming/Use_stdarray_with_constexpr_to_generate_lookup_tables_at_compile_time.md)
- [Use `std::integral_constant` and Compile-Time Value Wrappers](06_Compile_Time_Programming/Use_stdintegral_constant_and_compile-time_value_wrappers.md)
- [Use `std::make_integer_sequence` and `std::index_sequence` for Compile-Time Iteration](06_Compile_Time_Programming/Use_stdmake_integer_sequence_and_stdindex_sequence_for_compile-time_iteration.md)
- [Write `constexpr` Functions That Work Both at Compile Time and Runtime](06_Compile_Time_Programming/Write_constexpr_functions_that_work_both_at_compile_time_and_runtime.md)

### Standard Library — Containers

- [Use std::array for fixed-size stack-allocated arrays](07_Standard_Library_Containers/Use_stdarray_for_fixed-size_stack-allocated_arrays.md)
- [Use transparent comparators for heterogeneous lookup in ordered containers](07_Standard_Library_Containers/Use_transparent_comparators_for_heterogeneous_lookup_in_ordered_containers.md)

### Standard Library — Utilities

- [Understand std::integer_sequence patterns for index tricks](09_Standard_Library_Utilities/Understand_stdstdinteger_sequence_patterns_for_index_tricks.md)

### Error Handling

- [Understand Exception Safety in Move-Only Types](11_Error_Handling/Understand_exception_safety_in_move-only_types.md)

### Lambda & Functional

- [Understand lambda capture modes: by value, by reference, and init-captures](13_Lambda_and_Functional/Understand_lambda_capture_modes_by_value_by_reference_and_init-captures.md)
- [Write generic lambdas and understand their template mechanics (C++14)](13_Lambda_and_Functional/Write_generic_lambdas_and_understand_their_template_mechanics_C++14.md)

### Best Practices & Idioms

- [Use std::exchange for implementing move semantics cleanly](17_Best_Practices_and_Idioms/Use_stdexchange_for_implementing_move_semantics_cleanly.md)

### Interoperability

- [Control object lifetime in pybind11 with return value policies, keep_alive and holders](28_Interoperability/Control_object_lifetime_in_pybind11_with_return_value_policies_keep_alive_and_holders.md)
- [Release the GIL in pybind11 extensions and prepare them for free-threaded Python](28_Interoperability/Release_the_GIL_in_pybind11_extensions_and_prepare_them_for_free-threaded_Python.md)

### AI-Assisted C++ Development

- [Apply AI tools to migrate C++ codebases between standards (C++14 to C++20)](32_AI_Assisted_Development/Apply_AI_tools_to_migrate_C++_codebases_between_standards_C++14_to_C++20.md)

### Embedded & Constrained Systems

- [Know MISRA C++ and AUTOSAR C++ Coding Standards](33_Embedded_and_Constrained_Systems/Know_MISRA_C++_and_AUTOSAR_C++_coding_standards.md)

### ABI & Binary Compatibility

- [Design ABI-Stable C++ Library Interfaces](34_ABI_and_Binary_Compatibility/Design_ABI-stable_C++_library_interfaces.md)
- [Understand What Changes Break ABI in C++ Libraries](34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md)

### Undefined Behavior Deep Dive

- [Understand Sequencing Rules and Evaluation Order Since C++17](35_Undefined_Behavior_Deep_Dive/Understand_sequencing_rules_and_evaluation_order_since_C++17.md)

### API & Library Design

- [Deprecate and remove library APIs safely with `[[deprecated]]` and `= delete`](40_API_and_Library_Design/Deprecate_and_remove_library_APIs_safely_with_deprecated_and_delete.md)

### Modernizing Legacy Code

- [Modernize a legacy program, part 2: replace raw ownership, macros and fixed-size strings](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_2_replace_raw_ownership_macros_and_fixed-size_strings.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
- [Replace owning raw pointers with `std::unique_ptr` without a big-bang rewrite](48_Modernizing_Legacy_Code/Replace_owning_raw_pointers_with_stdunique_ptr_without_a_big-bang_rewrite.md)

## C++11

### Core Language Fundamentals

- [Know how reinterpret_cast interacts with strict aliasing](01_Core_Language_Fundamentals/Know_how_reinterpret_cast_interacts_with_strict_aliasing.md)
- [Know how user-defined literals work and define your own](01_Core_Language_Fundamentals/Know_how_user-defined_literals_work_and_define_your_own.md)
- [Know how volatile differs from atomic and when each is appropriate](01_Core_Language_Fundamentals/Know_how_volatile_differs_from_atomic_and_when_each_is_appropriate.md)
- [Know implicit vs explicit default, copy, and move member generation rules](01_Core_Language_Fundamentals/Know_implicit_vs_explicit_default_copy_and_move_member_generation_rules.md)
- [Know the exact rules for when a destructor is implicitly deleted](01_Core_Language_Fundamentals/Know_the_exact_rules_for_when_a_destructor_is_implicitly_deleted.md)
- [Know the initialization order of global and static local variables](01_Core_Language_Fundamentals/Know_the_initialization_order_of_global_and_static_local_variables.md)
- [Know the initialization rules for static local variables and their thread-safety](01_Core_Language_Fundamentals/Know_the_initialization_rules_for_static_local_variables_and_their_thread-safety.md)
- [Know the lifetime extension rules for temporaries bound to const references](01_Core_Language_Fundamentals/Know_the_lifetime_extension_rules_for_temporaries_bound_to_const_references.md)
- [Know the rules for delegating constructors and their exception safety implications](01_Core_Language_Fundamentals/Know_the_rules_for_delegating_constructors_and_their_exception_safety_implicatio.md)
- [Organize code with namespaces: unnamed, inline, nested, and aliases](01_Core_Language_Fundamentals/Organize_code_with_namespaces_unnamed_inline_nested_and_aliases.md)
- [Understand constexpr variables and when they are evaluated at compile time](01_Core_Language_Fundamentals/Understand_constexpr_variables_and_when_they_are_evaluated_at_compile_time.md)
- [Understand function-try-blocks for catching exceptions from member initializers](01_Core_Language_Fundamentals/Understand_function-try-blocks_for_catching_exceptions_from_member_initializers.md)
- [Understand inheriting constructors and their limitations](01_Core_Language_Fundamentals/Understand_inheriting_constructors_and_their_limitations.md)
- [Understand integer literal suffixes and their effect on type deduction](01_Core_Language_Fundamentals/Understand_integer_literal_suffixes_and_their_effect_on_type_deduction.md)
- [Understand pack expansion in base class lists and using declarations](01_Core_Language_Fundamentals/Understand_pack_expansion_in_base_class_lists_and_using_declarations.md)
- [Understand scoped enums (enum class) and their advantages](01_Core_Language_Fundamentals/Understand_scoped_enums_enum_class_and_their_advantages.md)
- [Understand the difference between static_cast, reinterpret_cast, const_cast, and dynamic_cast](01_Core_Language_Fundamentals/Understand_the_difference_between_static_cast_reinterpret_cast_const_cast_and_dy.md)
- [Understand the interaction between const member functions and mutable members](01_Core_Language_Fundamentals/Understand_the_interaction_between_const_member_functions_and_mutable_members.md)
- [Understand the one definition rule (ODR) precisely](01_Core_Language_Fundamentals/Understand_the_one_definition_rule_ODR_precisely.md)
- [Use nullptr instead of NULL or 0 for null pointers](01_Core_Language_Fundamentals/Use_nullptr_instead_of_NULL_or_0_for_null_pointers.md)
- [Use range-based for loops correctly and know their caveats](01_Core_Language_Fundamentals/Use_range-based_for_loops_correctly_and_know_their_caveats.md)

### Type System & Deduction

- [Know all the ways a type can be incomplete and the rules around using incomplete types](02_Type_System_and_Deduction/Know_all_the_ways_a_type_can_be_incomplete_and_the_rules_around_using_incomplete.md)
- [Understand `decltype` and `decltype(auto)`](02_Type_System_and_Deduction/Understand_decltype_and_decltypeauto.md)
- [Understand `std::is_nothrow_move_constructible` and Its Effect on `std::vector`](02_Type_System_and_Deduction/Understand_stdis_nothrow_move_constructible_and_its_effect_on_vector.md)
- [Understand the Difference Between `std::decay` and `std::remove_reference`](02_Type_System_and_Deduction/Understand_the_difference_between_stddecay_and_stdremove_reference.md)
- [Understand the Interaction Between `auto` and `initializer_list` Deduction](02_Type_System_and_Deduction/Understand_the_interaction_between_auto_and_initializer_list_deduction.md)
- [Use `std::is_trivially_copyable` to Validate memcpy-Safe Types](02_Type_System_and_Deduction/Use_stdis_trivially_copyable_to_validate_memcpy-safe_types.md)
- [Use `std::remove_pointer` and `std::add_pointer` in Pointer Type Transformations](02_Type_System_and_Deduction/Use_stdremove_pointer_and_stdadd_pointer_in_pointer_type_transformations.md)
- [Use `std::type_index` for Runtime Type Keys in Maps](02_Type_System_and_Deduction/Use_stdtype_index_for_runtime_type_keys_in_maps.md)
- [Use `std::underlying_type` to Work with Enum Underlying Types](02_Type_System_and_Deduction/Use_stdunderlying_type_to_work_with_enum_underlying_types.md)

### Memory & Ownership

- [Know How to Use `std::allocator_traits` to Write Allocator-Aware Code](03_Memory_and_Ownership/Know_how_to_use_stdallocator_traits_to_write_allocator-aware_code.md)
- [Know the Rules of the Rule of Zero, Rule of Three, and Rule of Five](03_Memory_and_Ownership/Know_the_rules_of_the_Rule_of_Zero_Rule_of_Three_and_Rule_of_Five.md)
- [Know When `shared_ptr` Is Appropriate and Understand Its Overhead](03_Memory_and_Ownership/Know_when_shared_ptr_is_appropriate_and_understand_its_overhead.md)
- [Know When to Use Intrusive Reference Counting vs `std::shared_ptr`](03_Memory_and_Ownership/Know_when_to_use_intrusive_reference_counting_vs_stdshared_ptr.md)
- [Understand How Deleter Types Affect `unique_ptr` Size](03_Memory_and_Ownership/Understand_how_deleter_types_affect_unique_ptr_size.md)
- [Understand object lifetime and the four storage durations](03_Memory_and_Ownership/Understand_object_lifetime_and_the_four_storage_durations.md)
- [Understand std::owner_less for comparing weak_ptr in ordered containers](03_Memory_and_Ownership/Understand_stdstdowner_less_for_comparing_weak_ptr_in_ordered_containers.md)
- [Understand the operator new/delete Overloading and Class-Specific Allocators](03_Memory_and_Ownership/Understand_the_operator_newdelete_overloading_and_class-specific_allocators.md)
- [Understand the Small String Optimization (SSO) in std::string](03_Memory_and_Ownership/Understand_the_small_string_optimization_SSO_in_stdstring.md)
- [Use make_unique and make_shared Instead of Raw new](03_Memory_and_Ownership/Use_make_unique_and_make_shared_instead_of_raw_new.md)
- [Use std::unique_ptr as the Default Ownership Smart Pointer](03_Memory_and_Ownership/Use_stdunique_ptr_as_the_default_ownership_smart_pointer.md)
- [Use std::unique_ptr with Custom Deleters for Non-Heap Resources](03_Memory_and_Ownership/Use_stdunique_ptr_with_custom_deleters_for_non-heap_resources.md)
- [Use std::weak_ptr to Break Cyclic Ownership](03_Memory_and_Ownership/Use_stdweak_ptr_to_break_cyclic_ownership.md)

### Move Semantics & Value Categories

- [Know Ref-Qualified Member Functions and Overloading on `*this` Value Category](04_Move_Semantics_and_Value_Categories/Know_ref-qualified_member_functions_and_overloading_on_this_value_category.md)
- [Know That `std::initializer_list` Always Copies and Never Moves Elements](04_Move_Semantics_and_Value_Categories/Know_that_stdinitializer_list_always_copies_and_never_moves_elements.md)
- [Know When `return std::move(x)` Is Harmful and Prevents NRVO](04_Move_Semantics_and_Value_Categories/Know_when_return_stdmovex_is_harmful_and_prevents_NRVO.md)
- [Know When to Mark Functions `noexcept` and Its Performance Implications](04_Move_Semantics_and_Value_Categories/Know_when_to_mark_functions_noexcept_and_understand_its_performance_implications.md)
- [Master Perfect Forwarding with std::forward and Universal References](04_Move_Semantics_and_Value_Categories/Master_perfect_forwarding_with_stdforward_and_universal_references.md)
- [Understand Conditional `noexcept` and Its Impact on `std::vector` Reallocation](04_Move_Semantics_and_Value_Categories/Understand_conditional_noexcept_and_its_impact_on_stdvector_reallocation.md)
- [Understand Forwarding References vs Rvalue References Syntactically](04_Move_Semantics_and_Value_Categories/Understand_forwarding_references_vs_rvalue_references_syntactically.md)
- [Understand How Move Semantics Interact with Virtual Functions](04_Move_Semantics_and_Value_Categories/Understand_how_move_semantics_interact_with_virtual_functions.md)
- [Understand Moved-From State Guarantees in the Standard Library](04_Move_Semantics_and_Value_Categories/Understand_moved-from_state_guarantees_in_the_standard_library.md)
- [Understand Sink Parameters: When to Take by Value and When by Rvalue Reference](04_Move_Semantics_and_Value_Categories/Understand_sink_parameters_when_to_take_by_value_and_when_by_rvalue_reference.md)
- [Understand std::move and Why It Does Not Actually Move Anything](04_Move_Semantics_and_Value_Categories/Understand_stdmove_and_why_it_does_not_actually_move_anything.md)
- [Understand std::swap vs memberwise swap performance trade-offs](04_Move_Semantics_and_Value_Categories/Understand_stdstdswap_vs_memberwise_swap_performance_trade-offs.md)
- [Understand the Five Value Categories: lvalue, rvalue, xvalue, prvalue, glvalue](04_Move_Semantics_and_Value_Categories/Understand_the_five_value_categories_lvalue_rvalue_xvalue_prvalue_glvalue.md)
- [Write Correct Move Constructors and Move Assignment Operators](04_Move_Semantics_and_Value_Categories/Write_correct_move_constructors_and_move_assignment_operators.md)

### Templates & Generic Programming

- [Know the Curiously Recurring Template Pattern (CRTP) and Its Uses](05_Templates_and_Generic_Programming/Know_the_Curiously_Recurring_Template_Pattern_CRTP_and_its_uses.md)
- [Understand `std::initializer_list` Interaction with Template Deduction](05_Templates_and_Generic_Programming/Understand_stdinitializer_list_interaction_with_template_deduction.md)
- [Understand SFINAE and Know When to Replace It with Concepts](05_Templates_and_Generic_Programming/Understand_SFINAE_and_know_when_to_replace_it_with_Concepts.md)
- [Understand the Interaction Between Templates and Exceptions in Stack Unwinding](05_Templates_and_Generic_Programming/Understand_the_interaction_between_templates_and_exceptions_in_stack_unwinding.md)
- [Use `std::common_type` to Deduce the Common Type of a Set of Types](05_Templates_and_Generic_Programming/Use_stdcommon_type_to_deduce_the_common_type_of_a_set_of_types.md)
- [Use `std::declval` to Refer to Type Expressions Without Constructing Objects](05_Templates_and_Generic_Programming/Use_stddeclval_to_refer_to_type_expressions_without_constructing_objects.md)
- [Use `std::tuple` as a Type-Level Cons Cell for Compile-Time Type Lists](05_Templates_and_Generic_Programming/Use_stdtuple_as_a_type-level_cons_cell_for_compile-time_type_lists.md)
- [Use Variadic Templates and Parameter Packs Correctly](05_Templates_and_Generic_Programming/Use_variadic_templates_and_parameter_packs_correctly.md)
- [Write a Generic scope_exit RAII Guard Using Templates and Lambdas](05_Templates_and_Generic_Programming/Write_a_generic_scope_exit_RAII_guard_using_templates_and_lambdas.md)
- [Write Function Templates with Multiple Type Parameters](05_Templates_and_Generic_Programming/Write_function_templates_with_multiple_type_parameters.md)
- [Write Type-Erased Wrappers Using Templates](05_Templates_and_Generic_Programming/Write_type-erased_wrappers_using_templates.md)

### Compile-Time Programming

- [Build a Compile-Time Finite State Machine Using Template Specialization](06_Compile_Time_Programming/Build_a_compile-time_finite_state_machine_using_template_specialization.md)
- [Generate Dispatch Tables at Compile Time Using Parameter Pack Expansion](06_Compile_Time_Programming/Generate_dispatch_tables_at_compile_time_using_parameter_pack_expansion.md)
- [Understand `static_assert` and Its Role in Template Constraints](06_Compile_Time_Programming/Understand_static_assert_and_its_role_in_template_constraints.md)
- [Use `__cpp_*` Feature Test Macros to Detect Standard Library Features](06_Compile_Time_Programming/Use___cpp__feature_test_macros_to_detect_standard_library_features.md)
- [Use `std::array` with `constexpr` to Generate Lookup Tables at Compile Time](06_Compile_Time_Programming/Use_stdarray_with_constexpr_to_generate_lookup_tables_at_compile_time.md)
- [Use `std::integral_constant` and Compile-Time Value Wrappers](06_Compile_Time_Programming/Use_stdintegral_constant_and_compile-time_value_wrappers.md)
- [Write `constexpr` Functions That Work Both at Compile Time and Runtime](06_Compile_Time_Programming/Write_constexpr_functions_that_work_both_at_compile_time_and_runtime.md)

### Standard Library — Containers

- [Know std::bitset for fixed-size bit manipulation](07_Standard_Library_Containers/Know_stdbitset_for_fixed-size_bit_manipulation.md)
- [Know std::deque internals and when to prefer it over vector](07_Standard_Library_Containers/Know_stddeque_internals_and_when_to_prefer_it_over_vector.md)
- [Know when to use std::forward_list over std::list](07_Standard_Library_Containers/Know_when_to_use_stdforward_list_over_stdlist.md)
- [Understand `std::vector<bool>`'s non-standard behavior](07_Standard_Library_Containers/Understand_stdvectorbools_non-standard_behavior.md)
- [Use std::array for fixed-size stack-allocated arrays](07_Standard_Library_Containers/Use_stdarray_for_fixed-size_stack-allocated_arrays.md)
- [Use std::list only when stable iterators are required](07_Standard_Library_Containers/Use_stdlist_only_when_stable_iterators_are_required.md)
- [Use std::list::splice for O(1) node transfers between lists](07_Standard_Library_Containers/Use_stdlistsplice_for_O1_node_transfers_between_lists.md)
- [Use std::multimap and std::multiset for non-unique keys](07_Standard_Library_Containers/Use_stdmultimap_and_stdmultiset_for_non-unique_keys.md)
- [Use std::vector correctly: reserve, emplace_back, and iterator invalidation](07_Standard_Library_Containers/Use_stdvector_correctly_reserve_emplace_back_and_iterator_invalidation.md)

### Standard Library - Algorithms

- [Understand and use std::sort, partial_sort, nth_element, and stable_sort](08_Standard_Library_Algorithms/Understand_and_use_stdsort_partial_sort_nth_element_and_stable_sort.md)
- [Use std::accumulate and std::reduce with custom binary operations](08_Standard_Library_Algorithms/Use_stdaccumulate_and_stdreduce_with_custom_binary_operations.md)
- [Use std::adjacent_find and std::unique for duplicate detection](08_Standard_Library_Algorithms/Use_stdadjacent_find_and_stdunique_for_duplicate_detection.md)
- [Use std::copy_if, std::remove_if, and std::count_if with predicates](08_Standard_Library_Algorithms/Use_stdcopy_if_stdremove_if_and_stdcount_if_with_predicates.md)
- [Use std::iota for filling ranges with sequentially increasing values](08_Standard_Library_Algorithms/Use_stdiota_for_filling_ranges_with_sequentially_increasing_values.md)
- [Use std::is_sorted and is_sorted_until for pre-condition checking](08_Standard_Library_Algorithms/Use_stdis_sorted_and_is_sorted_until_for_pre-condition_checking.md)
- [Use std::merge and std::inplace_merge for sorted sequence merging](08_Standard_Library_Algorithms/Use_stdmerge_and_stdinplace_merge_for_sorted_sequence_merging.md)
- [Use std::minmax_element to find both extremes in a single pass](08_Standard_Library_Algorithms/Use_stdminmax_element_to_find_both_extremes_in_a_single_pass.md)
- [Use std::next_permutation and prev_permutation for combinatorial enumeration](08_Standard_Library_Algorithms/Use_stdnext_permutation_and_prev_permutation_for_combinatorial_enumeration.md)
- [Use std::partial_sum to compute prefix sums for range queries](08_Standard_Library_Algorithms/Use_stdpartial_sum_to_compute_prefix_sums_for_range_queries.md)
- [Use std::partition and stable_partition for in-place filtering](08_Standard_Library_Algorithms/Use_stdpartition_and_stable_partition_for_in-place_filtering.md)
- [Use std::rotate and std::rotate_copy for in-place cyclic shifting](08_Standard_Library_Algorithms/Use_stdrotate_and_stdrotate_copy_for_in-place_cyclic_shifting.md)
- [Use std::transform with output iterator adaptors](08_Standard_Library_Algorithms/Use_stdtransform_with_output_iterator_adaptors.md)
- [Use std::transform, std::for_each, and std::generate correctly](08_Standard_Library_Algorithms/Use_stdtransform_stdfor_each_and_stdgenerate_correctly.md)

### Standard Library — Utilities

- [Do file I/O correctly: text vs binary mode, error checks, and buffering](09_Standard_Library_Utilities/Do_file_IO_correctly_text_vs_binary_mode_error_checks_and_buffering.md)
- [Know std::function and its performance characteristics](09_Standard_Library_Utilities/Know_stdfunction_and_its_performance_characteristics.md)
- [Read input robustly with iostreams: stream state, getline, and the eof() loop bug](09_Standard_Library_Utilities/Read_input_robustly_with_iostreams_stream_state_getline_and_the_eof_loop_bug.md)
- [Use std::addressof to safely get an object's address despite operator& overloads](09_Standard_Library_Utilities/Use_stdaddressof_to_safely_get_an_objects_address_despite_operator_overloads.md)
- [Use std::chrono for time measurement and duration arithmetic](09_Standard_Library_Utilities/Use_stdchrono_for_time_measurement_and_duration_arithmetic.md)
- [Use std::hash and define custom hash specializations](09_Standard_Library_Utilities/Use_stdhash_and_define_custom_hash_specializations.md)
- [Use std::initializer_list correctly in constructors and assignment](09_Standard_Library_Utilities/Use_stdinitializer_list_correctly_in_constructors_and_assignment.md)
- [Use std::numeric_limits to write portable numeric code](09_Standard_Library_Utilities/Use_stdnumeric_limits_to_write_portable_numeric_code.md)
- [Use std::random_device and mt19937 for high-quality random number generation](09_Standard_Library_Utilities/Use_stdrandom_device_and_mt19937_for_high-quality_random_number_generation.md)
- [Use std::ratio for compile-time rational arithmetic](09_Standard_Library_Utilities/Use_stdratio_for_compile-time_rational_arithmetic.md)
- [Use std::reference_wrapper for storing references in containers](09_Standard_Library_Utilities/Use_stdreference_wrapper_for_storing_references_in_containers.md)
- [Use std::tie for lexicographic comparison of multiple struct members](09_Standard_Library_Utilities/Use_stdtie_for_lexicographic_comparison_of_multiple_struct_members.md)
- [Use std::tuple and std::get for heterogeneous value grouping](09_Standard_Library_Utilities/Use_stdtuple_and_stdget_for_heterogeneous_value_grouping.md)

### Concurrency & Parallelism

- [Avoid false sharing with cache-line padding in concurrent data structures](10_Concurrency_and_Parallelism/Avoid_false_sharing_with_cache-line_padding_in_concurrent_data_structures.md)
- [Implement a concurrent hash map using striped locking](10_Concurrency_and_Parallelism/Implement_a_concurrent_hash_map_using_striped_locking.md)
- [Implement a lock-free stack using compare_exchange_weak](10_Concurrency_and_Parallelism/Implement_a_lock-free_stack_using_compare_exchange_weak.md)
- [Implement a thread-safe singleton using std::call_once](10_Concurrency_and_Parallelism/Implement_a_thread-safe_singleton_using_stdcall_once.md)
- [Implement a wait-free data structure using fetch_add](10_Concurrency_and_Parallelism/Implement_a_wait-free_data_structure_using_fetch_add.md)
- [Understand and avoid TOCTOU races in concurrent code](10_Concurrency_and_Parallelism/Understand_and_avoid_TOCTOU_races_in_concurrent_code.md)
- [Understand DRF-SC: Data-Race Freedom Implies Sequential Consistency](10_Concurrency_and_Parallelism/Understand_DRF-SC_Data_Race_Freedom_implies_Sequential_Consistency.md)
- [Understand Epoch-Based Memory Reclamation for Lock-Free Data Structures](10_Concurrency_and_Parallelism/Understand_epoch-based_memory_reclamation_for_lock-free_data_structures.md)
- [Understand memory fences and std::atomic_thread_fence](10_Concurrency_and_Parallelism/Understand_memory_fences_and_stdatomic_thread_fence.md)
- [Understand memory fences and std::atomic_thread_fence (Part 2 - Advanced)](10_Concurrency_and_Parallelism/Understand_memory_fences_and_stdatomic_thread_fence_2.md)
- [Understand the C++ memory model and happens-before relationships](10_Concurrency_and_Parallelism/Understand_the_C++_memory_model_and_happens-before_relationships.md)
- [Use `std::promise<void>` for one-shot thread synchronization signals](10_Concurrency_and_Parallelism/Use_stdpromisevoid_for_one-shot_thread_synchronization_signals.md)
- [Use lock-free data structures with correct memory ordering](10_Concurrency_and_Parallelism/Use_lock-free_data_structures_with_correct_memory_ordering.md)
- [Use relaxed atomics correctly for counters and statistics](10_Concurrency_and_Parallelism/Use_relaxed_atomics_correctly_for_counters_and_statistics.md)
- [Use std::async with a thread pool pattern for task parallelism](10_Concurrency_and_Parallelism/Use_stdasync_with_a_thread_pool_pattern_for_task_parallelism.md)
- [Use std::atomic for lock-free operations on simple types](10_Concurrency_and_Parallelism/Use_stdatomic_for_lock-free_operations_on_simple_types.md)
- [Use std::atomic_flag as the simplest lock-free primitive](10_Concurrency_and_Parallelism/Use_stdatomic_flag_as_the_simplest_lock-free_primitive.md)
- [Use std::condition_variable for thread synchronization](10_Concurrency_and_Parallelism/Use_stdcondition_variable_for_thread_synchronization.md)
- [Use std::future and std::promise for async result passing](10_Concurrency_and_Parallelism/Use_stdfuture_and_stdpromise_for_async_result_passing.md)
- [Use std::future::wait_for for polling with a timeout](10_Concurrency_and_Parallelism/Use_stdfuturewait_for_for_polling_with_a_timeout.md)
- [Use std::mutex, std::lock_guard, and std::unique_lock correctly](10_Concurrency_and_Parallelism/Use_stdmutex_stdlock_guard_and_stdunique_lock_correctly.md)
- [Use std::packaged_task for deferred execution with future results](10_Concurrency_and_Parallelism/Use_stdpackaged_task_for_deferred_execution_with_future_results.md)
- [Use std::thread correctly and always join or detach](10_Concurrency_and_Parallelism/Use_stdthread_correctly_and_always_join_or_detach.md)
- [Use thread-local storage for per-thread state](10_Concurrency_and_Parallelism/Use_thread-local_storage_for_per-thread_state.md)
- [Use work-stealing thread pools for load-balanced parallel tasks](10_Concurrency_and_Parallelism/Use_work-stealing_thread_pools_for_load-balanced_parallel_tasks.md)

### Error Handling

- [Design Error Hierarchies with Error Domains for Large Codebases](11_Error_Handling/Design_error_hierarchies_with_error_domains_for_large_codebases.md)
- [Design Structured Error Propagation Across Library Boundaries](11_Error_Handling/Design_structured_error_propagation_across_library_boundaries.md)
- [Know the Difference Between `noexcept` Operator and `noexcept` Specifier](11_Error_Handling/Know_the_difference_between_noexcept_operator_and_noexcept_specifier.md)
- [Nest exceptions with std::throw_with_nested for diagnostic chains](11_Error_Handling/Nest_exceptions_with_stdthrow_with_nested_for_diagnostic_chains.md)
- [Understand `std::error_condition` vs `std::error_code` and When to Use Each](11_Error_Handling/Understand_stderror_condition_vs_stderror_code_and_when_to_use_each.md)
- [Understand and use std::terminate, std::abort, and terminate handlers](11_Error_Handling/Understand_and_use_stdterminate_stdabort_and_terminate_handlers.md)
- [Understand Exception Safety in Move-Only Types](11_Error_Handling/Understand_exception_safety_in_move-only_types.md)
- [Use custom exception classes in a hierarchy with std::exception base](11_Error_Handling/Use_custom_exception_classes_in_a_hierarchy_with_stdexception_base.md)
- [Use std::error_code and std::error_category for system error handling](11_Error_Handling/Use_stderror_code_and_stderror_category_for_system_error_handling.md)
- [Use std::exception_ptr for cross-thread exception propagation](11_Error_Handling/Use_stdexception_ptr_for_cross-thread_exception_propagation.md)
- [Use std::system_error and its integration with std::error_code](11_Error_Handling/Use_stdsystem_error_and_its_integration_with_stderror_code.md)
- [Write correct exception-safe code using RAII and strong/basic guarantees](11_Error_Handling/Write_correct_exception-safe_code_using_RAII_and_strongbasic_guarantees.md)
- [Write noexcept exception specifications correctly and propagate them](11_Error_Handling/Write_noexcept_exception_specifications_correctly_and_propagate_them.md)

### Modern OOP Patterns

- [Apply the Builder pattern using method chaining and C++ return *this idiom](12_Modern_OOP_Patterns/Apply_the_Builder_pattern_using_method_chaining_and_C++_return_this_idiom.md)
- [Implement copy-on-write semantics for large shared objects](12_Modern_OOP_Patterns/Implement_copy-on-write_semantics_for_large_shared_objects.md)
- [Implement the Observer pattern with type-safe signal/slot semantics](12_Modern_OOP_Patterns/Implement_the_Observer_pattern_with_type-safe_signalslot_semantics.md)
- [Understand object slicing and how to prevent it](12_Modern_OOP_Patterns/Understand_object_slicing_and_how_to_prevent_it.md)
- [Use mixins through CRTP or inheritance to compose behavior](12_Modern_OOP_Patterns/Use_mixins_through_CRTP_or_inheritance_to_compose_behavior.md)
- [Use override and final explicitly on virtual functions](12_Modern_OOP_Patterns/Use_override_and_final_explicitly_on_virtual_functions.md)
- [Use std::enable_shared_from_this for safe shared_ptr from this](12_Modern_OOP_Patterns/Use_stdenable_shared_from_this_for_safe_shared_ptr_from_this.md)
- [Use the Null Object pattern to avoid null pointer checks throughout code](12_Modern_OOP_Patterns/Use_the_Null_Object_pattern_to_avoid_null_pointer_checks_throughout_code.md)

### Lambda & Functional

- [Understand lambda capture modes: by value, by reference, and init-captures](13_Lambda_and_Functional/Understand_lambda_capture_modes_by_value_by_reference_and_init-captures.md)
- [Understand the closure type's special member functions](13_Lambda_and_Functional/Understand_the_closure_types_special_member_functions.md)
- [Use immediately invoked lambdas for complex variable initialization](13_Lambda_and_Functional/Use_immediately_invoked_lambdas_for_complex_variable_initialization.md)
- [Use lambdas as custom deleters for smart pointers](13_Lambda_and_Functional/Use_lambdas_as_custom_deleters_for_smart_pointers.md)
- [Write a memoization wrapper using templates and std::unordered_map](13_Lambda_and_Functional/Write_a_memoization_wrapper_using_templates_and_stdunordered_map.md)
- [Write stateful lambdas and understand their mutable semantics](13_Lambda_and_Functional/Write_stateful_lambdas_and_understand_their_mutable_semantics.md)

### Best Practices & Idioms

- [Apply const-propagation through pointer and reference members](17_Best_Practices_and_Idioms/Apply_const-propagation_through_pointer_and_reference_members.md)
- [Recognize deprecated and removed features when reading older code](17_Best_Practices_and_Idioms/Recognize_deprecated_and_removed_features_when_reading_older_code.md)
- [Understand the as-if rule and what the compiler is allowed to optimize](17_Best_Practices_and_Idioms/Understand_the_as-if_rule_and_what_the_compiler_is_allowed_to_optimize.md)
- [Understand the Lakos Rule: noexcept for narrow contracts](17_Best_Practices_and_Idioms/Understand_the_Lakos_Rule_noexcept_for_narrow_contracts.md)
- [Use enum class bitmasks safely with a library helper](17_Best_Practices_and_Idioms/Use_enum_class_bitmasks_safely_with_a_library_helper.md)

### Tooling & Debugging

- [Use static analysis with clang-tidy for modernization and readability checks](18_Tooling_and_Debugging/Use_static_analysis_with_clang-tidy_for_modernization_and_readability_checks.md)
- [Use Valgrind/Helgrind for memory and thread error detection](18_Tooling_and_Debugging/Use_ValgrindHelgrind_for_memory_and_thread_error_detection.md)

### Performance & CPU Architecture

- [Understand loop vectorization and how to write vectorization-friendly code](21_Performance_and_CPU_Architecture/Understand_loop_vectorization_and_how_to_write_vectorization-friendly_code.md)
- [Use compile-time CPU feature detection with __builtin_cpu_supports](21_Performance_and_CPU_Architecture/Use_compile-time_CPU_feature_detection_with___builtin_cpu_supports.md)
- [Use hot/cold function splitting with [[gnu::hot]] and [[gnu::cold]]](21_Performance_and_CPU_Architecture/Use_hotcold_function_splitting_with_gnuhot_and_gnucold.md)

### Networking & I/O

- [Handle DNS resolution asynchronously without blocking the event loop](22_Networking_and_IO/Handle_DNS_resolution_asynchronously_without_blocking_the_event_loop.md)
- [Wrap POSIX sockets in RAII for safe resource management](22_Networking_and_IO/Wrap_POSIX_sockets_in_RAII_for_safe_resource_management.md)
- [Write a POSIX TCP server with RAII socket wrappers](22_Networking_and_IO/Write_a_POSIX_TCP_server_with_RAII_socket_wrappers.md)

### Safety & Security

- [Understand and prevent race conditions in security-critical code](23_Safety_and_Security/Understand_and_prevent_race_conditions_in_security-critical_code.md)
- [Use OS entropy sources correctly: std::random_device and /dev/urandom](23_Safety_and_Security/Use_OS_entropy_sources_correctly_stdrandom_device_and_devurandom.md)

### Design Patterns - Modern Takes

- [Implement Command undo/redo with a deque-based bounded history](25_Design_Patterns_Modern_Takes/Implement_Command_undoredo_with_a_deque-based_bounded_history.md)
- [Implement Command undo/redo with lambda commands instead of virtual interfaces](25_Design_Patterns_Modern_Takes/Implement_Command_undoredo_with_lambda_commands_instead_of_virtual_interfaces.md)
- [Implement the Command pattern with undo/redo using move semantics](25_Design_Patterns_Modern_Takes/Implement_the_Command_pattern_with_undoredo_using_move_semantics.md)
- [Implement the Memento pattern for state snapshots with value semantics](25_Design_Patterns_Modern_Takes/Implement_the_Memento_pattern_for_state_snapshots_with_value_semantics.md)
- [Implement the Strategy pattern using std::function and template policies](25_Design_Patterns_Modern_Takes/Implement_the_Strategy_pattern_using_stdfunction_and_template_policies.md)

### Testing & Verification

- [Use property-based testing with RapidCheck to find edge cases](27_Testing_and_Verification/Use_property-based_testing_with_RapidCheck_to_find_edge_cases.md)

### Interoperability

- [Compile C++ to WebAssembly with Emscripten (Part 2: Bindings and Memory)](28_Interoperability/Compile_C++_to_WebAssembly_with_Emscripten_2.md)
- [Set up a pybind11 build with CMake and scikit-build](28_Interoperability/Set_up_a_pybind11_build_with_CMake_and_scikit-build.md)
- [Use COM (Component Object Model) on Windows from modern C++](28_Interoperability/Use_COM_Component_Object_Model_on_Windows_from_modern_C++.md)

### OOP Design

- [Design callback interfaces using std::function, templates, and type erasure](29_OOP_Design/Design_callback_interfaces_using_std-function_templates_and_type_erasure.md)
- [Design enums and enum classes for type-safe state machines](29_OOP_Design/Design_enums_and_enum_classes_for_type-safe_state_machines.md)
- [Implement the Singleton pattern correctly in modern C++ (Meyers Singleton)](29_OOP_Design/Implement_the_Singleton_pattern_correctly_in_modern_C++_Meyers_Singleton.md)

### Project Architecture

- [Build tool UIs with Dear ImGui's immediate-mode model](31_Project_Architecture/Build_tool_UIs_with_Dear_ImGuis_immediate-mode_model.md)
- [Parse command-line arguments with CLI11](31_Project_Architecture/Parse_command-line_arguments_with_CLI11.md)

### AI-Assisted C++ Development

- [Validate AI-generated C++ code - common pitfalls and verification strategies](32_AI_Assisted_Development/Validate_AI-generated_C++_code_-_common_pitfalls_and_verification_strategies.md)

### ABI & Binary Compatibility

- [Control Symbol Visibility for Shared Libraries](34_ABI_and_Binary_Compatibility/Control_symbol_visibility_for_shared_libraries.md)
- [Design ABI-Stable C++ Library Interfaces](34_ABI_and_Binary_Compatibility/Design_ABI-stable_C++_library_interfaces.md)
- [Implement SO and DLL Versioning Strategies](34_ABI_and_Binary_Compatibility/Implement_SO_and_DLL_versioning_strategies.md)
- [Understand the libstdc++ dual ABI and `_GLIBCXX_USE_CXX11_ABI`](34_ABI_and_Binary_Compatibility/Understand_the_libstdc++_dual_ABI_and_GLIBCXX_USE_CXX11_ABI.md)
- [Understand What Changes Break ABI in C++ Libraries](34_ABI_and_Binary_Compatibility/Understand_what_changes_break_ABI_in_C++_libraries.md)
- [Use extern "C" Wrappers for Stable FFI Boundaries](34_ABI_and_Binary_Compatibility/Use_extern_C_wrappers_for_stable_FFI_boundaries.md)
- [Use Inline Namespace Versioning for ABI Evolution](34_ABI_and_Binary_Compatibility/Use_inline_namespace_versioning_for_ABI_evolution.md)

### Undefined Behavior Deep Dive

- [Know Union Type-Punning Rules and C vs C++ Differences](35_Undefined_Behavior_Deep_Dive/Know_union_type-punning_rules_and_C_vs_C++_differences.md)
- [Understand forward progress and why infinite loops without side effects are UB](35_Undefined_Behavior_Deep_Dive/Understand_forward_progress_and_why_infinite_loops_without_side_effects_are_UB.md)
- [Understand Sequencing Rules and Evaluation Order Since C++17](35_Undefined_Behavior_Deep_Dive/Understand_sequencing_rules_and_evaluation_order_since_C++17.md)

### Cross-Platform Development

- [Handle POSIX signals safely with async-signal-safe code](36_Cross_Platform_Development/Handle_POSIX_signals_safely_with_async-signal-safe_code.md)
- [Understand Threading Model Differences and std::thread Portability](36_Cross_Platform_Development/Understand_threading_model_differences_and_stdthread_portability.md)

### API & Library Design

- [Provide noexcept guarantees on move operations for container compatibility](40_API_and_Library_Design/Provide_noexcept_guarantees_on_move_operations_for_container_compatibility.md)

### Numerics & Floating Point

- [Compare floating-point values correctly with ULPs and relative tolerances](43_Numerics_and_Floating_Point/Compare_floating-point_values_correctly_with_ULPs_and_relative_tolerances.md)
- [Get reproducible random numbers: engines are portable, distributions are not](43_Numerics_and_Floating_Point/Get_reproducible_random_numbers_engines_are_portable_distributions_are_not.md)
- [Understand IEEE 754: representation, rounding, NaN, signed zero, and subnormals](43_Numerics_and_Floating_Point/Understand_IEEE_754_representation_rounding_NaN_signed_zero_and_subnormals.md)
- [Use std::fma and control floating-point contraction](43_Numerics_and_Floating_Point/Use_stdfma_and_control_floating-point_contraction.md)

### Text, Strings & Unicode

- [Know why std::regex is slow and when to use CTRE or RE2](44_Text_Strings_and_Unicode/Know_why_stdregex_is_slow_and_when_to_use_CTRE_or_RE2.md)

### Compilation Model & Linking

- [Understand what runs before main and after it returns](45_Compilation_Model_and_Linking/Understand_what_runs_before_main_and_after_it_returns.md)

### Modernizing Legacy Code

- [Break dependencies in legacy code with link, preprocessor, object and template seams](48_Modernizing_Legacy_Code/Break_dependencies_in_legacy_code_with_link_preprocessor_object_and_template_seams.md)
- [Migrate Boost and home-grown types to `std` where the semantics differ](48_Modernizing_Legacy_Code/Migrate_Boost_and_home-grown_types_to_std_where_the_semantics_differ.md)
- [Modernize a legacy program, part 2: replace raw ownership, macros and fixed-size strings](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_2_replace_raw_ownership_macros_and_fixed-size_strings.md)
- [Raise the `-std` level one step at a time and keep mixed-standard builds linkable](48_Modernizing_Legacy_Code/Raise_the_-std_level_one_step_at_a_time_and_keep_mixed-standard_builds_linkable.md)
- [Replace C-style casts and find the ones that act as `reinterpret_cast`](48_Modernizing_Legacy_Code/Replace_C-style_casts_and_find_the_ones_that_act_as_reinterpret_cast.md)
- [Replace macros with `constexpr`, templates and `enum class`, and know which ones must stay](48_Modernizing_Legacy_Code/Replace_macros_with_constexpr_templates_and_enum_class_and_know_which_ones_must_stay.md)
- [Replace owning raw pointers with `std::unique_ptr` without a big-bang rewrite](48_Modernizing_Legacy_Code/Replace_owning_raw_pointers_with_stdunique_ptr_without_a_big-bang_rewrite.md)
- [Replace platform threads, `volatile` flags and hand-rolled double-checked locking](48_Modernizing_Legacy_Code/Replace_platform_threads_volatile_flags_and_hand-rolled_double-checked_locking.md)

## C++98 and C++03

### Core Language Fundamentals

- [Know argument-dependent lookup (ADL) and its implications](01_Core_Language_Fundamentals/Know_argument-dependent_lookup_ADL_and_its_implications.md)
- [Know how integer promotion and usual arithmetic conversions work](01_Core_Language_Fundamentals/Know_how_integer_promotion_and_usual_arithmetic_conversions_work.md)
- [Know the initialization order of global and static local variables](01_Core_Language_Fundamentals/Know_the_initialization_order_of_global_and_static_local_variables.md)
- [Know the lifetime extension rules for temporaries bound to const references](01_Core_Language_Fundamentals/Know_the_lifetime_extension_rules_for_temporaries_bound_to_const_references.md)
- [Know the rules for default arguments, and why overrides don't change them](01_Core_Language_Fundamentals/Know_the_rules_for_default_arguments_and_why_overrides_dont_change_them.md)
- [Organize code with namespaces: unnamed, inline, nested, and aliases](01_Core_Language_Fundamentals/Organize_code_with_namespaces_unnamed_inline_nested_and_aliases.md)
- [Use pointers to data members and member functions](01_Core_Language_Fundamentals/Use_pointers_to_data_members_and_member_functions.md)

### Memory & Ownership

- [Understand Strict Aliasing Rules and Their Impact on Optimization](03_Memory_and_Ownership/Understand_strict_aliasing_rules_and_their_impact_on_optimization.md)

### Standard Library - Algorithms

- [Use std::transform with output iterator adaptors](08_Standard_Library_Algorithms/Use_stdtransform_with_output_iterator_adaptors.md)
- [Use std::transform, std::for_each, and std::generate correctly](08_Standard_Library_Algorithms/Use_stdtransform_stdfor_each_and_stdgenerate_correctly.md)

### Text, Strings & Unicode

- [Avoid std::locale pitfalls in parsing and character classification](44_Text_Strings_and_Unicode/Avoid_stdlocale_pitfalls_in_parsing_and_character_classification.md)
- [Write a custom std::streambuf for tee, counting, and adapter streams](44_Text_Strings_and_Unicode/Write_a_custom_stdstreambuf_for_tee_counting_and_adapter_streams.md)

### Compilation Model & Linking

- [Understand COMDAT, weak symbols, and template instantiation deduplication](45_Compilation_Model_and_Linking/Understand_COMDAT_weak_symbols_and_template_instantiation_deduplication.md)
- [Understand the translation phases from preprocessing to linking](45_Compilation_Model_and_Linking/Understand_the_translation_phases_from_preprocessing_to_linking.md)

### Modernizing Legacy Code

- [Modernize a legacy program, part 1: pin its behavior with a golden-master test](48_Modernizing_Legacy_Code/Modernize_a_legacy_program_part_1_pin_its_behavior_with_a_golden-master_test.md)

## Not in the standard

Technical specifications, proposals and library extensions that are not part of any published standard, including C++26.

### Concurrency & Parallelism

- [Understand std::synchronized_value for mutex-wrapped data access](10_Concurrency_and_Parallelism/Understand_stdstdsynchronized_value_for_mutex-wrapped_data_access.md) (Concurrency TS 2, ISO/IEC TS 9922:2024)

### std::execution & Senders/Receivers

- [Use stdexec::split to multicast a sender, and know its C++26 replacement](19_Std_Execution_and_Senders_Receivers/Use_stdexecsplit_to_multicast_a_sender_and_know_its_C++26_replacement.md) (stdexec extension; removed from the C++26 draft in 2025)

### Reflection (C++26)

- [Understand token injection and code injection proposals](20_Reflection_Cpp26/Understand_token_injection_and_code_injection_proposals.md) (proposal P3294, for a later standard)

### Networking & I/O

- [Use std::net (Networking TS) when available for portable async networking](22_Networking_and_IO/Use_stdnet_Networking_TS_when_available_for_portable_async_networking.md) (Networking TS)

### Standard Library — New in C++23/26

- [See what C++29 has adopted so far](26_Standard_Library_New_Cpp23_26/See_what_C++29_has_adopted_so_far.md) (C++29 working draft)
