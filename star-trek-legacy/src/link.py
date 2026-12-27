"""Prepare verified PE32 images and a private import map for the i386 host."""
import csv
import os
import hashlib
from pathlib import Path
import re
import struct

# Hash before parsing or mapping executable content. Keep private bytes out of Git.
HASHES = {
    'msvcr71.dll': '8094af5ee310714caebccaeee7769ffb08048503ba478b879edfef5f1a24fefe',
    'msvcp71.dll': 'df96156f6a548fd6fe5672918de5ae4509d3c810a57bffd2a91de45a3ed5b23b',
    'networkmanager.dll': 'eee4b2eac4729d48dbff11876d817e4c5852e564a5c5c5d51d5ba01ac967fb70',
    'd3dx9_27.dll': 'a70d571cd675c97c9eeb4a234dba1d667ffb54ec3bb14defb36b3e2f605ae257',
    'legacy.exe': 'f3186747d1cf5fb4cbdaed917cb92fd06e8eb23c52146c39f03d81afa659c128',
}


def mission_images():
    manifest = Path(__file__).with_name('missions.sha256')
    for index, line in enumerate(manifest.read_text().splitlines()):
        sha, name = line.split()
        yield Image(name, sha, 0x30000000 + index * 0x100000)


class Image:
    def __init__(self, name, sha=None, base=None):
        disk = (Path('../game') / ('missions' if sha else '.') / name).read_bytes()
        if hashlib.sha256(disk).hexdigest() != (sha or HASHES[name]):
            raise ValueError(f'Unsupported {name} version')
        self.data = disk
        self.name = name
        pe = self.u32(60)
        opt = pe + 24
        self.directory = opt + 96
        preferred = self.u32(opt + 28)
        self.base = base or (0x20000000 if name == 'd3dx9_27.dll' else preferred)
        self.entry = self.base + self.u32(opt + 16)
        self.data = bytearray(self.u32(opt + 56))
        self.data[:4096] = disk[:4096]
        self.sections = []
        for i in range(self.u16(pe + 6)):
            p = opt + self.u16(pe + 20) + 40 * i
            size, rva, raw, offset = struct.unpack_from('<IIII', disk, p + 8)
            self.data[rva:rva + raw] = disk[offset:offset + raw]
            self.sections.append((rva, max(size, raw), self.u32(p+36)))
        if preferred != self.base:
            self.relocate(self.base - preferred)

    def u32(self, offset):
        return struct.unpack_from('<I', self.data, offset)[0]

    def u16(self, offset):
        return struct.unpack_from('<H', self.data, offset)[0]

    def string(self, offset):
        return self.data[offset:self.data.index(0, offset)].decode('ascii')

    def relocate(self, delta):
        p = self.u32(self.directory+40)
        end = p + self.u32(self.directory+44)
        while p < end:
            page, length = self.u32(p), self.u32(p+4)
            if length < 8 or p + length > end:
                raise ValueError('Invalid relocation block')
            for off in range(p+8, p+length, 2):
                item = self.u16(off)
                if not item:
                    continue
                if item >> 12 != 3:
                    raise ValueError('Unsupported relocation')
                target = page + (item & 4095)
                struct.pack_into('<I', self.data, target, (self.u32(target)+delta) & 0xffffffff)
            p += length

    def imports(self):
        p = self.u32(self.directory+8)
        while self.u32(p+12):
            dll = self.string(self.u32(p+12)).lower()
            slot = self.u32(p+16)
            ptr = self.u32(p) or slot
            while self.u32(ptr):
                item = self.u32(ptr)
                name = f'ordinal_{item & 65535}' if item >> 31 else self.string(item+2)
                yield self.base+slot, dll, name
                ptr += 4
                slot += 4
            p += 20

    def exports(self):
        p = self.u32(self.directory)
        if not p:
            return
        for i in range(self.u32(p+24)):
            name = self.string(self.u32(self.u32(p+32) + 4*i))
            idx = self.u16(self.u32(p+36) + 2*i)
            yield (self.name, name), self.base + self.u32(self.u32(p+28) + 4*idx)


def host_name(dll, name):
    if name.startswith('ordinal_'):
        return dll.split('.')[0] + '_' + name
    return name.split('@')[0]


