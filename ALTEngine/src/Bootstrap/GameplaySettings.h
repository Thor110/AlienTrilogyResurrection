#pragma once

#include "Config.h"
#include "Localization.h"
#include "SessionRules.h"

#include <algorithm>
#include <string>

namespace ALTEngine::Bootstrap
{
    // Language wasn't persisted at all before this - main.cpp always
    // defaulted to Language::English on every boot regardless of what
    // was previously chosen in Options (Edward, 2026).
    class LanguageSettings
    {
    public:
        explicit LanguageSettings(Config& cfg) : config(cfg) {}

        Language Get() const
        {
            auto value = config.Get("Language");
            if (value == "French") { return Language::French; }
            if (value == "Italian") { return Language::Italian; }
            if (value == "Spanish") { return Language::Spanish; }
            return Language::English;
        }

        void Set(Language language)
        {
            const char* value = "English";
            switch (language)
            {
            case Language::French:  value = "French";  break;
            case Language::Italian: value = "Italian"; break;
            case Language::Spanish: value = "Spanish"; break;
            case Language::English:
            default: break;
            }
            config.Set("Language", value);
        }

    private:
        Config& config;
    };

    // "Acid Reign", "Raging Terror", "Xenomania" - the original game's
    // own difficulty names (Edward, 2026). Default is a guess (the
    // first/mildest-sounding one) rather than a confirmed "normal"
    // difficulty - correct this if the original defaults to a different
    // one.
    enum class Difficulty
    {
        AcidReign,
        RagingTerror,
        Xenomania,
    };

    class DifficultySettings
    {
    public:
        explicit DifficultySettings(Config& cfg) : config(cfg) {}

        Difficulty Get() const
        {
            auto value = config.Get("Difficulty");
            if (value == "AcidReign") { return Difficulty::AcidReign; }
            if (value == "Xenomania") { return Difficulty::Xenomania; }
            // Never chosen: the original's own default, 1 (FUN_000519a4 calls
            // FUN_00013084(1) when there is no trilogy.cfg), the middle one.
            // It was Acid Reign, on which creatures have 16 less health and
            // their bodies leave no acid (testers: a warrior fell to three
            // shotgun rounds, not four; no acid from bodies).
            return Difficulty::RagingTerror;
        }

        void Set(Difficulty difficulty)
        {
            const char* value = "AcidReign";
            if (difficulty == Difficulty::RagingTerror) { value = "RagingTerror"; }
            else if (difficulty == Difficulty::Xenomania) { value = "Xenomania"; }
            config.Set("Difficulty", value);
        }

    private:
        Config& config;
    };

    // Camera sway (head-bob style movement) - Off/On, matching the
    // Options menu's own two-item list. Default On is also a guess, not
    // confirmed against the original game's own default.
    class CameraSwaySettings
    {
    public:
        explicit CameraSwaySettings(Config& cfg) : config(cfg) {}

        bool Get() const
        {
            auto value = config.Get("CameraSway");
            return !value.has_value() || *value != "Off"; // default On
        }

        void Set(bool on)
        {
            config.Set("CameraSway", on ? "On" : "Off");
        }

    private:
        Config& config;
    };

    // HUD Size (ours): the in-game HUD drawn smaller or larger, each group
    // staying in its own corner (Renderer::HudScaleRect). A 1-10 slider,
    // 0.5 + 0.05 a step: 10, the default and the largest, is the original's
    // size (which already takes up a lot of the screen - Edward), 1 is 55%.
    // The weapon and the face hugger are part of the view and keep their size.
    // Stored as "HudSizeStep" (not zip 150's "HudSize", whose 5 meant full
    // size), so everyone starts at full size.
    class HudSizeSettings
    {
    public:
        static constexpr int DEFAULT = 10;
        static constexpr int MINIMUM = 1;
        static constexpr int MAXIMUM = 10;

        explicit HudSizeSettings(Config& cfg) : config(cfg) {}

        int Get() const
        {
            auto value = config.Get("HudSizeStep");
            if (!value) { return DEFAULT; }
            try { return std::clamp(std::stoi(*value), MINIMUM, MAXIMUM); }
            catch (...) { return DEFAULT; }
        }

        void Set(int step) { config.Set("HudSizeStep", std::to_string(std::clamp(step, MINIMUM, MAXIMUM))); }

        static constexpr float ScaleFor(int step) { return 0.5f + 0.05f * static_cast<float>(step); }
        float Scale() const { return ScaleFor(Get()); }

    private:
        Config& config;
    };

    // Invert Look: moving the mouse forward looks down, as in a flight
    // stick. Only matters with Free Look (Modern), the only time the mouse
    // tips the view. Off by default.
    class InvertLookSettings
    {
    public:
        explicit InvertLookSettings(Config& cfg) : config(cfg) {}

        bool Get() const
        {
            auto value = config.Get("InvertLook");
            return value.has_value() && *value == "On";
        }

        void Set(bool on) { config.Set("InvertLook", on ? "On" : "Off"); }

    private:
        Config& config;
    };

    // How long one of the original's drawn frames lasts, in its timer
    // interrupts (69.74 Hz), for the weapon. The original fires and steps the
    // weapon's animation once per drawn frame (FUN_0003d5b0 and FUN_0003e93c
    // run only on the last pass, 0x6164 == 1). Its speed compensation
    // (FUN_00012590) adds passes for the player and the creatures on a slow
    // frame, but not for the weapon, so the original's rate of fire followed
    // the frame rate of the machine. The port runs the weapon on a fixed
    // clock of this many interrupts instead, so it is the same at any frame
    // rate. 2 is the original's design point (35 fps), and the default: with
    // the port's default timing (one pass every two interrupts, the original
    // run with -so) the original's weapon runs every pass, and 2 is exactly
    // that. (The default was 3, about 23 fps: firing and the weapon's
    // animation ran at two thirds of the world's speed.) Stored as
    // "WeaponFrameInterrupts", 1 to 8.
    class WeaponPacingSettings
    {
    public:
        static constexpr int DEFAULT = 2;
        static constexpr int MINIMUM = 1;
        static constexpr int MAXIMUM = 8;

        explicit WeaponPacingSettings(Config& cfg) : config(cfg) {}

        // In a network game, the host's (SessionRules).
        int Get() const
        {
            const ActiveSessionRules& session = ActiveSessionRules::Get();
            if (session.active) { return std::clamp(static_cast<int>(session.rules.weaponPacing), MINIMUM, MAXIMUM); }
            return GetHere();
        }

        // This machine's own setting.
        int GetHere() const
        {
            auto value = config.Get("WeaponFrameInterrupts");
            if (!value) { return DEFAULT; }
            try { return std::clamp(std::stoi(*value), MINIMUM, MAXIMUM); }
            catch (...) { return DEFAULT; }
        }

        void Set(int interrupts)
        {
            config.Set("WeaponFrameInterrupts", std::to_string(std::clamp(interrupts, MINIMUM, MAXIMUM)));
        }

    private:
        Config& config;
    };
}
