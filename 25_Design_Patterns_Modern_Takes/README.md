# Design Patterns - Modern Takes

Classic design patterns reimagined with modern C++ features: CRTP, type erasure, variant visitors, etc.

**Topics:** 14

## Contents

- [Design a multi-stage std::expected pipeline architecture](Design_a_multi-stage_stdexpected_pipeline_architecture.md)
- [Extend a std::variant state machine with entry actions and extended state](Extend_a_stdvariant_state_machine_with_entry_actions_and_extended_state.md)
- [Implement an Entity-Component-System (ECS) architecture in C++](Implement_an_Entity-Component-System_ECS_architecture_in_C++.md)
- [Implement an event bus using std::variant and type-indexed dispatch](Implement_an_event_bus_using_stdvariant_and_type-indexed_dispatch.md)
- [Implement Command undo/redo with a deque-based bounded history](Implement_Command_undoredo_with_a_deque-based_bounded_history.md)
- [Implement Command undo/redo with lambda commands instead of virtual interfaces](Implement_Command_undoredo_with_lambda_commands_instead_of_virtual_interfaces.md)
- [Implement monadic error handling pipelines with std::expected](Implement_monadic_error_handling_pipelines_with_stdexpected.md)
- [Implement the Command pattern with undo/redo using move semantics](Implement_the_Command_pattern_with_undoredo_using_move_semantics.md)
- [Implement the Memento pattern for state snapshots with value semantics](Implement_the_Memento_pattern_for_state_snapshots_with_value_semantics.md)
- [Implement the Proxy pattern for lazy initialization and access control](Implement_the_Proxy_pattern_for_lazy_initialization_and_access_control.md)
- [Implement the Specification pattern for composable business rules](Implement_the_Specification_pattern_for_composable_business_rules.md)
- [Implement the Strategy pattern using std::function and template policies](Implement_the_Strategy_pattern_using_stdfunction_and_template_policies.md)
- [Use the Interpreter pattern with std::variant for an expression tree](Use_the_Interpreter_pattern_with_stdvariant_for_an_expression_tree.md)
- [Use the Pipeline pattern with coroutines for streaming data processing](Use_the_Pipeline_pattern_with_coroutines_for_streaming_data_processing.md)

## Notes

- Modern C++ replaces many GoF patterns with language features - lambdas replace Strategy, variants replace Visitor.
- Type erasure (like `std::function`) provides runtime polymorphism without inheritance hierarchies.
- CRTP replaces virtual dispatch for static polymorphism, giving you zero overhead at runtime.
- `std::variant` + `std::visit` implements the Visitor pattern without double dispatch.
- The Singleton pattern is often an anti-pattern - prefer dependency injection.
- Policy-based design (templates as mixins) replaces deep inheritance for configurable behavior.
- `std::unique_ptr` with custom deleters implements the RAII-based Handle pattern.
- The Builder pattern benefits from C++20 designated initializers and aggregate init.
- `std::expected` chains replace the traditional error-handling Command pattern.
- Event-driven systems use signal/slot or observer patterns - consider `std::function` + containers.
