"""Build a local ELF from the USA 1.01 release and leave the BIN unchanged."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
SHA = "d565feb5178dd96cc7f519f0df9283c56f62e7b51f8cb882ce678519ee8efccf"
# ISO sectors for this release (track MODE2/2352).
FILES = {
    'data1.hdr': (265014, 41466),
    'data1.cab': (262404, 5345091),
    'data2.cab': (265035, 19269256),
    'play/rs/bolts/ds9blt.blt': (104009, 45037052),
    'play/rs/bolts/ds9dat.blt': (126000, 10654792),
    'play/rs/bolts/ds9media.blt': (131203, 264140392),
    'play/rs/video/domend.bik': (31, 4822236),
    'play/rs/video/domintro.bik': (2386, 32793452),
    'play/rs/video/fedend.bik': (18399, 5653644),
    'play/rs/video/fedintro.bik': (21160, 22046256),
    'play/rs/video/gizmologo.bik': (31925, 4455744),
    'play/rs/video/introds9.bik': (34101, 50378652),
    'play/rs/video/panlogo.bik': (58700, 4327080),
    'play/rs/video/paramount.bik': (60813, 4327080),
    'play/rs/video/sslogo1.bik': (62926, 3885492),
    'play/rs/video/tut1.bik': (64824, 22307024),
    'play/rs/video/tut2.bik': (75717, 26461880),
    'play/rs/video/tut3.bik': (88638, 31479408),
}
# The release executable is kept so the adapter can be rebuilt without the disc.
EXECUTABLE = 'release/ds9dw.exe'
# A packaged module brings its binaries here. A checkout compiles its own.
PREBUILT = ROOT/'prebuilt'
UNSHIELD = str(PREBUILT/'bin/unshield') if PREBUILT.is_dir() else 'unshield'


def adapter_version():
    """Which packaged adapter this is, or None when it is compiled here."""
    template = PREBUILT/'dominion.template'
    return hashlib.sha256(template.read_bytes()).hexdigest() if template.is_file() else None


def assemble(work, runtime_only=False):
    """Turn the release in work/ into something that runs, in work/play."""
    if not PREBUILT.is_dir():
        subprocess.run(["bash", str(ROOT/"src/build.sh"), str(work)] + (["--runtime-only"] if runtime_only else []), check=True)
        return
    sys.path.insert(0, str(ROOT/'src'))
    from fill import fill
    fill(PREBUILT/'dominion.template', work/"cab/App_Executables/ds9dw.exe", work/"play/dominion")


class Unsupported(Exception):
    """The image is not the verified USA 1.01 release."""


def copy_resource(src, dest, sector, size, report=None, done=0, total=0):
    dest.parent.mkdir(parents=True, exist_ok=True)
    src.seek(sector * 2352)
    with dest.open('xb') as out:
        while size:
            count = min(256, (size+2047)//2048)
            buf = src.read(count * 2352)
            if len(buf) != count * 2352:
                raise ValueError("Incomplete track")
            data = b''.join(buf[k+24:k+2072] for k in range(0, len(buf), 2352))
            written = out.write(data[:size])
            size -= written
            done += written
            if report and total:
                report('extract', done / total)
    return done


def verify(image, report=None):
    digest = hashlib.sha256()
    total = image.stat().st_size
    done = 0
    with image.open("rb") as src:
        for block in iter(lambda: src.read(1048576), b""):
            digest.update(block)
            done += len(block)
            if report:
                report('verify', done / total)
    if digest.hexdigest() != SHA:
        raise Unsupported("The BIN does not match the verified USA 1.01 release.")


def prepare(image, destination, update_runtime=False, report=None):
    report = report or (lambda stage, progress=None: None)
    destination.parent.mkdir(parents=True, exist_ok=True)
    if update_runtime and not (destination/"dominion").is_file():
        raise SystemExit(f"No Dominion Wars installation in {destination}.")
    if not update_runtime and destination.exists():
        raise SystemExit(f"{destination} already exists. Leaving it unchanged.")
    verify(image, report)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        work = Path(temp)
        wanted = {name: place for name, place in FILES.items()
                  if not (update_runtime and name.startswith('play/') and (destination / name[5:]).is_file())}
        total = sum(size for _, size in wanted.values())
        done = 0
        report('extract', 0.0)
        with image.open("rb") as src:
            for item, (sector, size) in wanted.items():
                done = copy_resource(src, work/item, sector, size, report, done, total)
        report('install', 0.0)
        extract = [UNSHIELD, "-d", "cab", "x", "data1.cab", "ds9dw.exe"]
        if update_runtime:
            # Stage the adapter on the same filesystem and leave all profile
            # data (including saves) in place even if extraction or linking fails.
            (work/"play").mkdir(exist_ok=True)
            subprocess.run(extract, cwd=work, check=True)
            report('link', 0.0)
            assemble(work, runtime_only=True)
            keep(work, destination)
            for item in wanted:
                if item.startswith('play/'):
                    target = destination / item[5:]
                    target.parent.mkdir(parents=True, exist_ok=True)
                    (work / item).replace(target)
            (work/"play/dominion").replace(destination/"dominion")
            stamp(destination)
        else:
            subprocess.run(extract + ["shipcapt.mis"], cwd=work, check=True)
            assets = work/"play/rs/missions"
            assets.mkdir()
            (work/"cab/Missions/shipcapt.mis").rename(assets/"shipcapt.mis")
            report('link', 0.0)
            assemble(work)
            keep(work, work/"play")
            stamp(work/"play")
            (work/"play").rename(destination)
    report('done', 1.0)
    print(f"Ready in {destination}")


def stamp(destination):
    """Remember which packaged adapter was used, so a newer one can replace it."""
    if version := adapter_version():
        (destination/'adapter-version').write_text(version + '\n')


def keep(work, destination):
    """Keep the release executable, so a later adapter needs no disc."""
    saved = destination/EXECUTABLE
    saved.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(work/"cab/App_Executables/ds9dw.exe", saved)
    saved.chmod(0o600)


def update(destination, report=None):
    """Rebuild the adapter from the kept executable, with no disc at hand."""
    report = report or (lambda stage, progress=None: None)
    saved = destination/EXECUTABLE
    if not saved.is_file():
        raise FileNotFoundError(saved)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        work = Path(temp)
        (work/"play").mkdir()
        (work/"cab/App_Executables").mkdir(parents=True)
        shutil.copyfile(saved, work/"cab/App_Executables/ds9dw.exe")
        report('link', 0.0)
        assemble(work, runtime_only=True)
        (work/"play/dominion").replace(destination/"dominion")
    stamp(destination)
    report('done', 1.0)


if __name__ == "__main__":
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--update-runtime", action="store_true")
    args = parser.parse_args()
    try:
        prepare(args.image.resolve(), args.destination.resolve(), args.update_runtime)
    except Unsupported as error:
        raise SystemExit(str(error))
