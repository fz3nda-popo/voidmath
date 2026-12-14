#pragma once
#include <cstdio>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "config.h"
#include "font.h"
#include "dsp_engine.h"

namespace Ui {

// Палитра ORION N5 из NoiseBrick (ARGB8888)
constexpr uint32_t COL_BG         = 0xFF151618; // Тёмно-серый графит (фон)
constexpr uint32_t COL_PANEL      = 0xFF1E2024; // Фон панелей и окон
constexpr uint32_t COL_GRID       = 0xFF363940; // Линии и обводки 1 px
constexpr uint32_t COL_TEXT_MAIN  = 0xFFC4C8CE; // Основной светло-серый текст
constexpr uint32_t COL_TEXT_DIM   = 0xFF686D76; // Второстепенный текст
constexpr uint32_t COL_TITLE      = 0xFF9EA3AC; // Заголовок
constexpr uint32_t COL_ORANGE     = 0xFFF26430; // Фирменный оранжевый акцент
constexpr uint32_t COL_ORANGE_DIM = 0xFFBA5832; // Приглушённый оранжевый
constexpr uint32_t COL_BG_ARC     = 0xFF151618; // Фоновая дуга крутилки
constexpr uint32_t COL_MINT       = 0xFF7EA88E; // Бледно-мятный (фокус и графики)
constexpr uint32_t COL_MINT_DARK  = 0xFF283830; // Тёмно-мятная заливка зоны SPREAD
constexpr uint32_t COL_WARN       = 0xFFF26430; // Индикатор FREEZE / CLIP

inline float getKnobNormalized(const DspEngine& dsp, int id) {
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
            return -1.0f;
    }
}

inline void formatShortKnobValue(const DspEngine& dsp, int id, char* out, size_t sz) {
    float v = dsp.getParam(id);
    switch (id) {
        case P_POS: case P_SPREAD: case P_REV_PROB:
        case P_CHAOS_A: case P_CHAOS_B: case P_FBACK:
        case P_STEREO: case P_SHIMMER: case P_SPACE:
        case P_DAMP: case P_MIX:
            std::snprintf(out, sz, "%d%%", (int)(v * 100.0f + 0.5f));
            break;
        case P_RES:
            std::snprintf(out, sz, "%d%%", (int)((v / 0.90f) * 100.0f + 0.5f));
            break;
        case P_SIZE:
            std::snprintf(out, sz, "%dMS", (int)(v + 0.5f));
            break;
        case P_DENS:
            std::snprintf(out, sz, "%dGR", (int)(v + 0.5f));
            break;
        case P_PITCH:
            std::snprintf(out, sz, "%+.1f", v);
            break;
        case P_DETUNE:
            std::snprintf(out, sz, "%dCT", (int)(v + 0.5f));
            break;
        case P_SHAPE: {
            static const char* s[3] = {"HANN", "TUKEY", "TRI"};
            std::snprintf(out, sz, "%s", s[std::clamp((int)v, 0, 2)]);
            break;
        }
        case P_MODEL: {
            static const char* m[4] = {"AIZAWA", "LORENZ", "ROSSLER", "THOMAS"};
            std::snprintf(out, sz, "%s", m[std::clamp((int)v, 0, 3)]);
            break;
        }
        case P_SPEED:
            std::snprintf(out, sz, "%.2fX", v);
            break;
        case P_MAP_X: case P_MAP_Y: case P_MAP_Z: {
            static const char* d[6] = {"OFF", "POS", "PITCH", "DENS", "CUTOFF", "PAN"};
            std::snprintf(out, sz, "%s", d[std::clamp((int)v, 0, 5)]);
            break;
        }
        case P_SCALE: {
            static const char* sc[6] = {"CHROM", "DORIAN", "LYDIAN", "PENTA", "FIFTHS", "PHRYG"};
            std::snprintf(out, sz, "%s", sc[std::clamp((int)v, 0, 5)]);
            break;
        }
        case P_SOURCE: {
            static const char* sr[4] = {"DRONE", "FM DARK", "NOISE", "WAV"};
            std::snprintf(out, sz, "%s", sr[std::clamp((int)v, 0, 3)]);
            break;
        }
        case P_ROOT: {
            static const char* notes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            int midi = (int)std::round(v);
            int oct = (midi / 12) - 1;
            std::snprintf(out, sz, "%s%d", notes[midi % 12], oct);
            break;
        }
        case P_CHORD: {
            static const char* ch[5] = {"UNISON", "FIFTHS", "OCTAVE", "SUS4", "MIN9"};
            std::snprintf(out, sz, "%s", ch[std::clamp((int)v, 0, 4)]);
            break;
        }
        case P_REC_LEN:
            std::snprintf(out, sz, "%d.0S", (int)(v + 0.5f));
            break;
        case P_FREEZE:
            std::snprintf(out, sz, "%s", v > 0.5f ? "FROZEN" : "LIVE");
            break;
        case P_AUTO_FRZ:
            if (v < 0.5f) std::snprintf(out, sz, "OFF");
            else std::snprintf(out, sz, "%dS", (int)(v + 0.5f));
            break;
        case P_WAV_IDX:
            if (dsp.getWavList().empty()) std::snprintf(out, sz, "NONE");
            else std::snprintf(out, sz, "WAV #%02d", (int)v + 1);
            break;
        case P_FLT_TYPE: {
            static const char* ft[3] = {"LP24", "BP12", "HP24"};
            std::snprintf(out, sz, "%s", ft[std::clamp((int)v, 0, 2)]);
            break;
        }
        case P_CUTOFF:
            if (v >= 1000.0f) std::snprintf(out, sz, "%.1fKHZ", v / 1000.0f);
            else std::snprintf(out, sz, "%dHZ", (int)(v + 0.5f));
            break;
        default:
            std::snprintf(out, sz, "%.2f", v);
            break;
    }
}

