# Procedural levels: ideas

Edward's ideas (19 December 2026), kept as ideas. Nothing here is planned or built; it is to be looked at once
the main work is done. All of it would be ALTEngine's own, beside the original game, never in place of it.

## The idea

Many of the original's levels are laid out in pieces: rooms, corridors, lift shafts, vents, hangars. Cut the
levels into sections, sort the sections by kind, and build new levels out of them from a seed, doing the best
that can be done to make them look right.

- **A random map seed generator.** A seed gives a level; the same seed gives the same level again, on any
  machine.
- **A multiverse mode and a campaign generator:** new levels and whole new campaigns from seeds.
- **Any size.** The player sets how big a level is, with no upper limit: "infinite size mazes of maps".
- **Every kind of game:** single player, co-operative and deathmatch all able to run on generated levels, and a
  multiplayer game able to go from one seed to the next for map after map.
- **Kinds of level and campaign wanted:**
  - fun one-off maps;
  - maps that weave through biomes (the colony, the prison, the derelict ship, and their sub-styles);
  - sequential randomised campaigns;
  - short "super burst" campaigns;
  - single-level horrors;
  - massive multi-level sprawls;
  - very large levels of one pattern, or of several patterns.
- **Complete control** for the player over all of it.
- Some levels hold "all sorts of crazy lifts and elements"; done right, slicing every original level should
  give enough pieces for all of the above.

## A first reading of what it would take

Not a plan; notes for the evaluation.

- **What a level is.** A grid of cells (floor, ceiling, attribute, trigger id, textures), with models for
  doors and lifts, object and creature records, a 64-entry trigger table and a 64-entry command table, path
  nodes and light records. A section is a rectangle of cells with whatever of those falls inside it.
- **What makes a cut clean.** A section can be lifted out where its edge crosses only plain doorways or
  corridor mouths, and where every trigger, door, lift and switch it uses lies inside it. The trigger and
  command tables hold 64 entries each for the whole level, so a generated level can carry only so many
  scripted pieces unless the port's own loader is given larger tables for generated levels.
- **What joins two sections.** Matching openings: the same width, floor and ceiling heights that meet (or a
  ramp or lift between), and textures from sheets both sections can use. Each level names its own graphics
  file, so a level that mixes biomes needs a combined texture set made for it; within one biome the sheets
  are mostly shared.
- **Size.** The original's maps are bounded by the format. "Any size" means either the port's own larger
  format for generated levels, or levels generated a region at a time as the player moves.
- **What must hold for a level to be playable.** Every section reachable from the start; keys, batteries and
  switches placed before the doors that need them; an exit; creatures and pickups placed to a budget for the
  chosen difficulty; path nodes joined up so creatures and bots can cross the seams.
- **Seeds and network games.** The generator must give the same level from the same seed on every machine
  (integer arithmetic, a fixed generator, no dependence on file order). A network game then sends only the
  seed and the settings.
- **A way in.** A catalogue first: a tool that goes through the 45 levels and lists candidate sections with
  their openings, heights, textures and scripts, with pictures, for Edward to accept, rename or refuse. The
  generator comes after the catalogue, and the first generated levels would be one biome, one floor height,
  few scripts.

## The first catalogue (ALTEngine-update-216-345)

A first pass, for Edward to judge. Nothing is in the game. The pictures and the presentation were sent with the
update; they can be made again with `ALTEngine/tools/LevelCatalogue` (its README says how).

**The tool.** `ALTLevelCatalogue <install>/CD --out <folder>` writes each level as plain data: the cell grid one
field at a time, creatures, pickups, objects, doors, lifts, triggers, commands, path nodes, every face with its
corners and texture, and the texture pages. It only reads. The cutting itself is still in trial scripts.

**The cutting rules, as tried.**

1. Each door and its frame (four cells in a row) is a piece of its own.
2. A *clean cut* is a line across a passage where the row of cells on each side is the same width, between the
   same walls, at the same floor height, with no ramp. The walls run straight through, so nothing is torn.
3. Three or more clean cuts in a row, at least as long as the passage is wide and no wider than 8 cells, make a
   *straight*: a run of corridor that can be shortened, lengthened or repeated.
4. What is left between straights and doors are the nodes, named by size and openings: bend, junction, room,
   hall (150 cells or more), ramp, lift piece.
5. A node over 110 cells is cut again at its narrowest clean cut (5 cells or fewer) if both parts keep 24 cells;
   over 500 cells a cut up to 12 wide is allowed if both parts keep 80.
6. A piece still over 500 cells is a *set piece* and stays whole.

