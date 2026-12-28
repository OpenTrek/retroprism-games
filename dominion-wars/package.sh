#!/bin/bash
# Fill OUTPUT with what players download. runtime/package/module.sh of the
# engine runs it in its build container. Nothing here comes from the disc.
set -eu
game=$(cd -- "$(dirname -- "$0")" && pwd); out=$1; pre="$out/prebuilt"
root=${RETROPRISM_ENGINE:?}
# shellcheck source=/dev/null
source "$root/runtime/package/bundle.sh"
mkdir -p "$pre/bin" "$out"/{src,licenses}

# The adapter, with every byte of the game left empty.
mkdir /tmp/adapter
(cd /tmp/adapter && bash "$game/src/build.sh" /tmp/adapter --template-only)
install -m755 /tmp/adapter/build/dominion.template "$pre/dominion.template"

cmake -S "$root" -B /tmp/graphics -DCMAKE_BUILD_TYPE=Release -DOpenGL_GL_PREFERENCE=LEGACY \
    -DRETROPRISM_GAME_DIRS="$game" -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc" >/dev/null
cmake --build /tmp/graphics --target renderer model-viewer -j6
gcc -std=gnu11 -O2 -DRP_AUDIO_TITLE='"Dominion Wars"' "$root/src/host/audio-output.c" -o "$pre/bin/audio-output" -lSDL2
install -m755 /tmp/graphics/{renderer,model-viewer} /deps/ffmpeg "$(command -v unshield)" "$pre/bin/"
strip "$pre"/bin/*
bundle_libraries "$out"
bundle_i386 "$out"
bundle_licences "$out" unshield
cp /deps/COPYING.LGPLv2.1 "$out/licenses/ffmpeg"; cp "$root/LICENSE" "$out/licenses/retroprism"
cat > "$out/licenses/README" <<'N'
The files here are the licences of the software bundled in prebuilt/. It was
built from the unmodified sources of Ubuntu 22.04, SDL 2.32.10 and FFmpeg 7.1.1.
build.json names the commits of RetroPrism and retroprism-games that rebuild
this package with runtime/package/module.sh, which names each source.
N

cp "$game"/{profile.json,runtime.py,prepare.py,runtime.sh,launch.sh,viewer.sh} "$out/"
cp "$game"/src/{release.py,fill.py,usa-slots.csv} "$out/src/"
cp -r "$game/art" "$out/"
