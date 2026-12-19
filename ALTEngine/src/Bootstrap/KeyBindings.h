#pragma once

#include "Config.h"
#include "Gamepad.h"
#include "InputActions.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace ALTEngine::Bootstrap
{
    // Persists per-(device, action) bindings via Config, matching
    // RenderSettings/DifficultySettings' own established pattern. Keyed
    // by BOTH device and action ("Key_0_4" = Keyboard's Fire1,
    // "Key_1_4" = Mouse's Fire1) - Edward, 2026: Mouse now shares the
    // exact same action list as Keyboard, so a single action-only key
    // would have made both devices silently overwrite each other's
    // binding for the same action. Falls back to DefaultScancode/
    // DefaultMouseBinding (InputActions.h) for anything never
    // explicitly rebound.
    class KeyBindings
    {
    public:
        explicit KeyBindings(Config& cfg) : config(cfg) {}

        // KEYBOARD - used directly by gameplay code that reads a
        // specific action's keyboard binding (GameplayScreen's
        // movement/pause).
        SDL_Scancode GetKey(InputAction action) const
        {
            return static_cast<SDL_Scancode>(GetRaw(DeviceKind::Keyboard, action, static_cast<int>(DefaultScancode(action))));
        }

        void SetKey(InputAction action, SDL_Scancode scancode)
        {
            SetRaw(DeviceKind::Keyboard, action, static_cast<int>(scancode));
        }

        // MOUSE - a single Uint8 slot shared between real buttons and
        // the two reserved wheel pseudo-values (see InputActions.h).
        Uint8 GetMouseBinding(InputAction action) const
        {
            return static_cast<Uint8>(GetRaw(DeviceKind::Mouse, action, static_cast<int>(DefaultMouseBinding(action))));
        }

        void SetMouseButton(InputAction action, Uint8 button)
        {
            SetRaw(DeviceKind::Mouse, action, static_cast<int>(button));
        }

        void SetMouseWheel(InputAction action, bool up)
        {
            SetRaw(DeviceKind::Mouse, action, static_cast<int>(up ? MOUSE_WHEEL_UP : MOUSE_WHEEL_DOWN));
        }

        // GAMEPAD (Controls > Joystick) - a Gamepad.h binding value: a
        // button, a trigger, or 0 for none.
        int GetPadBinding(InputAction action) const
        {
            return GetRaw(DeviceKind::Joystick, action, DefaultPadBinding(action));
        }

        void SetPadBinding(InputAction action, int value)
        {
            SetRaw(DeviceKind::Joystick, action, value);
        }

        // The right stick's turning rate, 1-10, 5 in the middle - the
        // mouse's sensitivity slider for the pad.
        int PadTurnSpeed() const
        {
            auto value = config.Get("PadTurnSpeed");
            if (!value.has_value()) { return 5; }
            return std::clamp(std::atoi(value->c_str()), 1, 10);
        }

        void SetPadTurnSpeed(int speed1to10)
        {
            config.Set("PadTurnSpeed", std::to_string(std::clamp(speed1to10, 1, 10)));
        }

        // Resets every action's binding for `device` back to its
        // default (Edward, 2026 - "Restore Defaults -> Are You Sure ? ->
        // No / Yes" below the Redefine entry).
        void ResetToDefaults(DeviceKind device)
        {
            for (auto action : AllActions())
            {
                SetRaw(device, action, DefaultRaw(device, action));
            }
        }

        // Generic raw accessor - used by the menu's Redefine capture,
        // which needs to store whatever raw value a device reports
        // without device-specific typed wrappers for every future
        // peripheral (Edward, 2026: "turn the list into a helper that
        // takes an input type").
        int GetRaw(DeviceKind device, InputAction action) const
        {
            return GetRaw(device, action, DefaultRaw(device, action));
        }

        void SetRaw(DeviceKind device, InputAction action, int value)
        {
            config.Set(ConfigKey(device, action), std::to_string(value));
        }

        // The exact string every Redefine label shows - "{action name}:
        // {current binding}". Was duplicated identically across
        // MenuTree.cpp (building the list) and MenuController.cpp
        // (updating a label after a rebind or a Restore Defaults reset)
        // before being centralized here. The action name translates via
        // ActionLabel's Language-aware overload; the binding itself
        // (after the ":") stays untranslated either way, since it's
        // SDL's own hardware key/button name.
        std::string FormatBinding(DeviceKind device, InputAction action, Language language) const
        {
            return ActionLabel(action, language) + ": " + DisplayBinding(device, action);
        }

        // Human-readable current binding, for the Redefine list's own
        // label (e.g. "W", "LEFT CTRL", "MOUSE LEFT", "MOUSE WHEEL UP").
        std::string DisplayBinding(DeviceKind device, InputAction action) const
        {
            if (device == DeviceKind::Mouse)
            {
                Uint8 raw = GetMouseBinding(action);
                if (raw == MOUSE_UNBOUND) { return "(unbound)"; }
                if (raw == MOUSE_WHEEL_UP) { return "MOUSE WHEEL UP"; }
                if (raw == MOUSE_WHEEL_DOWN) { return "MOUSE WHEEL DOWN"; }
                if (raw == SDL_BUTTON_LEFT) { return "MOUSE LEFT"; }
                if (raw == SDL_BUTTON_RIGHT) { return "MOUSE RIGHT"; }
                if (raw == SDL_BUTTON_MIDDLE) { return "MOUSE MIDDLE"; }
                return "MOUSE " + std::to_string(raw);
            }
            if (device == DeviceKind::Keyboard)
            {
                const char* name = SDL_GetScancodeName(GetKey(action));
                return (name && *name) ? name : "(unbound)";
            }
            // Joystick is a gamepad (Gamepad.h): a button or a trigger.
            if (device == DeviceKind::Joystick) { return Gamepad::Name(GetPadBinding(action)); }
            // Other devices (Gravis Grip/Gravis Pad/SpaceOrb
            // 360/VFX-1) - no real hardware to test binding storage
            // against yet, so there's nothing meaningful to show
            // beyond this placeholder (Edward, 2026: these stay
            // disabled in Controls until that changes).
            return "(unavailable)";
        }

        // Mouse look sensitivity, 1-10 (never 0 - Edward, 2026: "Set a
        // limit so that mouse sensitivity can not be set to zero.
        // 1-10") - default 5 maps to GameplayScreen's existing
        // MOUSE_SENSITIVITY constant (0.0025f), so nothing changes for
        // anyone who hasn't touched this yet.
        int MouseSensitivity() const
        {
            auto value = config.Get("MouseSensitivity");
            if (!value.has_value()) { return 5; }
            return std::clamp(std::atoi(value->c_str()), 1, 10);
        }

        void SetMouseSensitivity(int sensitivity1to10)
        {
            config.Set("MouseSensitivity", std::to_string(std::clamp(sensitivity1to10, 1, 10)));
        }

    private:
        static std::string ConfigKey(DeviceKind device, InputAction action)
        {
            return "Key_" + std::to_string(static_cast<int>(device)) + "_" + std::to_string(static_cast<int>(action));
        }

        static int DefaultRaw(DeviceKind device, InputAction action)
        {
            if (device == DeviceKind::Keyboard) { return static_cast<int>(DefaultScancode(action)); }
            if (device == DeviceKind::Mouse) { return static_cast<int>(DefaultMouseBinding(action)); }
            if (device == DeviceKind::Joystick) { return DefaultPadBinding(action); }
            return 0;
        }

        int GetRaw(DeviceKind device, InputAction action, int fallback) const
        {
            auto value = config.Get(ConfigKey(device, action));
            return value.has_value() ? std::atoi(value->c_str()) : fallback;
        }

        Config& config;
    };
}
