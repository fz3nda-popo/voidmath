#pragma once
#include <cstdio>
#include <cmath>
#include <algorithm>
#include "config.h"
#include "font.h"
#include "dsp_engine.h"

namespace Ui {

// Палитра андеграундного терминала (ARGB8888)
constexpr uint32_t COL_BG         = 0xFF0A0B0E;
constexpr uint32_t COL_PANEL      = 0xFF12151C;
constexpr uint32_t COL_BORDER     = 0xFF283040;
constexpr uint32_t COL_ACCENT     = 0xFF39FF88; // Кислотно-фосфорный зелёный
constexpr uint32_t COL_ACCENT_DIM = 0xFF154D2E;
constexpr uint32_t COL_WARN       = 0xFFFF4D4D; // Индикатор FREEZE / CLIP
constexpr uint32_t COL_CYAN       = 0xFF4DEEEA; // Аттрактор
constexpr uint32_t COL_TEXT       = 0xFFD8DEE9;
constexpr uint32_t COL_TEXT_DIM   = 0xFF6B768A;
constexpr uint32_t COL_SEL_BG     = 0xFF1C2636;

inline float getNormalizedParam(const DspEngine& dsp, int id) {
    float v = dsp.getParam(id);
    switch (id) {
        case P_POS: case P_SPREAD: case P_REV_PROB:
        case P_CHAOS_A: case P_CHAOS_B: case P_STEREO:
        case P_SHIMMER: case P_SPACE: case P_DAMP: case P_MIX:
            return std::clamp(v, 0.0f, 1.0f);
        case P_FBACK:
            return std::clamp(v / 0.85f, 0.0f, 1.0f);
        case P_RES:
            return std::clamp(v / 0.90f, 0.0f, 1.0f);
        case P_SIZE:
            return std::clamp((v - 10.0f) / 490.0f, 0.0f, 1.0f);
        case P_DENS:
            return std::clamp((v - 1.0f) / 63.0f, 0.0f, 1.0f);
        case P_PITCH:
            return std::clamp((v + 24.0f) / 48.0f, 0.0f, 1.0f);
        case P_DETUNE:
            return std::clamp(v / 100.0f, 0.0f, 1.0f);
        case P_SPEED:
            return std::clamp((v - 0.05f) / 1.95f, 0.0f, 1.0f);
        case P_ROOT:
            return std::clamp((v - 24.0f) / 36.0f, 0.0f, 1.0f);
        case P_REC_LEN:
            return std::clamp((v - 1.0f) / 7.0f, 0.0f, 1.0f);
        case P_AUTO_FRZ:
            return std::clamp(v / 8.0f, 0.0f, 1.0f);
        case P_CUTOFF: {
            float logMin = std::log(40.0f);
            float logMax = std::log(16000.0f);
            return std::clamp((std::log(std::max(40.0f, v)) - logMin) / (logMax - logMin), 0.0f, 1.0f);
        }
        default:
            return -1.0f; // Дискретный параметр без прогресс-бара
    }
}

inline void renderWaveformAndGrains(uint32_t* pixels, int x, int y, int w, int h, const DspEngine& dsp, const VisualState& vis) {
    Gfx::fillRect(pixels, x, y, w, h, COL_PANEL);
    Gfx::drawRect(pixels, x, y, w, h, COL_BORDER);
    Gfx::drawText(pixels, x + 8, y + 6, ":: BUFFER & GRAIN CLOUD ::", COL_TEXT_DIM, 1);

    // Имя WAV файла, если активен режим WAV_FILE
    if (static_cast<int>(dsp.getParam(P_SOURCE)) == 3) {
        std::string wname = dsp.getCurrentWavName();
        if (wname.size() > 22) wname = wname.substr(0, 22);
        Gfx::drawTextRight(pixels, x + w - 8, y + 6, wname.c_str(), COL_CYAN, 1);
    }

    int innerX = x + 6;
    int innerY = y + 20;
    int innerW = w - 12;
    int innerH = h - 26;
    int midY = innerY + innerH / 2;

    // Зона разброса (SPREAD) вокруг POS
    float pos = dsp.getParam(P_POS);
    float spread = dsp.getParam(P_SPREAD);
    int posPx = innerX + static_cast<int>(pos * innerW);
    int sprHalfPx = static_cast<int>(spread * innerW * 0.5f);
    int sprLeft = std::max(innerX, posPx - sprHalfPx);
    int sprRight = std::min(innerX + innerW, posPx + sprHalfPx);
    if (sprRight > sprLeft) {
        Gfx::fillRect(pixels, sprLeft, innerY, sprRight - sprLeft, innerH, 0xFF14241E);
    }

    // Ось нуля
    Gfx::drawLine(pixels, innerX, midY, innerX + innerW, midY, COL_BORDER);

    // Волновая форма буфера
    int prevX = innerX;
    int prevY = midY;
    for (int i = 0; i < 256; ++i) {
        int px = innerX + (i * innerW) / 255;
        float sample = std::clamp(vis.waveform[i], -1.0f, 1.0f);
        int py = midY - static_cast<int>(sample * (innerH * 0.44f));
        if (i > 0) {
            Gfx::drawLine(pixels, prevX, prevY, px, py, COL_ACCENT_DIM);
        }
        prevX = px;
        prevY = py;
    }

    // Вертикальная линия текущей позиции POS
    Gfx::drawLine(pixels, posPx, innerY, posPx, innerY + innerH, COL_ACCENT);

    // Активные гранулы (точки и хвосты)
    for (int i = 0; i < MAX_GRAINS; ++i) {
        if (!vis.grains[i].active) continue;
        int gx = innerX + static_cast<int>(vis.grains[i].pos * innerW);
        int gy = midY - static_cast<int>(vis.grains[i].pitch * (innerH * 0.42f));
        gy = std::clamp(gy, innerY + 2, innerY + innerH - 3);
        uint32_t gCol = (vis.grains[i].env > 0.65f) ? 0xFFFFFFFF : COL_ACCENT;
        Gfx::fillRect(pixels, gx - 1, gy - 1, 3, 3, gCol);
    }
}

inline void renderAttractorBox(uint32_t* pixels, int x, int y, int w, int h, const DspEngine& dsp, const VisualState& vis, float rotAngle) {
    Gfx::fillRect(pixels, x, y, w, h, COL_PANEL);
    Gfx::drawRect(pixels, x, y, w, h, COL_BORDER);

    static const char* modelTitles[] = {":: AIZAWA ::", ":: LORENZ ::", ":: ROSSLER ::", ":: THOMAS ::"};
    int m = std::clamp(static_cast<int>(dsp.getParam(P_MODEL)), 0, 3);
    Gfx::drawText(pixels, x + 8, y + 6, modelTitles[m], COL_CYAN, 1);

    int cx = x + w / 2;
    int cy = y + h / 2 + 8;
    float scale = static_cast<float>(std::min(w, h - 22)) * 0.44f;

    float cosA = std::cos(rotAngle);
    float sinA = std::sin(rotAngle);

    int prevPx = -1, prevPy = -1;
    for (int i = 0; i < VisualState::TRAIL_LEN; ++i) {
        int idx = (vis.trailHead + i) % VisualState::TRAIL_LEN;
        float tx = vis.trailX[idx];
        float ty = vis.trailY[idx];
        float tz = vis.trailZ[idx];

        // Вращение 3D-проекции вокруг вертикальной оси
        float rx = tx * cosA - ty * sinA;
        float rz = tz;

        int px = cx + static_cast<int>(rx * scale);
        int py = cy - static_cast<int>(rz * scale);
        px = std::clamp(px, x + 4, x + w - 5);
        py = std::clamp(py, y + 18, y + h - 5);

        uint32_t col = (i > VisualState::TRAIL_LEN - 24) ? COL_CYAN : 0xFF1A5258;
        if (prevPx >= 0) {
            Gfx::drawLine(pixels, prevPx, prevPy, px, py, col);
        }
        prevPx = px;
        prevPy = py;
    }

    // Текущая голова аттрактора
    if (prevPx >= 0) {
        Gfx::fillRect(pixels, prevPx - 2, prevPy - 2, 5, 5, 0xFFFFFFFF);
    }
}

inline void renderMainUi(
    uint32_t* pixels,
    const DspEngine& dsp,
    const VisualState& vis,
    int activeTab,
    int selectedRow,
    bool presetMenuOpen,
    int menuSlotCursor,
    float animPhase
) {
    // Очистка фона
    Gfx::fillRect(pixels, 0, 0, SCREEN_W, SCREEN_H, COL_BG);

    // 1. Верхняя панель (0..28 px)
    Gfx::fillRect(pixels, 0, 0, SCREEN_W, 28, COL_PANEL);
    Gfx::drawLine(pixels, 0, 27, SCREEN_W, 27, COL_BORDER);
    Gfx::drawText(pixels, 8, 10, "VOIDMATH", COL_ACCENT, 1);

    const char* tabNames[TAB_COUNT] = {"1:MAIN", "2:MATH", "3:SRC", "4:FX"};
    int tabX = 88;
    for (int t = 0; t < TAB_COUNT; ++t) {
        bool isAct = (t == activeTab);
        if (isAct) {
            Gfx::fillRect(pixels, tabX - 4, 5, 56, 18, COL_ACCENT_DIM);
            Gfx::drawRect(pixels, tabX - 4, 5, 56, 18, COL_ACCENT);
        }
        Gfx::drawText(pixels, tabX, 10, tabNames[t], isAct ? COL_ACCENT : COL_TEXT_DIM, 1);
        tabX += 62;
    }

    // Статус FREEZE / LIVE
    bool frozen = (dsp.getParam(P_FREEZE) > 0.5f);
    Gfx::fillRect(pixels, 350, 5, 54, 18, frozen ? 0xFF3B1218 : COL_ACCENT_DIM);
    Gfx::drawText(pixels, 357, 10, frozen ? "FRZ!" : "LIVE", frozen ? COL_WARN : COL_ACCENT, 1);

    // Номер слота, громкость и загрузка CPU
    char statusBuf[64];
    std::snprintf(statusBuf, sizeof(statusBuf), "P:%02d V:%2.0f CPU:%2.0f%%",
                  dsp.getCurrentSlot(),
                  dsp.getMasterVolume() * 100.0f,
                  dsp.getCpuLoad());
    Gfx::drawTextRight(pixels, SCREEN_W - 8, 10, statusBuf, vis.clipping ? COL_WARN : COL_TEXT, 1);

    // 2. Зона визуализации (32..182 px)
    renderWaveformAndGrains(pixels, 6, 32, 412, 148, dsp, vis);
    renderAttractorBox(pixels, 424, 32, 210, 148, dsp, vis, animPhase);

    // 3. Сетка параметров: 2 колонки по 4 строки (186..444 px)
    int gridY = 186;
    int colW = 311;
    int rowH = 62;
    char valBuf[32];

    for (int i = 0; i < 8; ++i) {
        int paramId = activeTab * 8 + i;
        int col = i / 4; // 0 = левая колонка (0..3), 1 = правая (4..7)
        int row = i % 4;
        int bx = 6 + col * (colW + 6);
        int by = gridY + row * rowH;

        bool isSel = (!presetMenuOpen && selectedRow == i);
        Gfx::fillRect(pixels, bx, by, colW, rowH - 4, isSel ? COL_SEL_BG : COL_PANEL);
        Gfx::drawRect(pixels, bx, by, colW, rowH - 4, isSel ? COL_ACCENT : COL_BORDER);

        // Имя параметра и значение
        if (isSel) {
            Gfx::drawText(pixels, bx + 8, by + 10, ">", COL_ACCENT, 1);
        }
        Gfx::drawText(pixels, bx + 20, by + 10, DspEngine::getParamName(paramId), isSel ? 0xFFFFFFFF : COL_TEXT, 1);

        dsp.formatParamValue(paramId, valBuf, sizeof(valBuf));
        Gfx::drawTextRight(pixels, bx + colW - 10, by + 10, valBuf, isSel ? COL_ACCENT : COL_CYAN, 1);

        // Прогресс-бар для непрерывных параметров
        float norm = getNormalizedParam(dsp, paramId);
        int barX = bx + 10;
        int barY = by + 30;
        int barW = colW - 20;
        int barH = 16;

        Gfx::fillRect(pixels, barX, barY, barW, barH, COL_BG);
        Gfx::drawRect(pixels, barX, barY, barW, barH, COL_BORDER);

        if (norm >= 0.0f) {
            int fillW = static_cast<int>(norm * (barW - 4));
            if (fillW > 0) {
                Gfx::fillRect(pixels, barX + 2, barY + 2, fillW, barH - 4, isSel ? COL_ACCENT : COL_ACCENT_DIM);
            }
        } else {
            // Для дискретных селекторов рисуем декоративную штриховку
            Gfx::drawText(pixels, barX + 6, barY + 4, "[ < / > SELECT ]", COL_TEXT_DIM, 1);
        }
    }

    // 4. Нижняя строка подсказок (448..480 px)
    Gfx::fillRect(pixels, 0, 448, SCREEN_W, 32, COL_PANEL);
    Gfx::drawLine(pixels, 0, 448, SCREEN_W, 448, COL_BORDER);
    if (!presetMenuOpen) {
        Gfx::drawText(pixels, 8, 460,
            "[L1/R1]TAB  [X]FRZ  [Y]SRC  [A]RESEED  [SEL]RND  [STA]PRESETS",
            COL_TEXT_DIM, 1);
    } else {
        Gfx::drawText(pixels, 8, 460,
            "[UP/DN]SLOT  [A]LOAD  [X]SAVE  [B/STA]CLOSE  [SEL+STA]EXIT",
            COL_ACCENT, 1);
    }

    // 5. Оверлей меню пресетов (если открыто по START)
    if (presetMenuOpen) {
        int mw = 360;
        int mh = 240;
        int mx = (SCREEN_W - mw) / 2;
        int my = (SCREEN_H - mh) / 2 - 10;

        Gfx::fillRect(pixels, mx, my, mw, mh, 0xFF0E1117);
        Gfx::drawRect(pixels, mx, my, mw, mh, COL_ACCENT);
        Gfx::drawText(pixels, mx + 14, my + 12, ":: PRESET MEMORY (00..99) ::", COL_ACCENT, 1);
        Gfx::drawLine(pixels, mx + 10, my + 26, mx + mw - 10, my + 26, COL_BORDER);

        int startSlot = std::clamp(menuSlotCursor - 4, 0, MAX_PRESETS - 9);
        for (int row = 0; row < 9; ++row) {
            int s = startSlot + row;
            int ry = my + 34 + row * 21;
            bool cur = (s == menuSlotCursor);
            if (cur) {
                Gfx::fillRect(pixels, mx + 12, ry - 2, mw - 24, 18, COL_SEL_BG);
                Gfx::drawRect(pixels, mx + 12, ry - 2, mw - 24, 18, COL_ACCENT);
            }
            const SynthPreset& info = dsp.getPresetInfo(s);
            char line[48];
            std::snprintf(line, sizeof(line), "%s SLOT %02d : %s%s",
                          cur ? ">" : " ",
                          s,
                          info.name,
                          (s == dsp.getCurrentSlot()) ? " [ACTIVE]" : "");
            Gfx::drawText(pixels, mx + 18, ry + 3, line, cur ? 0xFFFFFFFF : COL_TEXT, 1);
        }
    }
}

} // namespace Ui
