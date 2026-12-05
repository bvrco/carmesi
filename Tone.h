#pragma once
// Preamp, ecualizador y Air.
#include "Common.h"
#include "Params.h"

namespace cm {

// Saturador tanh con antialiasing por antiderivada (ADAA).
struct SoftClip {
    float x1 = 0;
    static float F(float x) { float a = std::fabs(x); return a + std::log1p(std::exp(-2 * a)) - 0.69314718f; }
    float process(float x) {
        float dx = x - x1, y = std::fabs(dx) > 0.01f ? (F(x) - F(x1)) / dx : std::tanh(0.5f * (x + x1));
        x1 = x; return y;
    }
};

class Preamp {
public:
    void prepare(float s) { sr = s; for (auto& c : ch) { c = {}; c.dc.prepare(sr); } model = -1; drive.prepare(sr); mix.prepare(sr); out.prepare(sr); }
    void process(float* L, float* R, int num, const float* v) {
        struct M { float lowF, lowDb, midF, midDb, highF, highDb, bias, gain; };
        static const M models[] = {
            { 180,  2.0f,  400, 0.0f,  7000, -1.5f, 0.22f, 14 },  // Terciopelo
            { 110,  1.8f, 1600, 1.2f, 10000,  1.0f, 0.12f, 18 },  // Consola
            {  90,  0.0f, 3000, 0.5f, 12000,  1.8f, 0.03f, 10 },  // Cristal
            { 220,  1.5f,  900, 1.0f,  9000, -0.5f, 0.35f, 20 },  // Bulbo
            { 100, -0.5f, 3200, 2.5f,  8000,  1.0f, 0.08f, 24 },  // FET
            {  80,  0.8f,  350,-1.5f, 11000,  2.2f, 0.06f, 16 },  // Moderno
        };
        const int idx = std::max(0, std::min(int(v[pPreModel]), 5)); const M& m = models[idx];
        if (idx != model) { model = idx; for (auto& c : ch) { c.low.shelf(m.lowF, m.lowDb, sr, false); c.mid.peak(m.midF, 0.8f, m.midDb, sr); c.high.shelf(m.highF, m.highDb, sr, true); } }
        for (int i = 0; i < num; ++i) {
            const float dv = drive.next(v[pPreDrive] * 0.01f), wet = mix.next(v[pPreOn] > 0.5f ? v[pPreMix] * 0.01f : 0.0f), og = out.next(v[pPreOn] > 0.5f ? dbToGain(v[pPreOut]) : 1.0f);
            const float g = dbToGain(dv * m.gain), makeup = 1.0f / std::pow(g, 0.65f), bias = m.bias * (0.3f + dv);
            float* io[2] = { L + i, R + i };
            for (int k = 0; k < 2; ++k) {
                Ch& c = ch[k]; const float x = *io[k];
                float y = c.clip.process(x * g + bias) - std::tanh(bias);
                y /= std::max(0.3f, 1.0f - std::tanh(bias) * std::tanh(bias));
                y = c.high.process(c.mid.process(c.low.process(c.dc.process(y * makeup))));
                *io[k] = (x + wet * (y - x)) * og;
            }
        }
    }
private:
    struct Ch { SoftClip clip; DcBlock dc; Biquad low, mid, high; } ch[2];
    float sr = 48000; int model = -1; Smooth drive, mix, out;
};

constexpr int kEqBands = 7;
// Se usa tanto para procesar como para dibujar la curva.
inline void designEq(Biquad (&b)[kEqBands], const float* v, float sr) {
    b[0].highpass(v[pLowCut], 0.707f, sr);
    b[1].shelf(28, v[pEqSub], sr, false);
    b[2].peak(40, 1.1f, v[pEq40], sr);
    b[3].peak(160, 0.9f, v[pEq160], sr);
    b[4].peak(650, 0.9f, v[pEq650], sr);
    b[5].peak(2500, 0.9f, v[pEq2k5], sr);
    if (v[pHiCut] >= 19900) b[6].set(1, 0, 0, 1, 0, 0); else b[6].lowpass(v[pHiCut], 0.707f, sr);
}

class Equalizer {
public:
    void prepare(float s) { sr = s; for (auto& c : ch) for (auto& b : c) b = {}; first = true; mix.prepare(sr); trim.prepare(sr); }
    void process(float* L, float* R, int num, const float* v) {
        static const int ids[] = { pLowCut, pEqSub, pEq40, pEq160, pEq650, pEq2k5, pHiCut };
        for (int start = 0; start < num; start += 32) {
            const int len = std::min(32, num - start);
            const float k = first ? 1.0f : timeCoef(0.02f, sr / 32.0f);
            for (int id : ids) cur[id] += k * (v[id] - cur[id]);
            first = false;
            designEq(ch[0], cur, sr);
            for (int b = 0; b < kEqBands; ++b) { auto& d = ch[1][b]; const auto& s = ch[0][b]; d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }
            for (int i = start; i < start + len; ++i) {
                const float on = mix.next(v[pEqOn] > 0.5f ? 1.0f : 0.0f), t = trim.next(dbToGain(v[pEqTrim]));
                float* io[2] = { L + i, R + i };
                for (int c = 0; c < 2; ++c) { float y = *io[c]; for (auto& b : ch[c]) y = b.process(y); *io[c] += on * (y * t - *io[c]); }
            }
        }
    }
private:
    Biquad ch[2][kEqBands]; float cur[kNumParams] {}; float sr = 48000; bool first = true; Smooth mix, trim;
};

// Air: 5 puntos de brillo. Las bandas por encima de Nyquist actúan como una pendiente suave.
inline void designAir(Biquad& b, int index, float gainDb, float sr) {
    static const float freq[] = { 2500, 5000, 10000, 20000, 40000 }, q[] = { 0.6f, 0.6f, 0.55f, 0.5f, 0.4f };
    index = std::max(0, std::min(index, 4));
    b.shelf(std::min(freq[index], sr * (index == 4 ? 0.42f : 0.36f)), gainDb, sr, true, q[index]);
}

class Air {
public:
    void prepare(float s) { sr = s; band[0] = band[1] = {}; gain.prepare(sr / 32.0f, 0.02f); }
    void process(float* L, float* R, int num, const float* v) {
        for (int start = 0; start < num; start += 32) {
            const float g = gain.next(v[pAirOn] > 0.5f ? v[pAirGain] : 0.0f);
            for (auto& b : band) designAir(b, int(v[pAirFreq]), g, sr);
            for (int i = start; i < std::min(num, start + 32); ++i) { L[i] = band[0].process(L[i]); R[i] = band[1].process(R[i]); }
        }
    }
private:
    Biquad band[2]; float sr = 48000; Smooth gain;
};
} // namespace cm
