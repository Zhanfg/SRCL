# SRCL

**Shared Resource Coordination Layer**

Additive, opt-in resource coordination research for Linux and Android, preserving the host kernel's native resource semantics.

## Status
Research prototype: conflict model, multiple host coordination/index comparators, a supervised cooperative runtime, an unprivileged descriptor-based I/O broker, and an optional read-only kernel ABI probe. Android ARM64 build and on-device qualification are separate. These components are not a universal deadlock-free kernel or a production device release. See [independent reproduction](research/reproduction.md) before using results.

## Layout
| Path | Role |
|---|---|
| core | Reference coordination models and indexes |
| kernel | Authorized kernel integration |
| adapters | Per-kernel adapters |
| runtime | Native runtime |
| android | Android integration |
| protocol | Interface contract |
| verification | Correctness obligations |
| benchmarks | Evaluation |
| tests | Host and device tests |
| docs | Architecture and evidence |
| research | Manuscript and research notes |

Run `make test` on a C11 host. See [status](docs/status.md) and [architecture](docs/architecture.md).

Targets: Android GKI ARM64 6.6 first; 6.12 and 6.18 independently validated later.

## Research reproduction
The [P0 research protocol](docs/P0_RESEARCH.md) documents the sequential
priority-index comparison, compression ablation, host benchmarks and
implementation complexity. See the [theory notes](research/theory/README.md)
for assumptions and derivations. Research snapshots are separate from
device-qualified releases.

## License
GPL-2.0-only. Review third-party licensing before imports.
