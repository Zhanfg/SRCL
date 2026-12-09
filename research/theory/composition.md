# Composition, publication, and progress

This note is independent of the OS and of any particular concrete mutex
implementation. Normal operation only; failure recovery is not covered.

## 1. Exact projection of the admission predicate

Let resource universe U be partitioned into pairwise disjoint domains D_i.
For a request profile X let X_i be its restriction to D_i. The conflict
predicate from resource-algebra.md satisfies
C(X,Y) = OR_i C(X_i,Y_i).
This follows because a conflicting point belongs to exactly one domain.
The same equivalence holds for an arbitrary cover of U, but duplicate
ownership in a cover complicates publication and reclamation; the algorithm
here requires a partition. Aliases must be resolved before projection.
Without coverage, a conflict at a missing point is an immediate counterexample.

At a single logical state let A_i be the join of all active request profiles
in D_i. For pending request X with ticket t, let P_i(t) be the join of all
still-pending profiles with ticket smaller than t, restricted to D_i.
The exact conflict-sensitive FIFO eligibility test is

    eligible(X,t) iff for every i:
        not C(X_i,A_i) and not C(X_i,P_i(t)).

By distributivity over join and the projection identity, this is equivalent
to checking every active grant and every older pending conflicting request.
Only domains touched by X are needed. A queue ordered by ticket with an
augmented balanced tree of profile joins can construct a prefix summary by
combining O(log q) subtree summaries (q pending entries). This is NOT an
O(log q) time bound: join of sparse interval profiles may cost linear time
in their sizes, and maintaining cached joins may duplicate information.
An implementation that simply treats a profile as a constant-size scalar
would give an invalid complexity claim. Exact owner removal still requires
provenance or multiplicities. This result is an algebraic specification,
not a new queue-lock mechanism.

## 2. Atomic publication and linearization

For each operation (admit/release), declare its complete touched-domain set.
Acquire all those metadata guards before validation or mutation. The guards
protect reads and writes of domain records; a participant's operations are
serialized separately. Attempts may fail BUSY without changing grants.
Validate against all conflicting active records; if denied, linearize at
validation. If accepted, install all records while retaining all guards,
then linearize immediately after the last record is installed. Release
removes all records under the same guards, linearizing after the last removal.
No external resource access begins before successful admission returns or
continues after release starts. A successful operation need not hold a
global metadata guard. This is a normal-operation refinement argument.

Proof: a concrete domain can temporarily differ from the abstract committed
state only during its owner's publication/release while its guard is held.
An operation observing a domain must hold that guard, so no other operation
can observe the discrepancy. At validation, all potentially conflicting
committed grants agree with their domain projections. Changes in other
domains cannot affect eligibility. Between validation and commit, relevant
domains remain guarded. At the commit point all projections of the changing
grant agree with its abstract status. Thus each transition refines the
abstract atomic grant set. A denial is a conflict response, whereas BUSY
is only an implementation-level failed attempt, not a proof of conflict.
This argument assumes infallible publication after validation, or an
explicit rollback before any guard is released. Crash, cancellation inside
publication, asynchronous access and changing request footprints are excluded.
It is not a proof of the C code, weak-memory behavior, or actual execution
order of arbitrary I/O.

For the pending policy in section 1, publication/removal of pending entries,
the ticket order and validation against them require a corresponding
linearizable state transition. Merely assigning a ticket and asynchronously
inserting projections is insufficient. A later request could be granted
before an earlier conflicting pending request becomes visible. Ticket
assignment alone is not the enqueue linearization point. The active-only
model below does not implement this pending policy.

## 3. Progress and local-order composition

A pending request waits for conflicting active grants or older conflicting
pending requests. An active grant does not wait for admission. Hence any
cycle would consist entirely of pending requests, and tickets would
strictly decrease around that cycle, impossible. Assuming every active grant
eventually releases, no infinite number of predecessors at registration,
monotonically increasing tickets, atomic pending publication and a weakly
fair admission scheduler, induction over predecessors gives eventual
admission (unless the request is canceled). Once predecessors and earlier
active conflicts disappear, no younger conflicting request can start before
it. No numerical waiting-time bound follows without bounded release times
and scheduling delays. Compatible later requests can pass an older request
that is blocked elsewhere. This is conflict-sensitive FIFO, not strict FIFO.

If domains independently impose pending-to-pending precedence, form a directed
graph with edge X -> Y whenever X must wait for Y in any touched domain.
For any finite pending set, a common total order consistent with all such
edges exists iff the graph is acyclic (topological sort, reverse edge order).
Equivalently, every nonempty induced subgraph must have a vertex with no
outgoing edges. In an acyclic graph at least one pending vertex can progress
when no active blockers remain; if a directed cycle exists, the cycle itself
can remain blocked even after all outside requests complete. A global ticket
order is sufficient, not necessary. This theorem is about fixed precedence
edges while requests remain pending, not protocols that dynamically revoke
or reorder reservations.

Three-domain witness: A touches objects x,z; B touches x,y; C touches y,z.
All accesses are exclusive. Local precedence at x gives A -> B, at y B -> C,
at z C -> A. No pair has contradictory two-way ordering, each domain is
locally acyclic, and no request holds a resource grant. Yet all three wait.
This is an abstract counterexample to independently chosen precedence,
not a deadlock of SRCL's nonblocking active-only C coordinator.
Acyclicity alone does not guarantee starvation freedom under unbounded
dynamic arrivals. A stable ticket discipline with the assumptions above does.

## 4. Prior art and scope

Calvin (Thomson et al., SIGMOD 2012,
https://doi.org/10.1145/2213836.2213838) uses a predetermined transaction order
for partitioned locking. MRLock and multi-resource reader/writer protocols
already address group acquisition and fairness. Ward and Anderson (IPDPS
2014, https://www.cs.unc.edu/~anderson/papers/ipdps14.pdf) provide multi-resource
reader/writer synchronization. Foughali and Zuepke (2022,
https://doi.org/10.3389/frobt.2022.791757, section 7) discuss conflict-sensitive
FIFO and formal/real-time evaluation. These are relevant prior art; the
above elementary order argument is not a priority claim. The research
question is exact sparse resource summaries with dynamic ownership and
partitioned eligibility, including the true cost of maintaining summaries.

## 5. Reproduction

Run python3 verification/compositional_admission.py. It checks finite
projection equivalence, all directed graphs on three pending vertices,
a local-order cycle, and a small explicit interleaving refinement model
with separate per-domain publication steps. A deliberately weakened model
that validates each domain separately before unguarded full publication
produces an incompatible-grant witness. The model does not validate compiled
C, real-time bounds, or unbounded concurrency.
