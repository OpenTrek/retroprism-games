# Dominion Wars on RetroPrism

This profile supports **Star Trek: Deep Space Nine – Dominion Wars, USA 1.01**. It includes the Linux adapter and an original diagnostic grid. You supply the disc image. The repository contains no original game files.

## Requirements

- Linux x86-64 with SSE2, i386 support and an X11 display. The OpenGL renderer uses a borderless 1920 × 1080 window.
- Bash, Python 3, unshield, CMake 3.22+, GCC with i386 support, a C++17 compiler, binutils, glibc and X11 headers.
- 32-bit libraries for libc, libm, libgcc and libX11.
- pkg-config and 64-bit development packages for SDL2, OpenGL, Cairo, libpng and OpenSSL. The material manifest reader uses Boost.PropertyTree headers (libboost-dev).
- FFmpeg for Bink audio and video.

The profile was tested on Linux Mint 22.3 with a GeForce GTX 1070. It runs the original x86 simulation independently of Wine, Proton and ARM Engine. The emergency CPU renderer lacks graphics modifications and overlays. General model import and networking are still pending. The full campaign has yet to be verified.

## Experimental Legacy fleet

Prepare the two retail profiles once. The first mod run needs NumPy and Pillow with DDS support. Run these commands from the RetroPrism root.

```bash
./viewer.sh --game dominion-wars --legacy
./launch.sh --game dominion-wars --legacy
```

The viewer opens on the Sabre in bow view. Drag the divider, press A for full view, O for the original, V for the bow or use the arrow keys to change ships. Press X for damage, click the Legacy hull on side B and repeat at the same spot to breach the plating. Drag to inspect the back, Z to undo, D to repair and X to leave the test. The wireframe and hull/lighting editors use the Dominion Wars models. Launch without `--legacy` to disable the mod. No saved material settings change on activation.

The importer reads the exterior and interior Mad3D_SW 2.3 meshes of Defiant (32), Akira (34), Galaxy (36), Deep Space Nine (38), B’rel (41), Vor’cha (43), K’t’inga (50), Negh’Var (52), D’deridex (53) and Oberth (62). Legacy’s K’Vort is a Bird-of-Prey and its shipyards and starbases have other layouts, so those groups keep their original hulls. The [USS Achilles](mods/legacy/achilles/Achilles.blend) (31) and [USS Yeager](mods/legacy/sabre/Sabre.blend) (55) were modelled separately in Blender from the supplied orthographic and perspective references. The [Galor](mods/legacy/galor/Galor.blend) (39) uses a custom Blender model based on the proportions and markings of the local Dominion Wars ship. The [Hideki](mods/legacy/hideki/Hideki.blend) (40) follows the supplied dorsal and side views. Its Blender dimensions are 85.78 × 60.14 × 12.43 m. At runtime it uses the scale and −Y bow direction of the archive model. The [USS Appalachia](mods/legacy/steamrunner/Steamrunner.blend) (48) is a 244.4 m Steamrunner with a fixed NCC-52136 registry. It follows the supplied dorsal and side views. The game matches its scale and orientation to the original Steamrunner. The [Jem’Hadar Warship](mods/legacy/warship/Warship.blend) (44) has a split bow, swept wings and two pairs of violet emitters. The [Jem’Hadar Fighter](mods/legacy/fighter/Fighter.blend) (45) uses the supplied views for its swept aft fins, command section and violet drive. The [Jem’Hadar Strike](mods/legacy/strike/Strike.blend) (49) follows the proportions of the local ship with a forked bow, raised spine and two low nacelles. All three Jem’Hadar models face +Z in the archive with +Y up. The [Federation freighter](mods/legacy/cargo/Freighter.blend) (64) uses the same axes. It has five cargo modules, a forward cabin and two raised engines. Select 04 Achilles, 07 Galor, 11 Jem’Hadar Warship, 12 Jem’Hadar Fighter, 13 Jem’Hadar Strike, 14 Hideki, 15 Carguero or 16 Steamrunner under Flota and press A to inspect the full hull. Ships without a replacement keep their original geometry. The game keeps its simulation, weapons, hit detection and ship identities. Each tagged, aligned hull draws once across all its texture sheets. The adapter follows the local hull transform as the ship moves relative to its shield. With `--legacy`, it also tracks fixed structures so a station such as Deep Space Nine can receive the correct model in battle. After a hit the mod keeps the exterior and projects each contact onto its triangles. Repeated or heavy impacts cut the plating to reveal the matching interior. The heat fades while the breach stays attached to the ship. Marks belong to one ship and its creation tick. Unidentified instances use the ordinary renderer.

The GLSL port reads the original ambient, diffuse, specular and shininess values for each material. Each exterior uses a 4096 × 4096 atlas with 1024 × 1024 tiles for color, tangent-space normals, specular and glow. Smaller source maps are resampled. Diffuse alpha lights the windows and engines independently of the mission tint. A depth pass casts shadows across the hull. Both halves of the viewer share the camera and main light direction. The preview adds a soft fill from the camera side. The two distant lights leave room for up to six nearby flashes, with hot impacts taking priority over combat sprites. The port filters highlights and glow separately with the Legacy kernels, then combines them before the HUD. A soft roll-off preserves detail in bright reflections.

The damage pass uses Legacy's scorch, melt, interior and interior glow maps with a local impact mask. Dominion Wars still handles shields and subsystem health. The Blender ships have painted registries. Dynamic registry decals and cloaking are omitted. The viewer check saves a split view for each replacement and measures silhouette overlap against the archive using the depth buffer. It compares shadows, bloom and the eighth light on Achilles, Galor, Hideki, Jem’Hadar Fighter, Jem’Hadar Warship, Sabre, Steamrunner and Galaxy at a fixed pose, verifies the light limit, then exercises hull damage and repair on each replacement.

The importer stores local RPL1 files, source effects and a SHA-256 manifest under `.local/dominion-wars-usa/legacy-fleet/`. Keep this directory private. Set `DW_LEGACY_REBUILD=1` to regenerate it, optionally with `LEGACY_GAME` pointing to a prepared retail game directory.

```bash
ARM_ENGINE=/games/arm-engine python3 -B ../retroprism-games/dominion-wars/mods/legacy/test_import.py
./viewer.sh --game dominion-wars --legacy --check-legacy /tmp/fleet
```

The first command checks all nine Blender exports and synthetic data, then compares the shader and reader with Scene3D. Omit the environment variable to skip the comparison. The second renders the sixteen hulls with the local assets and checks single and repeated hits, rotation, critical damage and repair. It saves split, intact, breached and rotated views per group.

