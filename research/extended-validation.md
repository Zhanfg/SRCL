# Extended validation evidence

The baseline d73af98564271203648045ee987ee8a58db09e24 passed three independent CI rounds (run 48104347693). On a separate Linux x86-64 VPS using GCC 14.2, eight deterministic seeds over five implementation tests produced 40 successful runs, 4,160,000 index queries and 960,000 coordinator transitions. The stress variants completed 800,000 grants each across eight workers, totaling 2,400,000. Broker boundary checks exercised 1,800 cases per normal/sanitizer configuration, including truncated ancillary data, invalid descriptor types, access modes, offset limits, and valid boundary writes; the descriptor count and rejected-write sentinel remained unchanged.

These figures describe executions, not unique cases or statistical confidence. Stress changes iteration count, not run duration; no multi-day durability or starvation guarantee follows. The tests use synthetic workloads on a cooperating host. The published reproduction scripts preserve test variations, and CI artifacts record toolchain, exact commit and logs. The optional kernel probe is only an ABI handshake; Android cross-compilation is not a device test.

The compact partitioned structures, the supervised runtime and the I/O broker are separate implementations. Do not attribute compact-coordinator throughput measurements to the broker or claim that its process-lifetime guarantee extends to arbitrary shared-memory clients.

Run: `python3 verification/extended.py --cc gcc --seeds --stress`; `make test-broker-boundaries CC=gcc`. Repeat with Clang and the sanitizer flags in the extended workflow.

Publication is blocked on manuscript review, evidence-to-claim audit, source verification and corpus coverage. The existing server-side arXiv gate requires a clean preflight and user review of the preview before submission. An empty self-overlap corpus cannot substantiate a full-text similarity claim.
