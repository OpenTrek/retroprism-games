#!/bin/bash
# Build the packages players download, each with the engine commit its game names.
# Usage: package.sh OUTPUT [GAME...]     without a name, every game with a package.sh
set -eu
here=$(cd -- "$(dirname -- "$0")" && pwd)
engine=$(cd -- "${RETROPRISM_ENGINE:-$here/../retroprism}" && pwd)
out=${1:?Usage: package.sh OUTPUT [GAME...]}; shift
mkdir -p "$out"; out=$(cd -- "$out" && pwd)
if (( ! $# )); then
    for recipe in "$here"/*/package.sh; do set -- "$@" "$(basename -- "$(dirname -- "$recipe")")"; done
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for name; do
    commit=$(<"$here/$name/engine.commit")
    echo "== $name with engine ${commit:0:7}"
    mkdir "$tmp/$name"
    git -C "$engine" archive "$commit" | tar -x -C "$tmp/$name"
    COMMIT=$commit bash "$tmp/$name/runtime/package/module.sh" "$here/$name" "$out"
done
