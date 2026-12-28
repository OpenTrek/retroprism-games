#!/bin/bash
# What the launcher sees of Dominion Wars before any disc image is given.
set -eu
game=$(cd -- "$(dirname "$0")/.." && pwd)
repo=${RETROPRISM_ENGINE:-$(cd -- "$game/../../retroprism" && pwd)}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export RETROPRISM_HOME="$tmp/home" RETROPRISM_GAMES="$game"
source "$repo/tests/expect.sh"

expect 0 cli status --game dominion-wars
grep -q '"installed": false' "$tmp/out"
grep -q '"needs_dump": true' "$tmp/out"
expect 10 cli prepare --game dominion-wars
expect 4 cli play --game dominion-wars

# An image that is not the supported release must be refused before any work.
head -c 1048576 /dev/urandom > "$tmp/wrong.bin"
missing=$(python3 -c "
import json, shutil, sys
needs = json.load(open(sys.argv[1]))['requires']['commands']
print(' '.join(name for name in needs if not shutil.which(name)))" "$game/profile.json")
if [[ -z $missing ]]; then
    expect 11 cli prepare --game dominion-wars --dump "$tmp/wrong.bin"
    [[ ! -e "$RETROPRISM_HOME/dominion-wars-usa" ]]
else
    expect 12 cli prepare --game dominion-wars --dump "$tmp/wrong.bin"
    echo "skipped the disc check: this system has no $missing"
fi

# The replacement hulls come from wherever the other game is installed.
mkdir -p "$tmp/other"
sed -e 's/"dominion-wars"/"star-trek-legacy"/' -e 's/"dominion-wars-usa"/"somewhere-else"/' "$game/profile.json" >"$tmp/other/profile.json"
RETROPRISM_GAMES="$tmp/other:$game" python3 -B - "$repo" "$tmp/home/somewhere-else/retail/game" <<'PY'
import sys
sys.path.insert(0, sys.argv[1] + '/runtime')
import cli
profile, context = cli.context('dominion-wars', ['legacy-fleet'])
assert cli.implementation(profile)._legacy(context) == {'LEGACY_GAME': sys.argv[2]}
profile, context = cli.context('dominion-wars')
assert cli.implementation(profile)._legacy(context) == {}
PY
echo 'Dominion Wars CLI OK'
