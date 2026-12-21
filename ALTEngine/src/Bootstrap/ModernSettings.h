#pragma once

#include "Config.h"
#include "SessionRules.h"

namespace ALTEngine::Bootstrap
{
    // Optional departures from the original game's behaviour. Every one
    // of these is off by default, so a fresh install behaves like the
    // 1996 release; the master toggle turns the whole set on or off
    // without disturbing the individual choices underneath it, so it can
    // be flipped back and forth without losing your preferences.
    //
    // Add new entries here and to MenuTree's Modern() list together.
    // Off  - everything original, whatever the individual toggles say
    // On   - every feature enabled, whatever the individual toggles say
    // Custom - each feature follows its own toggle
    enum class ModernMode
    {
        Off,
        Custom,
        On,

        // A named bundle of feature states - see ModernPresets.h. Which one is
        // stored separately, under "ModernPreset", so the mode and the choice
        // do not have to share one config value.
        Preset,
    };

    enum class ModernFeature
    {
        SkipEndLevelScreen, // go straight on rather than showing the end-of-level prompt
        PlayerJumping,      // enable a jump action, and the extra control binding it needs
        NoHitImmunity,      // every hit lands: no immunity while a creature flinches or just after

        // Mouse pitch control. The original had NO free look: the camera's
        // pitch was driven entirely by the floor, panning up or down as the
        // player walked stairs and ramps. Turning this off restores that, and
        // is the reason the -GAP override geometry exists at all - with the
        // original camera you can never see the holes above door frames,
        // because you can never look up.
        FreeLook,

        // Unlimited draw distance. The original faded everything beyond a
        // fixed range to black - not a cosmetic haze but the actual limit of
        // what it drew, which is why its corridors read as pitch dark a couple
        // of rooms away. Off restores that fade; On shows the whole level.
        RenderDistance,

        // Adds a Level Select entry to the main menu, letting any level be
        // started directly. The original had no such thing - levels only
        // progressed - so it is a modern convenience like the rest of these.
        LevelSelect,

        // Draws the pause menu's map in the corner of the screen during play.
        // The original only ever showed a map when paused, so having it live is
        // a departure and belongs here.
        LiveMinimap,

        // Adds a Cheats list to the pause menu. Off by default, and the cheats
        // themselves are inert until it is on - so a normal game cannot reach
        // them by accident.
        EnableCheats,

        // The aliens run on every logic tick instead of every other one. The
        // original ran its creatures - and the particles - on alternate passes
        // of its task list, half the player's rate, so its aliens walk rather
        // than run; this lets them move like the real thing. People and the
        // synthetic (the colonist, the soldiers, the synth) and the vents keep
        // the original's pace, which suits them.
        FasterXenomorphs,

        // Value 9 was Speed Compensation (the original's default pacing, the
        // player, doors and lifts at twice the creatures' rate): removed in
        // zip 183, far too fast to play. The port always runs as the
        // original's -so does; an attract demo alone plays at the pacing it
        // was recorded at (GameplayScreen). The values after it keep theirs,
        // as a network game sends them as bits.

        // Save Game in the pause menu saves the level as it stands - the
        // player, creatures, doors, lifts, crates and pickups - instead of a
        // checkpoint at its start. The original only saves between levels.
        SaveAnywhere = 10,

        // How long each level took, from the first tick on it to its End Level
        // trigger, on the mission assessment, with the run's running total
        // under it - for speedrunners. Game time: the logic ticks the player
        // ran, so pauses and loading are left out. OURS.
        LevelTimer,

        // The pause menu's map can be made larger and moved about, as the
        // Saturn's and PlayStation's can: Enter on the Auto Mapper, then the
        // arrows move it and + and - (or the wheel) change its size. The DOS
        // original shows the whole level at one size. OURS. (13: 12 was Pause
        // Weapon Select, removed - see below.)
        AutoMapperZoom = 13,

        // Adds Explorer Mode to the main menu: levels put together from
        // pieces of the original's levels by a seed (Game/LevelGen.h), with a
        // screen to set the seed and every choice. The original has no such
        // mode. OURS.
        ExplorerMode = 14,

        // New features go at the END of this list: a network game sends the
        // host's choices as a bit per value (SessionRules). (Pause Weapon
        // Select was the last, value 12: removed in zip 171, the original's
        // own behaviour and so always on - PauseMenuScreen.cpp.)
    };

    // What an option does in a network game (deathmatch or co-operative):
    //   Shared - the host's choice, for every player (it changes how the game
    //            plays, so all must agree)
    //   Off    - off for everyone (no saving a network game)
    //   Local  - each player's own (it only changes their own screens)
    enum class NetworkRule { Shared, Off, Local };