**What it found.** 45 levels, 36 different grounds (the three bonus stages of 1.1.3 share one, as do 2.4.2/2.4.3
and 3.5.2/3.5.3, and five multiplayer maps reuse story levels; judged by size and piece count, not yet compared
cell by cell). 37 different texture sets. Over the 36 grounds: 1,432 pieces - 616 straights, 170 bends, 68
junctions, 254 rooms, 57 halls, 42 ramps, 39 lift pieces, 169 doors, 14 set pieces and 3 queen chambers (ten kinds).

- **Openings.** Each cut records its width and its clearance. The commonest by far is 4 cells wide and 48 units
  high: 232 corridor mouths, and 136 of the door-side openings. So the doors are indeed all one size, and a door
  is the adaptor between any two pieces. Floor height need not match: a whole piece can be raised or lowered.
- **Which levels cut.** 16 cut cleanly (80% or more of the floor in pieces of 450 cells or fewer): 1.1.1 to
  1.1.5, 1.5.5, 1.6.1, 2.2.2, 2.4.2, 2.4.3, 2.6.2, 3.5.1 to 3.5.3, 9.0.0, 9.0.6. 14 cut in part. 15 hardly cut:
  the queen arenas (1.6.2, 2.6.3, 3.9.1), the open multi-floor levels (1.4.1, 2.1.3, 2.3.2, 3.8.1) and the
  3.2.x stages, which are one big chamber each. Those are set pieces.
- **Scripts.** Following each trigger's commands to the doors, lifts, pickups and creatures they act on: 184 of
  483 stay inside one piece and can travel with it. The rest reach another piece (a switch here, a door there)
  and must be carried as a pair. Light commands are not followed yet.
- **The largest values on the disc**, for the export option: 123 x 123 cells, 4,945 walkable cells, 14,239
  faces, 18 doors, 27 lifts, 92 creatures, 87 pickups, 91 objects, 96 path nodes, 5 texture pages; triggers and
  commands are fixed at 64 each, lights at 128.

**The trial assembler.** From a seed it starts at a start piece and attaches pieces whose openings match in
width and clearance, in any quarter turn, never overlapping, then an exit, then one-opening rooms on what is
left. It made layouts of 24 to 40 pieces from colony, prison, ship and mixed pools. It makes pictures only: no
level file, no heights, no scripts, and a few openings stay uncapped.

**Weak spots.** Some pieces are too big (the loop corridor of 1.1.1 is one 427-cell hall; cave levels such as
3.1.1 cut unevenly). "Room" runs from a two-cell alcove to a store and wants splitting. Openings on a step or a
slope are recorded but not used. Faces are not yet split per piece.

## The catalogue, second pass (ALTEngine-update-217-346)

Edward (20 December 2026): the cuts look good; keep the catalogue as a website for the repository; include
vents, the odd lifts of the later levels and the queen chambers; make doors match their surroundings; let
enemies vary.

- **The website.** `docs/` is the catalogue as a page with its pictures, for GitHub Pages (Settings > Pages >
  Deploy from a branch > `main`, folder `/docs`). `python3 page.py ../../../docs` in
  `ALTEngine/tools/LevelCatalogue` writes it again from the figures. The pictures are top-down drawings of the
  levels, made from the game's data.
