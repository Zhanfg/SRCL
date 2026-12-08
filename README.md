# SRCL

**Shared Resource Coordination Layer**

Additive, opt-in resource coordination research for Linux and Android, preserving the host kernel's native resource semantics.

## Status
Early scaffold: portable interval-conflict predicate and finite-domain test source implemented. Coordinator, Android bridge, kernel interface and formal verification are planned. No validated device support yet.

## Layout
| Path | Role |
|---|---|
| core | Reference model and future data structure |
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

## License
GPL-2.0-only. Review third-party licensing before imports.
