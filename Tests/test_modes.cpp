// Testes dos 30 modos do CHRONOS (Engine v2 + Processor v2). Cada verificacao mede o comportamento; nada e "esperado por construcao".
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>
#include <set>
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static std::atomic<long> gAllocs{0}; static std::atomic<bool> gCount{false};
void* operator new(std::size_t n) { if (gCount.load()) gAllocs.fetch_add(1); void* p = std::malloc(n ? n : 1); if (!p) throw std::bad_alloc(); return p; }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
#include "Chronos/Processor.h"
using namespace chronos;
static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA linha %d: %s\n", __LINE__, #c); } } while (0)
#define CHECKM(c, ...) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA linha %d: %s  ", __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static const double FS = 48000;
static void run(Processor& pr, std::vector<float>& L, std::vector<float>& R, int block = 256) { for (size_t i = 0; i < L.size(); i += (size_t) block) { const int n = (int) std::min((size_t) block, L.size() - i); pr.process(&L[i], &R[i], n); } }
static Params base(int mode, float timeMs = 100, float fb = 0) {
    Params p = Params::defaults(); p.set(gMix, 100); p.set(gBlend, 0); p.set(gRouting, Parallel); p.set(gTempoSrc, 1); p.set(gBpm, 120);
    for (int e = 0; e < 2; ++e) { p.set(engId(e, eMode), 9); p.set(engId(e, eFb), 0); p.set(engId(e, eHigh), 20000); p.set(engId(e, eLow), 20); p.set(engId(e, eModDepth), 0); }
    p.set(engId(0, eMode), (float) mode); p.set(engId(0, eTime), timeMs); p.set(engId(0, eFb), fb); return p;
}
static uint32_t rs = 777; static float rnd() { rs = rs * 1664525u + 1013904223u; return (float) (rs >> 8) / 8388608.f - 1.f; }
static std::vector<float> impulse(size_t n, float a = 0.5f) { std::vector<float> v(n, 0.f); v[0] = a; return v; }
static std::vector<float> sine(size_t n, double f, float a = 0.4f) { std::vector<float> v(n); for (size_t i = 0; i < n; ++i) v[i] = a * (float) std::sin(2 * M_PI * f * (double) i / FS); return v; }
static double rms(const std::vector<float>& v, size_t a, size_t b) { double s = 0; b = std::min(b, v.size()); if (b <= a) return 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt(s / (double) (b - a)); }
static double goertzel(const std::vector<float>& v, size_t a, size_t b, double f) { double re = 0, im = 0; for (size_t i = a; i < b; ++i) { const double w = 2 * M_PI * f * (double) i / FS; re += v[i] * std::cos(w); im -= v[i] * std::sin(w); } const double n = (double) (b - a); return (re * re + im * im) / (n * n); }
static size_t ms(double t) { return (size_t) std::llround(t * 0.001 * FS); }
// indices (em ms) dos grupos de picos acima do limite, separados por >= 5 ms
static std::vector<double> peaksMs(const std::vector<float>& v, float thr) { std::vector<double> r; long last = -100000; for (size_t i = 0; i < v.size(); ++i) if (std::fabs(v[i]) > thr) { if ((long) i - last > (long) ms(5)) r.push_back((double) i * 1000.0 / FS); last = (long) i; } return r; }
static bool has(const std::vector<double>& p, double t, double tol = 1.0) { for (double x : p) if (std::fabs(x - t) <= tol) return true; return false; }
static bool finiteOk(const std::vector<float>& v, float lim) { for (float x : v) if (!(std::fabs(x) < lim)) return false; return true; }

