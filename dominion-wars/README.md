# Dominion Wars on RetroPrism

This profile supports **Star Trek: Deep Space Nine – Dominion Wars, USA 1.01**. It includes the Linux adapter and an original diagnostic grid. You supply the disc image. The repository contains no original game files.

## Requirements

- Linux x86-64 with SSE2, i386 support and an X11 display. The OpenGL renderer uses a borderless 1920 × 1080 window.
- Bash, Python 3, unshield, CMake 3.22+, GCC with i386 support, a C++17 compiler, binutils, glibc and X11 headers.
- 32-bit libraries for libc, libm, libgcc and libX11.
- pkg-config and 64-bit development packages for SDL2, OpenGL, Cairo, libpng and OpenSSL.
- FFmpeg for Bink audio.

The profile was tested on Linux Mint 22.3 with a GeForce GTX 1070. It runs the original x86 simulation independently of Wine, Proton and ARM Engine. The emergency CPU renderer lacks graphics modifications and overlays. External models, video playback, game saves and networking are still pending. The full campaign has yet to be verified.

## Launch

Run these commands from `games/dominion-wars/`. Choose one per session.

```bash
./launch.sh
./test-sabre.sh
```

The launcher looks for this path relative to the parent of the repository.

```text
Star Trek - Deep Space Nine - Dominion Wars (USA)/Star Trek - Deep Space Nine - Dominion Wars (USA).bin
```

If your image is elsewhere, pass its quoted path as the first argument to either script. On first launch, `prepare.py` checks the image and builds the game under `.local/dominion-wars-usa/` at the repository root. Later runs reuse the installation.

To start the first mission, follow **New Game → Federation Alliance Missions → Fleet Setup → Sabre → Captain → Monique Bilecki → Launch Fleet**. The game is in English. The RetroPrism panels use Spanish labels.

The Sabre test applies a yellow 1024 × 1024 grid to the hull and its thumbnail. Quit with **F12** and run `./launch.sh` to return to the normal texture pack.

## Model viewer

From the repository root, run `./viewer.sh`. The native viewer reads the local USA 1.01 archive directly. It never launches the game process or exports meshes and textures. If the installation is missing, the script prepares it from the default disc location or `DW_BIN=/path/to/game.bin ./viewer.sh`. The first run builds the viewer and updates the renderer if necessary. Use `DW_GL33=1 ./viewer.sh` for OpenGL 3.3.

The catalog includes 14 planets and moons, 12 ships and Deep Space Nine. The viewer reads original triangle indices, positions, normals, UVs and indexed textures, including the intact ship parts at the first level of detail. It uses the same RGB555 conversion, replacement PNG lookup and OpenGL texture sampling as the game. The camera, background and lighting are independent. L approximates the first mission's warm tint. Mission effects, animations and damage states are outside the preview.

| Input | Action |
| --- | --- |
| Click a row or use arrows | Select a model |
| Tab | Switch between planets and the fleet |
| Left drag, right drag, wheel | Rotate, pan and zoom |
| R / W | Reset the camera / toggle wireframe |
| C / L | Toggle Badland Moon clouds / switch lighting |
| A | Switch between full and split views. Drag the divider to compare the same surface. |
| 1 / 2 / 3 / 4 | Nearest, bilinear, trilinear or bicubic sampling |
| G on the planets tab | Save the selected sampling mode for the catalog's planet textures and first mission cloud layer at the next game launch |
| D on the planets tab | Restore the game's normal F1 filter selection |
| Esc / F12 | Exit |

The initial comparison uses nearest sampling on the left and bicubic on the right. Bicubic reconstructs enlarged pixels from a 4 × 4 neighborhood, then blends into trilinear filtering at distance. Mipmaps are computed on the GPU from the original texture. The process smooths block edges without adding source detail. It leaves mesh silhouettes unchanged.

Previewing a filter leaves the game settings untouched. G and D write only `.local/dominion-wars-usa/planet-filter.conf`. The override follows original texture hashes even when a PNG replaces the image. It takes priority over F1 bilinear filtering for matching world draws. Fleet filters are preview only. Other F1 effects remain independent.

To verify the catalog, run `./viewer.sh --check /tmp/retroprism` with a display available. The hidden window exercises selection, rotation, zoom, wireframe, lighting and filter comparisons. It renders every model and writes PNG previews with the supplied prefix. Use an absolute prefix in an existing directory.

## Controls

