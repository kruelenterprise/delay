// CHRONOS - teste de interacao da interface (JUCE, sem tela: roda sob xvfb). Dispara eventos de mouse reais nos componentes e confere que o ESTADO da sessao muda.
#include "ChronosApp/Root.h"
#include <cstdio>
using namespace chronosui;
static int checks = 0, fails = 0;
#define CHECKM(c, ...) do { ++checks; if (!(c)) { ++fails; std::printf("FALHA: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
struct StubHost : Host {
    Session sess; Processor pr; bool byp = false;
    StubHost() { pr.prepare(48000, 512); sess.onChange = [this](const Snapshot& s) { pr.setParams(s.p); pr.setExtras(s.ex); }; pr.setParams(sess.cur().p); }
    Session& session() override { return sess; } Processor& proc() override { return pr; } bool bypassed() const override { return byp; } void toggleBypass() override { byp = !byp; }
};
template <class T> static T* find(juce::Component& c) { for (auto* ch : c.getChildren()) { if (auto* t = dynamic_cast<T*>(ch)) return t; if (auto* d = find<T>(*ch)) return d; } return nullptr; }
template <class T> static std::vector<T*> findAll(juce::Component& c) { std::vector<T*> v; for (auto* ch : c.getChildren()) { if (auto* t = dynamic_cast<T*>(ch)) v.push_back(t); auto s = findAll<T>(*ch); v.insert(v.end(), s.begin(), s.end()); } return v; }
static juce::MouseEvent ev(juce::Component& c, float x, float y, bool right = false, int clicks = 1) {
    auto ms = juce::Desktop::getInstance().getMainMouseSource(); return juce::MouseEvent(ms, { x, y }, right ? juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier) : juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier), 1.f, 0.f, 0.f, 0.f, 0.f, &c, &c, juce::Time::getCurrentTime(), { x, y }, juce::Time::getCurrentTime(), clicks, false); }
