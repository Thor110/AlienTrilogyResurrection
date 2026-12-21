#include "MenuTree.h"
#include "../Bootstrap/ModernPresets.h"
#include "../Bootstrap/ModernSettings.h"
#include "../Bootstrap/GameplaySettings.h"
#include "../Bootstrap/TestingSettings.h"

#include <string>
#include <utility>
#include <vector>

namespace ALTEngine::Menu
{
    namespace
    {
        // Thin aliases for MakeAction/MakeList (shared in MenuNode.h -
        // also used by PauseMenuTree.cpp now) - kept short here since
        // this file uses them constantly.
        MenuNode Action(std::string label, int modelIndex = -1) { return MakeAction(std::move(label), modelIndex); }
        MenuNode List(std::string label, std::vector<MenuNode> children, int modelIndex = -1) { return MakeList(std::move(label), std::move(children), modelIndex); }

        // Same, but also tags the node with a StringId for translated
        // display (Edward, 2026 - localization foundations). `label`
        // stays the plain English string either way - it's the stable
        // internal identifier every existing comparison already relies
        // on (ApplyLeafAction, FindChildIndexByLabel, etc), never the
        // translated text.
        MenuNode Action(std::string label, ALTEngine::Bootstrap::StringId id, int modelIndex = -1)
        {
            MenuNode n = MakeAction(std::move(label), modelIndex);
            n.stringId = static_cast<int>(id);
            return n;
        }
        MenuNode List(std::string label, ALTEngine::Bootstrap::StringId id, std::vector<MenuNode> children, int modelIndex = -1)
        {
            MenuNode n = MakeList(std::move(label), std::move(children), modelIndex);
            n.stringId = static_cast<int>(id);
            return n;
        }

        // Index of the child whose label matches `label`, or 0 (the old,
        // always-first-item default) if none match - used to compute
        // initialSelectedChild for settings lists (Edward, 2026).
        int FindChildIndexByLabel(const std::vector<MenuNode>& children, const std::string& label)
        {
            for (size_t i = 0; i < children.size(); i++)
            {
                if (children[i].label == label) { return static_cast<int>(i); }
            }
            return 0;
        }

        // Builds a device's full Redefine list - one Action per
        // AllActions() entry, labelled "{action name}: {current
        // binding}", with inputActionIndex/deviceIndex set so
        // MenuController knows which binding to capture when Enter is
        // pressed on it. One shared helper for every device rather than
        // a separate list-builder per device (Edward, 2026: "All
        // options in that list will eventually contain the same
        // options but only accept input from those specific devices...
        // turn the list into a helper that takes an input type, then
        // we can reuse it for keyboard/mouse and the other hardware
        // peripherals if I ever manage to get a hold of them").
        MenuNode BuildRedefineList(ALTEngine::Bootstrap::DeviceKind device, ALTEngine::Bootstrap::KeyBindings& keyBindings, ALTEngine::Bootstrap::Language language)
        {
            std::vector<MenuNode> children;
            for (auto action : ALTEngine::Bootstrap::AllActions())
            {
                MenuNode n = Action(keyBindings.FormatBinding(device, action, language));
                n.inputActionIndex = static_cast<int>(action);
                n.deviceIndex = static_cast<int>(device);
                children.push_back(std::move(n));
            }
            return List("Redefine", std::move(children));
        }

        // "Restore Defaults" -> "Are You Sure ?" -> No / Yes, below the
        // Redefine entry (Edward, 2026). "Yes" carries inputActionIndex
        // = -2, a sentinel distinct from -1 ("not a binding leaf") and
        // >=0 ("rebind this specific action") meaning "confirmed: reset
        // every action's binding for deviceIndex back to default" -
        // MenuController intercepts it the same way it already
        // intercepts individual rebind leaves. "No" is left as a plain,
        // unhandled Action, same as Exit Game's own "No" elsewhere.
        MenuNode BuildRestoreDefaultsList(ALTEngine::Bootstrap::DeviceKind device)
        {
            MenuNode yes = Action("Yes");
            yes.inputActionIndex = -2;
            yes.deviceIndex = static_cast<int>(device);
            return List("Restore Defaults", { Action("No"), std::move(yes) });
        }

