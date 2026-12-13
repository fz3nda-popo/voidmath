#include "dsp_engine.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <dirent.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// StereoSVF (State-Variable Filter)
// ============================================================================
void StereoSVF::process(float& inL, float& inR, float cutoffHz, float res, int type, float sampleRate) {
    float fc = std::clamp(cutoffHz, 30.0f, sampleRate * 0.45f);
    float q = std::clamp(res, 0.0f, 0.92f);
    float g = std::tan(static_cast<float>(M_PI) * fc / sampleRate);
    float k = 2.0f - 2.0f * q;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;

    // Left
    float v3L = inL - ic2eqL;
    float v1L = a1 * ic1eqL + a2 * v3L;
    float v2L = ic2eqL + a2 * ic1eqL + a3 * v3L;
    ic1eqL = 2.0f * v1L - ic1eqL;
    ic2eqL = 2.0f * v2L - ic2eqL;

    // Right
    float v3R = inR - ic2eqR;
    float v1R = a1 * ic1eqR + a2 * v3R;
    float v2R = ic2eqR + a2 * ic1eqR + a3 * v3R;
    ic1eqR = 2.0f * v1R - ic1eqR;
    ic2eqR = 2.0f * v2R - ic2eqR;

    if (type == 1) { // BP12
        inL = v1L;
        inR = v1R;
    } else if (type == 2) { // HP24
        inL = inL - k * v1L - v2L;
        inR = inR - k * v1R - v2R;
    } else { // LP24
        inL = v2L;
        inR = v2R;
    }
}

// ============================================================================
// DarkShimmerReverb (с чистым двухголовочным кроссфейд-шиммером без песка)
// ============================================================================
DarkShimmerReverb::DarkShimmerReverb() {
    static const int combLensL[NUM_COMBS] = {1557, 1617, 1491, 1422};
    static const int combLensR[NUM_COMBS] = {1580, 1640, 1514, 1445};
    static const int apLensL[NUM_ALLPASS] = {556, 441};
    static const int apLensR[NUM_ALLPASS] = {579, 464};

    for (int i = 0; i < NUM_COMBS; ++i) {
        combBufL_[i].assign(combLensL[i], 0.0f);
        combBufR_[i].assign(combLensR[i], 0.0f);
    }
    for (int i = 0; i < NUM_ALLPASS; ++i) {
        apBufL_[i].assign(apLensL[i], 0.0f);
        apBufR_[i].assign(apLensR[i], 0.0f);
    }
    shimmerBuf_.assign(16384, 0.0f);
}

void DarkShimmerReverb::clear() {
    for (int i = 0; i < NUM_COMBS; ++i) {
        std::fill(combBufL_[i].begin(), combBufL_[i].end(), 0.0f);
        std::fill(combBufR_[i].begin(), combBufR_[i].end(), 0.0f);
        combLpL_[i] = combLpR_[i] = 0.0f;
    }
    for (int i = 0; i < NUM_ALLPASS; ++i) {
        std::fill(apBufL_[i].begin(), apBufL_[i].end(), 0.0f);
        std::fill(apBufR_[i].begin(), apBufR_[i].end(), 0.0f);
    }
    std::fill(shimmerBuf_.begin(), shimmerBuf_.end(), 0.0f);
    dcX1_ = dcY1_ = 0.0f;
    shimmerRead_ = 0.0;
}

