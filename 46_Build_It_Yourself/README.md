# Build It Yourself

Implementing standard components from scratch to understand how they really work: a vector with the strong exception guarantee, reference-counted smart pointers, a type-erased function with small-buffer optimization, optional and variant that keep triviality, an open-addressing hash map, an inline-storage vector, and an LRU cache. These are also classic senior-level interview exercises.

**Topics:** 7

## Contents

- [Implement an LRU cache with O(1) operations](Implement_an_LRU_cache_with_O1_operations.md)
- [Implement an open-addressing Swiss-table style hash map](Implement_an_open-addressing_Swiss-table_style_hash_map.md)
- [Implement optional and variant while preserving triviality](Implement_optional_and_variant_while_preserving_triviality.md)
- [Implement small_vector with inline storage](Implement_small_vector_with_inline_storage.md)
- [Implement std::function with small-buffer optimization](Implement_stdfunction_with_small-buffer_optimization.md)
- [Implement std::vector: growth policy, strong guarantee, and uninitialized storage](Implement_stdvector_growth_policy_strong_guarantee_and_uninitialized_storage.md)
- [Implement unique_ptr and shared_ptr with a control block and weak count](Implement_unique_ptr_and_shared_ptr_with_a_control_block_and_weak_count.md)

## Notes

- Write these to learn, not to ship. The standard library versions handle allocators, exception guarantees, debug checks and corner cases that a teaching implementation skips.
- Most of the difficulty is lifetime management: separating allocation from construction, destroying exactly what was constructed, and staying correct when a constructor throws halfway through.
- `std::uninitialized_*`, `std::construct_at` and `std::destroy` are the building blocks for containers that manage raw storage.
- Keep the special members consistent. If you write one of copy, move or destroy, you almost certainly need all of them (the Rule of Five).
- Test each implementation against the standard one with the same operations and compare results, including with a type whose copy constructor throws.