inline void renderWaveformBox(uint32_t* pixels, int x, int y, int w, int h, const DspEngine& dsp, const VisualState& vis) {
    Gfx::fillRect(pixels, x, y, w, h, COL_PANEL);
    Gfx::drawRect(pixels, x, y, w, h, COL_GRID);

    int innerX = x + 4;
    int innerY = y + 4;
    int innerW = w - 8;
    int innerH = h - 8;
    int midY = innerY + innerH / 2;

    float pos = dsp.getParam(P_POS);
    float spread = dsp.getParam(P_SPREAD);
    int posPx = innerX + (int)(pos * innerW);
    int sprHalfPx = (int)(spread * innerW * 0.5f);
    int sprLeft = std::max(innerX, posPx - sprHalfPx);
    int sprRight = std::min(innerX + innerW, posPx + sprHalfPx);
    if (sprRight > sprLeft) {
        Gfx::fillRect(pixels, sprLeft, innerY, sprRight - sprLeft, innerH, COL_MINT_DARK);
    }

    Gfx::drawLine(pixels, innerX, midY, innerX + innerW, midY, COL_GRID);

    int prevX = innerX;
    int prevY = midY;
    for (int i = 0; i < 256; ++i) {
        int px = innerX + (i * innerW) / 255;
        float sample = std::clamp(vis.waveform[i], -1.0f, 1.0f);
        int py = midY - (int)(sample * (innerH * 0.44f));
        if (i > 0) {
            Gfx::drawLine(pixels, prevX, prevY, px, py, COL_MINT);
        }
        prevX = px;
        prevY = py;
    }

    Gfx::drawLine(pixels, posPx, innerY, posPx, innerY + innerH - 1, COL_ORANGE);

    for (int i = 0; i < MAX_GRAINS; ++i) {
        if (!vis.grains[i].active) continue;
        int gx = innerX + (int)(vis.grains[i].pos * innerW);
        int gy = midY - (int)(vis.grains[i].pitch * (innerH * 0.42f));
        gy = std::clamp(gy, innerY + 2, innerY + innerH - 3);
        uint32_t gCol = (vis.grains[i].env > 0.65f) ? COL_ORANGE : COL_TEXT_MAIN;
        Gfx::fillRect(pixels, gx - 1, gy - 1, 2, 2, gCol);
    }

    Gfx::drawText(pixels, x + 7, y + 6, "SAMPLE BUFFER // GRAINS", COL_TEXT_DIM, 1);

    if ((int)dsp.getParam(P_SOURCE) == 3) {
        std::string wname = dsp.getCurrentWavName();
        if (wname.size() > 24) wname = wname.substr(0, 24);
        Gfx::drawTextRight(pixels, x + w - 7, y + 6, wname.c_str(), COL_MINT, 1);
    }
}

