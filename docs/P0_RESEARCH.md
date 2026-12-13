# SRCL P0 research snapshot

Scope: theory-first, sequential reference and host experiments. This is not a
cleared manuscript, production kernel, or universal deadlock-freedom claim.
No private source has been incorporated. The public engineering baseline is
79e2d1b6ea467f245596d004a3d0daf96e7a9857.

## Contribution and architecture

SRCL models cooperative resource requests as labeled objects with half-open
integer intervals and read/write modes. Complete immutable batches are
admitted under an explicit compatibility contract. See the existing
[theory notes](../research/theory/README.md), especially resource-algebra,
composition, priority-admission, compressed-priority and
owner-state-equivalence. Candidate contributions are the precise
observational equivalence under deletion/probes, bounded-run state-capacity
counting argument, composition conditions, and mode-sensitive specialization
of a priority interval index. Priority and literature novelty remain open.

The host C references (linear scan, prefix-max snapshot, augmented AVL,
adaptive and partitioned/compact coordinators) are separate from the
sequential Python theory indexes. The cooperative runtime and descriptor
broker are separate implementations; the optional read-only kernel probe
exposes its own ABI, not an interposition or kernel-wide coordination layer.
Android ARM64 builds are not device tests.

## Paired experiments

Run `python3 verification/p0_evidence.py --output evidence` and
`python3 verification/p0_evidence.py --dataset evidence/dataset.json --output replay`.
Compare results.json with cmp. This serializes 12 cases (four distributions,
three fixed seeds each), 200 admission-state mutations and 800 queries per
case, plus final owner deletions. Inputs are synthetic, with unit, mixed,
clustered and finite (8-bit) ranges. Each query compares the raw interval
scan, uncompressed dyadic priority index and path-compressed index.
Finite cases also compare a direct per-ticket bit mask scan over 256 cells.
The bitset is a traditional finite representation comparator, not a
faithful MRLock implementation. It does not generalize to 64-bit dense masks.

The ablation removes path compression while preserving identical canonical
memberships, tickets, mutations, queries and semantics. Each mutation checks
the structural invariant and records live node and membership counts; each
query checks the exact minimum ticket and records recursive visits including
null checks. Node counts are not bytes; visit counts are not wall-clock time.
No claim about faster CPU time follows solely from fewer visits.

Host benchmarks remain `make bench-index`, `make bench-dynamic`, and
`make bench-partition`. They compare linear scan with prefix-max, matched
updates with AVL, and dense partitioned scan vs compact scan vs compact
adaptive (representation and promotion ablation). They use documented fixed
PRNGs, capacities and workload definitions; see benchmarks/README.md and
benchmarks/partition-bench.md. Independently repeat with
`bash verification/repeat.sh 3 /absolute/output`. Results are not
interchangeable across runner hardware. Raw CSV and logs should be retained.
No performance comparison to native OFD locks or external MRLock/VLLR
implementations is asserted; these require separate equivalent contracts.

## Implementation complexity

Let n be live intervals, k intervals per batch, w coordinate bits, D occupied
dyadic cells, M heap memberships and R nonempty object/mode trees.
Linear conflict query O(n); snapshot build copies and sorts n records
(O(n log n) for typical comparison-sort implementations; C qsort gives no
portable worst-case bound), then linear prefix scan, binary query O(log n).
The augmented AVL uses O(log n) search, insert and remove with O(n) storage
and fixed-capacity free-list allocation. The compact sorted shard has
O(log n_s) single-range query but O(n_s) movement and refresh per mutation;
promotion uses insertion sort, worst case O(n_s²). A k-range batch may
perform O(k n_s) movement plus per-shard promotions; locking and retries
are not bounded by those local operation counts.

The sequential dyadic index has O(w) query after object lookup and
O(w log(n+1)) expected per-range update with indexed heaps and hash maps.
Batch operations multiply by k (using the maximum live membership population
during updates). Both representations use O(nw) worst-case memberships;
compressed nodes satisfy V <= 2D-R <= 2M-R. Unit cells reduce node
space to O(n), but no general asymptotic improvement is claimed.
The raw scan compares ranges directly; the fixed-universe bitset scan
uses O(n) masks at fixed word-vector width, with bit cost growing with
the represented universe. Formal assumptions and proofs are in the theory
notes. The Python sequential model is not a compiled-code linearizability proof.

## Attribution and release boundary

Project GPL-2.0-only; repository metadata does not mark it as a fork.
Classical interval algebra, prefix maxima, AVL trees, canonical dyadic
decomposition, indexed heaps, Patricia-style compression and counting
bounds are established methods. See research/prior-art-distinction.md
for the existing targeted related-work ledger. This P0 dataset/replay
harness and report are AI-assisted; prior authorship shares cannot be
established by commit history. A comprehensive third-party source and
full-text literature review remains outstanding. The LaTeX outline is not
a publishable manuscript; the manuscript quality gate remains in force.

No Android device, suspend/energy measurement, GKI module deployment,
universal fairness, external-lock baseline or performance superiority
is claimed. Host and Android binary evidence must be labeled by ABI and
build commit; the host kernel module is not a flashable Android artifact.
