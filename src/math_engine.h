#pragma once
#include <cmath>
#include <algorithm>
#include "config.h"

class MathEngine {
public:
    enum ModelType {
        MODEL_AIZAWA = 0,
        MODEL_LORENZ = 1,
        MODEL_ROSSLER = 2,
        MODEL_THOMAS = 3,
        MODEL_COUNT = 4
    };

    enum ScaleType {
        SCALE_CHROMATIC = 0,
        SCALE_DORIAN = 1,
        SCALE_LYDIAN = 2,
        SCALE_MIN_PENT = 3,
        SCALE_FIFTHS = 4,
        SCALE_PHRYGIAN = 5,
        SCALE_COUNT = 6
    };

    MathEngine() {
        reset();
    }

    void reset() {
        x_ = 0.1f;
        y_ = 0.0f;
        z_ = 0.0f;
        normX_ = 0.0f;
        normY_ = 0.0f;
        normZ_ = 0.0f;
    }

    // Шаг интегрирования аттрактора с защитой от ухода в бесконечность / NaN
    void step(int model, float speed, float chaosA, float chaosB, float sampleRate) {
        int m = std::clamp(model, 0, MODEL_COUNT - 1);
        float spd = std::clamp(speed, 0.05f, 2.0f);
        float aNorm = std::clamp(chaosA, 0.0f, 1.0f);
        float bNorm = std::clamp(chaosB, 0.0f, 1.0f);

        // Нормированный шаг времени относительно 44.1 кГц
        float baseDt = (1.0f / std::max(1.0f, sampleRate)) * 12.0f * spd;
        float dx = 0.0f, dy = 0.0f, dz = 0.0f;

        if (m == MODEL_AIZAWA) {
            float a = 0.85f + aNorm * 0.20f; // 0.85 .. 1.05
            float b = 0.60f + bNorm * 0.20f; // 0.60 .. 0.80
            constexpr float c = 0.60f;
            constexpr float d = 3.50f;
            constexpr float e = 0.25f;
            constexpr float f = 0.10f;

            float dt = baseDt * 1.2f;
            float r2 = x_ * x_ + y_ * y_;
            dx = (z_ - b) * x_ - d * y_;
            dy = d * x_ + (z_ - b) * y_;
            dz = c + a * z_ - (z_ * z_ * z_) / 3.0f - r2 * (1.0f + e * z_) + f * z_ * (x_ * x_ * x_);

            x_ += dx * dt;
            y_ += dy * dt;
            z_ += dz * dt;

            normX_ = std::tanh(x_ * 0.85f);
            normY_ = std::tanh(y_ * 0.85f);
            normZ_ = std::tanh((z_ - 0.7f) * 1.1f);
        } else if (m == MODEL_LORENZ) {
            float sigma = 8.0f + aNorm * 6.0f;   // 8 .. 14
            float rho   = 24.0f + bNorm * 10.0f; // 24 .. 34
            constexpr float beta = 8.0f / 3.0f;

            float dt = baseDt * 0.45f;
            dx = sigma * (y_ - x_);
            dy = x_ * (rho - z_) - y_;
            dz = x_ * y_ - beta * z_;

            x_ += dx * dt;
            y_ += dy * dt;
            z_ += dz * dt;

            normX_ = std::tanh(x_ / 18.0f);
            normY_ = std::tanh(y_ / 22.0f);
            normZ_ = std::tanh((z_ - 25.0f) / 18.0f);
        } else if (m == MODEL_ROSSLER) {
            float a = 0.15f + aNorm * 0.12f; // 0.15 .. 0.27
            float b = 0.15f + bNorm * 0.20f; // 0.15 .. 0.35
            constexpr float c = 5.7f;

            float dt = baseDt * 1.4f;
            dx = -y_ - z_;
            dy = x_ + a * y_;
            dz = b + z_ * (x_ - c);

            x_ += dx * dt;
            y_ += dy * dt;
            z_ += dz * dt;

            normX_ = std::tanh(x_ / 10.0f);
            normY_ = std::tanh(y_ / 10.0f);
            normZ_ = std::tanh((z_ - 4.0f) / 10.0f);
        } else { // MODEL_THOMAS
            float b = 0.16f + aNorm * 0.08f; // 0.16 .. 0.24
            float scaleDrive = 0.85f + bNorm * 0.35f;

            float dt = baseDt * 2.2f;
            dx = std::sin(y_ * scaleDrive) - b * x_;
            dy = std::sin(z_ * scaleDrive) - b * y_;
            dz = std::sin(x_ * scaleDrive) - b * z_;

            x_ += dx * dt;
            y_ += dy * dt;
            z_ += dz * dt;

            normX_ = std::tanh(x_ * 0.45f);
            normY_ = std::tanh(y_ * 0.45f);
            normZ_ = std::tanh(z_ * 0.45f);
        }

        // Предохранитель от NaN / Inf / взрыва орбиты
        if (!std::isfinite(x_) || !std::isfinite(y_) || !std::isfinite(z_) ||
            std::fabs(x_) > 120.0f || std::fabs(y_) > 120.0f || std::fabs(z_) > 120.0f) {
            reset();
        }
    }

    float getNormX() const { return normX_; }
    float getNormY() const { return normY_; }
    float getNormZ() const { return normZ_; }

    // Квантование смещения в полутонах по выбранному музыкальному ладу
    static float quantizeSemitones(float rawSemitones, int scaleType) {
        int s = std::clamp(scaleType, 0, SCALE_COUNT - 1);
        if (s == SCALE_CHROMATIC) {
            return std::round(rawSemitones);
        }

        static const int dorian[]   = {0, 2, 3, 5, 7, 9, 10};
        static const int lydian[]   = {0, 2, 4, 6, 7, 9, 11};
        static const int minPent[]  = {0, 3, 5, 7, 10};
        static const int fifths[]   = {0, 7};
        static const int phrygian[] = {0, 1, 3, 5, 7, 8, 10};

        const int* notes = dorian;
        int count = 7;

        switch (s) {
            case SCALE_DORIAN:   notes = dorian;   count = 7; break;
            case SCALE_LYDIAN:   notes = lydian;   count = 7; break;
            case SCALE_MIN_PENT: notes = minPent;  count = 5; break;
            case SCALE_FIFTHS:   notes = fifths;   count = 2; break;
            case SCALE_PHRYGIAN: notes = phrygian; count = 7; break;
            default: break;
        }

        int semi = static_cast<int>(std::round(rawSemitones));
        int octave = static_cast<int>(std::floor(semi / 12.0f));
        int rem = semi - octave * 12;
        if (rem < 0) {
            rem += 12;
            octave -= 1;
        }

        int bestNote = notes[0];
        int minDist = 99;
        for (int i = 0; i < count; ++i) {
            int d = std::abs(rem - notes[i]);
            if (d < minDist) {
                minDist = d;
                bestNote = notes[i];
            }
        }
        return static_cast<float>(octave * 12 + bestNote);
    }

private:
    float x_ = 0.1f;
    float y_ = 0.0f;
    float z_ = 0.0f;
    float normX_ = 0.0f;
    float normY_ = 0.0f;
    float normZ_ = 0.0f;
};
