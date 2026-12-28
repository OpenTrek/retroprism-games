"""Assemble the adapter from the committed import table. The release stays on the owner's PC.

  link.py <arity>              write retail.S and api.h with the release bytes left empty
  link.py --slots <EXE>        regenerate usa-slots.csv from a verified release
  link.py --imports <EXE>      list the imports of a verified release
"""
import csv
import hashlib
import pathlib
import struct
import sys

import release


def read(path):
    data = pathlib.Path(path).read_bytes()
    if hashlib.sha256(data).hexdigest() != release.EXECUTABLE:
        raise SystemExit('The USA 1.01 CD release is required')
    return data


def imports(data):
    """The import address table of the release: slot offset -> symbol."""
    def word(p):
        return struct.unpack_from('<I', data, p)[0]

    def string(p):
        return data[p:data.index(b'\0', p)].decode('ascii')

    found = {}
    for position in release.DESCRIPTORS:
        dll = string(word(position + 12)).split('.')[0]
        name_at, slot = word(position), word(position + 16)
        while word(name_at):
            key = word(name_at)
            found[slot] = (dll, dll + '_' + str(key & 65535) if key >> 31 else string(key + 2))
            name_at += 4
            slot += 4
    return dict(sorted(found.items()))


def write_slots(data, path=release.HERE / 'usa-slots.csv'):
    with open(path, 'w', newline='') as table:
        writer = csv.writer(table)
        writer.writerow(['slot', 'dll', 'symbol'])
        for slot, (dll, symbol) in imports(data).items():
            writer.writerow([f'{slot:#x}', dll, symbol])


def arity(path):
    counts = {}
    for line in pathlib.Path(path).read_text().splitlines():
        if not line:
            continue
        n, *names = line.split()
        for name in names:
            counts[name] = int(n)
    return counts


def assemble(table, counts):
    """retail.S with the release bytes reserved as zeros, plus api.h for main.c."""
    asm = open('retail.S', 'w')

    def emit(*args):
        print(*args, file=asm)

    api = [symbol for _, symbol in table]
    taken = dict(table)
    for name, flags, start, size in release.LAYOUT:
        emit(f'.section {name},"{flags}",@progbits')
        position = start
        for offset in sorted(p for p in taken if start <= p < start + size):
            if offset > position:
                emit('.skip', offset - position)
            emit('.long thunk%d' % api.index(taken[offset]))
            position = offset + 4
        if position < start + size:
            emit('.skip', start + size - position)
        if name == '.dwstate':
            zero, zero_flags, zero_size = release.ZERO_SECTION
            emit(f'.section {zero},"{zero_flags}",@nobits\n.skip {zero_size:#x}')
    emit('.text')
    for index, symbol in enumerate(api):
        words = int(symbol.split('@')[1]) // 4 if '@' in symbol else counts.get(symbol, -1)
        if words < 0:
            raise SystemExit(f'No argument count for {symbol}. Add it to arity.')
        emit(f'thunk{index}: push %esp; push ${index}; call platform; add $8,%esp; ret ${max(words, 0) * 4}')
    with open('api.h', 'w') as header:
        print('static const char *symbols[] = {', file=header)
        for symbol in api:
            print(f'"{symbol}",', file=header)
        print('};', file=header)
        print('enum {', file=header)
        for symbol in api:
            print('id_' + symbol.split('@')[0] + ',', file=header)
        print('};', file=header)
    emit('.section .note.GNU-stack,"",@progbits')
    # Number of words on the stack including the COM receiver.
    # The last two tables describe IDirectSound and IDirectSoundBuffer.
    for k, stack in enumerate(["3111454355132322222134343113", "311226463343322232232223152123322623222354221", "311333335541", "311322243112223246222333333368226866633442", "311222532323422422237", "311332", "311223", "31141823", "311322", "31142331222", "311234222238422222151"]):
        handler = "sound" if k >= 9 else "graphics"
        emit(f'.section .rodata\n.global table{k}\ntable{k}:')
        for j, n in enumerate(stack):
            emit(f'.long method{k}_{j}')
        emit('.text')
        for j, n in enumerate(stack):
            emit(f'method{k}_{j}: push %esp; push ${k*100+j}; call {handler}; add $8,%esp; ret ${int(n)*4}')
    asm.close()


def main(argv):
    if len(argv) == 3 and argv[1] == '--slots':
        write_slots(read(argv[2]))
    elif len(argv) == 3 and argv[1] == '--imports':
        print(' '.join(symbol for _, symbol in imports(read(argv[2])).values()))
    elif len(argv) == 2:
        assemble(release.slots(), arity(argv[1]))
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    main(sys.argv)
