#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Finite specification checks, not a model of compiled C."""
from itertools import product, combinations
from collections import deque

def conflict(a,b):
    return any(x and y and max(x,y)==2 for x,y in zip(a,b))

def projection():
    # two domains, two points per domain, every profile represented exactly.
    ps=list(product(range(3),repeat=4))
    cases=0
    for x in ps:
        for a in ps:
            for p in ps:
                glob=not conflict(x,a) and not conflict(x,p)
                local=all(not conflict(x[i:i+2],a[i:i+2]) and
                          not conflict(x[i:i+2],p[i:i+2]) for i in (0,2))
                assert glob==local
                cases+=1
    print("PASS: exact projected eligibility",cases,"profile triples")

def acyclic(edges):
    remaining=set(range(3))
    while remaining:
        sinks={v for v in remaining if not any(a==v and b in remaining for a,b in edges)}
        if not sinks:return False
        remaining-=sinks
    return True
def ordering():
    pairs=[(a,b) for a in range(3) for b in range(3) if a!=b]
    dag=0
    for bits in product((0,1),repeat=len(pairs)):
        edges={p for p,b in zip(pairs,bits) if b}
        ok=acyclic(edges);dag+=ok
        # independent oracle: existence of consistent strict rank assignment
        rank_ok=any(len(set(r))==3 and all(r[a]>r[b] for a,b in edges)
                    for r in product(range(3),repeat=3))
        assert ok==rank_ok
        every_sink=all(any(not any(a==v and b in subset for a,b in edges)
                           for v in subset)
                       for n in (1,2,3) for subset in combinations(range(3),n))
        assert ok==every_sink
    assert not acyclic({(0,1),(1,2),(2,0)})
    print("PASS: 64 precedence graphs;",dag,"acyclic; 3-domain cycle reproduced")

def fifo():
    # one-shot pending/active/done, fixed ticket order 0<1<2.
    # all 3^2 possible profiles except empty, independently for three clients.
    profiles=[p for p in product(range(3),repeat=2) if any(p)]
    states=edges=0
    for req in product(profiles,repeat=3):
        initial=(0,0,0); q=deque([initial]);seen={initial}
        while q:
            s=q.popleft();states+=1;nexts=[]
            for i,v in enumerate(s):
                if v==1:
                    t=list(s);t[i]=2;nexts.append(tuple(t))
                if v==0 and not any(conflict(req[i],req[j]) and
                        (s[j]==1 or (j<i and s[j]==0)) for j in range(3)):
                    t=list(s);t[i]=1;nexts.append(tuple(t))
            assert nexts or s==(2,2,2)
            assert all(not conflict(req[i],req[j]) for i,j in combinations(range(3),2)
                       if s[i]==s[j]==1)
            for t in nexts:
                edges+=1
                if t not in seen:seen.add(t);q.append(t)
    print("PASS: finite conflict FIFO",len(profiles)**3,"request assignments,",states,"states,",edges,"transitions")

# One-shot admit then release by 3 clients. Two domains, each one resource
# with mode 0/1/2. A state has phase per client, guard owner per domain,
# concrete owner bitset per domain and abstract committed owner bitset.
# Phases: acquire (0), validate (1), publish (2), unlock (3),
# active (4), acquire release (5), erase (6), unlock release (7), done (8),
# failed admission cleanup (9). No retries on BUSY in this finite model.
def explore(req,broken=False):
    n=len(req);d=len(req[0]); touched=[tuple(i for i,m in enumerate(r) if m) for r in req]
    initial=((0,)*n,(-1,)*d,(0,)*d,0)
    seen={initial};q=deque([initial]);prev={};count=0
    def fail(s,msg):
        path=[]
        while s in prev:
            old,act=prev[s];path.append(act);s=old
        return count,list(reversed(path))+[msg]
    while q:
        s=q.popleft();ph,g,records,live=s
        if any(conflict(req[i],req[j]) for i,j in combinations(range(n),2)
               if live>>i&1 and live>>j&1):
            return fail(s,"incompatible committed grants")
        for k in range(d):
            expected=sum(1<<i for i in range(n) if live>>i&1 and req[i][k])
            # Uncommitted projection differences must be guarded by the
            # client that owns the changed record.
            diff=records[k]^expected
            if not broken and diff and (g[k]<0 or diff!=(1<<g[k])):
                return fail(s,"unguarded partial publication")
        for i,p in enumerate(ph):
            h=list(ph);a=list(g);r=list(records);l=live
            ds=touched[i];held=[k for k in ds if g[k]==i]
            action=""
            if p in (0,5):
                missing=[k for k in ds if g[k]!=i]
                if not missing:h[i]=1 if p==0 else 6;action="guards complete"
                elif g[missing[0]]<0:a[missing[0]]=i;action=f"guard {missing[0]}"
                elif p==0:h[i]=9;action="busy"
                else:
                    # release retries with temporary guards dropped
                    if not held:continue
                    for k in held:a[k]=-1
                    action="release busy"
            elif p==1:
                assert len(held)==len(ds)
                bad=any(req[i][k] and req[j][k] and max(req[i][k],req[j][k])==2
                        for k in ds for j in range(n) if records[k]>>j&1)
                if not broken:
                    assert bad==any(conflict(req[i],req[j]) for j in range(n) if live>>j&1)
                h[i]=9 if bad else 2;action="deny" if bad else "validate"
                if broken and not bad:
                    for k in held:a[k]=-1
            elif p in (2,6):
                if not broken or p==6:assert len(held)==len(ds)
                missing=[k for k in ds if bool(records[k]>>i&1)!=(p==2)]
                if missing:
                    k=missing[0];r[k]^=1<<i;action=f"write domain {k}"
                else:
                    l=l|(1<<i) if p==2 else l&~(1<<i)
                    h[i]=3 if p==2 else 7;action="linearize"
            elif p in (3,7,9):
                if held:a[held[-1]]=-1;action="unlock"
                else:h[i]=4 if p==3 else 8;action="return"
            elif p==4:h[i]=5;action="release"
            else:continue
            t=(tuple(h),tuple(a),tuple(r),l);count+=1
            if t not in seen:seen.add(t);prev[t]=(s,f"P{i} {action}");q.append(t)
    return len(seen),count
def main():
    projection();ordering();fifo()
    fixtures=[((2,2),(2,0),(0,2)),((1,1),(1,0),(0,2)),((2,0),(0,2),(1,1))]
    for req in fixtures:
        result=explore(req)
        assert isinstance(result[1],int),result
        print("PASS: atomic publication",req,result,"(states, transitions)")
    witness=explore(fixtures[0],broken=True)
    assert isinstance(witness[1],list) and witness[1][-1]=="incompatible committed grants"
    print("PASS: weakened publication rejected:", " -> ".join(witness[1]))
if __name__=="__main__":main()
