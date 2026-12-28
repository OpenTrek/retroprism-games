#!/bin/bash
set -eu
# shellcheck source=runtime.sh
source "$(dirname "$0")/runtime.sh"
if [[ ! -f "$run/rs/bolts/ds9blt.blt" ]]; then
    prepare_game "${DW_BIN:-}"
fi

if [[ ${1:-} == --legacy ]]; then legacy_fleet; shift; fi

# The first installation builds both executables. Rebuild older installations
# when the profile or the shared graphics library changes.
needs_build() {
    [[ -x "$run/model-viewer" && -x "$run/renderer" ]] || return 0
    local file
    for file in "$root/CMakeLists.txt" "$root/games/profiles.cmake" \
                "$game/src/CMakeLists.txt" "$game"/src/*.{cpp,hpp,h,inc} "$game"/mods/legacy/*.{hpp,glsl,in} \
                "$root"/src/visual/*.{cpp,hpp}; do
        [[ "$file" -nt "$run/model-viewer" || "$file" -nt "$run/renderer" ]] && return 0
    done
    return 1
}

if [[ -n $prebuilt ]]; then
    link_prebuilt
elif needs_build; then
    build="$root/build-viewer/dominion-wars"
    cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DRETROPRISM_DOMINION=ON
    cmake --build "$build" --target model-viewer renderer -j4
    install -m755 "$build/model-viewer" "$run/model-viewer"
    install -m755 "$build/renderer" "$run/renderer"
fi
cd "$run"
exec ./model-viewer "$@"
