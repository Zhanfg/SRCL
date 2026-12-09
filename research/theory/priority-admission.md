# Priority-sensitive conflict queries without profile merging

## Model
A pending request has a unique monotonically increasing ticket t and a finite
nonempty batch of (object, b, e, mode) intervals, 0 <= b < e <= 2^w.
Let F_m(x) be the minimum ticket of a pending interval of mode m covering x
on a given object, or infinity if none. For query Q, define B(Q) as the
minimum over all its ranges of the conflicting mode minima over their points.
A read consults writes; a write consults both modes. Then Q has an older
conflicting pending request iff B(Q) < t. This follows by interchanging
finite minima, and holds even if Q itself is present in the index. Strict
inequality excludes Q and later requests. No owner deletion is inferred
from the lower envelope: all hidden intervals must remain recoverable.
A separate active index answers whether any incompatible grant exists.
The tests assume sequential transitions, not concurrent ticket publication.

## Sparse dyadic construction
Use the complete binary subdivision of [0,2^w), allocating nodes only on
paths needed by live intervals. For each interval, store its (ticket,
unique range ordinal) at maximal dyadic cells fully contained in it.
At most 2w cells suffice for w >= 1 (at most two boundary cells at each
depth). Separate read and write trees per object. Each allocated node
maintains an indexed minimum heap of its local entries and the minimum
ticket anywhere in its subtree. To query [b,e), ignore disjoint nodes,
return the subtree minimum if wholly covered, otherwise combine the local
heap minimum with the two child answers. A local entry covers the entire
node, so any nonempty intersection is sufficient. Each overlapping original
interval has at least one covering cell intersecting the query; each
reported entry belongs to an overlapping interval. Thus the minimum is exact.

At each depth at most two cells are partially intersected; their children
are either boundary cells, fully contained or disjoint. Both update and
query traverse O(w) cells. An indexed binary heap supports insert and
arbitrary deletion in O(log(n+1)), with O(1) minimum and a position map
(assuming expected O(1) hash lookup; balanced maps add a logarithmic factor
if used naively). All subtree minima are refreshed along the visited paths.
With n live raw intervals, each update takes O(w log(n+1)) expected time
with hashing, and each single-range minimum query takes O(w) time after
object lookup. A k-range batch needs O(kw) query work and
O(kw log(n+k+1)) expected update work. Live nodes and heap memberships are
O(nw); empty branches are pruned. Owner/ticket records add O(n) storage.
Word-sized arithmetic, comparisons and fixed-width coordinates are assumed.
A fixed 64-bit universe is not a claim of logarithmic time in n, nor is
this index space-optimal. Dynamic arbitrary-size integers need bit costs.
In particular sparse short intervals can allocate long unary paths.
The Python prototype uses indexed heaps, not lazy tombstone accumulation.

## Why independently summarized bounds fail
A minimum ticket and maximum end in a subtree need not belong to the same
interval. For query [10,11) with ticket 5, an older interval [0,1) with
ticket 1 and a younger interval [0,20) with ticket 9 have min ticket 1
and max end 20, but no older overlap. Such summaries alone cannot decide
the conjunction. Dyadic minima avoid this by requiring geometric overlap
before taking the minimum. A lower envelope alone also loses deletion
information: deleting an older interval may expose a younger one.

## Scope and relation to prior art
Canonical segment decomposition and prioritized interval queries are established.
Eppstein and Muthukrishnan, Internet Packet Filter Management and Rectangle
Geometry (SODA 2001, https://arxiv.org/abs/cs/0010018), discuss dynamic
prioritized intervals and segment-tree priority queues. Efficient algorithms
for top-k range search on weighted interval data (2026,
https://doi.org/10.1007/s10707-026-00576-0) directly addresses weighted
overlap queries. The above is a specialization to mode-sensitive ticket
eligibility, not a claim of inventing a weighted interval index.
A fair pending policy requires atomic registration, admission and removal
and eventual release; see composition.md. The sequential index does not
prove concurrent publication or scheduling fairness. No system/device
performance is claimed.

## Reproduction
python3 verification/priority_admission.py
The reference checks every small-universe query under overlapping and duplicate
tickets, 64-bit sparse dynamic mutations against a raw oracle, strict ticket
cutoffs, and sequential queue transitions. It reports measured node visits
and live heap memberships, not wall-clock superiority. The smallest counter-
example to independent summaries is included.
