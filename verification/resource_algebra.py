#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Independent finite oracle for the theory note. Not a concurrency implementation."""
from itertools import product
from random import Random
from collections import defaultdict

def conflict(a,b):
    return any(o==p and x<v and u<y and (m==2 or n==2)
               for o,x,y,m in a for p,u,v,n in b)

class Events:
    def __init__(self):
        self.owners={}
        self.events={}
    def change(self,batch,sign):
        for o,b,e,m in batch:
            assert 0<=b<e and m in (1,2)
            for x,d in ((b,sign),(e,-sign)):
                key=o,x
                v=self.events.setdefault(key,[0,0])
                v[m-1]+=d
                if not any(v): del self.events[key]
    def add(self,owner,batch):
        assert owner not in self.owners
        batch=tuple(batch)
        self.change(batch,1)
        self.owners[owner]=batch
    def remove(self,owner):
        self.change(self.owners.pop(owner),-1)
    def normal(self):
        out=[]
        groups=defaultdict(list)
        for (o,x),v in self.events.items():groups[o].append((x,v))
        for o,ev in sorted(groups.items()):
            read=write=0
            prev=None
            for x,(dr,dw) in sorted(ev):
                m=2 if write else 1 if read else 0
                if prev is not None and m:
                    if out and out[-1][0]==o and out[-1][2]==prev and out[-1][3]==m:
                        out[-1]=(o,out[-1][1],x,m)
                    else:out.append((o,prev,x,m))
                read+=dr;write+=dw
                assert min(read,write)>=0
                prev=x
            assert read==write==0
        return tuple(out)
def normal(batch):
    e=Events();e.add(0,batch);return e.normal()
def oracle(batch,objects,points):
    return tuple(max((m for p,b,e,m in batch if p==o and b<=x<e),default=0)
                 for o in objects for x in points)
def runlist(profile):
    return tuple((1,x,x+1,m) for x,m in enumerate(profile) if m)
def main():
    profiles=list(product(range(3),repeat=4))
    runs=[normal(runlist(p)) for p in profiles]
    probes=[[(1,x,x+1,m)] for x in range(4) for m in (1,2)]
    sigs={tuple(conflict(r,q) for q in probes) for r in runs}
    assert len(sigs)==len(profiles)
    for i,a in enumerate(profiles):
        assert oracle(runs[i],[1],range(4))==a
        for j,b in enumerate(profiles):
            expected=any(x and y and max(x,y)==2 for x,y in zip(a,b))
            assert conflict(runs[i],runs[j])==expected
            join=normal(runs[i]+runs[j])
            assert oracle(join,[1],range(4))==tuple(map(max,zip(a,b)))
            for q in probes:
                assert conflict(join,q)==(conflict(runs[i],q) or conflict(runs[j],q))
    raw=[(1,b,e,m) for b in range(4) for e in range(b+1,5) for m in (1,2)]
    for batch in product(raw,repeat=3):
        r=normal(batch)
        assert oracle(r,[1],range(4))==oracle(batch,[1],range(4))
        assert len(r)<=5 and normal(r)==r
    for n in range(1,30):
        batch=[(1,0,2*n-1,1)]+[(1,2*i-1,2*i,2) for i in range(1,n)]
        assert len(normal(batch))==2*n-1
    a=[(1,0,1,1)];b=[(1,0,2,1)];c=[(1,1,2,1)]
    assert normal(a+b)==normal(a+c) and not conflict(a,b) and not conflict(a,c)
    assert conflict(b,[(1,0,1,2)]) and not conflict(c,[(1,0,1,2)])
    rng=Random(20261209)
    points=[0,1,9,1024,1<<40,(1<<64)-1]
    coords=list(range(20))+points
    coords=sorted(set(coords))
    e=Events()
    for _ in range(10000):
        owner=rng.randrange(12)
        if owner in e.owners:e.remove(owner)
        else:
            batch=[]
            for j in range(rng.randrange(1,9)):
                b,d=sorted(rng.sample(coords,2))
                batch.append((rng.randrange(1,4),b,d,rng.randrange(1,3)))
            e.add(owner,batch)
        flat=[r for v in e.owners.values() for r in v]
        out=e.normal()
        assert oracle(out,range(1,4),coords)==oracle(flat,range(1,4),coords)
        assert normal(out)==out
    for owner in list(e.owners):e.remove(owner)
    assert not e.events and not e.normal()
    print("PASS: 81 distinct profiles, 6561 profile pairs, 8000 three-range batches")
    print("PASS: tight 2n-1 bound witnesses n=1..29; compatible-owner deletion counterexample")
    print("PASS: 10000 sparse endpoint owner transitions, full empty-state restoration")
if __name__=='__main__':main()
