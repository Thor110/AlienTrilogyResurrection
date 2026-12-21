#include "MenuController.h"
#include "../Bootstrap/ModernSettings.h"
#include "../Bootstrap/TestingSettings.h"
#include "MenuTree.h"
#include "../Formats/LevelList.h"
#include "../Bootstrap/ModernPresets.h"
#include "MenuNavigation.h"
#include "../Audio/MusicPlayer.h"
#include "../Audio/SfxPlayer.h"
#include "../Bootstrap/AppWindow.h"
#include "../Bootstrap/Font8x8.h"
#include "../Bootstrap/ResolutionSettings.h"
#include "../Formats/SplashImageLoader.h"
#include "../Renderer/ModelRenderer.h"
#include "../Renderer/ModelPreview.h"
#include "../Screens/MenuBackground.h"
#include "../Screens/ScreenFadeDraw.h"
#include "../Game/DemoPlayback.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>
#include "Bootstrap/Gamepad.h"

namespace ALTEngine::Menu
{
    using ALTEngine::Audio::MusicPlayer;
    using ALTEngine::Audio::SfxId;
    using ALTEngine::Audio::SfxPlayer;
    using ALTEngine::Bootstrap::AppWindow;
    using ALTEngine::Bootstrap::AudioSettings;
    using ALTEngine::Bootstrap::CameraSwaySettings;
    using ALTEngine::Bootstrap::Color;
    using ALTEngine::Bootstrap::ComputeMenuScale;
    using ALTEngine::Bootstrap::Difficulty;
    using ALTEngine::Bootstrap::DifficultySettings;
    using ALTEngine::Bootstrap::DisplayMode;
    using ALTEngine::Bootstrap::DrawBitmapText;
    using ALTEngine::Bootstrap::DrawRoundedRect;
    using ALTEngine::Bootstrap::Language;
    using ALTEngine::Bootstrap::LanguageSettings;
    using ALTEngine::Bootstrap::KeyBindings;
    using ALTEngine::Bootstrap::LerpColor;
    using ALTEngine::Bootstrap::PulsePhase;
    using ALTEngine::Bootstrap::RenderFidelity;
    using ALTEngine::Bootstrap::RenderSettings;
    using ALTEngine::Bootstrap::ResolutionSettings;
    using ALTEngine::Bootstrap::TextHeight;
    using ALTEngine::Bootstrap::TextWidth;
    using ALTEngine::Formats::SplashImage;
    using ALTEngine::Formats::SplashImageLoader;
    using ALTEngine::Renderer::ModelRenderer;
    using ALTEngine::Screens::DrawMenuBackground;

    namespace
    {
        constexpr Color COLOR_GREEN{ 51, 255, 102, 255 };
        constexpr Color COLOR_GREEN_DIM{ 24, 130, 52, 255 };
        constexpr Color COLOR_HIGHLIGHT_BG{ 0, 40, 15, 255 };        // very dark green - every row's default box now (Edward, 2026), not just the selected one
        constexpr Color COLOR_HIGHLIGHT_BG_LIGHT{ 20, 130, 60, 255 }; // light green - pulse target for the current cursor row
        constexpr Color COLOR_DISABLED_TEXT{ 12, 65, 26, 255 };       // dark green text for disabled items (Controls hardware not yet tested) - darker than COLOR_GREEN_DIM, stays this dark even when the cursor is on it
        constexpr Color COLOR_WHITE{ 255, 255, 255, 255 };

        // Music/SFX volume and Mouse Sensitivity (Edward, 2026: "keep
        // the design of the slider which now only resides in the pause
        // menu... revert to that so that we can match the original
        // aesthetic") - identified by the same inputActionIndex
        // sentinel range used throughout this file for rendering
        // (DrawColumn) and input handling (AdjustNumericSettingIfOnEntry/
        // TryEnterSliderIfOnEntry). One shared definition rather than
        // three separate copies of the same -5..-3 range check.
        bool IsSliderEntry(const MenuNode& node)
        {
            return node.inputActionIndex >= -7 && node.inputActionIndex <= -3;
        }

        // Queries the real available fullscreen display modes for the
        // window's current display, deduped by resolution (ignoring
        // refresh rate - the Resolution menu picks a size, not a
        // specific refresh rate) and sorted widest-first. Falls back to
        // an empty list (Resolution submenu just has no options) if
        // nothing could be queried, rather than failing the whole menu.
        std::vector<std::string> QueryResolutionLabels(SDL_Window* window)
        {
            std::vector<std::string> labels;
            if (!window) { return labels; }

            SDL_DisplayID display = SDL_GetDisplayForWindow(window);
            if (display == 0) { return labels; }

            int count = 0;
            SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display, &count);
            if (!modes) { return labels; }

            std::vector<std::pair<int, int>> seen;
            for (int i = 0; i < count; ++i)
            {
                int w = modes[i]->w, h = modes[i]->h;
                if (std::find(seen.begin(), seen.end(), std::make_pair(w, h)) == seen.end())
                {
                    seen.push_back({ w, h });
                }
            }
            SDL_free(modes);

            std::sort(seen.begin(), seen.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            for (const auto& [w, h] : seen) { labels.push_back(std::to_string(w) + "x" + std::to_string(h)); }
            return labels;
        }

        // Placeholder for the eventual real 3D model render - a labeled
        // box showing the model index. See MenuNode.h. Used as a
        // fallback by DrawModel below if GPU rendering isn't available.
        void DrawModelPlaceholder(SDL_Renderer* renderer, int modelIndex, int x, int y, int w, int h, int scale)
        {
            if (modelIndex < 0) { return; }

            SDL_SetRenderDrawColor(renderer, COLOR_GREEN_DIM.r, COLOR_GREEN_DIM.g, COLOR_GREEN_DIM.b, 255);
            SDL_FRect box{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h) };
            SDL_RenderRect(renderer, &box);

            std::string label = "[MODEL #" + std::to_string(modelIndex) + "]";
            int textX = x + (w - TextWidth(label, scale)) / 2;
            int textY = y + h / 2 - TextHeight(scale) / 2;
            DrawBitmapText(renderer, label, textX, textY, scale, COLOR_GREEN_DIM);
        }

        // Renders the real spinning 3D model via the shared
        // DrawModelPreview helper (src/Renderer/ModelPreview.h) -
        // falls back to DrawModelPlaceholder if the GPU pipeline isn't
        // available or this specific model fails to load, so the menu
        // stays fully usable either way.
        void DrawModel(SDL_Renderer* renderer, const std::filesystem::path& cdDirectory, int modelIndex,
                        int x, int y, int w, int h, int scale, float rotationAngle)
        {
            if (modelIndex < 0) { return; }

            ALTEngine::Renderer::ModelPreviewSource source = ALTEngine::Renderer::ModelPreviewSource::ForOptobj(cdDirectory, modelIndex);

            if (!ALTEngine::Renderer::DrawModelPreview(renderer, source, x, y, w, h, rotationAngle))
            {
                DrawModelPlaceholder(renderer, modelIndex, x, y, w, h, scale);
            }
        }

        // Returns the column's width (fitted to its widest label + padding)
        // so callers can pack the next column tightly against it, matching
        // the reference layout where each column's width follows its own
        // content (the Redefine column is visibly narrower than the
        // device list, which is narrower than the main Options list).
        //
        // selectedIndex = -1 means no highlight at all - used for the
        // one-ahead preview column on pure navigation lists (Volume,
        // Controls), where no child represents a real "current value"
        // to indicate (Edward, 2026: "Volume's list shouldn't have a
        // highlight until entered as neither Music or SFX are 'active'
        // or selected"). pulseSelected controls whether the selected
        // row's box animates between dark/light green (true - the real
        // cursor column) or stays a static light green (false - a
        // settings-list preview column showing its current value one
        // column ahead of actually entering it).
        // Scrolling for lists too long to fit. Returns the index of the first
        // visible row and how many to draw, keeping the selection roughly
        // centred but never scrolling past either end.
        //
        // Needed once the level select existed: 46 rows do not fit on any
        // sensible window, and without this the rows past the bottom were drawn
        // off-screen and simply unreachable to look at even though navigation
        // could still reach them.
        struct ScrollWindow { int first; int count; bool moreAbove; bool moreBelow; };

        ScrollWindow ComputeScrollWindow(int itemCount, int selectedIndex, int maxVisibleRows)
        {
            if (maxVisibleRows <= 0 || itemCount <= maxVisibleRows)
            {
                return { 0, itemCount, false, false };
            }
            int first = selectedIndex - maxVisibleRows / 2;
            int lastPossibleFirst = itemCount - maxVisibleRows;
            if (first < 0) { first = 0; }
            if (first > lastPossibleFirst) { first = lastPossibleFirst; }
            return { first, maxVisibleRows, first > 0, first + maxVisibleRows < itemCount };
        }

