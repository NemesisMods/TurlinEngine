# Turlin Engine

By sXe_Wolverine on Discord. Packaged for release by EsotericEngineer.

A mod loader for **Xbox Recomp (15Cyber)**, [15Cyber's Windows port](https://github.com/15Cyber/marvel-nemesis-recomp) of Marvel Nemesis: Rise of the Imperfects. It adds:

- a 15 x 3 character select screen (27 new slots) and a 2 x 12 stage select screen (17 new slots);
- the abilities ImperfectLab characters use (Z button actions, gun, laser beam, damage stages, own sound banks and more);
- a 256 MB memory upgrade.

Characters come from [Lab Builder](https://nemesismods.com/#builder). Players install the engine once from [Releases](https://github.com/NemesisMods/TurlinEngine/releases); `release/README.txt` (shipped in the zip) has the steps.

No game code is in this repository or its releases. The installer generates and compiles everything game-specific on the player's PC, from the code the port prepared from their own copy, with the compiler the port ships.

## Layout

| Path | What |
|---|---|
| `engine/` | `roster_ext.cpp` (the engine, compiled into `MarvelNemesis.dll` on the player's PC), `exe_sites.json` (byte patterns for the memory upgrade), the `kernel32` import library |
| `installer/turlin_install.js` | The installer: generates overrides from the port's recompiled code, compiles and links the DLL, patches the exe, builds the menus |
| `installer/menus/` | The select and venue screens, built from the player's own game files. Uses the Xbox formats in [`@nemesismods/imperfectlab-core`](https://github.com/Esoteric-Engineer/ImperfectLab) |
| `release/` | The `.bat` files and player README that go at the top of the zip |

## Develop

```sh
npm install
npm run lint && npm run typecheck && npm test
npm run pack        # dist/TurlinEngine_V<version>.zip
```

`npm run build` bundles `installer/menus/` into one `menus.cjs`, so players need only Node.js. `IMPERFECTLAB_XBOX=<path to the Xbox .iso>` turns on the test that builds the menus from the disc.

## Release

Bump `version` in `package.json` (and the `roster extension v<N>` log line in `roster_ext.cpp` when the engine changes), then push a `v<version>` tag. The release workflow tests, packs and attaches the zip. Lab Builder's `ENGINE_VERSION` says which roster extension it needs.

```sh
git checkout main && git pull       # after the version bump is merged
git tag v<version>                  # the version in package.json
git push origin v<version>          # starts the release workflow
```

## Stage files

`mods\Stages\<name>.stage` holds a `clashMP.nsc` `MISSION ... ENDMISSION` block, plus:

- `TEXT`: the venue-screen name;
- `PREVIEW` and `LOADPIC`: `.big` picture movies;
- `THUMB`: an `.xtile` (`'XTL1'` + two 128 x 128 tiles, each a 256-colour BGRA palette with Morton-swizzled indices).

The files they name sit next to it. An optional `<name>.nsa` adds the stage's own materials. The DLL reads them at every start (`stage_init`). The installer keeps the player's own mission list and default pictures in `turlin_backup\`.