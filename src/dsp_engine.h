#pragma once
#include <atomic>
#include <vector>
#include <string>
#include <random>
#include "config.h"
#include "math_engine.h"

struct Grain {
    bool active = false;
    double readPos = 0.0;
    double stepRate = 1.0;
    int age = 0;
    int duration = 4410;
    float panL = 0.707f;
    float panR = 0.707f;
    int shape = 0;
    float normPos = 0.0f;
    float pitchOffset = 0.0f;
};

// Простой стерео State-Variable фильтр (SVF)
struct StereoSVF {
    float ic1eqL = 0.0f, ic2eqL = 0.0f;
    float ic1eqR = 0.0f, ic2eqR = 0.0f;

    void reset() {
        ic1eqL = ic2eqL = ic1eqR = ic2eqR = 0.0f;
    }

    void process(float& inL, float& inR, float cutoffHz, float res, int type, float sampleRate);
};

// Компактный ревербератор Шрёдера с Shimmer-петлёй
class DarkShimmerReverb {
public:
    DarkShimmerReverb();
    void process(float& inL, float& inR, float space, float damp, float shimmer, float mix);
    void clear();

private:
    static constexpr int NUM_COMBS = 4;
    static constexpr int NUM_ALLPASS = 2;

    std::vector<float> combBufL_[NUM_COMBS];
    std::vector<float> combBufR_[NUM_COMBS];
    int combIdxL_[NUM_COMBS] = {0};
    int combIdxR_[NUM_COMBS] = {0};
    float combLpL_[NUM_COMBS] = {0.0f};
    float combLpR_[NUM_COMBS] = {0.0f};

    std::vector<float> apBufL_[NUM_ALLPASS];
    std::vector<float> apBufR_[NUM_ALLPASS];
    int apIdxL_[NUM_ALLPASS] = {0};
    int apIdxR_[NUM_ALLPASS] = {0};

    // Буфер октавного шиммера
    std::vector<float> shimmerBuf_;
    double shimmerRead_ = 0.0;
    int shimmerWrite_ = 0;
    float dcX1_ = 0.0f, dcY1_ = 0.0f;
};

class DspEngine {
public:
    DspEngine();

    // Потокобезопасный доступ к параметрам из UI и Audio-потока
    void setParam(int id, float value);
    float getParam(int id) const;
    void adjustParam(int id, int dir, bool fine = false);

    // Действия пользователя
    void triggerReseed();
    void toggleFreeze();
    void resetAttractor();
    void smartRandomize(int onlyTab = -1); // -1 = все параметры, 0..3 = только вкладка
    void adjustMasterVolume(float delta);
    float getMasterVolume() const { return masterVolume_.load(); }
    void toggleHold() { holdActive_.store(!holdActive_.load()); }
    bool isHoldActive() const { return holdActive_.load(); }

    // Работа с WAV и пресетами
    void scanWavFiles(const std::string& folder = "samples");
    const std::vector<std::string>& getWavNames() const { return wavNames_; }
    std::string getCurrentWavName() const;

    void initDefaultPresets();
    void savePresetsToFile(const std::string& path = "voidmath.dat");
    bool loadPresetsFromFile(const std::string& path = "voidmath.dat");
    void loadPreset(int slot);
    void savePreset(int slot);
    int getCurrentSlot() const { return currentSlot_; }
    const SynthPreset& getPresetInfo(int slot) const;

    // Главный аудио коллбэк для SDL2
    void processAudio(float* outInterleavedStereo, int numFrames);

    // Снимок состояния для отрисовки графики в UI-потоке
    void copyVisualState(VisualState& dst);
    float getCpuLoad() const { return cpuLoad_.load(); }

    // Форматирование имени и значения параметра для UI
    static const char* getParamName(int id);
    void formatParamValue(int id, char* outBuf, size_t bufSize) const;

private:
    std::atomic<float> params_[PARAM_COUNT];
    float smoothParams_[PARAM_COUNT];
    std::atomic<float> masterVolume_{0.80f};
    std::atomic<bool> holdActive_{true};
    std::atomic<bool> reseedRequest_{true};
    std::atomic<float> cpuLoad_{0.0f};

    // Кольцевой буфер гранулятора
    std::vector<float> ringBuf_;
    int writeHead_ = 0;
    float fbSample_ = 0.0f;
    float dcInPrev_ = 0.0f, dcOutPrev_ = 0.0f;

    // Внутренний источник звука (4 дрон-осциллятора + FM)
    double oscPhases_[4] = {0.0, 0.25, 0.5, 0.75};
    double fmModPhase_ = 0.0;
    float noiseLp_ = 0.0f;
    int autoFreezeCounter_ = 0;

    // Загруженные WAV сэмплы
    std::vector<std::string> wavNames_;
    std::vector<std::vector<float>> wavBuffers_;
    double wavPlayPos_ = 0.0;

    // Пул гранул и спавнер
    Grain grains_[MAX_GRAINS];
    double spawnAccum_ = 0.0;

    // Математика и эффекты
    MathEngine math_;
    StereoSVF filter_;
    DarkShimmerReverb reverb_;
    float limiterEnv_ = 0.0f;

    // Генератор случайных чисел и пресеты
    std::mt19937 rng_;
    SynthPreset presets_[MAX_PRESETS];
    int currentSlot_ = 0;

    // Буфер визуализации
    VisualState vis_;
    int visDownsampleCounter_ = 0;

    float generateSourceSample(float rootMidi, int chordType, int srcType, int wavIdx);
    void spawnGrain(float posMod, float pitchMod, float panMod, float densMod);
    float readRingInterpolated(double pos, int activeLen) const;
    static float computeWindow(float phase, int shape);
};
