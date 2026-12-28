# RetroPrism games

The game modules for [RetroPrism](https://github.com/OpenTrek/retroprism), one folder each. The engine knows none of them by name.

| Game | Release | State | In the catalog |
| --- | --- | --- | --- |
| [Star Trek: Deep Space Nine – Dominion Wars](dominion-wars/) | USA 1.01 | Supported | Yes |
| [Star Trek: Legacy](star-trek-legacy/) | USA 1.0 | Experimental | No, it still has to be compiled |

**No game is included.** Each module works with an image of your own disc.

## Use

Clone both repositories side by side. RetroPrism finds this one by itself.

```bash
git clone https://github.com/OpenTrek/retroprism.git
git clone https://github.com/OpenTrek/retroprism-games.git
cd retroprism
./launch.sh --list
```

The ship models are stored with [Git LFS](https://git-lfs.com). Install it before cloning if you want the replacement hulls of Dominion Wars. If you don't, prefix the clone with `GIT_LFS_SKIP_SMUDGE=1`: everything else works without them.

If the folders are not neighbours, set `RETROPRISM_GAMES` to this one. To run a script inside a game folder directly, set `RETROPRISM_ENGINE` to the engine.

## Add a game

Create one folder that follows the [module contract](https://github.com/OpenTrek/retroprism/blob/main/docs/architecture.md#game-modules). It does not need a repository of its own or any change to the engine. The [demo module](https://github.com/OpenTrek/retroprism/tree/main/tests/fixtures/demo-game) is the smallest one that works.

- Never include files from another game. Code that two games need belongs in the engine.
- Keep disc images, game binaries and extracted files out. Store models and other large files with Git LFS.
- Write the engine commit your game is built with in `engine.commit`, and change it only after checking the game with the new one.

```bash
./check.sh dominion-wars
```

`check.sh` takes that commit from the engine beside this folder, or from `RETROPRISM_ENGINE`, compiles the game with it and runs the tests that need no disc. It ignores uncommitted engine changes. Without a name it checks every game. Extra options for CTest go in `CTEST_ARGS`; without a display, for example, use `CTEST_ARGS="-E modules|hud|combat"`. Legacy also needs [MojoShader](star-trek-legacy/README.md).

## Publish a game

A game with a `package.sh` can be added from the launcher, without a checkout or a compiler. To publish a change, raise `version` in its `profile.json` and merge it into `main`. The [workflow](.github/workflows/publish.yml) runs `publish.sh`, which builds only the versions that are not in the catalog, creates one release for each and updates the catalog. A published version never changes. The catalog itself is made with the engine commit in the `engine.commit` beside this file.

```bash
./package.sh /tmp/packages dominion-wars   # the same package, to try it first; needs podman or docker
```

`package.sh` receives an empty folder and fills it with what players need, compiled programs included. Take [the one of Dominion Wars](dominion-wars/package.sh) as an example. Texts for the launcher go in `profile.json`, in English, with other languages in `translations`.

## License

The code is free software under the [GNU General Public License, version 3 or later](LICENSE). The license does not cover the original games, their files or designs. This is an unofficial fan project, not affiliated with or endorsed by any rights holder.
