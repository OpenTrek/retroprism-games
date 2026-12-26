#!/bin/bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
cd "$root"
name="Star Trek - Deep Space Nine - Dominion Wars (USA)"
bin="$root/../../../$name/$name.bin"
run="$root/../../.local/dominion-wars-usa"
export DW_MODS="${DW_MODS:-$root/mods}"
if [[ ! -x "$run/dominion" ]]; then
    python3 preparar.py "${1:-$bin}" "$run"
fi
cd "$run"
ulimit -c 0
exec ./dominion
