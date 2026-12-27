"""Build a local ELF from the USA 1.01 release and leave the BIN unchanged."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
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
}

def copy_resource(src, dest, sector, size):
    dest.parent.mkdir(parents=True, exist_ok=True)
    src.seek(sector * 2352)
    with dest.open('xb') as out:
        while size:
            count = min(256, (size+2047)//2048)
            buf = src.read(count * 2352)
            if len(buf) != count * 2352:
                raise ValueError("Incomplete track")
            data = b''.join(buf[k+24:k+2072] for k in range(0, len(buf), 2352))
            size -= out.write(data[:size])

def prepare(image, destination, update_runtime=False):
    destination.parent.mkdir(parents=True, exist_ok=True)
    if update_runtime and not (destination/"dominion").is_file():
        raise SystemExit(f"No Dominion Wars installation in {destination}.")
    if not update_runtime and destination.exists():
        raise SystemExit(f"{destination} already exists. Leaving it unchanged.")
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        work = Path(temp)
        with image.open("rb") as src:
            digest = hashlib.sha256()
            for block in iter(lambda: src.read(1048576), b""):
                digest.update(block)
            if digest.hexdigest() != SHA:
                raise SystemExit("The BIN does not match the verified USA 1.01 release.")
            for item, (sector, size) in FILES.items():
                if update_runtime and item.startswith('play/'):
                    continue
                copy_resource(src, work/item, sector, size)
        extract = ["unshield", "-d", "cab", "x", "data1.cab", "ds9dw.exe"]
        build = ["bash", str(ROOT/"src/build.sh"), str(work)]
        if update_runtime:
            # Stage the adapter on the same filesystem and leave all profile
            # data (including saves) in place even if extraction or linking fails.
            (work/"play").mkdir()
            subprocess.run(extract, cwd=work, check=True)
            subprocess.run(build + ["--runtime-only"], check=True)
            (work/"play/dominion").replace(destination/"dominion")
        else:
            subprocess.run(extract + ["shipcapt.mis"], cwd=work, check=True)
            assets = work/"play/rs/missions"
            assets.mkdir()
            (work/"cab/Missions/shipcapt.mis").rename(assets/"shipcapt.mis")
            subprocess.run(build, check=True)
            (work/"play").rename(destination)
    print(f"Ready in {destination}")

if __name__ == "__main__":
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--update-runtime", action="store_true")
    args = parser.parse_args()
    prepare(args.image.resolve(), args.destination.resolve(), args.update_runtime)
