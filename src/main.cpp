#include <SDL2/SDL.h>
#include <cstdio>
#include <vector>
#include <algorithm>
#include "config.h"
#include "dsp_engine.h"
#include "ui.h"

static void audioCallback(void* userdata, Uint8* stream, int len) {
    DspEngine* engine = static_cast<DspEngine*>(userdata);
    float* out = reinterpret_cast<float*>(stream);
    int numFrames = len / (sizeof(float) * 2);
    engine->processAudio(out, numFrames);
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK) < 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_ShowCursor(SDL_DISABLE);

    SDL_Window* window = SDL_CreateWindow(
        "Voidmath",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        SCREEN_W,
        SCREEN_H,
        SDL_WINDOW_SHOWN
    );
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }

    SDL_Texture* screenTex = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        SCREEN_W,
        SCREEN_H
    );

    SDL_Joystick* joy = nullptr;
    if (SDL_NumJoysticks() > 0) {
        joy = SDL_JoystickOpen(0);
    }

    DspEngine dsp;

    SDL_AudioSpec want{}, have{};
    want.freq = SAMPLE_RATE;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = AUDIO_BUFFER_SIZE;
    want.callback = audioCallback;
    want.userdata = &dsp;

    SDL_AudioDeviceID audioDev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audioDev == 0) {
        std::fprintf(stderr, "SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
    } else {
        SDL_PauseAudioDevice(audioDev, 0);
    }

    std::vector<uint32_t> frameBuffer(SCREEN_W * SCREEN_H, Ui::COL_BG);
    VisualState visState{};

    // Состояние навигации UI:
    // activePage: 0 = MAIN+MATH (16 парам.), 1 = SRC+FX (16 парам.)
    // navArea: 0 = фокус на полосе вкладок (под окнами), 1 = фокус на сетке крутилок (8x2)
    // selectedCell: 0..15 (row = selectedCell / 8, col = selectedCell % 8)
    int activePage = 0;
    int navArea = 1;
    int selectedCell = 0;

    bool presetMenuOpen = false;
    int menuSlotCursor = 0;
    float animPhase = 0.0f;

    bool btnSelectHeld = false;
    bool btnStartHeld = false;
    bool btnL1Held = false;
    bool btnR1Held = false;
    bool btnBHeld = false;

    int dpadDirX = 0;
    int dpadDirY = 0;
    Uint32 dpadHoldStart = 0;
    Uint32 dpadLastRepeat = 0;

    Uint32 lrHoldStart = 0;
    Uint32 lrLastRepeat = 0;

    // Изменение выбранного параметра шифтами L1 / R1
    auto applyAdjust = [&](int dir, bool isRepeat) {
        if (dir == 0) return;

        if (presetMenuOpen) {
            int step = btnSelectHeld ? 10 : 1;
            menuSlotCursor = (menuSlotCursor + dir * step + MAX_PRESETS) % MAX_PRESETS;
            return;
        }

        if (navArea == 0) {
            activePage = (activePage + dir + 2) % 2;
            return;
        }

        int paramId = activePage * 16 + selectedCell;
        bool fine = btnBHeld || !isRepeat;
        int repeats = btnSelectHeld ? 4 : 1; // SELECT + L1/R1 = быстрое вращение
        for (int r = 0; r < repeats; ++r) {
            dsp.adjustParam(paramId, dir, fine);
        }
    };

    // Навигация крестовиной по вкладкам и сетке 8x2
    auto handleDpadNav = [&](int dx, int dy) {
        if (presetMenuOpen) {
            if (dy != 0) menuSlotCursor = (menuSlotCursor + dy + MAX_PRESETS) % MAX_PRESETS;
            if (dx != 0) menuSlotCursor = (menuSlotCursor + dx * 10 + MAX_PRESETS) % MAX_PRESETS;
            return;
        }

        if (navArea == 0) {
            if (dx != 0) {
                activePage = (activePage + dx + 2) % 2;
            }
            if (dy > 0) {
                navArea = 1;
                selectedCell = (activePage == 0) ? 0 : 4;
            } else if (dy < 0) {
                navArea = 1;
                selectedCell = 8 + ((activePage == 0) ? 0 : 4);
            }
            return;
        }

        int row = selectedCell / 8;
        int col = selectedCell % 8;

        if (dx != 0) {
            col = (col + dx + 8) % 8;
            selectedCell = row * 8 + col;
        }

        if (dy < 0) {
            if (row == 1) {
                selectedCell = col;
            } else {
                navArea = 0;
                activePage = (col < 4) ? 0 : 1;
            }
        } else if (dy > 0) {
            if (row == 0) {
                selectedCell = 8 + col;
            } else {
                navArea = 0;
            }
        }
    };

    bool running = true;
    SDL_Event ev;

    while (running) {
        Uint32 now = SDL_GetTicks();

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_JOYDEVICEADDED && !joy) {
                joy = SDL_JoystickOpen(ev.jdevice.which);
            } else if (ev.type == SDL_JOYHATMOTION) {
                Uint8 hat = ev.jhat.value;
                int newX = 0, newY = 0;
                if (hat & SDL_HAT_LEFT)  newX = -1;
                if (hat & SDL_HAT_RIGHT) newX = 1;
                if (hat & SDL_HAT_UP)    newY = -1;
                if (hat & SDL_HAT_DOWN)  newY = 1;

                if (newX != dpadDirX || newY != dpadDirY) {
                    dpadDirX = newX;
                    dpadDirY = newY;
                    dpadHoldStart = now;
                    dpadLastRepeat = now;
                    if (dpadDirX != 0 || dpadDirY != 0) {
                        handleDpadNav(dpadDirX, dpadDirY);
                    }
                }
            } else if (ev.type == SDL_JOYBUTTONDOWN) {
                Uint8 btn = ev.jbutton.button;

                if (btn == JOY_SELECT) btnSelectHeld = true;
                if (btn == JOY_START)  btnStartHeld = true;
                if (btn == JOY_B)      btnBHeld = true;

                // Быстрый выход по SELECT + START или кнопке MENU
                if ((btnSelectHeld && btnStartHeld) || btn == JOY_MENU) {
                    running = false;
                    break;
                }

                // Аппаратные кнопки громкости
                if (btn == JOY_VOL_UP) {
                    dsp.adjustMasterVolume(0.05f);
                } else if (btn == JOY_VOL_DOWN) {
                    dsp.adjustMasterVolume(-0.05f);
                }

                // Изменение параметров по L1 / R1
                if (btn == JOY_L1) {
                    btnL1Held = true;
                    lrHoldStart = now;
                    lrLastRepeat = now;
                    applyAdjust(-1, false);
                    continue;
                } else if (btn == JOY_R1) {
                    btnR1Held = true;
                    lrHoldStart = now;
                    lrLastRepeat = now;
                    applyAdjust(1, false);
                    continue;
                }

                if (presetMenuOpen) {
                    if (btn == JOY_A) {
                        dsp.loadPreset(menuSlotCursor);
                        presetMenuOpen = false;
                    } else if (btn == JOY_X) {
                        dsp.savePreset(menuSlotCursor);
                        presetMenuOpen = false;
                    } else if (btn == JOY_B || btn == JOY_START) {
                        presetMenuOpen = false;
                    }
                    continue;
                }

                // Быстрое переключение вкладок по L2 / R2
                if (btn == JOY_L2 || btn == JOY_R2) {
                    activePage = (activePage + 1) % 2;
                    continue;
                }

                if (btn == JOY_X) {
                    dsp.toggleFreeze();
                } else if (btn == JOY_Y) {
                    if (btnSelectHeld) {
                        dsp.savePreset(dsp.getCurrentSlot());
                    } else {
                        dsp.smartRandomize(-1);
                    }
                } else if (btn == JOY_A) {
                    if (navArea == 0) {
                        activePage = (activePage + 1) % 2;
                    } else if (activePage == 0 && (selectedCell / 8) == 1) {
                        dsp.resetAttractor();
                    } else {
                        dsp.triggerReseed();
                    }
                } else if (btn == JOY_SELECT) {
                    // Удержание для модификаторов
                } else if (btn == JOY_START) {
                    menuSlotCursor = dsp.getCurrentSlot();
                    presetMenuOpen = true;
                }
            } else if (ev.type == SDL_JOYBUTTONUP) {
                Uint8 btn = ev.jbutton.button;
                if (btn == JOY_SELECT) btnSelectHeld = false;
                if (btn == JOY_START)  btnStartHeld = false;
                if (btn == JOY_L1)     btnL1Held = false;
                if (btn == JOY_R1)     btnR1Held = false;
                if (btn == JOY_B)      btnBHeld = false;
            } else if (ev.type == SDL_KEYDOWN) {
                // Отладка с клавиатуры на ПК
                switch (ev.key.keysym.sym) {
                    case SDLK_ESCAPE: running = false; break;
                    case SDLK_UP:     handleDpadNav(0, -1); break;
                    case SDLK_DOWN:   handleDpadNav(0, 1); break;
                    case SDLK_LEFT:   handleDpadNav(-1, 0); break;
                    case SDLK_RIGHT:  handleDpadNav(1, 0); break;
                    case SDLK_q:      applyAdjust(-1, false); break;
                    case SDLK_e:      applyAdjust(1, false); break;
                    case SDLK_TAB:    activePage = (activePage + 1) % 2; break;
                    case SDLK_x:      dsp.toggleFreeze(); break;
                    case SDLK_y:      dsp.smartRandomize(-1); break;
                    case SDLK_SPACE:  dsp.triggerReseed(); break;
                    default: break;
                }
            }
        }

        // Автоповтор крестовины при удержании
        if ((dpadDirX != 0 || dpadDirY != 0) && (now - dpadHoldStart > 260)) {
            if (now - dpadLastRepeat >= 110) {
                dpadLastRepeat = now;
                handleDpadNav(dpadDirX, dpadDirY);
            }
        }

        // Плавный автоповтор вращения крутилки при удержании L1 или R1
        int lrDir = (btnR1Held ? 1 : 0) - (btnL1Held ? 1 : 0);
        if (lrDir != 0 && (now - lrHoldStart > 220)) {
            if (now - lrLastRepeat >= 35) {
                lrLastRepeat = now;
                applyAdjust(lrDir, true);
            }
        }

        animPhase += 0.015f;
        if (animPhase > 6.283185f) animPhase -= 6.283185f;

        dsp.copyVisualState(visState);
        Ui::renderMainUi(
            frameBuffer.data(),
            dsp,
            visState,
            activePage,
            navArea,
            selectedCell,
            presetMenuOpen,
            menuSlotCursor,
            animPhase
        );

        SDL_UpdateTexture(screenTex, nullptr, frameBuffer.data(), SCREEN_W * sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, screenTex, nullptr, nullptr);
        SDL_RenderPresent(renderer);

        SDL_Delay(16);
    }

    if (audioDev != 0) {
        SDL_CloseAudioDevice(audioDev);
    }
    if (joy) {
        SDL_JoystickClose(joy);
    }
    SDL_DestroyTexture(screenTex);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
