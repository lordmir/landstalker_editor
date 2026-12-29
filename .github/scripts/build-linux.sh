#!/usr/bin/env bash
set -euo pipefail

# Debug compilations of the wxWidgets editor can use substantial memory.
# Bound concurrent compilers even when the runner exposes many CPUs.
jobs=$(nproc)
if (( jobs > 4 )); then
    jobs=4
fi
echo "Building $1 with $jobs parallel jobs"
df -h .
free -h

# Leave memory, swap and CPU samples in the log even if the runner shuts down.
vmstat -w -t 60 &
monitor=$!
trap 'kill "$monitor" 2>/dev/null || true' EXIT
cmake --build "$1" --parallel "$jobs"
