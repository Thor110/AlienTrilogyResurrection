#include "Gamepad.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

namespace ALTEngine::Bootstrap::Gamepad
{
    namespace
    {
        bool started = false;
        bool menuKeys = true;
        std::vector<SDL_Gamepad*> pads;
        // Keys made from pad presses, handed out before SDL's own queue.
        std::deque<SDL_Event> madeKeys;

        // The stick's middle is never quite the middle.
        constexpr float STICK_SLACK = 0.25f;
        // A trigger counts as pressed past half way, and a stick as an arrow
        // past this.
        constexpr Sint16 TRIGGER_PRESSED = 16384;
        constexpr float STICK_ARROW = 0.6f;
        // A stick held over repeats its arrow, as a held key does.
        constexpr Uint64 REPEAT_FIRST_MS = 400;
        constexpr Uint64 REPEAT_NEXT_MS = 120;

        // Which way the left stick is held as an arrow (0 none), and when it
        // next repeats.
        SDL_Scancode stickArrow = SDL_SCANCODE_UNKNOWN;
        Uint64 stickRepeatAt = 0;
        // The triggers' last state, so a pull is one press.
        bool triggerWasDown[2] = { false, false };

        void Open(SDL_JoystickID id)
        {
            for (SDL_Gamepad* pad : pads)
            {
                if (SDL_GetGamepadID(pad) == id) { return; }
            }
            if (SDL_Gamepad* pad = SDL_OpenGamepad(id))
            {
                pads.push_back(pad);
                SDL_Log("Gamepad: opened \"%s\"", SDL_GetGamepadName(pad) ? SDL_GetGamepadName(pad) : "?");
            }
        }

        void Close(SDL_JoystickID id)
        {
            for (size_t i = 0; i < pads.size(); i++)
            {
                if (SDL_GetGamepadID(pads[i]) != id) { continue; }
                SDL_CloseGamepad(pads[i]);
                pads.erase(pads.begin() + static_cast<std::ptrdiff_t>(i));
                return;
            }
        }

        SDL_Keycode KeycodeOf(SDL_Scancode scancode)
        {
            switch (scancode)
            {
            case SDL_SCANCODE_UP: return SDLK_UP;
            case SDL_SCANCODE_DOWN: return SDLK_DOWN;
            case SDL_SCANCODE_LEFT: return SDLK_LEFT;
            case SDL_SCANCODE_RIGHT: return SDLK_RIGHT;
            case SDL_SCANCODE_RETURN: return SDLK_RETURN;
            case SDL_SCANCODE_ESCAPE: return SDLK_ESCAPE;
            case SDL_SCANCODE_PAGEUP: return SDLK_PAGEUP;
            case SDL_SCANCODE_PAGEDOWN: return SDLK_PAGEDOWN;
            case SDL_SCANCODE_BACKSPACE: return SDLK_BACKSPACE;
            case SDL_SCANCODE_TAB: return SDLK_TAB;
            default: return SDLK_UNKNOWN;
            }
        }

        void MakeKey(SDL_Scancode scancode, bool repeat)
        {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.timestamp = SDL_GetTicksNS();
            key.key.windowID = 0;
            key.key.scancode = scancode;
            key.key.key = KeycodeOf(scancode);
            key.key.mod = SDL_KMOD_NONE;
            key.key.down = true;
            key.key.repeat = repeat;
            madeKeys.push_back(key);
        }

        // The key a pad button stands for in the menus.
        SDL_Scancode MenuKeyOf(Uint8 button)
        {
            switch (button)
            {
            case SDL_GAMEPAD_BUTTON_DPAD_UP: return SDL_SCANCODE_UP;
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return SDL_SCANCODE_DOWN;
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return SDL_SCANCODE_LEFT;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return SDL_SCANCODE_RIGHT;
            case SDL_GAMEPAD_BUTTON_SOUTH: return SDL_SCANCODE_RETURN;
            case SDL_GAMEPAD_BUTTON_START: return SDL_SCANCODE_RETURN;
            case SDL_GAMEPAD_BUTTON_EAST: return SDL_SCANCODE_ESCAPE;
            case SDL_GAMEPAD_BUTTON_BACK: return SDL_SCANCODE_ESCAPE;
            case SDL_GAMEPAD_BUTTON_WEST: return SDL_SCANCODE_BACKSPACE;
            case SDL_GAMEPAD_BUTTON_NORTH: return SDL_SCANCODE_TAB;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return SDL_SCANCODE_PAGEDOWN;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return SDL_SCANCODE_PAGEUP;
            default: return SDL_SCANCODE_UNKNOWN;
            }
        }