    class ModernSettings
    {
    public:
        explicit ModernSettings(Config& cfg) : config(cfg) {}

        ModernMode Mode() const
        {
            auto value = config.Get("ModernMode");
            if (!value.has_value()) { return ModernMode::Off; }
            if (*value == "On") { return ModernMode::On; }
            if (*value == "Custom") { return ModernMode::Custom; }
            if (*value == "Preset") { return ModernMode::Preset; }
            return ModernMode::Off;
        }

        void SetMode(ModernMode mode)
        {
            const char* value = mode == ModernMode::On ? "On"
                              : mode == ModernMode::Custom ? "Custom"
                              : mode == ModernMode::Preset ? "Preset" : "Off";
            config.Set("ModernMode", value);
        }

        // Every feature, for iteration. Must list all of them.
        static constexpr ModernFeature AllFeatures[] = {
            ModernFeature::SkipEndLevelScreen,
            ModernFeature::PlayerJumping,
            ModernFeature::NoHitImmunity,
            ModernFeature::FreeLook,
            ModernFeature::RenderDistance,
            ModernFeature::LevelSelect,
            ModernFeature::LiveMinimap,
            ModernFeature::EnableCheats,
            ModernFeature::FasterXenomorphs,
            ModernFeature::SaveAnywhere,
            ModernFeature::LevelTimer,
            ModernFeature::AutoMapperZoom,
            ModernFeature::ExplorerMode,
        };

        static constexpr NetworkRule NetworkRuleFor(ModernFeature feature)
        {
            switch (feature)
            {
            case ModernFeature::SaveAnywhere:
                return NetworkRule::Off;
            case ModernFeature::SkipEndLevelScreen:
            case ModernFeature::LevelSelect:
            case ModernFeature::LevelTimer:
            case ModernFeature::AutoMapperZoom:
            case ModernFeature::ExplorerMode:
                return NetworkRule::Local;
            case ModernFeature::EnableCheats:
            case ModernFeature::PlayerJumping:
            case ModernFeature::NoHitImmunity:
            case ModernFeature::FreeLook:
            case ModernFeature::RenderDistance:
            case ModernFeature::LiveMinimap:
            case ModernFeature::FasterXenomorphs:
                return NetworkRule::Shared;
            }
            return NetworkRule::Shared;
        }

        static constexpr uint32_t BitFor(ModernFeature feature) { return 1u << static_cast<unsigned>(feature); }

        // The rules a host sends: its own choice for every Shared feature
        // (SessionRules). Read from this machine's settings, whatever is in
        // force.
        uint32_t SharedFeatureBits() const
        {
            uint32_t bits = 0;
            for (ModernFeature feature : AllFeatures)
            {
                if (NetworkRuleFor(feature) == NetworkRule::Shared && IsActiveHere(feature)) { bits |= BitFor(feature); }
            }
            return bits;
        }

        // The individual toggle's own stored value, ignoring the mode.
        // Menus want this so a feature still shows the state it will
        // return to under Custom.
        bool FeatureSetting(ModernFeature feature) const { return Read(KeyFor(feature), false); }

        // Sets one feature and switches to Custom, which is the only mode in
        // which an individual toggle means anything.
        //
        // Crucially it first writes every OTHER feature's currently EFFECTIVE
        // value into storage. Without that step, changing one thing silently
        // reset everything else: under On or Off the individual stored values
        // are ignored, and they default to false, so the moment the mode
        // flipped to Custom every feature the user had not explicitly touched
        // read back as off. From the outside that looked like the individual
        // toggles not working at all and only the global On/Off having any
        // effect (Edward, 2026).
        void SetFeature(ModernFeature feature, bool enabled)
        {
            if (Mode() != ModernMode::Custom)
            {
                // Materialise each other feature's currently EFFECTIVE state,
                // read through IsActiveHere rather than derived from the mode
                // (and never a network game's rules, which are not this
                // player's settings).
                //
                // This used to be `bool effective = (Mode() == On)`, which was
                // right for On and Off but wrong for a Preset: leaving a preset
                // by turning one feature off wrote false over every other
                // feature, so the whole preset collapsed instead of becoming an
                // editable copy of itself.
                bool effective[sizeof(AllFeatures) / sizeof(AllFeatures[0])]{};
                size_t index = 0;
                for (ModernFeature other : AllFeatures) { effective[index++] = IsActiveHere(other); }

                index = 0;
                for (ModernFeature other : AllFeatures)
                {
                    bool value = effective[index++];
                    if (other == feature) { continue; }
                    Write(KeyFor(other), value);
                }
            }
            Write(KeyFor(feature), enabled);
            if (Mode() != ModernMode::Custom) { SetMode(ModernMode::Custom); }
        }

