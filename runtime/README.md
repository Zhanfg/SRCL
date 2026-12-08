# Native runtime (planned)
Native library and optional service for cooperating clients sharing one host kernel. Explicit object references and operation descriptions; bounded admission, cancellation and lifetime management. Waiting clients must not hold partial grants. No coordinator lock held across native calls; logical grants and callbacks also enter dependency analysis.
