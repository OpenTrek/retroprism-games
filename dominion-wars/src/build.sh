#!/bin/bash
set -eu
src=$(cd "$(dirname "$0")" && pwd)
engine=${RETROPRISM_ENGINE:-$(cd "$src/../../../retroprism" && pwd)}
cd "$1"
mkdir -p build
cd build
python3 "$src/link.py" "$src/arity"
gcc -m32 -c retail.S -o retail.o
gcc -m32 -std=gnu11 -O3 -msse2 -mfpmath=sse -fno-strict-aliasing -fno-omit-frame-pointer -mstackrealign -mincoming-stack-boundary=2 -fno-pie -Wall -I. -I"$src" -I"$engine/src/host" -isystem /usr/include/x86_64-linux-gnu -c "$src/main.c" -o main.o
ld -m elf_i386 -o dominion.template -dynamic-linker /lib/ld-linux.so.2 -z noexecstack \
 --section-start=.dwtext=0x401000 --section-start=.dwconst=0x4b7000 --section-start=.dwstate=0x4ba000 --section-start=.dwzero=0x4e6000 --section-start=.dwres=0xab1000 \
 main.o retail.o -L/lib/i386-linux-gnu -l:libgcc_s.so.1 -l:libc.so.6 -l:libm.so.6 -l:libX11.so.6
if [[ ${2:-} == --template-only ]]; then exit 0; fi
# The template holds no release bytes until this step.
python3 "$src/fill.py" dominion.template ../cab/App_Executables/ds9dw.exe ../play/dominion
if [[ ${2:-} == --runtime-only ]]; then exit 0; fi
gcc -std=gnu11 -O2 -Wall -DRP_AUDIO_TITLE='"Dominion Wars"' "$engine/src/host/audio-output.c" -o ../play/audio-output -lSDL2
cmake -S "$engine" -B graphics -DCMAKE_BUILD_TYPE=Release -DRETROPRISM_GAME_DIRS="$(dirname "$src")"
cmake --build graphics --target renderer model-viewer -j4
install -m755 graphics/renderer ../play/renderer
install -m755 graphics/model-viewer ../play/model-viewer
