#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
set -eu
cd "$(dirname "$0")/.."
rounds=${1:-3}
case "$rounds" in ''|*[!0-9]*) exit 2;; esac
test "$rounds" -gt 0
printf 'commit='; git rev-parse HEAD
uname -a
for cc in gcc clang; do
    "$cc" --version | head -1
    make clean
    i=0
    while [ "$i" -lt "$rounds" ]; do
        make test CC="$cc"
        i=$((i+1))
    done
    cmake -S runtime -B "build/broker-$cc" -DCMAKE_C_COMPILER="$cc"
    cmake --build "build/broker-$cc" --parallel 2
    timeout 30 "build/broker-$cc/srcl_smoke"
    make clean
    make test CC="$cc" CFLAGS="-O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer"
done
python3 verification/admission_model.py
python3 verification/composition.py
python3 research/tools/test_preflight.py
