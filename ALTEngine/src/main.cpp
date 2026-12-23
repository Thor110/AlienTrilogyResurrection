#include <cstdio>
#include <iostream>
#include <optional>

#include "Audio/SfxPlayer.h"
#include "Bootstrap/FsUtil.h"
#include "Bootstrap/MuthurConsole.h"
#include "Bootstrap/ModernSettings.h"
#include "Bootstrap/AppWindow.h"
#include "Bootstrap/Config.h"
#include "Bootstrap/DiscLocator.h"
#include "Bootstrap/GameLocator.h"
#include "Bootstrap/GameplaySettings.h"
#include "Bootstrap/AudioSettings.h"
#include "Bootstrap/KeyBindings.h"
#include "Bootstrap/Strings.h"
#include "Bootstrap/ImageDisplay.h"
#include "Bootstrap/InstallPipeline.h"
#include "Bootstrap/Localization.h"
#include "Bootstrap/PlatformPaths.h"
#include "Bootstrap/RenderSettings.h"
#include "Bootstrap/ResolutionSettings.h"
#include "Formats/BootSequence.h"
#include "Game/DemoPlayback.h"
#include "Screens/MultiplayerResultsScreen.h"
#include "Formats/SplashImageLoader.h"
#include "Menu/MenuController.h"
#include "Renderer/ModelPreview.h"
#include "Renderer/ModelRenderer.h"
#include "Screens/PickupSystem.h"
#include "Screens/GameOverSequence.h"
#include "Screens/GameplayScreen.h"
#include "Screens/MissionBriefingScreen.h"
#include "Screens/MultiplayerScreens.h"
#include "Net/Session.h"

// SDL's entry point: on Windows a windowed program starts at WinMain, which
// SDL provides and which calls main below (the release has no command
// window - see ALTENGINE_CONSOLE in CMakeLists.txt). Elsewhere it changes
// nothing.
#include <SDL3/SDL_main.h>
#if defined(_WIN32) && !defined(ALTENGINE_CONSOLE)
#include <io.h>
#endif

#include <algorithm>
#include "Screens/SaveSlotScreen.h"
#include "Screens/EndLevelPromptScreen.h"
#include "Screens/MissionAssessmentScreen.h"
#include "Formats/LevelList.h"
#include "Game/Progression.h"
#include "Game/SaveGame.h"
#include "Game/GeneratedLevel.h"
#include "Game/LevelGen.h"
#include "Menu/MenuTree.h"
#include "Screens/ExplorerScreen.h"
#include <fstream>
#include <iterator>
#include <vector>
#include "Video/OverrideVideo.h"
#include "Video/VideoPlayer.h"
#include "Bootstrap/Gamepad.h"

using namespace ALTEngine::Bootstrap;
using namespace ALTEngine::Formats;
using namespace ALTEngine::Video;
using namespace ALTEngine::Menu;
using namespace ALTEngine::Screens;

namespace
{
    // A console app launched by double-clicking in Explorer closes its
    // window the instant main() returns, which hides any diagnostic
    // output entirely - looks exactly like "nothing happened". Pause
    // before any early-exit path so that's not a dead end while debugging.
    void PauseBeforeExit()
    {
#if defined(_WIN32) && !defined(ALTENGINE_CONSOLE)
        // No command window to keep open: the readout is in altengine.log.
        return;
#else
        std::cout << "\nPress Enter to close...";
        std::cin.get();
#endif
    }

    // THE COMMAND WINDOW, TURNED OFF (Windows release; ALTENGINE_CONSOLE in
    // CMakeLists.txt turns it back on for testing). Everything it showed -
    // std::cout and std::cerr, and SDL's log, which on Windows only reaches a
    // console - goes to altengine.log beside the executable, made afresh at
    // every start, so a player can still send it with a bug report.
    void LogToFileWithoutConsole()
    {
#if defined(_WIN32) && !defined(ALTENGINE_CONSOLE)
        const std::filesystem::path logPath = ALTEngine::Bootstrap::ExecutableDirectory() / "altengine.log";
        if (_wfreopen(logPath.wstring().c_str(), L"w", stdout))
        {
            std::setvbuf(stdout, nullptr, _IONBF, 0);   // all of it there, even if the game stops short
            _dup2(_fileno(stdout), _fileno(stderr));
            std::setvbuf(stderr, nullptr, _IONBF, 0);
        }
        SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority, const char* message) {
            std::fprintf(stdout, "%s\n", message);
        }, nullptr);
#endif
    }

    enum class CampaignEnd { BackToMenu, WindowClosed };

    // OURS: how an Explorer Mode run ended.
    enum class ExplorerEnd { BackToSetup, LeftForCampaign, WindowClosed };

    // An installed level file, "L111LEV.MAP", in whichever SECT folder holds it.
    std::optional<std::filesystem::path> FindLevelFile(const std::filesystem::path& cdDirectory, const std::string& digits)
    {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(cdDirectory, ec))
        {
            if (!entry.is_directory()) { continue; }
            if (ALTEngine::Bootstrap::PathText(entry.path().filename()).rfind("SECT", 0) != 0) { continue; }
            const std::filesystem::path candidate = entry.path() / ("L" + digits + "LEV.MAP");
            std::error_code existsEc;
            if (std::filesystem::exists(candidate, existsEc)) { return candidate; }
        }
        return std::nullopt;
    }

    std::vector<uint8_t> ReadWholeFile(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    // "1.1.1" -> "111".
    std::string DigitsOf(const std::string& code)
    {
        std::string digits;
        for (char c : code) { if (c >= '0' && c <= '9') { digits += c; } }
        return digits;
    }

    // "111" -> "1.1.1", for a level that is not in the manifest.
    std::string DottedOf(const std::string& digits)
    {
        std::string dotted;
        for (char c : digits)
        {
            if (!dotted.empty()) { dotted += '.'; }
            dotted += c;
        }
        return dotted;
    }

    // GraphicsViewer.cs tries these extensions in this order, since which
    // one's actually present varies by file/edition. Same here.
    std::optional<std::filesystem::path> ResolveGfxFile(const std::filesystem::path& gfxDir, const std::string& baseName)
    {
        for (const char* ext : { ".BND", ".B16", ".16" })
        {
            std::filesystem::path candidate = gfxDir / (baseName + ext);
            std::error_code ec;
            if (std::filesystem::exists(candidate, ec)) { return candidate; }
        }
        return std::nullopt;
    }

    // Shows CD/GFX/LEGAL - the first thing in the documented boot order
    // (data/BootSequence.json). Returns false only if the user closed the
    // window outright (treated the same as DirectoryBrowser's abort).
    bool ShowLegalSplash(const std::filesystem::path& cdDirectory)
    {
        std::filesystem::path gfxDir = cdDirectory / "GFX";
        std::filesystem::path palPath = cdDirectory / "PALS" / "LEGAL.PAL";

        auto bndPath = ResolveGfxFile(gfxDir, "LEGAL");
        if (!bndPath.has_value())
        {
            std::cout << "Could not find LEGAL graphics file under " << ALTEngine::Bootstrap::PathText(gfxDir) << " - skipping splash.\n";
            return true;
        }
        std::error_code ec;
        if (!std::filesystem::exists(palPath, ec))
        {
            std::cout << "Could not find " << ALTEngine::Bootstrap::PathText(palPath) << " - skipping splash.\n";
            return true;
        }

        try
        {
            SplashImage image = SplashImageLoader::Load(*bndPath, palPath, /*paletteTrimmed*/ false);
            std::cout << "Showing LEGAL splash (" << image.width << "x" << image.height << ")...\n";
            return ImageDisplay::Show(image.rgba, image.width, image.height, /*maxDurationMs*/ 5000);
        }
        catch (const std::exception& e)
        {
            std::cout << "Failed to load/show LEGAL splash: " << e.what() << "\n";
            return true; // don't abort the whole boot over a missing splash
        }
    }

    // Plays the intro videos data/BootSequence.json lists, in its order
    // (the original's four if the file is missing), each resolved for
    // `language` via FindLocalizedVideo (falling back to another language's
    // video when the disc has no such file). A missing file is skipped, same
    // philosophy as ShowLegalSplash - only an actual window-close aborts the
    // boot.
    bool PlayIntroVideos(const std::filesystem::path& cdDirectory, Language language)
    {
        std::filesystem::path aviDir = cdDirectory / "AVI";
        const std::vector<std::string> baseNames =
            ALTEngine::Formats::BootSequence::LoadVideos(ExecutableDirectory() / "data" / "BootSequence.json");

        for (const std::string& baseName : baseNames)
        {
            if (auto overridePath = FindOverrideVideo(cdDirectory, baseName))
            {
                std::cout << "Playing override " << overridePath->string() << "...\n";
                if (!VideoPlayer::Play(*overridePath))
                {
                    return false; // window closed - abort boot
                }
                continue;
            }

            const auto path = ALTEngine::Bootstrap::FindLocalizedVideo(aviDir, baseName, language);
            if (!path)
            {
                std::cout << "Could not find " << baseName << ".AVI in any language in "
                          << ALTEngine::Bootstrap::PathText(aviDir) << " - skipping.\n";
                continue;
            }

            std::cout << "Playing " << ALTEngine::Bootstrap::PathText(path->filename()) << "...\n";
            if (!VideoPlayer::Play(*path))
            {
                return false; // window closed - abort boot
            }
        }
        return true;
    }
}

