# Related-work ledger (initial, 2026-12-08)

This is a targeted bibliographic review, not a systematic novelty search. References and abstracts or public documentation have been checked; full-text review is pending.

| Reference | Existing contribution | Relevance |
|---|---|---|
| [Coffman, Elphick, Shoshani (1971), System Deadlocks](https://dblp.org/rec/journals/csur/CoffmanES71.html) | Classical deadlock framework | No novelty claim for eliminating hold-and-wait or cycles |
| [Gray et al. (1975), Granularity of Locks](https://research.ibm.com/publications/granularity-of-locks-in-a-shared-data-base) | Multiple lock modes and granularity | Compare concurrency and resource scope |
| [Eswaran et al. (1976), Predicate Locks](https://doi.org/10.1145/360363.360369) | Transaction consistency and predicate locking | Complete admission resembles conservative two-phase locking |
| [Linux 6.6 ww_mutex](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/+/refs/tags/v6.6/Documentation/locking/ww-mutex-design.rst) | Wait-Die and Wound-Wait | Established multi-object locking comparator |
| [Kogan, Dice, Issa (2020), Scalable Range Locks](https://doi.org/10.1145/3342195.3387533) | Scalable range locking | Essential performance and representation comparator |
| [Static Lock Capabilities (2012)](https://homes.cs.washington.edu/~mernst/pubs/lock-capabilities-tldi2012-abstract.html) | Static deadlock freedom for fine-grained locking | Composition and capability prior art |
| [Deadlock-Free Separation Logic (2024)](https://doi.org/10.1145/3632889) | Compositional reasoning for message passing | Compare assumptions and proof scope, not direct lock benchmark |
| [Hapax Locks (2026)](https://doi.org/10.1145/3774934.3786443) | FIFO and scalable value-based mutual exclusion | Recent contention and fairness comparator |
| [Linux OFD record locks](https://man7.org/linux/man-pages/man2/F_OFD_SETLK.2const.html) | Advisory byte-range locking | Practical host baseline |

The proposed research gap is a hypothesis: efficient, composable admission for explicitly cooperating shared-resource clients on a common host kernel. Existing literature may already address this. Establish a precise distinction before claiming novelty.

See [prior-art distinction](prior-art-distinction.md) for the detailed comparative review, including MRLock and VLLR.