        float Slack(float value)
        {
            const float size = std::fabs(value);
            if (size <= STICK_SLACK) { return 0.0f; }
            const float out = (size - STICK_SLACK) / (1.0f - STICK_SLACK);
            return value < 0.0f ? -std::min(out, 1.0f) : std::min(out, 1.0f);
        }

        // The left stick as an arrow key: a press when it goes over, repeats
        // while it stays.
        void StickArrows()
        {
            const StickPosition at = Stick(false);
            SDL_Scancode now = SDL_SCANCODE_UNKNOWN;
            if (std::fabs(at.y) >= std::fabs(at.x))
            {
                if (at.y <= -STICK_ARROW) { now = SDL_SCANCODE_UP; }
                else if (at.y >= STICK_ARROW) { now = SDL_SCANCODE_DOWN; }
            }
            else
            {
                if (at.x <= -STICK_ARROW) { now = SDL_SCANCODE_LEFT; }
                else if (at.x >= STICK_ARROW) { now = SDL_SCANCODE_RIGHT; }
            }
            const Uint64 ticks = SDL_GetTicks();
            if (now != stickArrow)
            {
                stickArrow = now;
                if (now != SDL_SCANCODE_UNKNOWN) { MakeKey(now, false); stickRepeatAt = ticks + REPEAT_FIRST_MS; }
            }
            else if (now != SDL_SCANCODE_UNKNOWN && ticks >= stickRepeatAt)
            {
                MakeKey(now, true);
                stickRepeatAt = ticks + REPEAT_NEXT_MS;
            }
        }
    }

    void Init()
    {
        if (started) { return; }
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        {
            SDL_Log("Gamepad: SDL_InitSubSystem failed: %s", SDL_GetError());
            return;
        }
        started = true;
        int count = 0;
        if (SDL_JoystickID* ids = SDL_GetGamepads(&count))
        {
            for (int i = 0; i < count; i++) { Open(ids[i]); }
            SDL_free(ids);
        }
    }

    void Shutdown()
    {
        for (SDL_Gamepad* pad : pads) { SDL_CloseGamepad(pad); }
        pads.clear();
        madeKeys.clear();
        if (started) { SDL_QuitSubSystem(SDL_INIT_GAMEPAD); }
        started = false;
    }

    void SetMenuKeys(bool on)
    {
        if (on == menuKeys) { return; }
        menuKeys = on;
        // Nothing half made crosses over, and a stick already held over is
        // not a fresh press on the other side.
        madeKeys.clear();
        stickArrow = SDL_SCANCODE_UNKNOWN;
        if (on)
        {
            const StickPosition at = Stick(false);
            if (std::fabs(at.y) >= std::fabs(at.x))
            {
                if (at.y <= -STICK_ARROW) { stickArrow = SDL_SCANCODE_UP; }
                else if (at.y >= STICK_ARROW) { stickArrow = SDL_SCANCODE_DOWN; }
            }
            else
            {
                if (at.x <= -STICK_ARROW) { stickArrow = SDL_SCANCODE_LEFT; }
                else if (at.x >= STICK_ARROW) { stickArrow = SDL_SCANCODE_RIGHT; }
            }
            // A long way off, so a stick held through the change is quiet
            // until it is let go.
            stickRepeatAt = SDL_GetTicks() + 100000;
        }
    }

    bool MenuKeys() { return menuKeys; }

    bool Connected() { return !pads.empty(); }

