# Theory-first manuscript scope
The first manuscript concerns exact resource representation, composition,
admission semantics, complexity, counterexamples, and reproducible reference
models. Device compatibility, kernel module deployment, Android power and
suspend testing are outside its acceptance criteria. Existing engineering
implementations and host measurements are auxiliary examples only. No claim
about a production Android system or a universally novel locking algorithm.

Current results: [resource algebra](resource-algebra.md) and the preceding
[prior-art distinction](../prior-art-distinction.md). Verify using
python3 verification/resource_algebra.py and
python3 verification/representation_equivalence.py. A later manuscript must
distinguish established interval algebra from independently established new
results. Continue literature review and exact-semantics comparator evaluation;
do not treat a practical combination as proof of originality.

See [dynamic ownership](dynamic-ownership.md) for the owner-only deletion lower bound and logarithmic endpoint query reference.

See [composition](composition.md) for exact projected eligibility, atomic publication and local-order counterexamples.

See [priority-sensitive admission](priority-admission.md) for exact minimum-ticket overlap queries and their costs.

See [compressed priority index](compressed-priority.md) and [unified manuscript plan](manuscript-plan.md).
