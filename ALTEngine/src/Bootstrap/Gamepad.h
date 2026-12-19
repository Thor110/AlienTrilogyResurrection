#pragma once

#include <SDL3/SDL.h>
#include <string>

// OURS: gamepad support. The original's Controls list has a Joystick, read
// through the DOS game port; nothing of that survives on a modern machine, so
// this is SDL's gamepad layer under the same menu entry.
//
// Two things happen here.
//
// IN THE MENUS a pad is a keyboard: PollEvent (which every screen's event
// loop calls in place of SDL_PollEvent) follows each pad press with the key
// it stands for, so no screen needs to know a pad exists. The d-pad and left
// stick are the arrows, A is Enter, B and Back are Escape, Start is Enter,
// and the shoulders are Page Up and Page Down.
//
// IN PLAY (SetMenuKeys(false)) no keys are made. GameplayScreen reads the
// pad's bindings (Controls > Joystick) into the same key array the keyboard
// and mouse feed, and the sticks through Stick().
namespace ALTEngine::Bootstrap::Gamepad
{
    // A binding's stored value: 0 for none, 1 + SDL_GamepadButton for a
    // button, and the two triggers, which SDL reports as axes.
    constexpr int UNBOUND = 0;
    constexpr int TRIGGER_LEFT = 100;
    constexpr int TRIGGER_RIGHT = 101;
    constexpr int ButtonValue(SDL_GamepadButton button) { return 1 + static_cast<int>(button); }

    // Starts SDL's gamepad layer and opens whatever is plugged in. Safe to
    // call again; a pad plugged in later is opened by PollEvent.
    void Init();
    void Shutdown();

    // SDL_PollEvent, with pads opened and closed as they come and go, and in
    // the menus each pad press followed by its key.
    bool PollEvent(SDL_Event* event);

    // Whether pad presses become keys. On everywhere but in play.
    void SetMenuKeys(bool on);
    bool MenuKeys();

    // Off while Controls > Joystick > Redefine waits for a button, so the
    // press is bound and not also acted on.
    struct MenuKeysOff
    {
        MenuKeysOff() : was(MenuKeys()) { SetMenuKeys(false); }
        ~MenuKeysOff() { SetMenuKeys(was); }
        MenuKeysOff(const MenuKeysOff&) = delete;
        MenuKeysOff& operator=(const MenuKeysOff&) = delete;
    private:
        bool was;
    };

    bool Connected();

    // A binding's value held down now, on any pad.
    bool Down(int value);

    // The binding value an event is a press of, or UNBOUND: a button going
    // down, or a trigger pulled past half way.
    int PressOf(const SDL_Event& event);

    // A stick's position, -1 to 1 on each axis, with the middle's slack taken
    // out. Right and down are positive.
    struct StickPosition { float x = 0.0f, y = 0.0f; };
    StickPosition Stick(bool right);

    // What the Redefine list shows: "PAD A", "PAD LT", "(unbound)". Short,
    // as the list's column is narrow. The names are by position, as on an
    // Xbox pad: A is the bottom button, LB and RB the shoulders, LT and RT the
    // triggers, L3 and R3 the sticks pressed in.
    std::string Name(int value);
}
