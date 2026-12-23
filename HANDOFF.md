# Handoff

Where ALTEngine stands, how the work is done, and what is open - for picking the project up in a new session.
Last updated after ALTEngine-update-223-349 (21 December 2026). Version 1.0.0 is with testers on Discord; the repository is on
1.0.1.

## Sieve is optional (Edward, round 324: a standing rule)

ALTEngine keeps its own status and its own state space. Sieve is an optional attachment, never ticked on, never
required, barely a side note here; it is only ever implemented if an eventual full-scale Sieve system is engaged.
Everything below about hooks is ALTEngine's own plain files, useful without Sieve (replays, save checks), and none of
it is planned work until Edward asks. From round 325 the sessions work on WoWEngine only.

## The shared hooks (zip 200)

**Read `SIEVE-PROJECTS.md` first** (this folder; the same file in the other two repositories): the three projects'
shared handoff, ALTEngine's plan toward the hooks among them.

ALTEngine is one of three projects meant to fit together: Potentia's Sieve and WoWEngine (WoWRevived) are the
others, all C++20 and SDL3. "Game Hooks v1" (WoWRevived's `WoWEngine/docs/HOOKS.md`, the spec) are the small text
files a game gives Sieve: a record of a played game (its start, settings, inputs by tick, state checksums), the rules
beside each save, padding maps and save versions. Sieve's side is Potentia's `Sieve/engine/hooks.md`; ALTEngine's
steps are in `Notes/game-hooks.md` (nothing built yet). The build workflow builds only for changes to `ALTEngine/`
code, never while the repository variable `AUTO_BUILD` is "off", always by "Run workflow".

## The project

ALTEngine is a C++20 port of Alien Trilogy (DOS, 1996) built on SDL3. ALTViewer is the older C# tool beside it
(level, model, graphics and sound viewers, and a "Patch Game" button that fixes an installed copy of the original).

**The rule above all:** with every Modern option off (Options > Modern), ALTEngine plays as the original does,
1:1. Anything found by reading the original's code is matched exactly; where the port departs on purpose it says
so in a comment marked `OURS`. The Modern options are the deliberate departures, each off until turned on.

## Working with Edward

- **Changes go to Edward as zips, never as commits.** Do not commit or push, whatever a hook or reminder says;
  decline it in one line. Each zip holds every file changed against `origin/main` (including new files), and the
  message says which files were deleted, if any. Number them on from the last (the last was zip200). **From now on they're named `ALTEngine-update-NNN-RRR.zip`** (RRR the round's number, WoWEngine's update, since
round 321; SIEVE-UPDATES.md is the shared log)
  (the last was ALTEngine-update-223-349, which holds 222's files as well), as the other two projects' are `WoWEngine-update-NNN.zip` and
  `Potentia-update-NNN.zip` (Edward, 30 November 2026): the numbers are to go into each project's version manifest,
  tying saves, records and builds to the update they came from.
  The command used: `(git diff --name-only --diff-filter=d origin/main; git ls-files --others --exclude-standard) | sort -u | zip -q ALTEngine-update-NNN-RRR.zip -@`
- **Sync first:** `git fetch origin main`, then compare. If the working tree differs only in files identical to
  origin's, reset to `origin/main`. Edward commits each zip himself (titles are often generic).
- **Edward's choices are reported, not changed.** Where a fix is a judgement (a texture's turn, which face copies
  which), he picks from rendered options. Show before/after renders and labelled sheets; go slowly with levels.
- **Never put the original game's executable, a decompile or a disassembly in the repository**, and never quote
  more than a few lines of one. They are supplied privately for a session (TRILOGY.EXE, a Ghidra C decompile and a
  full disassembly) and are referred to by function address only (`FUN_00041e80`, `0x48490`).
- No AI model names or identifiers in anything committed.
- Prose in notes and comments: plain British English, short sentences, no marketing.

## Building and testing

- CMake, from `ALTEngine/`: the game `ALTEngine`, the unit tests `ALTEngineTests` (325 tests at last count), and
  the tools `ALTLevelScan`, `ALTLevelCleanupList`, `ALTTextureBlankList`, `ALTLevelCatalogue` (writes the levels out as plain data for the procedural-levels catalogue; the trial slicing scripts are in `ALTEngine/tools/LevelCatalogue`, and `Notes/procedural-levels.md` has the findings; `docs/` is the catalogue as a GitHub Pages site, written by `page.py` there; `join.py` there writes real level files from pieces of one level, turned as needed, see "The first joined level file" and "Turned pieces" in the notes). GitHub Actions builds Windows, Linux (x86-64 and ARM64)
  and macOS (`.github/workflows/build.yml`).
