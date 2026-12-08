#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Finite reference transition system, not a concurrent implementation."""
from collections import deque
from itertools import permutations, product, combinations

def conflict(a, b):
    return a[0] == b[0] and a[1] < b[2] and b[1] < a[2] and (a[3] or b[3])

def explore(requests, atomic):
    start = (0,) * len(requests)
    def held(s, i):
        return requests[i][:s[i]] if s[i] <= len(requests[i]) else ()
    def missing(s, i):
        if s[i] >= len(requests[i]):
            return ()
        return requests[i][s[i]:] if atomic else requests[i][s[i]:s[i]+1]
    def blockers(s, i):
        return {j for j in range(len(s)) if j != i and
                any(conflict(a,b) for a in missing(s,i) for b in held(s,j))}
    def cycle(edges):
        def visit(i, path):
            return i in path or any(visit(j,path|{i}) for j in edges[i])
        return any(visit(i,set()) for i in range(len(edges)))
    def moves(s):
        for i,k in enumerate(s):
            n = len(requests[i])
            if k == n:
                yield i, n+1
            elif k < n and not blockers(s,i):
                yield i, n if atomic else k+1
    q = deque([start])
    parent = {start: None}
    cycles = stuck = transitions = peak = 0
    witness = None
    while q:
        s = q.popleft()
        for i,j in combinations(range(len(s)),2):
            assert not any(conflict(a,b) for a in held(s,i) for b in held(s,j))
        if atomic:
            assert all(k in (0,len(r),len(r)+1) for k,r in zip(s,requests))
        peak = max(peak,sum(bool(held(s,i)) for i in range(len(s))))
        edges = [blockers(s,i) for i in range(len(s))]
        if cycle(edges):
            cycles += 1
            if witness is None:
                path = [s]
                while parent[path[-1]] is not None:
                    path.append(parent[path[-1]])
                witness = list(reversed(path))
        nxt = list(moves(s))
        if not nxt and not all(k == len(r)+1 for k,r in zip(s,requests)):
            stuck += 1
        for i,k in nxt:
            t = s[:i] + (k,) + s[i+1:]
            transitions += 1
            if t not in parent:
                parent[t] = s
                q.append(t)
    return dict(states=len(parent), transitions=transitions, cycles=cycles,
                stuck=stuck, peak_holders=peak, witness=witness)

def main():
    a,b,c = ((1,i,i+1,True) for i in range(3))
    pair = ((a,b),(b,a))
    bad = explore(pair,False)
    good = explore(pair,True)
    print("Opposite-order sequential:",bad)
    print("Complete admission:",good)
    assert bad["cycles"] > 0 and bad["stuck"] > 0
    assert good["cycles"] == good["stuck"] == 0
    read=(1,0,1,False)
    sharing=explore(((read,),(read,),(a,),(b,)),True)
    print("Shared reads/disjoint write:",sharing)
    assert sharing["peak_holders"] == 3
    assert sharing["cycles"] == sharing["stuck"] == 0
    orders=list(permutations((a,b,c)))
    totals=dict(states=0,transitions=0,cycles=0,stuck=0)
    for req in product(orders,repeat=3):
        result=explore(req,True)
        assert result["cycles"] == result["stuck"] == 0
        for k in totals: totals[k]+=result[k]
    print("216 three-client order assignments:",totals)
    print("PASS: finite model; no claims about fairness, external waits or kernel execution")

if __name__ == "__main__":
    main()
