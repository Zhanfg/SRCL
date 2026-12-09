# Resource algebra and exact composition
Scope: finite batches on named objects with integer byte coordinates; read/write conflicts only.
This is a theory-first research note, not a claim of novelty or a kernel specification.

## 1. Observation and equivalence
For an object and byte position x, let p_A(x) be 2 if any entry of batch A writes x,
1 if some entry reads x but none writes x, and 0 otherwise. A batch has finite support.
Two batches conflict iff at some position both profiles are nonzero and at least one is 2.
Equivalence means identical conflict answers against every finite external batch,
including singleton byte probes. It concerns admission, not I/O order, multiplicity,
capability delegation, or which reads the original program actually performs.

Theorem 1. A and B are observationally equivalent iff p_A=p_B.
Proof: equality is sufficient pointwise. If they differ at x, distinguish 0 from
1 or 2 by a write probe at x; distinguish 1 from 2 by a read probe. Thus equality
is necessary. This works independently for every object.

## 2. Canonical normal form
On each object, retain maximal nonempty contiguous runs on which the profile is
constant and nonzero, assigning their mode from the profile. A sweep of sorted
endpoints maintains read/write coverage counters and emits the highest active mode.
Combine all events at the same coordinate before emitting the next segment; merge
adjacent identical-mode segments. No dependence on byte address magnitude.

Theorem 2. This is the unique shortest representation among disjoint homogeneous
half-open interval lists, up to ordering by object. Every run needs at least one
interval and an interval cannot cover different modes or a zero gap. One interval
per run attains the bound. This is not minimal among arbitrary overlapping lists,
compressed encodings or circuits. For n original nonempty ranges, at most 2n-1
runs occur (n>=1): there are at most 2n endpoints, and each nonempty object has
at most its number of distinct endpoints minus one elementary segments.
The bound is tight: one long read with n-1 separated interior writes yields
2n-1 alternating runs. Normalization can therefore increase record count.
No silent replacement of fixed eight-entry admission capacity is valid.
Complexity: O(n log n) comparison sorting, O(n) sweep and temporary/output space;
two already normalized sorted lists can be compared for conflict by a two-pointer
merge in O(a+b) time and O(1) auxiliary space (excluding inputs).

## 3. Exact composition
Let join be pointwise maximum on 0<1<2. Union of batches maps to join.
The operation is associative, commutative, idempotent, with zero identity.
For any X,Y,Z, C(X join Y,Z)=C(X,Z) OR C(Y,Z), directly by the pointwise predicate.
This permits exact hierarchical summaries of complete groups without false
conflicts from coarse bounding intervals. The same property holds in the other
argument by symmetry. Join is not a new locking protocol and does not preserve
ownership or multiplicity.

Counterexample: a summary cannot support exact owner deletion in general.
A holds read [0,1). In state S, B holds reads [0,2); in T, B holds read [1,2).
Both have two owners, identical aggregate read [0,2), and identical removed
batch A. All simultaneous grants are compatible. After A leaves, S still reads
[0,1) while T does not. A write probe distinguishes the results. Thus no function
of only aggregate profile and removed A can give both correct answers.
Keep sufficient provenance or multiplicity information.

## 4. Exact dynamic reference
Store a mapping from live owner to its immutable declared batch and sparse
endpoint events: at start/end add/subtract one to the read or write counter
for each raw interval. Remove an owner by applying exactly inverse events;
remove an event only when both signed deltas are zero. Prefix sums yield active
coverage; the profile is highest nonzero mode. This supports arbitrary new
integer endpoints without a global bitmap renumbering step. The model uses a
map and sorted sweep, not an optimized concurrent index. With a balanced event
map, k raw intervals require O(k log(E+2)) endpoint updates for E existing
distinct events (more precisely log(E+k+1)); materializing the entire profile
requires O(E) ordered traversal. The Python reference instead sorts at query
time, O(E log E). These are costs of different models, not measured speedups.
No claim that all compressed bitmaps must rewrite their state or that interval
maps are novel. Boost ICL already supplies joined interval maps with minimal
representation: https://www.boost.org/doc/libs/1_72_0/libs/icl/doc/html/index.html.

## 5. Admission theorem and boundary
Complete immutable request sets, one grant per participant, a single abstract
linearizable admission authority, and no admission dependency while active:
pending requests hold no grant. Active holders have no outgoing admission-wait
edge. Thus an admission wait cycle is unreachable. If pending-to-pending edges
are allowed only toward strictly earlier tickets, the same conclusion holds:
a cycle entirely among pending requests would strictly decrease tickets around
a cycle. Compatibility is preserved by validating before publishing the grant.
This is a normal-operation theorem, not a starvation theorem, and not a proof
for arbitrary native waits. Cancellation and release must be complete atomic
state transitions in this abstract model. Actual implementations require their
own linearizability proof. MRLock already studies multi-resource acquisition
and fairness; do not assert this theorem as a new discovery.

## 6. Research question
Can ownership-preserving sparse representations and conflict-preserving summaries
reduce coordination cost under changing interval sets with exact semantics?
Compare against conventional interval maps, coordinate-compressed bitsets and
native range-lock baselines. The theoretical claims above delimit what can be
proved and what cannot. They are not yet sufficient to establish publication novelty.
No Android device, kernel patch, or energy measurement is required to test these
mathematical statements. Host tests are witnesses and counterexample checks,
not substitutes for proofs.