        int DrawColumn(SDL_Renderer* renderer, const std::vector<MenuNode>& items, int selectedIndex, bool pulseSelected,
                        int x, int y, int rowHeight, int scale, Language language, int maxVisibleRows = 0)
        {
            // Music/SFX volume and Mouse Sensitivity (Edward, 2026:
            // "keep the design of the slider which now only resides in
            // the pause menu... revert to that so that we can match the
            // original aesthetic") - see IsSliderEntry above.

            // Box width is label text only - the slider sits outside/to
            // the right of the box, not stretching it, matching the
            // pause menu exactly (Edward, 2026: "The slider should not
            // be within the button, it should be to the right of the
            // button like it was before and still is in the pause
            // menu").
            int width = 0;
            for (const auto& item : items) { width = std::max(width, TextWidth(DisplayLabel(item, language), scale)); }
            width += scale * 8; // padding

            // Fixed barX (not relative to each label's own width) so
            // Music/SFX/Mouse Sensitivity's bars all align in a column,
            // same as the pause menu's own "fixed X so SFX/Music's bars
            // align regardless of their different label widths".
            int barX = x + width + scale * 8;

            float pulse = pulseSelected ? PulsePhase() : 1.0f;

            ScrollWindow window = ComputeScrollWindow(static_cast<int>(items.size()), selectedIndex, maxVisibleRows);

            for (int i = window.first; i < window.first + window.count; ++i)
            {
                int rowY = y + (i - window.first) * rowHeight;
                bool isSelected = (i == selectedIndex);
                bool enabled = items[i].enabled;

                // Every row gets a box now (Edward, 2026: "a disabled
                // version of the current highlight around all options
                // and pause menu items") - very dark green by default,
                // brighter and pulsing for the selected row regardless
                // of whether that item is enabled (Edward, 2026: "make
                // it so that disabled menu items in the controls
                // section still have a highlight to indicate the
                // currently selected item... a matching pulsing
                // highlight, just leaving the darker text in place") -
                // only the text brightens to full green, and only when
                // the item is actually enabled.
                Color boxColor = COLOR_HIGHLIGHT_BG;
                Color textColor = enabled ? COLOR_GREEN_DIM : COLOR_DISABLED_TEXT;

                if (isSelected)
                {
                    boxColor = LerpColor(COLOR_HIGHLIGHT_BG, COLOR_HIGHLIGHT_BG_LIGHT, pulse);
                    if (enabled) { textColor = COLOR_GREEN; }
                }

                int boxHeight = rowHeight - scale * 2;
                SDL_FRect bar{ static_cast<float>(x), static_cast<float>(rowY), static_cast<float>(width), static_cast<float>(boxHeight) };
                DrawRoundedRect(renderer, bar, static_cast<float>(scale * 2), boxColor);

                std::string label = DisplayLabel(items[i], language);
                if (IsSliderEntry(items[i]))
                {
                    // rowY/boxHeight passed directly (not a pre-computed
                    // text Y) so the label and the slider cells - which
                    // have different heights - each get centered
                    // correctly within the same box (Edward, 2026: "the
                    // squares of the sliders are not aligned with the
                    // buttons themselves").
                    DrawSlider(renderer, label, items[i].sliderValue, x + scale * 4, barX, rowY, boxHeight, scale, textColor, COLOR_GREEN, COLOR_HIGHLIGHT_BG);
                }
                else
                {
                    int textY = rowY + (rowHeight - TextHeight(scale)) / 2;
                    DrawBitmapText(renderer, label, x + scale * 4, textY, scale, textColor);
                }
            }

            // Tell the player the list continues. Drawn in the row gutter just
            // outside the boxes so they never overlap a label, and with the
            // position count so a long list is navigable rather than a mystery.
            if (window.moreAbove || window.moreBelow)
            {
                char position[32];
                std::snprintf(position, sizeof(position), "%d/%d", selectedIndex + 1, static_cast<int>(items.size()));
                if (window.moreAbove)
                {
                    DrawBitmapText(renderer, "^", x + width + scale * 2, y, scale, COLOR_GREEN_DIM);
                }
                if (window.moreBelow)
                {
                    int lastRowY = y + (window.count - 1) * rowHeight;
                    DrawBitmapText(renderer, "v", x + width + scale * 2, lastRowY, scale, COLOR_GREEN_DIM);
                    DrawBitmapText(renderer, position, x + width + scale * 2, lastRowY - rowHeight, scale, COLOR_GREEN_DIM);
                }
                else
                {
                    DrawBitmapText(renderer, position, x + width + scale * 2,
                                    y + window.count * rowHeight, scale, COLOR_GREEN_DIM);
                }
            }

            return width;
        }

        // Main menu specifically: no highlight box at all - just text,
        // green by default, white when selected. Distinct from DrawColumn
        // (used for Options, which keeps its filled-bar highlight).
        void DrawMainMenuList(SDL_Renderer* renderer, const std::vector<MenuNode>& items, int selectedIndex,
            int windowW, int y, int rowHeight, int scale, Language language, int maxVisibleRows = 0)
        {
            float pulse = PulsePhase();
            ScrollWindow window = ComputeScrollWindow(static_cast<int>(items.size()), selectedIndex, maxVisibleRows);
            for (int i = window.first; i < window.first + window.count; ++i)
            {
                int rowY = y + (i - window.first) * rowHeight;
                bool isSelected = (i == selectedIndex);
                Color textColor = isSelected ? LerpColor(COLOR_GREEN, COLOR_WHITE, pulse) : COLOR_GREEN;

                std::string text = DisplayLabel(items[i], language);
                int textW = TextWidth(text, scale);
                int textX = (windowW - textW) / 2;

                DrawBitmapText(renderer, text, textX, rowY + (rowHeight - TextHeight(scale)) / 2, scale, textColor);
            }
        }

        // Applies the meaning of an Action leaf once "Toggled" - only
        // Quality, Resolution, and Language actually have somewhere to
        // persist to right now. Camera Sway/Difficulty selections are
        // visually confirmed (highlighted) but not backed by a real
        // setting yet - no gameplay system exists to apply them to.
        // Re-reads the Modern list's selections from config. Needed
        // because these entries are not independent: Enable All changes
        // what every feature below it displays, and initialSelectedChild
        // is otherwise only refreshed for the one node just changed, so
        // siblings kept showing whatever they read when the tree was
        // built at boot.
        // Re-reads the persisted Graphics settings into the tree's selected
        // children. Counterpart of RefreshModernSelections; see the note at
        // its call site for why this is needed.
        // Single source of truth for the Modern menu's label -> feature
        // mapping. There were previously THREE independent copies of this: the
        // display refresh, the leaf handler, and an outer `else if` gate that
        // decided whether the handler ran at all. Adding a feature meant
        // updating all three, and missing the gate meant the setting silently
        // did nothing at all - which is exactly what happened to Free Look and
        // Render Distance (Edward, 2026).
        bool ModernFeatureForLabel(const std::string& label, ALTEngine::Bootstrap::ModernFeature& out)
        {
            using ALTEngine::Bootstrap::ModernFeature;
            for (ModernFeature f : ALTEngine::Bootstrap::ModernSettings::AllFeatures)
            {
                if (label == ALTEngine::Bootstrap::ModernSettings::MenuLabel(f)) { out = f; return true; }
            }
            return false;
        }

        // True for any label the Modern group's leaf handler must run for.
        bool IsModernMenuLabel(const std::string& label)
        {
            ALTEngine::Bootstrap::ModernFeature ignored{};
            return label == "Enable All" || ModernFeatureForLabel(label, ignored);
        }

        // Finds a top-level menu list by label. The Options subtree used to be
        // reached as root.children[3], a hardcoded index that silently pointed
        // at the wrong node the moment anything was inserted above it - which
        // adding the level select did.
        MenuNode* FindTopLevel(MenuNode& root, const std::string& label)
        {
            for (MenuNode& child : root.children)
            {
                if (child.label == label) { return &child; }
            }
            return nullptr;
        }

