"""Preparar un ELF local desde la edición USA 1.01, sin modificar el BIN."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
SHA = "d565feb5178dd96cc7f519f0df9283c56f62e7b51f8cb882ce678519ee8efccf"
# Sectores ISO de esta edición concreta (pista MODE2/2352).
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
                raise ValueError("La pista está incompleta")
            data = b''.join(buf[k+24:k+2072] for k in range(0, len(buf), 2352))
            size -= out.write(data[:size])

def prepare(image, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists():
        raise SystemExit(f"Ya existe {destination}. Se conserva sin modificar.")
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        work = Path(temp)
        with image.open("rb") as src:
            digest = hashlib.sha256()
            for block in iter(lambda: src.read(1048576), b""):
                digest.update(block)
            if digest.hexdigest() != SHA:
                raise SystemExit("El BIN no coincide con la edición 1.01 USA comprobada.")
            for item, (sector, size) in FILES.items():
                copy_resource(src, work/item, sector, size)
        subprocess.run(["unshield", "-d", "cab", "x", "data1.cab",
                        "ds9dw.exe", "shipcapt.mis"], cwd=work, check=True)
        assets = work/"play/rs/missions"
        assets.mkdir()
        (work/"cab/Missions/shipcapt.mis").rename(assets/"shipcapt.mis")
        subprocess.run(["bash", str(ROOT/"src/build.sh"), str(work)], check=True)
        (work/"play").rename(destination)
    print(f"Listo en {destination}")

if __name__ == "__main__":
    os.umask(0o077)
    prepare(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
