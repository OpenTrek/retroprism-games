# Sourced by both Dominion Wars entry points before changing directory.
game=$(cd -- "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=${RETROPRISM_ENGINE:-$(cd -- "$game/../../retroprism" && pwd)}
run="${RETROPRISM_HOME:-$root/.local}/dominion-wars-usa"
export DW_MODS="${DW_MODS:-$game/mods}"
# A packaged runtime carries its binaries and never compiles anything.
prebuilt="$root/prebuilt"
if [[ -d "$prebuilt" ]]; then export RP_FFMPEG="$prebuilt/bin/ffmpeg"; else prebuilt=; fi

# The package may be mounted somewhere else every time, so link on each start.
link_prebuilt() {
    local file
    for file in renderer model-viewer audio-output; do ln -sfn "$prebuilt/bin/$file" "$run/$file"; done
}

prepare_game() {
    local name="Star Trek - Deep Space Nine - Dominion Wars (USA)"
    local image=${1:-$root/../$name/$name.bin}
    if [[ ${2:-} == --update-runtime && ! -f "$image" ]]; then
        echo "Using the existing adapter. Set DW_BIN to the USA 1.01 BIN to update it." >&2
        return 0
    fi
    python3 "$game/prepare.py" "$image" "$run" "${@:2}"
}

legacy_fleet() {
    local importer="$game/mods/legacy/import_fleet.py"
    local source="${LEGACY_GAME:-${RETROPRISM_HOME:-$root/.local}/star-trek-legacy-usa/retail/game}"
    export DW_LEGACY_FLEET="$run/legacy-fleet"
    local manifest="$DW_LEGACY_FLEET/manifest.json"
    local group rebuild=${DW_LEGACY_REBUILD:-0}
    for group in 31 32 34 36 38 39 40 41 43 44 45 48 49 50 52 53 55 62 64; do
        [[ -s "$DW_LEGACY_FLEET/$group.rpl" && -s "$DW_LEGACY_FLEET/interiors/$group.rpl" ]] || rebuild=1
    done
    if [[ ! -s "$manifest" || "$importer" -nt "$manifest" ||
          "$game/mods/legacy/achilles/Achilles.npz" -nt "$manifest" ||
          "$game/mods/legacy/galor/Galor.npz" -nt "$manifest" ||
          "$game/mods/legacy/hideki/Hideki.npz" -nt "$manifest" ||
          "$game/mods/legacy/warship/Warship.npz" -nt "$manifest" ||
          "$game/mods/legacy/fighter/Fighter.npz" -nt "$manifest" ||
          "$game/mods/legacy/strike/Strike.npz" -nt "$manifest" ||
          "$game/mods/legacy/cargo/Freighter.npz" -nt "$manifest" ||
          "$game/mods/legacy/steamrunner/Steamrunner.npz" -nt "$manifest" ||
          "$game/mods/legacy/sabre/Sabre.npz" -nt "$manifest" || $rebuild == 1 ]]; then
        if [[ ! -f "$source/m3d/f_defiant.m3d" ]]; then
            echo "Legacy retail files missing. Prepare them with ./launch.sh --game star-trek-legacy first." >&2
            return 1
        fi
        python3 "$importer" "$source" "$DW_LEGACY_FLEET"
    fi
}
