#!/bin/bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
export DW_MODS="$root/prueba-sabre"
exec "$root/lanzar.sh" "$@"
