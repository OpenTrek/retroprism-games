#!/bin/bash
# Publish every game whose version is not in the catalog yet, then the catalog.
# The workflow runs it on main. It needs podman or docker, and gh with permission
# to create releases. A game has one release per version, named <id>-<version>,
# and the release named "index" holds the catalog and its covers.
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd); cd "$here"
engine=$(cd -- "${RETROPRISM_ENGINE:-$here/../retroprism}" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work"/{packages,index,engine}
# Like the games, the catalog is made with a commit chosen here, never with
# whatever the engine has today. No program but gh gets to see the token.
git -C "$engine" archive "$(<engine.commit)" runtime | tar -x -C "$work/engine"
pack="$work/engine/runtime/package/pack.py"
token=${GH_TOKEN:-}; unset GH_TOKEN
gh() { if [[ $token ]]; then GH_TOKEN=$token command gh "$@"; else command gh "$@"; fi; }

# A failure here must stop everything: an index taken for missing would lose games.
gh release list --limit 10000 --json tagName --jq '.[].tagName' > "$work/tags"
previous=()
if grep -qxF index "$work/tags"; then
    gh release download index --pattern index.json --dir "$work"
    previous=(--previous "$work/index.json")
fi

for recipe in */package.sh; do
    name=$(dirname -- "$recipe")
    version=$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["version"])' "$name/profile.json")
    if [[ -f "$work/index.json" ]] && python3 -c 'import json, sys
sys.exit(not any((game["id"], game["version"]) == tuple(sys.argv[2:]) for game in json.load(open(sys.argv[1]))["games"]))' "$work/index.json" "$name" "$version"; then
        echo "$name $version is already published"
    elif grep -qxF "$name-$version" "$work/tags"; then
        # An earlier run stopped before the catalog. Its package is the one people may have.
        gh release download "$name-$version" --pattern "$name-$version.tar.xz" --dir "$work/packages"
    else
        ./package.sh "$work/packages" "$name"
        gh release create "$name-$version" "$work/packages/$name-$version.tar.xz" --target "$(git rev-parse HEAD)" --latest=false \
            --title "$name $version" --notes "Add it from the catalog of the RetroPrism launcher. It holds no game: each one needs an image of your own disc."
    fi
done
if ! compgen -G "$work/packages/*" >/dev/null; then echo "Nothing new to publish"; exit 0; fi

python3 "$pack" index "$work/packages" "$work/index" "${previous[@]}" --url '../{id}-{version}/{file}'
if ! grep -qxF index "$work/tags"; then
    # In one step, so a failure leaves no empty catalog behind.
    gh release create index "$work"/index/* --target "$(git rev-parse HEAD)" --latest=false \
        --title "Catalog" --notes "The list of games the RetroPrism launcher reads."
    exit 0
fi
# The covers go first, so the catalog never names one that is not there.
for file in "$work"/index/*; do
    [[ $file == */index.json ]] || gh release upload index "$file" --clobber
done
gh release upload index "$work/index/index.json" --clobber
