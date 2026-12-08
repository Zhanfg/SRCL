# Evaluation
Run make bench-index for a single-threaded comparison of linear scan and sorted prefix-max lookup over fixed snapshots. Reports CSV with three trials, query latency, rebuild cost, storage and conflict count. Same deterministic query streams and object counts; a full per-query differential pass precedes timing. Results vary by host and cache state; not an end-to-end coordinator benchmark.

Future: evaluate dynamic mutation, contention, process lifetime, native lock baselines, Android ARM64 and energy. Compare equivalent semantics, record hardware, kernel/config, compiler, workloads and repeated trials. No universal performance claim.

Run `make bench-dynamic` for a matched update-plus-query comparison; see research/dynamic-index.md for assumptions.

Run make bench-partition for the concurrent partition comparison; see benchmarks/partition-bench.md.
