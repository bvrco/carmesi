#pragma once
#include "Dynamics.h"
#include "Effects.h"
#include "Voice.h"

namespace cm {
class Chain {
public:
    void prepare(float sampleRate, int moduleMask) {
        sr = sampleRate; mask = moduleMask;
        voice.prepare(sr); pre.prepare(sr); eq.prepare(sr); dyn.prepare(sr); air.prepare(sr); fx.prepare(sr); space.prepare(sr);
        bypassL.prepare(int(sr * 0.1f)); bypassR.prepare(int(sr * 0.1f)); power.prepare(sr, 0.01f); in.prepare(sr); out.prepare(sr); lat.prepare(sr, 0.015f);
    }
    bool usesVoice() const { return (mask & (mTune | mFx)) != 0; }
    int latency(bool lowLatency) const { return usesVoice() ? VoiceStage::latencyFor(sr, lowLatency) : 0; }
    // Procesa en estéreo, en sitio. ppq < 0 si el transporte está detenido.
    void process(float* L, float* R, int num, const float* v, double bpm, double ppq) {
        for (int start = 0; start < num; start += kBlock) {
            const int len = std::min(kBlock, num - start);
            const double q = ppq < 0 ? -1.0 : ppq + double(start) / sr * bpm / 60.0;
            block(L + start, R + start, len, v, bpm, q);
        }
    }
    VoiceStage voice; Dynamics dyn;
private:
    static constexpr int kBlock = 256;
    void block(float* L, float* R, int num, const float* v, double bpm, double ppq) {
        float dl[kBlock], dr[kBlock];
        const float low = v[pLowLat] > 0.5f ? 1.0f : 0.0f;
        for (int i = 0; i < num; ++i) {
            bypassL.push(L[i]); bypassR.push(R[i]);
            const float m = lat.next(low), a = float(latency(false) + 1), b = float(latency(true) + 1);
            dl[i] = bypassL.read(a) * (1 - m) + bypassL.read(b) * m;
            dr[i] = bypassR.read(a) * (1 - m) + bypassR.read(b) * m;
            const float g = in.next(dbToGain(v[pInGain])); L[i] *= g; R[i] *= g;
        }
        if (usesVoice()) voice.process(L, R, num, v, bpm, ppq, (mask & mTune) != 0, (mask & mFx) != 0);
        if (mask & mPre) pre.process(L, R, num, v);
        if (mask & mEq) eq.process(L, R, num, v);
        if (mask & mDyn) dyn.process(L, R, num, v);
        if (mask & mAir) air.process(L, R, num, v);
        if (mask & mFx) fx.process(L, R, num, v, bpm, ppq);
        if (mask & mSpace) space.process(L, R, num, v, bpm);
        for (int i = 0; i < num; ++i) {
            const float g = out.next(dbToGain(v[pOutGain])), p = power.next(v[pPower] > 0.5f ? 1.0f : 0.0f);
            L[i] = dl[i] + p * (L[i] * g - dl[i]); R[i] = dr[i] + p * (R[i] * g - dr[i]);
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) L[i] = R[i] = 0;
        }
    }
    float sr = 48000; int mask = mAll;
    Preamp pre; Equalizer eq; Air air; CreativeFx fx; Space space;
    DelayLine bypassL, bypassR; Smooth power, in, out, lat;
};
} // namespace cm
