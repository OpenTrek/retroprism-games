#!/bin/bash
# Build games with the engine commit each one names, and run their tests.
# Usage: check.sh [GAME...]
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd)
engine=${RETROPRISM_ENGINE:-$here/../retroprism}
engine=$(cd -- "$engine" && pwd)
unset RETROPRISM_ENGINE RETROPRISM_GAMES
# Tools that a game prepared for itself, such as MojoShader, stay where they are.
export RETROPRISM_HOME="${RETROPRISM_HOME:-$engine/.local}"
if (( ! $# )); then
    for profile in "$here"/*/profile.json; do set -- "$@" "$(basename -- "$(dirname -- "$profile")")"; done
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
failed=()
check() {
    local game=$here/$1 commit out=$tmp/$1
    [[ -f "$game/profile.json" ]] || { echo "No game $1" >&2; return 1; }
    commit=$(<"$game/engine.commit") || return 1
    echo "== $1 with engine ${commit:0:7}"
    mkdir -p "$out/engine" || return 1
    git -C "$engine" archive "$commit" | tar -x -C "$out/engine" || return 1
    cmake -S "$out/engine" -B "$out/build" -DRETROPRISM_TESTS=ON -DRETROPRISM_GAME_DIRS="$game" >"$out/log" 2>&1 &&
        cmake --build "$out/build" -j"${JOBS:-4}" >>"$out/log" 2>&1 || { tail -30 "$out/log" >&2; return 1; }
    # shellcheck disable=SC2086 # Several options may be given.
    ctest --test-dir "$out/build" --output-on-failure ${CTEST_ARGS:-}
}
for name; do check "$name" || failed+=("$name"); done
if (( ${#failed[@]} )); then echo "Failed: ${failed[*]}" >&2; exit 1; fi
