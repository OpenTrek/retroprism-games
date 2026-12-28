"""Local, edition-specific disc reader. Never launch the Windows installer."""
import argparse
from contextlib import contextmanager
import csv
import fcntl
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = Path(os.environ.get('RETROPRISM_ENGINE') or HERE.parents[1] / 'retroprism')
HOME = Path(os.environ.get('RETROPRISM_HOME', ROOT / '.local')) / 'star-trek-legacy-usa'
DISC = ROOT.parent / 'Star Trek Legacy'
SIZE = 2380627968
MIN_SIZE = 2380619776
ALT_SIZE = 2381676544
RETAIL = "70d6c4d4665b7651530e4e567c5f25dc6b98ceb10dfff9ee2db85bf7a8b97d02"
PARTIAL = 'cb6155e97dd00decbd73f1bf75782b769cbaec484be1aca44147f402f79c66ca'
GAME = 'f3186747d1cf5fb4cbdaed917cb92fd06e8eb23c52146c39f03d81afa659c128'
# Only assign identified names in the absence of MSI File/Component/Directory.
NAMES = {2:'binkw32.dll', 3:'config.cfg', 4:'controllerconfig.xml',
         5:'d3dx9_27.dll', 6:'db.pak', 7:'dynamic_localized_strings_en.xml',
         12:'intromovies.xml', 14:'legacy.bmp', 15:'legacy.exe',
         17:'msvcp71.dll', 18:'msvcr71.dll', 19:'networkmanager.dll',
         23:'xinput9_1_0.dll'}


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def default_image():
    candidates = [p for p in DISC.glob('*') if p.suffix.lower() in ('.iso', '.zip')]
    return max(candidates, key=lambda p: (p.stat().st_size == ALT_SIZE, p.suffix.lower() == ".zip", p.name),
               default=DISC / 'Star Trek - Legacy (USA).iso')


@contextmanager
def media(image):
    if image.suffix.lower() == '.zip':
        with zipfile.ZipFile(image) as archive:
            iso = [i for i in archive.infolist() if i.filename.lower().endswith('.iso')]
            if len(iso) != 1 or iso[0].file_size not in (SIZE, ALT_SIZE, MIN_SIZE):
                raise ValueError('Expected one USA retail ISO in ZIP')
            with archive.open(iso[0]) as stream:
                yield stream, iso[0].file_size
    else:
        with image.open('rb') as stream:
            yield stream, image.stat().st_size


def inspect(image):
    with media(image) as (f, size):
        f.seek(16 * 2048)
        pvd = f.read(2048)
        if (pvd[:7] != b'\x01CD001\x01' or pvd[40:72].strip() not in (b'Star Trek Legacy', b'STAR TRE')
                or int.from_bytes(pvd[80:84], 'little') * 2048 not in (SIZE, ALT_SIZE)):
            raise ValueError('Expected Star Trek Legacy USA 1.0 ISO 9660')
        declared = int.from_bytes(pvd[80:84], 'little') * 2048
        f.seek(int.from_bytes(pvd[158:162], 'little') * 2048)
        directory = f.read(2048)
        files = {}
        pos = 0
        while pos < len(directory) and directory[pos]:
            row = directory[pos:pos + directory[pos]]
            pos += len(row)
            if len(row) < 34:
                raise ValueError('Invalid ISO directory record')
            if row[25] & 2:
                continue
            name = row[33:33 + row[32]].decode('ascii').split(';')[0].lower()
            start = int.from_bytes(row[2:6], 'little') * 2048
            length = int.from_bytes(row[10:14], 'little')
            if name == 'startr~1.msi':
                name = 'star trek legacy.msi'
            files[name] = (start, length)
            print(f'{name:25} {min(length, max(size-start, 0)):10}/{length}')
    if any(k not in files for k in ('data1.cab', 'data11.cab', 'star trek legacy.msi')):
        raise ValueError('Unexpected disc layout')
    print(f'ISO {size}/{declared} bytes · {"complete length" if size >= MIN_SIZE else "INCOMPLETE"}',
          flush=True)
    return files, size