        MenuNode Controls(ALTEngine::Bootstrap::KeyBindings& keyBindings, ALTEngine::Bootstrap::Language language)
        {
            using ALTEngine::Bootstrap::DeviceKind;
            using ALTEngine::Bootstrap::StringId;

            // Mouse Sensitivity (Edward, 2026) - rendered as an actual
            // slider bar (see Volume() for the same redesign and its
            // reasoning). inputActionIndex -5 is a new sentinel in the
            // same family as -3/-4 (volume) and -2 (restore defaults),
            // letting MenuController intercept left/right on this
            // specific entry.
            MenuNode mouseSensitivity = Action("Mouse Sensitivity", StringId::MouseSensitivity);
            mouseSensitivity.inputActionIndex = -5;
            mouseSensitivity.sliderValue = keyBindings.MouseSensitivity();

            // Invert Look, under the slider: Off/On, saved at once
            // (MenuController's ApplyLeafAction).
            MenuNode invertLook = List("Invert Look", StringId::InvertLook, {
                Action("Off", StringId::Off),
                Action("On", StringId::On),
            });
            {
                ALTEngine::Bootstrap::Config lookConfig;
                invertLook.initialSelectedChild = FindChildIndexByLabel(
                    invertLook.children, ALTEngine::Bootstrap::InvertLookSettings(lookConfig).Get() ? "On" : "Off");
            }
            invertLook.isSettingsList = true;

            // The right stick's turning rate: the same slider, sentinel -7.
            MenuNode padTurnSpeed = Action("Turn Speed", StringId::PadTurnSpeed);
            padTurnSpeed.inputActionIndex = -7;
            padTurnSpeed.sliderValue = keyBindings.PadTurnSpeed();

            MenuNode n = List("Controls", StringId::Controls, {
                // modelIndex on the List node itself (not the Redefine
                // child) - EffectiveModelIndex takes the deepest SET
                // index along the current path, so this shows the
                // correct model the moment Keyboard/Mouse is highlighted,
                // not only after pressing Enter into Redefine. Matches
                // the reference images, where highlighting alone changes
                // the background model (Edward, 2026).
                List("Keyboard", StringId::Keyboard, { BuildRedefineList(DeviceKind::Keyboard, keyBindings, language), BuildRestoreDefaultsList(DeviceKind::Keyboard) }, ModelIndex::Keyboard),
                List("Mouse", StringId::Mouse, { BuildRedefineList(DeviceKind::Mouse, keyBindings, language), BuildRestoreDefaultsList(DeviceKind::Mouse), std::move(mouseSensitivity), std::move(invertLook) }, ModelIndex::Mouse),
                // OURS: Joystick is a gamepad (Bootstrap/Gamepad.h). Its
                // buttons are bound as the keyboard's keys are; the sticks
                // are fixed, the left to move and the right to turn.
                List("Joystick", StringId::Joystick, { BuildRedefineList(DeviceKind::Joystick, keyBindings, language), BuildRestoreDefaultsList(DeviceKind::Joystick), std::move(padTurnSpeed) }, ModelIndex::Joystick),
                // Gravis Grip and Gravis Pad both use Multitap (index 3) -
                // Edward: both peripherals visually look like a multitap.
                // Real hardware to test against is going to be genuinely
                // hard to source either way, but the menu entries and
                // model association are ready regardless.
                Action("Gravis Grip", StringId::GravisGrip, ModelIndex::Multitap),
                Action("Gravis Pad", StringId::GravisPad, ModelIndex::Multitap),
                Action("SpaceOrb 360", StringId::SpaceOrb360, ModelIndex::Gamepad), // menu label differs from the OPTOBJ catalog's own generic name for this index
                Action("VFX-1", StringId::Vfx1, ModelIndex::Headphones),     // ditto - VFX-1 was a VR headset, repurposing "Headphones"
            });

            // Everything except Keyboard/Mouse - Edward, 2026: "All
            // options except Keyboard and Mouse in the controls list
            // should be disabled... I have no idea when I can hook up or
            // test that hardware." Indices 0/1 are Keyboard/Mouse, and 2
            // is Joystick, which is a gamepad now and stays on.
            for (size_t i = 3; i < n.children.size(); i++) { n.children[i].enabled = false; }

            return n;
        }