int main() {
    juce::ScopedJuceInitialiser_GUI init; StubHost h; auto& S = h.sess; ChronosPanel panel(h); panel.setSize(1672, 941);
    // 1) knob: mover o slider escreve no parametro e entra no historico
    { auto knobs = findAll<Knob>(panel); CHECKM(knobs.size() > 10, "knobs na MAIN (%d)", (int) knobs.size()); int moved = 0; for (auto* k : knobs) { auto* sl = find<juce::Slider>(*k); if (!sl) continue; const Snapshot snap = S.cur(); const auto before = serialize(snap); const double v = sl->getValue(); const double hi = sl->proportionOfLengthToValue(0.75), lo = sl->proportionOfLengthToValue(0.25); sl->setValue(std::fabs(v - hi) > 0.02 * (sl->getMaximum() - sl->getMinimum()) ? hi : lo, juce::sendNotificationSync); if (serialize(S.cur()) != before) ++moved; else std::printf("  nao escreveu: %s (valor %.3f, faixa %.2f..%.2f, visivel=%d, alvo=%.2f)\n", k->getTooltip().toRawUTF8(), v, sl->getMinimum(), sl->getMaximum(), (int) k->isShowing(), sl->getValue()); sl->setValue(v, juce::dontSendNotification); S.adopt(snap); }
      CHECKM(moved == (int) knobs.size(), "todo knob escreve no estado (%d de %d)", moved, (int) knobs.size()); }
    // 2) botao FREEZE (MAIN) liga/desliga o parametro real
    { HitButton* fr = nullptr; for (auto* t : findAll<HitButton>(panel)) if (t->getTooltip().startsWith("Freeze")) fr = t; CHECKM(fr != nullptr, "FREEZE existe"); if (fr) { const bool a = S.cur().p.get(gFreeze) > 0.5f; fr->onClick(); CHECKM((S.cur().p.get(gFreeze) > 0.5f) != a, "FREEZE altera gFreeze"); S.undo(); CHECKM((S.cur().p.get(gFreeze) > 0.5f) == a, "undo restaura FREEZE"); } }
    // 3) routing: Seg SERIES escreve gRouting
    { Seg* sg = find<Seg>(panel); CHECKM(sg != nullptr, "Seg encontrado"); if (sg) { auto bs = findAll<juce::TextButton>(*sg); CHECKM(bs.size() == 4, "4 botoes de roteamento"); if (bs.size() == 4) { bs[1]->onClick(); CHECKM((int) S.cur().p.get(gRouting) == 1, "SERIES -> gRouting=1"); bs[3]->onClick(); CHECKM((int) S.cur().p.get(gRouting) == 3, "SPLIT -> gRouting=3"); } } }
    // 4) preset: '>' carrega o primeiro preset de fabrica (um passo de undo), '<' volta ao ultimo
    { auto* pb = find<PresetBox>(panel); CHECKM(pb != nullptr, "PresetBox"); if (pb) { const auto before = serialize(S.cur()); const size_t d = S.undoDepth(); juce::MouseWheelDetails w{}; w.deltaY = -1.f; pb->mouseWheelMove(ev(*pb, 5.f, 5.f), w); CHECKM(serialize(S.cur()) != before && (S.undoDepth() == d + 1 || S.undoDepth() == 100), "preset seguinte (roda) muda o estado e entra no historico"); S.undo(); CHECKM(serialize(S.cur()) == before, "undo volta ao estado anterior ao preset"); } }
    // 5) designer de taps: duplo clique cria, arrastar move, botao direito apaga
    { panel.showTab(2); auto* tg = find<TapGraph>(panel); CHECKM(tg != nullptr, "TapGraph"); if (tg) { CHECKM(tg->art, "TapGraph em modo arte"); const float x0 = tg->plotA.getX() + tg->plotA.getWidth() * 0.25f, y0 = tg->plotA.getY() + tg->plotA.getHeight() * 0.4f; for (auto& t : S.cur().ex.designer.t) (void) t;
        tg->mouseDoubleClick(ev(*tg, x0, y0, false, 2)); int n = 0; for (auto& t : S.cur().ex.designer.t) n += t.on; CHECKM(n == 1, "duplo clique cria 1 tap (n=%d)", n); int idx = -1; for (int i = 0; i < kMaxTaps; ++i) if (S.cur().ex.designer.t[(size_t) i].on) idx = i;
        const float t0 = idx >= 0 ? S.cur().ex.designer.t[(size_t) idx].offsetMs : -1.f; CHECKM(std::fabs(t0 - 1000.f) < 80.f, "tap criado perto de 1 s (%.0f ms)", t0);
        tg->mouseDown(ev(*tg, x0, y0)); tg->mouseDrag(ev(*tg, x0 + 200.f, y0 + 40.f)); tg->mouseUp(ev(*tg, x0 + 200.f, y0 + 40.f)); CHECKM(idx >= 0 && S.cur().ex.designer.t[(size_t) idx].offsetMs > t0 + 400.f, "arrastar move o tempo (%.0f ms)", idx >= 0 ? S.cur().ex.designer.t[(size_t) idx].offsetMs : -1.f);
        const float gx = x0 + 200.f; tg->mouseDown(ev(*tg, gx, y0 + 40.f, true)); n = 0; for (auto& t : S.cur().ex.designer.t) n += t.on; CHECKM(n == 0, "botao direito apaga o tap"); } }
    // 6) sequenciador: clique na trilha TRIG liga o passo; clique na VEL altera o ganho do passo
    { panel.showTab(3); auto* g = find<SeqGrid>(panel); CHECKM(g != nullptr, "SeqGrid"); if (g) { const float lw = g->art ? 0.f : 50.f, cw = ((float) g->getWidth() - lw - (g->art ? 0.f : 6.f)) / 64.f, lh = (float) g->getHeight() / 5.f; g->mouseDown(ev(*g, lw + cw * 2.5f, lh * 0.5f)); CHECKM(S.cur().ex.seq.s[2].on, "clique no TRIG liga o passo 3"); g->mouseDown(ev(*g, lw + cw * 2.5f, lh * 1.5f + 6.f)); CHECKM(S.cur().ex.seq.s[2].gainDb < 0.f && S.cur().ex.seq.s[2].gainDb > -60.f, "clique no VEL define o ganho do passo (%.1f dB)", S.cur().ex.seq.s[2].gainDb); } }
    // 7) curva de evolucao: clique adiciona ponto
    { panel.showTab(2); auto* ee = find<EvoEditor>(panel); CHECKM(ee != nullptr, "EvoEditor"); if (ee) { ee->setSize(1140, 148); ee->mouseDown(ev(*ee, 52.f + (1140.f - 66.f) * 0.5f, 10.f + (148.f - 30.f) * 0.2f)); CHECKM(S.cur().ex.evo.c[0].n == 3, "clique adiciona ponto na curva (n=%d)", S.cur().ex.evo.c[0].n); } }
    // 7b) (gravador e bypass sao estado do hospedeiro, nao da sessao) todo Toggle e todo Choice escrevem no estado
    { int tg = 0, tgOk = 0; for (int tab = 0; tab < 8; ++tab) { panel.showTab(tab); for (auto* b : findAll<HitButton>(panel)) { if (!b->toggles()) continue; { const auto tp = b->getTooltip(); if (tp.startsWithIgnoreCase("Record") || tp.startsWithIgnoreCase("Play") || tp.startsWithIgnoreCase("Pause") || tp.startsWithIgnoreCase("Loop") || tp.startsWithIgnoreCase("Bypass")) continue; } if (!b->isVisible()) continue; ++tg; const Snapshot snap = S.cur(); const auto before = serialize(snap); b->onClick(); if (serialize(S.cur()) != before) ++tgOk; else std::printf("  toggle sem efeito: %s\n", b->getTooltip().toRawUTF8()); S.adopt(snap); } } panel.showTab(0);
      CHECKM(tg >= 6 && tgOk == tg, "todo toggle escreve no estado (%d de %d)", tgOk, tg);
      int ch = 0, chOk = 0; for (auto* c : findAll<Choice>(panel)) { ++ch; const Snapshot snap = S.cur(); const auto before = serialize(snap); const int cur = c->getSelectedId(); c->setSelectedId(cur == 2 ? 3 : 2, juce::sendNotificationSync); if (serialize(S.cur()) != before) ++chOk; else std::printf("  choice sem efeito: %s\n", c->getTooltip().toRawUTF8()); S.adopt(snap); }
      CHECKM(ch >= 8 && chOk == ch, "todo choice escreve no estado (%d de %d)", chOk, ch);
      int sg = 0, sgOk = 0; for (auto* s : findAll<Seg>(panel)) for (auto* b : findAll<juce::TextButton>(*s)) { ++sg; s->refresh(); const Snapshot snap = S.cur(); const auto before = serialize(snap); if (!b->getToggleState()) { b->onClick(); if (serialize(S.cur()) != before) ++sgOk; else std::printf("  seg sem efeito\n"); } else ++sgOk; S.adopt(snap); }
      CHECKM(sg > 10 && sgOk == sg, "todo botao de Seg escreve no estado (%d de %d)", sgOk, sg); }
    // 8) bypass e tabs
    { for (int i = 0; i < 8; ++i) { panel.showTab(i); CHECKM(panel.currentTab() == i, "aba %d", i); } panel.showTab(0); }
    // 9) o estado resultante e valido e cabe no formato salvo
    { Snapshot rt; CHECKM(deserialize(serialize(S.cur()), rt) && validate(rt) == 0, "estado final serializa e valida"); }
    std::printf("ui: %d verificacoes, %d falha(s)\n", checks, fails); return fails ? 1 : 0;
}
