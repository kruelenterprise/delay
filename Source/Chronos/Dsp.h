#pragma once
// Blocos de DSP do CHRONOS. Nada aqui aloca, trava ou escreve em disco no caminho de audio (so prepare() aloca).
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
namespace chronos {
constexpr double kPi = 3.14159265358979323846;
inline float fz(float x) { return std::fabs(x) < 1e-20f ? 0.f : x; }   // anti-denormal
inline float dbToLin(float d) { return std::pow(10.f, d / 20.f); }
// suaviza ganhos/parametros (evita zipper)
struct Smooth { float v = 0, c = 1; void setTime(double fs, double sec) { c = (float) (1.0 - std::exp(-1.0 / (sec * fs))); } void snap(float x) { v = x; } float tick(float t) { v += (t - v) * c; return v; } };
// limitador suave do laco de feedback: linear ate 0.9, depois curva que satura em 1.0 (inclinacao <= 1 em toda a faixa)
inline float softLimit(float x) { const float a = std::fabs(x); if (a <= 0.9f) return x; const float y = 0.9f + 0.1f * std::tanh((a - 0.9f) * 10.f); return x < 0 ? -y : y; }
// linha de atraso circular, leitura fracionaria Lagrange cubica. read(d) devolve in[n-d]; chame ANTES de push() do amostra n. d >= 2.
struct FractionalDelay {
    std::vector<float> b; size_t mask = 0, w = 0;
    void prepare(size_t maxSamples) { size_t n = 16; while (n < maxSamples + 8) n <<= 1; b.assign(n, 0.f); mask = n - 1; w = 0; }
    size_t size() const { return b.size(); }
    void push(float x) { b[w & mask] = x; ++w; }
    float read(double d) const {
        const double dm = std::max(2.0, std::min(d, (double) b.size() - 6.0)); const size_t i = (size_t) dm; const float t = (float) (dm - (double) i);
        const float s0 = b[(w - (i - 1)) & mask], s1 = b[(w - i) & mask], s2 = b[(w - (i + 1)) & mask], s3 = b[(w - (i + 2)) & mask];
        return -t * (t - 1) * (t - 2) / 6.f * s0 + (t + 1) * (t - 1) * (t - 2) / 2.f * s1 - (t + 1) * t * (t - 2) / 2.f * s2 + (t + 1) * t * (t - 1) / 6.f * s3;
    }
    bool clearChunk(size_t& pos, size_t cnt) { const size_t e = std::min(b.size(), pos + cnt); for (size_t i = pos; i < e; ++i) b[i] = 0.f; pos = e; return pos >= b.size(); }
    float at(size_t absIdx) const { return b[absIdx & mask]; }          // leitura por indice absoluto (glitch/stutter)
};
// filtro de 1 polo TPT: lp/hp com modulo <= 1 (necessario para a garantia de estabilidade do feedback)
struct OnePole {
    float G = 0, s = 0;
    void setCut(double fc, double fs) { const double g = std::tan(kPi * std::min(fc, 0.49 * fs) / fs); G = (float) (g / (1.0 + g)); }
    float lp(float x) { const float v = (x - s) * G, y = v + s; s = fz(y + v); return y; }
    float hp(float x) { return x - lp(x); }
};
struct Biquad {   // Butterworth 2a ordem (Q = 1/sqrt2); dois em cascata = Linkwitz-Riley 4a ordem
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void design(bool high, double fc, double fs, double Q = 0.70710678118) {
        const double w = 2 * kPi * std::min(fc, 0.49 * fs) / fs, c = std::cos(w), al = std::sin(w) / (2 * Q), a0 = 1 + al;
        if (high) { b0 = (float) ((1 + c) / 2 / a0); b1 = (float) (-(1 + c) / a0); } else { b0 = (float) ((1 - c) / 2 / a0); b1 = (float) ((1 - c) / a0); }
        b2 = b0; a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
    }
    float tick(float x) { const float y = b0 * x + z1; z1 = fz(b1 * x - a1 * y + z2); z2 = fz(b2 * x - a2 * y); return y; }
    void clear() { z1 = z2 = 0; }
};
// triple buffer SPSC sem lock: o escritor (UI) publica, o leitor (audio) pega o mais recente
template <class T> class Mailbox {
public:
    void publish(const T& v) { s[w] = v; w = m.exchange(w | 4, std::memory_order_acq_rel) & 3; }
    const T& read() { if (m.load(std::memory_order_acquire) & 4) r = m.exchange(r, std::memory_order_acq_rel) & 3; return s[r]; }
private:
    T s[3]; std::atomic<int> m{1}; int w = 0, r = 2;
};
} // namespace chronos
