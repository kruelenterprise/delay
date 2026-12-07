#pragma once
// Taps FEEDFORWARD programados (ate 32 por instancia, soma de designer + sequenciador): diferentes dos ecos recursivos.
// Cada tap: destino (engine A/B), offset, ganho, pan, pitch/detune (pool de 4 vozes de pitch por engine), low/high cut, saturacao, mute/solo, probabilidade por ciclo.
// Echo Evolution Matrix: 6 curvas (volume, brilho, saturacao, difusao, pitch, abertura estereo) avaliadas na posicao do tap (ordenado por offset).
#include "Dsp.h"
#include "Modules.h"
#include "Params.h"
#include <array>
namespace chronos {
constexpr int kMaxTaps = 32;
struct Tap { bool on = false, mute = false, solo = false; float offsetMs = 0, gainDb = 0, pan = 0, pitch = 0, detune = 0, low = 20, high = 20000, diffusion = 0, saturation = 0, prob = 100; int engine = 0; };
struct TapSet { std::array<Tap, kMaxTaps> t{}; };
struct EvoCurve { int n = 2; std::array<float, 8> x{ 0, 1 }, y{ 1, 1 }; };
struct EvoData { std::array<EvoCurve, 6> c; EvoData() { const float d[6] = { 1, 1, 0, 0, 0.5f, 0.5f }; for (int i = 0; i < 6; ++i) { c[(size_t) i].y[0] = c[(size_t) i].y[1] = d[i]; } } };   // 0 volume 1 brilho 2 saturacao 3 difusao 4 pitch 5 abertura
inline float evoAt(const EvoCurve& c, float pos) {
    if (c.n < 2) return c.y[0];
    pos = std::max(0.f, std::min(1.f, pos));
    if (pos <= c.x[0]) return c.y[0];
    for (int i = 1; i < c.n; ++i) if (pos <= c.x[(size_t) i]) { const float a = c.x[(size_t) i - 1], b = c.x[(size_t) i]; const float t = b > a ? (pos - a) / (b - a) : 0.f; return c.y[(size_t) i - 1] + (c.y[(size_t) i] - c.y[(size_t) i - 1]) * t; }
    return c.y[(size_t) c.n - 1];
}
class TapBank {
public:
    void prepare(double fs_) {
        fs = fs_; cap = (size_t) std::ceil(kMaxDelayMs * 0.001 * fs) + 8; size_t n = 16; while (n < cap + 8) n <<= 1; b.assign(n, 0.f); mask = n - 1; w = 0;
        for (auto& e : vs) for (auto& v : e) for (auto& c : v) c.prepare(fs, 40.0);
        gateCoef = (float) (1.0 - std::exp(-1.0 / (0.005 * fs))); setTaps(TapSet(), nullptr);
    }
    // monta os taps ativos (pode ser chamado no audio: sem alocacao). evo=nullptr => sem evolucao.
    void setTaps(const TapSet& s, const EvoData* evo) {
        bool anySolo = false; for (auto& t : s.t) if (t.on && t.solo) anySolo = true;
        std::array<int, kMaxTaps> idx{}; int m = 0; for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.t[(size_t) i]; if (!t.on || t.mute || (anySolo && !t.solo)) continue; idx[(size_t) m++] = i; }
        for (int i = 1; i < m; ++i) { const int k = idx[(size_t) i]; int j = i - 1; while (j >= 0 && s.t[(size_t) idx[(size_t) j]].offsetMs > s.t[(size_t) k].offsetMs) { idx[(size_t) j + 1] = idx[(size_t) j]; --j; } idx[(size_t) j + 1] = k; }   // por offset (posicao na evolucao)
        // pool de 4 vozes de pitch: valores distintos (centesimos de semitom), os demais caem no mais proximo
        std::array<float, 4> pv{}; int np = 0; for (int i = 0; i < m; ++i) { const Tap& t = s.t[(size_t) idx[(size_t) i]]; float st = t.pitch + t.detune * 0.01f; if (evo && evo->c[4].n >= 2) st += (evoAt(evo->c[4], m > 1 ? (float) i / (float) (m - 1) : 0.f) - 0.5f) * 24.f; if (std::fabs(st) < 0.005f) continue; bool f = false; for (int k = 0; k < np; ++k) if (std::fabs(pv[(size_t) k] - st) < 0.005f) f = true; if (!f && np < 4) pv[(size_t) np++] = st; }
        for (int e = 0; e < 2; ++e) for (int v = 0; v < 4; ++v) for (int c = 0; c < 2; ++c) vs[(size_t) e][(size_t) v][(size_t) c].setSemitones(v < np ? pv[(size_t) v] : 0.f);
        n = 0; double sq = 0; std::array<float, kMaxTaps> gains{};
        for (int i = 0; i < m; ++i) { const Tap& t = s.t[(size_t) idx[(size_t) i]]; const float pos = m > 1 ? (float) i / (float) (m - 1) : 0.f; float g = dbToLin(std::max(-60.f, std::min(6.f, t.gainDb))); if (evo) g *= evoAt(evo->c[0], pos); gains[(size_t) i] = g; sq += (double) g * g; }
        const float norm = (float) (1.0 / std::max(1.0, std::sqrt(sq)));
        for (int i = 0; i < m; ++i) {
            const Tap& t = s.t[(size_t) idx[(size_t) i]]; const float pos = m > 1 ? (float) i / (float) (m - 1) : 0.f; A& a = act[(size_t) n]; const bool same = a.src == idx[(size_t) i] && n < prevN;
            float pan = t.pan, sat = t.saturation * 0.01f, high = t.high, st = t.pitch + t.detune * 0.01f;
            if (evo) { pan *= 2.f * evoAt(evo->c[5], pos); pan = std::max(-100.f, std::min(100.f, pan)); sat = std::max(sat, evoAt(evo->c[2], pos)); high = std::min(high, 500.f * std::pow(40.f, evoAt(evo->c[1], pos))); st += (evoAt(evo->c[4], pos) - 0.5f) * 24.f; }
            a.src = idx[(size_t) i]; a.d = std::max(0.0, std::min(kMaxDelayMs, (double) t.offsetMs)) * 0.001 * fs; a.engine = t.engine ? 1 : 0; a.prob = t.prob;
            const float ang = (std::max(-100.f, std::min(100.f, pan)) * 0.01f + 1.f) * (float) (kPi / 4); const float g = gains[(size_t) i] * norm; a.gl = g * std::cos(ang) * 1.41421356f; a.gr = g * std::sin(ang) * 1.41421356f;
            a.hpOn = t.low > 20.5f; a.lpOn = high < 19500.f; if (a.hpOn) a.hp.setCut(t.low, fs); if (a.lpOn) a.lp.setCut(high, fs); a.satK = 1.f + 4.f * sat; a.sat = sat > 0.001f;
            a.voice = -1; if (std::fabs(st) >= 0.005f) { float bd = 1e9f; for (int k = 0; k < np; ++k) { const float e = std::fabs(pv[(size_t) k] - st); if (e < bd) { bd = e; a.voice = k; } } }
            if (!same) { a.hp = OnePole(); a.lp = OnePole(); a.gate = a.gateT = 1.f; } ++n;
        }
        prevN = n;
    }
    // sorteia, a cada ciclo, quais taps soam (probabilidade por passo); semente deterministica
    void redraw(Rng& r) { for (int i = 0; i < n; ++i) act[(size_t) i].gateT = (r.uni() * 100.f < act[(size_t) i].prob) ? 1.f : 0.f; }
    int activeCount() const { return n; }
    void clear() { std::fill(b.begin(), b.end(), 0.f); for (auto& e : vs) for (auto& v : e) for (auto& c : v) c.reset(); }
    bool clearChunk(size_t& pos, size_t cnt) { const size_t e = std::min(b.size(), pos + cnt); for (size_t i = pos; i < e; ++i) b[i] = 0.f; pos = e; return pos >= b.size(); }
    size_t bufferSize() const { return b.size(); }
    // entra a amostra (mono) e devolve a saida estereo de cada engine: out[engine][canal]
    void tick(float inMono, float out[2][2]) {
        b[w & mask] = inMono; ++w; out[0][0] = out[0][1] = out[1][0] = out[1][1] = 0; float vin[2][4][2] = {};
        for (int i = 0; i < n; ++i) {
            A& a = act[(size_t) i]; const size_t k = (size_t) a.d; const float f = (float) (a.d - (double) k);
            float s = b[(w - 1 - k) & mask] * (1.f - f) + b[(w - 2 - k) & mask] * f;
            if (a.hpOn) s = a.hp.hp(s);
            if (a.lpOn) s = a.lp.lp(s);
            if (a.sat) s = std::tanh(a.satK * s) / a.satK;
            a.gate += (a.gateT - a.gate) * gateCoef; s *= a.gate;
            if (a.voice < 0) { out[a.engine][0] += s * a.gl; out[a.engine][1] += s * a.gr; } else { vin[a.engine][a.voice][0] += s * a.gl; vin[a.engine][a.voice][1] += s * a.gr; }
        }
        for (int e = 0; e < 2; ++e) for (int v = 0; v < 4; ++v) for (int c = 0; c < 2; ++c) if (vin[e][v][c] != 0.f || voiceBusy[e][v]) out[e][c] += vs[(size_t) e][(size_t) v][(size_t) c].tick(vin[e][v][c]);
        for (int e = 0; e < 2; ++e) for (int v = 0; v < 4; ++v) voiceBusy[e][v] = voiceBusy[e][v] || (vin[e][v][0] != 0.f || vin[e][v][1] != 0.f);
    }
private:
    struct A { int src = -1, engine = 0, voice = -1; double d = 0; float gl = 0, gr = 0, prob = 100, gate = 1, gateT = 1, satK = 1; bool hpOn = false, lpOn = false, sat = false; OnePole hp, lp; };
    double fs = 48000; size_t cap = 0, mask = 0, w = 0; std::vector<float> b; int n = 0, prevN = 0; std::array<A, kMaxTaps> act; float gateCoef = 0.01f; bool voiceBusy[2][4] = {};
    std::array<std::array<std::array<PitchShifter, 2>, 4>, 2> vs;
};
} // namespace chronos
