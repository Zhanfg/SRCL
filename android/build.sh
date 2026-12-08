#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
set -eu
cd "$(dirname "$0")/.."
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to an installed NDK}"
cc="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android28-clang"
test -x "$cc"
mkdir -p build/android
"$cc" -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic -Icore/include -Iruntime core/src/conflict.c runtime/srcl_runtime.c tests/test_runtime.c -o build/android/srcl-runtime-smoke
"$cc" -O2 -g -std=c11 -Wall -Wextra -Werror -fPIC -shared -pthread -Iruntime/include runtime/src/broker.c -Wl,-soname,libsrcl_runtime.so -o build/android/libsrcl_runtime.so
"$cc" -O2 -g -std=c11 -Wall -Wextra -Werror -pthread -Iruntime/include runtime/src/runtimed.c -Lbuild/android -lsrcl_runtime -o build/android/runtimed
"$cc" -O2 -g -std=c11 -Wall -Wextra -Werror -pthread -Iruntime/include runtime/tests/smoke.c -Lbuild/android -lsrcl_runtime -o build/android/srcl-broker-smoke
"$cc" --version | head -1
