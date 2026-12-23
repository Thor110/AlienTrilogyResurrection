#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// OURS: generated levels (Explorer Mode). Nothing here runs unless the
// player starts Explorer Mode; the original's levels are never changed.
//
// A level of the original is cut into pieces (straight runs, bends,
// junctions, rooms, doors), and a new level is put together from them by a
// seed: pieces are joined where their openings have the same width and
// height, raised or lowered so floors meet, and turned by quarter turns.
// The result is a level file in the original's own format (MAP0), so the
// rest of the engine loads and plays it as it does any level. The rules
// were worked out in tools/LevelCatalogue (Python) and are described in
// Notes/procedural-levels.md; this is the same method in the engine.
//
// With one source level the generated level's textures, lights, texture
// animations and door and lift models are that level's own. With more than
// one (see SourceFiles) the later levels' are renumbered to follow the
// first's.
namespace ALTEngine::Game::LevelGen
{
    struct Options
    {
        uint32_t seed = 1;
        int pieces = 12;          // how many pieces to aim for, before the dead ends are closed
        bool turnPieces = true;   // allow quarter turns
        bool creatures = true;    // keep the creatures the pieces hold
        bool pickups = true;      // keep the pickups the pieces hold
        bool lockedDoors = true;  // keep a door locked where its switch can be reached first
        bool seamFrames = true;   // stand a frame in a join between pieces that were not neighbours
    };

    struct Report
    {
        int pieces = 0, joins = 0, turned = 0, walls = 0;
        int cellsX = 0, cellsZ = 0, faces = 0, vertices = 0;
        int creatures = 0, pickups = 0, objects = 0, doors = 0, lifts = 0;
        int triggers = 0, commands = 0, droppedCommands = 0, pathNodes = 0, unlockedDoors = 0;
        // Doors given cells of their own to open them, and doors that could
        // not be given any (no room left in the trigger or command tables).
        int doorOpeners = 0, stuckDoors = 0;
        int lockedDoors = 0;      // doors that kept their lock: what unlocks each is reached before it
        int liftsKept = 0;        // lifts left as their level had them
        int liftsCycling = 0;     // lifts set going up and down by themselves
        int seamHeaders = 0;      // cells along a join given the wall above the lower ceiling
        int seamRisers = 0;       // ... and the riser below the higher floor
        int seamFrames = 0;       // joins given a frame
        int frameTextures = 0;    // source levels whose frames wear a trim of the level's own
        int attempt = 0;          // which try of the seed gave this level (0 the first)
        // More than one source level: how many, how many of the pieces came
        // from the levels after the first, and how many of their lights had
        // to take the nearest one in a full light table.
        int sources = 1, piecesFromOthers = 0, lightsApproximated = 0;
        bool hasExit = false;
        bool exitWalkable = false; // the exit can be walked to, through the doors and by the lifts
    };

    // How many pieces a level cuts into that the assembler can use, and
    // whether it has a start and an exit among them. A level with no usable
    // start or exit cannot be a source.
    struct SourceInfo
    {
        int pieces = 0, usable = 0;
        bool hasStart = false, hasExit = false;
    };
    bool Inspect(const std::vector<uint8_t>& levelFile, SourceInfo& out, std::string& error);

    // What a frame in a join wears. A level's own ribs, posts and door
    // surrounds are narrow upright faces, and most levels keep a texture for
    // them. The answer is the first face of the commonest such texture: a
    // flat upright face no wider than FRAME_WIDEST and at least twice as
    // tall as wide, not an animated one. -1 where the level has fewer than
    // FRAME_FEWEST of them (the hive levels have none): its frames then wear
    // the plain wall panel, as before. `uses` is how many faces wear it so.
    inline constexpr int FRAME_WIDEST = 192, FRAME_FEWEST = 8;
    int FrameFace(const std::vector<std::array<int16_t, 4>>& vertices,
                  const std::vector<std::array<uint8_t, 20>>& faces, int* uses = nullptr);

    // A level file (MAP0 or the install's trimmed MAPT) to a generated level
    // file (MAP0). The same file and options always give the same level.
    // False, with a reason, when no level with an exit could be built.
    bool Generate(const std::vector<uint8_t>& levelFile, const Options& options,
                  std::vector<uint8_t>& out, Report& report, std::string& error);

    // Pieces of more than one level in one generated level. The level starts
    // in the first source. A level file names its textures by number in one
    // graphics file, so the sources' graphics files are needed too, and a
    // graphics file comes out beside the level file: every source's texture
    // pages, one source after another (five pages each). The original's
    // levels have five pages; ALTEngine reads up to MAX_PAGES for a generated
    // level. With one source no graphics are needed and none are written:
    // the level uses its source's own.
    struct SourceFiles
    {
        std::vector<uint8_t> level;
        std::vector<uint8_t> graphics;
    };
    inline constexpr size_t MAX_SOURCES = 4;
    inline constexpr size_t MAX_PAGES = 20;
    bool Generate(const std::vector<SourceFiles>& sources, const Options& options,
                  std::vector<uint8_t>& outLevel, std::vector<uint8_t>& outGraphics,
                  Report& report, std::string& error);
}
