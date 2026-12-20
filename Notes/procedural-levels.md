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
junctions, 254 rooms, 57 halls, 42 ramps, 39 lift pieces, 169 doors, 17 set pieces.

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
