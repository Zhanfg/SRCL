#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Finite exact endpoint compression; NOT an implementation of MRLock."""
from itertools import combinations, product
from random import Random

# Sparse, nonuniform coordinates. Each bit is an elementary interval of one object.
ENDPOINTS = (0, 1, 9, 1024, 1 << 40, (1 << 64) - 1)
OBJECTS = (1, 2)
WIDTH = len(ENDPOINTS) - 1
RANGES = [(o,b,e,m) for o in OBJECTS
          for b,e in combinations(ENDPOINTS,2) for m in ('R','W')]
def conflict(a,b):
    return a[0] == b[0] and a[1] < b[2] and b[1] < a[2] and ('W' in (a[3],b[3]))
def encode(batch):
    read=write=0
    for o,b,e,m in batch:
        lo,hi=ENDPOINTS.index(b),ENDPOINTS.index(e)
        mask=((1 << (hi-lo))-1) << ((o-1)*WIDTH+lo)
        if m=='R': read |= mask
        else: write |= mask
    return read,write
def mask_conflict(a,b):
    ar,aw=a;br,bw=b
    return bool((aw & (br|bw)) | (bw & ar))
def reference(a,b):
    return any(conflict(x,y) for x in a for y in b)
def main():
    for a,b in product(RANGES, repeat=2):
        assert reference([a],[b]) == mask_conflict(encode([a]),encode([b]))
    rng=Random(20261209)
    for _ in range(10000):
        a=rng.choices(RANGES,k=rng.randrange(1,9))
        b=rng.choices(RANGES,k=rng.randrange(1,9))
        assert reference(a,b)==mask_conflict(encode(a),encode(b))
    # A new endpoint splits an old elementary interval. An old one-bit
    # interpretation must not be reused without a mapping/update protocol.
    assert conflict((1,0,9,'W'),(1,1,9,'R'))
    print(f"PASS: {len(RANGES)**2} single-range pairs, 10000 batch pairs")
    print("Scope: fixed known endpoints; no online remapping or MRLock implementation")
if __name__=='__main__':main()
