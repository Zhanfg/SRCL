#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Exhaustive admission/finish/arrival model for small broker workloads."""
from collections import deque
from itertools import combinations, product

def conflict(a,b):
    return any(x[0]==y[0] and x[1]<y[2] and y[1]<x[2] and (x[3] or y[3])
               for x in a for y in b)

def explore(jobs):
    n=len(jobs)
    graph=[[conflict(a,b) for b in jobs] for a in jobs]
    start=(0,(),0,0) # arrived mask, queue, active mask, completed mask
    seen={start}; q=deque([start]); edges=0; max_active=0
    while q:
        arrived,pending,active,done=q.popleft()
        assert (active & done)==0
        assert arrived==(active|done|sum(1<<j for j in pending))
        assert len(pending)==len(set(pending))
        holders=[j for j in range(n) if active&(1<<j)]
        assert all(not graph[a][b] for a,b in combinations(holders,2))
        max_active=max(max_active,len(holders))
        moves=[]
        for j in range(n):
            bit=1<<j
            if not arrived&bit: moves.append((arrived|bit,pending+(j,),active,done))
            if active&bit: moves.append((arrived,pending,active^bit,done|bit))
        for pos,j in enumerate(pending):
            if not any(graph[j][k] for k in holders+list(pending[:pos])):
                moves.append((arrived,pending[:pos]+pending[pos+1:],active|(1<<j),done))
        # All active jobs have no admission-wait edge. Pending->pending
        # edges strictly decrease the position in the pending queue.
        assert moves or done==(1<<n)-1
        for nxt in moves:
            edges+=1
            if nxt not in seen: seen.add(nxt);q.append(nxt)
    return len(seen),edges,max_active

if __name__=="__main__":
    a=(1,0,1,1);b=(2,0,1,1);ar=(1,0,1,0);c=(1,1,2,1)
    choices=[(a,),(b,),(ar,),(c,),(a,b),(b,a)]
    total=edges=0
    for jobs in product(choices,repeat=3):
        x,y,_=explore(jobs);total+=x;edges+=y
    assert explore(((ar,),(ar,),(c,)))[2]==3
    print(f"PASS: {len(choices)**3} broker workloads, {total} states, {edges} transitions, shared parallelism retained")
    print("Bounded normal-operation model, not a C proof or external I/O liveness proof.")
