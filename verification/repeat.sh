#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
rounds="${1:-3}"
out="${2:-build/repeat}"
case "$rounds" in ''|*[!0-9]*) exit 2;; esac
(( rounds >= 1 && rounds <= 30 ))
mkdir -p "$out"
out="$(cd "$out" && pwd)"
# Keep evidence outside build/ because make clean removes that tree.
if [[ "$out" == "$PWD/build" || "$out" == "$PWD/build/"* ]]; then
  out="$PWD/repeat-results"
  mkdir -p "$out"
fi
test -z "$(git status --porcelain --untracked-files=no)" || { echo "tracked tree dirty" >&2; exit 2; }
git rev-parse HEAD > "$out/commit.txt"
uname -a > "$out/host.txt"
lscpu >> "$out/host.txt" 2>/dev/null || true
for cc in gcc clang; do
  command -v "$cc" >/dev/null
  "$cc" --version > "$out/$cc-version.txt"
  for r in $(seq 1 "$rounds"); do
    make clean >/dev/null
    make test CC="$cc" 2>&1 | tee "$out/$cc-$r.log"
    make clean >/dev/null
    make test CC="$cc" CFLAGS="-O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer" 2>&1 | tee "$out/$cc-$r-san.log"
  done
done
python3 verification/admission_model.py | tee "$out/admission-model.log"
python3 verification/composition.py | tee "$out/composition-model.log"
python3 verification/broker_model.py | tee "$out/broker-model.log"
python3 research/tools/test_preflight.py | tee "$out/preflight-fixture.log"
make clean
make build/index_bench build/dynamic_bench build/partition_bench CC=gcc
for r in $(seq 1 "$rounds"); do
  timeout 120 ./build/index_bench > "$out/index-$r.csv"
  timeout 120 ./build/dynamic_bench > "$out/dynamic-$r.csv"
  timeout 120 ./build/partition_bench > "$out/partition-$r.csv"
  python3 benchmarks/tune_policy.py "$out/partition-$r.csv" > "$out/policy-$r.txt"
done
(cd "$out" && sha256sum ./*.txt ./*.csv ./*.log > SHA256SUMS)
printf 'Repeat evidence: %s\n' "$out"