| Key | Action |
| --- | --- |
| F1 | Open or close the graphics menu. The simulation keeps running. |
| ↑ / ↓ | Select a module. |
| ← / → | Switch between the two pages. |
| Enter | Toggle the selected module. |
| T | Enable all 16 modules. If all are enabled, turn them off. |
| P | Preview an impact when dynamic lighting, shields or particles are enabled. Press P again or close the menu to stop. |
| Esc | Close the graphics menu. |
| F2 | Toggle the full telemetry panel. |
| F3 | Toggle the FPS counter. |
| F12 | Quit the game. |

### Graphics

Both OpenGL 3.3 and 4.6 support all 16 modules. The first launch starts with all modules off. Enter and T immediately save your selection for this game, including modules waiting for an event. Both renderers and the Sabre texture test share the same settings. The menu shows **Guardado** after a successful write or **Sin guardar** if the changes only apply to this session.

The profile stores one switch per line in `$XDG_CONFIG_HOME/retroprism/dominion-wars/modules.conf`, falling back to `~/.config/retroprism/dominion-wars/modules.conf`. To reset all modules, close the game and remove that file. The impact preview and telemetry modes remain temporary. `DW_DETAIL=1` enables texture detail on top of the saved selection. It only becomes part of the file if you change a module.

The menu distinguishes a disabled module, a module waiting for compatible geometry or an event, and a module applied to the current frame.

**Page 1** offers texture detail, bilinear filtering, fill light, contrast, saturation, GGX metal, normal mapping and FXAA. The first seven affect depth-tested triangles in the main view, excluding additive passes. The shader reconstructs face normals in screen space and derives surface relief from texture brightness. FXAA smooths edges before HUD composition.

**Page 2** offers contrast-adaptive sharpening (CAS), selective bloom, HDR tone mapping, dynamic lighting, screen-space ambient occlusion (SSAO), volumetric nebulae, shields and GPU particles. The renderer processes an RGBA16F scene and produces SDR output. Bloom and dynamic lighting use additive draws. The nebula shader integrates procedural gas density in the distance.

The adapter estimates impacts when additive flashes overlap solid triangles at similar depths. It can miss hits or trigger false positives. Shield waves and sparks last one second in screen space. The P preview simulates impacts at the center of the screen without changing the game state.

### Telemetry and launch options

F2 and F3 replace each other. Both start hidden. The graph shows up to 120 frame intervals with a 16.7 ms reference line. P95 is the 95th percentile of frame times. GPU and CPU submission timings cover game rendering before the overlays. Presentation time measures the buffer swap.

CPU and RAM figures cover the system. GPU load and VRAM cover the whole device. RetroPrism samples hardware every half second using NVML on NVIDIA or sysfs on AMD when it can identify a single GPU from the active vendor. A dash indicates a pending sample or unavailable sensor.

| Example | Effect |
| --- | --- |
| `DW_GL33=1 ./launch.sh` | Limit the renderer to OpenGL 3.3. |
| `DW_DETAIL=1 ./launch.sh` | Start with texture detail enabled. |
| `DW_STATS=full ./launch.sh` | Show full telemetry at launch. |
| `DW_STATS=fps ./launch.sh` | Show only the FPS counter at launch. |
| `DW_VOLUME=0 ./launch.sh` | Mute audio. |

## Custom textures

1. Run `DW_INVENTORY=1 ./launch.sh 2>inventory.log`, enter the mission and quit normally. The `TEXTURE` lines list observed keys without exporting images. See [first mission textures](mission-1-textures.csv) for the initial inventory.
2. To replace the Sabre hull, create a PNG with the same filename as the sample in [sabre-test/textures](sabre-test/textures). Put it in `mods/textures/`. Match the original UV layout and aspect ratio. Keep both dimensions at least as large as the original and at most 4096 pixels. Use binary alpha for cutouts. Every draw sharing the texture will change.
3. Restart `./launch.sh`. A `REPLACED` line confirms success. An `IGNORED` line means the renderer kept the original because the PNG was invalid. Remove your PNG and restart to disable it.

Each key has the form `widthxheight-SHA256.png` with a lowercase x and the original dimensions. The hash covers top-to-bottom RGBA8 bytes after RGB555 or RGB565 conversion and color key transparency. The inventory excludes the menu screen and text layer. To load another trusted pack, set `DW_MODS=/path/to/pack` and place its PNGs in the pack's `textures/` directory.

## Update the renderer

To update only the renderer in an existing installation, close the game and run these commands from the **repository root**.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRETROPRISM_DOMINION=ON
cmake --build build --target renderer -j4
install -m755 build/renderer .local/dominion-wars-usa/renderer
```
