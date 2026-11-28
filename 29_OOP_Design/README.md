# OOP Design

Object-oriented design principles, class hierarchy best practices, design patterns, and proven idioms for building maintainable C++ class architectures. Targeting mid-to-senior developers. The topics here are not about syntax - they are about making decisions: when to use inheritance versus composition, how to keep interfaces focused, and which patterns give you extensibility without sacrificing clarity or performance.

**Topics:** 24

## Contents

- [Apply the Dependency Inversion Principle with abstract interfaces and dependency injection](Apply_the_Dependency_Inversion_Principle_with_abstract_interfaces_and_dependency.md)
- [Design callback interfaces using std::function, templates, and type erasure](Design_callback_interfaces_using_std-function_templates_and_type_erasure.md)
- [Design class invariants and validate them with assertions](Design_class_invariants_and_validate_them_with_assertions.md)
- [Design classes with single responsibility principle in C++](Design_classes_with_single_responsibility_principle_in_C++.md)
- [Design enums and enum classes for type-safe state machines](Design_enums_and_enum_classes_for_type-safe_state_machines.md)
- [Design fluent interfaces and method chaining in C++](Design_fluent_interfaces_and_method_chaining_in_C++.md)
- [Design immutable classes and understand their thread-safety benefits](Design_immutable_classes_and_understand_their_thread-safety_benefits.md)
- [Design SOA (Structure of Arrays) vs AOS with class wrappers for performance](Design_SOA_Structure_of_Arrays_vs_AOS_with_class_wrappers_for_performance.md)
- [Design thread-safe classes with minimal locking granularity](Design_thread-safe_classes_with_minimal_locking_granularity.md)
- [Design value types vs entity types and know when to use each](Design_value_types_vs_entity_types_and_know_when_to_use_each.md)
- [Implement SFINAE-friendly and concept-constrained class interfaces](Implement_SFINAE-friendly_and_concept-constrained_class_interfaces.md)
- [Implement the Singleton pattern correctly in modern C++ (Meyers Singleton)](Implement_the_Singleton_pattern_correctly_in_modern_C++_Meyers_Singleton.md)
- [Know when to make member functions static, const, or free functions](Know_when_to_make_member_functions_static_const_or_free_functions.md)
- [Know when to use inheritance vs composition and prefer composition](Know_when_to_use_inheritance_vs_composition_and_prefer_composition.md)
- [Know when to use virtual functions vs std::variant vs CRTP for polymorphism](Know_when_to_use_virtual_functions_vs_std-variant_vs_CRTP_for_polymorphism.md)
- [Understand the four pillars of OOP - encapsulation, inheritance, polymorphism, abstraction](Understand_the_four_pillars_of_OOP_-_encapsulation_inheritance_polymorphism_abst.md)
- [Use access specifiers strategically - public, protected, private semantics](Use_access_specifiers_strategically_-_public_protected_private_semantics.md)
- [Use aggregate initialization vs constructor initialization wisely](Use_aggregate_initialization_vs_constructor_initialization_wisely.md)
- [Use factory methods and abstract factories for flexible object creation](Use_factory_methods_and_abstract_factories_for_flexible_object_creation.md)
- [Use final keyword strategically to enable devirtualization](Use_final_keyword_strategically_to_enable_devirtualization.md)
- [Use multiple inheritance safely with virtual inheritance and interfaces](Use_multiple_inheritance_safely_with_virtual_inheritance_and_interfaces.md)
- [Use strong typedefs and phantom types to prevent parameter confusion](Use_strong_typedefs_and_phantom_types_to_prevent_parameter_confusion.md)
- [Use the NVI pattern (Non-Virtual Interface) for controlled polymorphism](Use_the_NVI_pattern_Non-Virtual_Interface_for_controlled_polymorphism.md)
- [Use the Pimpl idiom for ABI stability and compilation firewall](Use_the_Pimpl_idiom_for_ABI_stability_and_compilation_firewall.md)

## Notes

- SOLID principles remain relevant in C++ - but template-based designs often replace interface hierarchies.
- Liskov Substitution Principle: derived types must be fully substitutable for their base types.
- Interface Segregation: prefer small, focused abstract interfaces over large monolithic ones.
- Open/Closed Principle: extend behavior through composition and templates, not modification.
- Dependency Inversion: depend on abstractions (concepts, interfaces), not concrete implementations.
- Virtual functions have a cost (indirect call plus cache miss) - consider CRTP or type erasure for hot paths.
- Abstract base classes should have virtual destructors - otherwise polymorphic deletion is UB.
- Multiple inheritance creates diamond problems - use virtual inheritance or composition instead.
- Prefer value semantics when possible - copyable, regular types are easier to reason about.
- Design classes as either leaf (final) or base (virtual destructor) - avoid ambiguous middle ground.