int main() {
    // ---- A. estabilidade: 30 modos x 4 roteamentos x (Q normal, Q=12), fb 95% e cross 95% nos dois engines, ruido forte e depois silencio:
    //         limitado, sem NaN e (exceto Infinite) com cauda que DECAI ----
    { int bad = 0, notDecay = 0; double worst = 0; long san = 0; const char* first = nullptr; (void) first;
      for (float q : { 0.707f, 12.f }) for (int mode = 1; mode <= 30; ++mode) for (int rt = 0; rt < 4; ++rt) {
          Params p = base(mode, 200, 95); p.set(gRouting, (float) rt); p.set(gMix, 100); p.set(gBlend, 50);
          for (int e = 0; e < 2; ++e) { p.set(engId(e, eMode), (float) mode); p.set(engId(e, eFb), 95); p.set(engId(e, eXFb), 95); p.set(engId(e, eRes), q); p.set(engId(e, eTime), 150.f + 90.f * (float) e); p.set(engId(e, eHigh), 12000); }
          Processor pr; pr.prepare(FS, 512); pr.setParams(p); std::vector<float> L((size_t) (3 * FS / 256) * 256), R; for (auto& v : L) v = 0.5f * rnd(); R = L; run(pr, L, R);
          std::vector<float> L2((size_t) (8 * FS), 0.f), R2 = L2; run(pr, L2, R2);
          double pk = 0, tail = 0, early = 0; for (auto* v : { &L, &R }) for (float x : *v) { if (!(std::fabs(x) < 150.f)) { ++bad; break; } pk = std::max(pk, (double) std::fabs(x)); }
          for (size_t i = 0; i < L2.size(); ++i) { const float x = std::max(std::fabs(L2[i]), std::fabs(R2[i])); if (!(x < 150.f)) { ++bad; break; } if (i + (size_t) FS >= L2.size()) tail = std::max(tail, (double) x); if (i < (size_t) FS) early = std::max(early, (double) x); }
          worst = std::max(worst, pk); if (mode != 29 && early > 1e-3 && tail > 0.7 * early) { ++notDecay; std::printf("  sem decaimento: modo %d roteamento %d Q=%.1f 1o segundo %.3f ultimo %.3f\n", mode, rt, q, early, tail); }
          san += pr.sanitized.load(); }
      CHECKM(bad == 0, "%d combinacoes nao-finitas ou acima de 150 (pior pico %.3f)", bad, worst); CHECKM(notDecay == 0, "%d combinacoes sem decaimento", notDecay); CHECKM(san == 0, "%ld amostras saneadas", san); }

    // ---- B. determinismo: mesma entrada e parametros => saida identica (todos os modos) ----
    { int bad = 0; for (int mode = 1; mode <= 30; ++mode) { Params p = base(mode, 180, 40); Processor a, b; a.prepare(FS, 512); b.prepare(FS, 512); a.setParams(p); b.setParams(p); std::vector<float> L1((size_t) FS), R1; for (auto& v : L1) v = 0.3f * rnd(); R1 = L1; auto L2 = L1, R2 = R1; run(a, L1, R1); run(b, L2, R2); if (L1 != L2 || R1 != R2) ++bad; }
      CHECKM(bad == 0, "%d modos nao deterministas", bad); }

    // ---- C. zero alocacoes em process() para todos os modos, com taps/sequenciador/evolucao ativos e mudanca de parametros ----
    { Processor pr; pr.prepare(FS, 512); std::vector<float> L(512), R(512); for (auto& v : L) v = 0.4f * rnd(); R = L; unsigned long total = 0;
      Extras ex; for (int i = 0; i < 8; ++i) { ex.designer.t[(size_t) i] = Tap(); ex.designer.t[(size_t) i].on = true; ex.designer.t[(size_t) i].offsetMs = 60.f * (float) (i + 1); ex.designer.t[(size_t) i].pitch = i % 3 ? 0.f : 7.f; } for (int i = 0; i < 16; ++i) ex.seq.s[(size_t) i].on = i % 3 == 0; pr.setExtras(ex);
      for (int mode = 1; mode <= 30; ++mode) { Params p = base(mode, 150, 50); p.set(gSeqOn, 1); p.set(gEucOn, 1); p.set(gTapsOn, 1); p.set(gEvoOn, 1); p.set(gDrive, 30); p.set(gRouting, (float) (mode % 4)); p.set(engId(1, eMode), (float) (31 - mode)); pr.setParams(p);
          gAllocs = 0; gCount = true; for (int k = 0; k < 12; ++k) pr.process(L.data(), R.data(), 512); gCount = false; total += (unsigned long) gAllocs.load(); }
      CHECKM(total == 0, "%lu alocacoes em process()", total); }

    // ---- D. pitch: shimmer +12 st (1 kHz -> 2 kHz) e harmonico +7 st ----
    { Params p = base(23, 400, 60); p.set(engId(0, eShimmer), 100); p.set(engId(0, ePitch), 12); Processor pr; pr.prepare(FS, 512); pr.setParams(p);   // o pitch esta NO feedback: o 1o eco fica em 1 kHz, o 2o sobe uma oitava
      std::vector<float> L((size_t) (2 * FS), 0.f); for (size_t i = 0; i < ms(60); ++i) L[i] = 0.4f * std::sin(2 * M_PI * 1000.0 * (double) i / FS) * (float) std::sin(M_PI * (double) i / (double) ms(60)); auto R = L; run(pr, L, R);
      const double e1k = goertzel(L, ms(400), ms(480), 1000), e2k = goertzel(L, ms(400), ms(480), 2000), s1k = goertzel(L, ms(800), ms(920), 1000), s2k = goertzel(L, ms(800), ms(920), 2000);
      CHECKM(e1k > 5 * e2k, "shimmer 1o eco deve ficar em 1 kHz (1k=%.3g 2k=%.3g)", e1k, e2k); CHECKM(s2k > 5 * s1k, "shimmer 2o eco deve subir 1 oitava (2k=%.3g 1k=%.3g)", s2k, s1k); }
    { Params p = base(24, 100, 0); p.set(engId(0, eHarm1), 7); p.set(engId(0, eHarm2), 12); p.set(engId(0, eHarmMix), 100); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = sine((size_t) FS, 1000), R = L; run(pr, L, R);
      const double f7 = 1000 * std::pow(2.0, 7.0 / 12), pf = goertzel(L, ms(300), ms(900), f7), pn = goertzel(L, ms(300), ms(900), 1234.5); CHECKM(pf > 20 * pn, "harmonico: +7st=%.3g vizinho=%.3g", pf, pn); }

    // ---- E. reverso: dois cliques (1.0 em t=0 e 0.5 em t=100 ms) saem na ordem INVERSA (0.5 antes de 1.0), mantendo o espacamento de 100 ms; o controle (modo 9) mantem a ordem ----
    { auto peaksA = [&](int mode) { Params p = base(mode, 100, 0); p.set(engId(0, eRevLen), 400); p.set(engId(0, eRevXf), 1); Processor pr; pr.prepare(FS, 512); pr.setParams(p);
          std::vector<float> L((size_t) (2 * FS), 0.f); L[0] = 0.8f; L[ms(100)] = 0.4f; auto R = L; run(pr, L, R); std::vector<std::pair<double, float>> r; long last = -100000; for (size_t i = 0; i < L.size(); ++i) if (std::fabs(L[i]) > 0.05f) { if ((long) i - last > (long) ms(5)) r.push_back({ (double) i * 1000.0 / FS, std::fabs(L[i]) }); last = (long) i; } return r; };
      auto ct = peaksA(9); CHECKM(ct.size() == 2 && ct[0].second > ct[1].second && std::fabs((ct[1].first - ct[0].first) - 100) < 1.0, "controle: %zu picos", ct.size());
      auto rv = peaksA(21); bool found = false; for (size_t i = 0; i + 1 < rv.size(); ++i) if (std::fabs((rv[i + 1].first - rv[i].first) - 100) < 1.5 && rv[i].second < rv[i + 1].second && rv[i].second > 0.25f * rv[i + 1].second) found = true; CHECKM(found, "reverso: par de cliques invertido nao encontrado (%zu picos)", rv.size()); }

    // ---- F. freeze / infinite com controle de energia ----
    { for (int how = 0; how < 2; ++how) { Params p = base(how == 0 ? 9 : 29, 300, 35); if (how == 0) p.set(gFreeze, 0); Processor pr; pr.prepare(FS, 512); pr.setParams(p);
          std::vector<float> L((size_t) (1.0 * FS)); for (auto& v : L) v = 0.4f * rnd(); auto R = L; run(pr, L, R);
          if (how == 0) { p.set(gFreeze, 1); pr.setParams(p); }
          std::vector<float> Z((size_t) (14 * FS), 0.f), ZR = Z; run(pr, Z, ZR); const double r1 = rms(Z, ms(2000), ms(3000)), r2 = rms(Z, ms(12000), ms(13000));
          CHECKM(r1 > 0.01, "%s: sustentacao nula (%.5f)", how ? "infinite" : "freeze", r1); CHECKM(r2 > 0.3 * r1 && r2 < 2.0 * r1, "%s: energia a 12 s=%.4f vs 2 s=%.4f", how ? "infinite" : "freeze", r2, r1); CHECK(finiteOk(Z, 2.f)); } }

    // ---- G. espectral: cada banda soa no seu proprio tempo ----
    { Params p = base(26, 100, 0); const float T[6] = { 100, 200, 300, 400, 500, 600 }; for (int b = 0; b < 6; ++b) { p.set(engId(0, eSpT1 + b), T[b]); p.set(engId(0, eSpF1 + b), 0); } Processor pr; pr.prepare(FS, 512); pr.setParams(p);
      std::vector<float> L((size_t) FS, 0.f); for (size_t i = 0; i < 2000; ++i) L[i] = 0.3f * rnd(); auto R = L; run(pr, L, R);
      int ok = 0; for (int b = 0; b < 6; ++b) { const size_t a = ms(T[b]); const double on = rms(L, a, a + ms(60)), off = rms(L, a + ms(80), a + ms(95)); if (on > 3 * off && on > 1e-3) ++ok; } CHECKM(ok == 6, "bandas no tempo certo: %d/6", ok); }

    // ---- H. dual / ratio / slapback ----
    { Params p = base(11, 100, 0); p.set(engId(0, eRatio), 1.5f); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) FS), R = impulse((size_t) FS); run(pr, L, R); auto pl = peaksMs(L, 0.05f), pR = peaksMs(R, 0.05f); CHECKM(has(pl, 100) && has(pR, 150), "dual: L %zu picos R %zu picos", pl.size(), pR.size()); }
    { Params p = base(14, 200, 0); p.set(engId(0, eRatio), 0.5f); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) FS), R = impulse((size_t) FS); run(pr, L, R); auto pl = peaksMs(L, 0.05f), pR = peaksMs(R, 0.05f); CHECKM(has(pl, 200) && has(pR, 100), "ratio 0.5: L e R"); }
    { Params p = base(13, 500, 90); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) (2 * FS)), R = impulse((size_t) (2 * FS)); run(pr, L, R); auto pl = peaksMs(L, 0.02f); CHECKM(!pl.empty() && pl.front() <= 200.5 && (pl.size() < 3 || pl[2] / pl[0] < 4), "slapback: 1o eco em %.1f ms", pl.empty() ? -1.0 : pl.front());
      const double a1 = std::fabs(L[ms(pl.front())]), a2 = pl.size() > 1 ? std::fabs(L[ms(pl[1])]) : 0; CHECKM(a2 <= 0.25 * a1 + 1e-4, "slapback: realimentacao limitada (%.4f/%.4f)", a2, a1); }

    // ---- I. vintage digital: poucos niveis com 8 bits; modo 9 mantem resolucao ----
    { auto levels = [&](int mode, float bits) { Params p = base(mode, 50, 0); p.set(engId(0, eBits), bits); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = sine((size_t) (FS / 2), 220, 0.5f), R = L; run(pr, L, R); std::set<int> s; for (size_t i = ms(100); i < L.size(); ++i) s.insert((int) std::lround(L[i] * 8388608.0)); return (int) s.size(); };
      const int q8 = levels(8, 8), full = levels(9, 24); CHECKM(q8 >= 100 && q8 <= 140 && full > 1000, "niveis: 8 bits=%d (esperado ~128 em meia escala), cristal=%d", q8, full); }

    // ---- J. difuso: o eco perde o pico mas conserva a energia ----
    { auto run1 = [&](int mode, float diff) { Params p = base(mode, 100, 0); p.set(engId(0, eDiffusion), diff); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) FS), R = impulse((size_t) FS); run(pr, L, R); double pk = 0, en = 0; for (size_t i = ms(90); i < ms(400); ++i) { pk = std::max(pk, (double) std::fabs(L[i])); en += (double) L[i] * L[i]; } return std::pair<double, double>(pk, en); };
      auto d = run1(27, 100), c = run1(9, 0); CHECKM(d.first < 0.6 * c.first && d.second > 0.5 * c.second && d.second < 1.5 * c.second, "difuso: pico %.3f vs %.3f, energia %.4f vs %.4f", d.first, c.first, d.second, c.second); }

    // ---- K. ducking: a entrada forte reduz o wet ----
    { auto wetRms = [&](float duck) { Params p = base(16, 50, 60); p.set(gDuck, duck); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = sine((size_t) FS, 300, 0.7f), R = L; run(pr, L, R); return rms(L, ms(500), ms(900)); };
      const double a = wetRms(0), b = wetRms(100); CHECKM(b < 0.5 * a, "ducking: %.4f -> %.4f", a, b); }

    // ---- L. modos de taps: posicoes ----
    { Params p = base(18, 100, 0); p.set(engId(0, eTapPat), 0); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) (3 * FS), 1.f), R = L; run(pr, L, R); auto pk = peaksMs(L, 0.05f);   // x...x...x...x... a 1/16 de 120 BPM = 125 ms
      CHECKM(pk.size() == 4 && has(pk, 125, 0.5) && has(pk, 625, 0.5) && has(pk, 1125, 0.5) && has(pk, 1625, 0.5), "padrao ritmico: %zu picos", pk.size()); }
    { Params p = base(19, 100, 0); p.set(gEucSteps, 8); p.set(gEucHits, 3); p.set(gEucRot, 0); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) (3 * FS), 1.f), R = L; run(pr, L, R); auto pk = peaksMs(L, 0.05f);   // x..x..x. => 125, 500, 875
      CHECKM(pk.size() >= 3 && has(pk, 125, 0.5) && has(pk, 500, 0.5) && has(pk, 875, 0.5), "euclidiano E(3,8): %zu picos", pk.size()); }
    { Params p = base(20, 100, 0); p.set(gSeqLen, 8); Processor pr; pr.prepare(FS, 512); pr.setParams(p); Extras ex; ex.seq.s[0].on = ex.seq.s[2].on = ex.seq.s[5].on = true; pr.setExtras(ex); auto L = impulse((size_t) (3 * FS), 1.f), R = L; run(pr, L, R); auto pk = peaksMs(L, 0.05f);
      CHECKM(pk.size() >= 3 && has(pk, 125, 0.5) && has(pk, 375, 0.5) && has(pk, 750, 0.5), "sequenciador: %zu picos", pk.size()); }
    { Params p = base(17, 100, 0); Processor pr; pr.prepare(FS, 512); pr.setParams(p); Extras ex; for (int i = 0; i < 32; ++i) { ex.designer.t[(size_t) i].on = true; ex.designer.t[(size_t) i].offsetMs = 40.f * (float) (i + 1); } pr.setExtras(ex); auto L = impulse((size_t) (2 * FS), 1.f), R = L; run(pr, L, R); auto pk = peaksMs(L, 0.01f);
      CHECKM(pk.size() == 32 && pr.activeTaps.load() == 32, "multitap: %zu picos, %d taps ativos", pk.size(), pr.activeTaps.load()); }
    { Params p = base(17, 100, 0); Processor pr; pr.prepare(FS, 512); pr.setParams(p); Extras ex; for (int i = 0; i < 32; ++i) { ex.designer.t[(size_t) i].on = true; ex.designer.t[(size_t) i].offsetMs = 40.f * (float) (i + 1); } pr.setExtras(ex); Params q = p; q.set(gSeqOn, 1); q.set(gSeqLen, 8); for (int i = 0; i < 8; ++i) ex.seq.s[(size_t) i].on = true; pr.setExtras(ex); pr.setParams(q); auto L = impulse((size_t) FS, 1.f), R = L; run(pr, L, R);
      CHECKM(pr.activeTaps.load() <= 32 && pr.tapsCapped.load(), "limite de 32 taps: ativos=%d sinalizado=%d", pr.activeTaps.load(), (int) pr.tapsCapped.load()); }

    // ---- M. time morph: A -> B ----
    { for (int k = 0; k < 2; ++k) { Params p = base(9, 100, 0); p.set(gMorphOn, 1); p.set(gMorph, k == 0 ? 0.f : 100.f); p.set(engId(0, eMorphB), 400); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse((size_t) FS), R = L; run(pr, L, R); auto pk = peaksMs(L, 0.05f); CHECKM(!pk.empty() && std::fabs(pk[0] - (k == 0 ? 100.0 : 400.0)) < 1.5, "morph %d: eco em %.1f ms", k, pk.empty() ? -1.0 : pk[0]); } }

    // ---- N. valvula: distorce (3a harmonica), latencia reportada e alinhada ----
    { Params p = base(9, 100, 0); p.set(gDrive, 0); Processor pr0; pr0.prepare(FS, 512); pr0.setParams(p); CHECK(pr0.latencySamples() == 0);
      p.set(gDrive, 80); p.set(gOversample, 3); p.set(gMix, 0); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = impulse(4096, 1.f), R = L; run(pr, L, R); const int lat = pr.latencySamples(); size_t pk = 0; for (size_t i = 0; i < L.size(); ++i) if (std::fabs(L[i]) > std::fabs(L[pk])) pk = i;
      CHECKM(lat > 0 && (int) pk == lat && std::fabs(L[pk] - 1.f) < 1e-5, "valvula: latencia %d, dry em %zu (%.5f)", lat, pk, L[pk]); }
    { Params p = base(9, 100, 0); p.set(gDrive, 70); p.set(gValveMix, 100); p.set(gOversample, 2); Processor pr; pr.prepare(FS, 512); pr.setParams(p); auto L = sine((size_t) FS, 500, 0.5f), R = L; run(pr, L, R); const double f1 = goertzel(L, ms(300), ms(900), 500), f3 = goertzel(L, ms(400), ms(900), 1500); CHECKM(f3 > 1e-6 && f3 / f1 > 1e-4, "valvula: 3a harmonica %.3g / fund. %.3g", f3, f1); }

    // ---- O. tap tempo ----
    { Processor pr; pr.prepare(FS, 512); for (int i = 0; i < 5; ++i) pr.tapTempo(10.0 + 0.5 * i); Params p = base(9, 100, 0); p.set(gTempoSrc, 2); pr.setParams(p); std::vector<float> L(256, 0.f), R = L; pr.process(L.data(), R.data(), 256); CHECKM(std::fabs(pr.currentBpm.load() - 120.f) < 0.5f, "tap tempo: %.2f BPM", pr.currentBpm.load()); }

    std::printf("modos: %d verificacoes, %d falha(s)\n", checks, fails); return fails ? 1 : 0;
}
