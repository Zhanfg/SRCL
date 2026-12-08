#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Exhaustive metadata lock model: two clients, two shards, opposing input order."""
from collections import deque
def run(blocking):
    order=((0,1),(1,0)) if blocking else ((0,1),(0,1))
    start=(0,0,-1,-1)
    q=deque([start]); seen={start}; edges=stuck=0
    while q:
        s=q.popleft();nexts=[]
        for c in range(2):
            phase=s[c]
            if phase==3: continue
            t=list(s)
            if phase==2:
                t[c]=3
                for j in (2,3):
                    if t[j]==c:t[j]=-1
                nexts.append(tuple(t));continue
            lock=2+order[c][phase]
            if s[lock]==-1:
                t[lock]=c;t[c]+=1;nexts.append(tuple(t))
            elif not blocking:
                # failed try: release all temporary metadata locks; no grant
                t[c]=0
                for j in (2,3):
                    if t[j]==c:t[j]=-1
                nexts.append(tuple(t))
        if not nexts and s[:2]!=(3,3): stuck+=1
        for t in nexts:
            edges+=1
            if t not in seen:seen.add(t);q.append(t)
    return len(seen),edges,stuck
bad=run(True);good=run(False)
assert bad[2]>0 and good[2]==0
print("PASS: opposite blocking order",bad,"ordered trylock",good,"(states, transitions, stuck)")
print("Finite metadata model only; retry livelock and external dependencies excluded.")
