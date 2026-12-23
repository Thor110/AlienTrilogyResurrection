#include "ExplorerScreen.h"
#include "MenuBackground.h"
#include "MenuStyle.h"
#include "TextFieldEditor.h"
#include "../Audio/SfxPlayer.h"
#include "../Bootstrap/AppWindow.h"
#include "../Bootstrap/Config.h"
#include "../Bootstrap/Font8x8.h"
#include "../Bootstrap/Gamepad.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <random>

namespace ALTEngine::Screens
{
    using ALTEngine::Audio::SfxId;
    using ALTEngine::Audio::SfxPlayer;
    using ALTEngine::Bootstrap::AppWindow;
    using ALTEngine::Bootstrap::Color;
    using ALTEngine::Bootstrap::ComputeMenuScale;
    using ALTEngine::Bootstrap::DrawBitmapText;
    using ALTEngine::Bootstrap::TextHeight;
    using ALTEngine::Bootstrap::TextWidth;

    namespace
    {
        using namespace MenuStyle;
        constexpr Color COLOR_EDITING{ 235, 235, 235, 255 };

        std::string Dotted(const std::string& digits)
        {
            if (digits.size() != 3) { return digits; }
            return std::string(1, digits[0]) + "." + digits[1] + "." + digits[2];
        }

        // Digits only, and no more than fits 32 bits.
        uint32_t SeedFromText(const std::string& text, uint32_t fallback)
        {
            std::string digits;
            for (char c : text) { if (c >= '0' && c <= '9') { digits += c; } }
            if (digits.empty()) { return fallback; }
            const unsigned long long value = std::strtoull(digits.c_str(), nullptr, 10);
            return static_cast<uint32_t>(std::min<unsigned long long>(value, 0xffffffffull));
        }

        int IntOr(const ALTEngine::Bootstrap::Config& config, const char* key, int fallback)
        {
            const auto stored = config.Get(key);
            if (!stored || stored->empty()) { return fallback; }
            return std::atoi(stored->c_str());
        }
    }

    const std::vector<std::string>& ExplorerSources()
    {
        static const std::vector<std::string> sources = {
            "111", "112", "122", "131", "141", "154", "155", "161",
            "211", "212", "213", "222", "232", "242", "243", "262", "263",
            "321", "322", "323", "324", "331", "351", "352", "353", "381", "391",
        };
        return sources;
    }

    void ExplorerSettings::Load(const ALTEngine::Bootstrap::Config& config)
    {
        if (const auto stored = config.Get("ExplorerSeed")) { seed = SeedFromText(*stored, seed); }
        source = -1;
        if (const auto stored = config.Get("ExplorerSource"))
        {
            const auto& sources = ExplorerSources();
            const auto found = std::find(sources.begin(), sources.end(), *stored);
            if (found != sources.end()) { source = static_cast<int>(found - sources.begin()); }
        }
        pieces = std::clamp(IntOr(config, "ExplorerPieces", pieces), MIN_PIECES, MAX_PIECES);
        mix = std::clamp(IntOr(config, "ExplorerMix", 1), 1, MAX_MIX);
        turnPieces = IntOr(config, "ExplorerTurnPieces", 1) != 0;
        creatures = IntOr(config, "ExplorerCreatures", 1) != 0;
        pickups = IntOr(config, "ExplorerPickups", 1) != 0;
        lockedDoors = IntOr(config, "ExplorerLockedDoors", 1) != 0;
        seamFrames = IntOr(config, "ExplorerSeamFrames", 1) != 0;
        endless = IntOr(config, "ExplorerEndless", 1) != 0;
    }

    void ExplorerSettings::Save(ALTEngine::Bootstrap::Config& config) const
    {
        config.Set("ExplorerSeed", std::to_string(seed));
        config.Set("ExplorerSource", source < 0 ? std::string("Any") : ExplorerSources()[static_cast<size_t>(source)]);
        config.Set("ExplorerPieces", std::to_string(pieces));
        config.Set("ExplorerMix", std::to_string(mix));
        config.Set("ExplorerTurnPieces", turnPieces ? "1" : "0");
        config.Set("ExplorerCreatures", creatures ? "1" : "0");
        config.Set("ExplorerPickups", pickups ? "1" : "0");
        config.Set("ExplorerLockedDoors", lockedDoors ? "1" : "0");
        config.Set("ExplorerSeamFrames", seamFrames ? "1" : "0");
        config.Set("ExplorerEndless", endless ? "1" : "0");
    }

