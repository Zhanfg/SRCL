# Prior-art distinction (2026-12-09)

Engineering baseline: a49db155af3fff21ff16b13f7bcba9b03820bd2d.
This is a targeted comparison, not a comprehensive novelty or priority determination.
The compact coordinator, supervised runtime, and I/O broker are separate implementations.

| Prior work | What overlaps | Actual SRCL difference / limitation |
|---|---|---|
| Zhang, Lynch, Dechev, [MRLock conference paper](https://www.osti.gov/servlets/purl/1115112) (OPODIS 2013), [journal extension](https://doi.org/10.1007/s10766-014-0317-6) (online 2014, issue 2015) | Multi-resource requests, deadlock prevention, conflict-sensitive FIFO, adaptive lock selection in journal extension | Conference algorithm uses bitsets for discrete exclusive resources and a nonblocking queue; compact SRCL uses half-open byte ranges with read/write compatibility, ordered shard trylocks and no FIFO guarantee. Broker separately uses a mutex and condition variable with conflict-sensitive queueing. Full journal text not accessible; its public abstract and appendix establish adaptation but not every semantic detail. Do not claim first adaptive multi-resource lock. |
| Kogan, Dice, Issa, [Scalable Range Locks](https://arxiv.org/abs/2006.12144) (2020) | Reader/writer interval compatibility, contention reduction, concurrent disjoint ranges | Linked-list range locks normally avoid internal locks and have user/kernel implementations. SRCL studies complete batches spanning named objects and bounded metadata. Current compact implementation uses internal mutexes; no performance superiority demonstrated. |
| Ren, Thomson, Abadi, [VLL](https://doi.org/10.1007/s00778-014-0377-7) (2015), [author PDF](https://www.cs.umd.edu/~abadi/papers/vldbj-vll.pdf) | Predeclared read/write sets, partition-local synchronization, compact lock metadata, range extension VLLR | VLL embeds or arrays lock counters, queues blocked transactions and can retain a subset of granted locks. SRCL's compact comparator refuses a conflicting batch without publishing any grant; metadata is stored per participant/range, not in DB records. VLLR is important prior art, not an equivalent baseline yet. |
| Gao et al., [Citron](https://www.usenix.org/conference/fast23/presentation/gao) (2023) | Compact range management, ordered acquisition, segmentation, range concurrency | Citron's segment-tree and spillover mechanism target one-sided RDMA distributed storage. SRCL coordinates local cooperating processes without RDMA; shard routing uses object identity, not subdivision of a single byte range. No cross-platform performance comparison. |
| Jung et al., [A Scalable Lock Manager for Multicores](https://doi.org/10.1145/2463676.2465271) (2013) | Database lock-manager scalability | Relevant lock-manager comparator. Detailed full-text mechanism needs further review; do not infer novelty from a missing feature. |
| Leis et al., [Adaptive Radix Tree](https://doi.org/10.1109/ICDE.2013.6544812) (2013) | Adaptive compact index representation | SRCL changes scan vs sorted prefix summaries per shard, not radix nodes. Adaptive representation alone is not novel. |
| [Linux OFD locks](https://man7.org/linux/man-pages/man2/F_OFD_SETLK.2const.html) | Native advisory byte ranges, read/write modes, open-file-description lifetime | OFD provides individual range locking, not an atomic multi-object batch API. A wrapper with ordered nonblocking acquisition and rollback is a required comparator; partial native locks may be visible during acquisition. Native permissions remain authoritative. |

## What is not a novel result
The compatibility predicate, conservative complete-set admission, ordered locking,
sharding, prefix maxima, augmented AVL, hysteresis, fixed pools, descriptor identity,
and event-driven waiting are established techniques. Their combination is an engineering
design, not evidence of a new general-purpose algorithm. The existing host-only tests
cannot establish Android energy or performance.

## Representation equivalence
For a finite set of known endpoints on each object, sort endpoints and represent each
elementary half-open interval as one bit. Maintain separate read and write masks.
Two batches conflict exactly when one write mask intersects the other read or write
mask. Each overlapping pair shares at least one elementary interval; if a bit is common,
both ranges contain that interval. Therefore the range predicate introduces no new
expressive power for a finite fixed endpoint universe. The witness test
`python3 verification/representation_equivalence.py` checks this on sparse coordinates.
It is not a reproduction of MRLock. Direct bit-per-byte representation can be costly;
coordinate compression avoids that but requires a strategy for newly arriving endpoints.
Online comparison of exact endpoint maintenance against direct interval storage remains open.

## Candidate research questions, not claims of novelty
1. Can one fixed canonical pool per participant/range retain worst-case shard skew capacity
   while reducing metadata under a matched baseline? Current exact capacity: 64 participants,
   8 ranges each, 8 shards. On measured x86-64 builds, dense records occupy 40 bytes,
   compact records 48 bytes, and shard references 2 bytes. Main array storage changes
   from 8*512*40=163840 bytes to 512*48+8*512*2=32768 bytes; total measured structure
   size changes from 167304 to 36440 bytes. Reference arrays still scale with shard count.
   This is a bounded engineering result, not an asymptotically shard-independent allocation.
2. Can an exact online interval representation beat fixed-grid and endpoint-compressed
   masks on changing, sparse, mixed read/write sets? Compare equivalent semantics and
   account for remapping, memory, updates, queries and contention. No data yet.
3. Can conflict-sensitive waiting and confirmed owner termination be integrated with
   the compact coordinator without a new global bottleneck? Current broker and supervisor
   are separate paths and do not provide that combined guarantee. Native I/O completion,
   cancellation, descendant lifetime and direct shared-memory access need separate contracts.

## Acceptance criteria
Add a native OFD wrapper baseline and a documented finite bitset baseline, distinguish
reservation visibility from execution permission, compare identical accepted requests
and rejected requests, and report workload distributions, capacity, memory, throughput,
tail latency, CPU time and failure behavior. Use independently held-out workload traces
for any tuning claim. Verify relevant prior work and its licensing before implementing
faithful comparators. No comparative performance claim until measured.

The 2015 MRLock full paper remains a literature-review blocker; the known conference
full text and journal abstract/appendix are sufficient to reject a broad originality claim.
The appropriate current manuscript is a bounded systems prototype and experimental
report, not a claim of first deadlock-free or adaptive locking. Keep the manuscript
private until author review and renewed citation/overlap checks.
