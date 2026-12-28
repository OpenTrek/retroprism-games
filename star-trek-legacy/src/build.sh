#!/bin/bash
set -eu
src=$(cd -- "$(dirname "$0")" && pwd)
engine=${RETROPRISM_ENGINE:-$(cd -- "$src/../../../retroprism" && pwd)}
tools=$(cd -- "$1/.." && pwd)/tools/usr
mkdir -p "$1/build"
cd "$1/build"
python3 "$src/link.py"
gcc -O2 -DRP_AUDIO_TITLE='"Star Trek Legacy"' "$engine/src/host/audio-output.c" -o audio-output -lSDL2
gcc -m32 -c thunks.S -o thunks.o
gcc -m32 -std=gnu11 -g -O2 -msse2 -mfpmath=sse -fno-strict-aliasing \
    -fno-omit-frame-pointer -mstackrealign -mincoming-stack-boundary=2 -fno-pie \
    -Wall -Wextra -I. -isystem /usr/include/x86_64-linux-gnu \
    -idirafter "$engine/src/host" -c "$src/host.c" -o host.o
ld -m elf_i386 -o legacy -dynamic-linker /lib/ld-linux.so.2 -z noexecstack \
    host.o thunks.o -L/lib/i386-linux-gnu -l:libgcc_s.so.1 -l:libc.so.6 -l:libm.so.6
cmake -S "$engine" -B graphics -DCMAKE_BUILD_TYPE=Release \
    -DRETROPRISM_GAME_DIRS="$(dirname "$src")" -DLEGACY_TOOLS="$tools"
cmake --build graphics --target legacy-renderer -j4
