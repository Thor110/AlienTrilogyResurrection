#include "../Game/GeneratedLevel.h"
#include "PauseMenuScreen.h"

#include "MenuStyle.h"
#include "../Audio/MusicPlayer.h"
#include "../Renderer/Minimap.h"
#include "../Renderer/HudPanel.h"
#include "../Bootstrap/Config.h"
#include "../Bootstrap/ModernSettings.h"
#include "PauseMenuTree.h"
#include "SaveSlotScreen.h"
#include "../Audio/SfxPlayer.h"
#include "../Bootstrap/AppWindow.h"
#include "../Bootstrap/Font8x8.h"
#include "../Formats/MissionText.h"
#include "../Formats/LevelOrder.h"
#include "../Formats/ModelIndices.h"
#include "../Menu/MenuController.h"
#include "../Menu/MenuNavigation.h"
#include "../Renderer/ModelRenderer.h"
#include "../Renderer/ModelPreview.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <optional>
#include <sstream>
#include "Bootstrap/Gamepad.h"

namespace ALTEngine::Screens
{
    using ALTEngine::Audio::SfxId;
    using ALTEngine::Audio::SfxPlayer;
    using ALTEngine::Bootstrap::AppWindow;
    using ALTEngine::Bootstrap::AudioSettings;
    using ALTEngine::Bootstrap::CameraSwaySettings;
    using ALTEngine::Bootstrap::ComputeMenuScale;
    using ALTEngine::Bootstrap::DifficultySettings;
    using ALTEngine::Bootstrap::KeyBindings;
    using ALTEngine::Bootstrap::LanguageSettings;
    using ALTEngine::Bootstrap::LerpColor;
    using ALTEngine::Bootstrap::PulsePhase;
    using ALTEngine::Bootstrap::RenderSettings;
    using ALTEngine::Bootstrap::ResolutionSettings;
    using ALTEngine::Bootstrap::Color;
    using ALTEngine::Bootstrap::DrawBitmapText;
    using ALTEngine::Bootstrap::Language;
    using ALTEngine::Bootstrap::MissionTextFilenameCandidates;
    using ALTEngine::Bootstrap::TextHeight;
    using ALTEngine::Bootstrap::TextWidth;
    using ALTEngine::Formats::BriefingSegment;
    using ALTEngine::Formats::MissionBriefing;
    using ALTEngine::Formats::MissionTextLoader;
    using ALTEngine::Menu::EffectiveModelIndex;
    using ALTEngine::Menu::Enter;
    using ALTEngine::Menu::EnterResult;
    using ALTEngine::Menu::MenuController;
    using ALTEngine::Menu::MenuNode;
    using ALTEngine::Menu::MenuNodeKind;
    using ALTEngine::Menu::MoveSelection;
    using ALTEngine::Menu::WalkPath;

    namespace
    {
        using MenuStyle::COLOR_DIM;      // ordinary items
        using MenuStyle::COLOR_CURSOR;   // whichever item the cursor is on (not equipped)
        constexpr Color COLOR_EQUIPPED{ 235, 235, 235, 255 }; // the equipped weapon's label - bright/white, always, regardless of cursor
        constexpr Color COLOR_HIGHLIGHT_BG{ 0, 40, 15, 255 };         // very dark green - every row's default box now (Edward, 2026), not just the cursor's
        constexpr Color COLOR_HIGHLIGHT_BG_LIGHT{ 20, 130, 60, 255 }; // light green - pulse target for the cursor's row
        constexpr Color COLOR_STATUS{ 51, 255, 102, 255 };   // "Selected" / "Not available" / etc

        struct WeaponInfo
        {
            const WeaponState* state;
            int weaponModel;
            int ammoModel;
            int ammoTotal;
        };

        // Maps a top-level item's label to its WeaponState, if it's a
        // weapon - nullptr for non-weapon items (Auto Mapper, Batteries,
        // Mission, Options, etc).
        // The weapon slot a top-level entry names (PlayerInventoryState's
        // order: 3 smart gun, 4 flamethrower), or -1.
        int WeaponSlotFor(const std::string& label)
        {
            if (label == "9mm Pistol") { return 0; }
            if (label == "Shotgun") { return 1; }
            if (label == "Pulse Rifle") { return 2; }
            if (label == "Smart Gun") { return 3; }
            if (label == "Flamethrower") { return 4; }
            return -1;
        }

        std::optional<WeaponInfo> WeaponInfoFor(const std::string& label, const PlayerInventoryState& inv, const MenuNode& node)
        {
            const int index = WeaponSlotFor(label);
            if (index < 0) { return std::nullopt; }
            return WeaponInfo{ inv.ByIndex(index), node.modelIndex, node.secondaryModelIndex, inv.AmmoTotal(index) };
        }

        // Draws a nested list as its own column, the way the Options menu does.
        //
        // The pause menu's left column only ever rendered one flat list, so a
        // nested entry had nothing to show and had to be faked in the panel area.
        // This gives it real columns instead (Edward, 2026 - "add the option to
        // have nested lists in the pause menu").
        //
        // `selectedIndex` is the cursor's row when the cursor is IN this column,
        // or the list's stored value when it is only being previewed one ahead -
        // which is the same distinction DrawColumn makes in MenuController.
        int DrawNestedColumn(SDL_Renderer* renderer, const std::vector<MenuNode>& items,
                             int selectedIndex, bool pulseSelected, int x, int y, int rowHeight,
                             int scale, Language language)
        {
            // Same metrics as MenuController's DrawColumn, so the pause menu's
            // nested lists look identical to the Options menu's: label width plus
            // scale*8 padding, a rounded box of rowHeight - scale*2, and columns
            // separated by scale*4 (Edward, 2026).
            int width = 0;
            for (const auto& item : items)
            {
                width = std::max(width, TextWidth(DisplayLabel(item, language), scale));
            }
            width += scale * 8;

            for (size_t i = 0; i < items.size(); ++i)
            {
                int rowY = y + static_cast<int>(i) * rowHeight;
                bool selected = (static_cast<int>(i) == selectedIndex);
                int boxHeight = rowHeight - scale * 2;

                // The BOX pulses, not the text - lerped between the dark and light
                // highlight greens, exactly as DrawLeftColumn does for the pause
                // menu's own rows and DrawColumn does for the Options menu's. My
                // first attempt flashed the label instead, which is a different
                // effect entirely (Edward, 2026).
                Color boxColor = COLOR_HIGHLIGHT_BG;
                if (selected && pulseSelected)
                {
                    boxColor = LerpColor(COLOR_HIGHLIGHT_BG, COLOR_HIGHLIGHT_BG_LIGHT, PulsePhase());
                }

                SDL_FRect bar{ static_cast<float>(x), static_cast<float>(rowY),
                               static_cast<float>(width), static_cast<float>(boxHeight) };
                DrawRoundedRect(renderer, bar, static_cast<float>(scale * 2), boxColor);

                Color textColor = selected ? COLOR_CURSOR : COLOR_DIM;

                DrawBitmapText(renderer, DisplayLabel(items[i], language),
                               x + scale * 4, rowY + (boxHeight - TextHeight(scale)) / 2, scale,
                               textColor);
            }
            return width;
        }