    bool PollEvent(SDL_Event* event)
    {
        if (!madeKeys.empty())
        {
            *event = madeKeys.front();
            madeKeys.pop_front();
            return true;
        }
        if (!SDL_PollEvent(event))
        {
            // The queue is empty: the moment to look at the stick, once a
            // frame as every loop drains the queue once a frame.
            if (started && menuKeys && !pads.empty())
            {
                StickArrows();
                if (!madeKeys.empty())
                {
                    *event = madeKeys.front();
                    madeKeys.pop_front();
                    return true;
                }
            }
            return false;
        }
        if (!started) { return true; }

        if (event->type == SDL_EVENT_GAMEPAD_ADDED) { Open(event->gdevice.which); }
        else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) { Close(event->gdevice.which); }
        else if (menuKeys && event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        {
            const SDL_Scancode key = MenuKeyOf(event->gbutton.button);
            if (key != SDL_SCANCODE_UNKNOWN) { MakeKey(key, false); }
        }
        else if (menuKeys && event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION
                 && (event->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || event->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER))
        {
            // The triggers page the lists too, as the shoulders do, for pads
            // that have only the one pair.
            const int which = event->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER ? 1 : 0;
            const bool down = event->gaxis.value >= TRIGGER_PRESSED;
            if (down && !triggerWasDown[which]) { MakeKey(which == 1 ? SDL_SCANCODE_PAGEUP : SDL_SCANCODE_PAGEDOWN, false); }
            triggerWasDown[which] = down;
        }
        return true;
    }

    bool Down(int value)
    {
        if (value == UNBOUND) { return false; }
        for (SDL_Gamepad* pad : pads)
        {
            if (value == TRIGGER_LEFT)
            {
                if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >= TRIGGER_PRESSED) { return true; }
            }
            else if (value == TRIGGER_RIGHT)
            {
                if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >= TRIGGER_PRESSED) { return true; }
            }
            else if (value >= 1 && value <= static_cast<int>(SDL_GAMEPAD_BUTTON_COUNT))
            {
                if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(value - 1))) { return true; }
            }
        }
        return false;
    }

    int PressOf(const SDL_Event& event)
    {
        if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        {
            return ButtonValue(static_cast<SDL_GamepadButton>(event.gbutton.button));
        }
        if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && event.gaxis.value >= TRIGGER_PRESSED)
        {
            if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) { return TRIGGER_LEFT; }
            if (event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) { return TRIGGER_RIGHT; }
        }
        return UNBOUND;
    }

    StickPosition Stick(bool right)
    {
        // The stick furthest from its middle speaks, where there are several
        // pads.
        StickPosition best;
        float bestSize = 0.0f;
        for (SDL_Gamepad* pad : pads)
        {
            const float x = Slack(static_cast<float>(SDL_GetGamepadAxis(pad, right ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX)) / 32767.0f);
            const float y = Slack(static_cast<float>(SDL_GetGamepadAxis(pad, right ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY)) / 32767.0f);
            const float size = std::max(std::fabs(x), std::fabs(y));
            if (size > bestSize) { bestSize = size; best.x = x; best.y = y; }
        }
        return best;
    }

    std::string Name(int value)
    {
        switch (value)
        {
        case UNBOUND: return "(unbound)";
        case TRIGGER_LEFT: return "PAD LT";
        case TRIGGER_RIGHT: return "PAD RT";
        case 1 + SDL_GAMEPAD_BUTTON_SOUTH: return "PAD A";
        case 1 + SDL_GAMEPAD_BUTTON_EAST: return "PAD B";
        case 1 + SDL_GAMEPAD_BUTTON_WEST: return "PAD X";
        case 1 + SDL_GAMEPAD_BUTTON_NORTH: return "PAD Y";
        case 1 + SDL_GAMEPAD_BUTTON_BACK: return "PAD BACK";
        case 1 + SDL_GAMEPAD_BUTTON_GUIDE: return "PAD GUIDE";
        case 1 + SDL_GAMEPAD_BUTTON_START: return "PAD START";
        case 1 + SDL_GAMEPAD_BUTTON_LEFT_STICK: return "PAD L3";
        case 1 + SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "PAD R3";
        case 1 + SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "PAD LB";
        case 1 + SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "PAD RB";
        case 1 + SDL_GAMEPAD_BUTTON_DPAD_UP: return "PAD UP";
        case 1 + SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "PAD DOWN";
        case 1 + SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "PAD LEFT";
        case 1 + SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "PAD RIGHT";
        default: return "PAD " + std::to_string(value);
        }
    }
}
