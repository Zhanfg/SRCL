# Manuscript quality gate

Before author review or submission:
1. Verify each factual claim against source text, code or an experiment. Remove empty novelty claims, generic introductions, repeated conclusions and formulaic transitions; retain precise limitations and citations.
2. Run Vale (https://vale.sh/) and optionally proselint for prose. Review warnings manually; these are editing aids, not AI authorship detectors.
3. Compare the rendered manuscript text against prior drafts and lawfully available relevant papers using a local tool such as textreuse (https://github.com/ropensci/textreuse) or WCopyfind (https://wcopyfind.wfindapps.org/). Use an explicit corpus manifest and inspect each match; quote and attribute where appropriate. No universal similarity score is meaningful without corpus and method.
4. Run the lightweight local preflight script on extracted plain text and a reference corpus; review all flags. Verify DOI metadata, quotations and full-text support separately.
5. Record tool versions, corpus coverage, flags, decisions and unresolved limitations. Obtain author review. Never rewrite just to evade a detector.

No manuscript is currently cleared. A local check cannot replace a publisher's licensed full-text database. Style checks do not prove human authorship.