void DarkShimmerReverb::process(float& inL, float& inR, float space, float damp, float shimmer, float mix) {
    float wetMix = std::clamp(mix, 0.0f, 1.0f);
    if (wetMix <= 0.001f) return;

    float feedback = 0.72f + std::clamp(space, 0.0f, 1.0f) * 0.23f; // max 0.95
    float dampVal  = 0.18f + std::clamp(damp, 0.0f, 1.0f) * 0.68f;
    float shimAmt  = std::clamp(shimmer, 0.0f, 1.0f) * 0.38f;

    // Двухголовочный (Dual-Tap) октавный питч-шифтер с фазовым сдвигом 180°
    // Полностью устраняет щелчки и песок при пересечении пишущей головки
    int shimSize = static_cast<int>(shimmerBuf_.size());
    float monoIn = 0.5f * (inL + inR);
    shimmerBuf_[shimmerWrite_] = monoIn;

    // Фаза питч-шифтера (0..1) для двух головок со сдвигом 0.5
    shimmerRead_ += 1.0 / 4096.0;
    if (shimmerRead_ >= 1.0) shimmerRead_ -= 1.0;

    auto readDualTap = [&](double ph) -> float {
        double delaySamples = (1.0 - ph) * 4096.0 + 64.0;
        double rPos = static_cast<double>(shimmerWrite_) - delaySamples;
        while (rPos < 0.0) rPos += shimSize;
        while (rPos >= shimSize) rPos -= shimSize;

        int i0 = static_cast<int>(rPos);
        int i1 = (i0 + 1) % shimSize;
        float frac = static_cast<float>(rPos - i0);
        float sample = shimmerBuf_[i0] * (1.0f - frac) + shimmerBuf_[i1] * frac;

        // Огибающая Hann для плавного кроссфейда между головками
        float win = 0.5f * (1.0f - std::cos(2.0f * static_cast<float>(M_PI) * static_cast<float>(ph)));
        return sample * win;
    };

    double phA = shimmerRead_;
    double phB = shimmerRead_ + 0.5;
    if (phB >= 1.0) phB -= 1.0;

    float shimClean = readDualTap(phA) + readDualTap(phB);

    // Мягкий LPF на сигнал шиммера, чтобы убрать лишний ВЧ-звон
    static float shimLpState = 0.0f;
    shimLpState += (shimClean - shimLpState) * 0.35f;

    shimmerWrite_ = (shimmerWrite_ + 1) % shimSize;

    float tankInL = (inL + shimLpState * shimAmt) * 0.35f;
    float tankInR = (inR + shimLpState * shimAmt) * 0.35f;

    float outL = 0.0f;
    float outR = 0.0f;

    // Параллельные Comb-фильтры с демпфированием
    for (int i = 0; i < NUM_COMBS; ++i) {
        int lenL = static_cast<int>(combBufL_[i].size());
        float yL = combBufL_[i][combIdxL_[i]];
        combLpL_[i] = yL * (1.0f - dampVal) + combLpL_[i] * dampVal;
        combBufL_[i][combIdxL_[i]] = std::tanh(tankInL + combLpL_[i] * feedback);
        combIdxL_[i] = (combIdxL_[i] + 1) % lenL;
        outL += yL;

        int lenR = static_cast<int>(combBufR_[i].size());
        float yR = combBufR_[i][combIdxR_[i]];
        combLpR_[i] = yR * (1.0f - dampVal) + combLpR_[i] * dampVal;
        combBufR_[i][combIdxR_[i]] = std::tanh(tankInR + combLpR_[i] * feedback);
        combIdxR_[i] = (combIdxR_[i] + 1) % lenR;
        outR += yR;
    }

    // Последовательные Allpass-фильтры
    for (int i = 0; i < NUM_ALLPASS; ++i) {
        int lenL = static_cast<int>(apBufL_[i].size());
        float bufOutL = apBufL_[i][apIdxL_[i]];
        float tmpL = outL + bufOutL * 0.5f;
        apBufL_[i][apIdxL_[i]] = tmpL;
        outL = bufOutL - tmpL * 0.5f;
        apIdxL_[i] = (apIdxL_[i] + 1) % lenL;

        int lenR = static_cast<int>(apBufR_[i].size());
        float bufOutR = apBufR_[i][apIdxR_[i]];
        float tmpR = outR + bufOutR * 0.5f;
        apBufR_[i][apIdxR_[i]] = tmpR;
        outR = bufOutR - tmpR * 0.5f;
        apIdxR_[i] = (apIdxR_[i] + 1) % lenR;
    }

    // DC Blocker на выходе хвоста
    float monoWet = 0.5f * (outL + outR);
    float dcOut = monoWet - dcX1_ + 0.995f * dcY1_;
    dcX1_ = monoWet;
    dcY1_ = dcOut;
    float dcCorr = dcOut - monoWet;
    outL += dcCorr;
    outR += dcCorr;

    inL = inL * (1.0f - wetMix * 0.55f) + outL * wetMix;
    inR = inR * (1.0f - wetMix * 0.55f) + outR * wetMix;
}

// ============================================================================
// DspEngine
// ============================================================================
DspEngine::DspEngine() : rng_(0x5EED1337) {
    ringBuf_.assign(GRAIN_BUF_LEN, 0.0f);
    vis_ = VisualState{};
    initDefaultPresets();
    loadPresetsFromFile("voidmath.dat");
    scanWavFiles("samples");
    loadPreset(0);
    for (int i = 0; i < PARAM_COUNT; ++i) {
        smoothParams_[i] = params_[i].load();
    }
    triggerReseed();
}

void DspEngine::setParam(int id, float value) {
    if (id < 0 || id >= PARAM_COUNT) return;
    params_[id].store(value);
}

float DspEngine::getParam(int id) const {
    if (id < 0 || id >= PARAM_COUNT) return 0.0f;
    return params_[id].load();
}

void DspEngine::adjustParam(int id, int dir, bool fine) {
    if (id < 0 || id >= PARAM_COUNT || dir == 0) return;
    float v = getParam(id);
    float step = fine ? 0.005f : 0.025f;

    switch (id) {
        case P_POS:
        case P_SPREAD:
        case P_REV_PROB:
        case P_CHAOS_A:
        case P_CHAOS_B:
        case P_STEREO:
        case P_SHIMMER:
        case P_SPACE:
        case P_DAMP:
        case P_MIX:
            v = std::clamp(v + dir * step, 0.0f, 1.0f);
            break;
        case P_FBACK:
            v = std::clamp(v + dir * step, 0.0f, 0.85f);
            break;
        case P_RES:
            v = std::clamp(v + dir * step, 0.0f, 0.90f);
            break;
        case P_SIZE:
            v = std::clamp(v + dir * (fine ? 2.0f : 12.0f), 10.0f, 500.0f);
            break;
        case P_DENS:
            v = std::clamp(v + dir * 1.0f, 1.0f, 64.0f);
            break;
        case P_PITCH:
            v = std::clamp(v + dir * (fine ? 0.25f : 1.0f), -24.0f, 24.0f);
            break;
        case P_DETUNE:
            v = std::clamp(v + dir * (fine ? 1.0f : 4.0f), 0.0f, 100.0f);
            break;
        case P_SHAPE:
            v = static_cast<float>((static_cast<int>(v) + dir + 3) % 3);
            break;
        case P_MODEL:
            v = static_cast<float>((static_cast<int>(v) + dir + 4) % 4);
            break;
        case P_SPEED:
            v = std::clamp(v + dir * (fine ? 0.01f : 0.05f), 0.05f, 2.0f);
            break;
        case P_MAP_X:
        case P_MAP_Y:
        case P_MAP_Z:
            v = static_cast<float>((static_cast<int>(v) + dir + 6) % 6);
            break;
        case P_SCALE:
            v = static_cast<float>((static_cast<int>(v) + dir + 6) % 6);
            break;
        case P_SOURCE:
            v = static_cast<float>((static_cast<int>(v) + dir + 4) % 4);
            break;
        case P_ROOT:
            v = std::clamp(v + dir * 1.0f, 24.0f, 60.0f);
            break;
        case P_CHORD:
            v = static_cast<float>((static_cast<int>(v) + dir + 5) % 5);
            break;
        case P_REC_LEN:
            v = std::clamp(v + dir * 1.0f, 1.0f, 8.0f);
            break;
        case P_FREEZE:
            v = (v > 0.5f) ? 0.0f : 1.0f;
            break;
        case P_AUTO_FRZ:
            v = std::clamp(v + dir * 1.0f, 0.0f, 8.0f);
            break;
        case P_WAV_IDX: {
            int maxW = std::max(1, static_cast<int>(wavNames_.size()));
            v = static_cast<float>((static_cast<int>(v) + dir + maxW) % maxW);
            break;
        }
        case P_FLT_TYPE:
            v = static_cast<float>((static_cast<int>(v) + dir + 3) % 3);
            break;
        case P_CUTOFF: {
            float mult = (dir > 0) ? (fine ? 1.02f : 1.12f) : (fine ? 0.98f : 0.89f);
            v = std::clamp(v * mult, 40.0f, 16000.0f);
            break;
        }
        default:
            break;
    }
    setParam(id, v);
}

