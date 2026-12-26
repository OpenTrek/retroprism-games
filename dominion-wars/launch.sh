#!/bin/bash
set -eu
# shellcheck source=runtime.sh
source "$(dirname "$0")/runtime.sh"
while (( $# )); do
    case "$1" in
        --sabre) export DW_MODS="$game/sabre-test" ;;
        --hd-all) export DW_HD_ALL=1 DW_HUD_HD=1 DW_COMBAT_DAMAGE=1 ;;
        *) break ;;
    esac
    shift
done
if [[ ! -x "$run/dominion" ]]; then
    prepare_game "${1:-${DW_BIN:-}}"
fi
if [[ ${DW_HD_ALL:-0} == 1 ]]; then
    # Rebuild stale binaries and bake missing packs without opening a window.
    "$game/viewer.sh" --bake-materials
fi
cd "$run"
ulimit -c 0
exec ./dominion
