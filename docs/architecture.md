# ADR 0001: additive resource coordination
Status: proposed. One host kernel; cooperating clients only. Coordination metadata is independent of native object storage. Resolve object identity and lifetime at the trusted boundary. Preserve native access controls and semantics.

Order: specify semantics and aliases; model-check concurrent admission and cancellation; compare index designs; build host/Android clients; add minimal authorized kernel operations only when necessary. No system-wide deadlock or performance guarantee.
