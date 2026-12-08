# Portable core
Implemented: interval conflict predicate and bounded complete-set admission reference on Linux/POSIX process-shared robust pthread mutex. One logical grant per trusted participant, nonblocking calls, fixed capacities, linear scan; no external I/O while the guard is held.
This is a comparison baseline, not a new scalable index or security boundary. Clients must cooperate and use IDs assigned in one identity domain. Raw shared-memory accesses bypass the protocol. Process exit outside the mutex can strand a grant; quiescent domain reset is required. Fairness and progress under contention are not proved.

Adaptive coordinator: see research/adaptive-admission.md. Run make test-adaptive.

Partitioned reference: see research/partitioned-admission.md; run make test-partitioned.

Compact adaptive partitions: see research/compact-partitions.md; run make test-compact.
