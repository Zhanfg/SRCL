# SRCL

**Shared Resource Coordination Layer**

An additive resource coordination framework for Linux and Android, sharing the host kernel without replacing its native resource-management mechanisms.

## Research scope

- Concurrent access to the same real file or shared-memory object.
- Composable resource coordination and deadlock prevention by construction.
- Versioned, permission-checked interfaces between native Android clients and kernel components.
- Bounded resource usage, measurable overhead, and transparent diagnostics.

## Initial targets

- Android GKI 6.6 (ARM64), followed by separately validated 6.12 and 6.18 adapters.
- A portable coordination model, Android integration prototype, and independent kernel interface.
- Reproducible concurrency, ABI, boot, and performance tests.

## Status

Research and design stage. No production implementation, verified device support, or system-wide deadlock-free guarantee is claimed.

## License

GPL-2.0-only. Third-party contributions and dependencies must be compatible with the applicable licensing requirements.
