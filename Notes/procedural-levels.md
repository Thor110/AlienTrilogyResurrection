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

## Already there

- **Co-operative play exists** (Multiplayer > Start Multiplayer Game > Game Mode: Co-operative): the story
  missions together, the level shared between the machines. Generated levels would need their seed sent in
  place of a level number.
