#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Exact minimum-ticket overlapping interval index; sequential reference."""
from itertools import product
from random import Random
from math import inf

class Heap:
    def __init__(self):
        self.a=[];self.pos={}
    def swap(self,i,j):
        a=self.a;a[i],a[j]=a[j],a[i]
        self.pos[a[i]]=i;self.pos[a[j]]=j
    def up(self,i):
        while i:
            p=(i-1)//2
            if self.a[p]<=self.a[i]:break
            self.swap(i,p);i=p
    def down(self,i):
        a=self.a
        while 2*i+1<len(a):
            j=2*i+1
            if j+1<len(a) and a[j+1]<a[j]:j+=1
            if a[i]<=a[j]:break
            self.swap(i,j);i=j
    def add(self,x):
        assert x not in self.pos
        self.pos[x]=len(self.a);self.a.append(x);self.up(len(self.a)-1)
    def remove(self,x):
        i=self.pos.pop(x);last=self.a.pop()
        if i==len(self.a):return
        self.a[i]=last;self.pos[last]=i
        if i and self.a[i]<self.a[(i-1)//2]:self.up(i)
        else:self.down(i)
    def minimum(self):return self.a[0][0] if self.a else inf
    def audit(self):
        assert len(self.a)==len(self.pos)
        assert all(self.pos[x]==i and (not i or self.a[(i-1)//2]<=x)
                   for i,x in enumerate(self.a))
class Node:
    def __init__(self):
        self.local=Heap();self.left=None;self.right=None;self.best=inf
def best(t):return t.best if t else inf
class Index:
    def __init__(self,w):
        assert w>=1
        self.w=w;self.limit=1<<w;self.roots={};self.batches={}
        self.visits=0;self.max_query=0
    def valid(self,r):
        o,b,e,m=r
        return o>0 and 0<=b<e<=self.limit and m in (1,2)
    def edit(self,t,l,h,b,e,key,add):
        if e<=l or h<=b:return t
        if t is None:
            assert add
            t=Node()
        if b<=l and h<=e:
            (t.local.add if add else t.local.remove)(key)
        else:
            mid=(l+h)//2
            t.left=self.edit(t.left,l,mid,b,e,key,add)
            t.right=self.edit(t.right,mid,h,b,e,key,add)
        t.best=min(t.local.minimum(),best(t.left),best(t.right))
        return t if t.best!=inf else None
    def change(self,ticket,batch,add):
        for j,(o,b,e,m) in enumerate(batch):
            k=o,m
            t=self.edit(self.roots.get(k),0,self.limit,b,e,(ticket,j),add)
            if t is None:self.roots.pop(k,None)
            else:self.roots[k]=t
    def add(self,ticket,batch):
        batch=tuple(batch)
        if ticket in self.batches or ticket<0 or not batch or not all(map(self.valid,batch)):
            raise ValueError("invalid request")
        self.change(ticket,batch,True);self.batches[ticket]=batch
    def remove(self,ticket):
        if ticket not in self.batches:raise ValueError("unknown ticket")
        self.change(ticket,self.batches.pop(ticket),False)
    def fold(self,t,l,h,b,e):
        self.visits+=1
        if t is None or e<=l or h<=b:return inf
        if b<=l and h<=e:return t.best
        mid=(l+h)//2
        return min(t.local.minimum(),self.fold(t.left,l,mid,b,e),
                   self.fold(t.right,mid,h,b,e))
    def query(self,q):
        if not self.valid(q):raise ValueError("invalid query")
        o,b,e,m=q;self.visits=0
        r=self.fold(self.roots.get((o,2)),0,self.limit,b,e)
        if m==2:r=min(r,self.fold(self.roots.get((o,1)),0,self.limit,b,e))
        self.max_query=max(self.max_query,self.visits)
        assert self.visits<=2*(4*self.w+1)
        return r
    def blocker(self,batch):return min(map(self.query,batch),default=inf)
    def audit(self):
        def visit(t):
            if t is None:return 0,0
            t.local.audit()
            assert t.best==min(t.local.minimum(),best(t.left),best(t.right))<inf
            a,b=visit(t.left);c,d=visit(t.right)
            return 1+a+c,len(t.local.a)+b+d
        stats=[visit(t) for t in self.roots.values()]
        n=sum(map(len,self.batches.values()))
        nodes=sum(x for x,y in stats);members=sum(y for x,y in stats)
        assert members<=2*self.w*n and nodes<= (4*self.w+1)*n
        return nodes,members

def clash(a,b):
    o,x,y,m=a;p,u,v,n=b
    return o==p and x<v and u<y and (m==2 or n==2)
def raw(batches,batch):
    return min((t for t,rs in batches.items() if any(clash(a,b) for a in rs for b in batch)),default=inf)

def finite():
    rs=[(1,b,e,m) for b in range(8) for e in range(b+1,9) for m in (1,2)]
    s=Index(3);checks=0
    for a,b in product(rs,repeat=2):
        s.add(1,[a,a]);s.add(9,[b])
        for q in rs:
            assert s.query(q)==raw(s.batches,[q]);checks+=1
        s.remove(1)
        for q in rs:
            assert s.query(q)==raw(s.batches,[q]);checks+=1
        s.remove(9);assert not s.roots
    print("PASS: exhaustive interval pairs, duplicate memberships and deletion;",checks,"queries",flush=True)
def sparse():
    rng=Random(20261209);s=Index(64);peak_nodes=peak_members=0;checks=0
    for step in range(5000):
        if s.batches and (len(s.batches)>36 or rng.randrange(2)==0):
            s.remove(rng.choice(list(s.batches)))
        else:
            batch=[]
            for _ in range(rng.randrange(1,7)):
                b=rng.choice([rng.randrange(256),rng.randrange(1<<64),(1<<64)-1])
                e=min(1<<64,b+rng.choice([1,17,1<<40,1<<60]))
                batch.append((rng.randrange(1,4),b,e,rng.randrange(1,3)))
            s.add(step,batch)
        if step%10==0:
            n,m=s.audit();peak_nodes=max(n,peak_nodes);peak_members=max(m,peak_members)
        for _ in range(8):
            o,b,e,m=rng.choice([r for a in s.batches.values() for r in a] or [(1,0,1,1)])
            q=rng.choice([(o,b,e,rng.randrange(1,3)),(o,0,1<<64,2),
                         (o,max(0,b-1),max(1,b),2),(o,min(e,(1<<64)-1),min(e+1,1<<64),2)])
            got=s.query(q);want=raw(s.batches,[q]);assert got==want
            threshold=rng.randrange(step+1)
            assert (got<threshold)==(want<threshold);checks+=1
    for i in list(s.batches):s.remove(i)
    assert s.audit()==(0,0)
    print("PASS: 5000 sparse updates,",checks,"queries; sampled peak nodes/members",peak_nodes,peak_members,
          "max visited",s.max_query,flush=True)
def schedule():
    rng=Random(42);p=Index(8);a=Index(8);ticket=0;checks=0;grants=0
    for step in range(3000):
        if a.batches and rng.randrange(3)==0:a.remove(rng.choice(list(a.batches)))
        elif p.batches and rng.randrange(5)==0:p.remove(rng.choice(list(p.batches)))
        else:
            batch=[]
            for _ in range(rng.randrange(1,5)):
                b=rng.randrange(256)
                batch.append((rng.randrange(1,4),b,min(256,b+rng.randrange(1,32)),rng.randrange(1,3)))
            p.add(ticket,batch);ticket+=1
        for t,batch in list(p.batches.items()):
            eligible=p.blocker(batch)>=t and a.blocker(batch)==inf
            ref=raw(p.batches,batch)>=t and raw(a.batches,batch)==inf
            assert eligible==ref;checks+=1
            if eligible:
                p.remove(t);a.add(t,batch);grants+=1
        if step%50==0:p.audit();a.audit()
    for s in (p,a):
        for i in list(s.batches):s.remove(i)
        assert not s.roots
    s=Index(5);s.add(1,[(1,0,1,2)]);s.add(9,[(1,0,20,2)])
    assert s.query((1,10,11,1))==9
    s.remove(9);assert s.query((1,10,11,1))==inf
    print("PASS: sequential scheduling",checks,"eligibility checks,",grants,"grants; independent-summary counterexample",flush=True)
if __name__=="__main__":
    finite();sparse();schedule()
