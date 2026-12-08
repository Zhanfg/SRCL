# Problem definition v0.1

Two independent clients must be able to reference the same true resource, including overlapping read ranges and disjoint write ranges. An admission request contains a finite, complete set of nonempty half-open ranges with read/write modes and trusted object identity. All requests are declared before admission. A conflicting request cannot acquire a partial grant.

Safety requirements:
- no incompatible active grants on the same object/range;
- no partial admission and no circular waiting among these grants;
- native objects retain their semantics, identity and lifecycle;
- independent compatible requests can be admitted together.

Counterexample to naive composition: domain A and domain B independently serialize exclusive grants. Client 1 acquires A then waits for B; client 2 acquires B then waits for A. Local safety does not imply composition safety.

Reference model: atomic admission and release for complete request sets. The model assumes eventual completion is possible for admitted operations and no new requests or synchronous external dependencies while holding a grant. Hence holders have no outgoing admission wait edges. A cycle would require a holder to wait, violating the model invariant. This is a narrow existing-style prevention mechanism, not a new theorem about arbitrary kernel locks.

Outside scope: uncooperative clients, ordinary mmap stores without protocol participation, native I/O stalls, external locks, recursive acquisition, dynamic extension, fairness, cancellation during execution, and crash recovery. No blanket kernel deadlock-freedom claim.

Next comparison: complete admission versus ordered acquisition, coarse mutex, OFD range locks and scalable range-lock representations under matched semantics. Measure actual concurrency and cost before choosing the data structure.
