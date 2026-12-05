#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace cm {
constexpr float kPi = 3.14159265358979f;
inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g)  { return 20.0f * std::log10(std::max(g, 1.0e-6f)); }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
// Coeficiente de un suavizador de un polo con constante de tiempo en segundos.
inline float timeCoef(float seconds, float sr) { return seconds <= 0 ? 1.0f : 1.0f - std::exp(-1.0f / (seconds * sr)); }

struct Smooth {
    float v = 0, c = 1; bool init = false;
    void prepare(float sr, float sec = 0.02f) { c = timeCoef(sec, sr); init = false; }
    float next(float target) { if (!init) { v = target; init = true; } v += c * (target - v); return v; }
};

struct OnePole {
    float z = 0, a = 1;
    void setFreq(float f, float sr) { a = 1.0f - std::exp(-2.0f * kPi * std::min(f, sr * 0.49f) / sr); }
    float lp(float x) { z += a * (x - z); if (std::fabs(z) < 1.0e-15f) z = 0; return z; }
    float hp(float x) { return x - lp(x); }
    void reset() { z = 0; }
};

// Biquad (fórmulas RBJ), forma directa II transpuesta.
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float process(float x) {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        if (std::fabs(z1) < 1.0e-15f) z1 = 0;
        if (std::fabs(z2) < 1.0e-15f) z2 = 0;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set(float B0, float B1, float B2, float A0, float A1, float A2) {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    static float w(float f, float sr) { return 2.0f * kPi * clampf(f, 5.0f, sr * 0.47f) / sr; }
    void lowpass(float f, float q, float sr)  { float W = w(f, sr), c = std::cos(W), al = std::sin(W) / (2 * q); set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); }
    void highpass(float f, float q, float sr) { float W = w(f, sr), c = std::cos(W), al = std::sin(W) / (2 * q); set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); }
    void peak(float f, float q, float db, float sr) { float A = std::pow(10.0f, db / 40), W = w(f, sr), c = std::cos(W), al = std::sin(W) / (2 * q); set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A); }
    void shelf(float f, float db, float sr, bool high, float q = 0.707f) {
        float A = std::pow(10.0f, db / 40), W = w(f, sr), c = std::cos(W), al = std::sin(W) / (2 * q), k = 2 * std::sqrt(A) * al, s = high ? -1.0f : 1.0f;
        set(A * ((A + 1) - s * (A - 1) * c + k), s * 2 * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - k),
            (A + 1) + s * (A - 1) * c + k, -s * 2 * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - k);
    }
    float magnitude(float f, float sr) const {
        float W = 2.0f * kPi * f / sr, c1 = std::cos(W), s1 = std::sin(W), c2 = std::cos(2 * W), s2 = std::sin(2 * W);
        float nr = b0 + b1 * c1 + b2 * c2, ni = b1 * s1 + b2 * s2, dr = 1 + a1 * c1 + a2 * c2, di = a1 * s1 + a2 * s2;
        return std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    }
};

struct DelayLine {
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare(int maxSamples) { int n = 1; while (n < maxSamples + 4) n <<= 1; buf.assign((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); }
    void push(float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d = 1 devuelve la última muestra escrita.
    float read(float d) const {
        d = clampf(d, 1.0f, float(mask - 2));
        int i = int(d); float f = d - float(i);
        float a = buf[(size_t) ((w - i) & mask)], b = buf[(size_t) ((w - i - 1) & mask)];
        return a + f * (b - a);
    }
};

struct DcBlock {
    float x1 = 0, y1 = 0, r = 0.999f;
    void prepare(float sr) { r = 1.0f - 2.0f * kPi * 8.0f / sr; x1 = y1 = 0; }
    float process(float x) { float y = x - x1 + r * y1; x1 = x; y1 = std::fabs(y) < 1.0e-15f ? 0 : y; return y; }
};

// Duración en segundos de las divisiones 1/16 ... 1/1.
inline float divisionSeconds(int index, double bpm) {
    static const float beats[] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f };
    return beats[std::max(0, std::min(index, 7))] * float(60.0 / std::max(20.0, bpm));
}
} // namespace cm
