#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Builds statblockdump in a scratch folder from the current sources and runs
# it on every creature and hazard in test/ and the project root, writing
# <scratch>/<label>/. Settings and homebrew go to scratch folders, never the
# user's. Fonts load from ./fonts, so it runs from the project root.
#
#   tools/harness/statblockdump/run.sh <scratch folder> before
#   ... change the code ...
#   tools/harness/statblockdump/run.sh <scratch folder> after
#   diff -r <scratch folder>/before <scratch folder>/after

set -euo pipefail
scratch=${1:?usage: run.sh <scratch folder> <label>}
label=${2:?usage: run.sh <scratch folder> <label>}
root=$(cd "$(dirname "$0")/../../.." && pwd)
if [ -e "$scratch/$label" ]; then
    echo "$scratch/$label already exists; pick another label" >&2
    exit 1
fi
mkdir -p "$scratch/cfg" "$scratch/data"
cmake -S "$root/tools/harness/statblockdump" -B "$scratch/build" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$scratch/build" -j"$(nproc)" > /dev/null
cd "$root"
mapfile -d '' files < <( { find test -name '*.json' -print0; find . -maxdepth 1 -name '*.json' -print0; } | sort -z)
XDG_CONFIG_HOME="$scratch/cfg" XDG_DATA_HOME="$scratch/data" QT_QPA_PLATFORM=offscreen \
    "$scratch/build/statblockdump" "$scratch/$label" "${files[@]}"
