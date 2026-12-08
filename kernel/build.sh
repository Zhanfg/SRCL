#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
set -eu
: "${KDIR:?Point KDIR to the configured, fully built kernel output tree}"
test -r "$KDIR/Module.symvers"
root=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
make -C "$KDIR" M="$root" "$@" modules
