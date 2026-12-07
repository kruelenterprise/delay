#pragma once
// Taps FEEDFORWARD programados (ate 32 por instancia): diferentes dos ecos recursivos. Cada tap: offset, ganho, pan, enable/mute/solo.
// Soma normalizada com headroom: 1/max(1, sqrt(soma dos ganhos^2)).
#include "Dsp.h"
#include "Params.h"
#include <array>
namespace chronos {
constexpr int kMaxTaps = 32;
struct Tap { bool on = false, mute = false, solo = false; float offsetMs = 0, gainDb = 0, pan = 0; };
struct TapSet { std::array<Tap, kMaxTaps> t{}; };
class TapBank {
public:
    void prepare(double fs_) { fs = fs_; cap = (size_t) std::ceil(kMaxDelayMs * 0.001 * fs) + 8; size_t n = 16; while (n < cap + 8) n <<= 1; b.assign(n, 0.f); mask = n - 1; w = 0; setTaps(TapSet()); }
    void setTaps(const TapSet& s) {
        bool anySolo = false; for (auto& t : s.t) if (t.on && t.solo) anySolo = true;
        n = 0; double sq = 0; for (auto& t : s.t) { if (!t.on || t.mute || (anySolo && !t.solo)) continue; const float g = dbToLin(std::max(-60.f, std::min(6.f, t.gainDb))); sq += (double) g * g; }
        const float norm = (float) (1.0 / std::max(1.0, std::sqrt(sq)));
        for (auto& t : s.t) { if (!t.on || t.mute || (anySolo && !t.solo)) continue;
            const float g = dbToLin(std::max(-60.f, std::min(6.f, t.gainDb))) * norm, a = ((std::max(-100.f, std::min(100.f, t.pan)) * 0.01f) + 1.f) * (float) (kPi / 4);
            d[(size_t) n] = std::max(0.0, std::min(kMaxDelayMs, (double) t.offsetMs)) * 0.001 * fs; gl[(size_t) n] = g * std::cos(a) * 1.41421356f; gr[(size_t) n] = g * std::sin(a) * 1.41421356f; ++n; }
    }
    void clear() { std::fill(b.begin(), b.end(), 0.f); }
    bool clearChunk(size_t& pos, size_t cnt) { const size_t e = std::min(b.size(), pos + cnt); for (size_t i = pos; i < e; ++i) b[i] = 0.f; pos = e; return pos >= b.size(); }
    size_t bufferSize() const { return b.size(); }
    void tick(float inMono, float& oL, float& oR) {   // entra a amostra e le (offset 0 = a propria entrada)
        b[w & mask] = inMono; ++w; float l = 0, r = 0;
        for (int i = 0; i < n; ++i) { const double pos = d[(size_t) i]; const size_t k = (size_t) pos; const float f = (float) (pos - (double) k);
            const float s = b[(w - 1 - k) & mask] * (1.f - f) + b[(w - 2 - k) & mask] * f; l += s * gl[(size_t) i]; r += s * gr[(size_t) i]; }
        oL = l; oR = r;
    }
private:
    double fs = 48000; size_t cap = 0, mask = 0, w = 0; std::vector<float> b; int n = 0; std::array<double, kMaxTaps> d{}; std::array<float, kMaxTaps> gl{}, gr{};
};
} // namespace chronos
