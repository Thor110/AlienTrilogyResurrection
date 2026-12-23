// ALTLevelGenerate: builds a generated level file from one of the game's
// levels, as Explorer Mode does, so the result can be looked at or played
// without going through the menu.
//
//   ALTLevelGenerate <level.MAP> <seed> <pieces> <out.MAP> [noturn] [nocreatures] [nopickups] [nolocks] [noframes] [with <level.MAP>]...
//
// "with" adds a level whose pieces are mixed in (up to three). Each level's
// graphics file is read from beside it (L111LEV.MAP -> 111GFX.B16), and the
// joined graphics file is written beside the output with the extension .B16.
//   ALTLevelGenerate <level.MAP>            (says how the level cuts up)
#include "Game/LevelGen.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    std::vector<uint8_t> ReadAll(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    // L111LEV.MAP -> 111GFX.B16, in the same folder.
    std::filesystem::path GraphicsBeside(const std::filesystem::path& level)
    {
        const std::string name = level.filename().string();
        return level.parent_path() / (name.size() >= 4 ? name.substr(1, 3) + "GFX.B16" : "GFX.B16");
    }
}

int main(int argc, char** argv)
{
    namespace LG = ALTEngine::Game::LevelGen;
    if (argc != 2 && argc < 5)
    {
        std::cerr << "usage: ALTLevelGenerate <level.MAP> [<seed> <pieces> <out.MAP> [noturn] [nocreatures] [nopickups] [nolocks] [noframes] [with <level.MAP>]...]\n";
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) { std::cerr << "cannot open " << argv[1] << "\n"; return 1; }
    const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string error;
    if (argc == 2)
    {
        LG::SourceInfo info;
        if (!LG::Inspect(file, info, error)) { std::cerr << error << "\n"; return 1; }
        std::cout << info.pieces << " pieces, " << info.usable << " usable, start " << (info.hasStart ? "yes" : "no")
                  << ", exit " << (info.hasExit ? "yes" : "no") << "\n";
        return 0;
    }
    LG::Options options;
    options.seed = static_cast<uint32_t>(std::strtoul(argv[2], nullptr, 10));
    options.pieces = std::atoi(argv[3]);
    std::vector<std::filesystem::path> levels = { argv[1] };
    for (int i = 5; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "noturn") { options.turnPieces = false; }
        else if (a == "nocreatures") { options.creatures = false; }
        else if (a == "nopickups") { options.pickups = false; }
        else if (a == "nolocks") { options.lockedDoors = false; }
        else if (a == "noframes") { options.seamFrames = false; }
        else if (a == "with" && i + 1 < argc) { levels.push_back(argv[++i]); }
    }
    std::vector<LG::SourceFiles> sources;
    for (const auto& level : levels)
    {
        LG::SourceFiles f;
        f.level = ReadAll(level);
        if (f.level.empty()) { std::cerr << "cannot read " << level.string() << "\n"; return 1; }
        if (levels.size() > 1)
        {
            f.graphics = ReadAll(GraphicsBeside(level));
            if (f.graphics.empty()) { std::cerr << "cannot read " << GraphicsBeside(level).string() << "\n"; return 1; }
        }
        sources.push_back(std::move(f));
    }
    std::vector<uint8_t> out, graphics;
    LG::Report r;
    if (!LG::Generate(sources, options, out, graphics, r, error)) { std::cerr << error << "\n"; return 1; }
    std::ofstream(argv[4], std::ios::binary).write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    if (!graphics.empty())
    {
        std::filesystem::path beside = argv[4];
        beside.replace_extension(".B16");
        std::ofstream(beside, std::ios::binary).write(reinterpret_cast<const char*>(graphics.data()), static_cast<std::streamsize>(graphics.size()));
    }
    std::cout << r.pieces << " pieces (" << r.turned << " turned), " << r.joins << " joins, " << r.walls << " walled cells, "
              << r.cellsX << " x " << r.cellsZ << " cells, " << r.faces << " faces, " << r.doors << " doors, " << r.lifts << " lifts, "
              << r.creatures << " creatures, " << r.pickups << " pickups, " << r.objects << " objects, " << r.triggers << " triggers, "
              << r.commands << " commands (" << r.droppedCommands << " dropped), " << r.lockedDoors << " doors kept locked, " << r.unlockedDoors << " unlocked, " << r.liftsKept
              << " lifts kept, " << r.liftsCycling << " set cycling, " << r.seamHeaders << " seam headers, " << r.seamRisers << " seam risers, " << r.seamFrames << " seam frames (" << r.frameTextures << " of " << r.sources << " levels with a trim of their own), " << r.doorOpeners
              << " door openers added, " << r.stuckDoors << " doors stuck, " << r.pathNodes << " path nodes, attempt " << r.attempt;
    if (r.sources > 1)
    {
        std::cout << ", " << r.sources << " sources (" << r.piecesFromOthers << " pieces from the others, " << r.lightsApproximated
                  << " lights approximated)";
    }
    std::cout << ", exit " << (r.exitWalkable ? "walkable" : "not shown walkable") << "\n";
    return 0;
}
