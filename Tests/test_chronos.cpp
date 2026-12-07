// Testes do nucleo CHRONOS DELAY (fase 1). Cada CHECK imprime FALHA com a linha; o programa devolve 1 se algo falhar.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
// conta alocacoes: process() nao pode alocar (spec s.2)
static std::atomic<long> gAllocs{0}; static std::atomic<bool> gCount{false};
void* operator new(std::size_t n) { if (gCount.load()) gAllocs.fetch_add(1); void* p = std::malloc(n ? n : 1); if (!p) throw std::bad_alloc(); return p; }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
#include "Chronos/Processor.h"
using namespace chronos;
static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA linha %d: %s\n", __LINE__, #c); } } while (0)
#define NEAR(a, b, tol) do { ++checks; const double _a = (a), _b = (b); if (!(std::fabs(_a - _b) <= (tol))) { ++fails; std::printf("FALHA linha %d: %s=%.6f esperado %.6f (tol %g)\n", __LINE__, #a, _a, _b, (double) (tol)); } } while (0)

static void run(Processor& pr, std::vector<float>& L, std::vector<float>& R, int block = 256) {
    for (size_t i = 0; i < L.size(); i += (size_t) block) { const int n = (int) std::min((size_t) block, L.size() - i); pr.process(&L[i], &R[i], n); }
}
// parametros de teste: so o engine A audivel (blend 0), 100% wet, sem filtros, sem modulacao
static Params base(int mode = 9, float timeMs = 100, float fb = 50) {
    Params p = Params::defaults(); p.set(gMix, 100); p.set(gBlend, 0); p.set(gRouting, Parallel);
    for (int e = 0; e < 2; ++e) { p.set(engId(e, eMode), 9); p.set(engId(e, eFb), 0); p.set(engId(e, eHigh), 20000); p.set(engId(e, eLow), 20); p.set(engId(e, eModDepth), 0); }
    p.set(engId(0, eMode), (float) mode); p.set(engId(0, eTime), timeMs); p.set(engId(0, eFb), fb); return p;
}
static std::vector<float> impulse(size_t n, float a = 1.f) { std::vector<float> v(n, 0.f); v[0] = a; return v; }
static uint32_t rs = 12345; static float rnd() { rs = rs * 1664525u + 1013904223u; return (float) (rs >> 8) / 8388608.f - 1.f; }

