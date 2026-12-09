#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Path-compressed version of the exact dyadic ticket index."""
from itertools import product
from random import Random
from math import inf
from priority_admission import Index, Heap, best, raw

class Cell:
    def __init__(self,l,h):
        self.l=l;self.h=h;self.local=Heap()
        self.left=self.right=None;self.best=inf

class Compact(Index):
    def edit(self,t,l,h,b,e,key,add):
        if e<=l or h<=b:return t
        assert t is None or l<=t.l<t.h<=h
        exact=t is not None and (t.l,t.h)==(l,h)
        if b<=l and h<=e:
            if not exact:
                assert add
                old=t;t=Cell(l,h)
                if old is not None:
                    mid=(l+h)//2
                    if old.h<=mid:t.left=old
                    else:assert old.l>=mid;t.right=old
            (t.local.add if add else t.local.remove)(key)
        else:
            mid=(l+h)//2
            assert l<mid<h
            a=c=None
            if exact:a,c=t.left,t.right
            elif t is not None:
                if t.h<=mid:a=t
                else:assert t.l>=mid;c=t
            a=self.edit(a,l,mid,b,e,key,add)
            c=self.edit(c,mid,h,b,e,key,add)
            if not exact:
                if a is None:return c
                if c is None:return a
                t=Cell(l,h)
            t.left=a;t.right=c
        if not t.local.a:
            if t.left is None:return t.right
            if t.right is None:return t.left
        t.best=min(t.local.minimum(),best(t.left),best(t.right))
        return t
    def fold(self,t,l,h,b,e):
        self.visits+=1
        if t is None or e<=t.l or t.h<=b:return inf
        if b<=t.l and t.h<=e:return t.best
        return min(t.local.minimum(),self.fold(t.left,0,0,b,e),
                   self.fold(t.right,0,0,b,e))
    def audit(self):
        def visit(t):
            if t is None:return 0,0,0
            w=t.h-t.l
            assert w>0 and not(w&(w-1)) and t.l%w==0
            t.local.audit()
            assert t.local.a or (t.left and t.right)
            mid=(t.l+t.h)//2
            if t.left:assert t.l<=t.left.l<t.left.h<=mid
            if t.right:assert mid<=t.right.l<t.right.h<=t.h
            assert t.best==min(t.local.minimum(),best(t.left),best(t.right))<inf
            a,b,c=visit(t.left);d,e,f=visit(t.right)
            return 1+a+d,len(t.local.a)+b+e,bool(t.local.a)+c+f
        all_stats=[visit(t) for t in self.roots.values()]
        nodes=sum(x for x,y,z in all_stats)
        members=sum(y for x,y,z in all_stats)
        occupied=sum(z for x,y,z in all_stats)
        assert nodes<=2*occupied-len(self.roots)
        assert occupied<=members<=2*self.w*sum(map(len,self.batches.values()))
        return nodes,members
def compare(a,b,q):
    x=a.query(q);y=b.query(q)
    assert x==y==raw(a.batches,[q])
    assert b.visits<=a.visits
def small():
    rs=[(1,b,e,m) for b in range(4) for e in range(b+1,5) for m in (1,2)]
    a=Index(2);b=Compact(2);checks=0
    for x,y in product(rs,repeat=2):
        for s in (a,b):s.add(1,[x,x]);s.add(9,[y])
        for q in rs:compare(a,b,q);checks+=1
        for s in (a,b):s.remove(1)
        for q in rs:compare(a,b,q);checks+=1
        for s in (a,b):s.remove(9);assert s.audit()==(0,0)
    print("PASS:",checks,"exhaustive small-universe queries",flush=True)
def trial(kind):
    rng=Random(20261209);a=Index(64);b=Compact(64)
    stats=[];checks=0
    for step in range(2000):
        if a.batches and (len(a.batches)>=64 or rng.randrange(3)==0):
            t=rng.choice(list(a.batches))
            for s in (a,b):s.remove(t)
        else:
            batch=[]
            for _ in range(rng.randrange(1,5)):
                x=rng.randrange(1<<64)
                if kind=="unit":length=1
                elif kind=="mixed":length=rng.choice([1,17,1<<40,1<<60])
                else:x=rng.randrange(256);length=rng.randrange(1,64)
                batch.append((rng.randrange(1,4),x,min(1<<64,x+length),rng.randrange(1,3)))
            for s in (a,b):s.add(step,batch)
        if step%10==0:
            na,ma=a.audit();nb,mb=b.audit()
            assert ma==mb and nb<=na
            stats.append((na,nb,ma))
        for _ in range(8):
            o,x,y,m=rng.choice([r for v in a.batches.values() for r in v] or [(1,0,1,1)])
            q=rng.choice([(o,x,y,rng.randrange(1,3)),(o,0,1<<64,2),
                (o,max(0,x-1),max(1,x),2),(o,min(y,(1<<64)-1),min(y+1,1<<64),2)])
            compare(a,b,q);checks+=1
    for t in list(a.batches):
        for s in (a,b):s.remove(t)
    assert a.audit()==b.audit()==(0,0)
    from statistics import median
    active=[x for x in stats if x[0]]
    print("PASS:",kind,checks,"queries; sampled peak old/new nodes",max(x[0] for x in stats),max(x[1] for x in stats),
          "peak memberships",max(x[2] for x in stats),"median paired node reduction",round(100*median(1-x[1]/x[0] for x in active),2),
          "max query visits old/new",a.max_query,b.max_query,flush=True)
def adversarial():
    a=Index(64);b=Compact(64)
    for s in (a,b):s.add(0,[(1,1,2,2)])
    assert a.audit()==(65,1) and b.audit()==(1,1)
    for s in (a,b):s.add(1,[(1,0,1<<64,2)])
    assert b.audit()==(2,2)
    for q in [(1,1,2,1),(1,3,4,2),(1,0,1<<64,2)]:compare(a,b,q)
    for s in (a,b):s.remove(1);s.remove(0);assert s.audit()==(0,0)
    print("PASS: unary compression 65 -> 1 nodes, nested occupied ancestor preserved",flush=True)
if __name__=="__main__":
    small();adversarial()
    for kind in ("unit","mixed","clustered"):trial(kind)
