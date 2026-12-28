"""Complete an adapter template with the owner's verified release.

  fill.py <template> <release EXE> <adapter>

The template ships without a byte of the game: every range it reserves is zero
until this step, and the release never leaves the owner's machine.
"""
import hashlib
import pathlib
import struct
import sys

import release


def sections(blob):
    """File offset of each section of a 32-bit ELF, by name."""
    if blob[:4] != b'\x7fELF' or blob[4] != 1:
        raise SystemExit('The adapter template is not a 32-bit ELF')
    start = struct.unpack_from('<I', blob, 0x20)[0]
    size, count, names_at = struct.unpack_from('<HHH', blob, 0x2e)
    names = struct.unpack_from('<I', blob, start + names_at * size + 0x10)[0]
    found = {}
    for index in range(count):
        header = start + index * size
        at = names + struct.unpack_from('<I', blob, header)[0]
        found[blob[at:blob.index(b'\0', at)].decode()] = struct.unpack_from('<I', blob, header + 0x10)[0]
    return found


def empty(blob):
    """Where the release goes, once it is clear the template reserved it and nothing more."""
    offsets = sections(blob)
    places = []
    for start, length in release.covered(release.slots()):
        name, base = release.section_of(start)
        at = offsets[name] + (start - base)
        if len(blob) < at + length:
            raise SystemExit(f'The adapter template is short at {start:#x}')
        if any(blob[at:at + length]):
            raise SystemExit(f'The adapter template is not empty at {start:#x}: refusing to overwrite it')
        places.append((at, start, length))
    return places


def fill(template, executable, destination):
    blob = bytearray(pathlib.Path(template).read_bytes())
    places = empty(blob)
    data = pathlib.Path(executable).read_bytes()
    if hashlib.sha256(data).hexdigest() != release.EXECUTABLE:
        raise SystemExit('The USA 1.01 CD release is required')
    for at, start, length in places:
        blob[at:at + length] = data[start:start + length]
    destination = pathlib.Path(destination)
    staged = destination.with_name(destination.name + '.partial')
    staged.write_bytes(blob)
    staged.chmod(0o700)
    staged.replace(destination)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    fill(*sys.argv[1:4])
