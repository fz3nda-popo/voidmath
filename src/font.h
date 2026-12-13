#pragma once
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include "config.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Glyph5x7 {
    char c;
    uint8_t cols[5];
};

// Тонкий пиксельный шрифт 5x7 из NoiseBrick
static const Glyph5x7 FONT_5X7[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}}, {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'.', {0x00,0x60,0x60,0x00,0x00}}, {':', {0x00,0x36,0x36,0x00,0x00}},
    {'/', {0x20,0x10,0x08,0x04,0x02}}, {'%', {0x62,0x64,0x08,0x13,0x23}},
    {'+', {0x08,0x08,0x3E,0x08,0x08}}, {'=', {0x14,0x14,0x14,0x14,0x14}},
    {'!', {0x00,0x00,0x5F,0x00,0x00}}, {'*', {0x14,0x08,0x3E,0x08,0x14}},
    {'#', {0x14,0x7F,0x14,0x7F,0x14}}, {'(', {0x00,0x1C,0x22,0x41,0x00}},
    {')', {0x00,0x41,0x22,0x1C,0x00}}, {'[', {0x00,0x7F,0x41,0x41,0x00}},
    {']', {0x00,0x41,0x41,0x7F,0x00}}, {'<', {0x08,0x14,0x22,0x41,0x00}},
    {'>', {0x00,0x41,0x22,0x14,0x08}}, {'_', {0x40,0x40,0x40,0x40,0x40}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}}, {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}}, {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}}, {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}}, {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}}, {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}}, {'B', {0x7F,0x49,0x49,0x49,0x36}},
    {'C', {0x3E,0x41,0x41,0x41,0x22}}, {'D', {0x7F,0x41,0x41,0x22,0x1C}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}}, {'F', {0x7F,0x09,0x09,0x09,0x01}},
    {'G', {0x3E,0x41,0x49,0x49,0x7A}}, {'H', {0x7F,0x08,0x08,0x08,0x7F}},
    {'I', {0x00,0x41,0x7F,0x41,0x00}}, {'J', {0x20,0x40,0x41,0x3F,0x01}},
    {'K', {0x7F,0x08,0x14,0x22,0x41}}, {'L', {0x7F,0x40,0x40,0x40,0x40}},
    {'M', {0x7F,0x02,0x0C,0x02,0x7F}}, {'N', {0x7F,0x04,0x08,0x10,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}}, {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'Q', {0x3E,0x41,0x51,0x21,0x5E}}, {'R', {0x7F,0x09,0x19,0x29,0x46}},
    {'S', {0x46,0x49,0x49,0x49,0x31}}, {'T', {0x01,0x01,0x7F,0x01,0x01}},
    {'U', {0x3F,0x40,0x40,0x40,0x3F}}, {'V', {0x1F,0x20,0x40,0x20,0x1F}},
    {'W', {0x3F,0x40,0x38,0x40,0x3F}}, {'X', {0x63,0x14,0x08,0x14,0x63}},
    {'Y', {0x07,0x08,0x70,0x08,0x07}}, {'Z', {0x61,0x51,0x49,0x45,0x43}}
};

namespace Gfx {

inline void putPixel(uint32_t* buf, int x, int y, uint32_t col) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) {
        buf[y * SCREEN_W + x] = col;
    }
}

inline void fillRect(uint32_t* buf, int x, int y, int w, int h, uint32_t col) {
    int x0 = std::max(0, x);
    int y0 = std::max(0, y);
    int x1 = std::min(SCREEN_W, x + w);
    int y1 = std::min(SCREEN_H, y + h);
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = buf + py * SCREEN_W;
        for (int px = x0; px < x1; ++px) {
            row[px] = col;
        }
    }
}

inline void drawRect(uint32_t* buf, int x, int y, int w, int h, uint32_t col) {
    fillRect(buf, x, y, w, 1, col);
    fillRect(buf, x, y + h - 1, w, 1, col);
    fillRect(buf, x, y, 1, h, col);
    fillRect(buf, x + w - 1, y, 1, h, col);
}