        MenuNode Difficulty(ALTEngine::Bootstrap::Difficulty current)
        {
            using ALTEngine::Bootstrap::StringId;
            MenuNode n = List("Difficulty", StringId::Difficulty, {
                Action("Acid Reign", StringId::AcidReign),
                Action("Raging Terror", StringId::RagingTerror),
                Action("Xenomania", StringId::Xenomania),
            });
            const char* label = current == ALTEngine::Bootstrap::Difficulty::RagingTerror ? "Raging Terror"
                               : current == ALTEngine::Bootstrap::Difficulty::Xenomania ? "Xenomania"
                               : "Acid Reign";
            n.initialSelectedChild = FindChildIndexByLabel(n.children, label);
            n.isSettingsList = true;
            return n;
        }

        MenuNode CameraSway(bool currentlyOn)
        {
            using ALTEngine::Bootstrap::StringId;
            MenuNode n = List("Camera Sway", StringId::CameraSway, {
                Action("Off", StringId::Off, ModelIndex::CameraCrossedOut),
                Action("On", StringId::On, ModelIndex::Camera),
            });
            n.initialSelectedChild = FindChildIndexByLabel(n.children, currentlyOn ? "On" : "Off");
            n.isSettingsList = true;
            return n;
        }

        MenuNode Graphics(const std::vector<std::string>& resolutionLabels, ALTEngine::Bootstrap::RenderFidelity currentQuality,
                          const std::string& currentResolutionLabel, bool currentVSync, ALTEngine::Bootstrap::DisplayMode currentDisplayMode)
        {
            using ALTEngine::Bootstrap::StringId;
            using ALTEngine::Bootstrap::DisplayMode;
            // New - not in the original game. "Quality" ties to
            // RenderSettings; "Resolution" ties to ResolutionSettings.
            // resolutionLabels' own children ("1920x1080" etc) are
            // dynamic content, not fixed UI strings - left untagged
            // (stringId stays -1, showing the label as-is).
            std::vector<MenuNode> resolutionChildren;
            for (const auto& label : resolutionLabels) { resolutionChildren.push_back(Action(label)); }

            MenuNode quality = List("Quality", StringId::Quality, {
                Action("Original", StringId::Original),
                Action("Smoothed", StringId::Smoothed),
            });
            quality.initialSelectedChild = FindChildIndexByLabel(quality.children,
                currentQuality == ALTEngine::Bootstrap::RenderFidelity::Smoothed ? "Smoothed" : "Original");
            quality.isSettingsList = true;

            MenuNode resolution = List("Resolution", StringId::Resolution, std::move(resolutionChildren));
            resolution.initialSelectedChild = FindChildIndexByLabel(resolution.children, currentResolutionLabel);
            resolution.isSettingsList = true;

            // VSync and Display Mode (Edward, 2026) - same "settings
            // list" pattern as Quality/Resolution above.
            MenuNode vsync = List("VSync", StringId::VSync, {
                Action("Off", StringId::Off),
                Action("On", StringId::On),
            });
            vsync.initialSelectedChild = FindChildIndexByLabel(vsync.children, currentVSync ? "On" : "Off");
            vsync.isSettingsList = true;

            MenuNode displayMode = List("Display Mode", StringId::DisplayModeTitle, {
                Action("Windowed", StringId::Windowed),
                Action("Fullscreen", StringId::Fullscreen),
                Action("Borderless", StringId::Borderless),
            });
            const char* displayModeLabel = currentDisplayMode == DisplayMode::Windowed ? "Windowed"
                                          : currentDisplayMode == DisplayMode::Borderless ? "Borderless"
                                          : "Fullscreen";
            displayMode.initialSelectedChild = FindChildIndexByLabel(displayMode.children, displayModeLabel);
            displayMode.isSettingsList = true;

            // HUD Size, a slider like the volumes (sentinel -6, MenuController).
            MenuNode hudSize = Action("HUD Size", StringId::HudSize);
            hudSize.inputActionIndex = -6;
            {
                ALTEngine::Bootstrap::Config hudConfig;
                hudSize.sliderValue = ALTEngine::Bootstrap::HudSizeSettings(hudConfig).Get();
            }

            // Renderer: Auto, then each of SDL's GPU drivers this machine can
            // run (Vulkan, Direct3D 12, Metal) - the names are the APIs' own,
            // not translated. Takes effect at the next start (RenderSettings).
            MenuNode renderer = List("Renderer", StringId::Renderer, { Action("Auto") });
            for (const std::string& driver : ALTEngine::Bootstrap::RenderSettings::AvailableGpuDrivers())
            {
                renderer.children.push_back(Action(ALTEngine::Bootstrap::RenderSettings::DriverLabel(driver)));
            }
            {
                ALTEngine::Bootstrap::Config rendererConfig;
                renderer.initialSelectedChild = FindChildIndexByLabel(renderer.children,
                    ALTEngine::Bootstrap::RenderSettings::DriverLabel(ALTEngine::Bootstrap::RenderSettings(rendererConfig).GpuDriver()));
                if (renderer.initialSelectedChild < 0) { renderer.initialSelectedChild = 0; }
            }
            renderer.isSettingsList = true;
            renderer.descriptionStringId = static_cast<int>(StringId::DescRenderer);

            return List("Graphics", StringId::Graphics, { std::move(quality), std::move(resolution), std::move(vsync), std::move(displayMode), std::move(renderer), std::move(hudSize) });
        }

