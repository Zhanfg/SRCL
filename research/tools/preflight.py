#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Local plain-text editorial flags and exact phrase overlap; no external calls."""
import argparse
import re
from pathlib import Path
from collections import Counter

def tokens(text):
    return re.findall(r"[\w]+",text.casefold())

def shingles(words,n):
    return {tuple(words[i:i+n]) for i in range(len(words)-n+1)}

def inspect(text,refs,n=8):
    words=tokens(text)
    phrases=("it is worth noting","in today's rapidly evolving","a paradigm shift",
             "delve into","game changer","unprecedented","seamlessly")
    style=[p for p in phrases if p in text.casefold()]
    sentences=[tuple(tokens(s)) for s in re.split(r"[.!?\n]+",text)]
    repeats=[(" ".join(s),c) for s,c in Counter(sentences).items() if len(s)>=n and c>1]
    sample=shingles(words,n)
    matches={name:sorted(sample & shingles(tokens(ref),n)) for name,ref in refs.items()}
    return style,repeats,matches

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("manuscript",type=Path)
    p.add_argument("references",type=Path,nargs="+")
    p.add_argument("--ngram",type=int,default=8)
    args=p.parse_args()
    if args.ngram<2: p.error("ngram must be >=2")
    refs={str(f):f.read_text(encoding="utf-8") for f in args.references}
    style,repeats,matches=inspect(args.manuscript.read_text(encoding="utf-8"),refs,args.ngram)
    print("Style flags:",style)
    print("Repeated sentences:",repeats)
    for name,items in matches.items():
        print(f"{name}: {len(items)} distinct exact {args.ngram}-word overlaps")
        for item in items[:25]: print("  "+" ".join(item))
    print("Review required; not a plagiarism verdict or AI detector. Corpus files:",len(refs))
    return 1 if style or repeats or any(matches.values()) else 0

if __name__=="__main__":
    raise SystemExit(main())