int main() {
    // ---- tempo ----
    { auto t = subdivisionMs(120, 12, 10000); NEAR(t.ms, 500, 1e-9); CHECK(!t.limited);
      t = subdivisionMs(120, 9 + 1, 10000); NEAR(t.ms, 375, 1e-9);                                              // 1/8 pontuada = 0.75 semínima = 375 ms
      t = subdivisionMs(120, 9 + 2, 10000); NEAR(t.ms, 500.0 / 3.0, 1e-9);                                      // tercina de 1/8 = 1/3 de semínima
      t = subdivisionMs(30, 8 * 3, 10000); NEAR(t.ms, 10000, 1e-9); CHECK(t.limited); }                          // 4 compassos a 30 BPM = 32 s: limitado e SINALIZADO

    // ---- Crystal: posicao, ganho e polaridade dos ecos, em varias taxas ----
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) {
        Processor pr; pr.prepare(fs, 512); pr.setParams(base(9, 100, 50)); const size_t d = (size_t) std::llround(0.1 * fs);
        auto L = impulse(d * 6, 0.5f), R = L; run(pr, L, R);   // 0.5 fica abaixo do joelho do limitador (0.9): ecos exatos
        for (int k = 0; k < 5; ++k) { NEAR(L[d * (size_t) (k + 1)], 0.5 * std::pow(0.5, k), 1e-5); NEAR(R[d * (size_t) (k + 1)], 0.5 * std::pow(0.5, k), 1e-5); }
        NEAR(L[0], 0, 1e-7); NEAR(L[d + 1], 0, 1e-6); CHECK(pr.sanitized.load() == 0);
    }
    { Processor pr; pr.prepare(48000, 512); pr.setParams(base(9, 100, -50)); auto L = impulse(4800 * 4, 0.5f), R = L; run(pr, L, R);
      NEAR(L[4800], 0.5, 1e-5); NEAR(L[9600], -0.25, 1e-5); NEAR(L[14400], 0.125, 1e-5); }
    { Processor pr; pr.prepare(48000, 512); pr.setParams(base(9, 100, 50)); auto L = impulse(4800 * 3, 1.0f), R = L; run(pr, L, R);   // sinal quente: o limitador do laco age (eco 2 = 0.5 x 0.9762, nao 0.5)
      NEAR(L[4800], 1, 1e-5); NEAR(L[9600], 0.5 * (0.9 + 0.1 * std::tanh(1.0)), 1e-4); }   // feedback negativo inverte a polaridade a cada eco

    // ---- blocos variaveis: resultado identico bit a bit ----
    { Params p = base(4, 123.4f, 60); p.set(engId(0, eModDepth), 40); p.set(engId(0, eWow), 30); p.set(engId(0, eHigh), 9000);
      std::vector<float> x(48000); for (auto& v : x) v = rnd() * 0.3f;
      Processor a; a.prepare(48000, 512); a.setParams(p); auto aL = x, aR = x; run(a, aL, aR, 480);
      Processor b; b.prepare(48000, 512); b.setParams(p); auto bL = x, bR = x; size_t i = 0; while (i < bL.size()) { const int n = (int) std::min<size_t>(1 + (size_t) (std::fabs(rnd()) * 300), bL.size() - i); b.process(&bL[i], &bR[i], n); i += (size_t) n; }
      CHECK(aL == bL && aR == bR); }

    // ---- dry/wet: mix 0 = entrada intacta, latencia 0 ----
    { Params p = base(); p.set(gMix, 0); Processor pr; pr.prepare(48000, 512); pr.setParams(p); CHECK(pr.latencySamples() == 0);
      std::vector<float> x(5000); for (auto& v : x) v = rnd(); auto L = x, R = x; run(pr, L, R); CHECK(L == x && R == x); }

    // ---- BBD e Tape: eco no lugar esperado; velocidade da fita muda o atraso efetivo ----
    for (int mode : { 1, 4 }) { Processor pr; pr.prepare(48000, 512); pr.setParams(base(mode, 100, 40)); auto L = impulse(4800 * 3), R = L; run(pr, L, R);
      size_t pk = 0; float m = 0; for (size_t i = 100; i < 4800 * 2; ++i) if (std::fabs(L[i]) > m) { m = std::fabs(L[i]); pk = i; }
      CHECK(pk >= 4798 && pk <= 4803); CHECK(m > 0.1f); CHECK(L[pk] > 0); }
    { Params p = base(4, 100, 0); p.set(engId(0, eSpeed), 2); Processor pr; pr.prepare(48000, 512); pr.setParams(p); auto L = impulse(9000), R = L; run(pr, L, R);
      size_t pk = 0; float m = 0; for (size_t i = 100; i < 9000; ++i) if (std::fabs(L[i]) > m) { m = std::fabs(L[i]); pk = i; } CHECK(pk >= 2398 && pk <= 2403); }   // 100 ms a 2x = 50 ms

    // ---- Ping-Pong: alterna L/R ----
    { Processor pr; pr.prepare(48000, 512); pr.setParams(base(12, 100, 50)); auto L = impulse(4800 * 4, 0.5f), R = L; run(pr, L, R);
      NEAR(L[4800], 0.5, 1e-5); NEAR(R[4800], 0, 1e-6); NEAR(R[9600], 0.25, 1e-5); NEAR(L[9600], 0, 1e-6); NEAR(L[14400], 0.125, 1e-5); NEAR(R[14400], 0, 1e-6); }

    // ---- roteamentos ----
    { Params p = base(9, 100, 0); p.set(engId(1, eTime), 150); p.set(gBlend, 50); Processor pr; pr.prepare(48000, 512); pr.setParams(p); auto L = impulse(20000), R = L; run(pr, L, R);   // paralelo
      NEAR(L[4800], 0.70710678, 1e-4); NEAR(L[7200], 0.70710678, 1e-4); NEAR(L[12000], 0, 1e-6); }
    { Params p = base(9, 100, 0); p.set(gRouting, Series); p.set(engId(1, eTime), 150); p.set(gBlend, 100); Processor pr; pr.prepare(48000, 512); pr.setParams(p); auto L = impulse(20000), R = L; run(pr, L, R);   // serie: so B, que recebe A
      NEAR(L[12000], 1, 1e-4); NEAR(L[4800], 0, 1e-6); NEAR(L[7200], 0, 1e-6); }
    { Params p = base(9, 100, 0); p.set(gRouting, Series); p.set(engId(1, eTime), 150); p.set(gBlend, 0); Processor pr; pr.prepare(48000, 512); pr.setParams(p); auto L = impulse(20000), R = L; run(pr, L, R); NEAR(L[4800], 1, 1e-4); NEAR(L[12000], 0, 1e-6); }
    { Params p = base(9, 100, 0); p.set(gRouting, Cross); p.set(engId(1, eTime), 150); p.set(gBlend, 50); p.set(engId(0, eXFb), 50); Processor pr; pr.prepare(48000, 512); pr.setParams(p); auto L = impulse(20000), R = L; run(pr, L, R);   // cross A->B com atraso de 1 amostra
      NEAR(L[12001], 0.5 * 0.70710678, 1e-4); NEAR(L[12000], 0, 1e-6); NEAR(L[4800], 0.70710678, 1e-4); NEAR(L[7200], 0.70710678, 1e-4); }
    { Params p = base(9, 100, 0); p.set(gRouting, Split); p.set(engId(1, eTime), 100); Processor pr; pr.prepare(48000, 512); pr.setParams(p);   // split: LR4 recombina com modulo ~1 (passa-tudo)
      std::vector<float> x(96000); for (auto& v : x) v = rnd() * 0.5f; auto L = x, R = x; run(pr, L, R);
      double ei = 0, eo = 0; for (size_t i = 24000; i < 90000; ++i) { ei += (double) x[i - 4800] * x[i - 4800]; eo += (double) L[i] * L[i]; }
      NEAR(10 * std::log10(eo / ei), 0.0, 0.1); }

    // ---- compatibilidade mono: L==R de entrada => L==R de saida (modos nao ping-pong) ----
    for (int mode : { 1, 4, 9 }) { Params p = base(mode, 80, 60); p.set(engId(0, eModDepth), 30); Processor pr; pr.prepare(48000, 512); pr.setParams(p); std::vector<float> x(20000); for (auto& v : x) v = rnd() * 0.4f; auto L = x, R = x; run(pr, L, R);
      float md = 0; for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - R[i])); CHECK(md < 1e-6f); }

    // ---- estabilidade extrema: todos os modos x roteamentos, feedback e cross maximos, parametros mudando rapido ----
    for (int mode : { 1, 4, 9, 12 }) for (int rt = 0; rt < 4; ++rt) {
        Processor pr; pr.prepare(48000, 512); Params p = Params::defaults(); p.set(gRouting, (float) rt); p.set(gMix, 100); p.set(gBlend, 50);
        for (int e = 0; e < 2; ++e) { p.set(engId(e, eMode), (float) mode); p.set(engId(e, eFb), 95); p.set(engId(e, eXFb), 95); p.set(engId(e, eTime), 7 + 37.f * (float) e); }
        pr.setParams(p); float mx = 0; bool finite = true;
        for (int blk = 0; blk < 48000 * 6 / 512; ++blk) {
            if (blk % 3 == 0) { for (int e = 0; e < 2; ++e) { p.set(engId(e, eTime), 1 + std::fabs(rnd()) * 3000); p.set(engId(e, eFb), rnd() * 95); p.set(engId(e, eXFb), std::fabs(rnd()) * 95); p.set(engId(e, eLow), 20 + std::fabs(rnd()) * 1500); p.set(engId(e, eHigh), 1000 + std::fabs(rnd()) * 19000); p.set(engId(e, eModDepth), std::fabs(rnd()) * 100); p.set(engId(e, eSpeed), 0.25f + std::fabs(rnd()) * 3.7f); } p.set(gBlend, std::fabs(rnd()) * 100); pr.setParams(p); }
            std::vector<float> L(512), R(512); if (blk < 48000 * 3 / 512) for (int i = 0; i < 512; ++i) L[(size_t) i] = R[(size_t) i] = rnd();
            pr.process(L.data(), R.data(), 512); for (int i = 0; i < 512; ++i) { if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i])) finite = false; mx = std::max({ mx, std::fabs(L[(size_t) i]), std::fabs(R[(size_t) i]) }); } }
        CHECK(finite); CHECK(mx < 60.f); CHECK(pr.sanitized.load() == 0);
        if (!(finite && mx < 60.f)) std::printf("  modo %d roteamento %d: max %.2f\n", mode, rt, mx);
    }

    // ---- PANIC: cai a zero, limpa e so volta por acao explicita ----
    { Params p = base(9, 300, 90); p.set(gBlend, 0); Processor pr; pr.prepare(48000, 512); pr.setParams(p); std::vector<float> x(48000); for (auto& v : x) v = rnd() * 0.5f; auto L = x, R = x; run(pr, L, R);
      pr.panic(); std::vector<float> a(48000, 0.f), b(48000, 0.f); run(pr, a, b); float tail = 0; for (size_t i = 12000; i < a.size(); ++i) tail = std::max(tail, std::fabs(a[i])); CHECK(tail < 1e-6f); CHECK(pr.panicked.load());
      pr.panicRelease(); std::vector<float> c(96000, 0.f), d(96000, 0.f); run(pr, c, d); float after = 0; for (size_t i = 0; i < c.size(); ++i) after = std::max(after, std::fabs(c[i])); CHECK(after < 1e-6f); CHECK(!pr.panicked.load());   // buffers foram limpos: nada volta
      std::vector<float> e(48000, 0.f), f(48000, 0.f); e[0] = f[0] = 1; run(pr, e, f); CHECK(e[14400] > 0.3f); }   // e o delay funciona de novo apos soltar

    // ---- ducking: reduz o wet enquanto ha sinal ----
    { auto rms = [&](float duck) { Params p = base(9, 100, 50); p.set(gBlend, 0); p.set(gDuck, duck); Processor pr; pr.prepare(48000, 512); pr.setParams(p); std::vector<float> x(48000); for (size_t i = 0; i < x.size(); ++i) x[i] = 0.8f * std::sin(2 * 3.14159265f * 220.f * (float) i / 48000.f);
        auto L = x, R = x; run(pr, L, R); double s = 0; for (size_t i = 24000; i < L.size(); ++i) s += (double) L[i] * L[i]; return std::sqrt(s / 24000); };
      CHECK(rms(100) < 0.2 * rms(0)); }

    // ---- TapBank: posicoes, ganhos, pan, solo/mute e normalizacao ----
    { Params p = base(); for (int e = 0; e < 2; ++e) p.set(engId(e, eOn), 0); p.set(gTapsOn, 1); Processor pr; pr.prepare(48000, 512); pr.setParams(p);
      TapSet ts; ts.t[0] = { true, false, false, 0.f, 0.f, -100.f }; ts.t[1] = { true, false, false, 100.f, -6.f, 100.f }; ts.t[2] = { true, false, false, 250.f, 0.f, 0.f }; pr.setTaps(ts);
      auto L = impulse(20000), R = L; run(pr, L, R); const double norm = 1.0 / std::max(1.0, std::sqrt(1.0 + std::pow(10.0, -12.0 / 20.0) + 1.0));
      NEAR(L[0], 1.41421356 * norm, 1e-4); NEAR(R[0], 0, 1e-6);                                  // tap 0 ms, pan hard L
      NEAR(R[4800], std::pow(10.0, -6.0 / 20.0) * 1.41421356 * norm, 1e-3); NEAR(L[4800], 0, 1e-5);   // 100 ms, -6 dB, pan hard R
      NEAR(L[12000], norm, 1e-4); NEAR(R[12000], norm, 1e-4);                                      // 250 ms, centro
      ts.t[1].mute = true; ts.t[2].solo = true; pr.setTaps(ts); auto L2 = impulse(20000), R2 = L2; Processor pr2; pr2.prepare(48000, 512); pr2.setParams(p); pr2.setTaps(ts); run(pr2, L2, R2);
      NEAR(L2[12000], 1, 1e-4); NEAR(L2[0], 0, 1e-6); NEAR(L2[4800], 0, 1e-6); }                  // solo no tap 3: so ele soa, e a normalizacao volta a 1

    { static int* volatile sink; gAllocs = 0; gCount = true; sink = new int(1); gCount = false; CHECK(gAllocs.load() == 1); delete sink; sink = nullptr; }   // volatile: o clang pode elidir um new nao usado   // o contador de alocacoes funciona (senao o teste abaixo nao provaria nada)
    // ---- nenhuma alocacao no caminho de audio (todos os modos e roteamentos, com mudanca de parametros e panic) ----
    { Processor pr; pr.prepare(48000, 512); Params p = Params::defaults(); p.set(gTapsOn, 1); std::vector<float> L(512), R(512); for (auto& v : L) v = rnd() * 0.5f; R = L; TapSet ts; ts.t[0] = { true, false, false, 120.f, -3.f, 0.f }; pr.setTaps(ts);
      unsigned long total = 0;   // so o process() conta: setParams/setTaps rodam na thread de UI (o euclidiano usa vetores)
      for (int mode : { 1, 4, 9, 12 }) for (int rt = 0; rt < 4; ++rt) { p.set(gRouting, (float) rt); p.set(engId(0, eMode), (float) mode); p.set(engId(1, eMode), (float) mode); p.set(engId(0, eTime), 10 + 400.f * (float) rt); pr.setParams(p); pr.setTaps(ts); gAllocs = 0; gCount = true; for (int k = 0; k < 20; ++k) pr.process(L.data(), R.data(), 512); gCount = false; total += (unsigned long) gAllocs.load(); }
      gAllocs = 0; gCount = true; pr.panic(); for (int k = 0; k < 400; ++k) pr.process(L.data(), R.data(), 512); pr.panicRelease(); for (int k = 0; k < 20; ++k) pr.process(L.data(), R.data(), 512);
      gCount = false; total += (unsigned long) gAllocs.load(); CHECK(total == 0); }

    std::printf("chronos: %d verificacoes, %d falha(s)\n", checks, fails); return fails ? 1 : 0;
}
