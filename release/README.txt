TURLIN ENGINE for Xbox Recomp (15Cyber's Marvel Nemesis port)
=============================================================

INSTALL
1. CLOSE THE GAME.
2. MAKE SURE THE PORT HAS PREPARED ITS GAME CODE: run MarvelNemesis.exe once on a clean port and let the
   preparation window finish (it does this by itself the first time).
3. COPY EVERYTHING IN THIS FOLDER INTO THE PORT FOLDER (next to MarvelNemesis.exe).
4. RUN "Install Turlin Engine.bat".
   If Node.js isn't on the PC it offers to install it (needed once, to build Turlin Engine on this PC).

What it does - on YOUR PC, from YOUR copy of the game, with the compiler the port already ships:
- builds MarvelNemesis.dll with the Turlin Engine features (character slots, Z abilities, lasers, guns,
  impersonation, health stages, baton return, air baton throw, shield throw, gliding, cloth hidden under Z, burst guns,
  muzzle flashes, props held for chosen moves, grenades, shots from props, character select background colors and own selection sounds, blood colors, cel shading, bigger heap, big-level fixes, stage supports, wall cut-away,
  candle and fire light, every character and stage unlocked) for exactly the port release you have;
- applies the 256 MB memory upgrade to MarvelNemesis.exe by finding its instructions (it refuses and changes
  nothing if your release doesn't match), and updates manifest.json to match;
- adds the wide 15x3 character select screen (built from your own game files in assets\): the 18 originals plus 27 added
  slots, a slot with no character a locked tile;
- makes added characters self-contained. A character built by Lab Builder (nemesismods.com/builder) is its own set of files in
  mods\characters and brings only what it adds: its templates, effects, materials, HUD pictures, tile, name and portraits.
  Every time the game starts, the engine adds each character's pieces to the game's own files (kept from your disc in
  turlin_backup\stock) and fills in the select screens. So a character copied into mods is there on the next start, a
  character you delete (its .character file) is gone on the next start, and characters from different exports or different
  people never overwrite each other. Their order on the select screen is mods\characters\order.txt (new ones go at the end).
  The files the engine builds in mods (Misc\Global.not, game.nfx, nvblist.txt, HUD\hud*.1.xsh, Sounds\SFX_FE.abk, the select-screen files in
  Apt\clash, characters\roster.txt and the like) are its own: it rewrites them itself, so do not edit them;
- adds the 2x12 stage (venue) select screen to mods\ the same way: 24 stage slots, the 7 stock stages in the top row,
  slots 7-23 locked tiles until a stage is added (up/down moves between the rows). Running the installer again on a PC
  that already has Turlin Engine adds or updates its own menu files without touching anything else;
- adds new stages from mods\Stages\*.stage files (one per stage, from a stage download): each takes the next free slot
  (7, 8, ...) with its own level, picture, load screen and tile. The game reads mods\Stages every time it starts, so a
  stage you copy into mods shows up on the next start (and one you delete is gone) - no need to run the installer again;
- lets a stage bring its own see-through materials (mods\Stages\<name>.nsa: cut-out leaves, fences, glass) and HUD pictures,
  read at every start;
- add-ons: MK9 blood and chairs are not part of Turlin Engine. They come as add-ons (.imperfectaddon) that Lab Builder
  installs into mods\. Without the blood add-on the game's own blood is used; without the chairs add-on chairs stay where
  they are. With it, any fighter picks up a chair within 2 m with the LEFT BUMPER
  (on the keyboard: the "White / LB" key in the port's PC Settings); the left bumper again throws
  and kicks it at an opponent in reach, or puts it down (brutes only put it down);
- see-through invisibility: a character whose Z ability fades it (visibility below 100% in ImperfectLab) turns
  see-through at that level instead of vanishing;
- keeps the originals in turlin_backup\ .
No game code is included in this download. Check turlin_build\install_log.txt if anything stops.

UPDATING from an older Turlin Engine: do the same four steps (no need to uninstall first). Stages keep working as they are.
Characters exported with an ImperfectLab older than 1.82 need building again in Lab Builder: the old kind replaced the
game's shared files whole and does not mix with self-contained characters.

DIRECT3D 11 EXEs (not distributed here): put the custom exe in FIRST, run the game once so it prepares its game code, then install Turlin Engine.
If you change MarvelNemesis.exe later (to Direct3D 11 or back), run the game once and then "Install Turlin Engine.bat"
again: the new exe doesn't have the memory upgrade, and the port rebuilds MarvelNemesis.dll without Turlin Engine.
Uninstalling puts back the exe you had when you first installed Turlin Engine. If that was the Direct3D 12 one, put the
Direct3D 11 exe in again afterwards.

UNINSTALL: run "Uninstall Turlin Engine.bat" (puts the original DLL, exe and manifest back and removes the select screens it
added and the shared files it joined; the characters' and stages' own files in mods\ are left alone).

If the memory upgrade isn't supported on your port release, "Install Turlin Engine (no memory upgrade).bat"
installs everything else.
After installing, logs\roster.log should have the line "roster extension v200", and list each added stage ("stage 7: ...").