### Editing the Blender hulls

The game reads the bundled `Sabre.npz`, `Achilles.npz`, `Galor.npz`, `Hideki.npz`, `Fighter.npz`, `Warship.npz`, `Strike.npz`, `Freighter.npz` and `Steamrunner.npz` exports. Blender is only needed for editing. All nine Blender 4.0 projects use metres with the bow toward +Y and +Z up. Choose Layout for the lit material preview or Modeling for solid editing. F12 renders the active camera with the studio lights and glow. The studio and cameras stay out of the game.

With `--legacy`, the viewer and mission renderer use the [shared hull shader](src/sabre-material.inc) for groups 31, 39, 40, 44, 45, 48, 49, 55 and 64. The specular map controls metal coverage and roughness. The mission sun tints the plating, while a cooler fill and reflections keep the panel edges visible. The Sabre, Achilles, freighter and Steamrunner have blue warp lighting. The Warship casts violet light from the raised aft pods and wing tips. The Strike casts violet light from its nacelles and aft drive. The Fighter casts violet light from the ventral reactor and both nacelles. The Galor casts amber light from its forward emitter and the engines on the trailing edges of its wings. The Hideki casts amber light from the nose and its lateral sensor arrays. If you move these parts in Blender, adjust their positions in the shader. The original warp overlay remains on the HUD portrait and any instance using the original mesh.

Keep the Legacy UV layer and packed 1024 × 1024 maps. The scene property `atlas` supplies the prefix for `.Color`, `.Normal`, `.Specular` and `.Glow`. The Achilles, Galor, Hideki and Steamrunner use their class names with an initial capital. The Jem’Hadar models use `Fighter`, `Strike` and `Warship`. The freighter uses `Freighter`. The Sabre uses the default `Sabre`. RGB holds paint and the color alpha controls self-illumination. Meshes with a positive `armadura_m` custom property generate a recessed damage surface. Small fittings only need the exterior. The exporter evaluates visible render meshes and modifiers, including their world transforms.

After saving your changes, regenerate the portable export from the RetroPrism root. This replaces the NPZ next to the blend file. The next launch with `--legacy` automatically repacks it with the local damage textures.

```bash
models=../retroprism-games/dominion-wars/mods/legacy
ship=cargo/Freighter.blend  # or strike/Strike.blend, warship/Warship.blend, fighter/Fighter.blend, steamrunner/Steamrunner.blend, hideki/Hideki.blend, galor/Galor.blend, achilles/Achilles.blend, sabre/Sabre.blend
blender -b --factory-startup --disable-autoexec "$models/$ship" --python-exit-code 1 -P "$models/sabre/export.py"
./viewer.sh --game dominion-wars --legacy
```

## Launch

From the RetroPrism folder, use `./launch.sh --game dominion-wars` or `./viewer.sh --game dominion-wars`. You can omit `--game dominion-wars` when this is the only profile.

The following commands run directly from this folder. Choose one per session.

```bash
./launch.sh
./launch.sh --sabre
./viewer.sh
```

To enable all available HD effects for one session, run `./launch.sh --game dominion-wars --hd-all` from the RetroPrism folder. Use `DW_STATS=full` before the command for telemetry. The launcher builds missing material packs without opening the viewer. The first run can take longer.

This preset enables the HD HUD, combat damage, all 17 F1 modules, bicubic filtering and all seven global planet effects. Earth and Badland Moon get all orbital effects supported by the active OpenGL version. All supported materials use all seven channels and prefer private 2K color maps at 1080p. All 15 ships and Deep Space Nine use level 3 hull subdivision for this session. Hull and lighting effects keep their configured strengths. The preset also enables Badlands plasma damage. Set `DW_PLASMA_DAMAGE=0` to keep the storm purely visual.

The preset leaves saved profiles untouched. F1 changes during this session are temporary. Launch without `--hd-all` to use your saved settings again.

The launcher looks for this path relative to the parent of the repository.

```text
Star Trek - Deep Space Nine - Dominion Wars (USA)/Star Trek - Deep Space Nine - Dominion Wars (USA).bin
```

If your image is elsewhere, pass its quoted path to `./launch.sh` after any `--sabre` flag or set `DW_BIN` for either script. Relative paths start in your current working directory. On first launch, `prepare.py` checks the image and builds the game under `.local/dominion-wars-usa/` at the repository root. When the i386 adapter sources change, the launcher uses the verified BIN to update just the executable. If the image is unavailable, the installed executable remains in use.

