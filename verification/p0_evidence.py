#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Paired, serialized workload for sequential priority-index equivalence."""
import argparse
import json
from math import inf
from pathlib import Path
from random import Random
from statistics import median
from priority_admission import Index, raw
from compressed_priority import Compact

SEEDS = (101, 202, 303)
KINDS = ("unit", "mixed", "clustered", "finite")

def generate():
    cases = []
    for kind in KINDS:
        for seed in SEEDS:
            rng = Random(seed)
            width = 8 if kind == "finite" else 64
            limit = 1 << width
            live = {}
            ops = []
            def interval():
                begin = rng.randrange(limit if kind != "clustered" else 256)
                length = 1 if kind == "unit" else rng.choice((1, 17, 1 << 40, 1 << 60)) if kind == "mixed" else rng.randrange(1, 64)
                return [rng.randrange(1, 4), begin, min(limit, begin + length), rng.randrange(1, 3)]
            for step in range(200):
                if live and (len(live) >= 24 or rng.randrange(3) == 0):
                    ticket = rng.choice(sorted(live))
                    del live[ticket]
                    ops.append({"op": "remove", "ticket": ticket})
                else:
                    batch = [interval() for _ in range(rng.randrange(1, 5))]
                    live[step] = batch
                    ops.append({"op": "add", "ticket": step, "batch": batch})
                for _ in range(4):
                    if live and rng.randrange(2) == 0:
                        obj, b, e, mode = rng.choice([r for batch in live.values() for r in batch])
                        q = rng.choice(([obj,b,e,3-mode], [obj,0,limit,2], [obj,max(0,b-1),max(1,b),2]))
                    else:
                        q = interval()
                    ops.append({"op":"query", "range":q})
            for ticket in sorted(live):
                ops.append({"op":"remove", "ticket":ticket})
            cases.append({"kind":kind,"seed":seed,"width":width,"operations":ops})
    return {"schema":1,"source":"synthetic sequential operations","cases":cases}

def mask(r):
    o,b,e,m = r
    return o, ((1 << (e-b))-1) << b, m

def bitset_query(batches, q):
    """Fixed 256-cell universe only; per-ticket masks, not MRLock."""
    obj, bits, mode = mask(q)
    return min((t for t, rs in batches.items() if any(
        o == obj and (mode == 2 or m == 2) and bits & v
        for o,v,m in map(mask,rs))), default=inf)

def replay(case):
    a,b = Index(case["width"]), Compact(case["width"])
    rows, nodes = [], []
    for index, op in enumerate(case["operations"]):
        if op["op"] == "add":
            for model in (a,b):
                model.add(op["ticket"],op["batch"])
        elif op["op"] == "remove":
            for model in (a,b):
                model.remove(op["ticket"])
        elif op["op"] == "query":
            q = op["range"]
            expected = raw(a.batches,[q])
            assert a.query(q) == b.query(q) == expected
            assert b.visits <= a.visits
            if case["width"] == 8:
                assert bitset_query(a.batches,q) == expected
            rows.append({"operation":index,"minimum_ticket":None if expected == inf else expected,
                         "uncompressed_visits":a.visits,"compressed_visits":b.visits})
            continue
        else:
            raise ValueError("unknown operation")
        na,ma = a.audit()
        nb,mb = b.audit()
        assert ma == mb and nb <= na
        nodes.append({"operation":index,"uncompressed_nodes":na,"compressed_nodes":nb,"memberships":ma})
    assert a.audit() == b.audit() == (0,0)
    nonempty = [r for r in nodes if r["uncompressed_nodes"]]
    return {"kind":case["kind"],"seed":case["seed"],"queries":rows,"states":nodes,
            "summary":{"query_count":len(rows),"state_count":len(nodes),
                       "peak_uncompressed_nodes":max(r["uncompressed_nodes"] for r in nodes),
                       "peak_compressed_nodes":max(r["compressed_nodes"] for r in nodes),
                       "peak_memberships":max(r["memberships"] for r in nodes),
                       "median_paired_node_reduction":median(1-r["compressed_nodes"]/r["uncompressed_nodes"] for r in nonempty),
                       "total_uncompressed_visits":sum(r["uncompressed_visits"] for r in rows),
                       "total_compressed_visits":sum(r["compressed_visits"] for r in rows),
                       "bitset_queries":len(rows) if case["width"]==8 else 0}}

def write(path,value):
    path.write_text(json.dumps(value,indent=2,sort_keys=True,allow_nan=False)+"\n")

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--output",type=Path,required=True)
    p.add_argument("--dataset",type=Path)
    args=p.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    dataset=json.loads(args.dataset.read_text()) if args.dataset else generate()
    results=[replay(c) for c in dataset["cases"]]
    write(args.output/"dataset.json",dataset)
    write(args.output/"results.json",results)
    write(args.output/"summary.json",[{"kind":r["kind"],"seed":r["seed"],**r["summary"]} for r in results])
    print("PASS:",len(results),"cases,",sum(r["summary"]["query_count"] for r in results),"queries")

if __name__=="__main__":
    main()