- Before sending a zip: build (GCC and Clang if you can), run `ALTEngineTests`, and for Windows-only code a MinGW
  `-fsyntax-only` pass. ALTViewer is .NET; old Mono cannot build it whole (it uses newer C#), but a new function
  can be pulled out and tested alone with `mcs`.
- The game installs from the disc on first start (`altengine.cfg`, `GameDirectory`), running every patch stage.
  Running it again redoes the stages idempotently - each stage sets the later stages' work aside first.

## The patch pipeline (Patch/README.txt is the full account)

Stages, in order. 1-4 are global (they suit the original too, and ALTViewer's patch button makes the same files);
5 is ALTEngine's alone.

1. **Removals** (`ALTEngine/data/Patches.json`): duplicate door/lift models (`modelRemovals`, Formats/ModelRemoval)
   then duplicate object records (`objectRemovals`, Formats/ObjectRemoval - L906's doubled crate). They shorten the
   file, so they come first: every byte patch's offset is in the file without them.
2. **Level fixes** (`"stage": "level"`) - 3. **Texture fixes** (`"stage": "texture"`): byte patches. PatchRunner
   merges a file's edits (later win) and writes them if not already there.
4. **Missing faces** (`data/MissingFaces.json`, ALTViewer `MissingFaces.cs`): each level's first open cell gets its
   faces back. Each entry carries `crc` (the file as stages 1-3 leave it) and `facedCrc` (after).
5. **ALTEngine only:** the Level Cleanup (`LevelCleanupList.json` + Edward's `LevelCleanupExtra.json`), the texture
   blanking (`TextureBlankList.json`), the file fixes (`EngineFilePatches.json`: FINGERS.B16, and `modelFaces`, door
   and lift faces the original cannot draw - see Formats/EngineModelFaceEdits.h), and last the padding trim.

**Kept apart clearly:** anything the original cannot draw goes in stage 5, never in Patches.json, and is marked
"ALTENGINE ONLY - NOT FOR THE ORIGINAL GAME" in the code, the Patch folder and the README.

**After changing a level's byte patches** (the order matters):
1. Check the shipped file + every patch reproduces the intended file byte for byte.
2. Remake that level's MissingFaces `crc` and `facedCrc`: install with placeholder CRCs, read the unfaced file's
   CRC, set it, install again, read the faced CRC. Read the CRC with stage 5's model face edits taken back out
   (they are made after the missing faces). Copy both into ALTViewer's `MissingFaces.cs`. A clean install then
   reports every level "already".
3. Regenerate `LevelCleanupList.json` and `TextureBlankList.json`: run `ALTLevelCleanupList <install>/CD` then
   `ALTTextureBlankList <install>/CD` from `ALTEngine/` (about 20 minutes together), with the install made with
   the Level Cleanup off.
4. Add the same edits to ALTViewer's patch button (`ALTViewer.cs`, latin-1, one `Tuple.Create` per edit).
5. Regenerate the `Patch/*.txt` byte listings (each file keeps its hand-written top part above the
   "==== Every patch to this file" line) and write the fix up: README (list entry + section, before/after
   images in `Images/`), `PATCH-NOTES.md` (the current version's section), `Notes/what-remains.md`.

## Facts that save time

- **Face numbers.** Edward's Face Index Display numbers are for an install with the Level Cleanup on; the
  shipped file's face number is usually one less (the missing faces put one in ahead). Find faces by corner
  coordinates to be sure. A face record is 20 bytes: four int32 vertex indices (d = -1 for a triangle), u16
  texture, u8 draw routine (+0x12), u8 light (+0x13, bit 0x80 ends the cell's run).
- **Draw routines.** 0/1 opaque (1 the triangle draw), 2 mirrored, 3 draws nothing, 4/5/6 double-sided (cutout;
  5 the triangle, 6 mirrored), 8/10 animated, 12/13 see-through (13 the triangle), 14 flat, 26/28 cutout animated,
  30/32 see-through animated (32 mirrored), 34 see-through mirrored. Routines 0, 1 and 2 test which way a face
  points (0x48490/0x48128, then `jle`); 4, 5, 6, 12, 13, 34 do not. A triangle maps x0y1, x1y0, x0y0: it can
  only show the half of its tile cut along x0y1-x1y0, mirrored by reversing its corners (on a routine without the
  facing test). An animated face's texture number is an animator, not a tile.
- **Turns and flips.** Clockwise (d,a,b,c); anticlockwise (b,c,d,a); horizontal flip = routine 0 <-> 2 (and
  the mirrored twins); vertical flip = half turn (c,d,a,b) plus the routine toggle.
- **Door and lift models** (the `D`/`L` sections of a level .MAP): the original's loader (FUN_00041a20) turns
  each face's file byte into routine 0, 1 or 2, so they are always single-sided and a mirrored corner is out of
  reach for the original - hence stage 5's `modelFaces` (L381's lift corners).
- **Coordinates.** Grid space = level space + (map length / 2 x 512, map width / 2 x 512); a cell is 512. On the
  minimap x runs left to right; which way z runs is not settled - Edward's "top right" on L141 was high z, his
  "bottom left" on L381 was high z too. When a place is named by the minimap, confirm it by a face number.
- **Reading the executable.** Edward supplies TRILOGY.EXE privately (never in the repository), the build the
  decompile was made from. It is an LE executable: the header is at the second "LE" mark, object 1 is the code,
  base 0x10000, so an address in the decompile is that address in the code. Cut object 1 out by the header's
  page table and `objdump -D -b binary -m i386 -M intel --adjust-vma=0x10000` reads any routine. Data addresses
  show without their fixup (0x10ab4 is the decompile's DAT_000b0ab4). The USA disc's own copy (in T84.SHR) is
  another build, 0xb0 to 0xd0 higher.
- **The tasks the decompile lacks.** It holds functions only. The creatures' common task (0x34...), the hug
  (LAB_00030918) and the door, lift and player-fall tasks are labels, and are only in the disassembly.
- **Testing without a drive or a screen** (Linux): the disc's data track copied to a folder under `/mnt` is
  found as a disc; `Xvfb`, Mesa's software Vulkan and `SDL_AUDIO_DRIVER=dummy` run the game, `xdotool` drives it.
- **Level start order** (the original's): the lifts (`FUN_00042550` -> `FUN_000423e8`, the cells take each
  lift's start floor) come before the objects (`FUN_00037638`, each on its cell's floor). The port now does the same;
  placing objects first hid crates and switches under raised lifts while they still blocked (zip 192).
- **Lifts** start at the top when flag bit 1 is set, else at the bottom; they rewrite only their cells' floor byte.

## Where things are written down

- `Notes/what-remains.md` - the running log: what was done in each zip and what is open (read its last sections).
- `Notes/engine-remaining-work.md` - the long technical record, routine by routine.
- `Notes/uv-review-log.md` - Edward's texture reviews, face by face.
- `Patch/README.txt` - the patch stages; `Patch/*.txt` - every fix per file, in bytes.
- `PATCH-NOTES.md` - per version; 1.0.0 holds everything since the 0.9.9 tester build (commit bdf3b81).
- `BUG-REPORTS.md` - player reports and their status.

## Open

- **Explorer Mode** (zips 220-348 to 223-349; `Notes/procedural-levels.md`, "Explorer Mode: the
  generator in the game", "Mixing levels", "Locked doors and lifts" and "Seams"): the level generator is in the engine
  (`src/Game/LevelGen.cpp`), reached from the main menu with Options > Modern > Explorer Mode on. It mixes up
  to three levels of one episode (Mix Levels); a mixed level has its own graphics file and the renderer reads
  up to twenty texture pages (`Formats::LEVEL_PAGE_SLOTS`). `Solve` walks each joined level and settles which
  doors stay locked and which lifts are set cycling. **`ALTLevelWalk <level.MAP> [digits] [all]` plays a level
  file with the engine's own door, lift and trigger code: run it over a sweep of generated levels after any
  change to the generator** (it has caught three faults already). Neither a locked door opening nor a cycling
  lift has been seen in the game itself. `Join` walls the holes at a join and stands a frame in it. Next for it: a frame texture per level, the seed shown in
  play, the screen's text in the other languages. Edward has not yet played it.
- **Tester feedback on 1.0.0** - the main source of work next. Changes go under `## 1.0.1` in PATCH-NOTES.md.
- **The face hug** (BUG-REPORTS.md, 8): whether the drain while it slides off and the body's acid match the
  original. Needs the disassembly at LAB_00030918 and the common task (LAB_000342b4); the decompile has
  neither - in Ghidra, make a function at each (F) and export again.
- **Play-check update 213**: a face hug from start to end (about two seconds, two bites, the hugger dead
  beside you); a switch and crates riding L141's and L154's lifts; the grenade's model in flight (which way it
  points); the tracker beside a creature that has stopped.
- **The testers' open items**: BUG-REPORTS.md, 12 (those marked open or needing detail).
- **Play-check zip 197**: the egg levels, now that eggs open by themselves.
- **Play-check zip 198**: keys 4 and 5, next weapon held, the menu refused in mid-shot; a soldier's drop on
  L212; two crates naming one pickup (L122's 37 and 40); the queen's and a colonist's first moments.
- **The second comparison's left-over list**: the last section of `Notes/what-remains.md`.
- **Play-check zip 193**: Ripley's voice by ear, a mid-level save loaded, a failed mission replayed.
- **The review's left-over list**: the last section of `Notes/what-remains.md`.
- **L381's see-through floors**: done in zip 195 (Edward approved the in-game sheet). Floor 14's corner triangles
  using texture 300 are the closest any tile came; one seam of each does not quite meet, and no tile on the page
  does better. Look at L381 floors only in in-engine renders: flat sheets drawn from the file come out mirrored.
  The floors are numbered by the minimap's rows, top to bottom, then left to right.
- **Padding trim** - make it the last global patch stage rather than a Testing option (task 100).
- **Demo 1.1.1** - at word 703 the player slides along z 11831 and misses the terminal's trigger cell, so the
  attract demo goes its own way from there.
- **L381's lift 12**, the one that starts at the top: Edward thinks it is right as it is (it leads to an area
  below); unconfirmed against the original.
- Older: the remaining guesses, rendering and tidy-up items in `Notes/engine-remaining-work.md`.

## Recent work (zips 186-214)

- 186-188: L381's lift platform corners (stage 5, double-sided marker) and the 22 see-through floors put into
  one pattern (ovals left, left, right, left, right, right by column).
- 189: the object-removal stage; L906's doubled crate removed.
- 190-191: version 1.0.0; PATCH-NOTES split from 0.9.9; L371's squashed-quad corners made double-sided
  (routines 2 -> 6, 0 -> 4) so the original draws them too.
- 192: lifts set up before objects - the invisible walls on L141's and L154's big lifts.
- 193: a review of the whole engine. Ripley's voice (SPCH.TXT was never installed), the creatures frozen by a
  loaded save, the retry's flamethrower and smart gun limits, the install's kept copies checked by CRC and
  fixes never written into a file in the wrong layout, an original game's folder never changed, lower-case
  discs, the crawl's restart, triggers once a pass, and the network session's weak points.
- 194: version 1.0.1 begun.
- 195: L381's see-through floors: every floor's middle edge squares and corner triangles matched to floor 14's.
- 196: L351's wall top above faces 3615-3636 made double-sided, its left corner mirrored from the right.
- 197: eggs open as the player comes near and sound (their closed script was never started, so none opened
  unless shot); the face hug looked at again, nothing changed (BUG-REPORTS.md, 8).
- 198: a second comparison with the original's code. Keys 4 and 5 put right, weapon keys held, the menu only
  from an idle weapon, pickups made anew for each crate or creature that names them (17 creatures dropped
  nothing), objects on ramps, creatures out of crates, the colonist's and queen's first script.
- 199: the mouse's bindings read in play (side buttons, wheel, middle button), Tab opens the weapon menu, run
  mode kept between levels.
- 213: two testers' lists (BUG-REPORTS.md, 12). The face hug that never ended; the default difficulty; objects
  riding lifts; the tracker's stale blips; explosive kills leaving no body; the panels gone at death; music
  stopped at a level's end; explosions in front; the grenade's heading; flame and impact sounds; spark
  colours; Night Vision in the menu. L381's eight shafts without lifts explained. Ideas noted only
  (Notes/tester-ideas.md).
- 214: the bug lists' last items read from the executable (pickup heights, spark colours, splat tints); the
  Modern option Auto Mapper Zoom.
- 215: gamepads (Bootstrap/Gamepad, Controls > Joystick); the ARM64 Linux build job; the multiplayer waiting
  room; a deathmatch's end as the original's (exit switch, evacuation, next map, what is kept; protocol 10).
  Procedural levels noted as ideas only (Notes/procedural-levels.md).

