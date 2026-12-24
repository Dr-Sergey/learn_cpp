# Algorithms and Data Structures

Data structures and algorithms that the standard library doesn't have, or that take more than one call to it: graphs, union-find, tries, trees for range queries, B+ trees, radix and external sorting, approximate counting and spatial search. Each page builds one in compact modern C++, tests the tricky ones against a simple version that is easy to trust, and measures when they are worth using. The pages assume that you know the standard containers and what O(n log n) means.

**Topics:** 12

## Contents

- [Answer range queries with Fenwick and segment trees](Answer_range_queries_with_Fenwick_and_segment_trees.md)
- [Estimate with Bloom filters and HyperLogLog](Estimate_with_Bloom_filters_and_HyperLogLog.md)
- [Find neighbors with a k-d tree or a spatial grid](Find_neighbors_with_a_k-d_tree_or_a_spatial_grid.md)
- [Find shortest paths with Dijkstra and A*](Find_shortest_paths_with_Dijkstra_and_A-star.md)
- [Find where radix sort beats `std::sort`](Find_where_radix_sort_beats_stdsort.md)
- [Group elements with union-find](Group_elements_with_union-find.md)
- [Implement a B+ tree sized to cache lines](Implement_a_B+_tree_sized_to_cache_lines.md)
- [Order dependencies with topological sort and report cycles](Order_dependencies_with_topological_sort_and_report_cycles.md)
- [Search by prefix with a trie](Search_by_prefix_with_a_trie.md)
- [Search graphs with iterative BFS and DFS](Search_graphs_with_iterative_BFS_and_DFS.md)
- [Sort files larger than memory](Sort_files_larger_than_memory.md)
- [Store graphs as adjacency lists or compressed sparse rows](Store_graphs_as_adjacency_lists_or_compressed_sparse_rows.md)

## Notes

- All timings come from one laptop (Intel Core i5-11400H, 48 KB of L1 data cache and 1.25 MB of L2 cache per core, 12 MB of L3 cache). The Clang programs ran on Windows 11, the g++ programs on Ubuntu under WSL 2. Compare the ratios, not the absolute numbers, and run the programs on your own machine before you decide.
- The five pages about graphs build on each other. Start with [how to store them](Store_graphs_as_adjacency_lists_or_compressed_sparse_rows.md), then [search](Search_graphs_with_iterative_BFS_and_DFS.md), [order](Order_dependencies_with_topological_sort_and_report_cycles.md), [shortest paths](Find_shortest_paths_with_Dijkstra_and_A-star.md) and [groups](Group_elements_with_union-find.md).
- One technique returns on several pages: count first, turn the counts into positions, then place each element. It builds graphs and grids, and it is the core of radix sort.
- Related topics in other categories:
  - [Know the time complexity guarantees of all standard containers](../07_Standard_Library_Containers/Know_the_time_complexity_guarantees_of_all_standard_containers.md): what the containers promise before you build your own.
  - [Understand flat_map and flat_set (C++23) and when they beat std::map](../07_Standard_Library_Containers/Understand_flat_map_and_flat_set_C++23_and_when_they_beat_stdmap.md): sorted vectors with the interface of a map.
  - [Use binary search algorithms on sorted ranges](../08_Standard_Library_Algorithms/Use_binary_search_algorithms_on_sorted_ranges.md)
  - [Know set and heap algorithms: set_union, merge, push_heap, pop_heap](../08_Standard_Library_Algorithms/Know_set_and_heap_algorithms_set_union_merge_push_heap_pop_heap.md)
  - [Implement an open-addressing Swiss-table style hash map](../46_Build_It_Yourself/Implement_an_open-addressing_Swiss-table_style_hash_map.md)
  - [Implement an LRU cache with O(1) operations](../46_Build_It_Yourself/Implement_an_LRU_cache_with_O1_operations.md)
  - [Implement a concurrent hash map using striped locking](../10_Concurrency_and_Parallelism/Implement_a_concurrent_hash_map_using_striped_locking.md)
  - [Understand cache-oblivious algorithms and recursive tiling](../21_Performance_and_CPU_Architecture/Understand_cache-oblivious_algorithms_and_recursive_tiling.md): layouts that work well for every cache size.
  - [Build a key-value store, part 1: an append-only log with checksummed records](../47_Projects/Build_a_key-value_store_part_1_an_append-only_log_with_checksummed_records.md): a project that stores its data in a log on disk.
