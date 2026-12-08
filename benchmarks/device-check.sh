#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Read-only diagnostics plus a cooperative smoke test; no flashing or root.
set -eu
cd "$(dirname "$0")/.."
test -f build/android/srcl-runtime-smoke
adb get-state
adb shell 'uname -a; getprop ro.build.version.sdk; getenforce'
adb push build/android/srcl-runtime-smoke /data/local/tmp/srcl-runtime-smoke
adb shell 'chmod 700 /data/local/tmp/srcl-runtime-smoke && TMPDIR=/data/local/tmp /data/local/tmp/srcl-runtime-smoke'
adb shell 'rm -f /data/local/tmp/srcl-runtime-smoke'
