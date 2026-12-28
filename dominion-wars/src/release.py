"""The USA 1.01 release layout: what the adapter takes from the owner's disc."""
import csv
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
EXECUTABLE = "62eb159f40ce580308130dd223abf12a1ef9a00c2bd93b76abeff1fc1044cb25"
# Sections copied from the release executable, keyed by its own file offsets.
LAYOUT = (('.dwtext', 'ax', 0x1000, 0xb6000),
          ('.dwconst', 'a', 0xb7000, 0x3000),
          ('.dwstate', 'aw', 0xba000, 0x2c000),
          ('.dwres', 'a', 0xe6000, 0x1000))
ZERO_SECTION = ('.dwzero', 'aw', 0x5cb000)
DESCRIPTORS = range(0xb8e50, 0xb8f2c, 20)


def slots(path=HERE / 'usa-slots.csv'):
    """The import table of the release: (offset, symbol) in address order."""
    with open(path, newline='') as table:
        found = [(int(row['slot'], 16), row['symbol']) for row in csv.DictReader(table)]
    if found != sorted(found) or len({p for p, _ in found}) != len(found):
        raise ValueError(f'{path} must list each import slot once, in address order')
    return found


def covered(table):
    """Byte ranges of the release that the adapter keeps, around the import slots."""
    taken = {offset for offset, _ in table}
    ranges = []
    for _, _, start, size in LAYOUT:
        position = start
        for offset in sorted(p for p in taken if start <= p < start + size):
            if offset > position:
                ranges.append((position, offset - position))
            position = offset + 4
        if position < start + size:
            ranges.append((position, start + size - position))
    return ranges


def section_of(offset):
    for name, _, start, size in LAYOUT:
        if start <= offset < start + size:
            return name, start
    raise ValueError(f'Offset {offset:#x} belongs to no adapter section')
