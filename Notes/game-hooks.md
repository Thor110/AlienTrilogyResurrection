# Game hooks: Alien Trilogy as a seed and a record (notes, 30 November 2026)

> **Sieve is optional** (Edward, round 324): these hooks are ALTEngine's own plain files and need nothing from Sieve;
> Sieve is never ticked on here, and is implemented only if an eventual full-scale Sieve system is engaged (HANDOFF.md).

Edward's aim, shared with WoWEngine (WoWRevived's `WoWEngine/docs/HOOKS.md`, the spec) and Potentia's Sieve
(`Sieve/docs/IDEAS.md` 19.257-19.261): every game is a seed; a played game is its seed and a record of what was
done; a store such as Sieve keeps them, checks them by replay and sieves them to their minimum, "through not just
compression but procedural nature game style save systems and design systems". These notes are what ALTEngine has
toward the shared hooks ("Game Hooks v1") and the small steps to take. Nothing here is compression; that waits until
the game is right.

## What ALTEngine has already

- **The seed**: the original's six-word generator (`src/Game/OriginalRandom.h`), started from the same table at each
  level, so a level, its difficulty and the rules are the seed. The bots and multiplayer spawns use generators of
  their own.
- **A record in all but name**: the attract demos (`src/Game/DemoPlayback.h`, `DEMO111/211/311.BIN`: 900 u16 input
  words a demo, one a tick at 69.74 Hz). There is no recorder.
- **Saves**: `slotN.json` (`src/Game/SaveGame.h`, FORMAT_VERSION 1); Save Anywhere's `snapshot` leaves out transient
  state (particles, a creature's current action), so a replay from one won't match a straight run.
- **Padding mapped**: `src/Formats/LevelTrim.h` (MAP0 to MAPT, a table of dropped bytes a record), and
  `Notes/unread-bytes-notes.txt`. `Normalized()` zeroes never-read bytes, so the trim isn't exact where they aren't 0.
- **Not yet**: a state checksum, a rules fingerprint (`Bootstrap/SessionRules.h` is the list to hash), lockstep.

## The steps (hooks only), in order

1. **A recorder**: each tick's input written to a `.rec` (Game Hooks v1, below), played back the way `DemoPlayback`
   plays. First settle how analogue mouse look becomes a fixed value a tick (the demos' u16 word can't hold it).
2. **A state checksum**: FNV-1a 64 over the player, creatures, doors, lifts, cells, the generator's six words and
   its draw count, behind a flag; a test that one record run twice sums alike. First check the simulation steps at a
   fixed rate (a comment at `GameplayScreen.cpp:5811` says an accumulator was taken out: not checked).
3. **A rules fingerprint**: a hash of `SessionRules`, the testing options and the version, in the slot's JSON and in
   records (WoWEngine's: 8 hex digits, `<save>.rules` beside each save; a way to tell, not a lock).
4. **A padding map**: `--padmap` from `LevelTrim`'s table, `never-read` bytes kept as residue so the trim is exact.
5. `hooks` and `rules` fields in `slotN.json`.

To wait: compression, lockstep networking, full snapshots, matching the original's demo 1.1.1 draw for draw (a
replay of the port has only to match the port).

## Game Hooks v1, the record (from HOOKS.md)

    game-record 1
    game altengine <version>
    hooks 1
    rules <8 hex>
    tick-hz 69.74
    start level 111
    settings <the engine's own line>
    ---
    <tick> <input word, hex> <mouse dx> <mouse dy>     (an order line: only ticks where the input changes)
    =<tick> <state checksum, 16 hex>
    end <tick>

Plain UTF-8 text; a reader skips keys it doesn't know. The padding map (`<file>.padmap`: offset, length, kind and
value, with kinds `fill`, `zero`, `namepad`, `fixed`, `never-read`, `runtime`) and the canonical export are in
HOOKS.md too.

## Later, shared with WoWEngine (the owner, 30 November 2026)

- **A modern AI option**: a computer player trained, stored and published through the seeds and records, the
  original's behaviour kept as the default (WoWEngine PLAN I13).
- **Scaling every way**: resolution and frame rate from the largest screens down to the fewest lines drawn, and
  player counts and networking likewise, each a range rather than a fixed number (WoWEngine PLAN I14).
- **Building on GitHub as seldom as possible**: `.github/workflows/build.yml` builds only for changes to
  `ALTEngine/` code, never while the repository variable `AUTO_BUILD` is "off", always when started by hand, and
  not for a push whose message has "[skip ci]".

## Save versions (zip 200)

Edward's wish for every game: a save of the wrong version is noticed, refused or brought to the nearest state the
game can hold, rather than failing. ALTEngine today: `slotN.json` with `FORMAT_VERSION 1`, and `SaveGame::Read`
refuses anything else (`SaveGame.cpp`, the version check); Save Anywhere's snapshot (`Screens/LevelSnapshot.h`) has
no version of its own; the engine neither reads nor writes the original game's saves (whether the original has a
save format at all is still to check). The steps:

1. `SaveGame::Read` to load older versions through a chain of migrations and refuse newer ones with a reason, not a
   silent failure.
2. `FORMAT_VERSION 2`: the engine's version, the rules fingerprint, the hooks version and a version for the snapshot.
3. A snapshot of a newer or unknown version loaded as the level's start, the nearest state, and said so.
4. The save slot screen saying what each save loads in (this version and later; the level's start only; needs Save
   Anywhere).
5. `slotN.rules` beside each slot.

ALTEngine has no launcher of its own: the MU/TH/UR console (`Bootstrap/MuthurConsole`) is where a check of imported
saves would sit.

## Trimming, and the original (Edward, 30 November 2026)

The byte savings go down to every last padding byte: in ALTEngine's own files first (`LevelTrim`, never-read bytes
kept as residue so the trim is exact), and, if it can be found out, in what the original game accepts (not yet
known: which of the original's padding it reads, and whether a trimmed or zeroed file still loads). The same for every
game, across systems in the long run (32 to 64 bit; digital to analog as designs). Both engines' Modern options and
saves would tie into the same seeds and manifests; leaderboards across seeds and the infinite RAID are ideas for later.

## Catalogued and scaled (Edward, 30 November 2026)

Every editor, control, Modern option, save and version as a dimension of one catalogue, named by a manifest
(WoWEngine's docs/STATESPACE.md is the first inventory of its kind); and a game pre-rendered at its finest and scaled
down to the plainest platform through the same formats. ALTEngine's settings (`altengine.cfg`), Modern options and
presets are its first rows. The shared handoff is SIEVE-PROJECTS.md.

## A level editor for every engine (Edward, 30 November 2026)

Alien Trilogy's levels are built of cells (the MAP0 records; Notes/geometry-level-flags.txt and its door and lift
notes), which "would make for an easy-ish level editor through to Blender and OBJ and graphics scaling too". The idea:
an editor on ALTEngine that makes and installs maps for every engine and version of the game, new levels for the
original's DOS engine (written through the same patch stages ALTViewer and ALTEngine apply) as well as ALTEngine's
own, a level exported to Blender as a model and back, and in time maps for other engines through Sieve (Potentia
IDEAS 19.283). Not planned yet: after the hooks and the 1.0.1 work.

## Crossovers (Edward, 30 November 2026)

ALTEngine and WoWEngine "use very similar but different systems": an automated harness could cross them over,
WoWEngine's battle map entered in first person one way, Alien Trilogy's levels played as a strategy map the other,
through the shared hooks and the level editor above (Potentia IDEAS 19.285). An idea only.

## Version lattice and personal options (Edward, round 321)

Deliveries are now `ALTEngine-update-NNN-RRR.zip` (RRR the round, WoWEngine's update number), logged in
SIEVE-UPDATES.md, the numbers meant for the version manifests so saves and builds can be traced across versions. And
developer options as personal options: picking up, placing and transforming any element of a level a player owns, the
level editor above being its start here (Potentia IDEAS 19.287-19.288).

## Patch notes and releases (Edward, round 322)

Builds now make their own patch notes (`sieve_notes.py`); a release manifest for ALTEngine would name its version,
its delivery and the rounds it was tested in, and later unpack to each platform (Potentia IDEAS 19.290).

## One state, three forms (Edward, round 324)

In WoWEngine a record, a game and a save are one state (seed and settings, orders by tick, checksums), so a record
plays back at any resolution. ALTEngine's recorder (step 3 above) would give it the same: a level kept as its start
and its inputs by tick is the same at every resolution and frame rate (Potentia IDEAS 19.291).

## Profile colours (Edward, round 331: an idea, not planned)

Alien Trilogy has multiplayer and user profiles; a colour picker could shift or change the colours of a profile's
sprites (as WoWEngine's picker will each side's), each profile's choices a small state space of its own. In the long
run such profiles could be shared through Sieve's infinite RAID, for those who attach Sieve; ALTEngine never needs
it (HANDOFF.md "Sieve is optional").

## The order of operations, shared (round 341)

A review of both engines found them following one set of principles, worked out apart: padding by kind from a table,
only proven bytes trimmed, the unexpected refused, content plus map giving the file back, the original files untouched;
and ALTEngine's order, the trim always last because every offset is written against the untrimmed layout, each step
reversible (Patch/README.txt). Written up for Sieve in Potentia's engine/hooks.md "The principles both games follow".
WoWEngine's review also found the padding maps save nothing under a compressor: they're for one canonical form of each
file, not for size. The step still open here: never-read bytes carried as residue, so `Expand(Trim(x)) == x` exactly.