        MenuNode LanguageMenu(ALTEngine::Bootstrap::Language current)
        {
            using ALTEngine::Bootstrap::StringId;
            MenuNode n = List("Language", StringId::LanguageMenuTitle, {
                Action("English", StringId::LanguageEnglish),          // English
                Action("Français", StringId::LanguageFrench),         // French
                Action("Italiano", StringId::LanguageItalian),         // Italian
                Action("Español", StringId::LanguageSpanish),          // Spanish
                Action("Deutsch", StringId::LanguageGerman),          // German
                Action("Japanese 日本語", StringId::LanguageJapanese),   // Japanese
            });
            const char* label = "English";
            switch (current)
            {
            case ALTEngine::Bootstrap::Language::French:  label = "Français"; break;
            case ALTEngine::Bootstrap::Language::Italian: label = "Italiano"; break;
            case ALTEngine::Bootstrap::Language::Spanish: label = "Español";  break;
            case ALTEngine::Bootstrap::Language::German:  label = "Deutsch";  break;
            case ALTEngine::Bootstrap::Language::Japanese: label = "Japanese 日本語"; break;
            case ALTEngine::Bootstrap::Language::English:
            default: break;
            }
            n.initialSelectedChild = FindChildIndexByLabel(n.children, label);
            n.isSettingsList = true;
            return n;
        }