        void DrawLeftColumn(SDL_Renderer* renderer, const std::vector<MenuNode>& items, int cursorIndex,
                             const PlayerInventoryState& inventory, int x, int y, int rowHeight, int scale, int& outWidth, Language language)
        {
            int width = 0;
            for (const auto& item : items) { width = std::max(width, TextWidth(DisplayLabel(item, language), scale)); }
            width += scale * 8;
            outWidth = width;

            float pulse = PulsePhase();

            for (size_t i = 0; i < items.size(); ++i)
            {
                int rowY = y + static_cast<int>(i) * rowHeight;
                bool isCursor = (static_cast<int>(i) == cursorIndex);
                bool isEquipped = false;
                if (auto info = WeaponInfoFor(items[i].label, inventory, items[i])) { isEquipped = info->state->equipped; }

                // Every row gets a box now (Edward, 2026: "a disabled
                // version of the current highlight around all options
                // and pause menu items") - very dark green by default,
                // brighter and pulsing for the cursor's row regardless
                // of whether that item is enabled, matching the boot
                // menu's own Controls list (Edward, 2026: "a matching
                // pulsing highlight, just leaving the darker text in
                // place") - currently a no-op here since no pause-menu
                // item is ever actually disabled, but keeps this
                // consistent with DrawColumn in case one is later.
                Color boxColor = COLOR_HIGHLIGHT_BG;
                if (isCursor) { boxColor = LerpColor(COLOR_HIGHLIGHT_BG, COLOR_HIGHLIGHT_BG_LIGHT, pulse); }

                SDL_FRect bar{ static_cast<float>(x), static_cast<float>(rowY), static_cast<float>(width), static_cast<float>(rowHeight - scale * 2) };
                DrawRoundedRect(renderer, bar, static_cast<float>(scale * 2), boxColor);

                Color color = isEquipped ? COLOR_EQUIPPED : (isCursor ? COLOR_CURSOR : COLOR_DIM);
                DrawBitmapText(renderer, DisplayLabel(items[i], language), x + scale * 4, rowY + (rowHeight - TextHeight(scale)) / 2, scale, color);
            }
        }

        // Placeholder for the eventual real spinning model, same pattern
        // established for the boot menu's Options screen (see
        // MenuController.cpp) - a labeled box, not yet wired to
        // ModelRenderer since PICKMOD.BND/PICKGFX.BND aren't available
        // yet (matches PICKMOD's ModelIndices.h caveat).
        void DrawModelPlaceholder(SDL_Renderer* renderer, int modelIndex, int x, int y, int w, int h, int scale)
        {
            if (modelIndex < 0) { return; }
            SDL_SetRenderDrawColor(renderer, COLOR_DIM.r, COLOR_DIM.g, COLOR_DIM.b, 255);
            SDL_FRect box{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h) };
            SDL_RenderRect(renderer, &box);
            std::string label = "[PICKMOD #" + std::to_string(modelIndex) + "]";
            int textX = x + (w - TextWidth(label, scale)) / 2;
            int textY = y + h / 2 - TextHeight(scale) / 2;
            DrawBitmapText(renderer, label, textX, textY, scale, COLOR_DIM);
        }

        // Renders a real PICKMOD model (via ModelRenderer, using the
        // shared PICKGFX texture scheme), falling back to
        // DrawModelPlaceholder if the GPU pipeline isn't available or
        // this specific model fails to load - the menu stays fully
        // usable either way, same resilience as the boot menu's models.
        void DrawPickModModel(SDL_Renderer* renderer, const std::filesystem::path& cdDirectory, int modelIndex,
                               int x, int y, int w, int h, int scale, float rotationAngle)
        {
            if (modelIndex < 0) { return; }

            ALTEngine::Renderer::ModelPreviewSource source = ALTEngine::Renderer::ModelPreviewSource::ForPickmod(cdDirectory, modelIndex);

            if (!ALTEngine::Renderer::DrawModelPreview(renderer, source, x, y, w, h, rotationAngle))
            {
                DrawModelPlaceholder(renderer, modelIndex, x, y, w, h, scale);
            }
        }

        // Same as DrawPickModModel above, but for the pause menu's two
        // OPTOBJ entries (Save Game/Load Game's Harddrive Left/Right
        // models) - same PICKGFX/OPTGFX distinction SaveSlotScreen and
        // MenuController's Options screen already draw from (Edward,
        // 2026).
        void DrawOptobjModel(SDL_Renderer* renderer, const std::filesystem::path& cdDirectory, int modelIndex,
                              int x, int y, int w, int h, int scale, float rotationAngle)
        {
            if (modelIndex < 0) { return; }

            ALTEngine::Renderer::ModelPreviewSource source = ALTEngine::Renderer::ModelPreviewSource::ForOptobj(cdDirectory, modelIndex);

            if (!ALTEngine::Renderer::DrawModelPreview(renderer, source, x, y, w, h, rotationAngle))
            {
                DrawModelPlaceholder(renderer, modelIndex, x, y, w, h, scale);
            }
        }

        // barX is explicit (not derived from label's own width) so
        // SFX/Music's bars align at the same X regardless of their
        // different label lengths, and sit in their own space to the
        // right of the button's highlight box rather than overlapping
        // it (Edward, 2026: "the sliders should actually be in their own
        // space to the right of the Music/SFX volume buttons... not
        // within the highlight around the text itself").

        // Word-wraps a briefing's flattened text to fit `maxWidth` pixels
        // - unlike the full-screen MissionBriefingScreen (which keeps the
        // original line breaks, since that layout is exactly as wide as
        // the source text was hand-wrapped for), this panel is narrower
        // and needs its own wrapping.
        struct WrappedSegment { Color color; std::string text; bool lineBreakAfter; };

        std::vector<WrappedSegment> WrapBriefing(const MissionBriefing& briefing, int maxWidth, int scale)
        {
            std::vector<WrappedSegment> result;
            for (size_t p = 0; p < briefing.paragraphs.size(); ++p)
            {
                if (p > 0) { result.push_back({ COLOR_DIM, "", true }); } // blank line between paragraphs

                int lineWidth = 0;
                for (const auto& line : briefing.paragraphs[p].lines)
                {
                    for (const auto& segment : line.segments)
                    {
                        std::istringstream words(segment.text);
                        std::string word;
                        while (words >> word)
                        {
                            Color color = segment.bright ? COLOR_CURSOR : COLOR_DIM;
                            int wordWidth = TextWidth(word + " ", scale);
                            if (lineWidth + wordWidth > maxWidth && lineWidth > 0)
                            {
                                result.push_back({ color, "", true });
                                lineWidth = 0;
                            }
                            result.push_back({ color, word + " ", false });
                            lineWidth += wordWidth;
                        }
                    }
                    // original source line break -> also a wrapped line
                    // break, so words never merge across the source's own
                    // paragraph structure
                    result.push_back({ COLOR_DIM, "", true });
                    lineWidth = 0;
                }
            }
            return result;
        }

