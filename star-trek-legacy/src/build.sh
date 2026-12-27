#!/bin/bash
set -eu
src=$(cd -- "$(dirname "$0")" && pwd)
mkdir -p "$1/build"
cd "$1/build"
python3 "$src/link.py"
gcc -O2 -DRP_AUDIO_TITLE='"Star Trek Legacy"' "$src/../../dominion-wars/src/audio-output.c" -o audio-output -lSDL2
gcc -m32 -c thunks.S -o thunks.o
gcc -m32 -std=gnu11 -g -O2 -msse2 -mfpmath=sse -fno-strict-aliasing \
    -fno-omit-frame-pointer -mstackrealign -mincoming-stack-boundary=2 -fno-pie \
    -Wall -Wextra -I. -isystem /usr/include/x86_64-linux-gnu \
    -idirafter "$src/../../dominion-wars/src" -c "$src/host.c" -o host.o
ld -m elf_i386 -o legacy -dynamic-linker /lib/ld-linux.so.2 -z noexecstack \
    host.o thunks.o -L/lib/i386-linux-gnu -l:libgcc_s.so.1 -l:libc.so.6 -l:libm.so.6
cmake -S "$src/../../.." -B graphics -DCMAKE_BUILD_TYPE=Release \
    -DRETROPRISM_DOMINION=OFF -DRETROPRISM_LEGACY=ON
cmake --build graphics --target legacy-renderer -j4