        MenuNode Volume(ALTEngine::Bootstrap::AudioSettings& audioSettings, ALTEngine::Bootstrap::Language)
        {
            using ALTEngine::Bootstrap::StringId;
            // Black is transparent on the speaker textures (RGB 0/0/0) - and
            // only on these two models and the Multitap; ModelPreviewSource::
            // ForOptobj keys them so.
            //
            // Rendered as an actual slider bar, not a text readout
            // (Edward, 2026: "keep the design of the slider which now
            // only resides in the pause menu... revert to that so that
            // we can match the original aesthetic") - label stays the
            // plain translated name (stringId set normally), the current
            // value lives in sliderValue and MenuController's DrawColumn
            // renders it via the shared DrawSlider. inputActionIndex
            // borrows the same sentinel mechanism Redefine/Restore
            // Defaults already use (-3/-4) so MenuController's input
            // handling knows to intercept left/right on these entries.
            MenuNode music = Action("Music", StringId::Music, ModelIndex::SpeakerMusic);
            music.inputActionIndex = -3;
            music.sliderValue = audioSettings.MusicVolume();
            MenuNode sfx = Action("SFX", StringId::Sfx, ModelIndex::SpeakerSfx);
            sfx.inputActionIndex = -4;
            sfx.sliderValue = audioSettings.SfxVolume();

            return List("Volume", StringId::Volume, { std::move(music), std::move(sfx) });
        }

        MenuNode Credits()
        {
            MenuNode n;
            n.label = "Credits";
            n.stringId = static_cast<int>(ALTEngine::Bootstrap::StringId::Credits);
            n.kind = MenuNodeKind::CreditsScroll;
            return n;
        }

