#pragma once
// FX creativos, delay y reverb.
#include "Common.h"
#include "Params.h"
#include "Tone.h"

namespace cm {

class CreativeFx {
public:
    void prepare(float s) {
        sr = s; for (auto& c : ch) { c = {}; c.mod.prepare(int(sr * 0.08f)); c.echo.prepare(int(sr * 6.5f)); c.dc.prepare(sr); c.echoLp.setFreq(4200, sr); c.echoHp.setFreq(250, sr); }
        lfoA = lfoB = lfoC = panPh = 0; held[0] = held[1] = 0; count = 0; filter = -1;
        mix.prepare(sr); sat.prepare(sr); cho.prepare(sr); fla.prepare(sr); dbl.prepare(sr); pan.prepare(sr); echo.prepare(sr); echoT.prepare(sr, 0.12f); filtMix.prepare(sr);
    }
    void process(float* L, float* R, int num, const float* v, double bpm, double ppq) {
        const int f = std::max(0, std::min(int(v[pFxFilter]), 4));
        if (f != filter && f > 0) {
            filter = f;
            static const float hp[] = { 20, 420, 260, 600, 30 }, lp[] = { 20000, 3200, 4600, 3800, 650 }, pk[] = { 1000, 1700, 1100, 1900, 380 }, pg[] = { 0, 6, 5, 11, 6 };
            for (auto& c : ch) { c.hp1.highpass(hp[f], 0.8f, sr); c.hp2.highpass(hp[f], 0.8f, sr); c.lp1.lowpass(lp[f], 0.8f, sr); c.lp2.lowpass(lp[f], 0.8f, sr); c.pk.peak(pk[f], 1.4f, pg[f], sr); }
        }
        const float panLen = divisionSeconds(int(v[pPanRate]), bpm);
        if (ppq >= 0) { double cy = ppq * (60.0 / bpm) / panLen; panPh = float(cy - std::floor(cy)); }
        const float echoTime = std::min(6.0f, divisionSeconds(int(v[pEchoRate]), bpm)) * sr;
        const bool on = v[pFxOn] > 0.5f;
        for (int i = 0; i < num; ++i) {
            const float m = mix.next(on ? 1.0f : 0.0f);
            const float sa = sat.next(v[pSat] * 0.01f), ch_ = cho.next(v[pChorus] * 0.01f), fl = fla.next(v[pFlanger] * 0.01f);
            const float db = dbl.next(v[pDoubler] * 0.01f), pa = pan.next(v[pPan] * 0.01f), ec = echo.next(on ? v[pEcho] * 0.01f : 0.0f);
            const float fm = filtMix.next(f > 0 ? 1.0f : 0.0f), et = echoT.next(echoTime), crush = v[pCrush] * 0.01f;
            advance(lfoA, 0.8f); advance(lfoB, 0.22f); advance(lfoC, 0.37f); panPh += 1.0f / (panLen * sr); if (panPh >= 1) panPh -= 1;
            const bool sample = ++count >= 1 + int(crush * crush * 24.0f); if (sample) count = 0;
            float s[2] = { L[i], R[i] };
            for (int k = 0; k < 2; ++k) {
                Ch& c = ch[k]; float y = s[k]; const float off = k ? 0.25f : 0.0f;
                if (filter > 0) {
                    float z = c.pk.process(c.lp2.process(c.lp1.process(c.hp2.process(c.hp1.process(y)))));
                    if (filter == 2 || filter == 3) z = std::tanh(z * (filter == 3 ? 4.0f : 2.0f)) * (filter == 3 ? 0.45f : 0.6f);
                    y += fm * (z - y);
                }
                if (sa > 0.001f) { const float g = 1.0f + sa * 12.0f; const float z = c.dc.process(c.clip.process(y * g + 0.15f * sa)) / std::pow(g, 0.6f); y += std::min(1.0f, sa * 3.0f) * (z - y); }
                if (crush > 0.001f) { const float steps = std::pow(2.0f, 15.0f - crush * 10.0f); if (sample) held[k] = std::round(y * steps) / steps; y = held[k]; }
                c.mod.push(y);
                float out = y;
                if (ch_ > 0.001f) out += ch_ * 0.7f * (c.mod.read(sr * (0.012f + 0.004f * wave(lfoA + off))) - y * 0.3f);
                if (fl > 0.001f) { const float t = c.mod.read(sr * (0.0027f + 0.0022f * wave(lfoB + off))); out += fl * 0.8f * t; }
                if (db > 0.001f) out += db * 0.75f * c.mod.read(sr * ((k ? 0.031f : 0.021f) + 0.0025f * wave(lfoC + (k ? 0.5f : 0.0f))));
                s[k] = out;
            }
            if (pa > 0.001f) { const float p = std::sin(2 * kPi * panPh) * pa; s[0] *= std::min(1.0f, 1.0f - p); s[1] *= std::min(1.0f, 1.0f + p); }
            const float eL = ch[0].echo.read(et), eR = ch[1].echo.read(et);
            ch[0].echo.push(ch[0].echoHp.hp(ch[0].echoLp.lp((s[0] + s[1]) * 0.5f * (on ? 1.0f : 0.0f) + eR * 0.45f)));
            ch[1].echo.push(ch[1].echoHp.hp(ch[1].echoLp.lp(eL * 0.9f)));
            s[0] += eL * ec; s[1] += eR * ec;
            L[i] += m * (s[0] - L[i]); R[i] += m * (s[1] - R[i]);
        }
    }
private:
    void advance(float& p, float hz) { p += hz / sr; if (p >= 1) p -= 1; }
    static float wave(float p) { return std::sin(2 * kPi * p); }
    struct Ch { Biquad hp1, hp2, lp1, lp2, pk; SoftClip clip; DcBlock dc; DelayLine mod, echo; OnePole echoLp, echoHp; } ch[2];
    float sr = 48000, lfoA = 0, lfoB = 0, lfoC = 0, panPh = 0, held[2] {}; int count = 0, filter = -1;
    Smooth mix, sat, cho, fla, dbl, pan, echo, echoT, filtMix;
};

class Space {
public:
    static constexpr int N = 8;
    void prepare(float s) {
        sr = s;
        for (auto& l : lines) l.prepare(int(sr * 0.2f));
        for (auto& l : diff) l.prepare(int(sr * 0.03f));
        for (auto& l : pre) l.prepare(int(sr * 0.25f));
        for (auto& l : dly) l.prepare(int(sr * 6.5f));
        for (auto& d : damp) d.reset();
        for (int k = 0; k < 2; ++k) { dLp[k].reset(); dHp[k].reset(); dHp[k].setFreq(140, sr); revHp[k].reset(); revHp[k].setFreq(150, sr); }
        revMix.prepare(sr); dlyMix.prepare(sr); fb.prepare(sr); preT.prepare(sr, 0.1f); dlyT.prepare(sr, 0.15f); size.prepare(sr, 0.2f); ping.prepare(sr);
        env = 0; duckGain = 1; wow = 0; lfo = 0;
    }
    void process(float* L, float* R, int num, const float* v, double bpm) {
        struct T { float size, diffusion, damp; };
        static const T types[] = { { 1.55f, 0.68f, 7500 }, { 0.85f, 0.75f, 12000 }, { 0.45f, 0.6f, 6500 }, { 0.95f, 0.7f, 8500 }, { 0.28f, 0.55f, 9500 } };
        static const float base[N] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0719f, 0.0797f };
        static const float dt[4] = { 0.0047f, 0.0036f, 0.0127f, 0.0093f };
        const T t = types[std::max(0, std::min(int(v[pRevType]), 4))];
        const bool revOn = v[pRevOn] > 0.5f, dlyOn = v[pDlyOn] > 0.5f, tapeD = int(v[pDlyType]) == 0;
        const float tone = v[pRevTone] * 0.01f;
        for (auto& d : damp) d.setFreq(t.damp * (0.25f + tone), sr);
        for (int k = 0; k < 2; ++k) dLp[k].setFreq(tapeD ? 3800.0f : 14000.0f, sr);
        const float delayTime = std::min(6.0f, divisionSeconds(int(v[pDlyRate]), bpm)) * sr;
        for (int i = 0; i < num; ++i) {
            const float l = L[i], r = R[i], peak = std::max(std::fabs(l), std::fabs(r));
            env += (peak > env ? timeCoef(0.005f, sr) : timeCoef(0.25f, sr)) * (peak - env);
            const float dg = 1.0f - v[pDuck] * 0.01f * 0.92f * clampf((gainToDb(env) + 42.0f) / 24.0f, 0.0f, 1.0f);
            duckGain += timeCoef(0.02f, sr) * (dg - duckGain);
            // Delay
            lfo += 0.55f / sr; if (lfo >= 1) lfo -= 1;
            const float time = dlyT.next(delayTime) + (tapeD ? std::sin(2 * kPi * lfo) * sr * 0.0012f : 0.0f);
            float e0 = dly[0].read(time), e1 = dly[1].read(time);
            const float f = fb.next(v[pDlyFb] * 0.01f), pp = ping.next(v[pDlyPing] > 0.5f ? 1.0f : 0.0f);
            const float send = dlyOn ? 1.0f : 0.0f, mono = 0.5f * (l + r);
            float in0 = send * (l + pp * (mono - l)) + f * (e0 + pp * (e1 - e0));
            float in1 = send * (r * (1 - pp)) + f * (e1 + pp * (e0 - e1));
            if (tapeD) { in0 = std::tanh(in0); in1 = std::tanh(in1); }
            dly[0].push(dHp[0].hp(dLp[0].lp(in0))); dly[1].push(dHp[1].hp(dLp[1].lp(in1)));
            // Reverb: pre-delay, difusión y red de retardos realimentada.
            const float rs = revOn ? 1.0f : 0.0f;
            pre[0].push(revHp[0].hp(l) * rs); pre[1].push(revHp[1].hp(r) * rs);
            const float pd = 1.0f + preT.next(v[pRevPre] * 0.001f * sr);
            float x[2] = { pre[0].read(pd), pre[1].read(pd) };
            for (int a = 0; a < 4; ++a) {
                float& s = x[a & 1]; const float z = diff[a].read(dt[a] * sr), y = z - t.diffusion * s;
                diff[a].push(s + t.diffusion * y); s = y;
            }
            const float sz = size.next(t.size);
            float o[N], sum = 0;
            for (int k = 0; k < N; ++k) {
                const float len = base[k] * sz * sr + std::sin(2 * kPi * (lfo + float(k) / N)) * 6.0f;
                const float g = std::pow(10.0f, -3.0f * base[k] * sz / std::max(0.1f, v[pRevDecay]));
                o[k] = damp[k].lp(lines[k].read(len)) * g; sum += o[k];
            }
            for (int k = 0; k < N; ++k) lines[k].push(o[k] - sum * (2.0f / N) + x[k & 1] * 0.5f);
            const float wl = (o[0] - o[2] + o[4] - o[6]) * 0.9f, wr = (o[1] - o[3] + o[5] - o[7]) * 0.9f;
            const float rm = revMix.next(revOn ? v[pRevMix] * 0.01f : 0.0f), dm = dlyMix.next(dlyOn ? v[pDlyMix] * 0.01f : 0.0f);
            L[i] = l + duckGain * (wl * rm * 1.6f + e0 * dm * 1.4f);
            R[i] = r + duckGain * (wr * rm * 1.6f + e1 * dm * 1.4f);
        }
    }
private:
    float sr = 48000, env = 0, duckGain = 1, wow = 0, lfo = 0;
    DelayLine lines[N], diff[4], pre[2], dly[2]; OnePole damp[N], dLp[2], dHp[2], revHp[2];
    Smooth revMix, dlyMix, fb, preT, dlyT, size, ping;
};
} // namespace cm