        void RefreshGraphicsSelections(MenuNode& optionsRoot)
        {
            ALTEngine::Bootstrap::Config config;
            ALTEngine::Bootstrap::RenderSettings render(config);

            auto selectByLabel = [](MenuNode& list, const std::string& label) {
                for (size_t i = 0; i < list.children.size(); ++i)
                {
                    if (list.children[i].label == label) { list.initialSelectedChild = static_cast<int>(i); return; }
                }
            };

            for (auto& group : optionsRoot.children)
            {
                if (group.label != "Graphics") { continue; }
                for (auto& node : group.children)
                {
                    if (node.label == "Quality")
                    {
                        selectByLabel(node, render.Get() == ALTEngine::Bootstrap::RenderFidelity::Smoothed
                                            ? "Smoothed" : "Original");
                    }
                    else if (node.label == "VSync")
                    {
                        selectByLabel(node, render.VSync() ? "On" : "Off");
                    }
                    else if (node.label == "Renderer")
                    {
                        selectByLabel(node, RenderSettings::DriverLabel(render.GpuDriver()));
                    }
                    else if (node.label == "Display Mode")
                    {
                        switch (render.GetDisplayMode())
                        {
                        case ALTEngine::Bootstrap::DisplayMode::Windowed:   selectByLabel(node, "Windowed"); break;
                        case ALTEngine::Bootstrap::DisplayMode::Borderless: selectByLabel(node, "Borderless"); break;
                        default:                                            selectByLabel(node, "Fullscreen"); break;
                        }
                    }
                }
            }
        }

        void RefreshModernSelections(MenuNode& optionsRoot)
        {
            using ALTEngine::Bootstrap::ModernFeature;
            using ALTEngine::Bootstrap::ModernMode;

            ALTEngine::Bootstrap::Config config;
            ALTEngine::Bootstrap::ModernSettings modern(config);
            ModernMode mode = modern.Mode();

            auto selectByLabel = [](MenuNode& list, const std::string& label) {
                for (size_t i = 0; i < list.children.size(); ++i)
                {
                    if (list.children[i].label == label) { list.initialSelectedChild = static_cast<int>(i); return; }
                }
            };

            for (auto& group : optionsRoot.children)
            {
                if (group.label != "Modern") { continue; }
                for (auto& node : group.children)
                {
                    if (node.label == "Enable All")
                    {
                        // Preset mode selects the row whose label is the stored
                        // preset key.
                        selectByLabel(node, mode == ModernMode::On ? "On"
                                          : mode == ModernMode::Custom ? "Custom"
                                          : mode == ModernMode::Preset ? modern.PresetKey()
                                          : "Off");
                    }
                    else
                    {
                        ModernFeature feature = ModernFeature::SkipEndLevelScreen;
                        bool known = ModernFeatureForLabel(node.label, feature);

                        if (known)
                        {
                            // Effective, not the stored toggle - otherwise a
                            // preset's rows show whatever Custom last held.
                            bool effective = modern.IsActive(feature);
                            selectByLabel(node, effective ? "On" : "Off");
                        }
                    }
                }
            }
        }

        // Modern > Testing: every row's selection from the stored options. The
        // rows depend on each other through "All Testing Options", so the
        // whole list is refreshed whenever one of them changes.
        bool IsTestingMenuLabel(const std::string& label)
        {
            ALTEngine::Bootstrap::TestingOption ignored{};
            return label == ALTEngine::Bootstrap::TestingSettings::ALL_LABEL
                || ALTEngine::Bootstrap::TestingSettings::ForMenuLabel(label, ignored);
        }

        void RefreshTestingSelections(MenuNode& optionsRoot)
        {
            using ALTEngine::Bootstrap::TestingSettings;
            ALTEngine::Bootstrap::Config config;
            TestingSettings testing(config);
            auto selectByLabel = [](MenuNode& list, const std::string& label) {
                for (size_t i = 0; i < list.children.size(); ++i)
                {
                    if (list.children[i].label == label) { list.initialSelectedChild = static_cast<int>(i); return; }
                }
            };
            for (auto& group : optionsRoot.children)
            {
                if (group.label != "Modern") { continue; }
                for (auto& list : group.children)
                {
                    if (list.label != "Testing") { continue; }
                    for (auto& node : list.children)
                    {
                        ALTEngine::Bootstrap::TestingOption option{};
                        if (node.label == TestingSettings::ALL_LABEL) { selectByLabel(node, testing.AllOn() ? "On" : "Off"); }
                        else if (TestingSettings::ForMenuLabel(node.label, option)) { selectByLabel(node, testing.IsOn(option) ? "On" : "Off"); }
                    }
                }
            }
        }

