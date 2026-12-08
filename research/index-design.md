# Sorted prefix-max index: comparator, not a novelty claim

The previous reference admission coordinator scans every active range. This experimental index stores a sorted snapshot of ranges, ordered by (object identity, start), with two per-object prefix maxima: maximum end among all ranges, and maximum end among writes only.

For a query [begin,end), binary search finds the last range of the same object whose start is strictly below end. All earlier entries for that object have start below end. A conflict exists exactly when the appropriate prefix maximum exceeds begin (writes only for read queries; all entries for write queries). Empty and invalid intervals are rejected. A prefix resets at an object boundary; adjacency is not overlap. Equal starts need no special order.

Query O(log n), build sorting O(n log n) on implementations with that sort bound (C qsort itself does not promise a worst-case bound), prefix pass O(n), storage O(n). No dynamic update or concurrent snapshot publication is implemented. Rebuilding per admission may dominate query savings; do not integrate it into the coordinator until workload measurements justify it.

This is an established sorted/augmented-index pattern. It is useful as a comparator for subsequent research, not grounds for asserting an original data structure. Tests compare against the existing predicate and randomized deterministic snapshots, including nested intervals and UINT64_MAX. Benchmark compares identical input/query arrays, checks per-query equivalence, reports rebuild cost and entry size. It is single-threaded host microbenchmarking; no Android, energy, throughput-under-contention or fairness claim.
