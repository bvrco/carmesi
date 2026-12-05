#pragma once
// Etapa de voz: detección de tono, afinación, armonías y formante.
#include "Common.h"
#include "Params.h"

namespace cm {

constexpr int kRing = 1 << 16, kMask = kRing - 1;

// YIN sobre señal diezmada, refinado a frecuencia de muestreo completa.
class PitchDetector {
public:
    void prepare(float sampleRate) {
        sr = sampleRate;
        dec = std::max(1, int(sr / 12000.0f)); dsr = sr / float(dec);
        tauMin = int(dsr / 1000.0f); tauMax = int(dsr / 70.0f) + 1; win = tauMax * 2;
        hist.assign((size_t) (win + tauMax + 1), 0.0f); lin = hist; d.assign((size_t) tauMax + 1, 0.0f);
        aa1.lowpass(1800, 0.54f, sr); aa2.lowpass(1800, 1.31f, sr);
        pos = count = hop = 0; period = 0; voiced = false;
    }
    // Devuelve true cuando hay un análisis nuevo.
    bool push(float x, const float* full, int64_t n) {
        float y = aa2.process(aa1.process(x));
        if (++count < dec) return false;
        count = 0;
        hist[(size_t) pos] = y; pos = (pos + 1) % int(hist.size());
        if (++hop < int(dsr * 0.005f)) return false;
        hop = 0; analyse(full, n); return true;
    }
    float period = 0; // en muestras (frecuencia completa)
    bool voiced = false;
private:
    void analyse(const float* full, int64_t n) {
        const int len = int(hist.size());
        for (int i = 0; i < len; ++i) lin[(size_t) i] = hist[(size_t) ((pos + i) % len)];
        float energy = 0;
        for (int i = len - win; i < len; ++i) energy += lin[(size_t) i] * lin[(size_t) i];
        if (energy / float(win) < 3.0e-6f) { voiced = false; return; }
        float running = 0; int best = -1; d[0] = 1;
        for (int t = 1; t <= tauMax; ++t) {
            float s = 0;
            for (int i = len - win; i < len; ++i) { float e = lin[(size_t) i] - lin[(size_t) (i - t)]; s += e * e; }
            running += s;
            d[(size_t) t] = running > 0 ? s * float(t) / running : 1.0f;
        }
        for (int t = std::max(2, tauMin); t < tauMax; ++t)
            if (d[(size_t) t] < 0.18f) { while (t + 1 < tauMax && d[(size_t) t + 1] < d[(size_t) t]) ++t; best = t; break; }
        if (best < 0) { voiced = false; return; }
        // Refinado en alta resolución alrededor del candidato.
        const int centre = best * dec, radius = dec + 1, w = std::min(2048, centre * 2);
        float vals[40]; int bi = 0; const int cnt = std::min(2 * radius + 1, 40);
        for (int k = 0; k < cnt; ++k) {
            int t = centre - radius + k; float s = 0;
            for (int i = 0; i < w; ++i) { float e = full[(n - i) & kMask] - full[(n - i - t) & kMask]; s += e * e; }
            vals[k] = s; if (s < vals[bi]) bi = k;
        }
        float t = float(centre - radius + bi);
        if (bi > 0 && bi < cnt - 1) {
            float a = vals[bi - 1], b = vals[bi], c = vals[bi + 1], den = a - 2 * b + c;
            if (den > 1.0e-12f) t += clampf(0.5f * (a - c) / den, -0.5f, 0.5f);
        }
        period = t; voiced = true;
    }
    float sr = 48000, dsr = 12000; int dec = 4, tauMin = 12, tauMax = 172, win = 344, pos = 0, count = 0, hop = 0;
    std::vector<float> hist, lin, d; Biquad aa1, aa2;
};

// Marcas de análisis sincronizadas con el periodo (compartidas por todas las voces).
struct Marks {
    static constexpr int N = 128;
    double pos[N] {}; float per[N] {}; bool isVoiced[N] {}; int head = 0, size = 0;
    void reset() { head = size = 0; }
    void update(const float* in, int64_t n, float T, bool voiced) {
        double last = size ? pos[(head + N - 1) % N] : double(n) - T * 2;
        if (double(n) - last > T * 8) last = double(n) - T * 2;
        const int search = voiced ? std::max(1, int(T * 0.2f)) : 0;
        while (last + T + search + 1 <= double(n)) {
            int64_t c = int64_t(last + T + 0.5), best = c;
            for (int64_t i = c - search; i <= c + search; ++i) if (in[i & kMask] > in[best & kMask]) best = i;
            double p = double(best);
            if (voiced) {
                float a = in[(best - 1) & kMask], b = in[best & kMask], cc = in[(best + 1) & kMask], den = a - 2 * b + cc;
                if (den < -1.0e-9f) p += clampf(0.5f * (a - cc) / den, -0.5f, 0.5f);
            }
            if (p <= last + T * 0.5) p = last + T;
            pos[head] = p; per[head] = T; isVoiced[head] = voiced; head = (head + 1) % N; size = std::min(size + 1, N);
            last = p;
        }
    }
    // Marca disponible más cercana a t cuyo grano ya está completo.
    int nearest(double t, double now, float formant) const {
        int best = -1; double bd = 1.0e18;
        for (int k = 1; k <= size; ++k) {
            int i = (head + N - k) % N;
            if (pos[i] + per[i] * formant + 2 > now) continue;
            double dist = std::fabs(pos[i] - t);
            if (dist < bd) { bd = dist; best = i; } else break;
        }
        return best;
    }
};

// TD-PSOLA: cambia el tono conservando (o desplazando) el formante.
class Psola {
public:
    void prepare() { acc.assign(kRing, 0.0f); norm.assign(kRing, 0.0f); next = -1; }
    float process(const float* in, const Marks& marks, int64_t n, int latency, float ratio, float formant) {
        const int64_t o = n - latency;
        if (next < 0 || next < double(o) - 4000) next = double(o) + 2;
        for (int guard = 0; guard < 8; ++guard) {
            int m = marks.nearest(next, double(n), formant);
            float T = m >= 0 ? marks.per[m] : 240.0f;
            if (next - T > double(o) + 1) break;
            if (m >= 0) addGrain(in, marks.pos[m], T, o, formant);
            next += T / (m >= 0 && marks.isVoiced[m] ? ratio : 1.0f);
        }
        const size_t i = size_t(o & kMask);
        float y = acc[i] / std::max(norm[i], 0.6f);
        acc[i] = norm[i] = 0;
        return y;
    }
private:
    void addGrain(const float* in, double mark, float T, int64_t o, float formant) {
        int64_t first = int64_t(std::ceil(next - T)), last = int64_t(std::floor(next + T));
        for (int64_t t = std::max(first, o); t <= last; ++t) {
            float k = float(double(t) - next);
            float w = 0.5f + 0.5f * std::cos(kPi * k / T);
            double r = mark + double(k * formant); int64_t ri = int64_t(std::floor(r)); float f = float(r - double(ri));
            float s = in[ri & kMask] + f * (in[(ri + 1) & kMask] - in[ri & kMask]);
            acc[size_t(t & kMask)] += w * s; norm[size_t(t & kMask)] += w;
        }
    }
    std::vector<float> acc, norm; double next = -1;
};

// Motor de baja latencia: línea de retardo con empalmes de un periodo.
class Splicer {
public:
    void prepare(float sr) { minD = sr * 0.002f; fadeMax = sr * 0.004f; d = minD * 2; fade = 0; }
    float process(const float* in, int64_t n, float T, float ratio) {
        d += 1.0f - ratio;
        if (fade <= 0) {
            if (d < minD)                 { old = d; d += T; fadeLen = fade = std::max(8.0f, std::min(T * 0.6f, fadeMax)); }
            else if (d > minD + T * 1.4f) { old = d; d -= T; fadeLen = fade = std::max(8.0f, std::min(T * 0.6f, fadeMax)); }
        } else old += 1.0f - ratio;
        float y = tap(in, n, d);
        if (fade > 0) { float g = fade / fadeLen; y = y * (1 - g) + tap(in, n, old) * g; fade -= 1; }
        return y;
    }
private:
    static float tap(const float* in, int64_t n, float delay) {
        double r = double(n) - double(std::max(delay, 1.0f)); int64_t i = int64_t(std::floor(r)); float f = float(r - double(i));
        return in[i & kMask] + f * (in[(i + 1) & kMask] - in[i & kMask]);
    }
    float d = 0, old = 0, fade = 0, fadeLen = 1, minD = 96, fadeMax = 192;
};

inline int countBits(int x) { int c = 0; for (; x; x >>= 1) c += x & 1; return c; }
inline int scaleMask(int scale) {
    static const int masks[] = { 0xFFF, 0xAB5, 0x5AD, 0x9AD, 0x295, 0x4A9, 0x4E9, 0x6AD, 0x6B5 };
    return masks[std::max(0, std::min(scale, 8))];
}
inline bool inScale(int midi, int key, int scale) { return (scaleMask(scale) >> (((midi - key) % 12 + 12) % 12)) & 1; }
inline int nearestInScale(float midi, int key, int scale) {
    int best = int(std::lround(midi)); float bd = 1.0e9f;
    for (int c = int(midi) - 7; c <= int(midi) + 8; ++c)
        if (inScale(c, key, scale) && std::fabs(float(c) - midi) < bd) { bd = std::fabs(float(c) - midi); best = c; }
    return best;
}
// Nota armónica según los grados de la escala (en cromática usa la escala mayor).
inline int harmonyNote(int note, int choice, int key, int scale) {
    if (choice == 1) return note - 12;
    if (choice == 7) return note + 12;
    static const int semis[] = { 0, -12, -4, 4, 5, 7, 9, 12 };
    static const int steps[] = { 0, 0, -2, 2, 3, 4, 5, 0 };
    const int count = countBits(scaleMask(scale));
    if (scale == 0 || count < 7) return nearestInScale(float(note + semis[choice]) + 0.01f, key, scale == 0 ? 1 : scale);
    int c = note, left = std::abs(steps[choice]), dir = steps[choice] > 0 ? 1 : -1;
    while (left > 0) { c += dir; if (inScale(c, key, scale)) --left; }
    return c;
}

class VoiceStage {
public:
    void prepare(float sampleRate) {
        sr = sampleRate; ring.assign(kRing, 0.0f); dryL.prepare(int(sr * 0.1f)); dryR.prepare(int(sr * 0.1f));
        det.prepare(sr); marks.reset();
        for (auto& p : psola) p.prepare();
        for (auto& s : splice) s.prepare(sr);
        n = kRing; T = sr / 200.0f; mix.prepare(sr, 0.015f); llMix.prepare(sr, 0.015f);
        corr = 0; slow = 0; held = 0; note = -1; phase = 0; rng = 12345; drift = driftTarget = 0; driftCount = 0;
        for (auto& r : ratios) r = 1;
        for (auto& h : harmGain) h.prepare(sr, 0.02f);
        detectedMidi = -1; targetMidi = -1;
    }
    static int latencyFor(float sr, bool lowLatency) { return int(sr * (lowLatency ? 0.006f : 0.036f)); }

