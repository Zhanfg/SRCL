#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Build isolated test variants without changing production or checked-in test files."""
import argparse
import os
import pathlib
import re
import shlex
import subprocess
import tempfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
CASES={
    "index":["core/src/index.c","core/src/conflict.c"],
    "dynamic_index":["core/src/dynamic_index.c","core/src/conflict.c"],
    "adaptive":["core/src/adaptive.c","core/src/dynamic_index.c","core/src/conflict.c"],
    "partitioned":["core/src/partitioned.c","core/src/conflict.c"],
    "compact":["core/src/compact.c","core/src/partitioned.c","core/src/conflict.c"],
}
SEEDS=(1,42,0xdeadbeef,0x12345678,0xffffffff,0x31415926,0xabcdef01,0x7fffffff)
def run(cc,out,name,seed=None,stress=False):
    text=(ROOT/"tests"/("test_"+name+".c")).read_text()
    if seed is not None:
        text,n=re.subn(r"(static uint32_t (?:seed|state|rng)\s*=\s*)(?:0x[0-9a-fA-F]+|[0-9]+)",lambda m:m[1]+hex(seed),text)
        assert n==1,(name,n)
    if stress:
        if name=="adaptive":
            assert "ITER=1000" in text
            text=text.replace("ITER=1000","ITER=100000")
        else:
            assert "i<1000" in text
            text=text.replace("i<1000","i<100000").replace("8000","800000")
    source=out/"variant.c"; source.write_text(text)
    exe=out/"variant"
    subprocess.run([cc,*shlex.split(os.environ.get("CFLAGS","-O2 -g -std=c11 -Wall -Wextra -Werror -pedantic")),"-pthread","-Icore/include",*CASES[name],str(source),"-o",str(exe)],cwd=ROOT,check=True)
    print("TEST",name,"seed",hex(seed) if seed is not None else "default","stress",stress,flush=True)
    subprocess.run(["timeout","120",str(exe)],cwd=ROOT,check=True)
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="gcc")
    p.add_argument("--stress",action="store_true")
    p.add_argument("--seeds",action="store_true")
    a=p.parse_args()
    if not (a.stress or a.seeds):p.error("select --seeds and/or --stress")
    with tempfile.TemporaryDirectory(prefix="srcl-extended-") as d:
        out=pathlib.Path(d)
        if a.seeds:
            for seed in SEEDS:
                for name in CASES:run(a.cc,out,name,seed)
            print("PASS: 40 seed/test combinations")
        if a.stress:
            for name in ("adaptive","partitioned","compact"):run(a.cc,out,name,stress=True)
            print("PASS: 2400000 contended complete-set grants")
if __name__=="__main__": main()
