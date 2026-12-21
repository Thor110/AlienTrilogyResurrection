#pragma once

#include <filesystem>
#include <string>

// OURS: Explorer Mode. The generated level file that stands in for a level
// of the original while an Explorer run is on. main() sets it before the
// level starts and clears it when the run ends; GameplayScreen reads the
// level from this file instead of the installed one. The level's graphics,
// sounds, music and sprites are still the source level's own, found by its
// digits as always. Nothing is set unless Explorer Mode is started.
namespace ALTEngine::Game::GeneratedLevel
{
    struct State
    {
        bool active = false;
        std::string digits;              // the source level, "111"
        std::filesystem::path mapFile;   // the generated level file
        // The joined graphics file of a level made from several levels; empty
        // when the level uses its source's own.
        std::filesystem::path graphicsFile;
    };

    inline State& Current()
    {
        static State state;
        return state;
    }

    inline void Set(const std::string& digits, const std::filesystem::path& mapFile,
                    const std::filesystem::path& graphicsFile = {})
    {
        Current() = State{ true, digits, mapFile, graphicsFile };
    }

    inline void Clear() { Current() = State{}; }

    inline bool Active() { return Current().active; }

    // The generated file for this level, or null when the level is to be
    // read from the install as usual.
    inline const std::filesystem::path* PathFor(const std::string& digits)
    {
        const State& state = Current();
        return (state.active && state.digits == digits) ? &state.mapFile : nullptr;
    }

    // The joined graphics file for this level, or null when the level's own
    // is to be used.
    inline const std::filesystem::path* GraphicsFor(const std::string& digits)
    {
        const State& state = Current();
        return (state.active && state.digits == digits && !state.graphicsFile.empty()) ? &state.graphicsFile : nullptr;
    }
}