- **Vents.** Corrected in update 219: the 724 cells first counted here (cell attribute 6, the brown squares on
  the game's map) are the cells doors stand on, not vents. The vent shafts are the low runs, where the ceiling
  is 24 to 28 units above the floor against 36 to 48 in a corridor: 288 such cells in 41 pieces. They stay in
  their piece. 77 steam and flame jets (creature records of types 0x10 to 0x13) in 24 pieces; a jet moves with
  its piece.
- **Lifts.** 135 over the 36 grounds: 94 start at the top and 41 at the bottom, 10 are fast, 5 run by
  themselves; platforms from 1 cell to over 16; travel from under 32 units to over 64. 3.7.1 has 27, 3.5.1 has
  17, 1.4.1 and 3.8.1 16 each. Every lift has a trigger count to meet before it moves, so a lift, its switch and
  its trigger are one group. A piece holding a lift is not cut through the platform. Joining at a lift's upper
  floor is not tried yet.
- **Queen chambers.** Three (1.6.2, 2.6.3, 3.9.1), a kind of their own, used whole. The queen's death runs the
  commands that end the level, so a chamber is the finale of a run. The assembler made one: colony pieces
  leading to the chamber of 1.6.2.
- **Doors match their surroundings.** Each door's frame (model 0 to 3) and texture set are recorded; 7 of the
  texture sets use more than one frame. The assembler hangs a door only on a piece from the door's own set;
  where the biome changes, the door belongs to the side being left.
- **How many ways.** Every pair of level openings of the same width and clearance is a possible join: 290,393
  pairs over 157 sizes, before quarter turns, stretched straights or raised floors.

### Enemies (Edward): noted, not yet evaluated

- Enemy types, numbers and layouts can vary. The default keeps each piece's creatures as placed.
- **An "Expanded" toggle**: more enemies in a level than the original game supports, and more enemy types in
  one level.
- On the disc: 1,457 creatures of 14 types over the 36 grounds; no level has more than 88 creatures (92 records
  with its jets) or 6 types; each level's header carries a mask of the types whose pictures are loaded. What the
  original game itself can hold beyond that has not been measured.
- **Export and Expanded do not mix.** A level saved for the original game must stay inside what that game
  loads, so the Original format setting turns Expanded off.
- **Export is a side line, not a requirement** (Edward): easy enough, and done before for WoWEngine.

## The first joined level file (ALTEngine-update-218-347)

The pictures became a real level. `join.py` takes one level, a seed and a size, lets the trial assembler lay
pieces out, and writes a level file in the original's own format that the game loads and plays.

How it is put together:

- `rawmap.py` reads a level file into its tables and writes it back. All 45 levels on the disc come back byte
  for byte, so nothing in the format is being guessed at.
- Each piece brings its cells and the faces those cells own, with its share of the wall trim round it. Vertices
  are moved to the piece's new place. A piece is raised or lowered so its floor meets its neighbour's.
- An opening that nothing joins is closed with a wall, borrowed from a wall texture of the same level.
- Objects, creatures, pickups, doors, lifts and path nodes move with their piece and are renumbered. Triggers
  and their command chains follow; a command whose target was left behind is dropped. Path nodes are linked
  across each join. Lights, animations and the door and lift models are copied whole from the source level.
- The start comes from the piece that held it; the exit is the piece with the end-of-level trigger.

What was checked:

- Level 1.1.1, seed 2, size 8: 12 pieces, 11 joins, 66 by 19 cells, 1,079 faces, 2 doors, 2 creatures. Put in
  place of 1.1.1 in a test install, it loads and plays: the start door opens, the corridor beyond is whole, a
  face hugger wakes and attacks, the steps up into the next piece can be climbed, and the room after it is
  whole with its crate. Four pieces were walked by hand; the walk did not reach the exit.
- `check.py` flood fills from the start to the exit trigger. Every joined file that has an exit can be walked
  to it on that test (8 of 8 from 1.1.1, 3 of 3 from 1.3.1). It does not model lifts, so it says nothing for a
  level that starts on one (2.1.1's joined files stop there).

What it does not do yet, and what it showed:

- **One source level per file.** Pieces from different levels need their texture pages and models merged, and
  the five-page limit respected. That is the next step.
- **No turning** in this first file: pieces kept the way they faced, and about half the seeds found no route
  to an exit. Turning came next; see below.
- **A level is at most 128 cells each way.** Coordinates are 16-bit, so a layout wider than that cannot be
  written. `join.py` refuses it. This is a real limit for export to the original, and for the engine's own
  loader as it stands; "any size" needs either a wider format of our own (`OURS`) or levels in parts.
- **Lifts across two heights** are carried as records but no joined level with a working lift has been played.
- **It reads the disc's levels**, not the installed ones, because the installed copies are in the trimmed form.
  The install's level fixes are therefore not in a joined file yet.
- My own picture from above of the joined file shows dark gaps at some joins. In the game the same joins are
  whole. The fault is taken to be in the picture, not the file, but it has not been run to ground.

## Turned pieces (ALTEngine-update-219-347)

Edward: turning, mixing levels, either or both as convenient. Turning is done; mixing is not started.

`join.py` now turns pieces by quarter turns. What a turn changes:

- Vertices and cells move about the piece's own corner.
- **Stairs** (cell attributes 0x2d to 0x30) and **ramps** (0x31 to 0x38) change to the attribute for their new
  direction. A ramp's floor byte is its height at the low-numbered edge of the cell, so it is the top for two
  of the four directions and the bottom for the other two; turning adds or takes off 4.
- **Diagonal walls** (0x19 to 0x1c) change to the one for their new corner.
- **Facings**: creatures (eight directions), objects (even values one way, odd the other, as the original's
  table has them), doors, and the player's start angle. Which way round was settled from the data: a wall
  switch with facing 0 has its wall to the south in all 14 cases, facing 2 to the west, 4 north, 6 east.
- **Doors**: the model stands at the middle of its four cells, so that point is moved and the anchor cell found
  again from it. A door that ran along X runs along Z after one turn.
- **Path nodes** move as points, with their half-cell bits.

Not turned, ever: a piece with a **lift**, or with an **object more than one cell wide**. Their models are
drawn from their first cell with no turn of their own, so a turned one would stand in the wrong place. Turning
them means writing turned models, which is left for later.

Also new:

- A door is only hung where something other than another door fits its far side. Before, a start could lead
  into a door with nothing behind it.
- A locked door whose unlocking command was left behind is hung unlocked.
- The whole level is lifted or lowered so that floors stay within a byte; a layout more than 255 height units
  tall is refused.
- A wall across an unused opening is now built in panels a cell high from the level's commonest plain wall.

Checked:

- Without turning, the file for 1.1.1 seed 2 came out byte for byte as before (taken before the door and
  height changes went in).
- **Stairs after turning**: every ramp piece of 1.1.1, 2.1.1 and 1.3.1 was built alone in all four turns. The
  stairs' faces sit where the game's floor-height rule says, in every turn, exactly as in the source. Ramps'
  ceilings keep the same distance from the rule's floor in every turn, which they would not if the floor byte
  were wrong. (Ramp floors themselves could not be compared: their faces belong to other cells.)
- **Doors after turning**: 53 doors over 24 turned files; each stands on four door cells.
- **Seeds**: 1.1.1, 12 of 12 seeds end at an exit that the flood fill reaches (8 of 17 before). 1.3.1, 11 of
  12. 1.6.1, 11 of 12.
- **Played**: 1.1.1 seed 3 (six of ten pieces turned) in a test install: the start door, a turned corridor
  with its pipes and lights, a face hugger, the steps, and the room above them.

Not checked: a turned door seen opening in the game (the one walked through was not turned); creatures' and
objects' facings by eye; ramps (as against stairs) walked; the exit reached by hand; anything in the original.

**Mixing levels**, what it needs: one texture set per file means packing the used textures of several levels
into at most five pages and renumbering every face; the 128 lights and the texture animations merged and
renumbered; door and lift models gathered into one file; the creature types of both levels in the header. None
of it is hard, but it writes a graphics file as well as a level file, so it is its own step.

## Explorer Mode: the generator in the game (ALTEngine-update-220-348)

Edward: continue, make sure the mode can be reached from the main menu, and give an "Explorer Mode" full
control over the seed and the options, as in the other projects.

**What there is now.** The cutting and joining from `tools/LevelCatalogue` is in the engine as
`src/Game/LevelGen.cpp` (OURS). It takes an installed level file and a seed and gives a level file in the
original's format; the rest of the engine loads it as it loads any level. The Python scripts stay as the
trial bench and for the pictures.

- **Options > Modern > Explorer Mode** (off until turned on) adds **Explorer Mode** to the main menu, under
  Multiplayer. With Modern off the main menu is the original's.
- **The Explorer Mode screen**: Start; Seed (Enter to type one, left and right to step); New Random Seed;
  Level Pieces From (Any, where the seed picks, or one of 27 levels); Size (4 to 40 pieces); Turn Pieces;
  Creatures; Pickups; After The Exit (Next Seed, an endless run with the weapons kept, or Back Here). The
  choices are kept in the config file (`ExplorerSeed`, `ExplorerSource`, `ExplorerPieces`,
  `ExplorerTurnPieces`, `ExplorerCreatures`, `ExplorerPickups`, `ExplorerEndless`; `ExplorerMix` came with
  mixing, below).
- **The same seed and choices always give the same level.** A seed whose first layout has no exit that can be
  walked to tries again in a fixed order (24 tries), and a size that gives nothing passes to the nearest sizes
  (2, 4, 6, 8 either way), also in a fixed order. The log says when a size other than the one asked for was
  used.
- **The level file** is written to an `Explorer` folder beside the program. The installed levels are not
  touched. The level plays with its source level's graphics, sounds, music and sprites.
- **No briefing and no assessment**: the source level's would describe another level. On the exit an endless
  run goes straight to the next seed.
- **No saving** in a generated level: a save holds a level's number, so it would bring back the original
  level. Save Game in the pause menu does nothing there. Loading a save from the pause menu ends the run and
  starts the campaign at the saved level.
- `ALTLevelGenerate <level.MAP> <seed> <pieces> <out.MAP> [noturn] [nocreatures] [nopickups]` makes a file
  from the command line; with only the level it says how many pieces the level cuts into.

**Doors: a fault found in play, and the rule now.** In the original a door opens when the player presses the
use key on the cells in front of it (a trigger whose command is "open door"), and a locked door needs a
switch first. Those cells lie in the piece next to the door, not in the door's own piece. The first engine
version copied each piece's triggers on their own, so the door's command was dropped and the door never
opened; this was caught by walking into one. Two changes:

- A trigger's door command that finds no door in its own piece takes the nearest copy of that door.
- Every door in a generated level is hung unlocked and given cells on both sides that open it, because a door
  may be met from the side that had no cells, or before its switch. A level whose trigger or command table
  has no room left for a door's cells is not counted as walkable. Locked doors with their switches came later ("Locked doors and lifts", below); at this point they were, in an
  order that can be played, are left for later.

The Python `join.py` still has the old behaviour: its doors open only where the neighbouring piece happens to
be the original neighbour.

**Sources.** 27 campaign levels are offered: 1.1.1, 1.1.2, 1.2.2, 1.3.1, 1.4.1, 1.5.4, 1.5.5, 1.6.1, 2.1.1,
2.1.2, 2.1.3, 2.2.2, 2.3.2, 2.4.2, 2.4.3, 2.6.2, 2.6.3, 3.2.1 to 3.2.4, 3.3.1, 3.5.1 to 3.5.3, 3.8.1, 3.9.1.
Left out: 1.1.3, 1.1.4 and 1.1.5 (no usable pieces), 1.6.2, 2.3.1, 3.2.5 and 3.7.1 (no layout with an exit),
3.1.1 (built, but the exit was not shown walkable). The multiplayer maps are not offered.

Checked:

- The generator on every one of the 27 sources, four seeds each: at 12 pieces 108 of 108 built with a
  walkable exit; at 24, 108 built and 107 walkable; at 40, 105 built and 102 walkable; at 6, 101 built, all
  walkable (1.2.2 and 1.3.1 need more pieces, and take the next size up). No level had a door left without
  cells to open it.
- **Played from the main menu** in a test install: Modern > Explorer Mode on, the main menu's entry, the
  screen (seed typed, source and size changed), 1.2.2 seed 42 and 1.1.1 seed 13. In 1.1.1 seed 13 (size 6):
  the first door opened with the use key ("DOOR ACTIVATED"), then the corridor, the second door the same way,
  and the exit room; stepping on the exit's cells ended the level and the run went on to seed 14, as the log
  and the screen's "LAST LEVEL" line both said. Save Game in the pause menu opened nothing. Exit Game led
  back to the Explorer Mode screen. The installed level file was unchanged afterwards.
- The engine's tests: 329 run, none failed (four new: bad input to the generator refused with a reason, and
  the generated level standing in only for its own level).

Not checked at this point: lifts in a generated level; a locked door's notice; a death in a run; loading a save from the
pause menu during a run; a gamepad on the Explorer Mode screen; the screen in the other five languages (the
two new menu strings are English only, and the screen's own rows are English as the multiplayer screens
are); Windows and macOS builds (built and run on Linux only); long runs; sizes above 12 in play.

Known and left:

- Mixing pieces from different levels came next: see "Mixing levels" below.
- The exit could only be relied on where the flood fill reached it without a lift (lifts are followed since
  "Locked doors and lifts", below).
- The pause menu's Mission text is the source level's.
- Nothing shows the seed during play; the Explorer Mode screen shows the last one played, and the log has
  every one.

## Mixing levels: pieces of up to three levels in one (ALTEngine-update-221-348)

Edward: mix levels.

**What there is now.** The Explorer Mode screen has a new row, **Mix Levels**: Off, 2 or 3. The first level
is the one in "Level Pieces From" (or the seed's pick); the seed picks the others from the same episode, all
different, and the row names them. The level starts in the first level; the pieces after that come from all
of them. Config key `ExplorerMix`. The generator itself takes up to four levels.

How it is done (`src/Game/LevelGen.cpp`, OURS):

- **Textures.** Every level has five texture pages with their own colours, all in use, so nothing is packed:
  the mixed level gets a graphics file of its own holding each level's five pages one after the other (10
  or 15 pages). A face's texture number counts through the pages' lists in order, so the later levels'
  numbers are moved on by the count before them. The renderer read five pages; it now reads up to twenty.
- **Animated textures.** The later levels' animators and their frame lists follow the first's; faces that
  name an animator, and "change texture" commands, are moved on to match.
- **Lights.** A level has one table of 128 lights. A later level's light is given a slot that already holds
  the same light where there is one, then a free slot, then the nearest light; the report counts the last
  kind. None was needed in any level made so far.
- **Door and lift models** are gathered into the one file with new numbers, their faces' textures moved on.
  A level's models are not always numbered without gaps (1.5.5 has only model 1), so each keeps its own
  number, moved past the levels before. Doors whose level has no model for them (the third episode's) are
  given a number that no file holds, so that they do not take another level's model.
- **Files.** `Explorer/EXP_<levels>.MAP` and, when mixed, `.B16` beside it, named by the levels used.
- `ALTLevelGenerate <level.MAP> <seed> <pieces> <out.MAP> with <other.MAP> [with <third.MAP>]` does the same
  from the command line and writes the graphics file beside the level file.

**A fault corrected on the way.** Command 9 was taken to point at a path node. It is "change texture" and
its target is an animator. The generator had been renumbering it as a path node; it now leaves it alone in a
level from one source and moves it with the animators in a mix.

Checked:

- A level from one source is the same file, byte for byte, as before the change.
- 108 mixed levels at 20 pieces (pairs and threes inside each episode, two seeds each): all built with a
  walkable exit. In each, every face's texture, every model's texture, every animator, every door and lift
  model and every command's target was looked up in the files written and found. No light was approximated.
- In the game, from the main menu: Mix 3 on 1.1.1 seed 5 gave 1.1.1 + 1.5.4 + 1.1.2, and Mix 2 on 1.1.1
  seed 3 gave 1.1.1 + 1.3.1 with five doors. Both loaded and the start rooms drew with each level's own
  wall textures side by side.
- The engine's tests: 331 run, none failed (two new: a mix refuses no levels, too many, and files that are
  not levels; the mixed graphics file is given only for its own level).

Not checked: **a mixed level played through to its exit; a door or a lift from a second level seen working
in play; animated textures and scripted lights from a second level seen in play.** My walk in the game was
with the no-clipping test option and left the level after the first rooms, so it shows only that the level
loads and draws. Also not checked: creatures from a second level whose kind the first level does not have.

Known and left:

- Mixing is inside one episode only. Across episodes it would build, but colony, prison and ship walls meet
  with nothing between them.
- Even inside an episode the seam between two levels' wall styles was plain at this point; frames came with
  "Seams", below.
- The mixed level plays with the first level's sounds, music and sprites.
- The mixed graphics file has more than five pages, so a mixed level is for ALTEngine only. A level from one
  source is still a file the original could read.

## Locked doors and lifts (ALTEngine-update-222-349)

Edward: locked doors and lifts.

**How the game does it** (the engine's Doors, Lifts and Triggers code, which follow the original). A door and
a lift each have a threshold and a count. "Unlock door" (command 1) and "call lift" (7) add to the count;
"open door" (6) and command 5 add only as the last step. A locked door is a door with a threshold above 1: a
switch somewhere adds the first, the use key at the door the last. Switches of types 22 and 26 take a battery.
A lift sets off when its count reaches its threshold; at the other end it stops and clears its count, or,
with a wait set, goes back by itself.

**What the generator does now** (`Solve` in `src/Game/LevelGen.cpp`, OURS). After a level is joined it is
walked as the player would walk it, from the start, through doors as they open:

- **A locked door keeps its lock** when the cells that unlock it are reached before it, counting only what
  can really be thrown: a battery switch counts only when a battery lies in reach for every battery switch in
  reach. A locked door that stands in the way with no such cells is hung unlocked, as all were before. The
  new row **Locked Doors** on the Explorer Mode screen (config `ExplorerLockedDoors`; `nolocks` for
  `ALTLevelGenerate`) turns the locks off altogether.
- **A door needs cells that open it on the side it is met from.** Before, a door counted as openable if
  either side had such cells, so a level could be called walkable with a door that only opened from the far
  side. The cells are now put on both sides, in the row behind where the row against the door is taken by
  another trigger, and the walk opens a door only when cells for it are in reach.
- **The cells that call a lift from the next piece** are kept by the same rule as a door's: the nearest copy
  of that lift from the same level. In a mix a door's or lift's cells no longer take a like-numbered door or
  lift of another level.
- **A lift is left as its level had it** only where it cannot strand the player: it is met where it stands,
  one call sets it off, its own cells call it as often as wanted, and no cell anywhere calls it a limited
  number of times. **Any other lift that is met is set going up and down by itself** (its count already at
  its threshold, a wait of 60 at each end, as 2.2.2's own cycling lifts have), so that it can be taken from
  either end with no switch. In the levels made so far every lift that was met fell under the second rule:
  the original's lifts lean on one-use calls laid out for one route through the level.
- **The walk follows lifts**, so an exit beyond a lift now counts. A door's frame cells count as wall, as
  they are in play.

**ALTLevelWalk** (`src/Tools/LevelWalkMain.cpp`, OURS) is a second opinion on all of that. It loads a level
file and plays it with the engine's own trigger, door and lift code, no renderer and no creatures: a simple
player that goes to the nearest cell it has not stood on, presses the use key, waits for what moves, picks up
batteries, rides lifts, and says whether the exit was reached and which doors never opened. It found three
faults in the first version of `Solve` (the far-side door above; a lift kept that sent itself away on one-use
calls and could not be called back; battery switches), all corrected.

Checked:

- 27 sources, four seeds, four sizes: 422 levels built, 414 counted walkable (6 pieces: 101 of 101; 12: 108
  of 108; 24: 107 of 108; 40: 98 of 105). **The walker reached the exit in all 414**, and, walking the whole
  of each, opened every one of the 17 doors that kept a lock. 19 lifts were set cycling; the walker rode
  lifts 123 times.
- The same with locks off: 414 of 414.
- 108 mixed levels (pairs and threes in each episode, two seeds, 20 pieces): the walker finished all 108. No
  door kept its lock in these.
- In the game, from the main menu: the new row shows; 1.1.1 seed 1 size 6 was started, the first door opened
  with the use key, and the locked door behind it gave no "door activated" and stayed shut. I then steered
  to the switch by screenshots and could not tell with certainty that I threw it, so **a locked door has not
  been seen to open in the game itself**; that it opens after its switch rests on the walker, which runs the
  same door and trigger code.
- The engine's tests: 331 run, none failed.

Not checked: a cycling lift seen and ridden in the game; the notice a locked door gives (none appeared when
I tried one); creatures on a cycling lift.

Known and left:

- The walker steps where floors differ by no more than 2 and does not jump down, as the generator reckons;
  neither knows about ledges a player could drop from, so some levels called not walkable may be.
- A switch may be far from its door: nothing tells the player which door a switch unlocked.
- The Python `join.py` has none of this.

## Seams: the gaps closed and a frame stood in the join (ALTEngine-update-223-349)

Edward: dress the level seams.

**What was wrong at a join.** Pieces are cut where their own level ran on unchanged, so neither side of a cut
has any wall in its plane. Joined to a different piece, two things showed:

- **Holes.** The two ceilings often stand at different heights, and nothing covered the wall between them:
  from the higher room one saw out of the level above the lower ceiling (black, or the far side of other
  rooms). The same below a floor where an opening is not level across. In the sweep below about one join cell
  in five had such a hole. This was so in every zip since 219.
- **No transition.** The walls change style from one cell to the next.

**What is done now** (`Join` in `src/Game/LevelGen.cpp`, OURS):

- **The holes are closed**: a wall from the lower ceiling to the higher, in the run of the cell under the
  higher ceiling, and a riser from the lower floor to the higher, with the plain wall panel of the level
  whose room they are seen from. Always on.
- **A frame is stood in the join** where the two pieces were not neighbours in their own level, and neither
  is a door (a door has its own frame): a jamb a quarter of a cell wide at each end of the opening and a
  lintel under the lower ceiling, a little under a fifth of a cell deep, as the levels' own bulkheads have.
  It is for the eye only; no cell is closed and nothing collides with it. Openings lower than a cell and a
  half get none. The new row **Frames At Joins** on the Explorer Mode screen (config `ExplorerSeamFrames`;
  `noframes` for `ALTLevelGenerate`) turns the frames off; the holes stay closed.
- **Lighting.** A face names a light. The walls the generator adds (these, and the walls across unused
  openings since 219) took the light of the panel they were copied from, which belongs to some other room and
  may be a switched or flickering one. They now take the light of the cell they stand in.

Checked:

- The sweep (27 sources, four seeds, four sizes): 422 levels built as before, 6076 joins; 5342 join cells
  given a wall above the lower ceiling, 332 a riser, 3846 joins a frame. No level went over the format's
  face or vertex count. The walker still finished all 414 counted walkable.
- 108 mixed levels: all built; every face's texture and light looked up in the files written and found.
- **In the game**, standing before a join and looking at it, with and without the change (a test hook put
  the start there; it is not in the zip): 1.1.1 seed 1, the first door (the holes above the door frame are
  walled) and a corridor join (the hole above is walled, and the frame stands in it, lit as the corridor);
  1.1.1 + 1.3.1 seed 3, a join between two corridors (frame on both sides and across the top).
- The engine's tests: 331 run, none failed.

Not checked: every kind of join by eye (I looked at four); a frame at a join on a slope; how a frame looks
from far off in the larger rooms; whether creatures or shots read oddly through a jamb (they pass through
it, as it is not in the collision grid).

Known and left:

- The frame uses the level's commonest plain wall panel, squeezed to the frame's width. It reads as a rib,
  not as a made doorway. (Changed in 224-350: see "Frame textures" below.)
- Floors and ceilings still change texture at the join with nothing between.
- Where a narrow piece's walls slope (the hexagonal corridors), the wedge beside the frame is not filled.

## Frame textures: the frame wears the level's own trim (ALTEngine-update-224-350)

Edward: frame textures.

**What was wrong.** The frame at a join wore the level's commonest plain wall panel. That panel is drawn for
a face a cell wide and a cell high; on a jamb a quarter of a cell wide it is squeezed four to one, and its
stripes and stains come out as blotches.

**What the levels do themselves.** Most levels have narrow upright faces of their own (posts, ribs, the
sides of door surrounds, the edges of bulkheads), and keep a texture for them. Counting, in each level, the
flat upright faces no wider than 192 units and at least twice as tall as wide, by texture:

- Colony and prison levels have between 8 and 147 such faces in one texture: plain dark steel in 1.1.x, a
  grey-green plate in 1.2.2, a striped girder in 2.1.1, a riveted plate in 2.3.x, and so on.
- The hive levels (3.2.x, 3.3.1, 3.5.x, 3.7.1, 3.8.1, 3.9.1) have six at most, and most have none. Their
  walls are grown, not built.

**What is done now** (`FrameFace` and the frames in `Join`, `src/Game/LevelGen.cpp`, OURS):

- `FrameFace` gives the first face of the texture a level's narrow upright faces wear most. Animated faces
  are left out, as their texture changes. Fewer than eight such faces and the level has no frame texture.
- A frame copies that face's record (texture and draw routine) and lays its corners in the same order, so
  the texture stands on a jamb as it stands on the level's own post. Along the lintel and its underside it
  is turned a quarter, to run along.
- A level with no frame texture keeps the plain wall panel, as before.
- In a mixed level each frame wears the trim of the level its first piece came from, as its plain wall did.
- The face behind a frame was the front's upside down. It is now the front in a mirror, the right way up.
  This holds for the plain wall panel too.

Of the 27 levels Explorer Mode cuts from, 17 have a frame texture of their own: 1.1.1, 1.1.2, 1.2.2, 1.3.1,
1.4.1, 1.5.4, 1.5.5, 1.6.1, 2.1.1, 2.1.2, 2.1.3, 2.2.2, 2.3.2, 2.4.2, 2.4.3, 2.6.2 and 2.6.3: every colony
and prison level. The ten hive levels keep the wall panel.

`ALTLevelGenerate` now says how many of its source levels have a trim of their own.

Checked:

- The sweep on the installed levels (27 sources, four seeds, four sizes): 422 levels built, 414 counted
  walkable, 3846 frames, the same as in 223-349, so nothing but the frames' faces changed. 2832 of the frames
  wear a trim of their level's own; 1014, in the hive levels, the wall panel. The walker finished all 414.
- 108 mixed levels: all built; every face's texture is in the graphics file written with it, but for the one
  face with texture 65535 that every level of the game carries.
- **In the game**, standing before a join, old and new (a test hook put the start there and chose the old
  texture; it is not in the zip): 2.1.1 seed 1 (a striped girder where a smeared panel stood), 2.3.2 seed 1
  (riveted plate on the jambs and along the lintel) and 1.1.1 seed 1 (plain dark steel). The picture is
  `docs/img/join_frames.jpg`, old on the left; its bottom row (1.1.1) is brightened to show at all.
- The engine's tests: 333 run, none failed. Two are new: the choice of the face, and a level with too few.

Not checked: the other fourteen levels' frames by eye; a mixed level's frames by eye; a frame whose trim is
drawn with a draw routine other than the plain one (every level's choice has routine 0).

Known and left:

- The hive levels have nothing better than the wall panel. A frame may simply not belong there; Frames At
  Joins off removes them, but for every level at once.
- 1.1.x's own posts are near black. The frame is true to the level and dull.
- The jamb's texture is stretched over the whole height of the opening, as the levels' own posts are.
- Floors and ceilings still change texture at the join; the wedges beside a frame where walls slope are
  still open.

## Ideas added with the catalogue (Edward, 20 December 2026): noted, not yet evaluated

- **Lay the options out so people can generate whatever they want**, with levels blending seamlessly. Proposed
  settings: seed; size (burst, standard, sprawl, maze, endless); biome (colony, prison, ship, weave); shape
  (corridors, rooms, loops, vertical); campaign (single level, short run, full run, the originals in random
  order); population; locks; mode (single player, co-op, deathmatch); original format on or off.
- **Export to the original level format**, as an option for players. A generated level is the same kind of data
  as an original one. It would have to keep to one texture set (shared, or packed from the textures used), the
  64 triggers and 64 commands, and sizes the original game accepts. What the DOS game tolerates beyond the
  disc's largest values is not known and needs testing there before export is promised.
- **A level editor, after the seeding systems.** It can start from the same catalogue: place pieces by hand,
  snap them at openings, then edit cells. The assembler's matching rule becomes the editor's snapping.

**Order of work proposed.** Edward goes through the catalogue (accept, rename, merge, refuse). Then: cut the
faces per piece and build one joined level file from two pieces, and walk through the join in the game; the
generator proper (heights, scripts renumbered, path nodes rebuilt, a sure route from start to exit, switches
before their doors); the seed screen and campaigns, then co-op and deathmatch on generated maps; export; the
editor.

## Already there

- **Co-operative play exists** (Multiplayer > Start Multiplayer Game > Game Mode: Co-operative): the story
  missions together, the level shared between the machines. Generated levels would need their seed sent in
  place of a level number.