To start the first mission, follow **New Game → Federation Alliance Missions → Fleet Setup → Sabre → Captain → Monique Bilecki → Launch Fleet**. The game is in English. The F1, F2, F3 and F4 panels are available in [English and Spanish](#telemetry-and-launch-options). The model viewer uses Spanish labels.

The Sabre test (`./launch.sh --sabre` or `./test-sabre.sh`) applies a yellow 1024 × 1024 grid to the hull and its thumbnail. Quit with **F12** and run `./launch.sh` to return to the normal texture pack.

## Saved games

During a mission, choose **Esc → Save Game**. Keep the suggested name or use Backspace and type a new name with letters and numbers. Click **Save**. To replace an existing save, select its row and confirm the overwrite. To resume from the main menu or the Escape menu, open **Load Game**, select the row and click **Load**.

The adapter updates **AutoSave** every five minutes during a single-player battle, when you enter the Escape menu from battle, and when you close an active battle with **F12** or the window close button. Opening the Escape menu replaces the previous autosave. Use a different name to keep a permanent checkpoint.

The original USA 1.01 game writes the mission state. The standard game, `--legacy` and `--hd-all` share the same `.sav` files under `.local/dominion-wars-usa/saves/`. Close the game before copying this directory for a backup. Manual saves and autosaves were tested by restarting the game and loading the first Federation mission.

## Development panel

Start with `./launch.sh --game dominion-wars --dev` to try campaign missions without playing the earlier ones. Add `--legacy` or `--hd-all` as usual. Press **F4** to list the ten missions of each side, then pick one with the arrows and **Enter** or click it. The game leaves the current screen through the main menu and opens the mission briefing. It works from the main menu, the briefing, Fleet Setup, a running battle and the pause menu with its dialogs.

A jump starts a new campaign at that mission, with an empty fleet, 250000 credits and every captain of that side at rank 5, so rank never blocks a ship the mission allows. Development sessions save to `saves-dev/`, copied from `saves/` the first time, so your own slots and AutoSave stay untouched. The panel needs the OpenGL renderer.

## HD interface and text

The OpenGL game renderer enables the HD interface by default. Start with `DW_HUD_HD=0 ./launch.sh` for the original nearest-neighbor presentation. The switch applies at startup and leaves the F1 settings, pointer coordinates and saved model presets unchanged.

**HUD HD Classic** is an optional reconstruction of the combat console. Open **F1**, press **←** from the first page to reach **Interface**, and use **Enter** to compare it with the standard HD interface during play. The setting is saved as `hud-hd-classic`. The `--hd-all` preset enables it for that session. `DW_HUD_HD=0` hides the interface page without clearing its saved choice.

The renderer rebuilds the fleet strip, preview frame, crew and weapon banks, radar bezel, contacts, command wheel and shield segments from local artwork and Cairo paths. The game still drives the grid, shield levels, weapon charge, portraits, preview camera and button states. Both skins retain their original colors and hit regions. The renderer traces the painted contours of pieces without dedicated paths and keeps unknown sprites and private PNG overrides. All elements use the centered classic layout.

RetroPrism matches the game's rendered text against complete bitmap glyphs in group 20 of the local USA archive. It reconstructs the condensed letters and digits with paths fitted to each strike, including the rounded A in the 12-pixel face. The smaller plotter faces use the original stroke connections. The renderer keeps the game's ink boxes, positions, colors and line breaks. The contours are reconstructions from bitmaps. The game does not supply vector outlines for these strikes.

Cairo rasterizes an 8-bit coverage atlas for the two viewports at 1920 × 1080. The 9/5 and 12/5 scales each have five possible horizontal and vertical offsets. Every atlas tile is read at one texel per display pixel. The renderer needs no installed font. Partial or ambiguous glyphs and lettering over complex backgrounds retain the original raster where the backing pixels cannot be recovered safely.

RetroPrism identifies mission sprites from their original dimensions and pixels. It reads the 60 larger captain portraits from the local archive for the combat HUD and fleet thumbnails. The small originals are closer crops of those photographs, so each one is framed with the part it showed (`src/captains.hpp`). It also uses larger ship and device previews for small inventory slots. Known command and weapon controls use the narrow technical lettering with ink sampled from the matching state. Other icons, cursors and tactical panels use edge-directed enlargement with premultiplied transparency. Replacement PNGs take priority.

The menu adapter checks original RGB565 pixels before drawing portraits, equipment, ratings and embedded labels. Two-ink badges and captions use traced coverage contours. The star chart has 16 geographic labels, four faction labels in two states and five controls. The adapter positions each letter at its measured location and samples the two faction states to separate ink from the star field. It estimates the background beneath printed strokes from adjacent pixels. The five controls match the exact group 20 glyph masks. Each label is cached at its final display position.

The star chart background is built once from group 8 of the local archive. The renderer measures star positions and light profiles, reconstructs the diffuse nebula on the display grid and samples the galactic core in concentric rings. Vector paths follow the original four insignia, upper crest, guides, wormhole, regional boundaries and system markers. Their outlines and the sky under the printed lines are estimates from the 800 × 600 source. The layer checks the original pixels outside the live controls, faction strips and verified cursor before drawing.

Each main menu title uses measured engraved outlines through expansion, the illuminated rim and collapse. The original 35 frames determine the pose and the moving reflections. The renderer fits short strokes to disconnected sparks and traces the brightness contours of the final flash. Multiplayer holds its lettering one frame longer. Pausing or skipping frames in the game also pauses or skips the effect.

The adapter matches both factions' software pointers separately so a pointer can cover part of a button without hiding its HD label. It updates only the changed area of the cached overlay. Fleet brackets, selection markers, launch lights, rank badges, scroll controls and cost bars use traced contours with the colors of each matched frame. Small panel markings retain their source strokes. Combat includes additional helm, sensor, transporter and communications sprites. The interface shader follows diagonal edges in moving linework.

Unrecognized artwork, clipped pointers, movies and transitions without a complete match keep their original shapes. The CPU renderer and model viewer keep their existing interfaces. No animation or texture from the local archive is stored in the source tree.

During a mission pause the game sends one flat 800 × 600 picture with the battle drawn by its software renderer. The HD interface keeps the last battle frame the renderer drew, without the pointer, and places only the original dialog windows over it. This covers the Escape menu and the dialogs opened from it. Pause screens with a full-screen background keep the original picture.

Full-screen pictures can have private high resolution versions. Create `ui-hd/` in the run folder, `.local/dominion-wars-usa`. For each picture add `NAME.src.png`, an 800 × 600 copy of the original screen, and `NAME.png`, a 4:3 remaster aligned with it (1440 × 1080 matches the window). The renderer shows the remaster wherever the game's pixels still equal the source, so dialogs, text, pointers and animations draw over it. Keep both files out of the source tree.

The captain, ship, device and crew art can have private versions in the same `ui-hd/` folder. Name each captain `captain-01.png` to `captain-60.png`, after items 61 to 120 of group 11; the thumbnails and the combat portraits are cut from the same file. Name each ship `ship-001.png` to `ship-050.png` after its item in group 10; its thumbnails are built from the same file. Name each device `device-01.png` to `device-30.png`, after items 33 to 62 of group 12. Crew pictures are `crew-178-115.png` to `crew-178-117.png` and `crew-195-115.png` to `crew-195-117.png`, after their archive group and item. Each file must be a whole multiple of the original, from 2 to 8 times, with a transparent background. The inventory icons reuse the device art. The art appears only at the known Fleet Setup positions; anything the game draws elsewhere keeps the original, as does a missing or mismatched file.

Set `DW_UI_TRACE=1` to log detected artwork. To capture the first presented frame, including menus, use `DW_CAPTURE_FIRST=1` together with `DW_CAPTURE`. These options are for renderer diagnostics.

For an installation made before this feature, [update the renderer](#update-the-renderer) once.

## Model viewer

Run `./viewer.sh` from this folder or `./viewer.sh --game dominion-wars` from the RetroPrism folder. The native viewer reads the local USA 1.01 archive directly. It never launches the game process or exports meshes and textures. If the installation is missing, the script prepares it from the default disc location or `DW_BIN=/path/to/game.bin ./viewer.sh`. The first run builds the viewer and updates the renderer if necessary. Use `DW_GL33=1 ./viewer.sh` for OpenGL 3.3.

The catalog includes 15 planets and moons, counting the shattered planet, 31 ships and 12 stations, docks and platforms. The viewer reads original triangle indices, positions, normals, UVs and indexed textures, including the intact ship parts at the first level of detail. It uses the same RGB555 conversion, replacement PNG lookup and OpenGL texture sampling as the game. The camera, background and lighting are independent. L approximates the first mission's warm tint. The fleet damage preview runs independently of combat.

| Input | Action |
| --- | --- |
| Click a row or use arrows | Select a model |
| Tab | Switch between planets and the fleet |
| B or FX | Open the [effects viewer](#effects-viewer) |
| O | Show the original archive model at full width or return to the preview |
| X | Open or close [fleet damage](#fleet-damage) |
| M | Compare the original and subdivided hull with the same material. Use W to hide the edges. |
| J | Configure [hull geometry and indirect lighting](#sabre-hull) for the current fleet model |
| I / V | Open [Sabre lighting](#sabre-lighting) / see the ship from the bow |
| P | Open or close the [planet modules](#planet-modules) for Badland Moon and Earth |
| Left drag, right drag, wheel | Rotate, pan and zoom |
| R / W | Reset the camera / toggle wireframe |
| C / L | Toggle the original Badland Moon cloud layer on side B / switch preview lighting |
| A | Switch between full and split views. Drag the divider to compare the same surface. |
| 1 / 2 / 3 / 4 | Nearest, bilinear, trilinear or bicubic sampling |
| F1 / F2 | Directional sunlight with a day/night transition / atmospheric scattering and halo |
| F3 / F4 | Animated cloud density and shadows / water highlights on blue areas |
| F5 / F6 | Displace vertices from texture brightness / add procedural surface detail |
| F7 | Subdivide the mesh according to its projected size |
| − / + | Rotate the sun by 15 degrees |
| E / T | Collapse the effects panel / turn all seven effects on or off |
| G on the planet effects panel | Save the current filter, seven switches, sun angle and original cloud visibility for the next game launch |
| D on the planet effects panel | Clear the override, restore original clouds and return filter control to the game's F1 menu |
| Esc / F12 | Exit |

Side A always uses the original geometry and nearest sampling. Side B starts with the saved preset or bicubic sampling with all seven effects off. Click a switch or press its function key to change side B. The panel shows the original and subdivided surface triangle counts when they differ. Bicubic reconstructs enlarged pixels from a 4 × 4 neighborhood, then blends into trilinear filtering at distance. Mipmaps are computed on the GPU from the original texture. The process smooths block edges without adding source detail. Displacement and subdivision can also change the silhouette.

For a quick comparison, select Earth, press H to open the global planet effects, then press T with all effects off, then rotate the sun. On Badland Moon, try C to hide the original clouds while F3 animates the new layer. L, camera position, wireframe and the divider are preview controls. Water and elevation are estimates derived from the texture. Already painted clouds and shadows remain part of the surface.

The global effects panel has one preset for all catalog planets and moons. Previewing changes leaves the saved preset untouched. Older filter-only files remain valid. G and D write only `.local/dominion-wars-usa/planet-filter.conf`. The override follows original texture hashes even when a PNG replaces the image. It takes priority over F1 bilinear filtering for matching world draws. Fleet sampling filters are preview only. Each HD ship has a separate material preset. Other F1 effects remain independent.

To verify the catalog, run `./viewer.sh --check /tmp/retroprism` with a display available. The hidden window tests each available HD channel and the optional 4K and 1080p variants. Each ship selection starts with default hull and lighting previews during the check. The check cannot save profiles. It exercises selection, rotation, zoom, wireframe, lighting and filter comparisons. It checks each effect separately, verifies cloud motion and compares the original half and the fleet before and after toggling effects. It renders every model and writes PNG previews with the supplied prefix. Use an absolute prefix in an existing directory.

### Effects viewer

Use the **FX** tab or **B**. To start on a particular scene, run `./viewer.sh --badlands` or `./viewer.sh --shields` from the RetroPrism folder. Both comparisons work with `DW_GL33=1` and leave gameplay and saved settings unchanged.

- **1 · Badlands** compares a preview composed from the four local BOLT group 141 textures with animated plasma columns, turbulent cloud layers and horizon light. Both sides use the same preview camera. Use **← / →** to turn and **W / S** to fly forward or backward. **Space** freezes the plasma while the camera remains movable. **R** restores the starting view. The base scene illustrates the original layers without replaying the mission camera.
- **2 · Shield impact** plays the 11 local group 145 frames over the Sabre. The enhanced side adds a curved energy wave, a flash and a fading rim. Click inside the projected shield to move the strike. **F** switches between Federation and Dominion effects.

Drag the divider to compare both sides at the same instant. **A** toggles the full enhancement, **O** shows the base effect, **Space** pauses, **Enter** repeats the animation and **R** resets the split and strike location. **B** or **Esc** returns to the current model. The mission uses the same shader code. Use **F1 → page 2** in the game to enable each effect independently.

### Combat damage

The USA 1.01 adapter observes the local simulation once per frame. It identifies a ship by its entity slot and creation tick, tags its transformed vertex buffers before texture sorting and sends its projection to the renderer. A new contact effect must refer to a tracked projectile aimed at that ship. A decrease in the target's subsystem integrity must occur in the same observation interval. A shield-only hit, a muzzle flash or the **P** preview cannot create a scar on its own.

The adapter transforms the contact into ship coordinates. The renderer snaps it to the nearest submitted triangle, independently of mirrored UVs. Repeated hits deepen a crater. Heavy hits can breach the plate immediately. Each ship retains up to 24 scars, replacing the oldest at capacity. Offscreen contacts wait for the next visible mesh. Leaving combat clears this visual history. These projectile marks leave the collision mesh, save files and original damage stages alone.

This is a sampled event stream. Beam-only attacks, projectiles born and retired between observations and effects without a confirmed target can be missed. Concurrent hits share the observed damage amount. The hole is a shader cutout without modeled interiors. Use `DW_COMBAT_DAMAGE=0 ./launch.sh` to disable the marks or `DW_TRACE=1 ./launch.sh 2>battle.log` to inspect **Impact** and **Combat** lines. The CPU fallback uses the original damage graphics.

**Plasma hazards** use the same column positions and curved cores as the viewer. With **F1 → page 2 → Badlands HD** enabled, all active ships in the storm can take damage, including escorts and enemies outside the camera view. Exposure follows the ship center between simulation ticks. The core delivers up to 12 damage units per 60 simulation ticks before game modifiers and repairs. The outer wisps are harmless. Pausing stops exposure. The game drains both active shield banks before applying the remaining damage to the hull. A ship with shields switched off takes hull damage directly. Prolonged exposure can destroy a ship.

Run `DW_PLASMA_DAMAGE=0 ./launch.sh --hd-all` for the visual effect alone. The viewer and the CPU fallback never deal plasma damage. The `DW_COMBAT_DAMAGE` switch controls projectile marks separately. Use `DW_TRACE=1` to log the dose and remaining shields and hull per ship.

For installations predating plasma damage or renderer frame pacing, rebuild both the i386 adapter and the renderer. If either component lacks pacing support, the adapter keeps its original frame limiter. Older builds that lack plasma feedback keep the storm visual only. Builds without camera matrices also fall back to the original gas geometry. From the repository root, replace the image path below with the path to your verified disc. This temporary build preserves existing settings and materials.

```bash
set -e
stage=$(mktemp -d)
python3 ../retroprism-games/dominion-wars/prepare.py "/path/to/Dominion Wars.bin" "$stage/game"
install -m755 "$stage/game"/{renderer,model-viewer,dominion} .local/dominion-wars-usa/
./viewer.sh --game dominion-wars --bake-materials
```

### Fleet damage

Choose **Flota** with Tab, select a ship and press **X**. Start with an intact ship and click the hull on side B, or use **A** to work across the full viewport. Drag to rotate. Click the same spot again to break through the plate and widen the opening. The preview keeps up to 24 shots on the selected model. Marks stay attached when you rotate, pan or zoom. Use **Z** to undo the last shot and **D** to repair the whole model.

| Control | Action |
| --- | --- |
| Intacto / Leve / Grave / Crítico | Load an archive damage stage for the whole model. Intacto also clears shots. |
| 0–3 buttons on each section | Change just that section, including broken geometry where available |
| − / + | Decrease or increase all section stages by one step |
| F1 / F2 | Toggle scorching and exposed metal |
| F3 / F4 | Toggle glowing seams with selective bloom and sparks |
| E / T | Collapse the panel or toggle all four effects |
| A / O | Compare archive damage against enhanced damage or inspect the intact original |
| W | Inspect the underlying archive triangles without shader cuts or particles |

The damage page uses the local archive geometry and textures. It temporarily bypasses intact HD packs, ship lighting and hull subdivision. The left half shows the selected archive stages. The right half adds the shader effects and local impacts. A perforation cuts the visible surface in the shader and may reveal the far side of the hull. It does not create interior geometry. Changing the model clears local hits. The preview never writes damage to a game profile or changes combat.

### Planet modules

In the viewer, select **Badland Moon** or **Tierra** and press **P**. Press P again to return to the previous panel. These switches start off. No HD pack or 4K texture is required. The ordinary Moon (group 103) is a separate catalog entry.

| Key | Badland Moon | Earth |
| --- | --- | --- |
| F1 | Hapke regolith scattering | Cox–Munk ocean glint |
| F2 | Warm dust scattering | Rayleigh, Mie and ozone |
| F3 | Drifting volumetric dust | Volumetric clouds |
| F4 | Local terrain shadows | Local terrain shadows |
| F5 | Dust shadows | Cloud shadows |
| F6 | Warm diffuse bounce | Cool diffuse bounce |
| F7 | Simulated eclipse with penumbra | Simulated eclipse with penumbra |
| F8 | Albedo-based exposure and AgX | Albedo-based exposure and AgX |
| F9, 4.6 path | High dust from a compute volume | High cirrus from a compute volume |
| F10, 4.6 path | Hardware tessellation and relief | Hardware tessellation and relief |

Use **−/+** to move this world's sun in 15° steps. **T** toggles all available modules. **G** saves the current world's switches and sun for the next game launch. **D** resets this panel's available switches and angle. The viewer and game read `orbit-badland-moon.conf` and `orbit-earth.conf` in `.local/dominion-wars-usa/`. The 3.3 path ignores the two advanced switches and preserves their saved values. Save filters and cloud shell visibility on the global effects page and material choices on the HD page.

Use **O** to inspect the original archive model, textures and cloud shell at full width. It bypasses external PNGs, filtering, wireframe, materials and both sets of effects. Press O again to resume editing. The preview camera and illumination still belong to the viewer. **L** approximates the warm mission tint. **A** toggles the divider. The left side always uses the archive textures. The number 1 only changes the sampling filter on the preview side.

On Badland Moon or Earth, press **O** to enter the archive view and then **G** to use that world's original assets at the next game launch. This bypasses replacement PNGs, HD materials, the planet filter, per-draw enhancements and the new modules for that world. Badland Moon retains its original cloud shell even if C was disabled. The game still supplies the mission lighting and any full-frame post-processing. Press **D** in archive view to restore the saved enhancements without losing their settings. Saving or resetting the P panel also exits the in-game bypass. O alone never changes the game.

For a restrained preview, start with F1, F2, F4 and F6. F3 and F5 share a weather field but can be toggled independently. F7 moves an artificial occluder and may darken a region of the surface. F8 meters the texture independently of the frame. These are approximations for an orbital view. The game supplies no orbital ephemerides, terrain elevation survey or weather data.

### HD materials

The HD panel is available for all 15 planets and moons and every entry in the Fleet tab. On any planet or moon, H switches between the material controls and the global planet effects. The two panels store their settings separately. G applies the visible panel at the next game start. To use both, save each panel once. The game keeps its normal F1 menu.

| Material key | Action on side B |
| --- | --- |
| F1 | Switch the color map between the original and HD. Turning it off clears the 4K or 1080p selection. |
| F2 | Use tangent-space normals. |
| F3 | Vary roughness across the surface. |
| F4 | Enable mineral, cloud or metal reflections, or ocean highlights on Earth, Bajor and Cardassia. |
| F5 | Darken texture cavities with the AO map. |
| F6 | Use the height gradient for surface relief. |
| F7 | Enable emission from thermal fissures on Badland Moon, plasma on Storm Planet, night lights on ocean worlds or ship lights. Other built-in surfaces have no emissive layer. |
| T | Toggle all seven maps. |
| K | Switch between the 4K color map and the local HD color map. Other map switches stay unchanged. |
| U | Use the 1080p preset. Press U again to return to the local HD color map. |
| A / E | Toggle the comparison divider / collapse the panel. |
| G / D | Save the selected material / remove its override at the next launch. |

Each model has its own file in the private installation, named `material-<model>.conf`. To compare the two higher resolutions, press T from the default state and then K. Press G on the model you want to apply. Filters 1–4 control the legacy texture path. HD maps use trilinear mipmaps.

At 1920 × 1080 the game and viewer prefer prebuilt `diffuse-2k.png` files for 4K profiles and models without a profile. New models start with only the color map enabled. A saved local HD selection or disabled override stays as configured. Automatic selection requires every sheet of the model. The viewer uses the game's target size even when you resize its window. **K** previews the full 4K source. At 1080p a saved 4K profile still uses the smaller files when available. **U** selects 2K explicitly. Press **G** to save the current selection.

Run `./viewer.sh --bake-2k` to create missing 2048 × 2048 copies alongside the private 4K files, including `clouds-2k.png` for Badland Moon. This command runs without a display, verifies the exported pixels and skips existing files. It uses the same 2 × 2 box filter as the in-memory fallback. The 2K texture and its mipmaps use one quarter of the GPU memory of the 4K version. Direct loading avoids decoding the 4K source. If a selected 2K file is missing or invalid, the 1080p preset can still downsample the full source in memory. The baked local HD color map is independent.

The first viewer run builds local 2048 × 2048 packs from your archive. You can also run `./viewer.sh --bake-materials` without a display. The baker skips existing directories. The packs live under `.local/dominion-wars-usa/materials/`. Keep them private. The baked maps estimate material properties from color and procedural detail. Cloud cover, light placement and water boundaries are approximate.

To customize a pack, copy its directory to `mods/materials/<model>/` using the original directory name. Keep the original hash in `material.json`, version 1 and the square image size (256–4096). Supply matching PNGs named `diffuse`, `normal`, `roughness`, `metallic`, `ao`, `height` and `emission`. Earth, Bajor and Cardassia use the metallic channel as their ocean mask. The original draw controls alpha. A direct PNG in `mods/textures` takes priority over the entire pack.

For built-in fleet packs other than the Sabre, the viewer and renderer derive light masks from the original UV sheets on load. The Galaxy limits illuminated windows to the outer saucer rows and keeps the bridge plating and registry stripe dark. Active lighting channels replace their F7 emission to prevent double lighting. Existing local packs work without rebaking. Custom material packs under `DW_MODS` keep their own emission maps.

Optional 4096 × 4096 color maps live outside the checkout. Set `DW_MATERIALS_4K` to a directory containing `<model>/diffuse-4k.png` for any pack directory. The default directory is `../retroprism-materials/dominion-wars` relative to the repository root. The other six maps stay at the pack resolution. Fleet models other than the Sabre can also generate a 4096 × 4096 color texture in memory from a 2048 × 2048 pack, with brushed surface detail. The viewer marks this in-memory enlargement with **4K ↑**. It preserves the original layout and creates no 4K file. External 4K files take priority. Invalid external maps fall back to the HD color map. Avoid committing any texture generated from the original game.

Each world has one surface atlas. Install optional color maps in the following private directories, using the same filenames as the fleet. The renderer loads material maps for the additional worlds when the mission uploads the corresponding archive texture.

| World | Pack directory |
| --- | --- |
| Badland Moon | `badland-moon` |
| Earth, Moon, Mars | `earth`, `luna`, `mars` |
| Bajor, Cardassia, AR-588 | `bajor`, `cardassia`, `ar-588` |
| Storm Planet | `storm-planet` |
| Gas Planet A, B, C | `gas-planet-a`, `gas-planet-b`, `gas-planet-c` |
| Brown, Green, Purple Planet | `brown-planet`, `green-planet`, `purple-planet` |
| Debris Planet | `debris-planet`, `debris-planet-core` |

The Debris Planet keeps its broken mesh. It never becomes a smooth globe. The renderer uploads each fleet pack when the game first draws that ship and releases packs that have been out of view for 20 seconds once more than 16 are loaded.

Badland Moon appears in the first mission. K also selects the optional grayscale `badland-moon/clouds-4k.png` at 4096 × 4096. U uses its 2048 × 2048 counterpart as well. C controls the separate cloud layer and G saves its visibility from the HD or global effects panel. Without the optional map the original clouds remain available. The animated F3 clouds on the planet effects panel are independent. F7 on the material panel adds a procedural amber glow to some dark basins. Disable it for a cooler surface.

### Fleet profiles

Select a ship with **Tab** and the arrow keys. Use **T** to toggle the current page, **K** for 4K or **U** for 1080p on the material page and **G** to save each page individually. **I** opens lighting and **J** opens hull geometry. **V** frames the bow. Each ship uses separate `material-<model>.conf`, `lighting-<model>.conf` and `hull-<model>.conf` files. Use **D** to reset the current page.

| Ship | Model key | Additional material directory |
| --- | --- | --- |
| Sabre | `sabre` | — |
| Defiant | `defiant` | `defiant-a` |
| Akira | `akira` | `akira-a` |
| Hideki | `hideki` | `hideki-panels` |
| Federation freighter | `freighter` | — |
| Achilles | `achilles` | `achilles-a` |
| Galaxy | `galaxy` | `galaxy-b`, `galaxy-panels` |
| Deep Space Nine | `ds9` | `ds9a` |
| Galor | `galor` | `galor-b`, `galor-a`, `galor-panels` |
| B’rel | `brel` | — |
| Vor’cha | `vorcha` | `vorcha-panels` |
| Negh’Var | `neghvar` | — |
| Jem’Hadar Warship | `jemhadar-warship` | — |
| Jem’Hadar Fighter | `jemhadar-fighter` | — |
| Jem’Hadar Strike | `jemhadar-strike` | — |
| Steamrunner | `steamrunner` | — |
| Super Carrier, Super Cruiser | `super-carrier`, `super-cruiser` | `super-carrier-b` |
| Hutet, Tonga, Norin | `hutet`, `tonga`, `norin` | `hutet-b`, `tonga-panels`, `norin-panels` |
| K’t’inga, K’Vort’cha | `ktinga`, `kvort` | `kvort-panels` |
| D’deridex, Raider, Marauder, Breen | `deridex`, `raider`, `marauder`, `breen` | — |
| Cardassian and Klingon freighters | `cardassian-freighter`, `klingon-freighter` | — |
| Bajoran assault vessel, Oberth | `bajoran-assault`, `oberth` | `oberth-panels` |
| Starbase, fleet and Klingon docks | `starbase`, `fleet-dock`, `klingon-dock` | `starbase-b` |
| Cardassian, Dominion and Federation sensor arrays | `cardassian-array`, `dominion-array`, `sensor-array` | — |
| Weapon, Federation and Klingon platforms | `weapon-platform`, `federation-platform`, `klingon-platform` | — |
| Asteroid platform, ketracel plant | `asteroid-platform`, `ketracel-base` | `ketracel-base-asteroid` |

The Keldon shares the four sheets and the profiles of the Galor. The game applies the HD maps to its own hull without extra subdivision.

### Space backdrops

With `--hd-all`, the 26 skies and distant scenes use 49 HD textures. Star fields and star glows are redrawn from the original pixels. The 26 painted textures, such as nebulas, distant planets and debris, need private art named `<texture>.png` in `retroprism-materials/dominion-wars/backdrops/`, next to the ship maps. A missing file keeps the original, and a texture override in `mods/` takes precedence.

### Material profiles

One profile controls every sheet of a model. The viewer builds seven 2048 × 2048 maps per sheet from the local archive. The Galor uses four 128 × 128 sources. Their UV layout and alpha stay aligned with the original geometry. UV masks select the luminous regions of each model. The Hideki has warm engine lighting. The Sabre examples below also describe how to adjust the other ships. Direct texture replacements take precedence.

### Sabre lighting

Run `./viewer.sh`, select **Fleet → Sabre** (Tab from the planet list) and press **I**. **V** sets a forward three-quarter view of both Bussard collectors. **A** switches between the comparison and the full preview. Use **O** to inspect the original archive model with all enhancements bypassed. Wireframe also suppresses these lights.

| Key | Effect |
| --- | --- |
| F1 | Animate the red plasma and lens highlights in the two Bussard collectors |
| F2 | Animate the blue warp grilles with a bright core and fine ribs |
| F3 | Light groups of windows with stable warm and cool colors |
| F4 | Add a soft halo around the selected emitter classes |
| T / E | Toggle all four switches / collapse the panel |
| G / D | Save Sabre lighting for the next game launch / reset this lighting profile |

Click a row's label to toggle it. Its **−** and **+** buttons enable that effect and adjust intensity in ten percentage point steps from 10% to 200%. Turning an effect off preserves its intensity. F4 by itself uses all three original light regions. With F1–F3 enabled individually, F4 follows the selected regions. The global graphics menu's bloom switch is independent.

These settings start off and live in `.local/dominion-wars-usa/lighting-sabre.conf`. Each line contains the effect name, enabled flag and percentage. Press I again to return to the material controls. Saving either page leaves the other page's settings intact. The lighting works with the stock texture, HD materials and the optional external 4K diffuse. A direct PNG replacement must preserve the atlas layout and emitter colors for the masks to line up. The effect uses the original mesh and does not add geometry.

### Sabre hull

The same hull controls work on every ship and station. In the fleet tab, **M** opens a split preview with subdivision and smooth normals enabled at the current model's settings. Orange edges show the original triangles and cyan edges show the refined surface. Both sides share the same filter, material and camera. Dedicated ship lights and bloom pause during this comparison. Press **W** to see the surface without edges, drag the divider or use the arrow keys to compare another model. **M** again leaves comparison mode. Changes stay in the preview until you press **G**.

Subdivision multiplies the original triangle count by 4, 16 or 64. The default level 2 takes the Defiant from 344 to 5,504 triangles and the Galaxy from 601 to 9,616. With `--hd-all`, level 3 raises those counts to 22,016 and 38,464 respectively. Bend limits scale with the model and the available space on both sides of each edge. Corner angles weight the smoothed normals. Hard edges, open boundaries and UV seams retain their original layout.

Start `./viewer.sh`, select Sabre in the fleet, then press **J** for **Casco 3D**. **V** frames the bow, **W** shows the mesh, **A** switches between the divider and the full preview, and **O** displays the unmodified archive model. The left side of the comparison always keeps the 392 original triangles.

| Key | Effect | Adjustment |
| --- | --- | --- |
| F1 | Curve and subdivide smooth regions while retaining hard edges | Levels 1, 2 and 3 produce 1,568, 6,272 and 25,088 triangles |
| F2 | Smooth normals and shape the highlights | 10–200% |
| F3 | Approximate diffuse bounce, ambient fill and contact shading | 10–200% |
| F4 | Reflect colored light from collectors, warp grilles and windows onto nearby panels | 10–200% |

Click **−** or **+** on a row to adjust and enable it. **T** toggles all four modules. **G** saves the hull for the next game launch. **D** restores the default hull settings. The four switches start off, with level 2 selected for F1. The private file `.local/dominion-wars-usa/hull-sabre.conf` is independent of both lighting and HD materials. A faint contribution from the original luminous paint remains available with F4 alone. Enable the corresponding sources on the I page to control their power. Save each changed page separately.

The viewer and the game share the OpenGL 3.3 implementation. Geometry is derived from the local intact model and retains its UV layout. A direct texture replacement should preserve the same layout. The renderer keeps the game's own mesh when it cannot verify the projected geometry, including incomplete draws and unsupported damage or detail variants. The indirect light is an approximation based on the hull itself. Other moving ships do not cast indirect light onto it.

## Controls

| Key | Action |
| --- | --- |
| F1 | Open or close the graphics menu. The simulation keeps running. |
| ↑ / ↓ | Select a module. |
| ← / → | Switch between the two graphics pages and the interface page. |
| Enter | Toggle the selected module. |
| T | Enable all 17 modules. If all are enabled, turn them off. |
| P | Preview an impact when dynamic lighting, shields or particles are enabled. Press P again or close the menu to stop. |
| Esc | Open the original mission pause menu or resume play. When the F1 graphics menu is open, Esc closes it first. |
| F2 | Toggle the full telemetry panel. |
| F3 | Toggle the FPS counter. |
| F4 | Open or close the mission panel in a `--dev` session. |
| F12 | Quit the game. |

### Graphics

Open **F1**, press **→** for page 2 and use **↑ / ↓** and **Enter** to toggle each module. The existing `nebula` and `shields` keys keep their saved values. Both effects work with `DW_GL33=1` and are included in `--hd-all`.

- **Badlands HD** identifies the storm from the cloud deck in group 141, which the campaign draws only in the first mission of each side. Other missions keep their original sky, and any local gas clouds from the same group stay where the game places them. The main camera's view and projection matrices place the cloud decks and plasma columns in world space. Each column has a fixed position and a swirling interior. Moving past one changes its apparent size and direction. The renderer clips the volume against opaque scene depth and leaves the HUD portrait alone. Ships crossing a column can take [plasma damage](#combat-damage).
- **HD shield impacts** uses the game's group 145 shield frames to select the faction color and time the wave. The renderer reconstructs the projected shield from its UV axes and subdivides the original 256 triangles into 4,096. The wave starts in the upper forward part of the shield because the draw command supplies no exact contact point. Unrecognized meshes, replacement textures and HUD portraits keep their normal rendering.
- Press **P** with shields enabled to preview a repeating impact on the largest visible tagged ship. With no ship in view, the preview uses the center of the world view. Press **P** again or close F1 to stop. This preview leaves the simulation and hull damage unchanged.

Both OpenGL 3.3 and 4.6 support all 17 modules. The first launch starts with all modules off. Enter and T immediately save your selection for this game, including modules waiting for an event. Both renderers and the Sabre texture test share the same settings. The menu shows **Saved** after a successful write or **Not saved** if the changes only apply to this session.

The profile stores one switch per line in `$XDG_CONFIG_HOME/retroprism/dominion-wars/modules.conf`, falling back to `~/.config/retroprism/dominion-wars/modules.conf`. To reset all modules, close the game and remove that file. The impact preview and telemetry modes remain temporary. `DW_DETAIL=1` enables texture detail on top of the saved selection. It only becomes part of the file if you change a module.

The menu distinguishes a disabled module, a module waiting for compatible geometry or an event, and a module applied to the current frame.

**Page 1** offers texture detail, bilinear filtering, fill light, contrast, saturation, GGX metal, normal mapping and FXAA. The first seven affect depth-tested triangles in the main view, excluding additive passes. The shader reconstructs face normals in screen space and derives surface relief from texture brightness. FXAA smooths edges before HUD composition.

**Page 2** offers contrast-adaptive sharpening (CAS), selective bloom, HDR tone mapping, dynamic lighting, screen-space ambient occlusion (SSAO), Badlands HD, shield impacts and HD combat effects. The renderer processes an RGBA16F scene and produces SDR output. Bloom and dynamic lighting use additive draws. The nebula shader integrates procedural gas density in the distance.

**HD combat effects** (saved as `particles`) adds GPU sparks and redraws the game's small additive sprites at display resolution: hull and ship explosions, plasma leaks and fire, muzzle flashes, torpedoes, electrical discharges and beams. The renderer recognizes them from groups 146–159 of the local archive. The original frames keep their shape, color and timing, and the shader adds fire, wisps and energy flow that fade out with distance. PNG overrides take priority.

Sparks and local flashes still use an estimate based on additive sprites overlapping solid triangles at similar depths. Shield rendering runs independently of the hull damage setting and uses the original game animation when the F1 module is off.

**Page 3** offers [HUD HD Classic](#hd-interface-and-text) while the HD interface is enabled. It shows as applied when a reconstructed mission sprite is actually drawn.

### Telemetry and launch options

Dominion Wars targets 60 FPS at 1920 × 1080. The renderer submits the frame, lets the GPU work during the wait and schedules the buffer swap on a steady 60 Hz timeline. After a long stall it resets the deadline to avoid a burst of short frames. This keeps the selected resolution, materials, effects and hull geometry intact. The HD radar and tactical wheel take some extra preparation at startup to reduce the pause when the mission opens.

Use `DW_STATS=full ./launch.sh --game dominion-wars --hd-all` from the RetroPrism folder to check frame times. F2 and F3 replace each other. Both start hidden by default. The graph shows up to 120 intervals between completed buffer swaps with a 16.7 ms reference line. P95 is the 95th percentile of frame times. GPU and CPU submission timings cover game rendering before the overlays. Presentation time measures the buffer swap.

CPU and RAM figures cover the system. GPU load and VRAM cover the whole device. RetroPrism samples hardware every half second using NVML on NVIDIA or sysfs on AMD when it can identify a single GPU from the active vendor. A dash indicates a pending sample or unavailable sensor.

| Example | Effect |
| --- | --- |
| `DW_GL33=1 ./launch.sh` | Limit the renderer to OpenGL 3.3. |
| `DW_HUD_HD=0 ./launch.sh` | Use the original sprites and text sampling. |
| `DW_DETAIL=1 ./launch.sh` | Start with texture detail enabled. |
| `DW_STATS=full ./launch.sh` | Show full telemetry at launch. |
| `DW_STATS=fps ./launch.sh` | Show only the FPS counter at launch. |
| `./launch.sh --lang es` | Show the F1–F4 panels in Spanish. Use `en` for English. |
| `DW_VOLUME=0 ./launch.sh` | Mute audio. |
| `DW_VIDEO=0 ./launch.sh` | Skip Bink movies and go straight to the menus. |
| `DW_VIDEO_HD=/path/to/videos` | Load optional HD movie remasters (`<name>.mp4`, `.mkv` or `.webm`; defaults to `.local/dominion-wars-usa/video-hd/`). |

Without `--lang`, the panels follow `RETROPRISM_LANG` and then the system locale (`LC_ALL`, `LC_MESSAGES`, `LANG`). Any other language uses English. Saved settings and log lines stay the same in every language.

## Custom textures

1. Run `DW_INVENTORY=1 ./launch.sh 2>inventory.log`, enter the mission and quit normally. The `TEXTURE` lines list observed keys without exporting images. See [first mission textures](mission-1-textures.csv) for the initial inventory.
2. To replace the Sabre hull, create a PNG with the same filename as the sample in [sabre-test/textures](sabre-test/textures). Put it in `mods/textures/`. Match the original UV layout and aspect ratio. Keep both dimensions at least as large as the original and at most 4096 pixels. Use binary alpha for cutouts. Every draw sharing the texture will change.
3. Restart `./launch.sh`. A `REPLACED` line confirms success. An `IGNORED` line means the renderer kept the original because the PNG was invalid. Remove your PNG and restart to disable it.

Each key has the form `widthxheight-SHA256.png` with a lowercase x and the original dimensions. The hash covers top-to-bottom RGBA8 bytes after RGB555 or RGB565 conversion and color key transparency. The inventory excludes the menu screen and text layer. To load another trusted pack, set `DW_MODS=/path/to/pack` and place its PNGs in the pack's `textures/` directory.

## Update the renderer

For frame pacing, follow the [full adapter rebuild instructions](#combat-damage). To update only the renderer in an existing installation, close the game and run these commands from the **RetroPrism folder**.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRETROPRISM_GAME_DIRS=../retroprism-games/dominion-wars
cmake --build build --target renderer -j4
install -m755 build/renderer .local/dominion-wars-usa/renderer
```
