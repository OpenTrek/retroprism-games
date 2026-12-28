#!/bin/bash
# Build the Dominion Wars adapter template without a disc image and check that
# it carries no release content, and that filling refuses the wrong input.
set -eu
src=$(cd -- "$(dirname "$0")/../src" && pwd)
engine=${RETROPRISM_ENGINE:-$(cd -- "$src/../../../retroprism" && pwd)}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"

python3 "$src/link.py" "$src/arity"
gcc -m32 -c retail.S -o retail.o
gcc -m32 -std=gnu11 -O1 -msse2 -mfpmath=sse -fno-strict-aliasing -fno-omit-frame-pointer \
    -mstackrealign -mincoming-stack-boundary=2 -fno-pie -w -I. -I"$src" -I"$engine/src/host" \
    -isystem /usr/include/x86_64-linux-gnu -c "$src/main.c" -o main.o
ld -m elf_i386 -o template -dynamic-linker /lib/ld-linux.so.2 -z noexecstack \
 --section-start=.dwtext=0x401000 --section-start=.dwconst=0x4b7000 --section-start=.dwstate=0x4ba000 \
 --section-start=.dwzero=0x4e6000 --section-start=.dwres=0xab1000 \
 main.o retail.o -L/lib/i386-linux-gnu -l:libgcc_s.so.1 -l:libc.so.6 -l:libm.so.6 -l:libX11.so.6

PYTHONPATH="$src" python3 - "$src" <<'PY'
import pathlib, sys
sys.path.insert(0, sys.argv[1])
import release
from fill import empty, sections

blob = bytearray(pathlib.Path('template').read_bytes())
reserved = sum(length for _, _, length in empty(blob))
assert reserved > 900000, f'Template reserves only {reserved} bytes'
# Every import slot must already point at its thunk: no release address survives.
offsets = sections(blob)
for slot, _ in release.slots():
    name, base = release.section_of(slot)
    at = offsets[name] + (slot - base)
    assert any(blob[at:at + 4]), f'Import slot {slot:#x} was left empty'
print('template reserves', reserved, 'bytes for', len(release.slots()), 'imports')

# A template that already holds content must never be overwritten.
start, _ = release.covered(release.slots())[0]
name, base = release.section_of(start)
at = offsets[name] + (start - base)
blob[at:at + 16] = b'already occupied'
try:
    empty(blob)
except SystemExit as error:
    assert 'not empty' in str(error), error
else:
    raise SystemExit('Filling accepted an occupied template')
print('occupied templates refused')
PY

# An unsupported release must be refused and must leave no adapter behind.
head -c 1048576 /dev/urandom > wrong.exe
if python3 "$src/fill.py" template wrong.exe adapter 2>/dev/null; then
    echo 'Filling accepted an unsupported release.' >&2; exit 1
fi
[[ ! -e adapter ]]
echo 'Adapter template OK'