void DspEngine::triggerReseed() {
    reseedRequest_.store(true);
}

void DspEngine::toggleFreeze() {
    float cur = getParam(P_FREEZE);
    setParam(P_FREEZE, cur > 0.5f ? 0.0f : 1.0f);
}

void DspEngine::resetAttractor() {
    math_.reset();
}

void DspEngine::adjustMasterVolume(float delta) {
    float v = std::clamp(masterVolume_.load() + delta, 0.0f, 1.2f);
    masterVolume_.store(v);
}

// Умный рандомайзер с фокусом на дарк-эмбиент и атмосферные пэды
void DspEngine::smartRandomize(int onlyTab) {
    auto randFloat = [&](float lo, float hi) {
        std::uniform_real_distribution<float> d(lo, hi);
        return d(rng_);
    };
    auto randInt = [&](int lo, int hi) {
        std::uniform_int_distribution<int> d(lo, hi);
        return d(rng_);
    };

    if (onlyTab == -1 || onlyTab == TAB_MAIN) {
        setParam(P_POS, randFloat(0.15f, 0.85f));
        setParam(P_SPREAD, randFloat(0.20f, 0.85f));
        setParam(P_SIZE, randFloat(110.0f, 450.0f));
        setParam(P_DENS, static_cast<float>(randInt(18, 52)));
        int pitchChoices[] = {-12, -7, -5, 0, 0, 0, 7, 12};
        setParam(P_PITCH, static_cast<float>(pitchChoices[randInt(0, 7)]));
        setParam(P_DETUNE, randFloat(6.0f, 34.0f));
        setParam(P_SHAPE, static_cast<float>(randInt(0, 1)));
        setParam(P_REV_PROB, randFloat(0.10f, 0.65f));
    }

    if (onlyTab == -1 || onlyTab == TAB_MATH) {
        setParam(P_MODEL, static_cast<float>(randInt(0, 3)));
        setParam(P_SPEED, randFloat(0.12f, 0.85f));
        setParam(P_CHAOS_A, randFloat(0.20f, 0.85f));
        setParam(P_CHAOS_B, randFloat(0.20f, 0.85f));
        setParam(P_MAP_X, 1.0f);
        setParam(P_MAP_Y, (randInt(0, 1) == 0) ? 2.0f : 4.0f);
        setParam(P_MAP_Z, (randInt(0, 1) == 0) ? 4.0f : 5.0f);
        int darkScales[] = {1, 3, 4, 5};
        setParam(P_SCALE, static_cast<float>(darkScales[randInt(0, 3)]));
    }

    if (onlyTab == -1 || onlyTab == TAB_SRC) {
        int srcType = wavNames_.empty() ? randInt(0, 2) : randInt(0, 3);
        setParam(P_SOURCE, static_cast<float>(srcType));
        setParam(P_ROOT, static_cast<float>(randInt(26, 43)));
        setParam(P_CHORD, static_cast<float>(randInt(1, 4)));
        setParam(P_FBACK, randFloat(0.20f, 0.60f));
        setParam(P_REC_LEN, static_cast<float>(randInt(3, 7)));
        setParam(P_AUTO_FRZ, static_cast<float>(randInt(0, 4)));
        if (!wavNames_.empty()) {
            setParam(P_WAV_IDX, static_cast<float>(randInt(0, static_cast<int>(wavNames_.size()) - 1)));
        }
    }

    if (onlyTab == -1 || onlyTab == TAB_FX) {
        setParam(P_FLT_TYPE, (randInt(0, 4) == 0) ? 1.0f : 0.0f);
        setParam(P_CUTOFF, randFloat(380.0f, 3400.0f));
        setParam(P_RES, randFloat(0.08f, 0.45f));
        setParam(P_STEREO, randFloat(0.45f, 0.95f));
        setParam(P_SHIMMER, randFloat(0.15f, 0.68f));
        setParam(P_SPACE, randFloat(0.55f, 0.92f));
        setParam(P_DAMP, randFloat(0.35f, 0.80f));
        setParam(P_MIX, randFloat(0.40f, 0.78f));
    }

    triggerReseed();
}