def recover(stream, start, length, dest, first):
    """Recover complete MSZIP members only. Never concatenate a torn block."""
    stream.seek(start)
    head = stream.read(min(1048576, length))
    if head[:4] != b'MSCF' or struct.unpack_from('<I', head, 8)[0] != length:
        raise ValueError('Unexpected CAB')
    pos = struct.unpack_from('<I', head, 16)[0]
    nf, count = struct.unpack_from('<HH', head, 26)
    folders = list(struct.iter_unpack('<IHH', head[pos - nf*8:pos]))
    items = {}
    rows = []
    for i in range(count):
        size, offset, folder = struct.unpack_from('<IIH', head, pos)
        end = head.index(0, pos+16)
        key = head[pos+16:end].decode('ascii')
        pos = end+1
        name = NAMES.get(i) if first else None
        row = [key, size, name or 'unidentified/' + key, 'missing']
        rows.append(row)
        if folder >= nf:
            row[-1] = 'spans cabinets'
            continue
        items.setdefault(folder, []).append((offset, size, row))
    for k, (loc, blocks, method) in enumerate(folders):
        if k not in items:
            continue
        if method != 1:
            raise ValueError('Expected MSZIP')
        stream.seek(start + loc)
        buf = bytearray()
        for _ in range(blocks):
            header = stream.read(8)
            if len(header) != 8:
                break
            _, packed, unpacked = struct.unpack('<IHH', header)
            raw = stream.read(packed)
            if len(raw) != packed or not unpacked:
                break
            decoder = zlib.decompressobj(-15, zdict=bytes(buf[-32768:]))
            chunk = decoder.decompress(raw[2:], 32769)
            if raw[:2] != b'CK' or len(chunk) != unpacked or not decoder.eof:
                raise ValueError('Invalid MSZIP block')
            buf.extend(chunk)
        for offset, size, row in items[k]:
            if offset + size <= len(buf):
                (dest / row[2]).write_bytes(memoryview(buf)[offset:offset + size])
                row[-1] = 'recovered'
            elif offset < len(buf):
                row[-1] = 'truncated'
    return rows


def table(msi, name):
    local = HOME / 'tools/usr'
    env = os.environ.copy()
    exe = local / 'bin/msiinfo'
    if exe.is_file():
        env['LD_LIBRARY_PATH'] = str(local / 'lib/x86_64-linux-gnu')
    else:
        exe = 'msiinfo'
    data = subprocess.check_output([exe, 'export', msi, name], env=env)
    lines = data.decode().splitlines()
    return list(csv.DictReader([lines[0], *lines[3:]], delimiter='\t'))


def component(value):
    value = value.split(':')[0].split('|')[-1].lower()
    if '/' in value or '\\' in value or value in ('..', ''):
        raise ValueError(f'Invalid MSI path component {value!r}')
    return value


def install(files, stream, work, dest):
    for name in ('data1.cab', 'data11.cab', 'star trek legacy.msi'):
        start, length = files[name]
        stream.seek(start)
        with (work / name).open('xb') as out:
            while length:
                data = stream.read(min(length, 1024*1024))
                if not data:
                    raise ValueError(f'Incomplete {name}')
                out.write(data)
                length -= len(data)
    msi = work / 'star trek legacy.msi'
    dirs = {r['Directory']: r for r in table(msi, 'Directory')}
    components = {r['Component']: r['Directory_'] for r in table(msi, 'Component')}
    entries = table(msi, 'File')
    if len(entries) != 14529:
        raise ValueError('Unexpected USA 1.0 MSI file count')
    base = next(components[r['Component_']] for r in entries
                if component(r['FileName']) == 'legacy.exe')
    subprocess.run(['cabextract', '-q', '-d', 'members', 'data1.cab'], cwd=work, check=True)
    rows = []
    for r in entries:
        key = r['File']
        src = work / 'members' / key
        if src.parent != work / 'members' or src.stat().st_size != int(r['FileSize']):
            raise ValueError(f'Invalid cabinet member {key}')
        folder = components[r['Component_']]
        path = Path(component(r['FileName']))
        for _ in range(len(dirs)):
            if folder == base:
                break
            if not folder or folder not in dirs:
                path = Path('unidentified') / key
                break
            path = component(dirs[folder]['DefaultDir']) / path
            folder = dirs[folder]['Directory_Parent']
        else:
            raise ValueError('MSI directory cycle')
        target = dest / path
        target.parent.mkdir(parents=True, exist_ok=True)
        if target.exists():
            raise ValueError(f'Duplicate path {path}')
        src.rename(target)
        rows.append([key, r['FileSize'], str(path), 'installed'])
    return rows


def prepare(image, info):
    files, _ = info
    with media(image) as (stream, _):
        sha = hashlib.file_digest(stream, 'sha256').hexdigest()
    print('Source SHA-256', sha, flush=True)
    partial = sha == PARTIAL
    if not partial and sha != RETAIL:
        raise ValueError('Unverified image. Expected the USA 1.0 retail release.')
    location = HOME / ('partial' if partial else 'retail')
    if location.exists():
        if (location / 'source.sha256').read_text().strip() != sha:
            raise ValueError(f'Installation from different media exists in {location}')
        return location
    HOME.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=HOME) as tmp, media(image) as (stream, _):
        work = Path(tmp)
        stage = work / 'install'
        dest = stage / 'game'
        (dest / 'unidentified').mkdir(parents=True)
        if partial:
            rows = []
            for name in ('data1.cab', 'data11.cab'):
                rows.extend(recover(stream, *files[name], dest, name == 'data1.cab'))
        else:
            rows = install(files, stream, work, dest)
        if digest(dest / 'legacy.exe') != GAME:
            raise ValueError('Unrecognized executable. Expected USA retail 1.0.')
        with (stage / 'inventory.csv').open('w') as out:
            writer = csv.writer(out)
            writer.writerow(['member', 'bytes', 'path', 'status'])
            writer.writerows(rows)
        (stage / 'source.sha256').write_text(sha + '\n')
        stage.rename(location)
    return location


