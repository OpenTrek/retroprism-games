#!/bin/bash
set -eu
# shellcheck source=runtime.sh
source "$(dirname "$0")/runtime.sh"
if [[ ${1:-} == --sabre ]]; then
    shift
    export DW_MODS="$game/sabre-test"
fi
if [[ ! -x "$run/dominion" ]]; then
    prepare_game "${1:-${DW_BIN:-}}"
fi
cd "$run"
ulimit -c 0
exec ./dominion