// Парсер 16-bit PCM WAV файлов из папки samples/
void DspEngine::scanWavFiles(const std::string& folder) {
    wavNames_.clear();
    wavBuffers_.clear();

    DIR* dir = opendir(folder.c_str());
    if (!dir) return;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name.size() < 5) continue;
        std::string ext = name.substr(name.size() - 4);
        if (ext != ".wav" && ext != ".WAV") continue;

        std::string fullPath = folder + "/" + name;
        FILE* f = std::fopen(fullPath.c_str(), "rb");
        if (!f) continue;

        char header[44];
        if (std::fread(header, 1, 44, f) == 44 &&
            std::memcmp(header, "RIFF", 4) == 0 &&
            std::memcmp(header + 8, "WAVE", 4) == 0) {

            uint16_t audioFmt = *reinterpret_cast<uint16_t*>(header + 20);
            uint16_t numChannels = *reinterpret_cast<uint16_t*>(header + 22);
            uint16_t bitsPerSample = *reinterpret_cast<uint16_t*>(header + 34);

            if (audioFmt == 1 && bitsPerSample == 16 && (numChannels == 1 || numChannels == 2)) {
                std::fseek(f, 0, SEEK_END);
                long fileSize = std::ftell(f);
                std::fseek(f, 44, SEEK_SET);
                long dataBytes = std::max(0L, fileSize - 44);
                size_t numSamples = static_cast<size_t>(dataBytes / 2);
                size_t maxFrames = SAMPLE_RATE * 15;
                std::vector<int16_t> raw(numSamples);
                size_t readCount = std::fread(raw.data(), sizeof(int16_t), numSamples, f);

                std::vector<float> mono;
                mono.reserve(std::min(maxFrames, readCount / numChannels));
                for (size_t i = 0; i + numChannels - 1 < readCount && mono.size() < maxFrames; i += numChannels) {
                    float s = raw[i] / 32768.0f;
                    if (numChannels == 2) {
                        s = 0.5f * (s + raw[i + 1] / 32768.0f);
                    }
                    mono.push_back(s);
                }

                if (mono.size() > 1024) {
                    wavNames_.push_back(name);
                    wavBuffers_.push_back(std::move(mono));
                }
            }
        }
        std::fclose(f);
    }
    closedir(dir);
}

std::string DspEngine::getCurrentWavName() const {
    if (wavNames_.empty()) return "NO_WAV_IN_SAMPLES";
    int idx = std::clamp(static_cast<int>(getParam(P_WAV_IDX)), 0, static_cast<int>(wavNames_.size()) - 1);
    return wavNames_[idx];
}

float DspEngine::generateSourceSample(float rootMidi, int chordType, int srcType, int wavIdx) {
    if (srcType == 3 && !wavBuffers_.empty()) {
        int idx = std::clamp(wavIdx, 0, static_cast<int>(wavBuffers_.size()) - 1);
        const auto& buf = wavBuffers_[idx];
        size_t len = buf.size();
        size_t p0 = static_cast<size_t>(wavPlayPos_) % len;
        size_t p1 = (p0 + 1) % len;
        float frac = static_cast<float>(wavPlayPos_ - std::floor(wavPlayPos_));
        wavPlayPos_ += 1.0;
        if (wavPlayPos_ >= static_cast<double>(len)) wavPlayPos_ -= static_cast<double>(len);
        return buf[p0] * (1.0f - frac) + buf[p1] * frac;
    }

    if (srcType == 2) { // SUB_NOISE (гладкий низкочастотный гул без резкого песка)
        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        float white = dist(rng_);
        noiseLp_ = noiseLp_ * 0.992f + white * 0.045f;
        float subFreq = 440.0f * std::pow(2.0f, (rootMidi - 69.0f) / 12.0f);
        oscPhases_[0] += subFreq / SAMPLE_RATE;
        if (oscPhases_[0] >= 1.0) oscPhases_[0] -= 1.0;
        float sub = std::sin(oscPhases_[0] * 2.0 * M_PI);
        return std::tanh(noiseLp_ * 2.5f + sub * 0.55f);
    }

    static const float chordIntervals[5][4] = {
        {0.0f, 0.08f, -0.08f, 12.0f},  // UNISON + OCT
        {0.0f, 7.0f,  12.0f,  19.0f},  // FIFTHS
        {-12.0f, 0.0f, 12.0f, 24.0f},  // OCTAVES
        {0.0f, 5.0f,  7.0f,   12.05f}, // SUS4
        {0.0f, 3.0f,  7.0f,   14.0f}   // MIN9
    };
    int cIdx = std::clamp(chordType, 0, 4);

    if (srcType == 1) { // FM_DARK
        float baseFreq = 440.0f * std::pow(2.0f, (rootMidi - 69.0f) / 12.0f);
        fmModPhase_ += (baseFreq * 1.5) / SAMPLE_RATE;
        if (fmModPhase_ >= 1.0) fmModPhase_ -= 1.0;
        float mod = std::sin(fmModPhase_ * 2.0 * M_PI) * 1.15f;

        float sum = 0.0f;
        for (int i = 0; i < 4; ++i) {
            float f = 440.0f * std::pow(2.0f, (rootMidi + chordIntervals[cIdx][i] - 69.0f) / 12.0f);
            oscPhases_[i] += f / SAMPLE_RATE;
            if (oscPhases_[i] >= 1.0) oscPhases_[i] -= 1.0;
            sum += std::sin(oscPhases_[i] * 2.0 * M_PI + mod * (0.35f + 0.12f * i));
        }
        return std::tanh(sum * 0.35f);
    }

    // Default (srcType == 0): DRONE_OSC
    float sum = 0.0f;
    for (int i = 0; i < 4; ++i) {
        float detune = (i - 1.5f) * 0.06f;
        float f = 440.0f * std::pow(2.0f, (rootMidi + chordIntervals[cIdx][i] + detune - 69.0f) / 12.0f);
        oscPhases_[i] += f / SAMPLE_RATE;
        if (oscPhases_[i] >= 1.0) oscPhases_[i] -= 1.0;
        float p = static_cast<float>(oscPhases_[i]);
        float tri = 4.0f * std::fabs(p - 0.5f) - 1.0f;
        float sine = std::sin(p * 2.0f * static_cast<float>(M_PI));
        sum += (sine * 0.72f + tri * 0.28f);
    }
    return std::tanh(sum * 0.35f);
}