        // Optional departures from original behaviour, all off by
        // default. Reads its current values directly rather than through
        // MenuSettingsSnapshot - worth folding into the snapshot if this
        // list grows.
        MenuNode Modern()
        {
            using ALTEngine::Bootstrap::StringId;
            ALTEngine::Bootstrap::Config config;
            ALTEngine::Bootstrap::ModernSettings modern(config);

            // Off / Custom / On, then one row per preset. Presets come from
            // the single table in ModernPresets.h, so adding one needs no change
            // here - and each row's displayed name and description come from its
            // StringIds, so they translate like everything else.
            std::vector<MenuNode> modeRows = {
                Action("Off", StringId::Off),
                Action("Custom", StringId::Custom),
                Action("On", StringId::On),
            };
            for (const auto& preset : ALTEngine::Bootstrap::PRESETS)
            {
                // The internal label is the preset KEY, which is what the
                // controller matches on and what gets persisted; the visible
                // text is the translated name.
                MenuNode row = Action(std::string(preset.key), preset.nameId);
                row.descriptionStringId = static_cast<int>(preset.descriptionId);
                modeRows.push_back(std::move(row));
            }

            MenuNode enableAll = List("Enable All", StringId::EnableAll, std::move(modeRows));
            auto mode = modern.Mode();
            enableAll.initialSelectedChild = FindChildIndexByLabel(
                enableAll.children,
                mode == ALTEngine::Bootstrap::ModernMode::On ? "On"
                    : mode == ALTEngine::Bootstrap::ModernMode::Custom ? "Custom"
                    : mode == ALTEngine::Bootstrap::ModernMode::Preset ? modern.PresetKey().c_str()
                    : "Off");
            enableAll.isSettingsList = true;

            auto featureNode = [&](const char* label, StringId title, StringId description,
                                   ALTEngine::Bootstrap::ModernFeature feature) {
                MenuNode node = List(label, title, {
                    Action("Off", StringId::Off),
                    Action("On", StringId::On),
                });
                // Read through IsActive so Preset mode displays what the preset
                // actually does, not the stale stored toggle underneath it.
                bool effective = modern.IsActive(feature);
                node.initialSelectedChild = FindChildIndexByLabel(node.children, effective ? "On" : "Off");
                node.isSettingsList = true;
                node.descriptionStringId = static_cast<int>(description);
                return node;
            };

            enableAll.descriptionStringId = static_cast<int>(StringId::DescEnableAll);

            std::vector<MenuNode> entries = {
                std::move(enableAll),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::SkipEndLevelScreen),
                            StringId::SkipEndLevelScreen, StringId::DescSkipEndLevel,
                            ALTEngine::Bootstrap::ModernFeature::SkipEndLevelScreen),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::PlayerJumping),
                            StringId::PlayerJumping, StringId::DescPlayerJumping,
                            ALTEngine::Bootstrap::ModernFeature::PlayerJumping),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::NoHitImmunity),
                            StringId::NoHitImmunity, StringId::DescNoHitImmunity,
                            ALTEngine::Bootstrap::ModernFeature::NoHitImmunity),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::FasterXenomorphs),
                            StringId::FasterXenomorphs, StringId::DescFasterXenomorphs,
                            ALTEngine::Bootstrap::ModernFeature::FasterXenomorphs),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::SaveAnywhere),
                            StringId::SaveAnywhere, StringId::DescSaveAnywhere,
                            ALTEngine::Bootstrap::ModernFeature::SaveAnywhere),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::LevelTimer),
                            StringId::LevelTimer, StringId::DescLevelTimer,
                            ALTEngine::Bootstrap::ModernFeature::LevelTimer),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::AutoMapperZoom),
                            StringId::AutoMapperZoom, StringId::DescAutoMapperZoom,
                            ALTEngine::Bootstrap::ModernFeature::AutoMapperZoom),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::FreeLook),
                            StringId::FreeLook, StringId::DescFreeLook,
                            ALTEngine::Bootstrap::ModernFeature::FreeLook),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::RenderDistance),
                            StringId::RenderDistance, StringId::DescRenderDistance,
                            ALTEngine::Bootstrap::ModernFeature::RenderDistance),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::LevelSelect),
                            StringId::LevelSelect, StringId::DescLevelSelect,
                            ALTEngine::Bootstrap::ModernFeature::LevelSelect),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::ExplorerMode),
                            StringId::ExplorerMode, StringId::DescExplorerMode,
                            ALTEngine::Bootstrap::ModernFeature::ExplorerMode),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::LiveMinimap),
                            StringId::LiveMinimap, StringId::DescLiveMinimap,
                            ALTEngine::Bootstrap::ModernFeature::LiveMinimap),
                featureNode(ALTEngine::Bootstrap::ModernSettings::MenuLabel(ALTEngine::Bootstrap::ModernFeature::EnableCheats),
                            StringId::EnableCheats, StringId::DescEnableCheats,
                            ALTEngine::Bootstrap::ModernFeature::EnableCheats),
            };

            // Testing aids, last. Kept apart from the features above: Enable
            // All and the presets never reach them (TestingSettings.h).
            {
                using ALTEngine::Bootstrap::TestingOption;
                using ALTEngine::Bootstrap::TestingSettings;
                TestingSettings testing(config);
                auto testingNode = [&](TestingOption option, StringId title, StringId description) {
                    MenuNode node = List(TestingSettings::MenuLabel(option), title, {
                        Action("Off", StringId::Off),
                        Action("On", StringId::On),
                    });
                    node.initialSelectedChild = FindChildIndexByLabel(node.children, testing.IsOn(option) ? "On" : "Off");
                    node.isSettingsList = true;
                    node.descriptionStringId = static_cast<int>(description);
                    return node;
                };
                // First, the row that sets them all; it reads On only when
                // every one of them is.
                MenuNode all = List(TestingSettings::ALL_LABEL, StringId::AllTestingOptions, {
                    Action("Off", StringId::Off),
                    Action("On", StringId::On),
                });
                all.initialSelectedChild = FindChildIndexByLabel(all.children, testing.AllOn() ? "On" : "Off");
                all.isSettingsList = true;
                all.descriptionStringId = static_cast<int>(StringId::DescAllTestingOptions);
                MenuNode testingList = List("Testing", StringId::Testing, {
                    std::move(all),
                    testingNode(TestingOption::DisableEnemySpawn, StringId::DisableEnemySpawn, StringId::DescDisableEnemySpawn),
                    testingNode(TestingOption::FaceIndexDisplay, StringId::FaceIndexDisplay, StringId::DescFaceIndexDisplay),
                    testingNode(TestingOption::GhostMode, StringId::GhostMode, StringId::DescGhostMode),
                    testingNode(TestingOption::DisableResupplyTimer, StringId::DisableResupplyTimer, StringId::DescDisableResupplyTimer),
                    testingNode(TestingOption::LevelCleanup, StringId::LevelCleanup, StringId::DescLevelCleanup),
                    testingNode(TestingOption::PaddingTrim, StringId::PaddingTrim, StringId::DescPaddingTrim),
                });
                testingList.descriptionStringId = static_cast<int>(StringId::DescTesting);
                entries.push_back(std::move(testingList));
            }

            return List("Modern", StringId::Modern, std::move(entries));
        }

        MenuNode Options(const std::vector<std::string>& resolutionLabels, const MenuSettingsSnapshot& settings,
                         ALTEngine::Bootstrap::KeyBindings& keyBindings, ALTEngine::Bootstrap::AudioSettings& audioSettings,
                         bool includeCredits)
        {
            using ALTEngine::Bootstrap::StringId;
            // modelIndex Computer here is inherited by every child that
            // doesn't set its own - matches the reference images, where
            // the monitor+tower model is the default across almost all of
            // Options and only changes for Controls > Keyboard > Redefine.
            std::vector<MenuNode> children = {
                Volume(audioSettings, settings.language),
                Controls(keyBindings, settings.language),
                Difficulty(settings.difficulty),
                CameraSway(settings.cameraSwayOn),
                Graphics(resolutionLabels, settings.quality, settings.resolutionLabel, settings.vsync, settings.displayMode),
                Modern(),
                LanguageMenu(settings.language),
            };
            // Excluded when opened from the pause menu - Credits doesn't
            // make sense mid-game (Edward, 2026: "when coming from the
            // pause menu, the Credits button does not spawn").
            if (includeCredits) { children.push_back(Credits()); }

            return List("Options", StringId::Options, std::move(children), ModelIndex::Computer);
        }
    }

    MenuNode BuildMainMenuTree(const std::vector<std::string>& resolutionLabels, const MenuSettingsSnapshot& settings,
                               ALTEngine::Bootstrap::KeyBindings& keyBindings, ALTEngine::Bootstrap::AudioSettings& audioSettings,
                               bool includeCredits,
                               const std::vector<std::string>& levelSelectLabels,
                               bool explorerMode)
    {
        using ALTEngine::Bootstrap::StringId;

        // Level Select, above Start Game, when the Modern feature is on - the
        // caller passes rows only in that case. Rows carry NO StringId: a level
        // code is not translatable, and stringId = -1 is what makes
        // DisplayLabel show the label verbatim. StringId::Count is one PAST the
        // end of the table and crashes on open.
        std::vector<MenuNode> top;
        if (!levelSelectLabels.empty())
        {
            std::vector<MenuNode> rows;
            for (const std::string& label : levelSelectLabels)
            {
                rows.push_back(Action(label));
            }
            // Internal label is deliberately NOT "Level Select": the Modern
            // feature toggle already uses that, and two nodes sharing a label
            // made the row handler fire when the TOGGLE was set to On - it saw
            // parent "Level Select" with leaf "On" and passed "On" along as a
            // level code (Edward, 2026). `label` is the internal identifier;
            // the StringId is what gets displayed, so this is invisible.
            top.push_back(List(LEVEL_SELECT_LIST_LABEL, StringId::LevelSelect, std::move(rows)));
        }
        top.push_back(Action("Start Game", StringId::StartGame));
        top.push_back(Action("Multiplayer", StringId::Multiplayer));
        // OURS: Modern > Explorer Mode. The internal label is not the
        // toggle's own "Explorer Mode", for the reason given above.
        if (explorerMode) { top.push_back(Action(EXPLORER_ACTION_LABEL, StringId::ExplorerMode)); }
        top.push_back(Action("Load Game", StringId::LoadGame));
        top.push_back(Options(resolutionLabels, settings, keyBindings, audioSettings, includeCredits));
        return List("Main Menu", top);
    }
}