    std::string ExplorerSettings::SourceFor(uint32_t levelSeed) const
    {
        const auto& sources = ExplorerSources();
        if (source >= 0 && source < static_cast<int>(sources.size())) { return sources[static_cast<size_t>(source)]; }
        // The seed spread out first, so that seeds one apart do not walk the
        // list in order.
        uint32_t mixed = levelSeed * 2654435761u;
        mixed ^= mixed >> 15;
        return sources[mixed % sources.size()];
    }

    std::vector<std::string> ExplorerSettings::SourcesFor(uint32_t levelSeed) const
    {
        std::vector<std::string> chosen = { SourceFor(levelSeed) };
        std::vector<std::string> others;
        for (const std::string& digits : ExplorerSources())
        {
            if (digits != chosen[0] && digits[0] == chosen[0][0]) { others.push_back(digits); }
        }
        uint32_t state = levelSeed * 2246822519u + 374761393u;
        while (static_cast<int>(chosen.size()) < mix && !others.empty())
        {
            state ^= state >> 13; state *= 3266489917u; state ^= state >> 16;
            const size_t pick = state % others.size();
            chosen.push_back(others[pick]);
            others.erase(others.begin() + static_cast<std::ptrdiff_t>(pick));
        }
        return chosen;
    }

    ExplorerResult ExplorerScreen::Run(const std::filesystem::path& cdDirectory, ExplorerSettings& settings,
                                       const std::string& message)
    {
        AppWindow& app = AppWindow::Instance();
        if (!app.EnsureCreated()) { return { true, false }; }
        SDL_Renderer* renderer = app.Renderer();

        int bgW = 0, bgH = 0;
        SDL_Texture* background = LoadMenuBackground(cdDirectory, renderer, 1, bgW, bgH);

        enum Row { START, SEED, RANDOM, SOURCE, MIX, SIZE, TURN, CREATURES, PICKUPS, LOCKS, FRAMES, RUN, ROWS };
        int cursor = START;
        const int sourceCount = static_cast<int>(ExplorerSources().size());
        std::mt19937 random(std::random_device{}());

        auto step = [&](int delta) {
            switch (cursor)
            {
            case SEED:
                // Wraps, so that every seed can be reached by stepping.
                settings.seed += static_cast<uint32_t>(delta);
                break;
            case SOURCE:
                // -1 ("any") and then each level in turn.
                settings.source = ((settings.source + 1 + delta + sourceCount + 1) % (sourceCount + 1)) - 1;
                break;
            case MIX:
                settings.mix = ((settings.mix - 1 + delta + ExplorerSettings::MAX_MIX) % ExplorerSettings::MAX_MIX) + 1;
                break;
            case SIZE:
                settings.pieces = std::clamp(settings.pieces + delta, ExplorerSettings::MIN_PIECES,
                                             ExplorerSettings::MAX_PIECES);
                break;
            case TURN: settings.turnPieces = !settings.turnPieces; break;
            case CREATURES: settings.creatures = !settings.creatures; break;
            case PICKUPS: settings.pickups = !settings.pickups; break;
            case LOCKS: settings.lockedDoors = !settings.lockedDoors; break;
            case FRAMES: settings.seamFrames = !settings.seamFrames; break;
            case RUN: settings.endless = !settings.endless; break;
            default: return;
            }
            SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
        };

        TextFieldEditor editor;
        ExplorerResult result;
        bool running = true;
        while (running)
        {
            SDL_Event event;
            while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
            {
                if (event.type == SDL_EVENT_QUIT) { result.windowClosed = true; running = false; break; }

                if (editor.IsEditing())
                {
                    editor.HandleEvent(event);
                    if (!editor.IsEditing()) { settings.seed = SeedFromText(editor.Value(), settings.seed); }
                    continue;
                }
                if (event.type != SDL_EVENT_KEY_DOWN) { continue; }
                switch (event.key.key)
                {
                case SDLK_UP:
                    cursor = (cursor + ROWS - 1) % ROWS;
                    SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                    break;
                case SDLK_DOWN:
                    cursor = (cursor + 1) % ROWS;
                    SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                    break;
                case SDLK_LEFT: step(-1); break;
                case SDLK_RIGHT: step(1); break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                    SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                    if (cursor == START) { result.start = true; running = false; }
                    else if (cursor == SEED) { editor.BeginEdit(std::to_string(settings.seed), 10); }
                    else if (cursor == RANDOM) { settings.seed = static_cast<uint32_t>(random()); }
                    else { step(1); }
                    break;
                case SDLK_ESCAPE:
                    running = false;
                    SfxPlayer::Play(SfxId::MenuBack, cdDirectory);
                    break;
                default:
                    break;
                }
            }
            if (!running) { break; }

            DrawMenuBackground(renderer, background, bgW, bgH);
            const int scale = ComputeMenuScale(renderer);
            const int lineHeight = TextHeight(scale) + scale * 6;
            const int margin = scale * 8;
            int windowW = 0, windowH = 0;
            SDL_GetRenderOutputSize(renderer, &windowW, &windowH);

            const std::string title = "EXPLORER MODE";
            DrawBitmapText(renderer, title, (windowW - TextWidth(title, scale)) / 2, margin, scale, COLOR_CURSOR);

            const int rowY = margin + lineHeight * 3;
            auto row = [&](int index, const std::string& text, bool editing = false) {
                Color colour = COLOR_DIM;
                if (cursor == index) { colour = editing ? COLOR_EDITING : SelectedTextColor(); }
                DrawBitmapText(renderer, text, margin, rowY + lineHeight * index, scale, colour);
            };
            const auto onOff = [](bool on) { return std::string(on ? "On" : "Off"); };
            const bool editingSeed = cursor == SEED && editor.IsEditing();
            row(START, "Start");
            row(SEED, "Seed: " + (editingSeed ? editor.Value() : std::to_string(settings.seed)), editingSeed);
            row(RANDOM, "New Random Seed");
            row(SOURCE, "Level Pieces From: "
                            + (settings.source < 0
                                   ? "Any (" + Dotted(settings.SourceFor(settings.seed)) + " for this seed)"
                                   : Dotted(ExplorerSources()[static_cast<size_t>(settings.source)])));
            {
                std::string text = "Mix Levels: ";
                if (settings.mix <= 1) { text += "Off"; }
                else
                {
                    const std::vector<std::string> all = settings.SourcesFor(settings.seed);
                    text += std::to_string(settings.mix) + " (";
                    for (size_t i = 0; i < all.size(); ++i) { text += (i ? ", " : "") + Dotted(all[i]); }
                    text += " for this seed)";
                }
                row(MIX, text);
            }
            row(SIZE, "Size (" + std::to_string(ExplorerSettings::MIN_PIECES) + "-"
                          + std::to_string(ExplorerSettings::MAX_PIECES) + " pieces): " + std::to_string(settings.pieces));
            row(TURN, "Turn Pieces: " + onOff(settings.turnPieces));
            row(CREATURES, "Creatures: " + onOff(settings.creatures));
            row(PICKUPS, "Pickups: " + onOff(settings.pickups));
            row(LOCKS, "Locked Doors: " + onOff(settings.lockedDoors));
            row(FRAMES, "Frames At Joins: " + onOff(settings.seamFrames));
            row(RUN, std::string("After The Exit: ") + (settings.endless ? "Next Seed" : "Back Here"));

            static const char* const HELP[ROWS] = {
                "BUILD THE LEVEL AND PLAY IT",
                "ENTER TO TYPE A SEED. THE SAME SEED AND CHOICES GIVE THE SAME LEVEL",
                "ENTER FOR A SEED PICKED AT RANDOM",
                "THE LEVEL WHOSE ROOMS, TEXTURES AND CREATURES ARE USED",
                "PIECES OF TWO OR THREE LEVELS OF ONE EPISODE IN ONE LEVEL. IT STARTS IN THE FIRST",
                "HOW MANY PIECES THE LEVEL IS BUILT FROM",
                "PIECES MAY BE TURNED BY QUARTER TURNS. OFF: AS THEY LIE IN THE LEVEL",
                "OFF: THE PIECES COME WITHOUT THEIR CREATURES",
                "OFF: THE PIECES COME WITHOUT THEIR PICKUPS",
                "ON: A DOOR STAYS LOCKED WHERE ITS SWITCH COMES FIRST. OFF: NONE IS LOCKED",
                "ON: A FRAME STANDS WHERE TWO PIECES MEET. OFF: THE WALLS JUST CHANGE",
                "NEXT SEED: AN ENDLESS RUN, WEAPONS KEPT. BACK HERE: ONE LEVEL",
            };
            DrawBitmapText(renderer, HELP[cursor], margin, rowY + lineHeight * (ROWS + 1), scale, COLOR_CURSOR);
            if (!message.empty())
            {
                DrawBitmapText(renderer, message, margin, rowY + lineHeight * (ROWS + 2), scale, COLOR_DIM);
            }

            SDL_RenderPresent(renderer);
        }

        if (background) { SDL_DestroyTexture(background); }
        return result;
    }
}
