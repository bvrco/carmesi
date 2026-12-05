#pragma once
// Gate, compresor, de-esser, cinta y color.
#include "Common.h"
#include "Params.h"
#include "Tone.h"

namespace cm {
class Dynamics {
public:
    void prepare(float s) {
        sr = s; env = rms = gateEnv = 0; gateGain = 1; essEnv = fullEnv = 0; essGain = 1; hold = 0;
        for (auto& c : ch) { c = {}; c.split.setFreq(5500, sr); c.tapeLp.setFreq(14000, sr); }
        mix.prepare(sr); comp.prepare(sr); tape.prepare(sr); color.prepare(sr); lastF = lastC = -1000; reduction = deessReduction = 0;
    }
    void process(float* L, float* R, int num, const float* v) {
        struct C { float attack, release, ratio, knee; };
        static const C chars[] = { { 0.008f, 0.12f, 3.5f, 8 }, { 0.025f, 0.07f, 6.0f, 3 }, { 0.004f, 0.18f, 2.5f, 12 } };
        const C c = chars[std::max(0, std::min(int(v[pDynChar]), 2))];
        const float f = v[pDeEssFreq];
        if (f != lastF) { lastF = f; for (auto& s : ch) { s.detect.highpass(f, 0.9f, sr); s.split.setFreq(f, sr); } }
        if (std::fabs(v[pColor] - lastC) > 0.01f) { lastC = v[pColor]; for (auto& s : ch) { s.tiltLo.shelf(300, -lastC * 0.04f, sr, false); s.tiltHi.shelf(3500, lastC * 0.04f, sr, true); } }
        const float atk = timeCoef(c.attack, sr), rel = timeCoef(c.release, sr), fast = timeCoef(0.001f, sr), slowR = timeCoef(0.06f, sr);
        const bool gateActive = v[pGate] > -79.5f; const float gateTh = dbToGain(v[pGate]);
        float maxRed = 0, maxEss = 0;
        for (int i = 0; i < num; ++i) {
            const float on = mix.next(v[pDynOn] > 0.5f ? 1.0f : 0.0f);
            const float amt = comp.next(v[pComp] * 0.01f), tp = tape.next(v[pTape] * 0.01f);
            const float l = L[i], r = R[i], peak = std::max(std::fabs(l), std::fabs(r));
            // Gate con histéresis y retención.
            gateEnv += (peak > gateEnv ? fast : slowR) * (peak - gateEnv);
            if (!gateActive || gateEnv > gateTh) hold = int(sr * 0.08f); else if (gateEnv > gateTh * 0.6f && hold > 0) hold = int(sr * 0.04f); else if (hold > 0) --hold;
            const float gt = hold > 0 ? 1.0f : 0.02f;
            gateGain += (gt > gateGain ? fast : timeCoef(0.07f, sr)) * (gt - gateGain);
            // Compresor.
            env += (peak > env ? atk : rel) * (peak - env);
            const float th = -8.0f - amt * 26.0f, over = gainToDb(env) - th, slope = 1.0f - 1.0f / c.ratio;
            float red = 0;
            if (over > c.knee * 0.5f) red = over * slope;
            else if (over > -c.knee * 0.5f) { float k = over + c.knee * 0.5f; red = slope * k * k / (2 * c.knee); }
            red *= std::min(1.0f, amt * 4.0f);
            const float g = dbToGain(-red + amt * 26.0f * slope * 0.45f) * gateGain;
            float s[2] = { l * g, r * g };
            // De-esser: compara la banda de sibilancia con la señal completa.
            const float d0 = ch[0].detect.process(s[0]), d1 = ch[1].detect.process(s[1]);
            const float e = std::max(std::fabs(d0), std::fabs(d1)), full = std::max(std::fabs(s[0]), std::fabs(s[1]));
            essEnv += (e > essEnv ? fast : slowR * 2) * (e - essEnv);
            fullEnv += (full > fullEnv ? fast : slowR * 2) * (full - fullEnv);
            const float share = essEnv / (fullEnv + 1.0e-5f);
            const float essDb = essEnv > 0.003f ? clampf((share - 0.28f) * 45.0f, 0.0f, 18.0f) * v[pDeEss] * 0.01f : 0.0f;
            const float target = dbToGain(-essDb);
            essGain += (target < essGain ? fast : slowR) * (target - essGain);
            for (int k = 0; k < 2; ++k) {
                Ch& q = ch[k];
                const float lo = q.split.lp(s[k]); float y = lo + essGain * (s[k] - lo);
                if (tp > 0.001f) { const float dr = 1.0f + tp * 4.0f; const float sat = q.clip.process(y * dr) / std::pow(dr, 0.7f); y += tp * (q.tapeLp.lp(sat) - y); }
                else q.clip.x1 = y;
                s[k] = q.tiltHi.process(q.tiltLo.process(y));
            }
            L[i] = l + on * (s[0] - l); R[i] = r + on * (s[1] - r);
            maxRed = std::max(maxRed, red * on); maxEss = std::max(maxEss, -gainToDb(essGain) * on);
        }
        reduction = maxRed; deessReduction = maxEss;
    }
    float reduction = 0, deessReduction = 0;
private:
    struct Ch { Biquad detect, tiltLo, tiltHi; OnePole split, tapeLp; SoftClip clip; } ch[2];
    float sr = 48000, env = 0, rms = 0, gateEnv = 0, gateGain = 1, essEnv = 0, fullEnv = 0, essGain = 1, lastF = -1, lastC = -1000;
    int hold = 0; Smooth mix, comp, tape, color;
};
} // namespace cm
