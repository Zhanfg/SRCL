# Unified theory manuscript
The first manuscript is independent of any Android device. It treats cooperative
admission over labeled objects and half-open integer intervals, with complete
immutable batches and explicit owner-only deletion semantics.

1. Observational equivalence: conflict profile is exactly what external admission
   probes can distinguish (resource-algebra.md).
2. Canonical representation and its tight 2n-1 size bound in disjoint homogeneous
   lists; join preserves conflict answers but loses ownership.
3. Owner-only deletion lower bound: km bits in a compatible family with fixed
   labels and identical aggregate, conditional on the stated API
   (dynamic-ownership.md). This is a counting argument, not a time lower bound.
4. Exact sparse endpoint counts and augmented prefix maximum for active
   conflicts. Classical augmentation; owner map retained.
5. Partition projection and complete atomic publication; consistent precedence
   is required for pending progress (composition.md). Safety and conditional
   liveness are separate. No compiled-code linearizability theorem.
6. Pending eligibility reduces to a minimum conflicting ticket, rather than
   rebuilding prefix joins. Dyadic priority index and compressed representation
   (priority-admission.md, compressed-priority.md).
7. Validation: finite enumerations, deliberately broken publication, differential
   state transitions, paired node counts. No device or energy acceptance gate.

Publication status: the chain is now coherent as a bounded theoretical framework,
but the individual ingredients have substantial prior art (interval maps,
MRLock, range locks, priority interval queries, Patricia compression). The
owner-only deletion lower bound is a precise candidate result, not a verified
priority claim. Do not imply an asymptotic improvement over all existing methods.
The next manuscript revision should narrow its claims, provide complete proofs,
compare the exact API to previous work, and repeat citation/overlap checks.
