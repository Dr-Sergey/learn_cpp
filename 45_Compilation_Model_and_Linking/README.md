# Compilation Model & Linking

What happens between your source files and a running program: the translation phases, how the linker resolves symbols, static versus shared libraries, position-independent code and the PLT/GOT, how duplicate template instantiations are merged, using the preprocessor responsibly, symbol interposition, what runs before `main` and after it returns, and unity builds.

**Topics:** 9

## Contents

- [Choose between static and shared libraries and understand link order](Choose_between_static_and_shared_libraries_and_understand_link_order.md)
- [Diagnose linker errors: undefined reference, multiple definition, and ODR violations](Diagnose_linker_errors_undefined_reference_multiple_definition_and_ODR_violations.md)
- [Understand -fPIC, the PLT/GOT, and lazy binding](Understand_-fPIC_the_PLT_GOT_and_lazy_binding.md)
- [Understand COMDAT, weak symbols, and template instantiation deduplication](Understand_COMDAT_weak_symbols_and_template_instantiation_deduplication.md)
- [Understand the translation phases from preprocessing to linking](Understand_the_translation_phases_from_preprocessing_to_linking.md)
- [Understand what runs before main and after it returns](Understand_what_runs_before_main_and_after_it_returns.md)
- [Use LD_PRELOAD and symbol interposition for testing and instrumentation](Use_LD_PRELOAD_and_symbol_interposition_for_testing_and_instrumentation.md)
- [Use the preprocessor well: X-macros, `__VA_OPT__`, and include guards](Use_the_preprocessor_well_X-macros___VA_OPT___and_include_guards.md)
- [Use unity (jumbo) builds to cut compile times, and know their ODR hazards](Use_unity_jumbo_builds_to_cut_compile_times_and_know_their_ODR_hazards.md)

## Notes

- Each `.cpp` file is compiled on its own into an object file. The linker is the first tool that sees the whole program, which is why missing or duplicate definitions only show up at link time.
- "Undefined reference" means a symbol was declared and used but no object file or library defined it. "Multiple definition" means two did. ODR violations where two definitions differ are often not diagnosed at all.
- Static libraries are archives that the linker picks object files from, in command-line order. Shared libraries are loaded at run time and resolved through indirection tables.
- `inline` functions, templates and `inline` variables may be defined in many translation units. The toolchain merges the copies using COMDAT sections or weak symbols.
- Keep macros for what only the preprocessor can do: conditional compilation, include guards, stringizing, and X-macro tables. Use `constexpr`, templates and inline functions for everything else.
