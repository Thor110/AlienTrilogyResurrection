#include "EndLevelPromptScreen.h"
#include "MenuBackground.h"
#include "MenuStyle.h"
#include "SaveSlotScreen.h"
#include "ScreenFadeDraw.h"
#include "../Audio/SfxPlayer.h"
#include "../Bootstrap/AppWindow.h"
#include "../Bootstrap/Font8x8.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include "Bootstrap/Gamepad.h"

namespace ALTEngine::Screens
{
    using ALTEngine::Audio::SfxId;
    using ALTEngine::Audio::SfxPlayer;
    using ALTEngine::Bootstrap::AppWindow;
    using ALTEngine::Bootstrap::Color;
    using ALTEngine::Bootstrap::ComputeMenuScale;
    using ALTEngine::Bootstrap::DrawBitmapText;
    using ALTEngine::Bootstrap::LerpColor;
    using ALTEngine::Bootstrap::PulsePhase;
    using ALTEngine::Bootstrap::TextHeight;
    using ALTEngine::Bootstrap::TextWidth;

    namespace
    {
        using namespace MenuStyle;
        constexpr std::array<const char*, 3> ITEMS{ "Continue game", "Save Game", "Quit Game" };
        // The passes FUN_00014f44 runs on a black screen between the
        // assessment's fade out and the prompt's fade in (0x15147-0x15158).
        constexpr int ASSESSMENT_TO_PROMPT_BLACK = 0x1e;
    }

    EndLevelPromptResult EndLevelPromptScreen::Run(const std::filesystem::path& cdDirectory)
    {
        AppWindow& app = AppWindow::Instance();
        if (!app.EnsureCreated())
        {
            return { true, EndLevelPromptChoice::Continue };
        }
        SDL_Renderer* renderer = app.Renderer();

        int bgW = 0, bgH = 0;
        SDL_Texture* background = LoadMenuBackground(cdDirectory, renderer, 1, bgW, bgH);

        int cursor = 0;
        EndLevelPromptResult result;
        bool running = true;

        // FUN_00014f44: after the assessment has faded out, 30 passes of black
        // (the fade's hold), then the prompt fades in.
        if (!ScreenFadeDraw::HoldBlack(renderer, ASSESSMENT_TO_PROMPT_BLACK))
        {
            if (background) { SDL_DestroyTexture(background); }
            return { true, EndLevelPromptChoice::Continue };
        }
        ALTEngine::Formats::ScreenFade::State fade;
        ALTEngine::Formats::ScreenFade::StartIn(fade);
        ScreenFadeDraw::Clock fadeClock;
        fadeClock.Start();

        auto drawFrame = [&]() {
                DrawMenuBackground(renderer, background, bgW, bgH);

                int scale = ComputeMenuScale(renderer);
                int lineHeight = TextHeight(scale) + scale * 6;
                int windowW = 0, windowH = 0;
                SDL_GetRenderOutputSize(renderer, &windowW, &windowH);
                int startY = windowH / 2 - lineHeight;

                for (int i = 0; i < 3; ++i)
                {
                    Color color = (i == cursor) ? SelectedTextColor() : COLOR_DIM;
                    int textX = (windowW - TextWidth(ITEMS[static_cast<size_t>(i)], scale)) / 2;
                    DrawBitmapText(renderer, ITEMS[static_cast<size_t>(i)], textX, startY + i * lineHeight, scale, color);
                }
        };


        while (running)
        {
            SDL_Event event;
            while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
            {
                if (event.type == SDL_EVENT_QUIT) { result.windowClosed = true; running = false; }
                else if (event.type == SDL_EVENT_KEY_DOWN)
                {
                    switch (event.key.key)
                    {
                    case SDLK_UP:
                        cursor = (cursor + 2) % 3;
                        SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        break;
                    case SDLK_DOWN:
                        cursor = (cursor + 1) % 3;
                        SfxPlayer::Play(SfxId::MenuMove, cdDirectory);
                        break;
                    case SDLK_RETURN:
                    case SDLK_KP_ENTER:
                        SfxPlayer::Play(SfxId::MenuSelect, cdDirectory);
                        if (cursor == 0) { result.choice = EndLevelPromptChoice::Continue; running = false; }
                        else if (cursor == 1)
                        {
                            SaveSlotResult saveResult = SaveSlotScreen::Run(cdDirectory, SaveSlotMode::Save, CurrentSaveSlots());
                            if (saveResult.windowClosed) { result.windowClosed = true; running = false; }
                            else if (saveResult.selectedSlot) { SaveCheckpointToSlot(*saveResult.selectedSlot); }
                            // else: stays on this same prompt, matching a save checkpoint - doesn't force Continue/Quit
                        }
                        else { result.choice = EndLevelPromptChoice::Quit; running = false; }
                        break;
                    default:
                        break;
                    }
                }
            }
            if (!running) { break; }

            drawFrame();
            ScreenFadeDraw::Overlay(renderer, fade);
            SDL_RenderPresent(renderer);
            fadeClock.Advance(fade);
        }

        // Out in full on the way out (FUN_00014f44's last FUN_0004eefc).
        if (!result.windowClosed && !ScreenFadeDraw::RunFadeOut(renderer, fade, drawFrame)) { result.windowClosed = true; }

        if (background) { SDL_DestroyTexture(background); }
        return result;
    }
}
