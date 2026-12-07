// Testes dos modulos compartilhados do CHRONOS (pitch, difusor, quantizador, compressor, valvula/oversampling, euclidiano, banco espectral).
#include <cstdio>
#include <vector>
#include "Chronos/Modules.h"
using namespace chronos;
static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA linha %d: %s\n", __LINE__, #c); } } while (0)
#define NEAR(a, b, tol) do { ++checks; const double _a = (a), _b = (b); if (!(std::fabs(_a - _b) <= (tol))) { ++fails; std::printf("FALHA linha %d: %s=%.6f esperado %.6f (tol %g)\n", __LINE__, #a, _a, _b, (double) (tol)); } } while (0)
static uint32_t rs = 777; static float rnd() { rs = rs * 1664525u + 1013904223u; return (float) (rs >> 8) / 8388608.f - 1.f; }
// frequencia dominante por cruzamentos de zero (sinal senoidal, ruido baixo)
static double zcFreq(const std::vector<float>& y, size_t a, size_t b, double fs) { int z = 0; for (size_t i = a + 1; i < b; ++i) if ((y[i - 1] < 0) != (y[i] < 0)) ++z; return 0.5 * z * fs / (double) (b - a); }
int main() {
    const double fs = 48000;
    { for (float st : { 12.f, -12.f, 7.f }) { PitchShifter ps; ps.prepare(fs); ps.setSemitones(st); std::vector<float> y(48000); for (size_t i = 0; i < y.size(); ++i) y[i] = ps.tick(0.5f * std::sin(2 * kPi * 1000.0 * (double) i / fs));
        NEAR(zcFreq(y, 12000, 48000, fs), 1000.0 * std::pow(2.0, st / 12.0), 15.0); } }              // +12 st => 2000 Hz, -12 => 500 Hz, +7 => 1498 Hz
    { PitchShifter ps; ps.prepare(fs); ps.setSemitones(0); double ei = 0, eo = 0; std::vector<float> x(48000), y(48000); for (size_t i = 0; i < x.size(); ++i) { x[i] = rnd() * 0.5f; y[i] = ps.tick(x[i]); } for (size_t i = 12000; i < x.size(); ++i) { ei += x[i] * x[i]; eo += y[i] * y[i]; } CHECK(eo / ei > 0.5 && eo / ei < 1.6); }   // sem deslocamento: energia preservada
    { Diffuser d; d.prepare(fs, 0); double ei = 0, eo = 0; for (int i = 0; i < 48000; ++i) { const float x = i == 0 ? 1.f : 0.f; const float y = d.tick(x, 1.f); ei += x * x; eo += y * y; } NEAR(eo / ei, 1.0, 0.02);     // all-pass: energia preservada
      Diffuser e; e.prepare(fs, 0); int nz = 0; for (int i = 0; i < 4000; ++i) if (std::fabs(e.tick(i == 0 ? 1.f : 0.f, 1.f)) > 1e-4f) ++nz; CHECK(nz > 20);   // espalha o impulso
      Diffuser z; z.prepare(fs, 0); NEAR(z.tick(0.7f, 0.f), 0.7f, 1e-9); }
    { Quantizer q; q.prepare(fs); std::vector<float> lv; for (int i = 0; i < 20000; ++i) { const float y = q.tick(0.9f * std::sin(2 * kPi * 440.0 * i / fs), 4, 1); bool f = false; for (float v : lv) if (v == y) f = true; if (!f) lv.push_back(y); } CHECK(lv.size() <= 16 && lv.size() >= 8);   // 4 bits: no maximo 16 niveis
      Quantizer p; p.prepare(fs); NEAR(p.tick(0.123456f, 24, 1), 0.123456f, 1e-9);
      Quantizer h; h.prepare(fs); int changes = 0; float last = 9; for (int i = 0; i < 4000; ++i) { const float y = h.tick(0.5f * std::sin(2 * kPi * 2000.0 * i / fs), 24, 8); if (y != last) ++changes; last = y; } CHECK(changes <= 4000 / 8 + 2); }   // divisor 8: saida so muda a cada 8 amostras
    { SoftCompressor c; c.prepare(fs); float mx = 0, quiet = 0; for (int i = 0; i < 24000; ++i) { const float x = 0.9f * std::sin(2 * kPi * 220.0 * i / fs); const float y = c.tick(x); if (i > 12000) mx = std::max(mx, std::fabs(y)); } SoftCompressor d; d.prepare(fs); for (int i = 0; i < 24000; ++i) { const float y = d.tick(0.01f * std::sin(2 * kPi * 220.0 * i / fs)); if (i > 12000) quiet = std::max(quiet, std::fabs(y)); }
      CHECK(mx < 0.7f); NEAR(quiet, 0.01, 0.0008); }       // sinal forte comprimido; sinal fraco intacto
    // oversampler: ida e volta preserva um seno com o atraso anunciado e sem estourar
    for (int os = 1; os <= 3; ++os) { ValveStage v; v.prepare(fs); v.setup(0.f, 0.f, 0.f, 1, os); const double lat = ValveStage::latencyFor(os); std::vector<float> y(24000), x(24000);
        for (size_t i = 0; i < y.size(); ++i) { x[i] = 0.3f * std::sin(2 * kPi * 1000.0 * (double) i / fs); float l = x[i], r = x[i]; v.tick(l, r); y[i] = l; }
        double best = 1e9; int bl = 0; for (int dl = 0; dl < 40; ++dl) { double e = 0; for (size_t i = 8000; i < 16000; ++i) { const double d = (double) y[i] - 0.3 * std::sin(2 * kPi * 1000.0 * ((double) i - dl) / fs); e += d * d; } if (e < best) { best = e; bl = dl; } }
        NEAR(bl, lat, 1.01); CHECK(best / 8000 < 0.003); }
    { for (int os : { 0, 2 }) { auto lvl = [&](float drive) { ValveStage v; v.prepare(fs); v.setup(drive, 0.5f, 0.f, 1, os); double e = 0; for (int i = 0; i < 24000; ++i) { float l = 0.25f * std::sin(2 * kPi * 440.0 * i / fs), r = l; v.tick(l, r); if (i > 12000) e += (double) l * l; } return std::sqrt(e / 12000); };
        const double a = lvl(0.f), b = lvl(1.f); CHECK(std::fabs(20 * std::log10(b / a)) < 4.0); } }   // compensacao de ganho: drive 0 -> 100 muda o nivel menos de 4 dB
    { ValveStage v; v.prepare(fs); v.setup(1.f, 0.f, 80.f, 1, 0); double m = 0; for (int i = 0; i < 48000; ++i) { float l = 0.3f * std::sin(2 * kPi * 220.0 * i / fs), r = l; v.tick(l, r); if (i > 24000) m += l; } CHECK(std::fabs(m / 24000) < 0.01); }   // bias assimetrico NAO deixa DC na saida
    { bool p[64]; bjorklund(8, 3, 0, p); const char* e38 = "x..x..x."; for (int i = 0; i < 8; ++i) CHECK(p[i] == (e38[i] == 'x'));
      bjorklund(8, 5, 0, p); const char* e58 = "x.xx.xx."; for (int i = 0; i < 8; ++i) CHECK(p[i] == (e58[i] == 'x'));
      { int bad = 0; for (int st = 1; st <= 64; ++st) for (int h = 0; h <= st; ++h) { bool q[64]; bjorklund(st, h, 0, q); int c = 0; for (int i = 0; i < st; ++i) c += q[i]; if (c != h) ++bad; } CHECK(bad == 0); }   // todas as combinacoes euclidianas (1..64 passos) tem exatamente 'hits' pulsos
      int n = 0; for (int i = 0; i < 8; ++i) n += p[i]; CHECK(n == 5); bjorklund(16, 5, 0, p); n = 0; for (int i = 0; i < 16; ++i) n += p[i]; CHECK(n == 5); CHECK(p[0]);
      bjorklund(8, 3, 1, p); CHECK(!p[0] && p[1] && p[4] && p[7]); bjorklund(64, 64, 0, p); n = 0; for (int i = 0; i < 64; ++i) n += p[i]; CHECK(n == 64); bjorklund(8, 0, 0, p); n = 0; for (int i = 0; i < 8; ++i) n += p[i]; CHECK(n == 0); }
    { BandSplit b; b.prepare(fs); double ei = 0, eo = 0; for (int i = 0; i < 96000; ++i) { const float x = rnd() * 0.5f; float bd[6]; b.split(0, x, bd); float s = 0; for (int k = 0; k < 6; ++k) s += bd[k]; if (i > 24000) { ei += (double) x * x; eo += (double) s * s; } }
      NEAR(10 * std::log10(eo / ei), 0.0, 0.3); }                                                  // soma das 6 bandas ~ plana (reconstrucao)
    { BandSplit b; b.prepare(fs); double e[6] = { 0, 0, 0, 0, 0, 0 }; for (int i = 0; i < 48000; ++i) { const float x = 0.5f * std::sin(2 * kPi * 2000.0 * i / fs); float bd[6]; b.split(0, x, bd); if (i > 12000) for (int k = 0; k < 6; ++k) e[k] += (double) bd[k] * bd[k]; }
      int mx = 0; for (int k = 1; k < 6; ++k) if (e[k] > e[mx]) mx = k; CHECK(mx == 3); }       // 2 kHz cai na banda 4 (1-3 kHz)
    std::printf("modulos: %d verificacoes, %d falha(s)\n", checks, fails); return fails ? 1 : 0;
}
