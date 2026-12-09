# Owner deletion: observational state and bounded-run lower bound

For a fixed live label set L, associate each owner with its three-valued conflict
profile. Two states are indistinguishable under arbitrary valid owner deletions
and external conflict probes iff their owner-to-profile maps are equal. Sufficiency:
after any identical deletion sequence the remaining profiles are identical and
so is their join; the probes agree. Necessity: if one owner's profile differs,
delete all other owners and use the singleton probe from the observational
characterization theorem. This statement applies to deletion and probe only,
not to partial release, application I/O, ownership delegation or raw multiset
inspection. An owner profile is sufficient for a fresh derived index if stored
as a complete equivalent batch; raw entries need not be retained semantically,
although the reference implementation retains them for count updates.

For m contiguous unit cells, the number of binary subsets with at most r
maximal nonempty runs is F(m,r)=sum_{j=0}^r binom(m+1,2j), taking out-of-range
binomial coefficients as zero. Each j-run subset is uniquely determined by
2j strictly increasing boundaries among m+1 boundaries, paired consecutively.
Add a mandatory read on a separate object to each of k variable owners and
one sentinel reading all m cells. Each variable owner uses at most r+1 intervals,
and the sentinel one. The aggregate profile and live labels are fixed.
The deletion/probe argument yields at least F(m,r)^k distinct encodings:
ceil(k log2 F(m,r)) fixed-width bits. For r>=ceil(m/2), F=2^m and the original
km-bit bound is recovered. For r=1, F=1+m(m+1)/2; the bound is Theta(k log m)
as m grows. The bound is tight for this finite family as state capacity:
enumerative rank per assignment encodes the family in ceil(log2 F^k) bits,
with the live label set and universe fixed and no time-efficiency guarantee.
Not a claim of a new succinct dictionary or lower bound in the cell-probe model.

Related: Raman et al., Succinct Indexable Dictionaries (arXiv:0705.0552),
the standard subset counting bound; Barbay, Claude and Navarro, Compact
Binary Relation Representations (arXiv:1201.3602), owner-cell incidence
relations; Yu, Cell-probe Lower Bounds for Dynamic Problems (STOC 2016,
DOI 10.1145/2897518.2897556), a time lower bound for dynamic interval union.
The present proof is a reduction from deletion/probe observability to
distinguishing a family of owner profiles. It does not establish priority.
The state space bound counts all retained information, not only auxiliary
index bytes.

Reproduction: python3 verification/owner_state_equivalence.py.