def verify_mission(trace):
    markers = ('Initializing stl12s.dsl', 'Initializing stl12r.drl', ' ScriptInit',
               r'Open objectives\stl12_objectives.xml', r'MMIO sounds\voiceover',
               'Verified objectives', 'Verified flight', 'Verified tactical', 'Clean renderer shutdown')
    for marker in markers:
        if marker not in trace:
            raise ValueError(f'Missing mission milestone {marker}')
    if not any(line.startswith('Audio pico ') and line.split()[-1] != '0'
               for line in trace.splitlines()):
        raise ValueError('The PCM mixer produced no signal')
    if any(line.startswith(('Shader ', 'Draw ', 'Unsupported ')) for line in trace.splitlines()):
        raise ValueError('Check the mission log for rendering errors')


def main():
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--inspect', action='store_true', help='show ISO extent coverage')
    group.add_argument('--prepare', action='store_true', help='verify media and extract local files')
    group.add_argument('--check', action='store_true', help='test menu navigation in a hidden window')
    group.add_argument('--trace', action='store_true', help='run the menu check with a private trace log')
    group.add_argument('--check-mission', action='store_true', help='test the first campaign mission and tactical map')
    parser.add_argument('--1080p', dest='full_hd', action='store_true', help='render at 1920x1080')
    parser.add_argument('--silent', action='store_true', help='disable the game audio engine')
    parser.add_argument('--route', help='trace clicks as x,y pairs separated by spaces')
    parser.add_argument('image', type=Path, nargs='?')
    args = parser.parse_args()
    if args.full_hd:
        os.environ['STL_1080P'] = '1'
    else:
        os.environ.pop('STL_1080P', None)
    os.environ.pop('STL_MISSION_CHECK', None)
    if args.silent or os.environ.get('STL_VOLUME') == '0':
        os.environ['STL_SILENT'] = '1'
    if args.check_mission:
        if args.route or os.environ.get('STL_SILENT'):
            parser.error('--check-mission requires default input and audio')
        args.trace = True
        os.environ['STL_MISSION_CHECK'] = '1'
        args.route = ('512,359 512,395 0,0 0,0 0,0 0,0 -32,0 0,0 637,650 0,0 '
                      '782,698 0,0 0,0 -187,0 0,0 -9,0 0,0 -9,0 0,0')
    if args.route:
        if not args.trace:
            parser.error('--route requires --trace')
        os.environ['STL_ROUTE'] = args.route
    else:
        os.environ.pop('STL_ROUTE', None)
    image = args.image or default_image()
    if args.inspect:
        inspect(image)
        return
    HOME.mkdir(parents=True, exist_ok=True)
    # Replacing memory-mapped PE images under a running session would corrupt it.
    guard = (HOME / 'session.lock').open('a')
    try:
        fcntl.flock(guard, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise SystemExit('A Legacy session is already running.')
    os.set_inheritable(guard.fileno(), True)
    if args.image or args.prepare or not (HOME / 'retail').is_dir():
        location = prepare(image, inspect(image))
    else:
        location = HOME / 'retail'
    print('Installation:', location, flush=True)
    if location.name == 'partial':
        print('INCOMPLETE · diagnostic startup only, missing MSI and resources', flush=True)
    if args.prepare:
        return
    if location.name == 'partial':
        raise SystemExit('Full retail image required to launch. See partial/inventory.csv.')
    if (location / 'source.sha256').read_text().strip() != RETAIL:
        raise ValueError('Unverified installation')
    required = ['config.cfg', 'ui/mainmenu.xml', 'ui/premenu.xml', 'textures/dds/ui_mainmenu.dds',
                'db.pak', 'input.map', 'events.dat']
    missing = [path for path in required if not (location / 'game' / path).is_file()]
    if missing:
        raise ValueError('Missing menu resources: ' + ', '.join(missing))
    subprocess.run(['bash', HERE / 'src/build.sh', location], check=True)
    if args.check_mission:
        log = location / 'mission-check.log'
        print('Mission trace:', log, flush=True)
        with log.open('w') as output:
            subprocess.run(['../build/legacy', 'trace'], cwd=location / 'game', stderr=output, check=True)
        verify_mission(log.read_text(errors='replace'))
        print('Verified campaign scripts, objectives, flight, audio and tactical map.')
        return
    if args.trace:
        print("Trace:", location / "trace.log", flush=True)
        with (location / "trace.log").open("w") as log:
            os.dup2(log.fileno(),sys.stderr.fileno())
    os.chdir(location / 'game')
    os.execv('../build/legacy', ['legacy', 'check' if args.check else 'trace' if args.trace else 'run'])


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError, zlib.error, struct.error) as exc:
        raise SystemExit(f'Legacy: {exc}')
