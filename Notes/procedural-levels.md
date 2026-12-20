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
- **Vents.** 724 vent cells (cell attribute 6, the brown squares on the game's map) in 172 pieces; they stay in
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
