#include "../Source/dsp/Chain.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace cm;

static int failures = 0;
#define CHECK(c, ...) do { bool ok_ = (c); std::printf("%s ", ok_ ? "ok  " : "FALLA"); std::printf(__VA_ARGS__); std::printf("\n"); if (!ok_) ++failures; } while (0)

static std::vector<float> defaults() { std::vector<float> v(kNumParams); for (int i = 0; i < kNumParams; ++i) v[size_t(i)] = paramDef(i).def; return v; }
static std::vector<float> clean() {
    auto v = defaults();
    for (int id : { pTuneOn, pPreOn, pEqOn, pDynOn, pAirOn, pFxOn, pRevOn, pDlyOn, pHarmOn }) v[size_t(id)] = 0;
    return v;
}
static std::vector<float> voiceSignal(float f0, float sr, int n) {
    std::vector<float> x((size_t) n); double ph = 0;
    for (int i = 0; i < n; ++i) { ph += f0 / sr; double s = 0; for (int h = 1; h <= 12; ++h) s += std::sin(2 * kPi * ph * h) / h; x[size_t(i)] = float(s * 0.15); }
    return x;
}
static float pitchOf(const std::vector<float>& x, float sr, size_t from) {
    // Autocorrelación normalizada con interpolación parabólica.
    const int w = 8192, lo = int(sr / 800), hi = int(sr / 75);
    std::vector<double> r((size_t) hi + 2, 0);
    for (int t = lo - 1; t <= hi + 1; ++t) { double a = 0, e1 = 0, e2 = 0; for (int i = 0; i < w; ++i) { double p = x[from + size_t(i)], q = x[from + size_t(i + t)]; a += p * q; e1 += p * p; e2 += q * q; } r[size_t(t)] = a / std::sqrt(e1 * e2 + 1e-20); }
    double mx = 0; for (int t = lo; t <= hi; ++t) mx = std::max(mx, r[size_t(t)]);
    for (int t = lo; t <= hi; ++t) if (r[size_t(t)] > 0.9 * mx && r[size_t(t)] >= r[size_t(t - 1)] && r[size_t(t)] >= r[size_t(t + 1)]) {
        double a = r[size_t(t - 1)], b = r[size_t(t)], c = r[size_t(t + 1)]; return float(sr / (t + 0.5 * (a - c) / (a - 2 * b + c))); }
    return 0;
}
struct Out { std::vector<float> l, r; bool finite = true; float peak = 0; };
static Out run(const std::vector<float>& x, std::vector<float> v, float sr, int mask = mAll) {
    Chain c; c.prepare(sr, mask); Out o; o.l = x; o.r = x;
    for (size_t s = 0; s < x.size(); s += 480) { int n = int(std::min<size_t>(480, x.size() - s)); c.process(o.l.data() + s, o.r.data() + s, n, v.data(), 100.0, -1.0); }
    for (size_t i = 0; i < x.size(); ++i) { if (!std::isfinite(o.l[i]) || !std::isfinite(o.r[i])) o.finite = false; o.peak = std::max(o.peak, std::fabs(o.l[i])); }
    return o;
}
static float cents(float a, float b) { return 1200 * std::log2(a / b); }

