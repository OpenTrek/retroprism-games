#!/bin/bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
export DW_MODS="$root/sabre-test"
exec "$root/launch.sh" "$@"
