#pragma once
#include <cstdint>
#include <cstring>

// Разрешение экрана Anbernic RG35XX Plus
constexpr int SCREEN_W = 640;
constexpr int SCREEN_H = 480;

// Аудио параметры
constexpr int SAMPLE_RATE = 44100;
constexpr int AUDIO_BUFFER_SIZE = 1024;
constexpr int MAX_GRAINS = 64;
constexpr int MAX_GRAIN_BUF_SEC = 8;
constexpr int GRAIN_BUF_LEN = SAMPLE_RATE * MAX_GRAIN_BUF_SEC;
constexpr int MAX_PRESETS = 100;

// Коды кнопок SDL_Joystick для Anbernic RG35XX Plus (Knulli)
enum RgButtons {
    JOY_VOL_DOWN = 1,
    JOY_VOL_UP   = 2,
    JOY_A        = 3,
    JOY_B        = 4,
    JOY_Y        = 5,
    JOY_X        = 6,
    JOY_L1       = 7,
    JOY_R1       = 8,
    JOY_SELECT   = 9,
    JOY_START    = 10,
    JOY_MENU     = 11,
    JOY_L2       = 13,
    JOY_R2       = 14
};

// Вкладки интерфейса (4 страницы по 8 параметров)
enum UiTab {
    TAB_MAIN = 0,
    TAB_MATH = 1,
    TAB_SRC  = 2,
    TAB_FX   = 3,
    TAB_COUNT = 4
};

// Индексы всех 32 параметров (по 8 на вкладку)
enum ParamId {
    // TAB 0: MAIN (Гранулярный движок)
    P_POS = 0,      // 0..1 (Позиция в буфере)
    P_SPREAD,       // 0..1 (Разброс позиции)
    P_SIZE,         // 10..500 мс (Длина гранулы)
    P_DENS,         // 1..64 (Количество одновременных гранул)
    P_PITCH,        // -24..+24 полутонов
    P_DETUNE,       // 0..100 центов
    P_SHAPE,        // 0: Hann, 1: Tukey, 2: Triangle
    P_REV_PROB,     // 0..1 (Вероятность реверса гранулы)

    // TAB 1: MATH (Аттракторы и матрица модуляции)
    P_MODEL,        // 0: Aizawa, 1: Lorenz, 2: Rossler, 3: Thomas
    P_SPEED,        // 0.05..2.0 (Скорость интеграции dt)
    P_CHAOS_A,      // 0..1 (Параметр А аттрактора)
    P_CHAOS_B,      // 0..1 (Параметр B аттрактора)
    P_MAP_X,        // 0: OFF, 1: POS, 2: PITCH, 3: DENS, 4: CUTOFF, 5: PAN
    P_MAP_Y,        // 0: OFF, 1: POS, 2: PITCH, 3: DENS, 4: CUTOFF, 5: PAN
    P_MAP_Z,        // 0: OFF, 1: POS, 2: PITCH, 3: DENS, 4: CUTOFF, 5: PAN
    P_SCALE,        // 0: CHROM, 1: DORIAN, 2: LYDIAN, 3: MIN_PENT, 4: FIFTHS, 5: PHRYGIAN

    // TAB 2: SRC (Источник звука и запись в буфер)
    P_SOURCE,       // 0: DRONE_OSC, 1: FM_DARK, 2: SUB_NOISE, 3: WAV_FILE
    P_ROOT,         // 24..60 MIDI note (C1..C4)
    P_CHORD,        // 0: UNISON, 1: FIFTHS, 2: OCTAVES, 3: SUS4, 4: MIN9
    P_FBACK,        // 0..0.85 (Обратная связь в буфер)
    P_REC_LEN,      // 1..8 сек (Активная длина кольцевого буфера)
    P_FREEZE,       // 0: LIVE, 1: FREEZE
    P_AUTO_FRZ,     // 0: OFF, 1..8 сек (Периодическое авто-обновление)
    P_WAV_IDX,      // Индекс WAV-файла из папки samples/

    // TAB 3: FX (Фильтр, пространство и мастер)
    P_FLT_TYPE,     // 0: LP24, 1: BP12, 2: HP24
    P_CUTOFF,       // 40..16000 Гц
    P_RES,          // 0..0.90
    P_STEREO,       // 0..1 (Ширина панорамы гранул)
    P_SHIMMER,      // 0..1 (Октавный шиммер в ревербе)
    P_SPACE,        // 0..1 (Размер комнаты)
    P_DAMP,         // 0..1 (Затухание ВЧ в хвосте)
    P_MIX,          // 0..1 (Dry/Wet ревербератора)

    PARAM_COUNT = 32
};

struct SynthPreset {
    char name[16];
    float values[PARAM_COUNT];
};

struct VisualState {
    // Кольцевой буфер для отрисовки 3D-орбиты аттрактора
    static constexpr int TRAIL_LEN = 128;
    float trailX[TRAIL_LEN];
    float trailY[TRAIL_LEN];
    float trailZ[TRAIL_LEN];
    int trailHead = 0;

    // Нормализованные выходы осей (-1..+1) для индикаторов
    float curX = 0.0f;
    float curY = 0.0f;
    float curZ = 0.0f;

    // Позиции активных гранул для отрисовки облака
    struct GrainVis {
        bool active;
        float pos;    // 0..1 в буфере
        float pitch;  // смещение по Y
        float env;    // текущая яркость 0..1
    } grains[MAX_GRAINS];

    // Мини-вейвформа кольцевого буфера (256 точек)
    float waveform[256];
    float peakLevel = 0.0f;
    bool clipping = false;
};