        void ApplyLeafAction(const std::string& parentLabel, const std::string& leafLabel,
                              RenderSettings& renderSettings, ResolutionSettings& resolutionSettings,
                              DifficultySettings& difficultySettings, CameraSwaySettings& cameraSwaySettings,
                              LanguageSettings& languageSettings, Language& language)
        {
            if (parentLabel == "Quality")
            {
                bool smoothed = (leafLabel == "Smoothed");
                renderSettings.Set(smoothed ? RenderFidelity::Smoothed : RenderFidelity::Original);
                // Apply it now as well as persisting it. Until this call
                // existed the option was stored and then never read by
                // anything, so choosing Original had no visible effect at all.
                ALTEngine::Renderer::ModelRenderer::SetTextureSmoothing(smoothed);
            }
            else if (parentLabel == "Resolution")
            {
                int width = 0, height = 0;
                if (std::sscanf(leafLabel.c_str(), "%dx%d", &width, &height) == 2 && width > 0 && height > 0)
                {
                    // Always set the exclusive-fullscreen preference
                    // (harmless if not currently in that mode - it just
                    // takes effect whenever Fullscreen is next entered).
                    bool ok = AppWindow::Instance().ApplyFullscreenResolution(width, height);

                    // But that call alone does nothing visible while in
                    // Windowed mode (Edward, 2026: "resolutions don't
                    // apply when in windowed mode, at all") - resize the
                    // actual window directly for that case.
                    if (renderSettings.GetDisplayMode() == DisplayMode::Windowed)
                    {
                        AppWindow::Instance().SetWindowedSize(width, height);
                        ok = true;
                    }

                    if (ok) { resolutionSettings.Set(width, height); }
                }
            }
            else if (IsModernMenuLabel(parentLabel))
            {
                ALTEngine::Bootstrap::Config modernConfig;
                ALTEngine::Bootstrap::ModernSettings modern(modernConfig);
                if (parentLabel == "Enable All")
                {
                    // A row whose label is a preset KEY selects that preset;
                    // the three fixed rows set the mode directly. Matching by
                    // key means adding a preset needs no change here.
                    if (ALTEngine::Bootstrap::FindPreset(leafLabel))
                    {
                        modern.SetPreset(leafLabel);
                    }
                    else
                    {
                        modern.SetMode(leafLabel == "On" ? ALTEngine::Bootstrap::ModernMode::On
                                      : leafLabel == "Custom" ? ALTEngine::Bootstrap::ModernMode::Custom
                                      : ALTEngine::Bootstrap::ModernMode::Off);
                    }
                }
                else
                {
                    auto feature = ALTEngine::Bootstrap::ModernFeature::SkipEndLevelScreen;
                    ModernFeatureForLabel(parentLabel, feature);
                    // SetFeature switches to Custom itself, and preserves
                    // every other feature's effective state while doing so.
                    modern.SetFeature(feature, leafLabel == "On");
                }
            }
            else if (parentLabel == ALTEngine::Bootstrap::TestingSettings::ALL_LABEL)
            {
                ALTEngine::Bootstrap::Config testingConfig;
                ALTEngine::Bootstrap::TestingSettings(testingConfig).SetAll(leafLabel == "On");
            }
            else if (ALTEngine::Bootstrap::TestingOption option{};
                     ALTEngine::Bootstrap::TestingSettings::ForMenuLabel(parentLabel, option))
            {
                ALTEngine::Bootstrap::Config testingConfig;
                ALTEngine::Bootstrap::TestingSettings(testingConfig).Set(option, leafLabel == "On");
            }
            else if (parentLabel == "Renderer")
            {
                // Read when the GPU device is made: the next start.
                renderSettings.SetGpuDriver(RenderSettings::DriverForLabel(leafLabel));
            }
            else if (parentLabel == "VSync")
            {
                bool enabled = (leafLabel == "On");
                renderSettings.SetVSync(enabled);
                AppWindow::Instance().SetVSync(enabled);
            }
            else if (parentLabel == "Display Mode")
            {
                DisplayMode mode = leafLabel == "Windowed" ? DisplayMode::Windowed
                                  : leafLabel == "Borderless" ? DisplayMode::Borderless
                                  : DisplayMode::Fullscreen;
                renderSettings.SetDisplayMode(mode);

                // Windowed needs an actual size - use whatever
                // Resolution is currently set to, rather than a
                // hardcoded default that would silently ignore it
                // (Edward, 2026).
                auto savedResolution = resolutionSettings.Get();
                if (savedResolution.has_value())
                {
                    AppWindow::Instance().SetDisplayMode(mode, savedResolution->first, savedResolution->second);
                }
                else
                {
                    AppWindow::Instance().SetDisplayMode(mode);
                }
            }
            else if (parentLabel == "Language")
            {
                if (leafLabel == "Français") { language = Language::French; }
                else if (leafLabel == "Italiano") { language = Language::Italian; }
                else if (leafLabel == "Español") { language = Language::Spanish; }
                else { language = Language::English; }
                languageSettings.Set(language);
            }
            // Difficulty and Camera Sway - Edward, 2026: previously
            // completely unwired, selecting either did nothing at all.
            else if (parentLabel == "Difficulty")
            {
                Difficulty difficulty = leafLabel == "Raging Terror" ? Difficulty::RagingTerror
                                       : leafLabel == "Xenomania" ? Difficulty::Xenomania
                                       : Difficulty::AcidReign;
                difficultySettings.Set(difficulty);
            }
            else if (parentLabel == "Camera Sway")
            {
                cameraSwaySettings.Set(leafLabel == "On");
            }
            else if (parentLabel == "Invert Look")
            {
                ALTEngine::Bootstrap::Config lookConfig;
                ALTEngine::Bootstrap::InvertLookSettings(lookConfig).Set(leafLabel == "On");
            }
        }
    }

    bool MenuController::skipNextFadeIn = false;

    MenuResult MenuController::Run(
        const std::filesystem::path& cdDirectory,
        RenderSettings& renderSettings,
        ResolutionSettings& resolutionSettings,
        DifficultySettings& difficultySettings,
        CameraSwaySettings& cameraSwaySettings,
        LanguageSettings& languageSettings,
        KeyBindings& keyBindings,
        AudioSettings& audioSettings,
        Language& language,
        std::vector<int>& mainPath,
        bool startInOptionsOnly)
    {
        AppWindow& app = AppWindow::Instance();
        if (!app.EnsureCreated())
        {
            return { true, "", "" };
        }
        SDL_Renderer* renderer = app.Renderer();

        // Apply a previously-saved resolution, if any - otherwise leave
        // the desktop's current mode alone.
        std::string currentResolutionLabel;
        if (auto saved = resolutionSettings.Get())
        {
            app.ApplyFullscreenResolution(saved->first, saved->second);
            currentResolutionLabel = std::to_string(saved->first) + "x" + std::to_string(saved->second);
        }

        std::vector<std::string> resolutionLabels = QueryResolutionLabels(app.Window());

        int mainBgW = 0, mainBgH = 0, optionsBgW = 0, optionsBgH = 0;
        SDL_Texture* mainBg = startInOptionsOnly ? nullptr : ALTEngine::Screens::LoadMenuBackground(cdDirectory, renderer, 0, mainBgW, mainBgH);
        // nullptr when opened from the pause menu (Edward, 2026: "the
        // background menu is still showing when accessing the options
        // menu from the pause menu") - DrawMenuBackground is nullptr-
        // safe (clears to black), same pattern SaveSlotScreen's own
        // showBackground=false already uses.
        SDL_Texture* optionsBg = startInOptionsOnly ? nullptr : ALTEngine::Screens::LoadMenuBackground(cdDirectory, renderer, 1, optionsBgW, optionsBgH);

        // Current values of every persisted setting the Options tree
        // needs, so each settings list starts on whichever child
        // actually matches what's saved, rather than always resetting
        // to the first option (Edward, 2026: "so that the correct entry
        // is selected when you enter each list").
        MenuSettingsSnapshot settingsSnapshot;
        settingsSnapshot.quality = renderSettings.Get();
        settingsSnapshot.resolutionLabel = currentResolutionLabel;
        settingsSnapshot.vsync = renderSettings.VSync();
        settingsSnapshot.displayMode = renderSettings.GetDisplayMode();
        settingsSnapshot.difficulty = difficultySettings.Get();
        settingsSnapshot.cameraSwayOn = cameraSwaySettings.Get();
        settingsSnapshot.language = language;

        // TEMPORARY level select rows, one per level from LevelManifest.json.
        // Empty vector = the list is omitted entirely.
        // Rows are supplied only when Modern > Level Select is on; an empty
        // vector omits the main-menu entry entirely. Rebuilt whenever the
        // feature is toggled, since the main menu's contents change.
        auto buildLevelSelectLabels = []() {
            std::vector<std::string> labels;
            ALTEngine::Bootstrap::Config config;
            ALTEngine::Bootstrap::ModernSettings modern(config);
            if (!modern.IsActive(ALTEngine::Bootstrap::ModernFeature::LevelSelect)) { return labels; }
            for (const auto& level : ALTEngine::Formats::LoadLevelList("data/LevelManifest.json"))
            {
                labels.push_back(level.label);
            }
            return labels;
        };
        std::vector<std::string> levelSelectLabels = buildLevelSelectLabels();
        // OURS: the main menu's Explorer Mode entry, only while Modern >
        // Explorer Mode is on. Read again whenever the tree is rebuilt.
        auto explorerModeOn = []() {
            ALTEngine::Bootstrap::Config config;
            return ALTEngine::Bootstrap::ModernSettings(config).IsActive(ALTEngine::Bootstrap::ModernFeature::ExplorerMode);
        };

        MenuNode root = BuildMainMenuTree(resolutionLabels, settingsSnapshot, keyBindings, audioSettings,
                                          /*includeCredits=*/!startInOptionsOnly, levelSelectLabels,
                                          explorerModeOn());
        // The Options subtree. Found by LABEL rather than the hardcoded
        // root.children[3] it used to be - that index silently pointed at the
        // wrong node the moment anything was inserted above it in the main menu.
        MenuNode* optionsRootPtr = FindTopLevel(root, "Options");
        if (!optionsRootPtr) { return MenuResult{}; }

        // OPTOBJ preload queue - built here, drained in a blocking
        // loading phase below (not incrementally inside the main menu
        // loop). Edward, 2026: "don't pop up the main menu screen
        // unless it is loaded, that way the lingering black screen from
        // skipping naturally covers it" - and separately, this closes a
        // real gap: incremental loading inside the main loop meant a
        // fast player could reach "Start Game" before OPTOBJ finished
        // loading, and since the model cache now persists across screen
        // transitions (see ModelRenderer::Shutdown's own doc comment -
        // no longer destroyed when leaving the menu), the ONLY place
        // OPTOBJ is guaranteed to finish loading is here, before the
        // menu becomes interactive at all.
        //
        // Initialize() MUST be called before any of this - without it,
        // device is still null, so every LoadModel/RenderToRgba call
        // below silently returns false/empty immediately (see their own
        // "if (!device) return" early-outs). This was a real bug: the
        // whole blocking phase "completed" in a single frame having
        // preloaded nothing at all, which is exactly why it looked like
        // it "changed nothing" - Initialize() was still only ever
        // getting called for the first time inside DrawModelPreview,
        // i.e. on the user's actual first visit to Options, which is
        // where the full cold-start cost was still landing.
        ALTEngine::Renderer::ModelRenderer::Initialize();
        // Push the persisted Quality choice into the renderer at startup,
        // otherwise it would only take effect after the user re-picked it.
        ALTEngine::Renderer::ModelRenderer::SetTextureSmoothing(
            renderSettings.Get() == RenderFidelity::Smoothed);

        std::vector<ALTEngine::Renderer::PreloadRequest> modelPreloadQueue;
        for (int i = 0; i < 14; i++)
        {
            auto source = ALTEngine::Renderer::ModelPreviewSource::ForOptobj(cdDirectory, i);
            modelPreloadQueue.push_back({ source.CacheKey(), i, source.objBndPath, source.gfxBndPath,
                                           source.transparentRgb, source.baseRotationRadians });
        }
        size_t modelPreloadNext = 0;
        bool modelPreloadWarmedUp = false;

        // Blocking loading phase - same event-pump-and-present-every-
        // iteration approach already proven not to trigger Windows'
        // "not responding" cursor (see main.cpp's boot sequence), just
        // applied here instead of at boot. Presents a plain black frame
        // each iteration - deliberately no loading text or indicator,
        // matching "the lingering black screen from skipping naturally
        // covers it" (Edward, 2026).
        {
            bool loadingWindowClosed = false;
            while (!modelPreloadWarmedUp)
            {
                SDL_Event loadEvent;
                while (ALTEngine::Bootstrap::Gamepad::PollEvent(&loadEvent))
                {
                    if (loadEvent.type == SDL_EVENT_QUIT) { loadingWindowClosed = true; }
                }
                if (loadingWindowClosed) { break; }

                // Time-budgeted rather than a fixed count per frame -
                // self-adjusts to whatever the actual per-model cost is
                // on the machine it's running on, rather than a guessed
                // fixed number, while still never blocking longer than
                // the budget at a stretch.
                constexpr Uint64 PRELOAD_FRAME_BUDGET_MS = 6;
                Uint64 preloadFrameStart = SDL_GetTicks();
                while (modelPreloadNext < modelPreloadQueue.size() &&
                       (SDL_GetTicks() - preloadFrameStart) < PRELOAD_FRAME_BUDGET_MS)
                {
                    const auto& req = modelPreloadQueue[modelPreloadNext++];
                    ALTEngine::Renderer::ModelRenderer::LoadModel(req.cacheKey, req.meshNumber, req.objBndPath, req.gfxBndPath,
                                                                   req.transparentRgb, req.baseRotationRadians);
                }

                // One-time GPU warm-up, right after the model-data
                // preload queue finishes. Edward, 2026: model data being
                // preloaded (vertex/index/texture buffers uploaded)
                // turned out not to be the whole story - DrawModel only
                // ever gets called from the Options branch, never the
                // main menu, so the render target (EnsureRenderTarget)
                // and the normal render pipeline had never actually
                // been exercised by a real draw call before the user's
                // first visit to Options - and Multitap/SpeakerMusic/
                // SpeakerSfx use a SEPARATE doubleSidedPipeline object
                // that's equally never been used in a real draw before
                // the user first switches to one of those specific
                // models (e.g. Volume). GPU drivers often lazily compile
                // a pipeline's actual GPU-side shader code on its first
                // real draw call, not at creation time - confirmed ~80x
                // slower on the very first RenderToRgba call vs the
                // second, even on software rendering. Two throwaway
                // calls here (one per pipeline, discarding the result)
                // forces that cost to happen now, before the menu is
                // interactive, rather than on the user's first encounter
                // with either path.
                if (modelPreloadNext >= modelPreloadQueue.size() && !modelPreloadWarmedUp)
                {
                    int warmupW = 0, warmupH = 0;
                    SDL_GetRenderOutputSize(renderer, &warmupW, &warmupH);
                    int warmupSize = std::min(warmupW, warmupH);
                    if (warmupSize < 64) { warmupSize = 64; }
                    ALTEngine::Renderer::ModelRenderer::RenderToRgba({ ALTEngine::Renderer::ModelCatalog::Optobj, 0 }, 0.0f, warmupSize, warmupSize);
                    ALTEngine::Renderer::ModelRenderer::RenderToRgba({ ALTEngine::Renderer::ModelCatalog::Optobj, ModelIndex::Multitap }, 0.0f, warmupSize, warmupSize);
                    modelPreloadWarmedUp = true;
                }

                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                SDL_RenderPresent(renderer);
            }

            if (loadingWindowClosed)
            {
                if (mainBg) { SDL_DestroyTexture(mainBg); }
                if (optionsBg) { SDL_DestroyTexture(optionsBg); }
                return { true, "", "" };
            }
        }

        // track02.wav is confirmed as the main menu music (Edward).
        // Plays continuously across the whole menu (Main Menu, Options,
        // Credits) rather than stopping the moment you leave the Main
        // Menu screen specifically - matches how menu music behaves in
        // basically every game with a menu. Started here, after the
        // loading phase above, rather than before it - Edward, 2026:
        // "the music starts playing before the main menu appears" was
        // jarring, hearing menu music over a black loading screen for
        // several seconds before anything shows.
        // Skipped when opened from the pause menu - starting the boot
        // menu's own music mid-gameplay would be a jarring, unwanted
        // side effect (Edward, 2026: "so that it can render without a
        // menu").
        if (!startInOptionsOnly)
        {
            MusicPlayer::PlayLooped(cdDirectory / "MUSIC" / "track02.wav");
            MusicPlayer::SetVolume(audioSettings.MusicVolume());
        }

        enum class Screen { MainMenu, Options, Credits };
        Screen screen = startInOptionsOnly ? Screen::Options : Screen::MainMenu;

        std::vector<int> optionsPath = { 0 };

        // Redefine controls (Edward, 2026) - set while waiting for the
        // next key/mouse-button press to capture as a new binding.
        // Cleared by the capture itself, or by Escape (cancels without
        // changing anything - standard "press a key..." convention).
        bool awaitingRebind = false;
        int rebindActionIndex = -1;
        ALTEngine::Bootstrap::DeviceKind rebindDevice = ALTEngine::Bootstrap::DeviceKind::Keyboard;
        std::string rebindActionLabel;

        // Music/SFX volume and Mouse Sensitivity (Edward, 2026:
        // "Separate the buttons from the sliders, so that you have to
        // press the button to access the slider. That way you can still
        // back out using left, only requiring escape if you have
        // selected the music or sfx slider button.") - false while just
        // navigating (left/right behave like every other entry: back/
        // enter), true only once the button's been pressed, at which
        // point left/right adjust the value and only Escape exits back
        // to normal navigation.
        bool adjustingSlider = false;

        MenuResult result;
        bool running = true;

        // THE SCREEN FADES (Formats::ScreenFade). The main menu fades in as it
        // opens (FUN_00010e38, 0x1150b) and fades out when it starts a game
        // (0x12f70: the level chosen, then FUN_0004eefc). Its pages - Options,
        // the load screen - come and go without one, as do the pause menu's
        // Options.
        namespace SF = ALTEngine::Formats::ScreenFade;
        SF::State fade;
        if (!startInOptionsOnly && !skipNextFadeIn) { SF::StartIn(fade); }
        skipNextFadeIn = false;
        ALTEngine::Screens::ScreenFadeDraw::Clock fadeClock;
        fadeClock.Start();
        bool fadingOut = false;
        bool fadeOutDone = false;
        // The attract cycle (Game::DemoPlayback): the main menu left alone for
        // 0x6d6 frames (0x1376c) moves on to the title sequence or a demo.
        Uint64 idleSince = SDL_GetTicks();

        while (true)
        {
            if (!running && !fadingOut)
            {
                const bool startsGame = !result.windowClosed && !startInOptionsOnly && !fadeOutDone
                    && (result.action == "Start Game" || result.action == "Level Select" || result.action == "Attract");
                if (!startsGame) { break; }
                fadingOut = true;
                SF::StartOut(fade);
            }
            MusicPlayer::Update();

            // Shared Enter/Escape logic, callable from both their own
            // dedicated keys and from left/right (Edward, 2026: "right
            // on the keyboard to enter a menu as well as enter and left
            // ... to escape a menu as well as escape" - matching the
            // original game, which used the arrow keys this way too).
            auto doEnter = [&]() {
                if (screen == Screen::MainMenu)
                {
                    const MenuNode& chosen = WalkPath(root, mainPath);
                    if (chosen.label == "Options")
                    {
                        optionsRootPtr = FindTopLevel(root, "Options");
                        screen = Screen::Options;
                        optionsPath = { 0 };
                    }
                    else if (!chosen.children.empty())
                    {
                        // A main-menu entry that is a LIST rather than an action
                        // - currently just Level Select - reuses the Options
                        // screen by pointing it at that subtree. The main menu
                        // only ever renders root.children, so it cannot show a
                        // nested list itself.
                        MenuNode* sub = FindTopLevel(root, chosen.label);
                        if (sub)
                        {
                            optionsRootPtr = sub;
                            screen = Screen::Options;
                            optionsPath = { 0 };
                        }
                    }
                    else
                    {
                        result.action = chosen.label;
                        running = false;
                    }
                    SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                }
                else if (screen == Screen::Options)
                {
                    std::vector<int> parentPath(optionsPath.begin(), optionsPath.end() - 1);
                    MenuNode& parent = parentPath.empty() ? (*optionsRootPtr) : WalkPath((*optionsRootPtr), parentPath);
                    std::string parentLabel = parent.label;
                    MenuNode& leaf = WalkPath((*optionsRootPtr), optionsPath);

                    // Level Select, under Options > Modern. Its rows are leaves
                    // whose label begins with the dotted code ("1.5.4
                    // L154LEV"), which is exactly the form the briefing and
                    // gameplay screens take. Matched on the PARENT because the
                    // screen root is the Options subtree, not this list.
                    // Only when the screen root IS the level list. Matching on
                    // the parent label as well used to also catch the Modern
                    // feature toggle, whose parent carries the same display
                    // name - see the note in MenuTree.
                    if ((*optionsRootPtr).label == LEVEL_SELECT_LIST_LABEL && leaf.children.empty())
                    {
                        // Guard the code before handing it on. A row label
                        // always starts with the dotted digits, but validating
                        // here means a label that ever stops looking like one
                        // fails visibly at the source instead of arriving at
                        // GameplayScreen as an unloadable level.
                        std::string code = leaf.label.substr(0, leaf.label.find(' '));
                        bool looksLikeCode = !code.empty();
                        for (char c : code)
                        {
                            if (!((c >= '0' && c <= '9') || c == '.')) { looksLikeCode = false; break; }
                        }
                        if (!looksLikeCode)
                        {
                            SDL_Log("MenuController: Level Select row '%s' does not begin with a level code - ignored",
                                    leaf.label.c_str());
                        }
                        else
                        {
                            result.action = "Level Select";
                            result.levelCode = code;
                            running = false;
                        }
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        return;
                    }

                    // Redefine controls (Edward, 2026) - a leaf with a
                    // real inputActionIndex means "capture the next key/
                    // mouse-button press as this action's new binding",
                    // not the normal Enter/Toggled flow.
                    if (leaf.inputActionIndex >= 0)
                    {
                        awaitingRebind = true;
                        rebindActionIndex = leaf.inputActionIndex;
                        rebindDevice = static_cast<ALTEngine::Bootstrap::DeviceKind>(leaf.deviceIndex);
                        rebindActionLabel = ALTEngine::Bootstrap::ActionLabel(static_cast<ALTEngine::Bootstrap::InputAction>(leaf.inputActionIndex), language);
                        // A pad's next press is the binding, not a menu key.
                        if (rebindDevice == ALTEngine::Bootstrap::DeviceKind::Joystick) { ALTEngine::Bootstrap::Gamepad::SetMenuKeys(false); }
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        return;
                    }

                    // "Restore Defaults" declined (Edward, 2026) - "No"
                    // just backs out, matching Escape, rather than
                    // falling through to the normal Enter/Toggled flow
                    // (which would do nothing at all, since there's no
                    // ApplyLeafAction case for "No").
                    if (parentLabel == "Restore Defaults" && leaf.label == "No")
                    {
                        Back(optionsPath);
                        SfxPlayer::Play(SfxId::MenuBack, cdDirectory);
                        return;
                    }

                    // "Restore Defaults" confirmed (Edward, 2026) - Yes
                    // is tagged inputActionIndex=-2. optionsPath here is
                    // [..., device, "Restore Defaults", "Yes"] - the
                    // device's own node is two levels up; its first
                    // child is always the Redefine list built alongside
                    // it (see Controls() in MenuTree.cpp).
                    if (leaf.inputActionIndex == -2)
                    {
                        auto device = static_cast<ALTEngine::Bootstrap::DeviceKind>(leaf.deviceIndex);
                        keyBindings.ResetToDefaults(device);

                        std::vector<int> devicePath(optionsPath.begin(), optionsPath.end() - 2);
                        MenuNode& redefineList = WalkPath((*optionsRootPtr), devicePath).children[0];
                        for (auto& child : redefineList.children)
                        {
                            auto action = static_cast<ALTEngine::Bootstrap::InputAction>(child.inputActionIndex);
                            child.label = keyBindings.FormatBinding(device, action, language);
                        }
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        return;
                    }

                    std::string leafLabel = leaf.label;

                    EnterResult r = Enter((*optionsRootPtr), optionsPath);
                    if (r == EnterResult::EnteredCredits) { screen = Screen::Credits; }
                    else if (r == EnterResult::Toggled)
                    {
                        ApplyLeafAction(parentLabel, leafLabel, renderSettings, resolutionSettings, difficultySettings, cameraSwaySettings, languageSettings, language);

                        // Edward, 2026: "when I press escape it reverts
                        // to selecting the resolution in the config file
                        // rather than the newly selected option" - same
                        // for Camera Sway and Difficulty. initialSelectedChild
                        // was only ever computed once, at boot, from
                        // whatever was in Config then - it never updated
                        // when a setting changed live during the
                        // session, so the one-ahead preview column (and
                        // a later re-entry via Enter()) fell back to the
                        // stale value. optionsPath.back() is exactly the
                        // index just picked, since Enter() doesn't touch
                        // path for a leaf Action.
                        if (parent.isSettingsList) { parent.initialSelectedChild = optionsPath.back(); }

                        // Modern entries depend on each other, so refresh
                        // the whole group rather than just the one changed.
                        if (IsModernMenuLabel(parentLabel))
                        {
                            RefreshModernSelections((*optionsRootPtr));
                        }
                        if (IsTestingMenuLabel(parentLabel))
                        {
                            RefreshTestingSelections((*optionsRootPtr));
                        }

                        // Graphics settings had no live refresh at all. The
                        // tree is built once on entry, so a list re-entered
                        // later still showed its build-time value - which for
                        // Quality meant it always read back as "Original"
                        // however it had actually been set. The value itself
                        // was being stored correctly the whole time; only the
                        // display was stale (Edward, 2026).
                        if (parentLabel == "Quality" || parentLabel == "VSync" || parentLabel == "Display Mode" || parentLabel == "Renderer")
                        {
                            RefreshGraphicsSelections((*optionsRootPtr));
                        }

                        // Level Select changes what the MAIN MENU contains, so
                        // the tree has to be rebuilt rather than just
                        // re-selected.
                        //
                        // DELIBERATELY LAST in this block. `parent` and `leaf`
                        // above are references into the tree and every refresh
                        // goes through optionsRootPtr, so rebuilding earlier
                        // would leave all of them dangling. Nothing below this
                        // point touches the old tree.
                        if (parentLabel == ALTEngine::Bootstrap::ModernSettings::MenuLabel(
                                               ALTEngine::Bootstrap::ModernFeature::LevelSelect)
                            || parentLabel == ALTEngine::Bootstrap::ModernSettings::MenuLabel(
                                                  ALTEngine::Bootstrap::ModernFeature::ExplorerMode)
                            || parentLabel == "Enable All")
                        {
                            levelSelectLabels = buildLevelSelectLabels();
                            root = BuildMainMenuTree(resolutionLabels, settingsSnapshot, keyBindings, audioSettings,
                                                     /*includeCredits=*/!startInOptionsOnly, levelSelectLabels,
                                          explorerModeOn());

                            // BuildMainMenuTree always includes Options, so this
                            // cannot fail - but do not dereference null if it
                            // ever does.
                            if (MenuNode* rebuiltOptions = FindTopLevel(root, "Options"))
                            {
                                optionsRootPtr = rebuiltOptions;
                                RefreshModernSelections((*optionsRootPtr));
                                RefreshGraphicsSelections((*optionsRootPtr));
                            }

                            // The main menu may have gained or lost its first
                            // entry, so a stale index could now point past the
                            // end or at the wrong row.
                            if (mainPath.empty() || mainPath[0] >= static_cast<int>(root.children.size()))
                            {
                                mainPath = { 0 };
                            }
                        }
                    }
                    if (r != EnterResult::NoOp) { SfxPlayer::Play(SfxId::MenuSelect, cdDirectory); }
                }
            };

            auto doEscape = [&]() {
                if (screen == Screen::Credits) { screen = Screen::Options; }
                else if (screen == Screen::Options)
                {
                    if (!Back(optionsPath))
                    {
                        // Started directly in Options from the pause
                        // menu (Edward, 2026) - escaping out of it
                        // entirely means returning control to the
                        // caller, not falling back to a main menu that
                        // was never shown in the first place.
                        if (startInOptionsOnly) { running = false; }
                        else { screen = Screen::MainMenu; }
                    }
                }
                else if (screen == Screen::MainMenu)
                {
                    result.action = "Exit";
                    running = false;
                }
                SfxPlayer::Play(SfxId::MenuBack, cdDirectory);
            };

            // Music/SFX volume and Mouse Sensitivity (Edward, 2026:
            // "Functional volume sliders effecting the music which is
            // all we have to test against currently", "Mouse
            // sensitivity slider in the Controls / Mouse list") -
            // identified by the same inputActionIndex sentinel
            // mechanism Redefine/Restore Defaults already use. Returns
            // false (no-op) if the cursor isn't on one of these three
            // specific entries, so the caller falls back to the normal
            // enter/escape behaviour.
            auto AdjustNumericSettingIfOnEntry = [&](int delta) {
                if (screen != Screen::Options || optionsPath.empty()) { return false; }
                MenuNode& leaf = WalkPath((*optionsRootPtr), optionsPath);
                if (!IsSliderEntry(leaf)) { return false; }

                if (leaf.inputActionIndex == -6) // HUD Size
                {
                    ALTEngine::Bootstrap::Config hudConfig;
                    ALTEngine::Bootstrap::HudSizeSettings hudSize(hudConfig);
                    const int updated = std::clamp(hudSize.Get() + delta, ALTEngine::Bootstrap::HudSizeSettings::MINIMUM,
                                                   ALTEngine::Bootstrap::HudSizeSettings::MAXIMUM);
                    hudSize.Set(updated);
                    leaf.sliderValue = updated;
                    SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                    return true;
                }

                if (leaf.inputActionIndex == -7) // Controls > Joystick > Turn Speed
                {
                    const int updated = std::clamp(keyBindings.PadTurnSpeed() + delta, 1, 10);
                    keyBindings.SetPadTurnSpeed(updated);
                    leaf.sliderValue = updated;
                    SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                    return true;
                }

                if (leaf.inputActionIndex == -5) // Mouse Sensitivity
                {
                    int updated = std::clamp(keyBindings.MouseSensitivity() + delta, 1, 10);
                    keyBindings.SetMouseSensitivity(updated);
                    // No immediate "apply" call needed - GameplayScreen
                    // reads this live from keyBindings every frame,
                    // unlike music volume which needs pushing into
                    // MusicPlayer's own separate, already-playing stream.
                    leaf.sliderValue = updated;
                    SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                    return true;
                }

                bool isMusic = (leaf.inputActionIndex == -3);
                int current = isMusic ? audioSettings.MusicVolume() : audioSettings.SfxVolume();
                int updated = std::clamp(current + delta, 0, 10);
                if (isMusic)
                {
                    audioSettings.SetMusicVolume(updated);
                    MusicPlayer::SetVolume(updated); // applied immediately - this is the one actually playing right now
                }
                else
                {
                    audioSettings.SetSfxVolume(updated);
                    SfxPlayer::SetVolume(updated);
                }

                leaf.sliderValue = updated;
                SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                return true;
            };

            // The "press the button" half of the same feature (Edward,
            // 2026) - checked before the normal doEnter() flow on Enter/
            // Right. Same range check as AdjustNumericSettingIfOnEntry
            // above; returns false if the cursor isn't on one of the
            // three slider entries, so the caller falls back to normal
            // enter behaviour.
            auto TryEnterSliderIfOnEntry = [&]() {
                if (screen != Screen::Options || optionsPath.empty()) { return false; }
                MenuNode& leaf = WalkPath((*optionsRootPtr), optionsPath);
                if (!IsSliderEntry(leaf)) { return false; }
                adjustingSlider = true;
                SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                return true;
            };

            SDL_Event event;
            while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
            {
                // Fading out: only closing the window is heard.
                if (fadingOut)
                {
                    if (event.type == SDL_EVENT_QUIT) { result.windowClosed = true; fadingOut = false; }
                    continue;
                }
                if (event.type == SDL_EVENT_QUIT) { result.windowClosed = true; running = false; continue; }
                if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) { idleSince = SDL_GetTicks(); }

                if (awaitingRebind)
                {
                    using ALTEngine::Bootstrap::DeviceKind;
                    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)
                    {
                        awaitingRebind = false; // cancel, no change - standard "press a key..." convention
                        ALTEngine::Bootstrap::Gamepad::SetMenuKeys(true);
                    }
                    else if (rebindDevice == DeviceKind::Joystick && ALTEngine::Bootstrap::Gamepad::PressOf(event) != ALTEngine::Bootstrap::Gamepad::UNBOUND)
                    {
                        auto action = static_cast<ALTEngine::Bootstrap::InputAction>(rebindActionIndex);
                        keyBindings.SetPadBinding(action, ALTEngine::Bootstrap::Gamepad::PressOf(event));
                        WalkPath((*optionsRootPtr), optionsPath).label = keyBindings.FormatBinding(rebindDevice, action, language);
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        awaitingRebind = false;
                        ALTEngine::Bootstrap::Gamepad::SetMenuKeys(true);
                    }
                    else if (rebindDevice == DeviceKind::Keyboard && event.type == SDL_EVENT_KEY_DOWN)
                    {
                        auto action = static_cast<ALTEngine::Bootstrap::InputAction>(rebindActionIndex);
                        keyBindings.SetKey(action, event.key.scancode);
                        WalkPath((*optionsRootPtr), optionsPath).label = keyBindings.FormatBinding(rebindDevice, action, language);
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        awaitingRebind = false;
                    }
                    else if (rebindDevice == DeviceKind::Mouse && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                    {
                        auto action = static_cast<ALTEngine::Bootstrap::InputAction>(rebindActionIndex);
                        keyBindings.SetMouseButton(action, event.button.button);
                        WalkPath((*optionsRootPtr), optionsPath).label = keyBindings.FormatBinding(rebindDevice, action, language);
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        awaitingRebind = false;
                    }
                    else if (rebindDevice == DeviceKind::Mouse && event.type == SDL_EVENT_MOUSE_WHEEL && event.wheel.y != 0)
                    {
                        auto action = static_cast<ALTEngine::Bootstrap::InputAction>(rebindActionIndex);
                        keyBindings.SetMouseWheel(action, event.wheel.y > 0); // y>0 = scrolled away from the user (up), per SDL3's own docs
                        WalkPath((*optionsRootPtr), optionsPath).label = keyBindings.FormatBinding(rebindDevice, action, language);
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        awaitingRebind = false;
                    }
                    continue; // no other input processed while awaiting a rebind
                }

                // Music/SFX volume and Mouse Sensitivity, once entered
                // (Edward, 2026) - only left/right (adjust) and Escape
                // (exit back to normal navigation, cursor still on the
                // button) are processed; up/down/enter are ignored while
                // adjusting, same as the rebind-capture block above.
                if (adjustingSlider)
                {
                    if (event.type == SDL_EVENT_KEY_DOWN)
                    {
                        if (event.key.key == SDLK_ESCAPE)
                        {
                            adjustingSlider = false;
                            SfxPlayer::Play(SfxId::MenuBack, cdDirectory);
                        }
                        else if (event.key.key == SDLK_RIGHT) { AdjustNumericSettingIfOnEntry(1); }
                        else if (event.key.key == SDLK_LEFT) { AdjustNumericSettingIfOnEntry(-1); }
                    }
                    continue;
                }

                if (event.type == SDL_EVENT_KEY_DOWN)
                {
                    switch (event.key.key)
                    {
                    case SDLK_UP:
                        if (screen == Screen::MainMenu) { MoveSelection(root, mainPath, -1); }
                        else if (screen == Screen::Options) { MoveSelection((*optionsRootPtr), optionsPath, -1); }
                        SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        break;
                    case SDLK_DOWN:
                        if (screen == Screen::MainMenu) { MoveSelection(root, mainPath, 1); }
                        else if (screen == Screen::Options) { MoveSelection((*optionsRootPtr), optionsPath, 1); }
                        SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        break;
                    case SDLK_RETURN:
                    case SDLK_KP_ENTER:
                        if (!TryEnterSliderIfOnEntry()) { doEnter(); }
                        break;
                    case SDLK_ESCAPE:
                        doEscape();
                        break;
                    // Edward, 2026: left/right moving the cursor was only
                    // ever meant for the pause menu's Exit Game Yes/No
                    // (matching the original), not any settings list
                    // here - Difficulty/Camera Sway/Language/Quality/
                    // Resolution all just use enter/escape like every
                    // other list. The Main Menu itself doesn't respond
                    // to left/right at all - only Enter and Escape.
                    //
                    // Music/SFX volume and Mouse Sensitivity (Edward,
                    // 2026: "Separate the buttons from the sliders, so
                    // that you have to press the button to access the
                    // slider... you can still back out using left, only
                    // requiring escape if you have selected the music or
                    // sfx slider button") - Right on the button enters
                    // slider-adjust mode (handled above via
                    // TryEnterSliderIfOnEntry); once entered, left/right
                    // adjust and only Escape exits (handled by the
                    // adjustingSlider block earlier in this loop). Until
                    // then, left/right behave like every other entry.
                    case SDLK_RIGHT:
                        if (!TryEnterSliderIfOnEntry()) { if (screen != Screen::MainMenu) { doEnter(); } }
                        break;
                    case SDLK_LEFT:
                        if (screen != Screen::MainMenu) { doEscape(); }
                        break;
                    default:
                        break;
                    }
                }
            }
            if (running && !fadingOut && !startInOptionsOnly && screen == Screen::MainMenu)
            {
                constexpr double IDLE_SECONDS = ALTEngine::Game::DemoPlayback::MENU_IDLE_FRAMES / ALTEngine::Formats::ScreenFade::STEP_HZ;
                if (static_cast<double>(SDL_GetTicks() - idleSince) / 1000.0 >= IDLE_SECONDS)
                {
                    result.action = "Attract";
                    running = false;
                }
            }
            if (!running && !fadingOut) { continue; }   // to the fade out, or out

            int scale = ComputeMenuScale(renderer);
            int rowHeight = TextHeight(scale) + scale * 6;

            if (screen == Screen::MainMenu)
            {
                DrawMenuBackground(renderer, mainBg, mainBgW, mainBgH);
                int windowW = 0, windowH = 0;
                SDL_GetRenderOutputSize(renderer, &windowW, &windowH);
                {
                    int listTop = windowH * 2 / 3;
                    int maxRows = (windowH - rowHeight * 2 - listTop) / rowHeight;
                    if (maxRows < 3) { maxRows = 3; }
                    DrawMainMenuList(renderer, root.children, mainPath[0], windowW, listTop, rowHeight, scale, language, maxRows);
                }
            }
            else if (screen == Screen::Options)
            {
                DrawMenuBackground(renderer, optionsBg, optionsBgW, optionsBgH);

                int windowW = 0, windowH = 0;
                SDL_GetRenderOutputSize(renderer, &windowW, &windowH);

                // Model viewport fills the screen (roughly) and is drawn
                // BEFORE the text columns, as a background layer - fixed
                // position/size regardless of navigation depth. Previously
                // this was a small box anchored to columnX (which grows
                // as you navigate into nested menus), so the model itself
                // visibly jumped around and resized every time the column
                // count changed - Edward, 2026.
                int modelIndex = EffectiveModelIndex((*optionsRootPtr), optionsPath);
                float rotationAngle = static_cast<float>(SDL_GetTicks()) / 1000.0f; // 1 radian/sec - a slow, steady spin
                DrawModel(renderer, cdDirectory, modelIndex, 0, 0, windowW, windowH, scale, rotationAngle);

                std::string title = ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::OptionsTitle, language);
                DrawBitmapText(renderer, title, (windowW - TextWidth(title, scale)) / 2, scale * 6, scale, COLOR_GREEN);

                int columnTop = scale * 20;
                int columnX = scale * 6;
                const MenuNode* node = &(*optionsRootPtr);
                for (size_t depth = 0; depth <= optionsPath.size(); ++depth)
                {
                    if (node->children.empty()) { break; }

                    bool isPreview = (depth == optionsPath.size());
                    int selectedHere;
                    bool pulseHere;
                    if (!isPreview)
                    {
                        selectedHere = optionsPath[depth];
                        pulseHere = true; // this is where the cursor actually is
                    }
                    else
                    {
                        // One-ahead preview column, before the user has
                        // actually pressed Enter - only show a highlight
                        // if this list has a real "current value" to
                        // indicate (Difficulty, Camera Sway, Language,
                        // Quality, Resolution). Pure navigation lists
                        // (Volume, Controls) show no highlight at all
                        // here (Edward, 2026), and never pulse even when
                        // they do, since the cursor isn't really there
                        // yet.
                        selectedHere = node->isSettingsList ? node->initialSelectedChild : -1;
                        pulseHere = false;
                    }

                    // Row budget: everything between the top of the column and the
                    // description block, which grows upward from
                    // windowH - rowHeight * 4. One row held back for the
                    // position counter the scroll indicators draw.
                    int availableHeight = (windowH - rowHeight * 5) - columnTop;
                    int maxRows = availableHeight / rowHeight;
                    if (maxRows < 3) { maxRows = 3; }

                    int columnWidth = DrawColumn(renderer, node->children, selectedHere, pulseHere, columnX, columnTop, rowHeight, scale, language, maxRows);
                    columnX += columnWidth + scale * 4; // Edward, 2026: needs a visible gap between adjacent columns too, not just between stacked rows within one

                    if (depth >= optionsPath.size()) { break; }
                    node = &node->children[static_cast<size_t>(optionsPath[depth])];
                    if (node->kind != MenuNodeKind::List) { break; } // leaf - nothing further to preview as a column
                }

                DrawBitmapText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::PressEscToGoBack, language),
                                (windowW - TextWidth(ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::PressEscToGoBack, language), scale)) / 2, windowH - rowHeight * 2, scale, COLOR_GREEN);

                // Description for the highlighted entry, two rows above the
                // Esc prompt. Only entries that carry one show anything, so
                // it clears itself as soon as the cursor leaves the Modern
                // list - no explicit reset needed.
                {
                    // Walk the path, remembering the DEEPEST node that carries
                    // a description rather than only looking at the leaf.
                    //
                    // Descending into a feature's Off/On list used to blank the
                    // description, because those leaves carry none - so the
                    // moment you went to actually change a setting, the text
                    // explaining it disappeared. Keeping the nearest ancestor's
                    // description visible means the explanation stays up for as
                    // long as you are anywhere inside that setting
                    // (Edward, 2026).
                    const MenuNode* walk = &(*optionsRootPtr);
                    const MenuNode* described = ((*optionsRootPtr).descriptionStringId >= 0) ? &(*optionsRootPtr) : nullptr;
                    for (size_t depth = 0; depth < optionsPath.size(); ++depth)
                    {
                        int childIndex = optionsPath[depth];
                        if (childIndex < 0 || static_cast<size_t>(childIndex) >= walk->children.size()) { break; }
                        walk = &walk->children[static_cast<size_t>(childIndex)];
                        if (walk->descriptionStringId >= 0) { described = walk; }
                    }

                    if (described)
                    {
                        std::string description = ALTEngine::Bootstrap::Tr(
                            static_cast<ALTEngine::Bootstrap::StringId>(described->descriptionStringId), language);

                        ALTEngine::Bootstrap::DrawDescription(renderer, description, windowW, windowH,
                                                              scale, rowHeight, COLOR_GREEN_DIM);
                    }
                }
                DrawBitmapText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::PressEnterToSelect, language),
                                (windowW - TextWidth(ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::PressEnterToSelect, language), scale)) / 2, windowH - rowHeight, scale, COLOR_GREEN);

                // Redefine controls (Edward, 2026) - a prominent, centred
                // prompt while waiting for the next key/mouse-button
                // press, since all other input is ignored in this state
                // and the player needs a clear signal.
                if (awaitingRebind)
                {
                    bool isMouse = (rebindDevice == ALTEngine::Bootstrap::DeviceKind::Mouse);
                    bool isPad = (rebindDevice == ALTEngine::Bootstrap::DeviceKind::Joystick);
                    std::string promptLine1 = ALTEngine::Bootstrap::Tr(isPad ? ALTEngine::Bootstrap::StringId::PressAPadButtonToBind
                                                                       : isMouse ? ALTEngine::Bootstrap::StringId::PressAMouseButtonOrWheelToBind
                                                                                : ALTEngine::Bootstrap::StringId::PressAKeyToBind, language);
                    std::string promptLine2 = "\"" + rebindActionLabel + "\"";
                    std::string promptLine3 = ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::OrEscToCancel, language);
                    int promptWidth = std::max({ TextWidth(promptLine1, scale), TextWidth(promptLine2, scale), TextWidth(promptLine3, scale) }) + scale * 16;
                    int promptHeight = rowHeight * 3 + scale * 8;
                    SDL_FRect promptBox{ static_cast<float>((windowW - promptWidth) / 2), static_cast<float>((windowH - promptHeight) / 2),
                                         static_cast<float>(promptWidth), static_cast<float>(promptHeight) };
                    DrawRoundedRect(renderer, promptBox, static_cast<float>(scale * 3), COLOR_HIGHLIGHT_BG);

                    int promptTextY = (windowH - promptHeight) / 2 + scale * 4;
                    DrawBitmapText(renderer, promptLine1, (windowW - TextWidth(promptLine1, scale)) / 2, promptTextY, scale, COLOR_WHITE);
                    DrawBitmapText(renderer, promptLine2, (windowW - TextWidth(promptLine2, scale)) / 2, promptTextY + rowHeight, scale, COLOR_GREEN);
                    DrawBitmapText(renderer, promptLine3, (windowW - TextWidth(promptLine3, scale)) / 2, promptTextY + rowHeight * 2, scale, COLOR_GREEN_DIM);
                }
            }
            else // Credits
            {
                DrawMenuBackground(renderer, optionsBg, optionsBgW, optionsBgH);
                // Placeholder - real credits scroll (parsing CD/GFX/CREDITS.TXT
                // and animating it) isn't implemented yet.
                DrawBitmapText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::CreditsTitle, language), scale * 8, scale * 8, scale, COLOR_GREEN);
                DrawBitmapText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::CreditsPlaceholder, language),
                                scale * 8, scale * 8 + rowHeight, scale, COLOR_GREEN_DIM);
                DrawBitmapText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::PressEscToGoBack, language), scale * 8, scale * 8 + rowHeight * 3, scale, COLOR_GREEN);
            }

            ALTEngine::Screens::ScreenFadeDraw::Overlay(renderer, fade);
            SDL_RenderPresent(renderer);
            fadeClock.Advance(fade);
            if (fadingOut && !SF::Busy(fade)) { fadingOut = false; fadeOutDone = true; }
        }

        // Only stop what this screen started. The PlayLooped above is already
        // skipped when opened from the pause menu, but this Stop() was not - so
        // visiting Options mid-game killed the LEVEL music on the way out and
        // nothing restarted it until the next level load (Edward, 2026).
        if (!startInOptionsOnly)
        {
            MusicPlayer::Stop();
        }

        if (mainBg) { SDL_DestroyTexture(mainBg); }
        if (optionsBg) { SDL_DestroyTexture(optionsBg); }

        return result;
    }
}
