#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Finite witnesses for deletion equivalence and bounded-run capacity."""
from itertools import product,combinations
from math import comb,ceil,log2

def conflict(a,b):
    return any(x and y and max(x,y)==2 for x,y in zip(a,b))
def join(rows,m):
    return tuple(max((row[j] for row in rows),default=0) for j in range(m))
def compatible(rows):
    return all(not conflict(a,b) for a,b in combinations(rows,2))
def main():
    m=3;k=3
    ps=list(product(range(3),repeat=m))
    probes=[tuple(v if j==i else 0 for j in range(m))
            for i in range(m) for v in (1,2)]
    states=0;signatures=set()
    for rows in product(ps,repeat=k):
        if not compatible(rows):continue
        states+=1
        sig=tuple(conflict(join([rows[i] for i in keep],m),modes)
                  for size in range(k+1)
                  for keep in combinations(range(k),size)
                  for modes in probes)
        signatures.add(sig)
    assert states==len(signatures)
    print("PASS: fixed-label profile-map deletion equivalence",states,"compatible states")
    for m in range(1,13):
        counts=[0]*(m+1)
        for row in product((0,1),repeat=m):
            runs=sum(v and (i==0 or not row[i-1]) for i,v in enumerate(row))
            counts[runs]+=1
        for r in range((m+1)//2+1):
            assert sum(counts[:r+1])==sum(comb(m+1,2*j) for j in range(r+1))
        assert sum(counts)==2**m
    m=5;r=2;k=2
    choices=[row for row in product((0,1),repeat=m)
             if sum(v and (i==0 or not row[i-1]) for i,v in enumerate(row))<=r]
    sigs=set()
    for rows in product(choices,repeat=k):
        # Sentinel on m cells plus mandatory cell per owner, then retain one.
        fixed=join([row+(1,) for row in rows]+[(1,)*m+(0,)],m+1)
        assert fixed==(1,)*(m+1)
        sigs.add(tuple(conflict(row+(1,),tuple(2 if x==j else 0 for x in range(m+1)))
                       for row in rows for j in range(m)))
    assert len(sigs)==len(choices)**k
    print("PASS: run count identities m=1..12;",len(choices),"profiles per owner,",len(sigs),"distinguishable states; fixed-width bits",ceil(log2(len(sigs))))
if __name__=="__main__":main()
