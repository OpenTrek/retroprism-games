#!/bin/bash
# Shared entry point for the repository shortcuts. Keep the caller's working directory.
set -eu
# A module can live anywhere, so its scripts are told where the engine is.
RETROPRISM_ENGINE=$(cd -- "$(dirname "$0")/.." && pwd)
export RETROPRISM_ENGINE
tool=${1:-}
case "$tool" in
    launch|viewer) shift ;;
    *) echo "Expected launch or viewer." >&2; exit 2 ;;
esac

profiles=()
defaults=()
declare -A folders=()
found=$(python3 -B "$RETROPRISM_ENGINE/runtime/registry.py")
while IFS=$'\t' read -r id experimental dir; do
    [[ -n "$id" && -f "$dir/launch.sh" && -x "$dir/launch.sh" ]] || continue
    profiles+=("$id")
    folders[$id]=$dir
    # Preview profiles remain opt-in when a stable profile is installed.
    if [[ $experimental == 0 ]]; then defaults+=("$id"); fi
done <<<"$found"

list_profiles() {
    for id in "${profiles[@]}"; do
        printf '%s\n' "$id"
    done
}

case ${1:-} in
    --list) list_profiles; exit 0 ;;
    --help|-h)
        echo "Usage: ./$tool.sh [--game ID] [--] [arguments...]"
        echo "       ./$tool.sh --list"
        exit 0 ;;
    --game)
        if [[ -z ${2:-} ]]; then
            echo "Missing game ID after --game." >&2
            exit 2
        fi
        game=$2
        shift 2 ;;
    *)
        if (( ! ${#defaults[@]} )); then defaults=("${profiles[@]}"); fi
        case ${#defaults[@]} in
            0) echo "No game profiles found." >&2; exit 1 ;;
            1) game=${defaults[0]} ;;
            *)
                echo "Select a game with --game ID. Available games:" >&2
                list_profiles >&2
                exit 2 ;;
        esac ;;
esac
if [[ ${1:-} == -- ]]; then shift; fi

# Only execute entries discovered above, even if the caller supplies a path.
entry=
for id in "${profiles[@]}"; do
    if [[ "$id" == "$game" ]]; then
        entry="${folders[$id]}/$tool.sh"
        break
    fi
done
if [[ -z "$entry" ]]; then
    echo "Unknown game '$game'. Available games:" >&2
    list_profiles >&2
    exit 2
fi
if [[ ! -f "$entry" || ! -x "$entry" ]]; then
    echo "Game '$game' does not provide $tool.sh." >&2
    exit 1
fi
exec "$entry" "$@"
