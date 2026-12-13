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

    // Открываем геймпад Anbernic RG35XX Plus
    SDL_Joystick* joy = nullptr;
    if (SDL_NumJoysticks() > 0) {
        joy = SDL_JoystickOpen(0);
    }

    DspEngine dsp;

    // Настройка аудиопотока 44.1 кГц Float Stereo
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

    int activeTab = TAB_MAIN;
    int selectedRow = 0; // 0..7 на текущей вкладке
    bool presetMenuOpen = false;
    int menuSlotCursor = 0;
    float animPhase = 0.0f;

    // Состояния кнопок и автоповтора крестовины
    bool btnSelectHeld = false;
    bool btnStartHeld = false;
    bool btnL1Held = false;
    bool btnR1Held = false;
    bool btnBHeld = false;

    int dpadDirX = 0;
    int dpadDirY = 0;
    Uint32 dpadHoldStart = 0;
    Uint32 dpadLastRepeat = 0;

    auto handleDpadStep = [&](int dx, int dy, bool isRepeat) {
        if (presetMenuOpen) {
            if (dy != 0) {
                menuSlotCursor = (menuSlotCursor + dy + MAX_PRESETS) % MAX_PRESETS;
            }
            if (dx != 0) {
                menuSlotCursor = (menuSlotCursor + dx * 10 + MAX_PRESETS) % MAX_PRESETS;
            }
            return;
        }

        if (dy != 0) {
            // Вертикальная навигация в пределах колонки (0..3 и 4..7)
            int col = selectedRow / 4;
            int row = (selectedRow % 4 + dy + 4) % 4;
            selectedRow = col * 4 + row;
        }

        if (dx != 0) {
            int paramId = activeTab * 8 + selectedRow;
            // Зажатая кнопка B включает точную подстройку (Fine)
            dsp.adjustParam(paramId, dx, btnBHeld || !isRepeat);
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
                        handleDpadStep(dpadDirX, dpadDirY, false);
                    }
                }
            } else if (ev.type == SDL_JOYBUTTONDOWN) {
                Uint8 btn = ev.jbutton.button;

                if (btn == JOY_SELECT) btnSelectHeld = true;
                if (btn == JOY_START)  btnStartHeld = true;
                if (btn == JOY_L1)     btnL1Held = true;
                if (btn == JOY_R1)     btnR1Held = true;
                if (btn == JOY_B)      btnBHeld = true;

                // Быстрый выход по SELECT + START или кнопке MENU
                if ((btnSelectHeld && btnStartHeld) || btn == JOY_MENU) {
                    running = false;
                    break;
                }

                // Громкость
                if (btn == JOY_VOL_UP) {
                    dsp.adjustMasterVolume(0.05f);
                } else if (btn == JOY_VOL_DOWN) {
                    dsp.adjustMasterVolume(-0.05f);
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

                // Навигация между левой и правой колонкой по L2 / R2
                if (btn == JOY_L2 || btn == JOY_R2) {
                    selectedRow = (selectedRow + 4) % 8;
                }

                // Переключение вкладок по L1 / R1
                if (btn == JOY_L1) {
                    activeTab = (activeTab - 1 + TAB_COUNT) % TAB_COUNT;
                } else if (btn == JOY_R1) {
                    activeTab = (activeTab + 1) % TAB_COUNT;
                }

                // Функциональные кнопки RG35XX+
                if (btn == JOY_X) {
                    dsp.toggleFreeze();
                } else if (btn == JOY_Y) {
                    int nextSrc = (static_cast<int>(dsp.getParam(P_SOURCE)) + 1) % 4;
                    dsp.setParam(P_SOURCE, static_cast<float>(nextSrc));
                    dsp.triggerReseed();
                } else if (btn == JOY_A) {
                    if (activeTab == TAB_MATH) {
                        dsp.resetAttractor();
                    } else {
                        dsp.triggerReseed();
                    }
                } else if (btn == JOY_SELECT) {
                    // L1+SELECT или R1+SELECT = рандом только текущей вкладки
                    if (btnL1Held || btnR1Held) {
                        dsp.smartRandomize(activeTab);
                    } else {
                        dsp.smartRandomize(-1);
                    }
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
                // Отладочное управление с клавиатуры при запуске на ПК
                switch (ev.key.keysym.sym) {
                    case SDLK_ESCAPE: running = false; break;
                    case SDLK_UP:     handleDpadStep(0, -1, false); break;
                    case SDLK_DOWN:   handleDpadStep(0, 1, false); break;
                    case SDLK_LEFT:   handleDpadStep(-1, 0, false); break;
                    case SDLK_RIGHT:  handleDpadStep(1, 0, false); break;
                    case SDLK_q:      activeTab = (activeTab - 1 + TAB_COUNT) % TAB_COUNT; break;
                    case SDLK_e:      activeTab = (activeTab + 1) % TAB_COUNT; break;
                    case SDLK_TAB:    selectedRow = (selectedRow + 4) % 8; break;
                    case SDLK_x:      dsp.toggleFreeze(); break;
                    case SDLK_r:      dsp.smartRandomize(-1); break;
                    case SDLK_SPACE:  dsp.triggerReseed(); break;
                    default: break;
                }
            }
        }

        // Автоповтор при удержании крестовины
        if ((dpadDirX != 0 || dpadDirY != 0) && (now - dpadHoldStart > 260)) {
            if (now - dpadLastRepeat >= 45) {
                dpadLastRepeat = now;
                handleDpadStep(dpadDirX, dpadDirY, true);
            }
        }

        // Медленное вращение 3D-проекции аттрактора
        animPhase += 0.015f;
        if (animPhase > 6.283185f) animPhase -= 6.283185f;

        dsp.copyVisualState(visState);
        Ui::renderMainUi(
            frameBuffer.data(),
            dsp,
            visState,
            activeTab,
            selectedRow,
            presetMenuOpen,
            menuSlotCursor,
            animPhase
        );

        SDL_UpdateTexture(screenTex, nullptr, frameBuffer.data(), SCREEN_W * sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, screenTex, nullptr, nullptr);
        SDL_RenderPresent(renderer);

        SDL_Delay(16); // ~60 FPS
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