int main(int, char**)
{
#ifndef ALTENGINE_VERSION
#define ALTENGINE_VERSION "unknown"
#endif
    // The boot's readout, on the game window (MU/TH/UR style) as well as
    // altengine.log (or the command window, in a console build): finding the
    // game, installing it, the patches. Ends, and gives the window back, after
    // RunPatches below.
    LogToFileWithoutConsole();
    std::optional<ALTEngine::Bootstrap::MuthurConsole> muthur;
    muthur.emplace("MU/TH/UR 9000 - ALTENGINE " ALTENGINE_VERSION);
    std::cout << "ALTEngine " ALTENGINE_VERSION " boot starting...\n";

    Config config;
    std::cout << "Config file: " << ALTEngine::Bootstrap::PathText(config.FilePath()) << "\n";

    GameLocator locator(config);
    std::cout << "Locating install directory...\n";

    if (!locator.TryAutoLocate().has_value())
    {
        DiscLocateResult disc = DiscLocator::FindDisc();
        if (disc.found)
        {
            std::filesystem::path destination = ExecutableDirectory() / "GameData";
            std::cout << "Found disc at " << ALTEngine::Bootstrap::PathText(disc.discRoot) << "\n";
            if (InstallFromDisc(disc.discRoot, destination))
            {
                config.Set("GameDirectory", ALTEngine::Bootstrap::PathText(destination));
            }
        }
    }

    LocateResult result = locator.Locate();
    if (!result.success)
    {
        std::cout << "No install directory selected. Aborting.\n";
        ALTEngine::Bootstrap::MuthurConsole::WaitForKeyAtEnd();
        muthur.reset();
        ALTEngine::Renderer::ModelRenderer::Shutdown();
        AppWindow::Instance().Shutdown();
        PauseBeforeExit();
        return 1;
    }

    std::cout << "Installation directory: " << ALTEngine::Bootstrap::PathText(result.gameDirectory) << "\n";

    std::filesystem::path cdDirectory = result.gameDirectory / "CD";

    // Patching happens as part of installation (InstallFromDisc), and again
    // here on every launch: a fix added to Patches.json after the game was
    // installed never reached the files otherwise. Every patch checks its own
    // bytes first, so one already in place is left alone ("already applied")
    // and the pass costs a few file reads.
    RunPatches(cdDirectory);
    muthur.reset();
    if (ALTEngine::Bootstrap::MuthurConsole::QuitRequested())
    {
        ALTEngine::Renderer::ModelRenderer::Shutdown();
        AppWindow::Instance().Shutdown();
        return 0;
    }

    // The player's loadout, owned here so it can persist across levels.
    ALTEngine::Screens::PlayerInventoryState playerInventory;

    // Launching a level FROM THE MENU always starts a fresh loadout - the
    // pistol and nothing else, which is the original's behaviour.
    //
    // Carrying a loadout is from one level into the NEXT one; it never carries
    // anything into a level launched from the main menu, which is the start of
    // a new run. When it did, turning on the Fully Loaded cheat once left 999
    // rounds in the inventory permanently - disabling cheats and restarting
    // the level did not clear it, because nothing ever reset the struct again
    // (Edward, 2026).
    auto prepareInventory = []( ALTEngine::Screens::PlayerInventoryState& inv) {
        inv = ALTEngine::Screens::PlayerInventoryState{};
    };

    // Level to level, the weapons and ammunition simply go with the player -
    // the original's own behaviour. It was a Modern option ("Keep Items") on
    // the mistaken belief that the original took them away each level; it
    // never did (Edward, 2026).

    // Must happen before anything below could possibly call Tr() -
    // LoadedLanguagePacks() only ever initializes its cache once, on
    // first use, so setting this any later would have no effect
    // (Edward, 2026: "move the LANGUAGE folder to GameData\CD\LANGUAGE
    // so that it sits alongside the original language files").
    ALTEngine::Bootstrap::SetLanguagePackDirectory(cdDirectory);

    if (!ShowLegalSplash(cdDirectory))
    {
        std::cout << "Boot window closed. Aborting.\n";
        ALTEngine::Renderer::ModelRenderer::Shutdown();
        AppWindow::Instance().Shutdown();
        PauseBeforeExit();
        return 1;
    }

    // Language now actually persists (Edward, 2026) - LanguageSettings
    // needs `config`, which already exists by this point, so it's
    // constructed here rather than alongside renderSettings/
    // resolutionSettings below.
    LanguageSettings languageSettings(config);
    Language language = languageSettings.Get();

    if (!PlayIntroVideos(cdDirectory, language))
    {
        std::cout << "Boot window closed. Aborting.\n";
        ALTEngine::Renderer::ModelRenderer::Shutdown();
        AppWindow::Instance().Shutdown();
        PauseBeforeExit();
        return 1;
    }

    RenderSettings renderSettings(config);
    ResolutionSettings resolutionSettings(config);
    DifficultySettings difficultySettings(config);
    CameraSwaySettings cameraSwaySettings(config);
    KeyBindings keyBindings(config);
    AudioSettings audioSettings(config);
    ALTEngine::Audio::SfxPlayer::SetVolume(audioSettings.SfxVolume());

    // Applied once, here, rather than than every time MenuController::Run
    // is re-entered (which would flicker the window every time the
    // player returns to the menu from gameplay) - EnsureCreated always
    // creates the window fullscreen regardless of what was last saved,
    // so a persisted Windowed/Borderless preference needs reapplying
    // explicitly on boot, or it's silently lost every restart.
    AppWindow::Instance().SetVSync(renderSettings.VSync());
    {
        auto savedResolution = resolutionSettings.Get();
        DisplayMode displayMode = renderSettings.GetDisplayMode();
        if (savedResolution.has_value())
        {
            if (displayMode == DisplayMode::Fullscreen)
            {
                // SetDisplayMode alone only switches which kind of
                // fullscreen is active - the exclusive resolution
                // itself needs setting separately, same as the menu's
                // own Resolution handling does.
                AppWindow::Instance().ApplyFullscreenResolution(savedResolution->first, savedResolution->second);
            }
            AppWindow::Instance().SetDisplayMode(displayMode, savedResolution->first, savedResolution->second);
        }
        else
        {
            AppWindow::Instance().SetDisplayMode(displayMode);
        }
    }

    SetSaveDirectory(ExecutableDirectory() / "Saves");
    const std::vector<LevelListEntry> levelList = LoadLevelList("data/LevelManifest.json");

    auto closeAndExit = [&]() {
        std::cout << "Boot window closed. Aborting.\n";
        ALTEngine::Renderer::ModelRenderer::Shutdown();
        AppWindow::Instance().Shutdown();
        PauseBeforeExit();
        return 1;
    };

    // Plays from `startDigits` until the player quits, dies, runs out of
    // campaign or closes the window: briefing, level, assessment, the
    // end-of-level prompt, then the next level in LevelManifest.json order.
    // A save loaded from the pause menu restarts the loop at the saved level.
    auto playCampaign = [&](std::string digits) -> CampaignEnd {
        // Modern: Level Timer. The run's total: every level played to its
        // assessment since this game was started or a save was loaded, failed
        // missions included, as they are played again. A save loaded starts a
        // new total; a broken run is added up by hand.
        double runSeconds = 0.0;
        while (true)
        {
            const auto entry = ALTEngine::Game::Progression::Find(levelList, digits);
            const std::string dotted = entry ? entry->dottedCode : DottedOf(digits);
            std::cout << "Starting level " << dotted << "\n";

            // The briefing is not just presentation - it preloads PICKMOD and
            // OBJ3D, without which no object has a model to draw. Multiplayer
            // maps have no briefing text, so they get the preload alone.
            const bool multiplayerLevel = entry ? entry->multiplayer : (!digits.empty() && digits[0] == '9');
            if (!multiplayerLevel)
            {
                MissionBriefingResult briefing = MissionBriefingScreen::Run(cdDirectory, language, dotted);
                if (briefing.windowClosed) { return CampaignEnd::WindowClosed; }
            }
            else
            {
                MissionBriefingScreen::PreloadObjectModels(cdDirectory, language);
            }

            // The loadout as the level starts (FUN_00017c44 at 0x115ad): a
            // failed mission goes back to it (FUN_00017c58, 0x1189c).
            const ALTEngine::Screens::PlayerInventoryState levelStartInventory = playerInventory;
            GameplayResult played = GameplayScreen::Run(cdDirectory, language, dotted, keyBindings, audioSettings,
                                                        renderSettings, resolutionSettings, difficultySettings,
                                                        cameraSwaySettings, languageSettings, &playerInventory);
            switch (played.outcome)
            {
            case GameplayOutcome::WindowClosed:
                return CampaignEnd::WindowClosed;
            case GameplayOutcome::ExitGame:
            case GameplayOutcome::PlayerDied:
                return CampaignEnd::BackToMenu;
            case GameplayOutcome::LoadGame:
            {
                auto save = ALTEngine::Game::SaveGame::Read(SaveDirectory(), played.loadSlot);
                if (!save) { return CampaignEnd::BackToMenu; }
                difficultySettings.Set(static_cast<Difficulty>(save->difficulty));
                playerInventory = save->inventory;
                digits = save->levelDigits;
                SetPendingRestore(save->levelDigits, save->snapshot);
                runSeconds = 0.0;
                continue;
            }
            case GameplayOutcome::LevelComplete:
                break;
            }

            // The assessment and where it leads (FUN_00014f44): a failed
            // mission is played again, and 85% or more opens the bonus level
            // that follows, if there is one. A level outside the original's
            // campaign goes on in manifest order.
            namespace PG = ALTEngine::Game::Progression;
            const int campaignIndex = PG::CampaignIndex(digits);
            const auto assessment = PG::Assess(played.tally, campaignIndex);
            MissionAssessmentStats stats;
            stats.aliensPercent = static_cast<float>(assessment.aliensPercent);
            stats.secretsPercent = static_cast<float>(assessment.secretsPercent);
            stats.missionPercent = static_cast<float>(assessment.missionPercent);
            stats.requiredPercent = assessment.requiredPercent;
            stats.levelDigits = digits;
            runSeconds += played.levelSeconds;
            {
                ALTEngine::Bootstrap::Config timerConfig;
                ALTEngine::Bootstrap::ModernSettings modern(timerConfig);
                stats.showTimes = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::LevelTimer);
            }
            stats.levelSeconds = played.levelSeconds;
            stats.runSeconds = runSeconds;
            if (stats.showTimes)
            {
                std::cout << "Level time " << FormatRunTime(played.levelSeconds) << ", run "
                          << FormatRunTime(runSeconds) << "\n";
            }
            // After a bonus level, and after each of L321-L325, the original
            // shows neither the assessment nor the Continue / Save / Quit
            // prompt (FUN_00014f44, 0x15057-0x150f3: straight to the fade-out);
            // the grading still decides what comes next.
            const bool quietEnd = campaignIndex >= 0 && PG::SkipsAssessment(campaignIndex);
            if (!quietEnd && MissionAssessmentScreen::Run(cdDirectory, stats, language).windowClosed) { return CampaignEnd::WindowClosed; }
            std::cout << "Assessment: aliens " << assessment.aliensPercent << "%, secrets " << assessment.secretsPercent
                      << "%, mission " << assessment.missionPercent << "% (needs more than "
                      << assessment.requiredPercent << "%), grade " << assessment.grade << "\n";

            std::optional<ALTEngine::Formats::LevelListEntry> next;
            int nextIndex = -1;
            if (campaignIndex >= 0)
            {
                nextIndex = PG::NextCampaignIndex(campaignIndex, assessment.grade);
                if (nextIndex == campaignIndex)
                {
                    std::cout << "Mission failed - level " << dotted << " again.\n";
                    playerInventory = ALTEngine::Screens::Pickups::RetryInventory(levelStartInventory, playerInventory);
                }
                if (nextIndex < PG::CAMPAIGN_LENGTH)
                {
                    next = PG::Find(levelList, PG::CAMPAIGN_ORDER[nextIndex]);
                    if (!next)
                    {
                        // A level the manifest doesn't list: its digits are enough.
                        ALTEngine::Formats::LevelListEntry unlisted;
                        unlisted.digits = PG::CAMPAIGN_ORDER[nextIndex];
                        unlisted.dottedCode = DottedOf(unlisted.digits);
                        next = unlisted;
                    }
                    if (PG::IsBonusLevel(nextIndex)) { std::cout << "Bonus level opened: " << next->dottedCode << "\n"; }
                }
            }
            else
            {
                next = PG::NextLevel(levelList, digits);
            }
            if (!next)
            {
                // The campaign's end: GAMEOVER.AVI, the ending (video 12, when
                // the level number reaches 0x23 - single player only).
                if (campaignIndex >= 0 && nextIndex >= PG::CAMPAIGN_LENGTH)
                {
                    if (!ALTEngine::Screens::GameOverSequence::PlayOne(cdDirectory, language,
                                                                       ALTEngine::Screens::GAME_COMPLETE_VIDEO))
                    {
                        return CampaignEnd::WindowClosed;
                    }
                }
                std::cout << "No level after " << dotted << " - back to the main menu.\n";
                return CampaignEnd::BackToMenu;
            }

            // Saving from the prompt checkpoints the NEXT level.
            ALTEngine::Game::SaveData checkpoint;
            checkpoint.name = ALTEngine::Game::SaveGame::DefaultName(next->digits);
            checkpoint.levelDigits = next->digits;
            checkpoint.difficulty = static_cast<int>(difficultySettings.Get());
            checkpoint.inventory = playerInventory;
            SetCheckpoint(checkpoint);

            // The Modern "Skip End Level Screen" option goes straight on to the
            // next mission without offering Continue / Save / Quit.
            bool skipPrompt = false;
            {
                ALTEngine::Bootstrap::Config modernConfig;
                ALTEngine::Bootstrap::ModernSettings modern(modernConfig);
                skipPrompt = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::SkipEndLevelScreen);
            }
            if (!skipPrompt && !quietEnd)
            {
                EndLevelPromptResult prompt = EndLevelPromptScreen::Run(cdDirectory);
                if (prompt.windowClosed) { return CampaignEnd::WindowClosed; }
                if (prompt.choice == EndLevelPromptChoice::Quit) { return CampaignEnd::BackToMenu; }
            }
            // A new chapter opens with its film (FUN_00010e38): S1_2.AVI as
            // the level number becomes 12, S2_3.AVI as it becomes 22 (videos
            // 10 and 11). They were never played.
            if (nextIndex == 12 || nextIndex == 22)
            {
                if (!ALTEngine::Screens::GameOverSequence::PlayOne(cdDirectory, language, nextIndex == 12 ? "S1_2" : "S2_3"))
                {
                    return CampaignEnd::WindowClosed;
                }
            }
            digits = next->digits;
        }
    };

    // OURS: Explorer Mode. One level after another, each built from the seed
    // (Game::LevelGen) out of an installed level and written to the Explorer
    // folder beside the saves; the installed levels are not touched. The
    // level plays as its source level does, with that level's graphics,
    // sounds and music. There is no briefing and no assessment: the source
    // level's would describe a level that is not this one. On the exit an
    // endless run goes on to the next seed, with the weapons kept.
    auto playExplorer = [&](const ALTEngine::Screens::ExplorerSettings& explorer, std::string& message) -> ExplorerEnd {
        namespace LG = ALTEngine::Game::LevelGen;
        namespace GL = ALTEngine::Game::GeneratedLevel;
        // Cleared however the run ends, so that no other level is replaced.
        struct ClearOnExit { ~ClearOnExit() { ALTEngine::Game::GeneratedLevel::Clear(); } } clearOnExit;

        const std::filesystem::path folder = ExecutableDirectory() / "Explorer";
        prepareInventory(playerInventory);
        uint32_t seed = explorer.seed;
        int levelsDone = 0;
        while (true)
        {
            // The level for this seed. With "any" as the source, a level that
            // gives nothing for this seed passes the turn to the next in the
            // list; a chosen level is the player's choice and is reported.
            // With Mix Levels on, the levels after the first are picked by
            // the seed from the first's episode.
            const auto& sources = ALTEngine::Screens::ExplorerSources();
            const std::vector<std::string> wanted = explorer.SourcesFor(seed);
            std::string digits = wanted[0];
            const size_t tries = explorer.source < 0 ? sources.size() : 1;
            const size_t at = static_cast<size_t>(std::find(sources.begin(), sources.end(), digits) - sources.begin());
            std::vector<uint8_t> generated, generatedGraphics;
            std::vector<std::string> used;
            LG::Report report;
            std::string error = "no level file";
            bool built = false;
            // The size asked for first; should it give nothing, the sizes
            // nearest to it, so that a run is not ended by one awkward seed.
            // The order is fixed, so a seed still always gives the same level.
            int usedPieces = explorer.pieces;
            static constexpr int SIZE_STEPS[] = { 0, 2, -2, 4, -4, 6, -6, 8, -8 };
            for (int sizeStep : SIZE_STEPS)
            {
                const int pieces = explorer.pieces + sizeStep;
                if (pieces < ALTEngine::Screens::ExplorerSettings::MIN_PIECES
                    || pieces > ALTEngine::Screens::ExplorerSettings::MAX_PIECES) { continue; }
                for (size_t n = 0; n < tries && !built; ++n)
                {
                    digits = sources[(at + n) % sources.size()];
                    // The first source, then the others the seed picked (less
                    // any that is now the first, or of another episode).
                    used = { digits };
                    for (size_t w = 1; w < wanted.size(); ++w)
                    {
                        if (wanted[w] != digits && wanted[w][0] == digits[0]) { used.push_back(wanted[w]); }
                    }
                    std::vector<LG::SourceFiles> files;
                    bool allThere = true;
                    for (const std::string& each : used)
                    {
                        const auto installed = FindLevelFile(cdDirectory, each);
                        if (!installed) { allThere = false; break; }
                        LG::SourceFiles f;
                        f.level = ReadWholeFile(*installed);
                        if (used.size() > 1) { f.graphics = ReadWholeFile(installed->parent_path() / (each + "GFX.B16")); }
                        files.push_back(std::move(f));
                    }
                    if (!allThere) { error = "the level file is not installed"; continue; }
                    LG::Options options;
                    options.seed = seed;
                    options.pieces = pieces;
                    options.turnPieces = explorer.turnPieces;
                    options.creatures = explorer.creatures;
                    options.pickups = explorer.pickups;
                    options.lockedDoors = explorer.lockedDoors;
                    options.seamFrames = explorer.seamFrames;
                    built = LG::Generate(files, options, generated, generatedGraphics, report, error);
                    usedPieces = pieces;
                }
                if (built) { break; }
            }
            if (built && usedPieces != explorer.pieces)
            {
                std::cout << "Explorer Mode: size " << explorer.pieces << " gave no level for seed " << seed
                          << "; size " << usedPieces << " used\n";
            }
            const std::string dotted = DottedOf(digits);
            if (!built)
            {
                std::cout << "Explorer Mode: seed " << seed << " from " << dotted << ": " << error << "\n";
                message = "NO LEVEL FOR SEED " + std::to_string(seed) + " FROM " + dotted + ". TRY ANOTHER SEED, SIZE OR LEVEL";
                return ExplorerEnd::BackToSetup;
            }

            // The files are named by their sources, not as a level of the
            // game is: fixes that go by a level's file name are not for these,
            // and what is read once and kept by path (the door and lift
            // models, the texture pages) depends on the sources alone.
            std::string stem = "EXP";
            std::string fromText;
            for (const std::string& each : used) { stem += "_" + each; fromText += (fromText.empty() ? "" : " + ") + DottedOf(each); }
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            const std::filesystem::path file = folder / (stem + ".MAP");
            const std::filesystem::path graphicsFile = generatedGraphics.empty() ? std::filesystem::path() : folder / (stem + ".B16");
            {
                std::ofstream out(file, std::ios::binary | std::ios::trunc);
                out.write(reinterpret_cast<const char*>(generated.data()), static_cast<std::streamsize>(generated.size()));
                bool ok = static_cast<bool>(out);
                if (ok && !graphicsFile.empty())
                {
                    // The same sources always give the same graphics file, so
                    // one that is there already is left alone.
                    std::error_code sizeEc;
                    if (!std::filesystem::exists(graphicsFile, sizeEc)
                        || std::filesystem::file_size(graphicsFile, sizeEc) != generatedGraphics.size())
                    {
                        std::ofstream g(graphicsFile, std::ios::binary | std::ios::trunc);
                        g.write(reinterpret_cast<const char*>(generatedGraphics.data()), static_cast<std::streamsize>(generatedGraphics.size()));
                        ok = static_cast<bool>(g);
                    }
                }
                if (!ok)
                {
                    message = "THE LEVEL COULD NOT BE WRITTEN TO THE EXPLORER FOLDER";
                    return ExplorerEnd::BackToSetup;
                }
            }
            std::cout << "Explorer Mode: seed " << seed << " from " << fromText << ": " << report.pieces << " pieces ("
                      << report.turned << " turned, " << report.piecesFromOthers << " from the levels after the first), "
                      << report.cellsX << " x " << report.cellsZ << " cells, "
                      << report.creatures << " creatures, " << report.pickups << " pickups, " << report.doors
                      << " doors (" << report.lockedDoors << " locked), " << report.lifts << " lifts (" << report.liftsCycling
                      << " set cycling), exit " << (report.exitWalkable ? "walkable" : "not shown walkable") << std::endl;
            message = "LAST LEVEL: SEED " + std::to_string(seed) + " FROM " + fromText;

            GL::Set(digits, file, graphicsFile);
            MissionBriefingScreen::PreloadObjectModels(cdDirectory, language);
            GameplayResult played = GameplayScreen::Run(cdDirectory, language, dotted, keyBindings, audioSettings,
                                                        renderSettings, resolutionSettings, difficultySettings,
                                                        cameraSwaySettings, languageSettings, &playerInventory);
            GL::Clear();
            switch (played.outcome)
            {
            case GameplayOutcome::WindowClosed:
                return ExplorerEnd::WindowClosed;
            case GameplayOutcome::ExitGame:
                return ExplorerEnd::BackToSetup;
            case GameplayOutcome::PlayerDied:
                message += levelsDone > 0 ? ". DIED AFTER " + std::to_string(levelsDone) + " LEVELS" : ". DIED";
                return ExplorerEnd::BackToSetup;
            case GameplayOutcome::LoadGame:
            {
                // A save is of the campaign: the run ends and the campaign
                // takes over at the saved level.
                auto save = ALTEngine::Game::SaveGame::Read(SaveDirectory(), played.loadSlot);
                if (!save) { return ExplorerEnd::BackToSetup; }
                difficultySettings.Set(static_cast<Difficulty>(save->difficulty));
                playerInventory = save->inventory;
                SetPendingRestore(save->levelDigits, save->snapshot);
                return playCampaign(save->levelDigits) == CampaignEnd::WindowClosed ? ExplorerEnd::WindowClosed
                                                                                    : ExplorerEnd::LeftForCampaign;
            }
            case GameplayOutcome::LevelComplete:
                break;
            }
            ++levelsDone;
            message += ". EXIT REACHED";
            if (!explorer.endless) { return ExplorerEnd::BackToSetup; }
            ++seed;   // wraps to 0 after the last seed
        }
    };

    std::vector<int> mainPath = { 0 };
    // Where the attract cycle is (DAT_000a62e8, 0..5 - Game::DemoPlayback).
    size_t attractStep = 0;

    while (true)
    {
        MenuResult menuResult = MenuController::Run(cdDirectory, renderSettings, resolutionSettings, difficultySettings,
                                                      cameraSwaySettings, languageSettings, keyBindings, audioSettings, language, mainPath);
        if (menuResult.windowClosed)
        {
            std::cout << "Boot window closed. Aborting.\n";
            ALTEngine::Renderer::ModelRenderer::Shutdown();
            AppWindow::Instance().Shutdown();
            PauseBeforeExit();
            return 1;
        }
        std::cout << "Menu selection: " << menuResult.action << "\n";

        if (menuResult.action == "Exit")
        {
            // Escape at the main menu root - previously fell through
            // unrecognized here, so the loop just called
            // MenuController::Run() again, which explains both observed
            // symptoms exactly: never actually quit, and restarted the
            // music (MusicPlayer::PlayLooped runs again at the top of
            // Run()).
            break;
        }

        if (menuResult.action == "Multiplayer")
        {
            // One multiplayer level, as host or guest, until the player leaves
            // or the game ends; then back to the multiplayer menu.
            auto playMultiplayer = [&](ALTEngine::Net::Session& session) -> bool {
                ALTEngine::Screens::PlayerInventoryState netInventory;
                namespace PG = ALTEngine::Game::Progression;
                // The host's Modern and Testing choices, for every player, for
                // as long as the game lasts (Bootstrap::SessionRules).
                const ALTEngine::Bootstrap::SessionRulesScope rulesInForce(session.Rules());
                std::cout << "Multiplayer: playing by the host's rules (Modern features 0x" << std::hex
                          << session.Rules().modernFeatures << std::dec << ", weapon pacing "
                          << static_cast<int>(session.Rules().weaponPacing) << ")\n";
                // While a screen between levels is up, the session is read
                // every frame: nobody times out, and what the others do in the
                // meantime waits for the level (and is caught up there, under
                // its syncing screen).
                const auto keepAlive = [&]() { session.Update(static_cast<double>(SDL_GetTicks()) / 1000.0); };
                while (true)
                {
                    const std::string digits = session.Level();
                    const uint16_t serial = session.LevelSerial();
                    session.DropStaleEvents();
                    if (session.Coop())
                    {
                        // The story missions keep their briefing.
                        MissionBriefingResult briefing = MissionBriefingScreen::Run(cdDirectory, language, DottedOf(digits), keepAlive);
                        if (briefing.windowClosed) { session.Stop(); return false; }
                        if (!session.Connected()) { session.Stop(); return true; }
                        // The host moved on while it was read (a guest who
                        // came in at the very end): that level, then.
                        if (session.LevelSerial() != serial)
                        {
                            if (session.Level().empty()) { session.Stop(); return true; }
                            continue;
                        }
                    }
                    else
                    {
                        MissionBriefingScreen::PreloadObjectModels(cdDirectory, language);
                    }
                    GameplayResult played = GameplayScreen::Run(cdDirectory, language, DottedOf(digits), keyBindings,
                                                                audioSettings, renderSettings, resolutionSettings,
                                                                difficultySettings, cameraSwaySettings, languageSettings,
                                                                &netInventory, &session);
                    if (played.outcome == GameplayOutcome::WindowClosed) { session.Stop(); return false; }
                    // A deathmatch over: the scores (FUN_0001560c).
                    if (!session.Coop())
                    {
                        std::vector<ALTEngine::Screens::MultiplayerResultsPlayer> scores;
                        std::vector<int> slots;
                        const auto& roster = session.GetRoster();
                        for (int slot = 0; slot < ALTEngine::Net::MAX_PLAYERS; ++slot)
                        {
                            if (roster.players[static_cast<size_t>(slot)].used) { slots.push_back(slot); }
                        }
                        for (int slot : slots)
                        {
                            const auto& entry = roster.players[static_cast<size_t>(slot)];
                            ALTEngine::Screens::MultiplayerResultsPlayer p;
                            p.name = entry.name.empty() ? ("PLAYER" + std::to_string(slot + 1)) : entry.name;
                            p.number = slot + 1;
                            p.score = entry.frags;
                            for (int other : slots) { p.kills.push_back(session.Kills()[static_cast<size_t>(slot)][static_cast<size_t>(other)]); }
                            scores.push_back(p);
                        }
                        if (!ALTEngine::Screens::MultiplayerResultsScreen::Run(cdDirectory, language, digits, scores, keepAlive))
                        {
                            session.Stop();
                            return false;
                        }
                    }
                    // A game goes on while its levels are finished: a deathmatch
                    // by someone getting out (or the time running out),
                    // co-operative by every player reaching the exit together.
                    // Leaving by the menu ends it here, after the scores
                    // (0x117f1).
                    if (played.outcome != GameplayOutcome::LevelComplete || !session.Connected())
                    {
                        session.Stop();
                        return true;
                    }

                    // DEATHMATCH: THE NEXT MAP (FUN_00010e38, 0x1187d on). The
                    // scores have been read; each machine says so, and the game
                    // goes on once all have, or after twelve seconds (0x348
                    // ticks). The original has every machine count up to the
                    // next level by itself; here the host names it, as for a
                    // co-operative game. OURS: after the tenth map comes the
                    // first again - the original tests no bound there.
                    if (!session.Coop())
                    {
                        session.ReportResultsDone();
                        if (session.GetRole() == ALTEngine::Net::Session::Role::Host)
                        {
                            const Uint64 waitStart = SDL_GetTicks();
                            while (!session.AllResultsDone()
                                   && static_cast<double>(SDL_GetTicks() - waitStart) / 1000.0 < ALTEngine::Net::Session::RESULTS_WAIT_SECONDS)
                            {
                                SDL_Event event;
                                while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
                                {
                                    if (event.type == SDL_EVENT_QUIT) { session.Stop(); return false; }
                                }
                                keepAlive();
                                SDL_Delay(10);
                            }
                            const int map = (digits.size() == 3 && digits[2] >= '0' && digits[2] <= '9') ? digits[2] - '0' : 0;
                            const std::string nextDigits = "90" + std::to_string((map + 1) % 10);
                            std::cout << "Deathmatch: level " << digits << " done, next " << nextDigits << "\n";
                            session.AdvanceLevel(nextDigits);
                            continue;
                        }
                    }

                    // The assessment, as after any story mission: this player's
                    // own (the creatures and objects are everyone's, the
                    // secrets their own), tagged as a co-operative game.
                    if (session.Coop())
                    {
                        const int index = PG::CampaignIndex(digits);
                        const auto assessment = PG::Assess(played.tally, index);
                        MissionAssessmentStats stats;
                        stats.aliensPercent = static_cast<float>(assessment.aliensPercent);
                        stats.secretsPercent = static_cast<float>(assessment.secretsPercent);
                        stats.missionPercent = static_cast<float>(assessment.missionPercent);
                        stats.requiredPercent = assessment.requiredPercent;
                        stats.levelDigits = digits;
                        stats.coop = true;
                        if (MissionAssessmentScreen::Run(cdDirectory, stats, language, keepAlive).windowClosed)
                        {
                            session.Stop();
                            return false;
                        }
                    }

                    // CO-OPERATIVE: the next story mission. The host chooses
                    // it: the campaign's next level, by the host's own
                    // assessment (a bonus level opens on 85% or more), but
                    // never the same one again - a mission failed on one
                    // machine is not failed for all, as each runs its own
                    // creatures.
                    if (session.GetRole() == ALTEngine::Net::Session::Role::Host)   // (co-operative: a deathmatch's host has gone on above)
                    {
                        std::string nextDigits;
                        const int index = PG::CampaignIndex(digits);
                        if (index >= 0)
                        {
                            const int grade = std::max(1, PG::Assess(played.tally, index).grade);
                            const int next = PG::NextCampaignIndex(index, grade);
                            if (next < PG::CAMPAIGN_LENGTH) { nextDigits = PG::CAMPAIGN_ORDER[next]; }
                        }
                        std::cout << "Co-operative: level " << digits << " done, next "
                                  << (nextDigits.empty() ? std::string("none - the campaign is over") : nextDigits) << "\n";
                        session.AdvanceLevel(nextDigits);
                        if (nextDigits.empty())
                        {
                            // Say it a few times before leaving, so the guests hear.
                            for (int i = 0; i < 20; ++i) { session.Update(static_cast<double>(SDL_GetTicks()) / 1000.0); SDL_Delay(50); }
                            session.Stop();
                            return true;
                        }
                    }
                    else
                    {
                        // A guest waits for the host to name the next level
                        // (it may already have); Escape leaves the game.
                        bool leave = false;
                        while (session.LevelSerial() == serial && session.Connected())
                        {
                            SDL_Event event;
                            while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
                            {
                                if (event.type == SDL_EVENT_QUIT) { session.Stop(); return false; }
                                if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) { leave = true; }
                            }
                            if (leave) { break; }
                            session.Update(static_cast<double>(SDL_GetTicks()) / 1000.0);
                            session.DropStaleEvents();   // keeps what the next level has sent already
                            SDL_Delay(10);
                        }
                        if (leave || !session.Connected() || session.Level().empty())
                        {
                            if (session.Coop() && session.Connected() && session.Level().empty()) { std::cout << "Co-operative: the campaign is over\n"; }
                            session.Stop();
                            return true;
                        }
                    }
                }
            };
            static std::string typedAddress;
            MultiplayerSettings mpSettings;
            // The name and look are kept between sessions.
            if (auto stored = config.Get("MultiplayerName"); stored && !stored->empty()) { mpSettings.playerName = *stored; }
            if (auto stored = config.Get("MultiplayerSkin"))
            {
                for (int k = 0; k < static_cast<int>(ALTEngine::Net::Skin::Count); ++k)
                {
                    if (*stored == ALTEngine::Net::SkinName(static_cast<ALTEngine::Net::Skin>(k))) { mpSettings.skin = k; }
                }
            }
            // The host's player limit and bots, kept too.
            auto readInt = [&](const char* key, int fallback, int lo, int hi) {
                if (auto stored = config.Get(key))
                {
                    try { return std::clamp(std::stoi(*stored), lo, hi); } catch (...) {}
                }
                return fallback;
            };
            mpSettings.playerLimit = readInt("MultiplayerPlayerLimit", 4, ALTEngine::Net::MIN_PLAYER_LIMIT, ALTEngine::Net::MAX_PLAYERS);
            mpSettings.botCount = readInt("MultiplayerBots", 0, 0, MultiplayerSettings::MaxBots(mpSettings.playerLimit));
            if (mpSettings.botCount > 0 && mpSettings.botCount < 3) { mpSettings.botCount = 0; }
            mpSettings.botSkill = readInt("MultiplayerBotSkill", 3, 1, 5);
            mpSettings.gameMode = readInt("MultiplayerGameMode", 0, 0, static_cast<int>(ALTEngine::Net::GameMode::Count) - 1);
            mpSettings.coopMission = readInt("MultiplayerCoopMission", 0, 0, ALTEngine::Game::Progression::CAMPAIGN_LENGTH - 1);
            const auto chosenSkin = [&]() {
                return static_cast<ALTEngine::Net::Skin>(
                    std::clamp(mpSettings.skin, 0, static_cast<int>(ALTEngine::Net::Skin::Count) - 1));
            };
            int multiplayerCursor = 0;
            bool inMultiplayerMenu = true;
            bool windowClosed = false;
            while (inMultiplayerMenu)
            {
                MultiplayerMainResult mainResult = MultiplayerMainScreen::Run(cdDirectory, multiplayerCursor);
                if (mainResult.windowClosed) { windowClosed = true; break; }

                switch (mainResult.choice)
                {
                case MultiplayerMainChoice::StartGame:
                {
                    MultiplayerStartResult r = MultiplayerStartScreen::Run(cdDirectory, mpSettings);
                    if (r.windowClosed) { windowClosed = true; inMultiplayerMenu = false; break; }
                    config.Set("MultiplayerPlayerLimit", std::to_string(mpSettings.playerLimit));
                    config.Set("MultiplayerBots", std::to_string(mpSettings.botCount));
                    config.Set("MultiplayerBotSkill", std::to_string(mpSettings.botSkill));
                    config.Set("MultiplayerGameMode", std::to_string(mpSettings.gameMode));
                    config.Set("MultiplayerCoopMission", std::to_string(mpSettings.coopMission));
                    if (!r.startedGame) { break; }
                    const auto mode = static_cast<ALTEngine::Net::GameMode>(mpSettings.gameMode);
                    const bool coop = mode == ALTEngine::Net::GameMode::Coop;
                    // Host: "Start at level" 1-10 is L900-L909; co-operative
                    // starts on the chosen story mission.
                    const int startIndex = std::clamp(mpSettings.startLevel, 1, 10) - 1;
                    const std::string digits = coop
                        ? std::string(ALTEngine::Game::Progression::CAMPAIGN_ORDER[std::clamp(
                              mpSettings.coopMission, 0, ALTEngine::Game::Progression::CAMPAIGN_LENGTH - 1)])
                        : "90" + std::to_string(startIndex);
                    ALTEngine::Net::Session session;
                    if (!session.StartHost(mpSettings.gameName.empty() ? mpSettings.playerName : mpSettings.gameName,
                                           digits, mpSettings.playerName, ALTEngine::Net::DEFAULT_PORT, chosenSkin()))
                    {
                        std::cout << "Multiplayer: could not host on port " << ALTEngine::Net::DEFAULT_PORT << "\n";
                        break;
                    }
                    session.SetGameMode(mode);
                    // The options that change how the game plays are the
                    // host's, for everyone (ModernSettings::NetworkRuleFor).
                    {
                        ALTEngine::Bootstrap::SessionRules hostRules;
                        hostRules.modernFeatures = ALTEngine::Bootstrap::ModernSettings(config).SharedFeatureBits();
                        hostRules.weaponPacing = static_cast<uint8_t>(ALTEngine::Bootstrap::WeaponPacingSettings(config).GetHere());
                        session.SetRules(hostRules);
                    }
                    session.SetPlayerLimit(mpSettings.playerLimit);
                    // Deathmatch: how long before the exit switch works.
                    session.SetMinGameLength(mpSettings.minGameLength);
                    // No bots in a co-operative game (for now).
                    session.SetBots(coop ? 0 : mpSettings.botCount, mpSettings.botSkill);
                    std::cout << "Multiplayer: hosting " << ALTEngine::Net::GameModeName(mode) << ", level " << digits
                              << " on port " << session.Port() << ", up to " << session.PlayerLimit() << " players, "
                              << session.BotsWanted() << " bots\n";
                    session.SetQuickChat(mpSettings.messages);
                    // The waiting room: whoever joins is seen there, and the
                    // host starts the game.
                    session.OpenLobby();
                    {
                        const MultiplayerLobbyResult lobby = MultiplayerLobbyScreen::Run(cdDirectory, session);
                        if (lobby.windowClosed) { session.Stop(); windowClosed = true; inMultiplayerMenu = false; break; }
                        if (!lobby.started) { session.Stop(); break; }
                    }
                    if (!playMultiplayer(session)) { windowClosed = true; inMultiplayerMenu = false; }
                    break;
                }
                case MultiplayerMainChoice::JoinGame:
                {
                    MultiplayerJoinResult r = MultiplayerJoinScreen::Run(cdDirectory, typedAddress);
                    if (r.windowClosed) { windowClosed = true; inMultiplayerMenu = false; break; }
                    if (!r.chosen) { break; }
                    const auto address = ALTEngine::Net::Resolve(r.address, ALTEngine::Net::DEFAULT_PORT);
                    if (!address) { std::cout << "Multiplayer: can't read the address " << r.address << "\n"; break; }
                    ALTEngine::Net::Session session;
                    if (!session.StartJoin(*address, mpSettings.playerName, chosenSkin())) { break; }
                    std::cout << "Multiplayer: joining " << address->ToString() << "\n";
                    // Wait for the host's welcome (or its refusal, or nothing).
                    bool waiting = true;
                    std::string refusal;   // why we were kept out, to show
                    while (waiting)
                    {
                        SDL_Event event;
                        while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
                        {
                            if (event.type == SDL_EVENT_QUIT) { windowClosed = true; waiting = false; }
                            else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) { waiting = false; }
                        }
                        session.Update(static_cast<double>(SDL_GetTicks()) / 1000.0);
                        for (const auto& e : session.TakeEvents())
                        {
                            if (e.kind == ALTEngine::Net::Event::Kind::Rejected)
                            {
                                refusal = JoinRefusedText(e.reason, e.hostVersion);
                                std::cout << "Multiplayer: " << refusal << "\n";
                                waiting = false;
                            }
                        }
                        if (session.Connected()) { break; }
                        if (session.GetRole() == ALTEngine::Net::Session::Role::None) { waiting = false; }
                        SDL_Delay(10);
                    }
                    if (windowClosed) { inMultiplayerMenu = false; break; }
                    if (!waiting || !session.Connected())
                    {
                        session.Stop();
                        if (!refusal.empty() && !MultiplayerNoticeScreen::Run(cdDirectory, "COULD NOT JOIN THE GAME", refusal))
                        {
                            windowClosed = true;
                            inMultiplayerMenu = false;
                        }
                        break;
                    }
                    std::cout << "Multiplayer: in as player " << session.LocalSlot() + 1 << ", "
                              << ALTEngine::Net::GameModeName(session.Mode()) << ", level " << session.Level() << "\n";
                    session.SetQuickChat(mpSettings.messages);
                    // A game not yet started: wait with the others.
                    if (session.InLobby())
                    {
                        const MultiplayerLobbyResult lobby = MultiplayerLobbyScreen::Run(cdDirectory, session);
                        if (lobby.windowClosed) { session.Stop(); windowClosed = true; inMultiplayerMenu = false; break; }
                        if (!lobby.started)
                        {
                            const bool hostWent = !session.Connected();
                            session.Stop();
                            if (hostWent && !MultiplayerNoticeScreen::Run(cdDirectory, "THE GAME WAS CANCELLED", "THE HOST LEFT BEFORE THE GAME STARTED."))
                            {
                                windowClosed = true;
                                inMultiplayerMenu = false;
                            }
                            break;
                        }
                    }
                    if (!playMultiplayer(session)) { windowClosed = true; inMultiplayerMenu = false; }
                    break;
                }
                case MultiplayerMainChoice::Options:
                {
                    MultiplayerSubResult r = MultiplayerOptionsScreen::Run(cdDirectory, mpSettings);
                    if (r.windowClosed) { windowClosed = true; inMultiplayerMenu = false; }
                    config.Set("MultiplayerName", mpSettings.playerName);
                    config.Set("MultiplayerSkin", ALTEngine::Net::SkinName(chosenSkin()));
                    break;
                }
                case MultiplayerMainChoice::Back:
                default:
                    inMultiplayerMenu = false;
                    break;
                }
            }
            if (windowClosed)
            {
                std::cout << "Boot window closed. Aborting.\n";
                ALTEngine::Renderer::ModelRenderer::Shutdown();
                AppWindow::Instance().Shutdown();
                PauseBeforeExit();
                return 1;
            }
            // Back on the main menu, which the original's multiplayer pages
            // never left: no fade in.
            MenuController::SkipNextFadeIn();
            continue; // Escape/Back - return to the main menu, not exit
        }

        // The main menu left alone: the next step of the attract cycle - the
        // title sequence again, or a level's demo (Game::DemoPlayback).
        if (menuResult.action == "Attract")
        {
            namespace DP = ALTEngine::Game::DemoPlayback;
            // Moved on before it is read (0x13784): the first is 1.1.1's demo.
            attractStep = (attractStep + 1) % DP::CYCLE.size();
            const char* demoLevel = DP::CYCLE[attractStep];
            if (!demoLevel)
            {
                if (!PlayIntroVideos(cdDirectory, language)) { return closeAndExit(); }
                continue;
            }
            std::filesystem::path demoFile = cdDirectory / "GFX" / DP::FileName(demoLevel);
            if (auto found = ALTEngine::Bootstrap::FindEntryCaseInsensitive(cdDirectory / "GFX", DP::FileName(demoLevel)))
            {
                demoFile = *found;
            }
            std::vector<uint16_t> words = DP::Load(demoFile);
            if (words.empty())
            {
                std::cout << "Demo " << DP::FileName(demoLevel) << " not found - skipped.\n";
                continue;
            }
            std::cout << "Attract demo: level " << DottedOf(demoLevel) << "\n";
            // The lowest difficulty (0x1097e), put back afterwards; a new
            // game's loadout; no briefing (its models are loaded all the same).
            const Difficulty heldDifficulty = difficultySettings.Get();
            difficultySettings.Set(Difficulty::AcidReign);
            ALTEngine::Screens::PlayerInventoryState demoInventory;
            MissionBriefingScreen::PreloadObjectModels(cdDirectory, language);
            GameplayScreen::SetDemo(std::move(words));
            GameplayResult played = GameplayScreen::Run(cdDirectory, language, DottedOf(demoLevel), keyBindings, audioSettings,
                                                        renderSettings, resolutionSettings, difficultySettings,
                                                        cameraSwaySettings, languageSettings, &demoInventory);
            difficultySettings.Set(heldDifficulty);
            if (played.outcome == GameplayOutcome::WindowClosed) { return closeAndExit(); }
            continue;
        }

        // OURS: Explorer Mode (Modern). The setup screen, then levels built by
        // Game::LevelGen from the seed, until the player leaves.
        if (menuResult.action == ALTEngine::Menu::EXPLORER_ACTION_LABEL)
        {
            ALTEngine::Screens::ExplorerSettings explorer;
            explorer.Load(config);
            std::string explorerMessage;
            bool windowClosed = false;
            while (!windowClosed)
            {
                const ALTEngine::Screens::ExplorerResult chosen =
                    ALTEngine::Screens::ExplorerScreen::Run(cdDirectory, explorer, explorerMessage);
                explorer.Save(config);
                if (chosen.windowClosed) { windowClosed = true; break; }
                if (!chosen.start) { break; }
                const ExplorerEnd end = playExplorer(explorer, explorerMessage);
                if (end == ExplorerEnd::WindowClosed) { windowClosed = true; }
                else if (end == ExplorerEnd::LeftForCampaign) { break; }
            }
            if (windowClosed) { return closeAndExit(); }
            MenuController::SkipNextFadeIn();
            continue;
        }

        if (menuResult.action == "Load Game")
        {
            SaveSlotResult loadResult = SaveSlotScreen::Run(cdDirectory, SaveSlotMode::Load, CurrentSaveSlots());
            if (loadResult.windowClosed) { return closeAndExit(); }
            if (loadResult.selectedSlot)
            {
                if (auto save = ALTEngine::Game::SaveGame::Read(SaveDirectory(), *loadResult.selectedSlot))
                {
                    difficultySettings.Set(static_cast<Difficulty>(save->difficulty));
                    playerInventory = save->inventory;
                    SetPendingRestore(save->levelDigits, save->snapshot);
                    if (playCampaign(save->levelDigits) == CampaignEnd::WindowClosed) { return closeAndExit(); }
                }
                else
                {
                    std::cout << "Save slot " << *loadResult.selectedSlot << " could not be read.\n";
                }
            }
            // Backed out of the load screen: back on the menu, which the
            // original never left, so no fade in.
            else { MenuController::SkipNextFadeIn(); }
            continue;
        }

        // TEMPORARY level select - jump straight into any level for testing.
        // To remove: delete this block, the levelSelectLabels plumbing in
        // MenuController, the list in MenuTree, and MenuResult::levelCode.
        if (menuResult.action == "Level Select" && !menuResult.levelCode.empty()
            && menuResult.levelCode.find_first_of("0123456789") != std::string::npos)
        {
            std::cout << "Level Select: " << menuResult.levelCode << "\n";
            prepareInventory(playerInventory);
            if (playCampaign(DigitsOf(menuResult.levelCode)) == CampaignEnd::WindowClosed) { return closeAndExit(); }
            continue;
        }

        if (menuResult.action == "Start Game")
        {
            // The original has no level select: a new game starts at 1.1.1 and
            // the campaign carries on from there.
            prepareInventory(playerInventory);
            if (playCampaign("111") == CampaignEnd::WindowClosed) { return closeAndExit(); }
            continue;
        }

        // Any other selection (e.g. Options, handled entirely within
        // MenuController itself) - just re-show the main menu.
    }

    ALTEngine::Renderer::ModelRenderer::Shutdown();
    AppWindow::Instance().Shutdown();
    PauseBeforeExit();
    return 0;
}