inline void drawLine(uint32_t* buf, int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    while (true) {
        putPixel(buf, x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

inline void drawCircle(uint32_t* buf, int cx, int cy, int r, uint32_t col) {
    int x = r, y = 0, err = 0;
    while (x >= y) {
        putPixel(buf, cx + x, cy + y, col);
        putPixel(buf, cx + y, cy + x, col);
        putPixel(buf, cx - y, cy + x, col);
        putPixel(buf, cx - x, cy + y, col);
        putPixel(buf, cx - x, cy - y, col);
        putPixel(buf, cx - y, cy - x, col);
        putPixel(buf, cx + y, cy - x, col);
        putPixel(buf, cx + x, cy - y, col);
        y += 1;
        err += 1 + 2 * y;
        if (2 * (err - x) + 1 > 0) {
            x -= 1;
            err += 1 - 2 * x;
        }
    }
}

inline void drawArc(uint32_t* buf, int cx, int cy, int r, float startDeg, float endDeg, uint32_t col, int thickness = 2) {
    float step = 2.0f;
    for (float deg = startDeg; deg <= endDeg; deg += step) {
        float rad = deg * static_cast<float>(M_PI) / 180.0f;
        for (int t = 0; t < thickness; ++t) {
            int px = cx + static_cast<int>(std::cos(rad) * (r - t));
            int py = cy + static_cast<int>(std::sin(rad) * (r - t));
            putPixel(buf, px, py, col);
        }
    }
}

inline void drawChar(uint32_t* buf, int x, int y, char c, uint32_t col, int scale = 1) {
    if (c >= 'a' && c <= 'z') c -= 32;
    const uint8_t* cols = nullptr;
    for (const auto& g : FONT_5X7) {
        if (g.c == c) {
            cols = g.cols;
            break;
        }
    }
    if (!cols) return;
    for (int i = 0; i < 5; ++i) {
        for (int j = 0; j < 7; ++j) {
            if (cols[i] & (1 << j)) {
                if (scale == 1) {
                    putPixel(buf, x + i, y + j, col);
                } else {
                    fillRect(buf, x + i * scale, y + j * scale, scale, scale, col);
                }
            }
        }
    }
}

inline void drawText(uint32_t* buf, int x, int y, const char* str, uint32_t col, int scale = 1) {
    int len = static_cast<int>(std::strlen(str));
    for (int i = 0; i < len; ++i) {
        drawChar(buf, x + i * (6 * scale), y, str[i], col, scale);
    }
}

inline void drawTextCentered(uint32_t* buf, int cx, int y, const char* str, uint32_t col, int scale = 1) {
    int len = static_cast<int>(std::strlen(str));
    if (len == 0) return;
    int totalW = len * (6 * scale) - scale;
    int startX = cx - totalW / 2;
    drawText(buf, startX, y, str, col, scale);
}

inline void drawTextRight(uint32_t* buf, int rightX, int y, const char* str, uint32_t col, int scale = 1) {
    int len = static_cast<int>(std::strlen(str));
    if (len == 0) return;
    int totalW = len * (6 * scale) - scale;
    drawText(buf, rightX - totalW, y, str, col, scale);
}

// Отрисовка крутилки в стиле NoiseBrick
inline void drawKnob(uint32_t* buf, int cx, int cy, float normVal, const char* label, const char* valText,
                     uint32_t accentCol, uint32_t bgArcCol, uint32_t textCol, uint32_t focusCol,
                     bool selected) {
    int radius = 20;
    normVal = std::clamp(normVal, 0.0f, 1.0f);

    if (selected) {
        drawRect(buf, cx - 36, cy - 33, 72, 72, focusCol);
    }

    drawArc(buf, cx, cy, radius, 135.0f, 405.0f, bgArcCol, 3);
    float valAngle = 135.0f + normVal * 270.0f;
    if (normVal > 0.01f) {
        drawArc(buf, cx, cy, radius, 135.0f, valAngle, accentCol, 3);
    }

    drawCircle(buf, cx, cy, radius - 5, 0xFF1D1F23);
    float rad = valAngle * static_cast<float>(M_PI) / 180.0f;
    int x1 = cx + static_cast<int>(std::cos(rad) * 4);
    int y1 = cy + static_cast<int>(std::sin(rad) * 4);
    int x2 = cx + static_cast<int>(std::cos(rad) * (radius - 6));
    int y2 = cy + static_cast<int>(std::sin(rad) * (radius - 6));
    drawLine(buf, x1, y1, x2, y2, selected ? focusCol : accentCol);

    drawTextCentered(buf, cx, cy - 30, label, selected ? focusCol : 0xFF8A909A, 1);
    drawTextCentered(buf, cx, cy + 25, valText, selected ? 0xFFE6E8EE : textCol, 1);
}

// Отрисовка дискретного селектора (для параметров без крутилки, например WAV или режимы)
inline void drawSelectorBox(uint32_t* buf, int cx, int cy, const char* label, const char* valText,
                            uint32_t accentCol, uint32_t bgCol, uint32_t borderCol, uint32_t focusCol,
                            bool selected) {
    if (selected) {
        drawRect(buf, cx - 36, cy - 33, 72, 72, focusCol);
    }
    drawTextCentered(buf, cx, cy - 30, label, selected ? focusCol : 0xFF8A909A, 1);

    int bx = cx - 32;
    int by = cy - 12;
    int bw = 64;
    int bh = 26;
    fillRect(buf, bx, by, bw, bh, bgCol);
    drawRect(buf, bx, by, bw, bh, selected ? focusCol : borderCol);
    drawTextCentered(buf, cx, by + 9, valText, selected ? 0xFFE6E8EE : accentCol, 1);
    drawTextCentered(buf, cx, cy + 25, "L1 / R1", 0xFF686D76, 1);
}

} // namespace Gfx
