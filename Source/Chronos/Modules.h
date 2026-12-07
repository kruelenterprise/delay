#pragma once
// Modulos de DSP compartilhados pelos 30 modos (spec s.3: "configuracoes e modulos DSP compartilhados, nao 30 copias do motor").
// prepare() aloca; tudo o mais roda no caminho de audio sem alocar.
#include "Dsp.h"
#include <array>
#include <vector>
namespace chronos {
struct Rng { uint32_t s = 1; void seed(uint32_t x) { s = x * 2654435761u + 12345u; } uint32_t next() { s = s * 1664525u + 1013904223u; return s; } float uni() { return (float) (next() >> 8) / 16777216.f; } float bi() { return uni() * 2.f - 1.f; } };

// ---- trocador de tom: duas cabecas de leitura com janela de Hann em linha de atraso (latencia ~ janela/2). Linear no sinal => somas de entradas podem passar por ele.
class PitchShifter {
public:
    void prepare(double fs, double windowMs = 60.0) { W = std::max(64.0, windowMs * 0.001 * fs); line.prepare((size_t) W + 16); phase = 0; }
    void reset() { std::fill(line.b.begin(), line.b.end(), 0.f); phase = 0; }
    void setSemitones(float st, float cents = 0) { ratio = std::pow(2.0, ((double) st + (double) cents * 0.01) / 12.0); }
    float tick(float x) {
        line.push(x); const double d1 = phase * W, p2 = phase + 0.5 > 1.0 ? phase - 0.5 : phase + 0.5, d2 = p2 * W;
        const float w1 = 0.5f - 0.5f * std::cos(2 * kPi * phase), w2 = 1.f - w1;
        const float y = line.read(d1 + 2.0) * w1 + line.read(d2 + 2.0) * w2;
        phase += (1.0 - ratio) / W; phase -= std::floor(phase); return y;
    }
    int latency() const { return (int) (W * 0.5); }
private:
    FractionalDelay line; double W = 2880, phase = 0, ratio = 1;
};

// ---- difusor: 4 all-pass de Schroeder em serie (|H| = 1); amount mistura com o sinal direto (|H| <= 1)
class Diffuser {
public:
    void prepare(double fs, int seed) { static const double ms[4] = { 5.3, 7.9, 11.7, 16.1 }; for (int i = 0; i < 4; ++i) { const double m = ms[i] * (1.0 + 0.07 * (seed % 3)); d[(size_t) i].prepare((size_t) (m * 0.001 * fs) + 8); n[(size_t) i] = m * 0.001 * fs; } }
    void reset() { for (auto& l : d) std::fill(l.b.begin(), l.b.end(), 0.f); }
    float tick(float x, float amount) {
        if (amount <= 0.f) return x;
        const float g = 0.5f + 0.25f * amount; float v = x;
        for (size_t i = 0; i < 4; ++i) { const float z = d[i].read(std::max(2.0, std::floor(n[i]))); const float w = v - g * z; d[i].push(w); v = z + g * w; }
        return x + (v - x) * amount;
    }
private:
    std::array<FractionalDelay, 4> d; std::array<double, 4> n{};
};

// ---- quantizador "Vintage Digital": reducao de taxa (antialias de 2 polos + retencao) e de profundidade de bits
class Quantizer {
public:
    void prepare(double fs_) { fs = fs_; reset(); }
    void reset() { a = OnePole(); b = OnePole(); cnt = 0; held = 0; }
    float tick(float x, int bits, int div) {
        if (bits >= 24 && div <= 1) return x;
        if (div > 1) {
            a.setCut(0.45 * fs / div, fs); b.setCut(0.45 * fs / div, fs); x = b.lp(a.lp(x));
            if (cnt == 0) held = x;
            cnt = (cnt + 1) % div; x = held;
        }
        if (bits < 24) { const float q = (float) (1 << (std::min(bits, 23) - 1)); x = std::round(x * q) / q; }
        return x;
    }
private:
    double fs = 48000; OnePole a, b; int cnt = 0; float held = 0;
};

// ---- compressor suave (Studio Digital): feedforward, limiar -18 dB, razao 3:1, ataque 5 ms, liberacao 100 ms
class SoftCompressor {
public:
    void prepare(double fs) { atk = (float) (1 - std::exp(-1.0 / (0.005 * fs))); rel = (float) (1 - std::exp(-1.0 / (0.1 * fs))); env = 0; }
    float tick(float x) { const float a = std::fabs(x); env += (a - env) * (a > env ? atk : rel); const float thr = 0.1259f; if (env <= thr) return x; return x * std::pow(env / thr, 1.f / 3.f - 1.f); }
private:
    float atk = 0.01f, rel = 0.001f, env = 0;
};

// ---- oversampling 2x por estagio (FIR half-band de 31 pontos, fase linear). Latencia de ida e volta de um estagio = 15 amostras da taxa baixa daquele estagio... (30 na taxa alta)
class HalfBand {
public:
    HalfBand() { const int N = 31, c = 15; double sum = 0; for (int i = 0; i < N; ++i) { const int k = i - c; double v = (k == 0) ? 0.5 : (k % 2 == 0 ? 0.0 : std::sin(kPi * k / 2.0) / (kPi * k)); v *= 0.42 - 0.5 * std::cos(2 * kPi * i / (N - 1)) + 0.08 * std::cos(4 * kPi * i / (N - 1)); h[(size_t) i] = (float) v; sum += v; }
        for (auto& v : h) v = (float) (v / sum); }   // ganho DC unitario
    void reset() { z.fill(0.f); }
    static constexpr int kDelay = 15;                 // atraso do filtro, em amostras da taxa alta
    // entra 1 amostra (taxa baixa), sai 2 (taxa alta)
    void up(float x, float& y0, float& y1) { push(x); y0 = 2.f * dot(); push(0.f); y1 = 2.f * dot(); }
    // entram 2 amostras (taxa alta), sai 1 (taxa baixa)
    float down(float a, float b) { push(a); push(b); return dot(); }
private:
    void push(float v) { for (int i = 30; i > 0; --i) z[(size_t) i] = z[(size_t) i - 1]; z[0] = v; }
    float dot() const { float s = 0; for (int i = 0; i < 31; ++i) s += h[(size_t) i] * z[(size_t) i]; return s; }
    std::array<float, 31> h{}, z{};
};

// ---- estagio de valvula: ganho de entrada, waveshaper assimetrico (bias), bloqueio de DC, filtro de calor, compensacao de ganho, oversampling 1/2/4/8x
class ValveStage {
public:
    void prepare(double fs_) { fs = fs_; reset(); }
    void reset() { for (auto& s : up) for (auto& h : s) h.reset(); for (auto& s : dn) for (auto& h : s) h.reset(); dcL = dcR = OnePole(); wL = wR = OnePole(); }
    // retorna a latencia, em amostras da taxa base, introduzida por 'os' (0..3 => 1x,2x,4x,8x): cada estagio 2x acrescenta 30 amostras de FIR na taxa alta
    static double latencyFor(int os) { double l = 0; for (int s = 0; s < os; ++s) l += 30.0 / (double) (1 << (s + 1)); return l; }
    void setup(float drive01, float warmth01, float bias, int character, int os) {
        os_ = std::max(0, std::min(3, os)); const float k = character == 0 ? 0.6f : (character == 1 ? 1.0f : 1.8f);
        gain = 1.f + drive01 * 9.f * k; b = bias * 0.003f * k; ref = 1.f / std::max(0.3f, std::tanh(gain * 0.3f) / 0.3f); asym = character == 2 ? 1.5f : 1.f;
        const double rate = fs * (double) (1 << os_); wL.setCut(18000.0 - 15000.0 * warmth01, rate); wR.setCut(18000.0 - 15000.0 * warmth01, rate); dcL.setCut(10.0, rate); dcR.setCut(10.0, rate);
    }
    void tick(float& l, float& r) {
        if (os_ == 0) { l = shape(l, dcL, wL); r = shape(r, dcR, wR); return; }
        float bl[8], br[8]; bl[0] = l; br[0] = r; int n = 1;
        for (int s = 0; s < os_; ++s) { float tl[8], tr[8]; for (int i = 0; i < n; ++i) { up[0][(size_t) s].up(bl[i], tl[2 * i], tl[2 * i + 1]); up[1][(size_t) s].up(br[i], tr[2 * i], tr[2 * i + 1]); } n *= 2; for (int i = 0; i < n; ++i) { bl[i] = tl[i]; br[i] = tr[i]; } }
        for (int i = 0; i < n; ++i) { bl[i] = shape(bl[i], dcL, wL); br[i] = shape(br[i], dcR, wR); }
        for (int s = os_ - 1; s >= 0; --s) { float tl[8], tr[8]; for (int i = 0; i < n / 2; ++i) { tl[i] = dn[0][(size_t) s].down(bl[2 * i], bl[2 * i + 1]); tr[i] = dn[1][(size_t) s].down(br[2 * i], br[2 * i + 1]); } n /= 2; for (int i = 0; i < n; ++i) { bl[i] = tl[i]; br[i] = tr[i]; } }
        l = bl[0]; r = br[0];
    }
private:
    float shape(float x, OnePole& dc, OnePole& w) { const float v = x * gain; const float y = std::tanh(asym * (v + b)) - std::tanh(asym * b); return w.lp(dc.hp(y / asym)) * ref; }
    double fs = 48000; int os_ = 0; float gain = 1, b = 0, ref = 1, asym = 1; OnePole dcL, dcR, wL, wR; std::array<std::array<HalfBand, 3>, 2> up, dn;
};

// ---- Bjorklund / euclidiano: distribui 'hits' pulsos em 'steps' passos (rotacao positiva desloca para a direita)
inline void bjorklund(int steps, int hits, int rot, bool* out) {   // sem alocacao (arrays fixos): pode rodar em qualquer thread
    struct G { bool v[64]; int n = 0; };
    steps = std::max(1, std::min(64, steps)); hits = std::max(0, std::min(steps, hits));
    G A[64], B[64], R[64]; int na = hits, nb = steps - hits;
    for (int i = 0; i < na; ++i) { A[i].n = 1; A[i].v[0] = true; } for (int i = 0; i < nb; ++i) { B[i].n = 1; B[i].v[0] = false; }
    while (nb > 1 && na > 0) {
        const int n = std::min(na, nb);
        for (int i = 0; i < n; ++i) for (int k = 0; k < B[i].n; ++k) A[i].v[A[i].n++] = B[i].v[k];
        int nr = 0;
        if (na > nb) { for (int i = n; i < na; ++i) R[nr++] = A[i]; na = n; }
        else { for (int i = n; i < nb; ++i) R[nr++] = B[i]; }
        for (int i = 0; i < nr; ++i) B[i] = R[i];
        nb = nr;
    }
    bool seq[64]; int m = 0;
    for (int i = 0; i < na; ++i) for (int k = 0; k < A[i].n; ++k) seq[m++] = A[i].v[k];
    for (int i = 0; i < nb; ++i) for (int k = 0; k < B[i].n; ++k) seq[m++] = B[i].v[k];
    for (int i = 0; i < steps; ++i) out[((i + rot) % steps + steps) % steps] = seq[i];
}

// ---- banco espectral de 6 bandas (5 cruzamentos Linkwitz-Riley 4a ordem em arvore, com all-pass de compensacao de fase => soma plana)
class BandSplit {
public:
    static constexpr int kBands = 6;
    void prepare(double fs_) { fs = fs_; setCrossovers({ 80, 250, 1000, 3000, 8000 }); reset(); }
    void reset() { for (auto& s : st) for (auto& b : s) for (auto& q : b) q.clear(); }
    void setCrossovers(std::array<float, 5> f) {
        for (int i = 1; i < 5; ++i) f[(size_t) i] = std::max(f[(size_t) i], f[(size_t) i - 1] * 1.05f);
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 5; ++k) {
            const double fc = std::min<double>(f[(size_t) k], 0.45 * fs);
            for (int s = 0; s < 2; ++s) { st[(size_t) c][(size_t) k][(size_t) s].design(false, fc, fs); st[(size_t) c][(size_t) k][(size_t) (2 + s)].design(true, fc, fs); }
            for (int j = 0; j < 5; ++j) { const double fj = std::min<double>(f[(size_t) j], 0.45 * fs); for (int s = 0; s < 2; ++s) { apS[(size_t) c][(size_t) k][(size_t) j][(size_t) s].design(false, fj, fs); apS[(size_t) c][(size_t) k][(size_t) j][(size_t) (2 + s)].design(true, fj, fs); } }
        }
    }
    // separa a amostra x do canal ch em 6 bandas; a soma das bandas e passa-tudo (modulo 1)
    void split(int ch, float x, float* band) {
        float rest = x; auto& S = st[(size_t) ch];
        for (int k = 0; k < 5; ++k) { const float lo = S[(size_t) k][1].tick(S[(size_t) k][0].tick(rest)), hi = S[(size_t) k][3].tick(S[(size_t) k][2].tick(rest)); band[k] = lo; rest = hi; }
        band[5] = rest;
        // compensacao: cada banda k passa por all-pass dos cruzamentos acima (k+1..4) ja que a banda mais alta atravessou todos os passa-altas
        for (int k = 0; k < 5; ++k) for (int j = k + 1; j < 5; ++j) band[k] = ap(ch, k, j, band[k]);
    }
private:
    float ap(int ch, int k, int j, float x) { auto& S = apS[(size_t) ch][(size_t) k][(size_t) j]; const float lo = S[1].tick(S[0].tick(x)), hi = S[3].tick(S[2].tick(x)); return lo + hi; }
private:
    double fs = 48000; std::array<std::array<std::array<Biquad, 4>, 5>, 2> st; std::array<std::array<std::array<std::array<Biquad, 4>, 5>, 5>, 2> apS;
};
} // namespace chronos
