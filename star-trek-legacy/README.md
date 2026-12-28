# Star Trek: Legacy on RetroPrism

This experimental profile runs the original **PC USA retail 1.0** executable on Linux x86-64 with i386 support. It runs the original campaign and local skirmishes without Wine or Proton.

Tested with **Those in Need** through the opening sequence, objectives, tutorial, flight and tactical map. Also tested a four-player **Death Match** on Ajilon against the AI. The adapter loads the retail scripts for all 15 campaign missions. Later campaign progression and restoring an actual autosave still need verification. Multiplayer, Bink videos and some off-screen effects are unsupported. The 3D introduction in the first mission is rendered by the game engine.

## Launch

Run these commands from the repository root. Supply your own disc on first launch.

```bash
./launch.sh --game star-trek-legacy "/path/to/Star-Trek-Legacy_Win_EN_ISO-Version.iso"
./launch.sh --game star-trek-legacy
```

The second command also detects the ISO in a sibling `Star Trek Legacy` directory on first launch. A ZIP containing one matching ISO works as well. The verified ISO is 2,381,676,544 bytes with SHA-256 `70d6c4d4665b7651530e4e567c5f25dc6b98ceb10dfff9ee2db85bf7a8b97d02`. Other full releases need separate verification.

For native 1920 × 1080 rendering, run `./launch.sh --game star-trek-legacy --1080p`. On a matching desktop the game uses borderless fullscreen. Without this flag the usual 1024 × 768 launch stays available. The retail game centers its 4:3 menus within the widescreen view. The flag also works with `--check`, `--check-mission` and `--trace`. Scripted clicks use the same 1024 × 768 reference coordinates in both modes.

The experimental marker keeps `./launch.sh` and `./viewer.sh` pointed at Dominion Wars when it is the only stable profile. Legacy has no model viewer.

### Requirements

- Linux x86-64 with i386 execution, SSE2, glibc 2.34 or later, and a display with an OpenGL 4.5+ compatibility profile and S3TC texture compression. Tested on Linux Mint 22.3 with a GTX 1070 and OpenGL 4.6.
- Bash, Python 3.11+, GCC with 32-bit code generation, binutils, amd64 glibc headers and i386 libc, libm and libgcc. The build uses the Debian/Ubuntu multiarch layout.
- CMake 3.22+, a C++17 compiler, pkg-config, SDL2, MojoShader (libmojoshader-dev), OpenGL, Cairo, libpng and OpenSSL development packages.
- For extraction, `cabextract` and `msiinfo` (msitools). A private msitools installation under `.local/star-trek-legacy-usa/tools/usr` is also detected. Allow 6 GiB of free space for preparation.

## Diagnostics

```bash
../retroprism-games/star-trek-legacy/run.sh --inspect "/path/to/game.iso"
../retroprism-games/star-trek-legacy/run.sh --prepare "/path/to/game.iso"
./launch.sh --game star-trek-legacy --check
./launch.sh --game star-trek-legacy --check-mission
./launch.sh --game star-trek-legacy --trace
```

- `--inspect` reports ISO directory coverage. The SHA-256 check happens during preparation.
- `--prepare` reads the MSI tables, joins the two cabinets and verifies every extracted file size. It publishes the private installation only after checking the executable. The known 1,074,374,956-byte incomplete dump can be inventoried separately under `partial/`. It cannot launch the menu.
- `--check` runs the original executable in a hidden window. It injects mouse movement and clicks at the renderer input boundary, checks button rows on all three screens and exits. A display and GPU are required.
- `--check-mission` starts a new campaign, skips the in-engine introduction, checks the objectives and flight views and switches to the tactical map and back. It verifies shader drawing, script loading, a voice asset request and a nonzero mixer signal. Inspect `mission-check.log`, `objectives.png`, `flight.png` and `tactical.png` in the private installation. Checks never access persistent saves.
- `--trace` runs the menu check and logs initialization, file access, input and graphics diagnostics. Set `STL_VERBOSE=1` for individual calls. The diagnostic session times out after 180 seconds. To replay an input sequence, use e.g. `--trace --route "512,409 767,649 831,650 0,0 0,0 0,0"` for Ajilon. Each pair clicks a pixel, waits at the screen center (`0,0`), or presses a virtual key (`-32,0` for Space). For keys, a positive second number holds the key for that many frames, up to 56.

The private `.local/star-trek-legacy-usa/retail/` directory contains `game/`, `build/`, `inventory.csv`, `imports.csv`, `trace.log` and the check captures `menu.png`, `options.png` and `return.png`. Keep these local. The source ISO is opened read-only.

## Controls

Use **Campaign → Start Campaign**. Space skips the initial in-engine sequence. Read the objective and select Close when enabled. For a local match, choose Skirmish, Engage and then Engage again.

- Use the mouse to look around, Enter to follow your ship and W/A/S/D to steer.
- Use the equals and minus keys for thrust, Backspace to stop and Q for warp.
- F selects a target. Left and right mouse buttons fire primary and secondary weapons.
- Tab opens the tactical map, Escape pauses and F12 exits the host immediately. Use the in-game menus to finish a session normally.
- `STL_VOLUME=35 ./launch.sh --game star-trek-legacy` adjusts master volume from the default 55 percent. Add `--silent` to disable sound.

The adapter redirects `STLSave` files ending in `.sav` and `.set` to `retail/saves/`. Other writes during startup are temporary. Back up saves before testing the experimental profile.

## Implementation

The loader verifies the executable and four DLLs plus 19 pairs of mission scripts and rules before mapping their PE32 sections. It resolves imports against local exports and Linux handlers. A trap records the first unsupported symbol and the caller address. The import report describes bindings, including partial implementations. It does not measure behavioral coverage.

The i386 host supplies a limited Win32 runtime for this release. It routes thread messages, mouse and keyboard input to the game. The process uses a private file catalog with Windows-style paths. It exposes the original WAV and OGG files, implements read-only MMIO and connects DirectSound to the RetroPrism PCM mixer and SDL2. Spatial sound uses distance attenuation and stereo panning. Windows code runs directly with the current user's privileges. Use trusted media only.

A 64-bit SDL2 process receives Direct3D 9 geometry, shader bytecode, constants, textures and render state through a local socket. It uses MojoShader for the original 3D shaders and a separate OpenGL shader for menu and HUD geometry. The renderer requests a compatibility context from `RetroPrism::visual`. The other profiles keep their core contexts.

Build the renderer separately with `-DRETROPRISM_GAME_DIRS=../retroprism-games/star-trek-legacy` and target `legacy-renderer`. CMake also searches `star-trek-legacy-usa/tools/usr` in `RETROPRISM_HOME`, or in `.local/`, for MojoShader. Run disc-free tests with `python3 -B ../retroprism-games/star-trek-legacy/test_profile.py` or build with `-DRETROPRISM_TESTS=ON` and run CTest.