def main():
    # Avoid a stat per file during every Win32 wildcard enumeration.
    entries = {}
    with open('../inventory.csv') as inventory:
        for row in csv.DictReader(inventory):
            if row['status'] not in ('installed', 'recovered'):
                continue
            path = Path(row['path'])
            # An explicitly silent session must not enqueue DirectSound streams.
            if path.suffix in ('.wav', '.ogg') and os.environ.get('STL_SILENT'):
                continue
            entries[path] = int(row['bytes'])
            for parent in path.parents:
                if parent != Path('.'):
                    entries[parent] = -1
    with open('catalog', 'w') as catalog:
        for path, length in sorted(entries.items()):
            print(length, path, file=catalog)
    images = [Image(name) for name in HASHES]
    images.extend(mission_images())
    exports = dict(pair for image in images for pair in image.exports())
    source = Path(__file__).parent
    arity = {}
    for file in [source / 'host.c', *sorted(source.glob('*.inc'))]:
        for name, count in re.findall(r'API\((\w+), *(\d+)\)', file.read_text()):
            arity[name] = int(count)
    names = {}
    slots = []
    with open('../imports.csv', 'w') as report:
        writer = csv.writer(report)
        writer.writerow(['module', 'dll', 'symbol', 'binding'])
        for image in images:
            Path(image.name+'.map').write_bytes(image.data)
            for addr, dll, name in image.imports():
                target = exports.get(('msvcr71.dll' if dll == 'msvcrt.dll' else dll, name))
                if target:
                    slots.append((addr, hex(target)))
                    status = 'PE export'
                else:
                    key = (dll, name)
                    index = names.setdefault(key, len(names))
                    slots.append((addr, f'(U)thunk{index}'))
                    status = 'host' if host_name(dll, name) in arity else 'trap'
                writer.writerow([image.name, dll, name, status])
    with open('bindings.h', 'w') as header, open('thunks.S', 'w') as asm:
        def emit(line):
            print(line, file=header)
        emit('enum { ' + ', '.join('id_'+name for name in arity) + ', id_missing };')
        emit(f'enum {{ exeIndex = {len(HASHES)-1} }};')
        emit('static const struct Module modules[] = {')
        for img in images:
            emit(f'{{"{img.name}",{img.base},{len(img.data)},{img.entry}}},')
        emit('};\nstatic const struct MissionExport missionExports[] = {')
        for image in images[len(HASHES):]:
            for (_, symbol), address in image.exports():
                if symbol in ('ScriptInit', 'ScriptExtendInterface'):
                    emit(f'{{{image.base}, "{symbol}", {address}}},')
        emit('};\nstatic const struct Section sections[] = {')
        for img in images:
            for rva, size, flags in img.sections:
                emit(f'{{{img.base+rva},{size},{flags}u}},')
        emit('};')
        for idx in names.values():
            emit(f'extern void thunk{idx}(void);')
        emit('static const struct Binding bindings[] = {')
        for addr, dest in slots:
            emit(f'{{{addr},{dest}}},')
        emit('};\nstatic const struct Symbol symbols[] = {')
        for (dll, name), idx in names.items():
            code = host_name(dll, name)
            if code not in arity:
                code = 'missing'
            emit(f'{{"{dll}","{name}",id_{code},(U)thunk{idx}}},')
            print(f'.globl thunk{idx}\nthunk{idx}: push %esp; push ${idx}; call platform; '
                  f'add $8,%esp; ret ${4*arity.get(code, 0)}', file=asm)
        emit('};')
        for i in range(130):
            emit(f'extern void method{i}(void);')
        emit('static void *const methods[] = {')
        for i in range(130):
            print(f'.globl method{i}\nmethod{i}: push ${i}; jmp method', file=asm)
        print(""".globl method
method:
    push %esp
    call dispatch
    add $4,%esp
    pop %ecx
    pop %ecx
    lea (%esp,%edx,4),%esp
    jmp *%ecx""", file=asm)
        for i in range(130):
            emit(f'method{i},')
        # IDirectSound and IDirectSoundBuffer share the RetroPrism PCM mixer.
        for table, counts in [(9, '31142331222'), (10, '311234222238422222151')]:
            print(f'.section .rodata\n.globl table{table}\ntable{table}:', file=asm)
            for i in range(len(counts)):
                print(f'.long ds{table}_{i}', file=asm)
            print('.text', file=asm)
            for i, words in enumerate(counts):
                print(f'ds{table}_{i}: push %esp; push ${table*100+i}; call legacySound; '
                      f'add $8,%esp; ret ${4*int(words)}', file=asm)
        print('.section .note.GNU-stack,"",@progbits', file=asm)
        emit('};')


if __name__ == '__main__':
    main()
