#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Select the best tested compact mode per workload, without fitting on hidden data."""
import csv
import statistics
import sys

def main(path):
    with open(path,newline="") as f:
        rows=list(csv.DictReader(f))
    for scenario in sorted({int(r["scenario"]) for r in rows}):
        groups={}
        for mode in (0,1,2):
            group=[float(r["grants_per_second"]) for r in rows if
                   int(r["scenario"])==scenario and int(r["mode"])==mode]
            if len(group)<3 or any(x<=0 for x in group):
                raise ValueError(f"incomplete/invalid trials for {scenario}/{mode}")
            groups[mode]=statistics.median(group)
        best=max((1,2),key=groups.get)
        print(f"scenario={scenario}, tested compact mode={best}, median={groups[best]:.2f}, baseline={groups[0]:.2f}")
    print("Calibration on this data only. Independently repeat on target; no live-optimality claim.")

if __name__=="__main__":
    if len(sys.argv)!=2: raise SystemExit("usage: tune_policy.py partition-bench.csv")
    main(sys.argv[1])
