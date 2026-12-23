#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace ALTEngine::Bootstrap { class Config; }

// OURS: Explorer Mode's setup screen. Reached from the main menu when
// Options > Modern > Explorer Mode is on. Every choice the level generator
// takes (Game/LevelGen.h) is set here, and kept in the config file.
namespace ALTEngine::Screens
{
    // The levels a generated level can be made from: the campaign levels
    // that gave a level with a walkable exit for every seed tried
    // (Notes/procedural-levels.md lists the ones that did not).
    const std::vector<std::string>& ExplorerSources();

    struct ExplorerSettings
    {
        static constexpr int MIN_PIECES = 4;
        static constexpr int MAX_PIECES = 40;

        uint32_t seed = 1;
        // An index into ExplorerSources(), or -1 for "any": the seed picks.
        int source = -1;
        int pieces = 12;
        // How many levels the pieces come from: 1, or up to MAX_MIX with the
        // others picked by the seed from the same episode as the first.
        static constexpr int MAX_MIX = 3;
        int mix = 1;
        bool turnPieces = true;
        bool creatures = true;
        bool pickups = true;
        bool lockedDoors = true;
        bool seamFrames = true;
        // After a level's exit: on to the next seed, or back to this screen.
        bool endless = true;

        void Load(const ALTEngine::Bootstrap::Config& config);
        void Save(ALTEngine::Bootstrap::Config& config) const;

        // The source level's digits for a seed: the chosen one, or one
        // picked by the seed when the choice is "any".
        std::string SourceFor(uint32_t levelSeed) const;

        // Every source for a seed, the first being SourceFor's: with Mix
        // Levels on, the others are levels of the same episode (the same
        // objects and sounds), picked by the seed and all different.
        std::vector<std::string> SourcesFor(uint32_t levelSeed) const;
    };

    struct ExplorerResult
    {
        bool windowClosed = false;
        bool start = false;
    };

    class ExplorerScreen
    {
    public:
        // `message` is shown under the rows: the last level played, or why
        // one could not be built.
        static ExplorerResult Run(const std::filesystem::path& cdDirectory, ExplorerSettings& settings,
                                  const std::string& message);
    };
}
