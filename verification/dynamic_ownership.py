#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Sequential sparse endpoint AVL, independently checked against raw ranges."""
from dataclasses import dataclass
from random import Random
from itertools import product

ZERO=(0,0,0,0)
def cat(a,b):
    ar,aw,mr,mw=a; br,bw,nr,nw=b
    return ar+br,aw+bw,max(mr,ar+nr),max(mw,aw+nw)
def event(d):
    r,w=d
    return r,w,max(0,r),max(0,w)
@dataclass(frozen=True)
class Node:
    key:int
    delta:tuple
    left:object
    right:object
    h:int
    lo:int
    hi:int
    summary:tuple
def height(t):return t.h if t else 0
def summary(t):return t.summary if t else ZERO
def node(k,d,l=None,r=None):
    return Node(k,d,l,r,1+max(height(l),height(r)),l.lo if l else k,
                r.hi if r else k,cat(cat(summary(l),event(d)),summary(r)))
def left(t):
    r=t.right
    return node(r.key,r.delta,node(t.key,t.delta,t.left,r.left),r.right)
def right(t):
    l=t.left
    return node(l.key,l.delta,l.left,node(t.key,t.delta,l.right,t.right))
def balance(t):
    d=height(t.left)-height(t.right)
    if d>1:
        l=t.left
        if height(l.right)>height(l.left):t=node(t.key,t.delta,left(l),t.right)
        return right(t)
    if d< -1:
        r=t.right
        if height(r.left)>height(r.right):t=node(t.key,t.delta,t.left,right(r))
        return left(t)
    return t
def popmin(t):
    if not t.left:return t,t.right
    m,l=popmin(t.left)
    return m,balance(node(t.key,t.delta,l,t.right))
def edit(t,k,d):
    if not t:return node(k,d) if any(d) else None
    if k<t.key:return balance(node(t.key,t.delta,edit(t.left,k,d),t.right))
    if k>t.key:return balance(node(t.key,t.delta,t.left,edit(t.right,k,d)))
    v=tuple(a+b for a,b in zip(t.delta,d))
    if any(v):return node(k,v,t.left,t.right)
    if not t.left:return t.right
    if not t.right:return t.left
    m,r=popmin(t.right)
    return balance(node(m.key,m.delta,t.left,r))
def prefix(t,b):
    s=ZERO
    while t:
        if t.key>b:t=t.left
        else:
            s=cat(s,cat(summary(t.left),event(t.delta)));t=t.right
    return s
def inside(t,b,e):
    if not t or t.hi<=b or t.lo>=e:return ZERO
    if b<t.lo and t.hi<e:return t.summary
    v=event(t.delta) if b<t.key<e else ZERO
    return cat(cat(inside(t.left,b,e),v),inside(t.right,b,e))
def audit(t):
    if not t:return 0
    n=audit(t.left)+audit(t.right)+1
    assert abs(height(t.left)-height(t.right))<=1
    assert t==node(t.key,t.delta,t.left,t.right) and any(t.delta)
    assert not t.left or t.left.hi<t.key
    assert not t.right or t.right.lo>t.key
    return n
class State:
    def __init__(self):self.roots={};self.owners={}
    def change(self,batch,sign):
        for o,b,e,m in batch:
            d=(sign,0) if m==1 else (0,sign)
            t=edit(self.roots.get(o),b,d)
            t=edit(t,e,tuple(-x for x in d))
            if t:self.roots[o]=t
            else:self.roots.pop(o,None)
    def add(self,i,batch):
        batch=tuple(batch)
        if i in self.owners or not batch or any(not(0<=b<e and m in (1,2)) for o,b,e,m in batch):
            raise ValueError("invalid insert")
        self.change(batch,1);self.owners[i]=batch
    def remove(self,i):
        if i not in self.owners:raise ValueError("unknown owner")
        self.change(self.owners.pop(i),-1)
    def query(self,q):
        o,b,e,m=q
        if not(0<=b<e and m in (1,2)):raise ValueError("invalid query")
        t=self.roots.get(o)
        r,w,_,_=prefix(t,b);_,_,mr,mw=inside(t,b,e)
        return w+mw>0 or (m==2 and r+mr>0)

def raw(q,owners):
    o,b,e,m=q
    return any(o==p and b<y and x<e and (m==2 or n==2)
               for batch in owners.values() for p,x,y,n in batch)
def lower_bound():
    k,m=2,4; signatures=set()
    for masks in product(range(1<<m),repeat=k):
        s=State()
        s.add(k,[(1,0,m,1)])
        for i,mask in enumerate(masks):
            s.add(i,[(1,m,m+1,1)]+[(1,j,j+1,1) for j in range(m) if mask>>j&1])
        assert all(s.query((1,j,j+1,2)) for j in range(m+1))
        sig=[]
        for i in range(k):
            a=State()
            for owner,batch in s.owners.items():a.add(owner,batch)
            for owner in list(a.owners):
                if owner!=i:a.remove(owner)
            sig.extend(a.query((1,j,j+1,2)) for j in range(m))
        signatures.add(tuple(sig))
    assert len(signatures)==1<<(k*m)
    print("PASS: 256 compatible owner assignments with identical aggregate, 256 distinct deletion signatures")
def stress():
    rng=Random(20261209);s=State();checks=0;peak=0
    for step in range(12000):
        i=rng.randrange(24)
        if i in s.owners:s.remove(i)
        else:
            batch=[]
            for _ in range(rng.randrange(1,9)):
                # Sparse endpoints that can be new at each mutation.
                b=rng.choice([rng.randrange(50),rng.randrange(1<<48),(1<<64)-100])
                batch.append((rng.randrange(1,5),b,b+rng.randrange(1,80),rng.randrange(1,3)))
            if step%7==0:batch.append(batch[0])
            s.add(i,batch)
        peak=max(peak,sum(audit(t) for t in s.roots.values()))
        for _ in range(24):
            o,b,e,m=rng.choice([r for a in s.owners.values() for r in a] or [(1,0,1,1)])
            q=rng.choice([(o,b,e,rng.randrange(1,3)),(o,e,e+1,rng.randrange(1,3)),
                          (o,max(0,b-1),max(1,b),rng.randrange(1,3)),
                          (rng.randrange(1,6),0,1<<64,rng.randrange(1,3))])
            assert s.query(q)==raw(q,s.owners);checks+=1
    for i in list(s.owners):s.remove(i)
    assert not s.roots
    s.add(0,[(1,0,1,1),(1,0,1,1)])
    for call in (lambda:s.add(0,[(1,1,2,2)]),lambda:s.remove(99),lambda:s.add(1,[(1,2,2,1)])):
        try:call()
        except ValueError:pass
        else:raise AssertionError("invalid operation accepted")
    assert s.query((1,0,1,2)) and not s.query((1,0,1,1)) and not s.query((1,1,2,2))
    s.remove(0);assert not s.roots
    print(f"PASS: 12000 owner mutations, {checks} differential queries, peak {peak} endpoint keys; invalid operations and empty restoration")
if __name__=="__main__":
    lower_bound();stress()