    // v: valores de parámetros. allowTune/allowFormant dependen de la variante del plugin.
    void process(float* L, float* R, int num, const float* v, double bpm, double ppq, bool allowTune, bool allowFormant) {
        const bool tuneOn = allowTune && v[pTuneOn] > 0.5f, harmOn = allowTune && v[pHarmOn] > 0.5f;
        const bool low = v[pLowLat] > 0.5f, dubs = int(v[pTuneMode]) == 1;
        const bool fmtOn = allowFormant && v[pFxOn] > 0.5f && (std::fabs(v[pFormant]) > 0.01f || v[pFormMove] > 0.01f);
        const int key = int(v[pKey]), scale = int(v[pScale]);
        const int latN = latencyFor(sr, false), latL = latencyFor(sr, true);
        const float moveLen = divisionSeconds(int(v[pFormRate]), bpm);
        if (ppq >= 0) { double cyc = ppq * (60.0 / bpm) / moveLen; phase = float(cyc - std::floor(cyc)); }

        for (int i = 0; i < num; ++i, ++n) {
            const float mono = 0.5f * (L[i] + R[i]);
            ring[size_t(n & kMask)] = mono; dryL.push(L[i]); dryR.push(R[i]);
            if (det.push(mono, ring.data(), n)) updateTarget(key, scale);
            const bool voiced = det.voiced && det.period > 0;
            T += 0.01f * ((voiced ? det.period : sr * 0.005f) - T);
            marks.update(ring.data(), n, voiced ? T : sr * 0.005f, voiced);

            // Corrección en semitonos con velocidad de retune.
            float want = 0, retune = v[pRetune] * 0.001f;
            if (tuneOn && voiced && note >= 0) {
                const float midi = detectedMidi;
                held += 1.0f / sr;
                slow += timeCoef(0.12f, sr) * (midi - slow);
                const float centre = std::fabs(slow - float(note)) < 1.5f ? slow : midi;
                const float vib = midi - centre;
                float err = float(note) - centre;
                const float flex = v[pFlex] * 0.01f;
                if (flex > 0) err *= 1.0f - flex * clampf(std::fabs(err) * 2.0f, 0.0f, 1.0f);
                want = err;
                retune += v[pHumanize] * 0.01f * 0.35f * clampf((held - 0.15f) * 3.0f, 0.0f, 1.0f);
                vibExtra = vib * v[pVibrato] * 0.01f;
            } else vibExtra *= 0.999f;
            corr += timeCoef(retune, sr) * (want - corr);

            if (--driftCount <= 0) { driftCount = int(sr * 0.18f); driftTarget = random() * (dubs ? 0.16f : 0.0f); }
            drift += timeCoef(0.09f, sr) * (driftTarget - drift);

            phase += 1.0f / (moveLen * sr); if (phase >= 1) phase -= 1;
            const float fmtSemi = fmtOn ? clampf(v[pFormant] + v[pFormMove] * std::sin(2 * kPi * phase), -12.0f, 12.0f) : 0.0f;
            const float formant = std::pow(2.0f, fmtSemi / 12.0f);
            const float shift = tuneOn ? corr + vibExtra + drift : 0.0f;
            const float ratio = clampf(std::pow(2.0f, shift / 12.0f), 0.5f, 2.0f);
            const float lm = llMix.next(low ? 1.0f : 0.0f);

            // Voz principal: ambos motores corren siempre para cambiar de modo sin cortes.
            const float hi = psola[0].process(ring.data(), marks, n, latN, ratio, formant);
            const float lo = splice[0].process(ring.data(), n, T, ratio);
            const float wet = hi * (1 - lm) + lo * lm;
            const float m = mix.next((tuneOn || fmtOn) ? 1.0f : 0.0f);
            const float dl = dryL.read(float(latN + 1)) * (1 - lm) + dryL.read(float(latL + 1)) * lm;
            const float dr = dryR.read(float(latN + 1)) * (1 - lm) + dryR.read(float(latL + 1)) * lm;
            float outL = dl * (1 - m) + wet * m, outR = dr * (1 - m) + wet * m;

            for (int h = 0; h < 2; ++h) {
                const int choice = int(v[h == 0 ? pHarm1 : pHarm2]);
                const bool active = harmOn && choice > 0 && voiced && note >= 0;
                if (active) {
                    const float target = float(harmonyNote(note, choice, key, scale)) - detectedMidi + (tuneOn ? 0.0f : detectedMidi - float(note))
                                         + (h == 0 ? 0.07f : -0.07f) + drift;
                    ratios[h] += timeCoef(0.02f, sr) * (clampf(std::pow(2.0f, target / 12.0f), 0.45f, 2.2f) - ratios[h]);
                }
                const float g = harmGain[h].next(active ? dbToGain(v[pHarmLevel]) : 0.0f);
                const float a = psola[h + 1].process(ring.data(), marks, n, latN, ratios[h], formant);
                const float b = splice[h + 1].process(ring.data(), n, T, ratios[h]);
                const float y = (a * (1 - lm) + b * lm) * g;
                const float p = 0.5f + (h == 0 ? -0.5f : 0.5f) * v[pHarmWidth] * 0.01f;
                outL += y * std::cos(p * kPi * 0.5f) * 1.414f; outR += y * std::sin(p * kPi * 0.5f) * 1.414f;
            }
            L[i] = outL; R[i] = outR;
        }
    }
    float detectedMidi = -1; int targetMidi = -1; // para la pantalla
private:
    void updateTarget(int key, int scale) {
        if (!det.voiced || det.period <= 0) { held = 0; note = -1; targetMidi = -1; detectedMidi = -1; return; }
        const float midi = 69.0f + 12.0f * std::log2(sr / det.period / 440.0f);
        if (note < 0) { slow = midi; held = 0; }
        detectedMidi = midi;
        const int cand = nearestInScale(midi, key, scale);
        // Histéresis para que no salte entre dos notas.
        if (note < 0 || !inScale(note, key, scale) || (cand != note && std::fabs(midi - float(cand)) + 0.25f < std::fabs(midi - float(note)))) { note = cand; held = 0; }
        targetMidi = note;
    }
    float random() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) / float(1 << 23) - 1.0f; }

    float sr = 48000, T = 240, corr = 0, slow = 0, held = 0, vibExtra = 0, phase = 0, drift = 0, driftTarget = 0;
    int note = -1, driftCount = 0; uint32_t rng = 1; int64_t n = 0;
    std::vector<float> ring; DelayLine dryL, dryR; PitchDetector det; Marks marks;
    Psola psola[3]; Splicer splice[3]; float ratios[3] { 1, 1, 1 }; Smooth harmGain[2], mix, llMix;
};
} // namespace cm