        void DrawWrappedBriefing(SDL_Renderer* renderer, const std::vector<WrappedSegment>& wrapped, int x, int y, int scale, int lineHeight)
        {
            int cursorX = x, cursorY = y;
            for (const auto& seg : wrapped)
            {
                if (!seg.text.empty())
                {
                    DrawBitmapText(renderer, seg.text, cursorX, cursorY, scale, seg.color);
                    cursorX += TextWidth(seg.text, scale);
                }
                if (seg.lineBreakAfter) { cursorX = x; cursorY += lineHeight; }
            }
        }
    }

    PauseMenuResult PauseMenuScreen::Run(
        const std::filesystem::path& cdDirectory,
        Language& language,
        const std::string& missionLevelCode,
        const PlayerInventoryState& inventoryIn,
        AudioSettings& audioSettings,
        RenderSettings& renderSettings,
        ResolutionSettings& resolutionSettings,
        DifficultySettings& difficultySettings,
        CameraSwaySettings& cameraSwaySettings,
        LanguageSettings& languageSettings,
        KeyBindings& keyBindings,
        const ALTEngine::Formats::LevelGeometry* level,
        float playerGridX,
        float playerGridZ,
        float playerYaw,
        const std::vector<uint8_t>* minimapVisited)
    {
        AppWindow& app = AppWindow::Instance();
        if (!app.EnsureCreated())
        {
            return { PauseMenuOutcome::WindowClosed };
        }
        SDL_Renderer* renderer = app.Renderer();

        // A copy, so a weapon picked here shows as the one in hand at once.
        PlayerInventoryState inventory = inventoryIn;

        // Mission text loaded once up front (not re-loaded every frame) -
        // reuses the same resolver logic as MissionBriefingScreen
        // (MISSIONU-then-MISSIONE fallback for English).
        std::vector<MissionBriefing> allBriefings;
        const MissionBriefing* missionBriefing = nullptr;
        for (const auto& candidate : MissionTextFilenameCandidates(language))
        {
            std::filesystem::path path = cdDirectory / "LANGUAGE" / (candidate + ".TXT");
            std::error_code ec;
            if (!std::filesystem::exists(path, ec)) { continue; }
            try
            {
                allBriefings = MissionTextLoader::Load(path);
                for (const auto& b : allBriefings)
                {
                    if (b.levelCode == missionLevelCode) { missionBriefing = &b; break; }
                }
            }
            catch (const std::exception& e)
            {
                SDL_Log("PauseMenuScreen: failed to load mission text: %s", e.what());
            }
            break;
        }

        MenuNode root = BuildPauseMenuTree(language);
        // THE SECOND ENTRY IS THE LAMP OR THE GOGGLES (FUN_000432fc, entry 1):
        // "Shoulder Lamp" while a lamp is carried; else "Night Vision" while
        // goggles are; and with neither, by the level - the lamp's name on the
        // first twelve (0xb0ca8 < 0xc), the goggles' from there on. The port
        // always said Shoulder Lamp (testers: "it never says night vision").
        // Only what is shown changes: the entry's own label is what the code
        // below knows it by.
        {
            std::string levelDigits;
            for (char c : missionLevelCode) { if (c >= '0' && c <= '9') { levelDigits += c; } }
            const int levelNumber = ALTEngine::Formats::OriginalLevelNumber(levelDigits);
            const bool goggles = inventoryIn.shoulderLamps > 0 ? false
                               : inventoryIn.nightVisionGoggles > 0 ? true
                               : levelNumber >= 0x0c;
            if (goggles)
            {
                for (MenuNode& child : root.children)
                {
                    if (child.label != "Shoulder Lamp") { continue; }
                    child.stringId = static_cast<int>(ALTEngine::Bootstrap::StringId::GsNightVision);
                    child.modelIndex = ALTEngine::Formats::ModelIndices::PickMod::NightVisionGoggles;
                }
            }
        }

        // Cheats are opt-in. The list is built into the tree unconditionally and
        // added or removed here, so the state is re-evaluated whenever this runs
        // - both when the pause menu opens and again after returning from the
        // Options menu, since Enable Cheats can be flipped in there (Edward,
        // 2026).
        MenuNode cheatsTemplate;
        for (const MenuNode& child : root.children)
        {
            if (child.label == "Cheats") { cheatsTemplate = child; break; }
        }

        auto syncCheatsEntry = [&root, &cheatsTemplate]() {
            ALTEngine::Bootstrap::Config cheatConfig;
            ALTEngine::Bootstrap::ModernSettings cheatModern(cheatConfig);
            bool wanted = cheatModern.IsActive(ALTEngine::Bootstrap::ModernFeature::EnableCheats);

            int at = -1;
            for (size_t i = 0; i < root.children.size(); ++i)
            {
                if (root.children[i].label == "Cheats") { at = static_cast<int>(i); break; }
            }

            if (!wanted)
            {
                if (at >= 0) { root.children.erase(root.children.begin() + at); }
                return;
            }

            if (at < 0)
            {
                // Reinsert just before Exit Game, which is where it belongs.
                size_t insertAt = root.children.size();
                for (size_t i = 0; i < root.children.size(); ++i)
                {
                    if (root.children[i].label == "Exit Game") { insertAt = i; break; }
                }
                root.children.insert(root.children.begin() + static_cast<long>(insertAt), cheatsTemplate);
                at = static_cast<int>(insertAt);
            }

            // Refresh each cheat's shown state from config.
            MenuNode& cheats = root.children[static_cast<size_t>(at)];
            for (MenuNode& cheat : cheats.children)
            {
                // Exactly what MenuTree's featureNode does for a Modern toggle:
                // a settings list with Off/On, the stored state selected, and a
                // description id. isSettingsList is what makes the shared
                // renderer draw it as a list rather than needing a bespoke panel
                // branch (Edward, 2026 - "just like the way the lists in the
                // Modern Options part of the options menu work").
                cheat.isSettingsList = true;
                const char* key = nullptr;
                ALTEngine::Bootstrap::StringId desc = ALTEngine::Bootstrap::StringId::Count;

                if (cheat.label == "Fully Loaded")
                {
                    key = "CheatFullyLoaded";
                    desc = ALTEngine::Bootstrap::StringId::DescFullyLoaded;
                }
                else if (cheat.label == "Maximum Health")
                {
                    key = "CheatMaximumHealth";
                    desc = ALTEngine::Bootstrap::StringId::DescMaximumHealth;
                }
                else if (cheat.label == "Enable All")
                {
                    // On only when EVERY cheat is on, matching how Modern's
                    // Enable All reads back.
                    auto a = cheatConfig.Get("CheatFullyLoaded");
                    auto b = cheatConfig.Get("CheatMaximumHealth");
                    bool all = a.has_value() && *a == "On" && b.has_value() && *b == "On";
                    cheat.initialSelectedChild = all ? 1 : 0;
                    cheat.descriptionStringId = static_cast<int>(ALTEngine::Bootstrap::StringId::DescEnableAll);
                    continue;
                }

                if (!key) { continue; }
                auto stored = cheatConfig.Get(key);
                bool on = stored.has_value() && *stored == "On";
                cheat.initialSelectedChild = on ? 1 : 0;
                cheat.descriptionStringId = static_cast<int>(desc);
            }
        };
        syncCheatsEntry();

        std::vector<int> path = { 0 };

        PauseMenuResult result;
        bool running = true;
        // The Auto Mapper's map mode (below): its size (1, 2, 4 or 8 times), the
        // cell it is centred on, and whether the map was drawn last frame.
        bool mapMode = false;
        int mapZoom = 1;
        float mapCentreX = playerGridX, mapCentreZ = playerGridZ;
        bool mapWasDrawn = false, mapDrawnThisFrame = false;
        // Where the map was last drawn, in the renderer's pixels, and whether
        // the mouse has hold of it.
        SDL_FRect mapDrawnRect{ 0.0f, 0.0f, 0.0f, 0.0f };
        bool mapDragging = false;
        bool mapZoomAllowed = false;
        {
            ALTEngine::Bootstrap::Config zoomConfig;
            mapZoomAllowed = ALTEngine::Bootstrap::ModernSettings(zoomConfig)
                .IsActive(ALTEngine::Bootstrap::ModernFeature::AutoMapperZoom);
        }

        while (running)
        {
            // Keep the level music fed while paused. PlayLooped only starts the
            // stream; Update() pushes more audio into it. This loop blocks the
            // gameplay loop that normally does it, so without this the music
            // starves a fraction of a second after the pause menu opens - which
            // is what made it "sometimes" stop, depending on how much was
            // already buffered when you paused (Edward, 2026).
            ALTEngine::Audio::MusicPlayer::Update();

            // Shared Enter/Escape logic, callable from both their own
            // dedicated keys and from left/right (Edward, 2026: same
            // arrow-key behaviour as the boot menu - right enters a
            // menu, left escapes one, and terminal selection lists like
            // Exit Game's Yes/No move the cursor with left/right too).
            auto doEnter = [&]() {
                // Picking the weapon in hand from the list (FUN_00044b48 cases
                // 2-6), as the original does: a weapon held, with ammunition,
                // and not already in hand becomes the one in hand; the menu
                // stays open. Always on - it was a Modern option until zip 171.
                if (path.size() == 1)
                {
                    const int slot = WeaponSlotFor(root.children[static_cast<size_t>(path[0])].label);
                    if (slot >= 0)
                    {
                        const WeaponState* held = inventory.ByIndex(slot);
                        if (held && !held->equipped && inventory.Selectable(slot))
                        {
                            inventory.Equip(slot);
                            result.selectWeapon = slot;
                            SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        }
                        return;
                    }
                }
                // The lamp / goggles entry is used, not opened: it lights
                // one when one is carried and none is lit (FUN_00044b48).
                if (path.size() == 1 && root.children[static_cast<size_t>(path[0])].label == "Shoulder Lamp")
                {
                    if (inventory.hasShoulderLamp && inventory.lampTicks == 0 && inventory.gogglesTicks == 0)
                    {
                        result.useLight = true;
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                    }
                    return;
                }
                const MenuNode& deepest = WalkPath(root, path);
                std::string parentLabel = ALTEngine::Menu::ParentOf(root, path).label;

                EnterResult r = Enter(root, path);
                if (r == EnterResult::Toggled && parentLabel == "Exit Game" && deepest.label == "Yes")
                {
                    result.outcome = PauseMenuOutcome::ExitGame;
                    running = false;
                }
                else if (r == EnterResult::Toggled && parentLabel == "Exit Game" && deepest.label == "No")
                {
                    // Backs out, matching Escape, rather than doing
                    // nothing at all (Edward, 2026).
                    ALTEngine::Menu::Back(path);
                }
                else if (parentLabel == "Fully Loaded" || parentLabel == "Maximum Health"
                         || (parentLabel == "Enable All" && path.size() >= 2
                             && root.children[static_cast<size_t>(path[0])].label == "Cheats"))
                {
                    // Every cheat is a config key plus a flag on the result, so the
                    // caller (which owns the player state) applies it. Enable All
                    // writes them all at once, exactly as Modern's does.
                    bool on = (deepest.label == "On");
                    ALTEngine::Bootstrap::Config cheatConfig;

                    if (parentLabel == "Enable All")
                    {
                        cheatConfig.Set("CheatFullyLoaded", on ? "On" : "Off");
                        cheatConfig.Set("CheatMaximumHealth", on ? "On" : "Off");
                        result.cheatFullyLoaded = on;
                        result.cheatMaximumHealth = on;
                    }
                    else if (parentLabel == "Fully Loaded")
                    {
                        cheatConfig.Set("CheatFullyLoaded", on ? "On" : "Off");
                        result.cheatFullyLoaded = on;
                    }
                    else
                    {
                        cheatConfig.Set("CheatMaximumHealth", on ? "On" : "Off");
                        result.cheatMaximumHealth = on;
                    }
                    // Show what was just picked: each cheat's list (and Enable
                    // All's) is read again from the config, so backing out and
                    // in again shows On, not the state the menu opened with.
                    syncCheatsEntry();
                    SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                }
                else if (r == EnterResult::Toggled && deepest.label == "Options")
                {
                    // Opens the same full Options menu the boot menu
                    // uses (Edward, 2026: "update the options button in
                    // the pause menu so that it opens the [options]
                    // menu") - startInOptionsOnly renders it without the
                    // main-menu list behind it and skips its music,
                    // returning control back here (resuming this same
                    // pause menu loop) once backed all the way out,
                    // rather than falling back to a main menu that was
                    // never shown. includeCredits=false since Credits
                    // doesn't make sense mid-game (Edward, 2026: "when
                    // coming from the pause menu, the Credits button
                    // does not spawn").
                    std::vector<int> unusedMainPath = { 0 };
                    ALTEngine::Menu::MenuResult optionsResult = MenuController::Run(cdDirectory, renderSettings, resolutionSettings,
                        difficultySettings, cameraSwaySettings, languageSettings, keyBindings, audioSettings,
                        language, unusedMainPath, /*startInOptionsOnly=*/true);
                    if (optionsResult.windowClosed)
                    {
                        result.outcome = PauseMenuOutcome::WindowClosed;
                        running = false;
                    }

                    // Enable Cheats may have just been toggled in there, so the
                    // Cheats entry is added or removed now. The cursor is clamped
                    // because the list can have shrunk under it.
                    syncCheatsEntry();
                    if (path.empty() || path[0] >= static_cast<int>(root.children.size()))
                    {
                        path = { root.children.empty() ? 0 : static_cast<int>(root.children.size()) - 1 };
                    }
                }
                else if (r == EnterResult::Toggled && deepest.label == "Save Game"
                         && ALTEngine::Game::GeneratedLevel::Active())
                {
                    // OURS: Explorer Mode. A save holds a level's number, not
                    // a generated level, so there is nothing to save: the seed
                    // on the Explorer Mode screen brings the level back. Nothing
                    // opens.
                }
                else if (r == EnterResult::Toggled && (deepest.label == "Save Game" || deepest.label == "Load Game"))
                {
                    // Same SaveSlotScreen::Run the main menu's own "Load
                    // Game" already uses - fully self-contained, no
                    // dependency on this loop's own state, so it already
                    // has no menu background behind it, matching the
                    // main-menu path. Just returns control back here
                    // afterward, resuming this same pause menu loop
                    // (still on Save Game/Load Game) rather than jumping
                    // to the main menu or exiting gameplay.
                    SaveSlotMode mode = (deepest.label == "Save Game") ? SaveSlotMode::Save : SaveSlotMode::Load;
                    SaveSlotResult slotResult = SaveSlotScreen::Run(cdDirectory, mode, CurrentSaveSlots(), false);
                    if (slotResult.windowClosed)
                    {
                        result.outcome = PauseMenuOutcome::WindowClosed;
                        running = false;
                    }
                    else if (slotResult.selectedSlot && mode == SaveSlotMode::Save)
                    {
                        // Saves the checkpoint - the start of this level, with
                        // what the player brought into it. Mid-level state is
                        // not serialised yet (see Game/SaveGame.h).
                        SaveCheckpointToSlot(*slotResult.selectedSlot);
                    }
                    else if (slotResult.selectedSlot)
                    {
                        // Loading leaves this level; main() starts the saved one.
                        result.outcome = PauseMenuOutcome::LoadGame;
                        result.loadSlot = *slotResult.selectedSlot;
                        running = false;
                    }
                }
                if (r != EnterResult::NoOp) { SfxPlayer::Play(SfxId::MenuSelect, cdDirectory); }
            };

            auto doEscape = [&]() {
                if (!ALTEngine::Menu::Back(path)) { running = false; } // backed out of the top level - resume
                SfxPlayer::Play(SfxId::MenuBack, cdDirectory);
            };

            // Left/right moving the cursor is specifically for the Exit
            // Game Yes/No confirmation, matching the original - not a
            // general rule for any list of leaf Actions (Edward, 2026).
            auto currentListIsExitGameConfirmation = [&]() {
                if (path.empty()) { return false; }
                return ALTEngine::Menu::ParentOf(root, path).label == "Exit Game";
            };

            // MAP MODE (OURS, Modern: Auto Mapper Zoom). Enter on the Auto
            // Mapper, with its map showing, hands the keys to the map: the
            // arrows move it, + and - (Page Up and Down, or the wheel) change
            // its size, Enter or Escape hands them back. Outside it the menu
            // is the original's.
            const bool onAutoMapper = path.size() == 1
                && root.children[static_cast<size_t>(path[0])].label == "Auto Mapper";
            if (!onAutoMapper || !mapWasDrawn || !mapZoomAllowed) { mapMode = false; }
            auto mapZoomBy = [&](int steps) {
                mapZoom = std::clamp(steps > 0 ? mapZoom * 2 : mapZoom / 2, 1, 8);
                SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
            };
            auto mapMoveBy = [&](float dx, float dz) {
                // A quarter of what shows, so the same key press feels the
                // same at any size.
                const float step = level ? std::max(1.0f, static_cast<float>(level->header.mapLength) / (4.0f * static_cast<float>(mapZoom))) : 1.0f;
                mapCentreX += dx * step;
                mapCentreZ += dz * step;
                if (level)
                {
                    mapCentreX = std::clamp(mapCentreX, 0.0f, static_cast<float>(level->header.mapLength));
                    mapCentreZ = std::clamp(mapCentreZ, 0.0f, static_cast<float>(level->header.mapWidth));
                }
            };

            // THE MOUSE ON THE MAP, whether or not the keys have been handed
            // to it: the wheel changes its size, and holding the left button
            // on it drags it about. The pointer is given in window units and
            // the map in the renderer's pixels, so each event is converted.
            const bool mapUsable = onAutoMapper && mapWasDrawn && mapZoomAllowed && level != nullptr;
            if (!mapUsable) { mapDragging = false; }
            auto overMap = [&](float x, float y) {
                return x >= mapDrawnRect.x && x < mapDrawnRect.x + mapDrawnRect.w
                    && y >= mapDrawnRect.y && y < mapDrawnRect.y + mapDrawnRect.h;
            };
            // What is shown is drawn.w pixels across for (map length / size)
            // cells; the centre is kept where the drawing will hold it, so a
            // drag at an edge does not have to be undone before it moves.
            auto mapCellPixels = [&]() {
                return mapDrawnRect.w * static_cast<float>(mapZoom) / static_cast<float>(std::max<int>(1, level->header.mapLength));
            };
            auto holdMapCentre = [&]() {
                const float halfWide = static_cast<float>(level->header.mapLength) / (2.0f * static_cast<float>(mapZoom));
                const float halfHigh = static_cast<float>(level->header.mapWidth) / (2.0f * static_cast<float>(mapZoom));
                mapCentreX = std::clamp(mapCentreX, halfWide, static_cast<float>(level->header.mapLength) - halfWide);
                mapCentreZ = std::clamp(mapCentreZ, halfHigh, static_cast<float>(level->header.mapWidth) - halfHigh);
            };

            SDL_Event event;
            while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
            {
                if (event.type == SDL_EVENT_MOUSE_WHEEL || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
                    || event.type == SDL_EVENT_MOUSE_BUTTON_UP || event.type == SDL_EVENT_MOUSE_MOTION)
                {
                    SDL_ConvertEventToRenderCoordinates(renderer, &event);
                }
                if (event.type == SDL_EVENT_QUIT) { result.outcome = PauseMenuOutcome::WindowClosed; running = false; }
                else if (mapUsable && event.type == SDL_EVENT_MOUSE_WHEEL && event.wheel.y != 0
                         && (mapMode || overMap(event.wheel.mouse_x, event.wheel.mouse_y)))
                {
                    // Larger round the cell under the pointer, so what is
                    // pointed at stays put; from the whole level it starts
                    // from the level's middle.
                    const int before = mapZoom;
                    if (before == 1)
                    {
                        mapCentreX = static_cast<float>(level->header.mapLength) * 0.5f;
                        mapCentreZ = static_cast<float>(level->header.mapWidth) * 0.5f;
                    }
                    const bool pointed = overMap(event.wheel.mouse_x, event.wheel.mouse_y) && mapCellPixels() > 0.0f;
                    float cellX = mapCentreX, cellZ = mapCentreZ;
                    const float offX = event.wheel.mouse_x - (mapDrawnRect.x + mapDrawnRect.w * 0.5f);
                    const float offZ = event.wheel.mouse_y - (mapDrawnRect.y + mapDrawnRect.h * 0.5f);
                    if (pointed)
                    {
                        holdMapCentre();
                        cellX = mapCentreX + offX / mapCellPixels();
                        cellZ = mapCentreZ + offZ / mapCellPixels();
                    }
                    mapZoomBy(event.wheel.y > 0 ? 1 : -1);
                    if (pointed && mapZoom != before && mapCellPixels() > 0.0f)
                    {
                        mapCentreX = cellX - offX / mapCellPixels();
                        mapCentreZ = cellZ - offZ / mapCellPixels();
                    }
                    holdMapCentre();
                }
                else if (mapUsable && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT
                         && overMap(event.button.x, event.button.y))
                {
                    mapDragging = true;
                    holdMapCentre();
                }
                else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT)
                {
                    mapDragging = false;
                }
                else if (mapUsable && mapDragging && event.type == SDL_EVENT_MOUSE_MOTION && mapCellPixels() > 0.0f)
                {
                    // The map follows the pointer: the cell held stays under it.
                    mapCentreX -= event.motion.xrel / mapCellPixels();
                    mapCentreZ -= event.motion.yrel / mapCellPixels();
                    holdMapCentre();
                }
                else if (mapMode && event.type == SDL_EVENT_KEY_DOWN)
                {
                    switch (event.key.key)
                    {
                    case SDLK_UP:    mapMoveBy(0.0f, -1.0f); break;
                    case SDLK_DOWN:  mapMoveBy(0.0f, 1.0f); break;
                    case SDLK_LEFT:  mapMoveBy(-1.0f, 0.0f); break;
                    case SDLK_RIGHT: mapMoveBy(1.0f, 0.0f); break;
                    case SDLK_PLUS: case SDLK_EQUALS: case SDLK_KP_PLUS: case SDLK_PAGEUP:
                        mapZoomBy(1); break;
                    case SDLK_MINUS: case SDLK_KP_MINUS: case SDLK_PAGEDOWN:
                        mapZoomBy(-1); break;
                    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_ESCAPE:
                        mapMode = false;
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        break;
                    default: break;
                    }
                }
                else if (event.type == SDL_EVENT_KEY_DOWN
                         && (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
                         && onAutoMapper && mapWasDrawn && mapZoomAllowed)
                {
                    // Into map mode, twice the size to begin with, on the player.
                    mapMode = true;
                    if (mapZoom < 2) { mapZoom = 2; mapCentreX = playerGridX; mapCentreZ = playerGridZ; }
                    SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                }
                else if (event.type == SDL_EVENT_KEY_DOWN)
                {
                    switch (event.key.key)
                    {
                    case SDLK_UP:
                        MoveSelection(root, path, -1);
                        SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        break;
                    case SDLK_DOWN:
                        MoveSelection(root, path, 1);
                        SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        break;
                    case SDLK_RETURN:
                    case SDLK_KP_ENTER:
                        doEnter();
                        break;
                    case SDLK_ESCAPE:
                        doEscape();
                        break;
                    case SDLK_RIGHT:
                        if (currentListIsExitGameConfirmation())
                        {
                            MoveSelection(root, path, 1);
                            SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        }
                        else
                        {
                            doEnter();
                        }
                        break;
                    case SDLK_LEFT:
                        if (currentListIsExitGameConfirmation())
                        {
                            MoveSelection(root, path, -1);
                            SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        }
                        else
                        {
                            doEscape();
                        }
                        break;
                    default:
                        break;
                    }
                }
            }
            if (!running) { break; }

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);

            float rotationAngle = static_cast<float>(SDL_GetTicks()) / 1000.0f; // 1 radian/sec, same slow spin as the boot menu

            int scale = ComputeMenuScale(renderer);
            int rowHeight = TextHeight(scale) + scale * 6;
            int margin = scale * 8;

            int leftWidth = 0;
            DrawLeftColumn(renderer, root.children, path[0], inventory, margin, margin, rowHeight, scale, leftWidth, language);

            int panelX = margin + leftWidth + scale * 8;
            int panelY = margin;

            // Every model on every panel centres within this one width, so they
            // line up with each other and with the Auto Mapper's map rather than
            // each sitting flush against panelX at its own size (Edward, 2026).
            //
            // 520 is the map's width; clamped to what is left of the window
            // after the inventory column, for the same reason the map is.
            int windowWidth = 0, windowHeightPx = 0;
            SDL_GetRenderOutputSize(renderer, &windowWidth, &windowHeightPx);
            int contentWidth = std::min(520, windowWidth - panelX - margin);
            if (contentWidth < 80) { contentWidth = 80; }

            // A model's drawn width, shrunk to the column if the column is
            // narrower. Without this a 260-wide model kept its size on a narrow
            // window and ran off the right edge - the centring only moved it,
            // it could not make it fit.
            auto fitWidth = [contentWidth](int w) { return std::min(w, contentWidth); };

            // X for a model of `w` centred in that column, never left of panelX.
            auto centredX = [panelX, contentWidth](int w) {
                int x = panelX + (contentWidth - std::min(w, contentWidth)) / 2;
                return x < panelX ? panelX : x;
            };
            const std::string& topLabel = root.children[static_cast<size_t>(path[0])].label;

            if (topLabel == "Options")
            {
                // Nothing to preview here anymore - Options is a plain
                // trigger now (Edward, 2026: "update the options button
                // in the pause menu so that it opens the [options]
                // menu"), pressing it launches the real Options menu
                // directly rather than showing anything in this panel.
            }
            else if (topLabel == "Exit Game")
            {
                // "Are You Sure ?" -> No / Yes - only shown once Exit
                // Game has actually been entered (path.size() >= 2),
                // not just while it's highlighted (Edward, 2026: "Don't
                // show the 'Are You Sure? / No / Yes' in the pause menu
                // unless 'Exit Game' has been pressed"). Explicitly
                // empty otherwise, rather than falling through to the
                // generic model-preview branch below (Exit Game has no
                // modelIndex of its own).
                if (path.size() >= 2)
                {
                    // Now a top-level entry (Edward, 2026: "move the
                    // Exit Game button into the main list in the pause
                    // menu") rather than nested within Options, so
                    // path[1] is directly the No/Yes cursor (was
                    // path[2] when nested one level deeper).
                    int confirmIndex = path[1];
                    std::string confirmLabel = ALTEngine::Bootstrap::Tr(confirmIndex == 1 ? ALTEngine::Bootstrap::StringId::Yes : ALTEngine::Bootstrap::StringId::No, language);
                    Color confirmColor = confirmIndex == 1 ? COLOR_CURSOR : COLOR_DIM;
                    std::string prefix = ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::AreYouSure, language);
                    // Same row-Y formula DrawLeftColumn itself uses (y +
                    // index*rowHeight, vertically centred within the
                    // row) so this text lines up with the Exit Game
                    // button in the left column, rather than always
                    // sitting at the panel's top edge regardless of
                    // where Exit Game actually is in the list (Edward,
                    // 2026: "align the 'Are You Sure ? No / Yes' with
                    // the Exit Game button").
                    int exitGameTextY = margin + path[0] * rowHeight + (rowHeight - TextHeight(scale)) / 2;
                    DrawBitmapText(renderer, prefix, panelX, exitGameTextY, scale, COLOR_DIM);
                    DrawBitmapText(renderer, confirmLabel, panelX + TextWidth(prefix, scale), exitGameTextY, scale, confirmColor);
                }
            }
            else if (topLabel == "Cheats")
            {
                // Real nested columns, the same shape as the Options menu's
                // lists: Cheats -> <cheat> -> Off / On, each level its own
                // column, appearing as the cursor descends.
                const MenuNode* node = &root.children[static_cast<size_t>(path[0])];

                // Start from the left column's own right edge plus the SAME gap
                // the Options menu puts between its columns (scale * 4), rather
                // than from panelX - which already includes scale * 8 for the
                // model-preview panels and so put the first cheat column at
                // double the correct distance (Edward, 2026).
                int columnX = margin + leftWidth + scale * 4;

                for (size_t depth = 1; ; ++depth)
                {
                    if (node->children.empty()) { break; }

                    int selectedHere;
                    if (depth < path.size())
                    {
                        selectedHere = path[depth];             // cursor is in this column
                    }
                    else
                    {
                        // Preview column - show the stored value for a settings
                        // list, nothing for a plain navigation list.
                        selectedHere = node->isSettingsList ? node->initialSelectedChild : -1;
                    }

                    // Only the column the cursor is actually in pulses; a preview
                    // column shows its value steadily.
                    bool pulseHere = (depth < path.size());
                    columnX += DrawNestedColumn(renderer, node->children, selectedHere, pulseHere,
                                                columnX, panelY, rowHeight, scale, language)
                             + scale * 4;

                    if (depth >= path.size()) { break; }
                    int childIndex = path[depth];
                    if (childIndex < 0 || static_cast<size_t>(childIndex) >= node->children.size()) { break; }
                    node = &node->children[static_cast<size_t>(childIndex)];
                }
            }
            else if (topLabel == "Mission")
            {
                if (missionBriefing)
                {
                    // The briefing wraps to the room the window has right of
                    // the menu column.
                    const int panelWidth = std::max(scale * 40, windowWidth - panelX - margin);
                    auto wrapped = WrapBriefing(*missionBriefing, panelWidth, scale);
                    DrawWrappedBriefing(renderer, wrapped, panelX, panelY, scale, TextHeight(scale) + scale * 4);
                }
                else
                {
                    DrawBitmapText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::NotAvailable, language), panelX, panelY, scale, COLOR_STATUS);
                }
            }
            else if (auto weaponInfo = WeaponInfoFor(topLabel, inventory, root.children[static_cast<size_t>(path[0])]))
            {
                std::string ammoText = weaponInfo->state->available
                    ? (std::to_string(weaponInfo->ammoTotal) + " rounds available")
                    : "No ammo available";
                DrawBitmapText(renderer, ammoText, panelX, panelY, scale, COLOR_STATUS);

                DrawPickModModel(renderer, cdDirectory, weaponInfo->ammoModel, centredX(200), panelY + rowHeight * 2, fitWidth(200), 150, scale, rotationAngle);
                DrawPickModModel(renderer, cdDirectory, weaponInfo->weaponModel, centredX(260), panelY + rowHeight * 2 + 170, fitWidth(260), 150, scale, rotationAngle);

                // Three states, not two. This read only `equipped`, so a weapon
                // the player had picked up but was not holding reported "Not
                // Available" - which is what it says about a weapon you do not
                // own at all (Edward, 2026).
                ALTEngine::Bootstrap::StringId weaponStatusId =
                    weaponInfo->state->equipped  ? ALTEngine::Bootstrap::StringId::Selected
                  : weaponInfo->state->available ? ALTEngine::Bootstrap::StringId::Available
                                                 : ALTEngine::Bootstrap::StringId::NotAvailable;
                std::string statusText = ALTEngine::Bootstrap::Tr(weaponStatusId, language);
                DrawBitmapText(renderer, statusText, panelX, panelY + rowHeight * 2 + 340, scale, COLOR_STATUS);
            }
            else if (topLabel == "Save Game" || topLabel == "Load Game")
            {
                // Harddrive Left/Right - always available (no owned/
                // not-owned concept the way equipment has), so no
                // "Not available" fallback text here unlike the generic
                // branch below.
                const MenuNode& node = root.children[static_cast<size_t>(path[0])];
                DrawOptobjModel(renderer, cdDirectory, node.modelIndex, centredX(260), panelY, fitWidth(260), 200, scale, rotationAngle);
            }
            else // Auto Mapper / Shoulder Lamp / Batteries - single model, no ammo
            {
                const MenuNode& node = root.children[static_cast<size_t>(path[0])];
                bool owned = (topLabel == "Auto Mapper" && inventory.hasAutoMapper) ||
                             (topLabel == "Shoulder Lamp" && inventory.hasShoulderLamp) ||
                             (topLabel == "Batteries" && inventory.HasBatteries());
                // The Auto Mapper IS the map, so when the player has one, show
                // the level rather than a spinning model of the device. This is
                // where the original put the map - it is an inventory item, not
                // a separate screen - so it needs no new menu entry.
                // Show the map when the player owns the device, OR when the
                // Live Minimap option is on - otherwise the pause map is
                // unreachable until an Auto Mapper pickup is found, which made
                // it look like it was not implemented.
                bool mapAllowed = owned;
                if (!mapAllowed)
                {
                    ALTEngine::Bootstrap::Config modernConfig;
                    ALTEngine::Bootstrap::ModernSettings modern(modernConfig);
                    mapAllowed = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::LiveMinimap);
                }

                // Where the "not available" note goes. Moves below whatever was
                // actually drawn: with the map now 400 tall, the old fixed
                // panelY + 220 landed in the middle of it.
                int notAvailableY = panelY + 220;

                // Where the status line is centred. Defaults to the middle of the
                // shared content column, so every panel puts it in the same place;
                // the Auto Mapper panel overrides it to the map's own centre.
                int statusCentreX = panelX + contentWidth / 2;

                if (topLabel == "Auto Mapper" && mapAllowed && level != nullptr)
                {
                    // Twice the old 260x200, with the device's own model beneath
                    // it - the map is the point of this panel, the model is the
                    // item being described.
                    //
                    // Clamped to what is actually on screen rather than fixed at
                    // 520x400: the panel starts after the left column, so a
                    // small window or a wide inventory list would otherwise push
                    // the map (and the model under it) off the edge.
                    const int modelHeight = 150;
                    const int gap = scale * 6;

                    // Wider and further right than the panel default - see
                    // PAUSE_MAP_* in HudPanel.h. Held in its OWN x rather than
                    // shifting panelX, so the model and status text below it stay
                    // on the same centre every other panel uses (Edward, 2026).
                    int mapX = panelX + ALTEngine::Renderer::PAUSE_MAP_X_OFFSET;
                    int mapW = std::min(ALTEngine::Renderer::PAUSE_MAP_WIDTH,
                                        windowWidth - mapX - margin);
                    if (mapW < 80) { mapW = 80; }
                    int mapH = std::min(ALTEngine::Renderer::PAUSE_MAP_HEIGHT,
                                        windowHeightPx - panelY - margin - modelHeight - gap);
                    if (mapH < 80) { mapH = 80; }

                    ALTEngine::Renderer::MinimapStyle style;
                    style.drawTriggers = true; // room to be informative here
                    style.zoom = mapZoomAllowed ? mapZoom : 1;
                    style.centreX = mapCentreX;
                    style.centreZ = mapCentreZ;
                    mapDrawnThisFrame = true;
                    SDL_FRect mapRect{ static_cast<float>(mapX), static_cast<float>(panelY),
                                       static_cast<float>(mapW), static_cast<float>(mapH) };
                    // The cells to show come already worked out, with the Auto
                    // Mapper taken into account (CreatureSight::MapReveal).
                    mapDrawnRect = ALTEngine::Renderer::DrawMinimap(renderer, *level, mapRect,
                                                     playerGridX, playerGridZ, playerYaw, style,
                                                     minimapVisited);

                    // Centred under the MAP, since that is what this panel shows.
                    int modelW = fitWidth(260);
                    int modelX = mapX + (mapW - modelW) / 2;
                    if (modelX < panelX) { modelX = panelX; }
                    DrawPickModModel(renderer, cdDirectory, node.modelIndex,
                                     modelX, panelY + mapH + gap, modelW, modelHeight, scale, rotationAngle);
                    notAvailableY = panelY + mapH + gap + modelHeight + gap;
                    statusCentreX = mapX + mapW / 2;
                    // The map's keys, under it beside the model.
                    if (mapZoomAllowed)
                    {
                        const std::string keys = ALTEngine::Bootstrap::Tr(
                            mapMode ? ALTEngine::Bootstrap::StringId::AutoMapperZoomKeys
                                    : ALTEngine::Bootstrap::StringId::AutoMapperZoomEnter, language);
                        DrawBitmapText(renderer, keys, mapX, panelY + mapH + gap, scale,
                                       mapMode ? COLOR_CURSOR : COLOR_STATUS);
                    }
                }
                else
                {
                    DrawPickModModel(renderer, cdDirectory, node.modelIndex, centredX(260), panelY, fitWidth(260), 200, scale, rotationAngle);
                }
                // Status under the model: what the player has, and which weapon
                // is in hand - the original labels both (Edward, 2026).
                {
                    ALTEngine::Bootstrap::StringId statusId = ALTEngine::Bootstrap::StringId::NotAvailable;
                    Color statusColor = COLOR_STATUS;
                    bool showStatus = true;

                    if (owned)
                    {
                        bool isEquipped =
                            (topLabel == "9mm Pistol" && inventory.pistol.equipped) ||
                            (topLabel == "Shotgun" && inventory.shotgun.equipped) ||
                            (topLabel == "Flamethrower" && inventory.flamethrower.equipped) ||
                            (topLabel == "Pulse Rifle" && inventory.pulseRifle.equipped) ||
                            (topLabel == "Smart Gun" && inventory.smartGun.equipped);

                        statusId = isEquipped ? ALTEngine::Bootstrap::StringId::Selected
                                              : ALTEngine::Bootstrap::StringId::Available;
                        statusColor = isEquipped ? COLOR_EQUIPPED : COLOR_CURSOR;
                    }

                    if (showStatus)
                    {
                        std::string status = ALTEngine::Bootstrap::Tr(statusId, language);
                        DrawBitmapText(renderer, status,
                                       statusCentreX - TextWidth(status, scale) / 2,
                                       notAvailableY, scale, statusColor);
                    }
                }
            }

            // Description line, drawn exactly like the Options menu's: the
            // deepest node on the path that HAS one, greedy word-wrapped to the
            // window, growing upward from a fixed bottom so extra lines never
            // push into anything (Edward, 2026 - "same location as the
            // description for the Modern options").
            {
                const MenuNode* node = &root;
                const MenuNode* described = nullptr;
                for (size_t depth = 0; depth < path.size(); ++depth)
                {
                    int childIndex = path[depth];
                    if (childIndex < 0 || static_cast<size_t>(childIndex) >= node->children.size()) { break; }
                    node = &node->children[static_cast<size_t>(childIndex)];
                    if (node->descriptionStringId >= 0) { described = node; }
                }

                if (described)
                {
                    int windowW = 0, windowH = 0;
                    SDL_GetRenderOutputSize(renderer, &windowW, &windowH);

                    std::string description = ALTEngine::Bootstrap::Tr(
                        static_cast<ALTEngine::Bootstrap::StringId>(described->descriptionStringId), language);

                    ALTEngine::Bootstrap::DrawDescription(renderer, description, windowW, windowH,
                                                          scale, rowHeight, COLOR_DIM);
                }
            }

            mapWasDrawn = mapDrawnThisFrame;
            mapDrawnThisFrame = false;
            SDL_RenderPresent(renderer);
        }

        // The cheats as they stand when the menu closes, not only the ones
        // changed this time: a cheat left alone stays as it was, and with
        // Enable Cheats turned off in Options every cheat is off. (The result
        // used to carry only what was picked this time, so a cheat untouched
        // came back off.)
        {
            ALTEngine::Bootstrap::Config cheatConfig;
            const bool enabled = ALTEngine::Bootstrap::ModernSettings(cheatConfig).IsActive(
                ALTEngine::Bootstrap::ModernFeature::EnableCheats);
            const auto isOn = [&cheatConfig](const char* key) {
                const auto stored = cheatConfig.Get(key);
                return stored.has_value() && *stored == "On";
            };
            result.cheatFullyLoaded = enabled && isOn("CheatFullyLoaded");
            result.cheatMaximumHealth = enabled && isOn("CheatMaximumHealth");
        }
        return result;
    }
}