int main() {
    for (float sr : { 44100.0f, 48000.0f, 96000.0f }) {
        std::printf("--- %.0f Hz\n", sr);
        for (bool low : { false, true }) {
            for (float f0 : { 113.0f, 226.5f, 452.0f }) {
                auto x = voiceSignal(f0, sr, int(sr * 2));
                auto v = clean(); v[pTuneOn] = 1; v[pScale] = 0; v[pRetune] = 0; v[pHumanize] = 0; v[pLowLat] = low;
                auto o = run(x, v, sr);
                const float midi = 69 + 12 * std::log2(f0 / 440), target = 440 * std::pow(2.0f, (std::round(midi) - 69) / 12);
                const float got = pitchOf(o.l, sr, size_t(sr * 1.2f));
                CHECK(o.finite && std::fabs(cents(got, target)) < 12, "afinación %s %.1f -> %.2f Hz (meta %.2f)", low ? "baja lat." : "normal", f0, got, target);
            }
        }
    }
    const float sr = 48000;
    auto x = voiceSignal(220, sr, int(sr * 2));
    {   // Armonía: quinta arriba y octava abajo deben estar presentes.
        for (int choice : { 5, 1 }) {
            auto v = clean(); v[pHarmOn] = 1; v[pHarm1] = float(choice); v[pHarm2] = 0; v[pHarmWidth] = 100; v[pHarmLevel] = 0; v[pKey] = 9; v[pScale] = 2;
            auto o = run(x, v, sr, mTune); auto base = run(x, clean(), sr, mTune);
            std::vector<float> only(o.l.size()); for (size_t i = 0; i < only.size(); ++i) only[i] = o.l[i] - base.l[i];
            const float want = choice == 5 ? 329.63f : 110.0f, got = pitchOf(only, sr, 60000);
            CHECK(std::fabs(cents(got, want)) < 35, "armonía %d: %.1f Hz (meta %.1f)", choice, got, want);
        }
    }
    {   // Con todo apagado la salida es la entrada retrasada exactamente por la latencia declarada.
        for (bool low : { false, true }) {
            auto v = clean(); v[pLowLat] = low; auto o = run(x, v, sr); const int lat = VoiceStage::latencyFor(sr, low); float err = 0;
            for (size_t i = 20000; i < x.size(); ++i) err = std::max(err, std::fabs(o.l[i] - x[i - size_t(lat)]));
            CHECK(err < 1e-3f, "transparencia %s, latencia %d muestras, error %g", low ? "baja lat." : "normal", lat, err);
        }
        auto v = defaults(); v[pPower] = 0; auto o = run(x, v, sr); float err = 0; const int lat = VoiceStage::latencyFor(sr, false);
        for (size_t i = 20000; i < x.size(); ++i) err = std::max(err, std::fabs(o.l[i] - x[i - size_t(lat)]));
        CHECK(err < 1e-3f, "botón OFF devuelve la voz seca");
    }
    {   // Cada parámetro en sus extremos y valores aleatorios: sin NaN ni explosiones.
        auto shortX = voiceSignal(180, sr, 12000); bool ok = true; float worst = 0;
        for (int p = 0; p < kNumParams; ++p) for (float val : { paramDef(p).min, paramDef(p).max }) { auto v = defaults(); v[size_t(p)] = val; auto o = run(shortX, v, sr); ok &= o.finite; worst = std::max(worst, o.peak); }
        std::srand(7);
        for (int k = 0; k < 120; ++k) { auto v = defaults(); for (int p = 0; p < kNumParams; ++p) { const auto& d = paramDef(p); float val = d.min + (d.max - d.min) * float(std::rand()) / RAND_MAX; if (d.kind != Kind::Float) val = std::round(val); v[size_t(p)] = val; } auto o = run(shortX, v, sr); ok &= o.finite; worst = std::max(worst, o.peak); }
        CHECK(ok && worst < 200, "estabilidad (pico máximo %.1f)", worst);
    }
    {   auto v = defaults(); v[pRevDecay] = 10; v[pRevMix] = 100; v[pDlyFb] = 90; v[pDlyMix] = 100; v[pDuck] = 0;
        auto y = voiceSignal(200, sr, int(sr * 30)); std::fill(y.begin() + 48000, y.end(), 0.0f); auto o = run(y, v, sr);
        float tail = 0; for (size_t i = y.size() - 48000; i < y.size(); ++i) tail = std::max(tail, std::fabs(o.l[i]));
        CHECK(tail < 0.05f, "la cola de reverb/delay decae (%.5f)", tail); }
    {   auto y = voiceSignal(200, sr, int(sr * 10)); auto v = defaults(); v[pHarmOn] = 1;
        auto t0 = std::chrono::steady_clock::now(); run(y, v, sr); const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        CHECK(s < 5, "CPU: cadena completa con armonías = %.1f%% de tiempo real", s * 10); }
    std::printf("%d fallas\n", failures); return failures ? 1 : 0;
}
