# Turlin Engine

By sXe_Wolverine on Discord. Packaged for release by EsotericEngineer.

A mod loader for **Xbox Recomp (15Cyber)**, [15Cyber's Windows port](https://github.com/15Cyber/marvel-nemesis-recomp) of Marvel Nemesis: Rise of the Imperfects. It adds:

- a 15 x 3 character select screen (27 new slots) and a 2 x 12 stage select screen (17 new slots);
- the abilities ImperfectLab characters use (Z button actions, gun, laser beam, damage stages, own sound banks and more);
- arena features: stage objects held up by supports, wall cut-away, candle and fire light, HUD overlays;
- hooks for add-ons (MK9 blood, chairs) that bring their own files;
- a 256 MB memory upgrade.

Characters come from [Lab Builder](https://nemesismods.com/#builder). Players install the engine once from [Releases](https://github.com/NemesisMods/TurlinEngine/releases); `release/README.txt` (shipped in the zip) has the steps.

No game code or game assets (this game's or any other's) are in this repository or its releases. The installer generates and compiles everything game-specific on the player's PC, from the code the port prepared from their own copy, with the compiler the port ships.

## Layout

| Path | What |
|---|---|
| `engine/` | `roster_ext.cpp` (the engine, compiled into `MarvelNemesis.dll` on the player's PC), `exe_sites.json` (byte patterns for the memory upgrade), the `kernel32` import library |
| `installer/turlin_install.js` | The installer: generates overrides from the port's recompiled code, compiles and links the DLL, patches the exe, builds the menus |
| `installer/shaders/` | The cel shading programs and their assembler. The installer writes them to `mods\Shaders\cel*` |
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

The files they name sit next to it. The DLL reads them at every start (`stage_init`). The installer keeps the player's own mission list and default pictures in `turlin_backup\`.

An optional `<name>.nsa` adds the stage's own materials, with these extra lines:

- `lightstyle 10` .. `lightstyle 15`: the material flickers like fire;
- `;turlin supports <breaks> <support> <metres>`: the held object breaks when its support is moved, tipped, broken or gone;
- `;turlin wallcut <outer box> <inner box> <reach>`: leaves the outside of a building's walls out of a view that looks through them at a fighter;
- `;turlin frames`: flipbook materials.

`<name>_overlayENG.xsh` brings the stage's own HUD pictures; they are joined into `mods\HUD\hudENG.2.xsh` at every start. Stage objects named `turlight_<kind>_` (candle, dust, haze) get a small light.

## Character files

Lab Builder writes these next to `mods\characters\<internal>.character`. Each is optional.

| File | Lines |
|---|---|
| `.character` | `TINT <rgb> [<mult> <add>]`: the select screen's background color behind the character. `BLOOD <0-7> [<0-7>]`: blood color with the blood add-on (0 red, 1 green, 2 orange, 3 dark blue, 4 dark red, 5 none, 6 bright green, 7 purple), then the alternate costume's |
| `.blood` | up to 16 lines `<effect> <copy> <alternate costume's copy>`: the character's own copies (in its `.nfx`) of the game's blood effects, started in their place while it is hit or finished. Used only without the blood add-on |
| `_voice.ima` | not lines: the character's own selection sound, up to 10 seconds: `VOC1`, u32 samples, u32 rate (up to 36000), mono Xbox IMA blocks. At every start the engine adds it to the menus' sound bank, `mods\Sounds\SFX_FE.abk`. It replaces a `VOICE` line |
| `gun.bin` | not lines: ImperfectLab's gun table, 0x120 bytes a character. Byte 0x11C is the muzzle flash's launch-effect index: a ground shot starts PLAYER field 94 + it at the muzzle (0 = field 94) |
| `.burst` | `pellets <1-16>`, `spread <0-45>`, `cooldown`, `reload` (upper-body reload after a burst), `superthrow`, `grenade <bone>`, `cutscene` (gun in hand during cutscenes) |
| `.gunprop` | the super throw's own gun (its marker-5 shot flies straight out; without a `.gunprop`, a marker-5 launch is left to the game): `hand`, `aim` (9 numbers), `holster <bone>` + 12 numbers, `bone <n> <x y z>`, `also <motion>`, `alsohand <motion> <hand>` + 12 numbers, `window` |
| `.props` | `prop <bone> <hand> <motion> <anchor> <bind xyz>` + 12 numbers (up to 32: in the hand for one move, holstered otherwise), `strap <bone> <low bone> <top xyz> <bottom xyz>`, `grip <bone> <motion>` + 12 numbers, `pull <forearm bone> <hand index> <motions> <bone or -1>` (a stretched ranged pickup: the hand, attachment kind 0x15, goes to the object; motions 1 `WirePull` + 2 `WirePullFly`, and + 4 and + 8 for those that leave the last bone, a club that isn't in the hand, where it is), `nowallup`, `walldive <m>`, `fuse <ms>`, up to 4 `pierce <projectile>`, `throwshot <health>`, `throwshotangle <degrees>`. ImperfectLab's shot from a prop needs no file: its moves pick PLAYER field 178 with event 0x4E 89 and put their own pick back with 90 |
| `.grenade` | ImperfectLab's grenade, any character: `bone <n>` (shown in the hand only during a throw), `fuse <ms>`, up to 8 `throw <motion> <ms>` (the move and when it lets go). A throw picks PLAYER field 177 (event 0x4E 88); the grenade explodes upright on any hit or its fuse |

## Add-ons

Content that isn't part of a character or a stage, such as other games' effects or animations, comes as an add-on, never in this repository or the engine. Arena Lab packs it as `.imperfectaddon`; Lab Builder installs it. The engine only looks for these files in `mods\`:

| Add-on | Files |
|---|---|
| Blood | `turlin_blood.nfx` (replaces and adds the game's blood effects), `characters\zz_turlin_*.nsa`. Without it the game's own blood is used, in a character's own color if it has a `.blood` |
| Chairs | `turlin_chairkit.bin`, `turlin_chairkick.bin`, `turlin_chairpick_{male,female,brute}.nad`, `turlin_chairkick_{male,female,brute}_{attacker,victim}.nad`, optional `turlin_chairkit.txt` (speeds). Any fighter picks up a chair within 2 m with the left bumper (on the keyboard, the White / LB key from the port's PC Settings). The left bumper again throws and kicks it at an opponent in reach, or puts it down; brutes only put it down. Without them chairs stay where they are |
| Steel fists | `turlin_steelrip.nad` and stage objects named `turglove_`. No stage has them yet |

Optional switches in `mods\`: `turlin_lights.nfx` (replaces the small light kinds), `turlin_char_light.txt` (`<object> <gain> <ambient add>` per line), `turlin_cpu_vs_cpu.txt`, `turlin_debris_fades.txt`, `turlin_no_*.txt` (turns the named feature off).