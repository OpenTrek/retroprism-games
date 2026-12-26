#!/bin/bash
set -eu
exec "$(dirname "$0")/launch.sh" --sabre "$@"
