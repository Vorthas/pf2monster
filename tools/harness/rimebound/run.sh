#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Builds the template harness in a scratch folder and runs it on the
# Rimebound example and its edge-case variant against test/, writing
# <out>/rimebound.txt and <out>/rimebound-edge.txt. Settings and homebrew
# go to scratch folders, never the user's.
#
#   tools/harness/rimebound/run.sh <scratch folder>     (from the project root)
#
# Compare with the baselines: diff <out>/rimebound.txt tools/baselines/rimebound.txt

set -euo pipefail
scratch=${1:?usage: run.sh <scratch folder>}
root=$(cd "$(dirname "$0")/../../.." && pwd)
mkdir -p "$scratch/cfg" "$scratch/data"
cmake -S "$root/tools/harness/rimebound" -B "$scratch/build" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$scratch/build" -j"$(nproc)" > /dev/null
cd "$root"
for t in docs/examples/homebrew/adjustments/rimebound.json test/templates/rimebound-edge.json; do
    XDG_CONFIG_HOME="$scratch/cfg" XDG_DATA_HOME="$scratch/data" QT_QPA_PLATFORM=offscreen \
        "$scratch/build/harness" "$t" test "$scratch/$(basename "$t" .json).txt"
done
echo "wrote $scratch/rimebound.txt and $scratch/rimebound-edge.txt"