// Кубическая интерполяция Эрмита + затухание вблизи границы перезаписи writeHead_
float DspEngine::readRingInterpolated(double pos, int activeLen) const {
    if (activeLen <= 4) return 0.0f;
    while (pos < 0.0) pos += activeLen;
    while (pos >= activeLen) pos -= activeLen;

    int i1 = static_cast<int>(pos);
    int i0 = (i1 - 1 + activeLen) % activeLen;
    int i2 = (i1 + 1) % activeLen;
    int i3 = (i1 + 2) % activeLen;
    float t = static_cast<float>(pos - i1);

    float y0 = ringBuf_[i0];
    float y1 = ringBuf_[i1];
    float y2 = ringBuf_[i2];
    float y3 = ringBuf_[i3];

    float c0 = y1;
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    float val = ((c3 * t + c2) * t + c1) * t + c0;

    // Если буфер не заморожен, сглаживаем зону стыка вокруг пишущей головки (256 сэмплов)
    if (params_[P_FREEZE].load(std::memory_order_relaxed) < 0.5f) {
        int dist = std::abs(i1 - writeHead_);
        if (dist > activeLen / 2) dist = activeLen - dist;
        if (dist < 256) {
            val *= (static_cast<float>(dist) / 256.0f);
        }
    }
    return val;
}

float DspEngine::computeWindow(float phase, int shape) {
    float p = std::clamp(phase, 0.0f, 1.0f);
    if (shape == 1) { // Tukey (alpha = 0.45)
        constexpr float alpha = 0.45f;
        if (p < alpha * 0.5f) {
            return 0.5f * (1.0f - std::cos(2.0f * static_cast<float>(M_PI) * p / alpha));
        } else if (p > 1.0f - alpha * 0.5f) {
            return 0.5f * (1.0f - std::cos(2.0f * static_cast<float>(M_PI) * (1.0f - p) / alpha));
        }
        return 1.0f;
    } else if (shape == 2) { // Triangle
        return 1.0f - std::fabs(2.0f * p - 1.0f);
    }
    return 0.5f * (1.0f - std::cos(2.0f * static_cast<float>(M_PI) * p));
}