        // What the game should actually do.
        // Which preset is selected. Empty when none has ever been chosen.
        std::string PresetKey() const
        {
            auto value = config.Get("ModernPreset");
            return value.has_value() ? *value : std::string();
        }

        // Selects a preset AND switches to Preset mode, since choosing one
        // without switching would store a choice that does nothing.
        void SetPreset(const std::string& key)
        {
            config.Set("ModernPreset", key);
            SetMode(ModernMode::Preset);
        }

        // Defined out of line in ModernPresets.h's translation-unit-free way -
        // see the note there. Declared here so IsActive can use it.
        bool PresetEnables(ModernFeature feature) const;

        // In a network game, the host's rules (SessionRules) decide the
        // Shared features and turn the Off ones off; otherwise, or for a
        // Local feature, this machine's own settings.
        bool IsActive(ModernFeature feature) const
        {
            const ActiveSessionRules& session = ActiveSessionRules::Get();
            if (session.active)
            {
                switch (NetworkRuleFor(feature))
                {
                case NetworkRule::Off:    return false;
                case NetworkRule::Shared: return (session.rules.modernFeatures & BitFor(feature)) != 0;
                case NetworkRule::Local:  break;
                }
            }
            return IsActiveHere(feature);
        }

        // This machine's own settings, whatever a network game says.
        bool IsActiveHere(ModernFeature feature) const
        {
            switch (Mode())
            {
            case ModernMode::On:     return true;
            case ModernMode::Custom: return FeatureSetting(feature);
            case ModernMode::Preset: return PresetEnables(feature);
            case ModernMode::Off:
            default:                 return false;
            }
        }

        // The menu label for a feature. Lives next to the feature itself so
        // MenuTree and MenuController cannot disagree about it - the menu node
        // is built from this and every label comparison resolves through it.
        static const char* MenuLabel(ModernFeature feature)
        {
            switch (feature)
            {
            case ModernFeature::SkipEndLevelScreen: return "Skip End Level Screen";
            case ModernFeature::PlayerJumping: return "Player Jumping";
            case ModernFeature::NoHitImmunity: return "No Hit Immunity";
            case ModernFeature::FreeLook: return "Free Look";
            case ModernFeature::RenderDistance: return "Render Distance";
            case ModernFeature::LevelSelect: return "Level Select";
            case ModernFeature::LiveMinimap: return "Live Minimap";
            case ModernFeature::EnableCheats: return "Enable Cheats";
            case ModernFeature::FasterXenomorphs: return "Faster Xenomorphs";
            case ModernFeature::SaveAnywhere: return "Save Anywhere";
            case ModernFeature::LevelTimer: return "Level Timer";
            case ModernFeature::AutoMapperZoom: return "Auto Mapper Zoom";
            case ModernFeature::ExplorerMode: return "Explorer Mode";
            }
            return "";
        }

        static const char* KeyFor(ModernFeature feature)
        {
            switch (feature)
            {
            case ModernFeature::SkipEndLevelScreen: return "ModernSkipEndLevelScreen";
            case ModernFeature::PlayerJumping: return "ModernPlayerJumping";
            case ModernFeature::NoHitImmunity: return "ModernNoHitImmunity";
            case ModernFeature::FreeLook: return "ModernFreeLook";
            case ModernFeature::RenderDistance: return "ModernRenderDistance";
            case ModernFeature::LevelSelect: return "ModernLevelSelect";
            case ModernFeature::LiveMinimap: return "ModernLiveMinimap";
            case ModernFeature::EnableCheats: return "ModernEnableCheats";
            case ModernFeature::FasterXenomorphs: return "ModernFasterXenomorphs";
            case ModernFeature::SaveAnywhere: return "ModernSaveAnywhere";
            case ModernFeature::LevelTimer: return "ModernLevelTimer";
            case ModernFeature::AutoMapperZoom: return "ModernAutoMapperZoom";
            case ModernFeature::ExplorerMode: return "ModernExplorerMode";
            }
            return "ModernUnknown";
        }

    private:
        bool Read(const char* key, bool fallback) const
        {
            auto value = config.Get(key);
            if (!value.has_value()) { return fallback; }
            return *value == "On";
        }

        void Write(const char* key, bool enabled) { config.Set(key, enabled ? "On" : "Off"); }

        Config& config;
    };
}

// PresetEnables is an inline function defined in ModernPresets.h. Every file
// that calls IsActive needs that definition, so it comes in with this header:
// MSVC let a file without it link, GCC and Clang do not.
#include "ModernPresets.h"
