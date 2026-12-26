# Sourced by both Dominion Wars entry points before changing directory.
game=$(cd -- "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd -- "$game/../.." && pwd)
run="$root/.local/dominion-wars-usa"
export DW_MODS="${DW_MODS:-$game/mods}"

prepare_game() {
    local name="Star Trek - Deep Space Nine - Dominion Wars (USA)"
    local image=${1:-$root/../$name/$name.bin}
    python3 "$game/prepare.py" "$image" "$run"
}
