# Verification
Run `python3 verification/admission_model.py` for exhaustive reachable-state enumeration of small abstract cases. It compares sequential acquisitions with atomic complete-set grants, checks incompatible grants, circular wait and terminal stalls, and tests preservation of shared reads plus disjoint writes.

This is not a concurrent implementation or a general proof. The model has finite one-shot requests, no external waits, no execution failures and abstract atomic transitions. Cancellation, fairness, native dependencies and dynamic resource discovery remain open.
