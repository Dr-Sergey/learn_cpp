# Projects

Multi-part projects that combine topics from across the guide into complete programs: a `grep`-like command-line tool, a JSON library, an interpreter for a small language, a key-value store with crash recovery, and an HTTP server. Each part is a self-contained program that compiles and runs on its own, and each project builds up step by step: first a design that can be tested, then features, then robustness and performance.

**Topics:** 15

## Contents

- [Build a grep-like tool, part 1: parse arguments and report errors with std::expected](Build_a_grep-like_tool_part_1_parse_arguments_and_report_errors_with_stdexpected.md)
- [Build a grep-like tool, part 2: search files and directories with std::filesystem](Build_a_grep-like_tool_part_2_search_files_and_directories_with_stdfilesystem.md)
- [Build a grep-like tool, part 3: test the core and measure search algorithms](Build_a_grep-like_tool_part_3_test_the_core_and_measure_search_algorithms.md)
- [Build a JSON library, part 1: model values with std::variant and recursive types](Build_a_JSON_library_part_1_model_values_with_stdvariant_and_recursive_types.md)
- [Build a JSON library, part 2: parse with recursive descent and precise errors](Build_a_JSON_library_part_2_parse_with_recursive_descent_and_precise_errors.md)
- [Build a JSON library, part 3: serialize, round-trip numbers, and fuzz the parser](Build_a_JSON_library_part_3_serialize_round-trip_numbers_and_fuzz_the_parser.md)
- [Build a key-value store, part 1: an append-only log with checksummed records](Build_a_key-value_store_part_1_an_append-only_log_with_checksummed_records.md)
- [Build a key-value store, part 2: recover from crashes and compact the log](Build_a_key-value_store_part_2_recover_from_crashes_and_compact_the_log.md)
- [Build a key-value store, part 3: concurrent readers and durable writes](Build_a_key-value_store_part_3_concurrent_readers_and_durable_writes.md)
- [Build an HTTP server, part 1: parse HTTP/1.1 requests incrementally](Build_an_HTTP_server_part_1_parse_HTTP_1_1_requests_incrementally.md)
- [Build an HTTP server, part 2: route requests and build responses](Build_an_HTTP_server_part_2_route_requests_and_build_responses.md)
- [Build an HTTP server, part 3: serve connections on a thread pool and shut down cleanly](Build_an_HTTP_server_part_3_serve_connections_on_a_thread_pool_and_shut_down_cleanly.md)
- [Build an interpreter, part 1: tokenize and parse expressions with a Pratt parser](Build_an_interpreter_part_1_tokenize_and_parse_expressions_with_a_Pratt_parser.md)
- [Build an interpreter, part 2: evaluate statements with scopes and runtime errors](Build_an_interpreter_part_2_evaluate_statements_with_scopes_and_runtime_errors.md)
- [Build an interpreter, part 3: add functions, closures, and recursion](Build_an_interpreter_part_3_add_functions_closures_and_recursion.md)

## Notes

- Read the parts of a project in order. Each part repeats the code it needs from earlier parts, so it also stands alone.
- The projects share a design: logic that can be tested without I/O at the core, and I/O at the edges. Each part explains its choice of error handling, such as `std::expected` for the grep tool's arguments and the JSON parser, a status value from the HTTP parser, and exceptions for runtime errors in the interpreter.
- Most parts end with exercises, and the last part of each project describes how production implementations go further. Extending a working program is the fastest way to make the techniques your own.
- The projects use only the standard library, plus operating-system calls where standard C++ has none: sockets in the HTTP server, and `fsync` or `_commit` in the key-value store. The **Standard** line of each part gives the C++ version it needs.
