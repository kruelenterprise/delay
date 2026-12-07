// Testes da sessao CHRONOS: undo/redo, A/B, copiar/colar, serializacao versionada e auditoria AUDIVEL dos presets de fabrica.
#include "Chronos/Session.h"
#include "Chronos/Bridge.h"
#include <cstdio>
#include <set>
using namespace chronos;
static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA linha %d: %s\n", __LINE__, #c); } } while (0)
#define CHECKM(c, ...) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA linha %d: %s  ", __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static const double FS = 48000;
static bool same(const Snapshot& a, const Snapshot& b) { return serialize(a) == serialize(b); }
int main() {
    // ---- undo/redo ----
    { Session s; CHECK(!s.canUndo()); s.set(gMix, 50, 0.0); s.set(gMix, 60, 0.1); s.set(gMix, 70, 0.2); CHECK(s.undoDepth() == 1);   // gesto continuo = 1 passo
      s.set(gBlend, 10, 5.0); CHECK(s.undoDepth() == 2); CHECK(s.cur().p.get(gMix) == 70 && s.cur().p.get(gBlend) == 10);
      s.undo(); CHECK(s.cur().p.get(gBlend) == 50 && s.cur().p.get(gMix) == 70); s.undo(); CHECK(s.cur().p.get(gMix) == 35); CHECK(!s.canUndo()); s.redo(); CHECK(s.cur().p.get(gMix) == 70); s.redo(); CHECK(s.cur().p.get(gBlend) == 10); CHECK(!s.canRedo());
      s.undo(); s.set(gDuck, 20, 9.0); CHECK(!s.canRedo());                  // editar depois de desfazer descarta o redo
      s.set(gMix, 70, 10.0); size_t d = s.undoDepth(); s.set(gMix, 70, 10.1); CHECK(s.undoDepth() == d);   // mesmo valor: nada a registrar
      s.set(gMix, 999, 11.0); CHECK(s.cur().p.get(gMix) == 100); }           // sempre dentro da faixa
    { Session s; for (int i = 0; i < 150; ++i) s.set(gMix, (float) (i % 100), 10.0 * i); CHECK(s.undoDepth() == 100); }   // historico limitado
    // ---- A/B (distinto de engine A/B) ----
    { Session s; s.set(gMix, 10, 0); s.toggleAB(); CHECK(s.activeSlot() == 1 && s.cur().p.get(gMix) == 10); s.set(gMix, 90, 1); s.toggleAB(); CHECK(s.activeSlot() == 0 && s.cur().p.get(gMix) == 10); s.toggleAB(); CHECK(s.cur().p.get(gMix) == 90);
      s.copyToOther(); s.toggleAB(); CHECK(s.cur().p.get(gMix) == 90); }
    // ---- copiar/colar ----
    { Session s; s.set(gMix, 77, 0); s.copy(); s.set(gMix, 5, 5); s.paste(); CHECK(s.cur().p.get(gMix) == 77); s.undo(); CHECK(s.cur().p.get(gMix) == 5); }
    // ---- onChange ----
    { Session s; int n = 0; s.onChange = [&](const Snapshot&) { ++n; }; s.set(gMix, 1, 0); s.undo(); s.redo(); s.toggleAB(); CHECK(n == 4); }
    // ---- serializacao ----
    { Snapshot a; a.p.set(gMix, 61.5f); a.p.set(engId(1, eMode), 23); a.ex.designer.t[5].on = true; a.ex.designer.t[5].offsetMs = 777.25f; a.ex.designer.t[5].engine = 1; a.ex.seq.s[40].on = true; a.ex.seq.s[40].prob = 33; a.ex.evo.c[3].n = 4; a.ex.evo.c[3].x[3] = 1; a.ex.evo.c[3].y[2] = 0.7f;
      const std::string t = serialize(a); Snapshot b; CHECK(deserialize(t, b)); CHECK(same(a, b)); CHECK(b.p.get(gMix) == a.p.get(gMix) && b.ex.designer.t[5].engine == 1 && b.ex.seq.s[40].prob == 33);
      Snapshot c; CHECK(!deserialize("", c)); CHECK(!deserialize("lixo", c)); CHECK(!deserialize("CHRONOS 0\n", c));
      CHECK(deserialize("CHRONOS 9\np 2 80\np 9999 1\nx desconhecida\np 3 nan\nt 99 1 0 0 1 1 1 1 1 1 1 1 1 1 1\n", c)); CHECK(c.p.get(gMix) == 80);   // versao futura: le o que conhece, ignora o resto
      CHECK(deserialize("CHRONOS 1\np 2 5000\n", c)); CHECK(c.p.get(gMix) == 100);                                                                  // valor fora da faixa e limitado
      CHECK(deserialize("CHRONOS 1\n", c)); CHECK(same(c, Snapshot())); }                                                                          // ausentes = padrao seguro
    // ---- presets de fabrica ----
    { const auto P = factoryPresets(); CHECKM(P.size() == 25, "%zu presets", P.size()); std::set<std::string> names; int bad = 0, cats = 0; std::set<std::string> cs;
      for (auto& p : P) { names.insert(p.name); cs.insert(p.category); bad += validate(p.snap); Snapshot r; if (!deserialize(serialize(p.snap), r) || !same(p.snap, r)) ++bad; }
      CHECK(names.size() == P.size()); CHECKM(bad == 0, "%d valores invalidos / falhas de ida e volta", bad); cats = (int) cs.size(); CHECK(cats == 8);
      // auditoria audivel: cada preset processa um "pluck" + ruido, sem NaN, limitado, com saida audivel e (exceto Infinite) cauda decrescente
      int silent = 0, loud = 0, notDecay = 0, san = 0; for (auto& p : P) {
          Processor pr; pr.prepare(FS, 512); pr.setParams(p.snap.p); pr.setExtras(p.snap.ex); std::vector<float> L((size_t) (4 * FS)), R; for (size_t i = 0; i < L.size(); ++i) { const double t = (double) i / FS; L[i] = (float) (0.5 * std::sin(2 * M_PI * 220.0 * t) * std::exp(-t * 4.0)) * (t < 1.5 ? 1.f : 0.f); } R = L;
          for (size_t i = 0; i < L.size(); i += 256) { const size_t n = std::min<size_t>(256, L.size() - i); pr.process(&L[i], &R[i], (int) n); }
          std::vector<float> in((size_t) (8 * FS), 0.f), inR = in; for (size_t i = 0; i < in.size(); i += 256) pr.process(&in[i], &inR[i], 256);
          double pk = 0, early = 0, tail = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max(pk, (double) std::fabs(L[i])); for (size_t i = 0; i < in.size(); ++i) { const double x = std::max(std::fabs(in[i]), std::fabs(inR[i])); if (!(x < 20.0)) ++loud; if (i < (size_t) FS) early = std::max(early, x); if (i + (size_t) (1.0 * FS) >= in.size()) tail = std::max(tail, x); }
          if (pk < 0.02) { ++silent; std::printf("  silencioso: %s\n", p.name.c_str()); } if (!(pk < 20.0)) { ++loud; std::printf("  muito alto: %s (%.2f)\n", p.name.c_str(), pk); }
          const bool infinite = p.name == "Infinite Space"; if (!infinite && early > 1e-3 && tail > 0.7 * early) { ++notDecay; std::printf("  sem decaimento: %s (%.3f -> %.3f)\n", p.name.c_str(), early, tail); } san += pr.sanitized.load(); }
      CHECKM(silent == 0 && loud == 0 && notDecay == 0 && san == 0, "silenciosos=%d altos=%d sem-decaimento=%d saneadas=%d", silent, loud, notDecay, san); }
    { Extras a, b; CHECKM(sameExtras(a, b), "extras iguais");
      b.designer.t[3].offsetMs = 10.f; CHECKM(!sameExtras(a, b), "tap diferente detectado"); b = a; b.seq.s[5].on = true; CHECKM(!sameExtras(a, b), "passo diferente detectado"); b = a; b.evo.c[2].y[1] = 0.3f; CHECKM(!sameExtras(a, b), "curva diferente detectada");
      Session s; Snapshot x = s.cur(); x.p.set(gMix, 77); s.adopt(x); CHECKM(s.cur().p.get(gMix) == 77.f && !s.canUndo(), "adopt: assume sem historico"); }
    { // ponte sessao <-> pedal (pedal falso com a mesma interface do real)
      struct FakePedal { chronos::Params p = chronos::Params::defaults(); chronos::Extras ex; uint32_t ver = 0; int commits = 0; float getC(int c) const { return p.get(c); } void setC(int c, float v) { p.set(c, v); } chronos::Extras& editExtras() { return ex; } void commitExtras() { ++ver; ++commits; } uint32_t extrasVersion() const { return ver; } };
      FakePedal fp; Session s(chronos::PedalBridge<FakePedal>::read(fp)); chronos::PedalBridge<FakePedal> br(fp, s); s.onChange = [&](const Snapshot& n) { br.push(n); };
      s.set(gMix, 61.f, 0.0); CHECKM(fp.getC(gMix) == 61.f && fp.commits == 0, "ponte: parametro vai ao pedal sem recommitar extras");
      s.set(engId(1, eFb), 44.f, 0.0); CHECKM(fp.getC(engId(1, eFb)) == 44.f, "ponte: parametro do engine B");
      { Extras e = s.cur().ex; e.designer.t[2].on = true; e.designer.t[2].offsetMs = 123.f; s.setExtras(e, 5.0); } CHECKM(fp.ex.designer.t[2].offsetMs == 123.f && fp.commits == 1, "ponte: extras vao ao pedal e sao publicados uma vez");
      CHECKM(!br.poll(), "ponte: sem mudanca externa nada e assumido");
      const size_t depth = s.undoDepth(); fp.setC(gMix, 20.f); CHECKM(br.poll() && s.cur().p.get(gMix) == 20.f && s.undoDepth() == depth, "ponte: mudanca externa (automacao) assumida sem historico");
      fp.ex.designer.t[7].on = true; fp.ex.designer.t[7].offsetMs = 900.f; fp.commitExtras(); CHECKM(br.poll() && s.cur().ex.designer.t[7].offsetMs == 900.f, "ponte: extras externos (projeto) assumidos");
      s.undo(); CHECKM(!fp.ex.designer.t[2].on && fp.commits >= 3, "ponte: undo da sessao tambem chega ao pedal (extras)"); }
    std::printf("sessao: %d verificacoes, %d falha(s)\n", checks, fails); return fails ? 1 : 0;
}