void DspEngine::spawnGrain(float posMod, float pitchMod, float panMod, float densMod) {
    (void)densMod;
    int slot = -1;
    for (int i = 0; i < MAX_GRAINS; ++i) {
        if (!grains_[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return;

    std::uniform_real_distribution<float> uni(-1.0f, 1.0f);
    std::uniform_real_distribution<float> uni01(0.0f, 1.0f);

    int activeLen = std::clamp(static_cast<int>(smoothParams_[P_REC_LEN] * SAMPLE_RATE), SAMPLE_RATE, GRAIN_BUF_LEN);
    float basePos = std::clamp(smoothParams_[P_POS] + posMod * 0.35f, 0.0f, 1.0f);
    float spread = smoothParams_[P_SPREAD];
    float normPos = basePos + (uni(rng_) * 0.5f) * spread;
    normPos -= std::floor(normPos);

    float sizeMs = std::clamp(smoothParams_[P_SIZE], 10.0f, 500.0f);
    int durSamples = std::max(128, static_cast<int>((sizeMs / 1000.0f) * SAMPLE_RATE));

    int scale = static_cast<int>(params_[P_SCALE].load());
    float quantAttrPitch = MathEngine::quantizeSemitones(pitchMod * 12.0f, scale);
    float detuneSemi = uni(rng_) * (smoothParams_[P_DETUNE] / 100.0f);
    float totalSemi = smoothParams_[P_PITCH] + quantAttrPitch + detuneSemi;
    double rate = std::pow(2.0, totalSemi / 12.0);

    if (uni01(rng_) < smoothParams_[P_REV_PROB]) {
        rate = -rate;
    }

    float stereoW = smoothParams_[P_STEREO];
    float pan = std::clamp(panMod * 0.6f + uni(rng_) * stereoW, -1.0f, 1.0f);
    float angle = (pan + 1.0f) * 0.25f * static_cast<float>(M_PI);

    Grain& g = grains_[slot];
    g.active = true;
    g.readPos = normPos * activeLen;
    g.stepRate = rate;
    g.age = 0;
    g.duration = durSamples;
    g.panL = std::cos(angle);
    g.panR = std::sin(angle);
    g.shape = static_cast<int>(params_[P_SHAPE].load());
    g.normPos = normPos;
    g.pitchOffset = std::clamp(totalSemi / 24.0f, -1.0f, 1.0f);
}

void DspEngine::processAudio(float* outInterleavedStereo, int numFrames) {
    auto tStart = std::chrono::steady_clock::now();

    if (reseedRequest_.exchange(false)) {
        int activeLen = std::clamp(static_cast<int>(params_[P_REC_LEN].load() * SAMPLE_RATE), SAMPLE_RATE, GRAIN_BUF_LEN);
        float root = params_[P_ROOT].load();
        int chord = static_cast<int>(params_[P_CHORD].load());
        int src = static_cast<int>(params_[P_SOURCE].load());
        int wIdx = static_cast<int>(params_[P_WAV_IDX].load());
        for (int i = 0; i < activeLen; ++i) {
            float s = generateSourceSample(root, chord, src, wIdx);
            // Плавный кроссфейд начала и конца буфера (512 сэмплов) при заполнении
            if (i < 512) s *= (static_cast<float>(i) / 512.0f);
            if (i > activeLen - 512) s *= (static_cast<float>(activeLen - i) / 512.0f);
            ringBuf_[i] = s;
        }
        writeHead_ = 0;
    }

    float vol = masterVolume_.load();
    bool hold = holdActive_.load();
    float peakBlock = 0.0f;
    bool clippedBlock = false;

    static float antiAliasL = 0.0f;
    static float antiAliasR = 0.0f;

    for (int n = 0; n < numFrames; ++n) {
        for (int p = 0; p < PARAM_COUNT; ++p) {
            float target = params_[p].load(std::memory_order_relaxed);
            smoothParams_[p] += (target - smoothParams_[p]) * 0.0025f;
        }

        math_.step(
            static_cast<int>(params_[P_MODEL].load(std::memory_order_relaxed)),
            smoothParams_[P_SPEED],
            smoothParams_[P_CHAOS_A],
            smoothParams_[P_CHAOS_B],
            static_cast<float>(SAMPLE_RATE)
        );

        float ax = math_.getNormX();
        float ay = math_.getNormY();
        float az = math_.getNormZ();

        float modPos = 0.0f, modPitch = 0.0f, modDens = 0.0f, modCutoff = 0.0f, modPan = 0.0f;
        auto applyMap = [&](int mapParam, float axisVal) {
            int dest = static_cast<int>(params_[mapParam].load(std::memory_order_relaxed));
            switch (dest) {
                case 1: modPos    += axisVal; break;
                case 2: modPitch  += axisVal; break;
                case 3: modDens   += axisVal; break;
                case 4: modCutoff += axisVal; break;
                case 5: modPan    += axisVal; break;
                default: break;
            }
        };
        applyMap(P_MAP_X, ax);
        applyMap(P_MAP_Y, ay);
        applyMap(P_MAP_Z, az);

        int activeLen = std::clamp(static_cast<int>(smoothParams_[P_REC_LEN] * SAMPLE_RATE), SAMPLE_RATE, GRAIN_BUF_LEN);
        bool isFrozen = (params_[P_FREEZE].load(std::memory_order_relaxed) > 0.5f);

        int autoSec = static_cast<int>(params_[P_AUTO_FRZ].load(std::memory_order_relaxed));
        if (autoSec > 0 && isFrozen) {
            autoFreezeCounter_++;
            if (autoFreezeCounter_ >= autoSec * SAMPLE_RATE) {
                autoFreezeCounter_ = 0;
                isFrozen = false;
            }
        } else {
            autoFreezeCounter_ = 0;
        }

        if (!isFrozen) {
            float srcSample = generateSourceSample(
                smoothParams_[P_ROOT],
                static_cast<int>(params_[P_CHORD].load(std::memory_order_relaxed)),
                static_cast<int>(params_[P_SOURCE].load(std::memory_order_relaxed)),
                static_cast<int>(params_[P_WAV_IDX].load(std::memory_order_relaxed))
            );
            float fb = std::clamp(smoothParams_[P_FBACK], 0.0f, 0.85f);
            float combined = std::tanh(srcSample * 0.8f + fbSample_ * fb);

            float dcClean = combined - dcInPrev_ + 0.995f * dcOutPrev_;
            dcInPrev_ = combined;
            dcOutPrev_ = dcClean;

            ringBuf_[writeHead_] = dcClean;
            writeHead_ = (writeHead_ + 1) % activeLen;
        }

        float effDens = std::clamp(smoothParams_[P_DENS] + modDens * 16.0f, 1.0f, static_cast<float>(MAX_GRAINS));
        float durSamples = std::max(128.0f, (smoothParams_[P_SIZE] / 1000.0f) * SAMPLE_RATE);
        double spawnRate = static_cast<double>(effDens) / static_cast<double>(durSamples);

        if (hold) {
            spawnAccum_ += spawnRate;
            while (spawnAccum_ >= 1.0) {
                spawnAccum_ -= 1.0;
                spawnGrain(modPos, modPitch, modPan, modDens);
            }
        }

        float sumL = 0.0f;
        float sumR = 0.0f;
        int activeCount = 0;

        for (int i = 0; i < MAX_GRAINS; ++i) {
            Grain& g = grains_[i];
            if (!g.active) continue;

            float phase = static_cast<float>(g.age) / static_cast<float>(g.duration);
            if (phase >= 1.0f) {
                g.active = false;
                continue;
            }

            float env = computeWindow(phase, g.shape);
            float sample = readRingInterpolated(g.readPos, activeLen) * env;

            sumL += sample * g.panL;
            sumR += sample * g.panR;
            activeCount++;

            g.readPos += g.stepRate;
            g.age++;
        }

        float normGain = 1.0f / std::sqrt(std::max(1.0f, static_cast<float>(activeCount) * 0.45f));
        sumL *= normGain;
        sumR *= normGain;

        // Мягкий ВЧ анти-алиасинг фильтр на сумме гранул (убирает цифровой песок)
        antiAliasL += (sumL - antiAliasL) * 0.72f;
        antiAliasR += (sumR - antiAliasR) * 0.72f;
        sumL = antiAliasL;
        sumR = antiAliasR;

        fbSample_ = 0.5f * (sumL + sumR);

        float effCutoff = smoothParams_[P_CUTOFF] * std::pow(2.0f, modCutoff * 2.0f);
        filter_.process(
            sumL, sumR,
            effCutoff,
            smoothParams_[P_RES],
            static_cast<int>(params_[P_FLT_TYPE].load(std::memory_order_relaxed)),
            static_cast<float>(SAMPLE_RATE)
        );

        reverb_.process(
            sumL, sumR,
            smoothParams_[P_SPACE],
            smoothParams_[P_DAMP],
            smoothParams_[P_SHIMMER],
            smoothParams_[P_MIX]
        );

        sumL = std::tanh(sumL * vol * 1.15f);
        sumR = std::tanh(sumR * vol * 1.15f);

        float absMax = std::max(std::fabs(sumL), std::fabs(sumR));
        if (absMax > limiterEnv_) {
            limiterEnv_ += (absMax - limiterEnv_) * 0.25f;
        } else {
            limiterEnv_ += (absMax - limiterEnv_) * 0.001f;
        }
        if (limiterEnv_ > 0.94f) {
            float limitGain = 0.94f / limiterEnv_;
            sumL *= limitGain;
            sumR *= limitGain;
            clippedBlock = true;
        }

        peakBlock = std::max(peakBlock, std::max(std::fabs(sumL), std::fabs(sumR)));
        outInterleavedStereo[n * 2]     = std::clamp(sumL, -0.98f, 0.98f);
        outInterleavedStereo[n * 2 + 1] = std::clamp(sumR, -0.98f, 0.98f);

        if (++visDownsampleCounter_ >= 128) {
            visDownsampleCounter_ = 0;
            vis_.curX = ax;
            vis_.curY = ay;
            vis_.curZ = az;
            vis_.trailX[vis_.trailHead] = ax;
            vis_.trailY[vis_.trailHead] = ay;
            vis_.trailZ[vis_.trailHead] = az;
            vis_.trailHead = (vis_.trailHead + 1) % VisualState::TRAIL_LEN;
        }
    }

    int activeLen = std::clamp(static_cast<int>(smoothParams_[P_REC_LEN] * SAMPLE_RATE), SAMPLE_RATE, GRAIN_BUF_LEN);
    for (int i = 0; i < 256; ++i) {
        int idx = (i * activeLen) / 256;
        vis_.waveform[i] = ringBuf_[idx];
    }
    for (int i = 0; i < MAX_GRAINS; ++i) {
        vis_.grains[i].active = grains_[i].active;
        if (grains_[i].active) {
            vis_.grains[i].pos = grains_[i].normPos;
            vis_.grains[i].pitch = grains_[i].pitchOffset;
            float ph = static_cast<float>(grains_[i].age) / static_cast<float>(grains_[i].duration);
            vis_.grains[i].env = computeWindow(ph, grains_[i].shape);
        }
    }
    vis_.peakLevel = peakBlock;
    vis_.clipping = clippedBlock;

    auto tEnd = std::chrono::steady_clock::now();
    double elapsedUs = std::chrono::duration<double, std::micro>(tEnd - tStart).count();
    double budgetUs = (static_cast<double>(numFrames) / SAMPLE_RATE) * 1e6;
    float load = static_cast<float>((elapsedUs / budgetUs) * 100.0);
    cpuLoad_.store(cpuLoad_.load() * 0.85f + load * 0.15f);
}

void DspEngine::copyVisualState(VisualState& dst) {
    dst = vis_;
}

// ============================================================================
// Пресеты и форматирование текста для UI
// ============================================================================
void DspEngine::initDefaultPresets() {
    for (int i = 0; i < MAX_PRESETS; ++i) {
        std::snprintf(presets_[i].name, sizeof(presets_[i].name), "VOID_%03d", i);
        float* v = presets_[i].values;
        v[P_POS]      = 0.35f;
        v[P_SPREAD]   = 0.45f;
        v[P_SIZE]     = 220.0f;
        v[P_DENS]     = 28.0f;
        v[P_PITCH]    = 0.0f;
        v[P_DETUNE]   = 18.0f;
        v[P_SHAPE]    = 0.0f;
        v[P_REV_PROB] = 0.25f;

        v[P_MODEL]    = static_cast<float>(i % 4);
        v[P_SPEED]    = 0.35f;
        v[P_CHAOS_A]  = 0.50f;
        v[P_CHAOS_B]  = 0.50f;
        v[P_MAP_X]    = 1.0f;
        v[P_MAP_Y]    = 2.0f;
        v[P_MAP_Z]    = 4.0f;
        v[P_SCALE]    = 1.0f;

        v[P_SOURCE]   = 0.0f;
        v[P_ROOT]     = 33.0f;
        v[P_CHORD]    = 4.0f;
        v[P_FBACK]    = 0.38f;
        v[P_REC_LEN]  = 4.0f;
        v[P_FREEZE]   = 0.0f;
        v[P_AUTO_FRZ] = 0.0f;
        v[P_WAV_IDX]  = 0.0f;

        v[P_FLT_TYPE] = 0.0f;
        v[P_CUTOFF]   = 1400.0f;
        v[P_RES]      = 0.22f;
        v[P_STEREO]   = 0.75f;
        v[P_SHIMMER]  = 0.35f;
        v[P_SPACE]    = 0.78f;
        v[P_DAMP]     = 0.55f;
        v[P_MIX]      = 0.58f;
    }
    std::snprintf(presets_[0].name, 16, "ABYSS_DRONE");
    std::snprintf(presets_[1].name, 16, "AIZAWA_MIST");
    std::snprintf(presets_[2].name, 16, "LORENZ_DUST");
    std::snprintf(presets_[3].name, 16, "COLD_ORBIT");
}

void DspEngine::savePresetsToFile(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fwrite(presets_, sizeof(SynthPreset), MAX_PRESETS, f);
    std::fclose(f);
}

bool DspEngine::loadPresetsFromFile(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    size_t read = std::fread(presets_, sizeof(SynthPreset), MAX_PRESETS, f);
    std::fclose(f);
    return read == MAX_PRESETS;
}

void DspEngine::loadPreset(int slot) {
    currentSlot_ = (slot + MAX_PRESETS) % MAX_PRESETS;
    for (int i = 0; i < PARAM_COUNT; ++i) {
        setParam(i, presets_[currentSlot_].values[i]);
    }
    triggerReseed();
}

void DspEngine::savePreset(int slot) {
    currentSlot_ = (slot + MAX_PRESETS) % MAX_PRESETS;
    for (int i = 0; i < PARAM_COUNT; ++i) {
        presets_[currentSlot_].values[i] = getParam(i);
    }
    savePresetsToFile("voidmath.dat");
}

const SynthPreset& DspEngine::getPresetInfo(int slot) const {
    int s = (slot + MAX_PRESETS) % MAX_PRESETS;
    return presets_[s];
}

const char* DspEngine::getParamName(int id) {
    static const char* names[PARAM_COUNT] = {
        "POS", "SPREAD", "SIZE", "DENS", "PITCH", "DETUNE", "SHAPE", "REV_PRB",
        "MODEL", "SPEED", "CHAOS_A", "CHAOS_B", "MAP X", "MAP Y", "MAP Z", "SCALE",
        "SOURCE", "ROOT", "CHORD", "FBACK", "REC_LEN", "FREEZE", "AUTO_FRZ", "WAV_SEL",
        "FLT_TYP", "CUTOFF", "RES", "STEREO", "SHIMMER", "SPACE", "DAMP", "MIX"
    };
    if (id < 0 || id >= PARAM_COUNT) return "UNKNOWN";
    return names[id];
}

void DspEngine::formatParamValue(int id, char* outBuf, size_t bufSize) const {
    float v = getParam(id);
    switch (id) {
        case P_POS:
        case P_SPREAD:
        case P_REV_PROB:
        case P_CHAOS_A:
        case P_CHAOS_B:
        case P_FBACK:
        case P_STEREO:
        case P_SHIMMER:
        case P_SPACE:
        case P_DAMP:
        case P_MIX:
            std::snprintf(outBuf, bufSize, "%5.1f%%", v * 100.0f);
            break;
        case P_RES:
            std::snprintf(outBuf, bufSize, "%4.2f", v);
            break;
        case P_SIZE:
            std::snprintf(outBuf, bufSize, "%3.0f ms", v);
            break;
        case P_DENS:
            std::snprintf(outBuf, bufSize, "%2.0f gr", v);
            break;
        case P_PITCH:
            std::snprintf(outBuf, bufSize, "%+4.1f st", v);
            break;
        case P_DETUNE:
            std::snprintf(outBuf, bufSize, "%3.0f ct", v);
            break;
        case P_SHAPE: {
            static const char* s[] = {"HANN", "TUKEY", "TRIANGLE"};
            std::snprintf(outBuf, bufSize, "%s", s[std::clamp(static_cast<int>(v), 0, 2)]);
            break;
        }
        case P_MODEL: {
            static const char* m[] = {"AIZAWA", "LORENZ", "ROSSLER", "THOMAS"};
            std::snprintf(outBuf, bufSize, "%s", m[std::clamp(static_cast<int>(v), 0, 3)]);
            break;
        }
        case P_SPEED:
            std::snprintf(outBuf, bufSize, "%4.2fx", v);
            break;
        case P_MAP_X:
        case P_MAP_Y:
        case P_MAP_Z: {
            static const char* d[] = {"OFF", "POS", "PITCH", "DENS", "CUTOFF", "PAN"};
            std::snprintf(outBuf, bufSize, "%s", d[std::clamp(static_cast<int>(v), 0, 5)]);
            break;
        }
        case P_SCALE: {
            static const char* sc[] = {"CHROM", "DORIAN", "LYDIAN", "MIN_PENT", "FIFTHS", "PHRYGIAN"};
            std::snprintf(outBuf, bufSize, "%s", sc[std::clamp(static_cast<int>(v), 0, 5)]);
            break;
        }
        case P_SOURCE: {
            static const char* sr[] = {"DRONE_OSC", "FM_DARK", "SUB_NOISE", "WAV_FILE"};
            std::snprintf(outBuf, bufSize, "%s", sr[std::clamp(static_cast<int>(v), 0, 3)]);
            break;
        }
        case P_ROOT: {
            static const char* notes[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            int midi = static_cast<int>(std::round(v));
            int oct = (midi / 12) - 1;
            std::snprintf(outBuf, bufSize, "%s%d (%d)", notes[midi % 12], oct, midi);
            break;
        }
        case P_CHORD: {
            static const char* ch[] = {"UNISON", "FIFTHS", "OCTAVES", "SUS4", "MIN9"};
            std::snprintf(outBuf, bufSize, "%s", ch[std::clamp(static_cast<int>(v), 0, 4)]);
            break;
        }
        case P_REC_LEN:
            std::snprintf(outBuf, bufSize, "%1.0f.0 s", v);
            break;
        case P_FREEZE:
            std::snprintf(outBuf, bufSize, "%s", v > 0.5f ? "FROZEN" : "LIVE");
            break;
        case P_AUTO_FRZ:
            if (v < 0.5f) std::snprintf(outBuf, bufSize, "OFF");
            else std::snprintf(outBuf, bufSize, "EVERY %1.0fs", v);
            break;
        case P_WAV_IDX:
            std::snprintf(outBuf, bufSize, "#%02d", static_cast<int>(v) + 1);
            break;
        case P_FLT_TYPE: {
            static const char* ft[] = {"LP24", "BP12", "HP24"};
            std::snprintf(outBuf, bufSize, "%s", ft[std::clamp(static_cast<int>(v), 0, 2)]);
            break;
        }
        case P_CUTOFF:
            if (v >= 1000.0f) std::snprintf(outBuf, bufSize, "%4.2f kHz", v / 1000.0f);
            else std::snprintf(outBuf, bufSize, "%4.0f Hz", v);
            break;
        default:
            std::snprintf(outBuf, bufSize, "%.2f", v);
            break;
    }
}
