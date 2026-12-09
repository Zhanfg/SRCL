# Dynamic ownership and exact conflict queries

This note extends resource-algebra.md. All operations are abstract, sequential
state transitions; a linearizable implementation would have to preserve those
transitions. No OS or device assumption is used.

## 1. Owner-only deletion lower bound

Fix k labeled variable owners, m distinct unit cells of one object, and one
extra cell d. Every variable owner reads d and an arbitrary subset of the m
cells. An additional labeled sentinel owner reads all m cells. Every such
state is compatible (all reads), all owners are live, and the aggregate
conflict profile is identical. There are 2^(km) assignments.

Consider two distinct assignments. Some variable owner i differs on cell j.
Delete the sentinel and all variable owners except i, using only their labels.
This sequence is valid in both states. A write probe at j then has different
answers. Therefore any deterministic exact self-contained representation of
the initial state must distinguish all 2^(km) assignments: at least km bits
in the worst case, even when the aggregate profile and live labels are fixed.
The argument also applies to zero-error representations with disjoint possible
encoding sets. It excludes external owner logs/oracles and deletions supplied
with the full original ranges. It is a state-information bound, not a time
lower bound, and no claim of priority is made.

If deletion instead supplies the precise previously inserted interval
multiset, aggregate read/write coverage counts suffice; owner provenance can
be external. In a separate unit-cell model with anonymous valid decrements,
counts themselves are distinguishable: for two different read/write counts,
remove the common minimum write count at a differing cell, then probe with a
read if write counts differ; otherwise remove all writes and the common
minimum read count, and probe with a write. Operations are valid in both.
This argument concerns point-count updates, not arbitrary owner-only deletion.

## 2. Dynamic sparse endpoint reference

Maintain a balanced search tree per object of signed (read, write) endpoint
deltas. An interval inserts +1 at its beginning and -1 at its end in its
mode; delete applies the inverse. A zero pair may be erased. The owner map
stores the declared interval multiset, including duplicates. This permits
exact deletion by label. The tree is a derived index, not the sole authority.

For a sequence of signed scalar deltas, define summary (S,M), total sum and
maximum prefix sum including the empty prefix. Concatenation is
(S1+S2, max(M1,S1+M2)); identity (0,0). The summary is associative by its
sequence semantics. Apply it independently to both modes. Every node stores
its subtree summary, height and min/max coordinate.

For query [b,e), obtain the coverage B by summing endpoints <= b; obtain
maximum prefix M for endpoints strictly inside (b,e). The maximum coverage
on the queried interval is B+M, separately in each mode. A read query is
blocked iff the write maximum is positive; a write query iff either maximum
is positive. Endpoints at e are excluded; events at b are included in B.
This handles adjacency, nested intervals, overlapping reads, multiple owners
and arbitrary integer coordinates without materializing a global profile.

For a balanced tree with E nonzero event keys, each endpoint update changes
O(log(E+2)) nodes. A prefix query follows one search path. A contiguous
range fold visits only two boundary paths plus their adjacent wholly covered
or excluded subtrees: O(log(E+2)) time. An insertion or removal of k
intervals costs O(k log(E+k+1)) assuming a known object root and owner entry,
plus the cost of locating those entries (use balanced maps for worst-case
bounds or hash maps for expected bounds). A batch query is the OR of k
individual queries. Space is O(E+N+U+O), where N is total stored raw intervals,
U live owners and O nonempty objects. E <= 2N. Arithmetic assumes counters
and coordinates fit the machine word or charges their bit complexity
separately. A path-copy AVL implementation allocates O(log(E+2)) nodes per
endpoint edit; only the current roots are retained. No amortized or concurrent
reclamation claim follows.

Endpoint sums and maximum-prefix augmentation are classical (e.g. CLRS,
3rd ed., problem 14-1, Point of maximum overlap). The contribution here is
the explicit ownership contract, lower-bound argument and exact query
derivation for mixed access modes, not a claim to invent augmented trees.
Compare against conventional augmented interval trees and interval maps;
no runtime advantage is asserted yet.

## 3. Validation

Run python3 verification/dynamic_ownership.py. The finite oracle compares
against raw interval pairs; mutations include overlapping owners, duplicates,
unseen sparse endpoints, adjacency, complete removal and invalid owner
operations. The lower-bound witness enumerates a small compatible family
and distinguishes states by deletion/probe signatures. Finite tests
corroborate implementation behavior, not mathematical novelty or a proof
of concurrent linearizability.
