#!/bin/bash
set -eu
# shellcheck source=runtime.sh
source "$(dirname "$0")/runtime.sh"
legacy=0
while (( $# )); do
    case "$1" in
        --legacy) legacy=1 ;;
        --dev) export DW_DEV=1 ;;
        --lang)
            case "${2:-}" in
                en|es) export RETROPRISM_LANG="$2" ;;
                *) echo "Usage: --lang en|es" >&2; exit 2 ;;
            esac
            shift ;;
        --sabre) export DW_MODS="$game/sabre-test" ;;
        --hd-all) export DW_HD_ALL=1 DW_HUD_HD=1 DW_COMBAT_DAMAGE=1 ;;
        *) break ;;
    esac
    shift
done
if [[ -n $prebuilt ]]; then
    link_prebuilt
elif [[ ! -x "$run/dominion" ]]; then
    prepare_game "${1:-${DW_BIN:-}}"
else
    for source_file in "$game"/src/{main.c,*.h,gfx.inc,arity,link.py,build.sh} "$root/src/host/audio.h"; do
        if [[ "$source_file" -nt "$run/dominion" ]]; then
            prepare_game "${1:-${DW_BIN:-}}" --update-runtime
            break
        fi
    done
fi
if (( legacy )); then legacy_fleet; fi
# Development sessions write to their own slots, seeded from the player's saves.
if [[ -n ${DW_DEV:-} && ! -d "$run/saves-dev" && -d "$run/saves" ]]; then
    cp -r "$run/saves" "$run/saves-dev"
fi
if [[ -z ${DW_NO_BAKE:-} ]] && [[ ${DW_HD_ALL:-0} == 1 || -n ${DW_LEGACY_FLEET:-} || -n ${DW_DEV:-} ]]; then
    # Rebuild stale binaries and bake missing packs without opening a window.
    "$game/viewer.sh" --bake-materials
fi
cd "$run"
ulimit -c 0
# The packaged 32-bit libraries need nothing from the system, not even a loader.
if [[ -n $prebuilt ]]; then
    exec "$prebuilt/i386/ld-linux.so.2" --library-path "$prebuilt/i386" ./dominion
fi
exec ./dominion