inline void renderAttractorBox(uint32_t* pixels, int x, int y, int w, int h, const DspEngine& dsp, const VisualState& vis, float rotAngle) {
    Gfx::fillRect(pixels, x, y, w, h, COL_PANEL);
    Gfx::drawRect(pixels, x, y, w, h, COL_GRID);

    int cx = x + w / 2;
    int cy = y + h / 2 + 4;
    Gfx::drawLine(pixels, x + 4, cy, x + w - 5, cy, 0xFF24272D);
    Gfx::drawLine(pixels, cx, y + 4, cx, y + h - 5, 0xFF24272D);

    float scale = (float)std::min(w, h - 14) * 0.45f;
    float cosA = std::cos(rotAngle);
    float sinA = std::sin(rotAngle);

    int prevPx = -1, prevPy = -1;
    for (int i = 0; i < VisualState::TRAIL_LEN; ++i) {
        int idx = (vis.trailHead + i) % VisualState::TRAIL_LEN;
        float tx = vis.trailX[idx];
        float ty = vis.trailY[idx];
        float tz = vis.trailZ[idx];

        float rx = tx * cosA - ty * sinA;
        float rz = tz;

        int px = cx + (int)(rx * scale);
        int py = cy - (int)(rz * scale);
        px = std::clamp(px, x + 4, x + w - 5);
        py = std::clamp(py, y + 14, y + h - 5);

        uint32_t col = (i > VisualState::TRAIL_LEN - 28) ? COL_MINT : 0xFF42544C;
        if (prevPx >= 0) {
            Gfx::drawLine(pixels, prevPx, prevPy, px, py, col);
        }
        prevPx = px;
        prevPy = py;
    }

    if (prevPx >= 0) {
        Gfx::fillRect(pixels, prevPx - 1, prevPy - 1, 3, 3, COL_ORANGE);
    }

    static const char* modelTitles[4] = {"AIZAWA", "LORENZ", "ROSSLER", "THOMAS"};
    int m = std::clamp((int)dsp.getParam(P_MODEL), 0, 3);
    Gfx::drawText(pixels, x + 7, y + 6, modelTitles[m], COL_TEXT_DIM, 1);
}
inline void renderMainUi(
    uint32_t* pixels,
    const DspEngine& dsp,
    const VisualState& vis,
    int activePage,
    int navArea,
    int selectedCell,
    bool presetMenuOpen,
    int menuSlotCursor,
    bool wavBrowserOpen,
    int wavCursor,
    int targetFps,
    float animPhase
) {
    Gfx::fillRect(pixels, 0, 0, SCREEN_W, SCREEN_H, COL_BG);

    // 1. ВЕРХНЯЯ СТРОКА ТЕЛЕМЕТРИИ (y = 6..14)
    Gfx::drawText(pixels, 10, 6, "VOIDMATH // V1", COL_TITLE, 1);

    char topMid[80];
    std::snprintf(topMid, sizeof(topMid), "VOL %d%%  CPU %.0f%%  %dFPS",
                  (int)(dsp.getMasterVolume() * 100.0f + 0.5f),
                  dsp.getCpuLoad(),
                  targetFps);
    Gfx::drawText(pixels, 114, 6, topMid, COL_TEXT_MAIN, 1);

    bool frozen = (dsp.getParam(P_FREEZE) > 0.5f);
    bool morphing = dsp.isMorphing();
    if (morphing) {
        Gfx::drawText(pixels, 302, 6, "[MORPH]", COL_ORANGE, 1);
    } else {
        Gfx::drawText(pixels, 302, 6, frozen ? "[FREEZE]" : "[LIVE]", frozen ? COL_ORANGE : COL_MINT, 1);
    }

    int curSlot = dsp.getCurrentSlot();
    const SynthPreset& curPst = dsp.getPresetInfo(curSlot);
    char slotBuf[32];
    std::snprintf(slotBuf, sizeof(slotBuf), "SLOT P%02d%s", curSlot, curPst.isUserSaved ? "*" : "");
    Gfx::drawText(pixels, 372, 6, slotBuf, COL_TEXT_MAIN, 1);

    Gfx::drawTextRight(pixels, SCREEN_W - 10, 6, "[X]FRZ [Y]RND [STA]MEM", COL_TEXT_DIM, 1);

    // 2. ДВА ОКНА ВИЗУАЛИЗАЦИИ ВО ВСЮ ШИРИНУ (y = 18..122, рамки 1px)
    renderWaveformBox(pixels, 10, 18, 404, 104, dsp, vis);
    renderAttractorBox(pixels, 420, 18, 210, 104, dsp, vis, animPhase);

    // 3. ПОЛОСА ВКЛАДОК ПОД ОКНАМИ ВИЗУАЛИЗАЦИИ (y = 128..146)
    const char* pageTitles[2] = {
        "1: GRAIN ENGINE + MATH ATTRACTOR (16)",
        "2: SOURCE + BUFFER + FILTER + REVERB (16)"
    };
    int tabW = 307;
    bool anyModal = (presetMenuOpen || wavBrowserOpen);
    for (int p = 0; p < 2; ++p) {
        int tx = 10 + p * (tabW + 6);
        int ty = 128;
        int th = 18;
        bool isCurrent = (activePage == p);
        bool isTabFocused = (!anyModal && navArea == 0 && activePage == p);

        uint32_t bg = isCurrent ? COL_PANEL : COL_BG;
        uint32_t border = isTabFocused ? COL_MINT : (isCurrent ? COL_ORANGE : COL_GRID);
        uint32_t txtCol = isTabFocused ? COL_MINT : (isCurrent ? COL_ORANGE : COL_TEXT_DIM);

        Gfx::fillRect(pixels, tx, ty, tabW, th, bg);
        Gfx::drawRect(pixels, tx, ty, tabW, th, border);
        Gfx::drawTextCentered(pixels, tx + tabW / 2, ty + 6, pageTitles[p], txtCol, 1);
    }

    // 4. ГЛАВНАЯ ПАНЕЛЬ ПАРАМЕТРОВ С ВЕРТИКАЛЬНОЙ ЦЕНТРОВКОЙ КРУТИЛОК (y = 152..458)
    int panelX = 10;
    int panelY = 152;
    int panelW = SCREEN_W - 20;
    int panelH = 306;
    Gfx::fillRect(pixels, panelX, panelY, panelW, panelH, COL_PANEL);
    Gfx::drawRect(pixels, panelX, panelY, panelW, panelH, COL_GRID);

    int midPanelY = panelY + panelH / 2;
    Gfx::drawLine(pixels, panelX + 6, midPanelY, panelX + panelW - 7, midPanelY, COL_GRID);

    if (activePage == 0) {
        Gfx::drawText(pixels, panelX + 8, panelY + 5, "GRAIN PARAMETERS", COL_TEXT_DIM, 1);
        Gfx::drawText(pixels, panelX + 8, midPanelY + 5, "CHAOS ATTRACTOR & MOD MATRIX", COL_TEXT_DIM, 1);
    } else {
        Gfx::drawText(pixels, panelX + 8, panelY + 5, "SOUND SOURCE & RING BUFFER", COL_TEXT_DIM, 1);
        Gfx::drawText(pixels, panelX + 8, midPanelY + 5, "FILTER & DARK SHIMMER REVERB", COL_TEXT_DIM, 1);
    }

    float cellW = (float)(panelW - 12) / 8.0f;
    char valText[24];

    for (int i = 0; i < 16; ++i) {
        int paramId = activePage * 16 + i;
        int row = i / 8;
        int col = i % 8;

        int cx = panelX + 6 + (int)((col + 0.5f) * cellW);
        int cy = (row == 0) ? (panelY + 77) : (midPanelY + 77);

        bool isSel = (!anyModal && navArea == 1 && selectedCell == i);
        float norm = getKnobNormalized(dsp, paramId);
        formatShortKnobValue(dsp, paramId, valText, sizeof(valText));

        uint32_t accent = (row == 0) ? COL_ORANGE : COL_ORANGE_DIM;

        if (norm >= 0.0f) {
            Gfx::drawKnob(
                pixels, cx, cy, norm,
                DspEngine::getParamName(paramId),
                valText,
                accent, COL_BG_ARC, COL_TEXT_MAIN, COL_MINT,
                isSel
            );
        } else {
            Gfx::drawSelectorBox(
                pixels, cx, cy,
                DspEngine::getParamName(paramId),
                valText,
                accent, COL_BG, COL_GRID, COL_MINT,
                isSel
            );
        }
    }

    // 5. НИЖНЯЯ СТРОКА ПОДСКАЗОК (y = 465)
    if (wavBrowserOpen) {
        Gfx::drawTextCentered(pixels, SCREEN_W / 2, 465,
            "DPAD:SELECT WAV   A:LOAD SAMPLE   X:RESCAN FOLDER   B:CLOSE",
            COL_MINT, 1);
    } else if (presetMenuOpen) {
        Gfx::drawTextCentered(pixels, SCREEN_W / 2, 465,
            "DPAD:SELECT SLOT   A:LOAD   X:SAVE (*)   B/START:CLOSE   SEL+START:EXIT",
            COL_MINT, 1);
    } else if (activePage == 1 && navArea == 1 && selectedCell == 7) {
        Gfx::drawTextCentered(pixels, SCREEN_W / 2, 465,
            "PRESS [A] TO OPEN WAV BROWSER (samples/)   L1/R1:NEXT WAV",
            COL_MINT, 1);
    } else {
        Gfx::drawTextCentered(pixels, SCREEN_W / 2, 465,
            "DPAD:NAV  L1/R1:VAL  SEL+L2/R2:FPS  SEL+X:WAV  X:FRZ  Y:RND(3S)",
            COL_TEXT_DIM, 1);
    }

    // 6. МОДАЛЬНОЕ ОКНО ПАМЯТИ ПРЕСЕТОВ (00..99) СО ЗВЁЗДОЧКОЙ (*)
    if (presetMenuOpen) {
        int mw = 370;
        int mh = 238;
        int mx = (SCREEN_W - mw) / 2;
        int my = (SCREEN_H - mh) / 2;

        Gfx::fillRect(pixels, mx, my, mw, mh, COL_BG);
        Gfx::drawRect(pixels, mx, my, mw, mh, COL_MINT);
        Gfx::fillRect(pixels, mx, my, mw, 18, COL_ORANGE);
        Gfx::drawTextCentered(pixels, SCREEN_W / 2, my + 5, "PRESET MEMORY SLOTS (00..99)", 0xFF111215, 1);

        int startSlot = std::clamp(menuSlotCursor - 4, 0, MAX_PRESETS - 9);
        for (int row = 0; row < 9; ++row) {
            int s = startSlot + row;
            int ry = my + 26 + row * 22;
            bool cur = (s == menuSlotCursor);
            if (cur) {
                Gfx::fillRect(pixels, mx + 12, ry - 2, mw - 24, 18, COL_PANEL);
                Gfx::drawRect(pixels, mx + 12, ry - 2, mw - 24, 18, COL_MINT);
            }
            const SynthPreset& info = dsp.getPresetInfo(s);
            char line[56];
            std::snprintf(line, sizeof(line), "%s P%02d : %s%s%s",
                          cur ? ">" : " ",
                          s,
                          info.name,
                          info.isUserSaved ? "*" : "",
                          (s == dsp.getCurrentSlot()) ? " [ACTIVE]" : "");
            Gfx::drawText(pixels, mx + 18, ry + 3, line, cur ? COL_MINT : COL_TEXT_MAIN, 1);
        }
    }

    // 7. ВСПЛЫВАЮЩИЙ БРАУЗЕР WAV-ФАЙЛОВ (samples/)
    if (wavBrowserOpen) {
        int mw = 420;
        int mh = 248;
        int mx = (SCREEN_W - mw) / 2;
        int my = (SCREEN_H - mh) / 2;

        Gfx::fillRect(pixels, mx, my, mw, mh, COL_BG);
        Gfx::drawRect(pixels, mx, my, mw, mh, COL_MINT);
        Gfx::fillRect(pixels, mx, my, mw, 18, COL_MINT);
        Gfx::drawTextCentered(pixels, SCREEN_W / 2, my + 5, "WAV SAMPLE BROWSER (samples/)", 0xFF111215, 1);

        const auto& wList = dsp.getWavList();
        if (wList.empty()) {
            Gfx::drawTextCentered(pixels, SCREEN_W / 2, my + 100,
                "NO 16-BIT WAV FILES FOUND IN samples/", COL_ORANGE, 1);
            Gfx::drawTextCentered(pixels, SCREEN_W / 2, my + 120,
                "COPY .WAV FILES TO Voidmath/samples/ AND PRESS [X]", COL_TEXT_DIM, 1);
        } else {
            int total = (int)wList.size();
            int curIdx = std::clamp(wavCursor, 0, total - 1);
            int maxRows = 9;
            int startIdx = (total <= maxRows) ? 0 : std::clamp(curIdx - 4, 0, total - maxRows);

            for (int row = 0; row < maxRows && (startIdx + row) < total; ++row) {
                int idx = startIdx + row;
                int ry = my + 26 + row * 22;
                bool cur = (idx == curIdx);
                if (cur) {
                    Gfx::fillRect(pixels, mx + 12, ry - 2, mw - 24, 18, COL_PANEL);
                    Gfx::drawRect(pixels, mx + 12, ry - 2, mw - 24, 18, COL_MINT);
                }

                std::string shortName = wList[idx].name;
                if (shortName.size() > 30) shortName = shortName.substr(0, 30);

                char line[64];
                std::snprintf(line, sizeof(line), "%s %02d: %-30s [%.1fS]",
                              cur ? ">" : " ",
                              idx + 1,
                              shortName.c_str(),
                              wList[idx].durationSec);
                Gfx::drawText(pixels, mx + 16, ry + 3, line, cur ? COL_MINT : COL_TEXT_MAIN, 1);
            }
        }
    }
}

} // namespace Ui
