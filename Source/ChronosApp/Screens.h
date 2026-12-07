#pragma once
// CHRONOS DELAY - telas ENGINES, TEMPORAL, SEQUENCER, MAGNETIC, SPECTRAL, MODULATION, VALVE. Todo controle le/escreve o estado real (Session); graficos sao CALCULADOS do estado e rotulados como tal.
#include "Panel.h"
#include "../Chronos/Sequencer.h"
namespace chronosui {

inline void editEx(Ctx c, const std::function<void(Extras&)>& f) { Extras e = c.s().cur().ex; f(e); c.s().setExtras(e, nowSec()); }

// knob ligado a uma funcao (para valores que nao sao parametros: taps, passos)
class FnKnob : public juce::Component, public Refreshable, public juce::SettableTooltipClient {
public:
    FnKnob(juce::String nm, juce::String tip, float lo, float hi, float dflt, std::function<float()> g, std::function<void(float)> s, std::function<juce::String(float)> f) : name(std::move(nm)), get(std::move(g)), set(std::move(s)), fmt(std::move(f)) {
        sl.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag); sl.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); sl.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true); sl.setLookAndFeel(&look()); sl.setRange(lo, hi); sl.setDoubleClickReturnValue(true, dflt);
        sl.onValueChange = [this] { if (!busy) set((float) sl.getValue()); }; sl.onDragStart = [this] { drag = true; }; sl.onDragEnd = [this] { drag = false; }; sl.setTooltip(tip); setTooltip(tip); addAndMakeVisible(sl);
        addAndMakeVisible(val); val.setJustificationType(juce::Justification::centred); val.setColour(juce::Label::textColourId, col::text); val.setInterceptsMouseClicks(false, false); refresh(); }
    ~FnKnob() override { sl.setLookAndFeel(nullptr); }
    void resized() override { auto b = getLocalBounds(); lh = std::max(10, std::min(b.getHeight() / 6, b.getWidth() / 5)); val.setFont(juce::FontOptions((float) lh * 0.95f)); val.setBounds(b.removeFromBottom(lh + 2)); b.removeFromTop(lh); sl.setBounds(b); }
    void paint(juce::Graphics& g) override { g.setColour(col::dim); g.setFont(juce::FontOptions((float) lh * 0.78f).withKerningFactor(0.03f)); g.drawText(name, getLocalBounds().removeFromTop(lh), juce::Justification::centred, false); }
    void refresh() override { const float v = get(); if (!drag && std::fabs((float) sl.getValue() - v) > 1e-5f) { busy = true; sl.setValue(v, juce::dontSendNotification); busy = false; } val.setText(fmt(v), juce::dontSendNotification); }
private:
    juce::String name; std::function<float()> get; std::function<void(float)> set; std::function<juce::String(float)> fmt; juce::Slider sl; juce::Label val; bool busy = false, drag = false; int lh = 14;
};
// botao com acao (gerador, limpar, ...)
class Btn : public juce::TextButton, public Refreshable {
public:
    Btn(juce::String t, juce::String tip, std::function<void()> f, std::function<bool()> on = nullptr) : isOn(std::move(on)) { setButtonText(t); setLookAndFeel(&look()); setTooltip(tip); onClick = std::move(f); }
    ~Btn() override { setLookAndFeel(nullptr); }
    void refresh() override { if (isOn) { const bool o = isOn(); if (getToggleState() != o) setToggleState(o, juce::dontSendNotification); } }
private: std::function<bool()> isOn;
};
// texto dinamico (valor calculado)
class Dyn : public juce::Component, public Refreshable { public: Dyn(std::function<juce::String()> f, float sz, juce::Colour c, juce::Justification j = juce::Justification::centredLeft) : fn(std::move(f)), size(sz), colr(c), just(j) { setInterceptsMouseClicks(false, false); }
    void refresh() override { auto t = fn(); if (t != txt) { txt = t; repaint(); } } void paint(juce::Graphics& g) override { g.setColour(colr); g.setFont(juce::FontOptions(size * (float) getHeight() / 22.f)); g.drawText(txt, getLocalBounds(), just); }
private: std::function<juce::String()> fn; float size; juce::Colour colr; juce::Justification just; juce::String txt; };

struct Note : juce::Component { juce::String t; float px, refW; juce::Colour c; Note(juce::String s, float size, float w, juce::Colour cc = col::dim) : t(std::move(s)), px(size), refW(w), c(cc) { setInterceptsMouseClicks(false, false); } void paint(juce::Graphics& g) override { g.setColour(c); g.setFont(juce::FontOptions(px * (float) getWidth() / refW)); g.drawFittedText(t, getLocalBounds(), juce::Justification::topLeft, 6, 1.f); } };
struct Sel { int i = 0; int curve = 0; float rangeMs = 4000.f; };

// ---- designer de taps: hastes (x = tempo, y = ganho). clique seleciona; arrastar move; duplo clique no vazio cria; botao direito apaga; roda do mouse muda a escala de tempo ----
class TapGraph : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    TapGraph(Ctx c, Sel& s) : ctx(c), sel(s) { setTooltip("Tap designer: click a stem to select, drag to change time (x) and level (y). Double-click empty space to add a tap, right-click a tap to remove it, mouse wheel changes the time range."); }
    void refresh() override { uint64_t h = 1469598103934665603ull; for (auto& t : ctx.s().cur().ex.designer.t) { uint32_t u; std::memcpy(&u, &t.offsetMs, 4); h = (h ^ u) * 1099511628211ull; std::memcpy(&u, &t.gainDb, 4); h = (h ^ u) * 1099511628211ull; h = (h ^ (uint64_t) (t.on + 2 * t.mute + 4 * t.solo + 8 * t.engine)) * 1099511628211ull; } h ^= (uint64_t) sel.i * 131 + (uint64_t) sel.rangeMs; if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); area(); const auto& s = ctx.s().cur();
        for (int d = 0; d <= 6; ++d) { const float y = a.getY() + a.getHeight() * (float) d / 6.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, a.getX(), a.getRight()); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); g.drawText(juce::String(-10 * d + 6) + " dB", (int) r.getX() + 2, (int) y - 7, 44, 14, juce::Justification::centredRight); }
        for (int i = 0; i <= 8; ++i) { const float x = a.getX() + a.getWidth() * (float) i / 8.f; g.setColour(juce::Colour(0xff1c1e21)); g.drawVerticalLine((int) x, a.getY(), a.getBottom()); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); const float t = sel.rangeMs * (float) i / 8.f; g.drawText(t >= 1000 ? juce::String(t / 1000.f, 2) + " s" : juce::String((int) t) + " ms", (int) x - 30, (int) a.getBottom() + 2, 60, 14, juce::Justification::centred); }
        for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.ex.designer.t[(size_t) i]; if (!t.on) continue; const auto p = pos(t); const bool se = i == sel.i; const juce::Colour c = (t.engine ? col::cyan : col::orangeHi).withAlpha(t.mute ? 0.3f : 1.f);
            g.setColour(c); g.drawLine(p.x, a.getBottom(), p.x, p.y, se ? 3.f : 1.8f); g.fillEllipse(p.x - (se ? 6.f : 4.f), p.y - (se ? 6.f : 4.f), se ? 12.f : 8.f, se ? 12.f : 8.f); if (t.solo) { g.setColour(col::text); g.setFont(juce::FontOptions(11.f)); g.drawText("S", (int) p.x - 6, (int) p.y - 22, 12, 12, juce::Justification::centred); } g.setColour(col::text); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(i + 1), (int) p.x - 8, (int) a.getBottom() - 14, 16, 12, juce::Justification::centred); }
    }
    void mouseDown(const juce::MouseEvent& e) override { const int i = hit(e.position); if (e.mods.isPopupMenu()) { if (i >= 0) editEx(ctx, [i](Extras& x) { x.designer.t[(size_t) i].on = false; }); return; } if (i >= 0) { sel.i = i; dragging = true; } repaint(); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { if (hit(e.position) >= 0) return; int fr = -1; for (int i = 0; i < kMaxTaps; ++i) if (!ctx.s().cur().ex.designer.t[(size_t) i].on) { fr = i; break; } if (fr < 0) return; const auto p = fromPos(e.position); editEx(ctx, [&](Extras& x) { Tap t; t.on = true; t.offsetMs = p.x; t.gainDb = p.y; x.designer.t[(size_t) fr] = t; }); sel.i = fr; dragging = true; }
    void mouseDrag(const juce::MouseEvent& e) override { if (!dragging) return; const auto p = fromPos(e.position); const int i = sel.i; editEx(ctx, [&](Extras& x) { x.designer.t[(size_t) i].offsetMs = p.x; x.designer.t[(size_t) i].gainDb = p.y; }); }
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { static const float rg[4] = { 1000, 2000, 4000, 10000 }; int k = 2; for (int i = 0; i < 4; ++i) if (rg[i] == sel.rangeMs) k = i; k = std::max(0, std::min(3, k + (w.deltaY > 0 ? -1 : 1))); sel.rangeMs = rg[k]; repaint(); }
private:
    void area() { auto r = getLocalBounds().toFloat(); a = { r.getX() + 52, r.getY() + 8, r.getWidth() - 64, r.getHeight() - 30 }; }
    juce::Point<float> pos(const Tap& t) { area(); return { a.getX() + a.getWidth() * std::min(1.f, t.offsetMs / sel.rangeMs), a.getY() + a.getHeight() * std::max(0.f, std::min(1.f, (6.f - t.gainDb) / 60.f)) }; }
    juce::Point<float> fromPos(juce::Point<float> p) { area(); return { std::max(0.f, std::min((float) kMaxDelayMs, sel.rangeMs * (p.x - a.getX()) / a.getWidth())), std::max(-54.f, std::min(6.f, 6.f - 60.f * (p.y - a.getY()) / a.getHeight())) }; }
    int hit(juce::Point<float> p) { int best = -1; float bd = 14.f; const auto& s = ctx.s().cur(); for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.ex.designer.t[(size_t) i]; if (!t.on) continue; const auto q = pos(t); const float d = std::fabs(q.x - p.x); if (d < bd && p.y > q.y - 10) { bd = d; best = i; } } return best; }
    Ctx ctx; Sel& sel; R a; bool dragging = false; uint64_t last = 0;
};

// ---- curvas de evolucao (ate 8 pontos): clique cria, arrastar move, duplo clique num ponto remove ----
class EvoEditor : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    EvoEditor(Ctx c, Sel& s) : ctx(c), sel(s) { setTooltip("Echo evolution curve: how the selected property changes from the first to the last echo. Click to add a point, drag to move, double-click a point to remove it."); }
    void refresh() override { const auto& cv = ctx.s().cur().ex.evo.c[(size_t) sel.curve]; uint64_t h = (uint64_t) cv.n * 7 + (uint64_t) sel.curve; for (int i = 0; i < cv.n; ++i) { uint32_t u; std::memcpy(&u, &cv.x[(size_t) i], 4); h = h * 1315423911ull + u; std::memcpy(&u, &cv.y[(size_t) i], 4); h = h * 1315423911ull + u; } if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); area(); const auto& cv = ctx.s().cur().ex.evo.c[(size_t) sel.curve];
        for (int i = 0; i <= 4; ++i) { const float x = a.getX() + a.getWidth() * (float) i / 4.f, y = a.getY() + a.getHeight() * (float) i / 4.f; g.setColour(juce::Colour(0xff1f2226)); g.drawVerticalLine((int) x, a.getY(), a.getBottom()); g.drawHorizontalLine((int) y, a.getX(), a.getRight()); }
        juce::Path p; for (int i = 0; i <= 120; ++i) { const float t = (float) i / 120.f; const float v = evoAt(cv, t); const juce::Point<float> q(a.getX() + a.getWidth() * t, a.getBottom() - a.getHeight() * v); if (i == 0) p.startNewSubPath(q); else p.lineTo(q); } g.setColour(col::orange); g.strokePath(p, juce::PathStrokeType(2.2f));
        for (int i = 0; i < cv.n; ++i) { const auto q = pt(cv, i); g.setColour(col::orangeHi); g.fillEllipse(q.x - 5, q.y - 5, 10, 10); }
        g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); g.drawText("first echo", (int) a.getX(), (int) a.getBottom() + 2, 80, 14, juce::Justification::left); g.drawText("last echo", (int) a.getRight() - 80, (int) a.getBottom() + 2, 80, 14, juce::Justification::right); g.drawText("max", (int) r.getX() + 2, (int) a.getY() - 4, 44, 12, juce::Justification::centredRight); g.drawText("min", (int) r.getX() + 2, (int) a.getBottom() - 8, 44, 12, juce::Justification::centredRight);
    }
    void mouseDown(const juce::MouseEvent& e) override { const auto& cv = ctx.s().cur().ex.evo.c[(size_t) sel.curve]; drag = -1; for (int i = 0; i < cv.n; ++i) if (pt(cv, i).getDistanceFrom(e.position) < 11.f) drag = i; if (drag < 0 && cv.n < 8) { const auto n = from(e.position); const int c = sel.curve; int at = cv.n; for (int i = 0; i < cv.n; ++i) if (n.x < cv.x[(size_t) i]) { at = i; break; } editEx(ctx, [&](Extras& x) { auto& v = x.evo.c[(size_t) c]; for (int j = v.n; j > at; --j) { v.x[(size_t) j] = v.x[(size_t) j - 1]; v.y[(size_t) j] = v.y[(size_t) j - 1]; } v.x[(size_t) at] = n.x; v.y[(size_t) at] = n.y; ++v.n; }); drag = at; } }
    void mouseDrag(const juce::MouseEvent& e) override { if (drag < 0) return; const auto n = from(e.position); const int c = sel.curve, d = drag; editEx(ctx, [&](Extras& x) { auto& v = x.evo.c[(size_t) c]; const float lo = d > 0 ? v.x[(size_t) d - 1] : 0.f, hi = d < v.n - 1 ? v.x[(size_t) d + 1] : 1.f; v.x[(size_t) d] = d == 0 ? 0.f : (d == v.n - 1 ? 1.f : std::max(lo, std::min(hi, n.x))); v.y[(size_t) d] = n.y; }); }
    void mouseUp(const juce::MouseEvent&) override { drag = -1; }
    void mouseDoubleClick(const juce::MouseEvent& e) override { const auto& cv = ctx.s().cur().ex.evo.c[(size_t) sel.curve]; if (cv.n <= 2) return; for (int i = 1; i < cv.n - 1; ++i) if (pt(cv, i).getDistanceFrom(e.position) < 11.f) { const int c = sel.curve; editEx(ctx, [&](Extras& x) { auto& v = x.evo.c[(size_t) c]; for (int j = i; j < v.n - 1; ++j) { v.x[(size_t) j] = v.x[(size_t) j + 1]; v.y[(size_t) j] = v.y[(size_t) j + 1]; } --v.n; }); return; } }
private:
    void area() { auto r = getLocalBounds().toFloat(); a = { r.getX() + 52, r.getY() + 10, r.getWidth() - 66, r.getHeight() - 30 }; }
    juce::Point<float> pt(const EvoCurve& v, int i) { area(); return { a.getX() + a.getWidth() * v.x[(size_t) i], a.getBottom() - a.getHeight() * v.y[(size_t) i] }; }
    juce::Point<float> from(juce::Point<float> p) { area(); return { std::max(0.f, std::min(1.f, (p.x - a.getX()) / a.getWidth())), std::max(0.f, std::min(1.f, (a.getBottom() - p.y) / a.getHeight())) }; }
    Ctx ctx; Sel& sel; R a; int drag = -1; uint64_t last = 0;
};

// ---- grade do sequenciador: 5 trilhas (TRIG, VEL, PAN, PITCH, PROB) x ate 64 passos ----
class SeqGrid : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit SeqGrid(Ctx c) : ctx(c) { setTooltip("Step sequencer. TRIG: click a step to switch it on/off. VEL (level), PAN, PITCH and PROB lanes: click or drag vertically to set the value of a step. Steps beyond LENGTH are dimmed."); }
    void refresh() override { uint64_t h = (uint64_t) std::lround(ctx.get(gSeqLen)) * 31 + (uint64_t) std::lround(ctx.get(gEucOn)) + 7 * (uint64_t) std::lround(ctx.get(gEucSteps)) + 13 * (uint64_t) std::lround(ctx.get(gEucHits)) + 17 * (uint64_t) std::lround(ctx.get(gEucRot)); for (auto& s : ctx.s().cur().ex.seq.s) { uint32_t u; std::memcpy(&u, &s.gainDb, 4); h = h * 1099511628211ull ^ u; std::memcpy(&u, &s.pan, 4); h = h * 1099511628211ull ^ u; std::memcpy(&u, &s.pitch, 4); h = h * 1099511628211ull ^ u; std::memcpy(&u, &s.prob, 4); h = h * 1099511628211ull ^ u; h = h * 1099511628211ull ^ (uint64_t) s.on; } if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); const int len = (int) std::lround(ctx.get(gSeqLen)); const auto& d = ctx.s().cur().ex.seq; static const char* nm[5] = { "TRIG", "VEL", "PAN", "PITCH", "PROB" };
        const float lw = 50.f, cw = (r.getWidth() - lw - 6.f) / 64.f, lh = r.getHeight() / 5.f;
        for (int l = 0; l < 5; ++l) { const float y = (float) l * lh; g.setColour(col::dim); g.setFont(juce::FontOptions(12.f)); g.drawText(nm[l], 2, (int) y, (int) lw - 4, (int) lh, juce::Justification::centredLeft);
            for (int i = 0; i < 64; ++i) { const auto& s = d.s[(size_t) i]; const float x = lw + (float) i * cw; juce::Rectangle<float> c(x + 0.5f, y + 2.f, cw - 1.f, lh - 4.f); const float al = i < len ? 1.f : 0.3f; g.setColour(juce::Colour(0xff17191c).withAlpha(al)); g.fillRect(c);
                if (l == 0) { if (s.on) { g.setColour(col::orange.withAlpha(al)); g.fillRect(c.reduced(1)); } } else { const float v = l == 1 ? (s.gainDb + 60.f) / 66.f : l == 2 ? (s.pan + 100.f) / 200.f : l == 3 ? (s.pitch + 24.f) / 48.f : s.prob / 100.f; g.setColour((s.on ? col::orangeHi : col::copper.darker(0.5f)).withAlpha(al)); if (l == 2 || l == 3) { const float mid = c.getCentreY(); const float yy = c.getBottom() - c.getHeight() * std::max(0.f, std::min(1.f, v)); g.fillRect(juce::Rectangle<float>(c.getX() + 1, std::min(mid, yy), c.getWidth() - 2, std::max(1.5f, std::fabs(mid - yy)))); } else g.fillRect(c.getX() + 1, c.getBottom() - c.getHeight() * std::max(0.f, std::min(1.f, v)), c.getWidth() - 2, c.getHeight() * std::max(0.f, std::min(1.f, v))); } }
            g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, lw, r.getRight()); }
        for (int i = 0; i < 64; i += 4) { g.setColour(col::dim.withAlpha(0.7f)); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(i + 1), (int) (lw + (float) i * cw), (int) r.getBottom() - 11, 20, 10, juce::Justification::left); }
    }
    void mouseDown(const juce::MouseEvent& e) override { apply(e, true); } void mouseDrag(const juce::MouseEvent& e) override { apply(e, false); }
private:
    void apply(const juce::MouseEvent& e, bool down) {
        auto r = getLocalBounds().toFloat(); const float lw = 50.f, cw = (r.getWidth() - lw - 6.f) / 64.f, lh = r.getHeight() / 5.f; const int i = (int) std::floor((e.position.x - lw) / cw), l = (int) std::floor(e.position.y / lh); if (i < 0 || i > 63 || l < 0 || l > 4) return;
        const float f = 1.f - std::max(0.f, std::min(1.f, (e.position.y - (float) l * lh - 2.f) / (lh - 4.f)));
        if (l == 0) { if (!down) return; editEx(ctx, [i](Extras& x) { x.seq.s[(size_t) i].on = !x.seq.s[(size_t) i].on; }); return; }
        editEx(ctx, [&](Extras& x) { auto& s = x.seq.s[(size_t) i]; if (l == 1) s.gainDb = -60.f + 66.f * f; else if (l == 2) s.pan = std::round(-100.f + 200.f * f); else if (l == 3) s.pitch = std::round(-24.f + 48.f * f); else s.prob = std::round(100.f * f); });
    }
    Ctx ctx; uint64_t last = 0;
};
// anel euclidiano (calculado com o mesmo bjorklund do processador)
class EuclidRing : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit EuclidRing(Ctx c) : ctx(c) { setTooltip("Euclidean pattern: HITS spread as evenly as possible over STEPS, then rotated. Same algorithm the processor uses."); }
    void refresh() override { const int k = (int) std::lround(ctx.get(gEucSteps)) * 10000 + (int) std::lround(ctx.get(gEucHits)) * 100 + (int) std::lround(ctx.get(gEucRot)); if (k != last) { last = k; repaint(); } }
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat(); panelBox(g, r); const int st = std::max(1, std::min(64, (int) std::lround(ctx.get(gEucSteps)))), hi = std::max(0, std::min(st, (int) std::lround(ctx.get(gEucHits)))), ro = (int) std::lround(ctx.get(gEucRot)); bool on[64] = {}; bjorklund(st, hi, ro, on);
        const auto c = r.getCentre(); const float R0 = std::min(r.getWidth(), r.getHeight()) * 0.38f; juce::Path poly; bool first = true; for (int i = 0; i < st; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) st - juce::MathConstants<float>::halfPi; const juce::Point<float> p(c.x + R0 * std::cos(a), c.y + R0 * std::sin(a)); g.setColour(on[i] ? col::orange : juce::Colour(0xff3a3e44)); g.fillEllipse(p.x - (on[i] ? 7.f : 4.f), p.y - (on[i] ? 7.f : 4.f), on[i] ? 14.f : 8.f, on[i] ? 14.f : 8.f); if (on[i]) { if (first) { poly.startNewSubPath(p); first = false; } else poly.lineTo(p); } }
        if (!first) { poly.closeSubPath(); g.setColour(col::copper.withAlpha(0.6f)); g.strokePath(poly, juce::PathStrokeType(1.5f)); } g.setColour(col::orangeHi); g.setFont(juce::FontOptions(20.f)); g.drawText(juce::String(hi) + " / " + juce::String(st), getLocalBounds().withSizeKeepingCentre(120, 30), juce::Justification::centred); }
private: Ctx ctx; int last = -1;
};

// ---- resposta calculada das cabecas de fita (pente): |soma g_i e^{-jw d_i}| ----
class HeadResponse : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    HeadResponse(Ctx c, int e) : ctx(c), eng(e) { setTooltip("Computed frequency response of the enabled tape heads (comb filter from head offsets and gains). It is a calculation from the settings, not a measurement of the audio."); }
    void refresh() override { uint64_t h = 0; for (int p : { eTime, eSync, eSub, eHd1On, eHd2On, eHd3On, eHd4On, eHd1Off, eHd2Off, eHd3Off, eHd4Off, eHd1Gain, eHd2Gain, eHd3Gain, eHd4Gain, eHigh, eLow, eAge }) { float v = ctx.get(engId(eng, p)); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } h ^= (uint64_t) std::lround(ctx.get(gBpm) * 10); if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); const R a(r.getX() + 36, r.getY() + 8, r.getWidth() - 44, r.getHeight() - 24); double ms = ctx.get(engId(eng, eTime)); if (ctx.get(engId(eng, eSync)) > 0.5f) ms = subdivisionMs(ctx.get(gBpm), (int) std::lround(ctx.get(engId(eng, eSub))), 1e9).ms;
        for (int d = 0; d <= 4; ++d) { const float y = a.getY() + a.getHeight() * (float) d / 4.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, a.getX(), a.getRight()); g.setColour(col::dim); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(6 - 12 * d), (int) r.getX(), (int) y - 6, 32, 12, juce::Justification::centredRight); }
        for (float f : { 100.f, 1000.f, 10000.f }) { const float x = a.getX() + a.getWidth() * std::log10(f / 20.f) / 3.f; g.setColour(juce::Colour(0xff1c1e21)); g.drawVerticalLine((int) x, a.getY(), a.getBottom()); g.setColour(col::dim); g.setFont(juce::FontOptions(10.f)); g.drawText(f >= 1000 ? juce::String((int) (f / 1000)) + "k" : juce::String((int) f), (int) x - 16, (int) a.getBottom() + 2, 32, 12, juce::Justification::centred); }
        juce::Path p; bool any = false; for (int i = 0; i <= 200; ++i) { const double f = 20.0 * std::pow(1000.0, (double) i / 200.0); double re = 0, im = 0; for (int h = 0; h < 4; ++h) { if (ctx.get(engId(eng, eHd1On + h)) < 0.5f) continue; const double d = ms * 0.001 * ctx.get(engId(eng, eHd1Off + h)) * 0.01, gn = std::pow(10.0, ctx.get(engId(eng, eHd1Gain + h)) / 20.0); re += gn * std::cos(6.283185307 * f * d); im -= gn * std::sin(6.283185307 * f * d); any = true; }
            const double lo = ctx.get(engId(eng, eLow)), hi = ctx.get(engId(eng, eHigh)); double mag = std::sqrt(re * re + im * im) / (1.0 + std::pow(lo / f, 2.0)) * 1.0 / std::sqrt(1.0 + std::pow(f / hi, 2.0)) ; const float db = (float) (20.0 * std::log10(std::max(1e-4, mag))); const juce::Point<float> q(a.getX() + a.getWidth() * (float) i / 200.f, a.getY() + a.getHeight() * std::max(0.f, std::min(1.f, (6.f - db) / 48.f))); if (i == 0) p.startNewSubPath(q); else p.lineTo(q); }
        if (any) { g.setColour(col::orange); g.strokePath(p, juce::PathStrokeType(2.f)); } else { g.setColour(col::dim); g.setFont(juce::FontOptions(14.f)); g.drawText("No head enabled", a, juce::Justification::centred); }
    }
private: Ctx ctx; int eng; uint64_t last = 0;
};

// ---- bandas espectrais: barras de ganho por faixa, nas frequencias dos crossovers ----
class BandView : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    BandView(Ctx c, int e) : ctx(c), eng(e) { setTooltip("Spectral bands: width = band between the crossover frequencies, height = band gain, brightness = band enabled. Calculated from the settings."); }
    void refresh() override { uint64_t h = 0; for (int i = 0; i < 6; ++i) for (int base : { eSpG1, eSpOn1 }) { float v = ctx.get(engId(eng, base + i)); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } for (int i = 0; i < 5; ++i) { float v = ctx.get(engId(eng, eSpX1 + i)); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); const R a(r.getX() + 30, r.getY() + 8, r.getWidth() - 38, r.getHeight() - 24); auto fx = [&](float f) { return a.getX() + a.getWidth() * std::log10(std::max(20.f, f) / 20.f) / 3.f; };
        float edges[7]; edges[0] = 20.f; for (int i = 0; i < 5; ++i) edges[i + 1] = ctx.get(engId(eng, eSpX1 + i)); edges[6] = 20000.f; for (int i = 1; i < 7; ++i) edges[i] = std::max(edges[i - 1], edges[i]);
        for (int b = 0; b < 6; ++b) { const float db = ctx.get(engId(eng, eSpG1 + b)); const float h = a.getHeight() * std::max(0.f, std::min(1.f, (db + 24.f) / 36.f)); const bool on = ctx.get(engId(eng, eSpOn1 + b)) > 0.5f; const float x0 = fx(edges[b]), x1 = fx(edges[b + 1]); g.setColour((on ? col::orange : col::dim).withAlpha(on ? 0.85f : 0.35f)); g.fillRect(x0 + 1, a.getBottom() - h, std::max(1.f, x1 - x0 - 2), h); g.setColour(col::text); g.setFont(juce::FontOptions(11.f)); g.drawText("B" + juce::String(b + 1), (int) x0, (int) a.getBottom() - 14, (int) std::max(1.f, x1 - x0), 12, juce::Justification::centred); }
        for (float f : { 100.f, 1000.f, 10000.f }) { g.setColour(col::dim); g.setFont(juce::FontOptions(10.f)); g.drawText(f >= 1000 ? juce::String((int) (f / 1000)) + "k" : juce::String((int) f), (int) fx(f) - 16, (int) a.getBottom() + 2, 32, 12, juce::Justification::centred); } }
private: Ctx ctx; int eng; uint64_t last = 0;
};

// ---- valvula: curva de transferencia e espectro harmonico CALCULADOS rodando o ValveStage real na thread de UI ----
class ValveGraph : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    ValveGraph(Ctx c, bool spec) : ctx(c), spectrum(spec) { setTooltip(spec ? "Harmonic spectrum of a 1 kHz sine through the valve stage with the current settings (computed with the real valve code, harmonics 1-10)." : "Transfer curve of the valve stage with the current drive/warmth/bias/character: one full cycle of a 100 Hz sine of full scale through the real valve code (input on x, output on y)."); }
    void refresh() override { uint64_t h = 0; for (int p : { gDrive, gWarmth, gBias, gTubeChar, gOversample, gValveMix }) { float v = ctx.get(p); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } if (h != last) { last = h; compute(); repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); const R a(r.getX() + 34, r.getY() + 10, r.getWidth() - 44, r.getHeight() - 28);
        if (!spectrum) { g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) a.getCentreY(), a.getX(), a.getRight()); g.drawVerticalLine((int) a.getCentreX(), a.getY(), a.getBottom()); juce::Path p; for (int i = 0; i < (int) curve.size(); ++i) { const float x = a.getX() + a.getWidth() * 0.5f * (1.f + xs[(size_t) i]); const float y = a.getCentreY() - a.getHeight() * 0.5f * std::max(-1.f, std::min(1.f, curve[(size_t) i])); if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y); } g.setColour(col::orange); g.strokePath(p, juce::PathStrokeType(2.2f)); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); g.drawText("input", (int) a.getRight() - 50, (int) a.getCentreY() + 2, 50, 12, juce::Justification::right); g.drawText("output", (int) r.getX() + 2, (int) a.getY(), 40, 12, juce::Justification::left); return; }
        for (int d = 0; d <= 4; ++d) { const float y = a.getY() + a.getHeight() * (float) d / 4.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, a.getX(), a.getRight()); g.setColour(col::dim); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(-20 * d) + " dB", (int) r.getX(), (int) y - 6, 32, 12, juce::Justification::centredRight); }
        const float bw = a.getWidth() / 10.f; for (int h = 0; h < 10; ++h) { const float db = harm[(size_t) h]; const float v = std::max(0.f, std::min(1.f, (db + 80.f) / 80.f)); g.setColour(h == 0 ? col::orangeHi : (h % 2 == 1 ? col::orange : col::cyan)); g.fillRect(a.getX() + bw * (float) h + 3, a.getBottom() - a.getHeight() * v, bw - 6, a.getHeight() * v); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); g.drawText("H" + juce::String(h + 1), (int) (a.getX() + bw * (float) h), (int) a.getBottom() + 2, (int) bw, 12, juce::Justification::centred); }
    }
private:
    void compute() {
        const float drive = ctx.get(gDrive) * 0.01f, warm = ctx.get(gWarmth) * 0.01f, bias = ctx.get(gBias); const int ch = (int) std::lround(ctx.get(gTubeChar)), os = (int) std::lround(ctx.get(gOversample)); const double fs = 48000.0;
        { ValveStage w; w.prepare(fs); w.setup(drive, warm, bias, ch, 0); const int per = 480; curve.assign((size_t) per, 0.f); xs.assign((size_t) per, 0.f); for (int n = 0; n < per * 8; ++n) { const float x = std::sin(6.283185307f * 100.f * (float) n / (float) fs); float l = x, rr = x; w.tick(l, rr); if (n >= per * 7) { curve[(size_t) (n - per * 7)] = l; xs[(size_t) (n - per * 7)] = x; } } }   // um ciclo completo de 100 Hz (inclui bloqueio de DC e filtro de calor)
        ValveStage v; v.prepare(fs); v.setup(drive, warm, bias, ch, os); const int N = 9600; std::vector<float> y((size_t) N); for (int n = 0; n < N; ++n) { float l = 0.5f * std::sin(6.283185307f * 1000.f * (float) n / (float) fs), rr = l; v.tick(l, rr); y[(size_t) n] = l; }
        const int skip = 2400, M = N - skip; double ref = 1e-9; for (int h = 0; h < 10; ++h) { const double w = 6.283185307 * 1000.0 * (h + 1) / fs; double re = 0, im = 0; for (int n = 0; n < M; ++n) { const double wn = 0.5 - 0.5 * std::cos(6.283185307 * n / (M - 1)); const double s = (double) y[(size_t) (skip + n)] * wn; re += s * std::cos(w * (skip + n)); im -= s * std::sin(w * (skip + n)); } const double mag = std::sqrt(re * re + im * im) * 2.0 / (M * 0.5); if (h == 0) ref = std::max(mag, 1e-9); harm[(size_t) h] = (float) (20.0 * std::log10(std::max(1e-9, mag / ref))); }
    }
    Ctx ctx; bool spectrum; uint64_t last = ~0ull; std::vector<float> curve, xs; std::array<float, 10> harm{};
};

// ======================= telas =======================
struct ScreenBase : Screen {
    using Screen::Screen;
    Knob* kE(int e, int p, float x, float y, const char* nm, const char* tip) { return knobA(x, y, 80, 94, e, p, nm, tip); }
    void panel(float x, float y, float w, float h, const juce::String& title, juce::Colour c = col::copper) { boxes.push_back({ { x, y, w, h }, title, c }); }
    void paintRef(juce::Graphics& g) override { for (auto& b : boxes) panelBox(g, b.r, b.t, b.c); }
    struct Box { R r; juce::String t; juce::Colour c; }; std::vector<Box> boxes;
    Btn* button(float x, float y, float w, float h, const juce::String& t, const juce::String& tip, std::function<void()> f, std::function<bool()> on = nullptr) { return put<Btn>(x, y, w, h, t, tip, std::move(f), std::move(on)); }
    Dyn* dyn(float x, float y, float w, float h, std::function<juce::String()> f, float sz = 14.f, juce::Colour c = col::text, juce::Justification j = juce::Justification::centredLeft) { return put<Dyn>(x, y, w, h, std::move(f), sz, c, j); }
    Choice* choice(float x, float y, float w, float h, int rd, const juce::StringArray& it, int first, const juce::String& tip) { return put<Choice>(x, y, w, h, ctx, rd, std::vector<int>{ rd }, it, first, tip); }
    Seg* seg(float x, float y, float w, float h, int rd, const juce::StringArray& it, int first, const juce::String& tip) { return put<Seg>(x, y, w, h, ctx, rd, std::vector<int>{ rd }, it, first, tip); }
};
inline juce::StringArray subNames() { juce::StringArray a; for (auto* s : kSubNames) a.add(s); return a; }
inline juce::StringArray modeNames() { juce::StringArray a; for (int i = 0; i < 30; ++i) a.add(juce::String(i + 1).paddedLeft('0', 2) + "  " + kModeNames[i]); return a; }

// ---- ENGINES ----
class EnginesScreen : public ScreenBase {
public:
    explicit EnginesScreen(Host& h) : ScreenBase(h) {
        for (int e = 0; e < 2; ++e) { const float x0 = e == 0 ? 238.f : 948.f; const juce::String N = e == 0 ? "A" : "B"; const auto c = e == 0 ? col::orange : col::cyan; panel(x0, 152, 702, 430, "ENGINE " + N, c.darker(0.2f));
            toggle(x0 + 560, 156, 60, 26, engId(e, eOn), { engId(e, eOn) }, "ON", "Engine " + N + " on/off"); choice(x0 + 12, 188, 340, 34, engId(e, eMode), modeNames(), 1, "Delay mode of engine " + N + " (30 modes)");
            toggle(x0 + 362, 188, 80, 34, engId(e, eSync), { engId(e, eSync) }, "SYNC", "Lock time to the tempo (note value)"); choice(x0 + 452, 188, 140, 34, engId(e, eSub), subNames(), 0, "Note value when SYNC is on");
            const char* nm[16] = { "TIME", "FEEDBACK", "X-FEEDBACK", "LEVEL", "PAN", "WIDTH", "LOW CUT", "HIGH CUT", "RESONANCE", "RATIO", "DIFFUSION", "BITS", "SR DIV", "DRIVE", "TONE", "NOISE" };
            const int id[16] = { eTime, eFb, eXFb, eLevel, ePan, eWidth, eLow, eHigh, eRes, eRatio, eDiffusion, eBits, eSrDiv, eDrive, eTone, eNoise };
            const char* tp[16] = { "Delay time in ms (ignored while SYNC is on)", "Feedback amount (negative = inverted)", "Feedback sent to the other engine (cross feedback, used by CROSS routing)", "Engine output level", "Engine pan", "Stereo width of the engine", "Low cut (high-pass) in the feedback path", "High cut (low-pass) in the feedback path", "Filter resonance (Q) - effect depends on the mode", "Time ratio - used by Ratio Delay and similar modes", "Diffusion amount - used by the diffused/reverb modes", "Bit depth - used by the lo-fi digital modes", "Sample-rate divider - used by the lo-fi digital modes", "Engine drive", "Tone: negative darker, positive brighter", "Tape/analog noise floor" };
            for (int i = 0; i < 16; ++i) { auto* k = kE(e, id[i], x0 + 14 + (float) (i % 8) * 84.f, 240.f + (float) (i / 8) * 150.f, nm[i], tp[i]); if (i == 0) timeKnob[e] = k; }
            dyn(x0 + 14, 536, 676, 26, [this, e] { return juce::String("Effective time: ") + juce::String(effMs(e), 1) + " ms"; }, 14.f, col::dim); }
        panel(238, 592, 1414, 244, "ROUTING AND OUTPUT");
        label(250, 626, 100, 24, "ROUTING", 13, col::dim); seg(250, 650, 420, 38, gRouting, { "PARALLEL", "SERIES", "CROSS", "SPLIT" }, 0, "How the engines connect");
        knob(690, 620, 80, 94, gBlend, { gBlend }, "A/B BLEND", "Balance between engine A and engine B"); knob(780, 620, 80, 94, gMix, { gMix }, "DRY/WET", "Dry/wet mix of the whole delay"); knob(870, 620, 80, 94, gCrossover, { gCrossover }, "SPLIT FREQ", "Crossover frequency used by SPLIT routing");
        knob(960, 620, 80, 94, gDuck, { gDuck }, "DUCKING", "Lowers the echoes while the input plays"); knob(1050, 620, 80, 94, gDuckAtk, { gDuckAtk }, "DUCK ATTACK", "Ducking attack time"); knob(1140, 620, 80, 94, gDuckRel, { gDuckRel }, "DUCK REL", "Ducking release time");
        toggle(250, 716, 200, 36, gBassProt, { gBassProt }, "BASS PROTECT", "Keeps low frequencies out of the echoes"); toggle(460, 716, 200, 36, gSpill, { gSpill }, "SPILLOVER", "Echo tails keep ringing when a time or mode change happens");
        put<Note>(250, 770, 1380, 50, "Both engines share the tempo source (TEMPO SRC). Mode-specific controls are on MAGNETIC, SPECTRAL and MODULATION.", 15.f, 1380.f);
        knob(1240, 620, 80, 94, gTempoSrc, { gTempoSrc }, "TEMPO SRC", "0 = host tempo, 1 = manual BPM, 2 = tap tempo"); knob(1330, 620, 80, 94, gBpm, { gBpm }, "MANUAL BPM", "Tempo used when the source is manual");
    }
private:
    double effMs(int e) { const auto& s = ctx.s().cur().p; if (s.get(engId(e, eSync)) > 0.5f) return subdivisionMs(s.get(gBpm), (int) std::lround(s.get(engId(e, eSub))), 1e9).ms; return s.get(engId(e, eTime)); }
    Knob* timeKnob[2] = { nullptr, nullptr };
};

// ---- TEMPORAL: designer de taps + geradores + curvas de evolucao ----
class TemporalScreen : public ScreenBase {
public:
    explicit TemporalScreen(Host& h) : ScreenBase(h) {
        panel(238, 152, 1414, 330, "TAP DESIGNER (up to 32 taps)"); toggle(1230, 154, 130, 26, gTapsOn, { gTapsOn }, "TAPS ON", "Enable the programmed taps"); toggle(1370, 154, 140, 26, gEvoOn, { gEvoOn }, "EVOLUTION", "Apply the evolution curves below to the taps");
        put<TapGraph>(250, 186, 1390, 286, ctx, sel);
        button(500, 154, 110, 26, "EVEN x4", "Generate 4 evenly spaced taps from the current engine A time", [this] { gen(4, 0.f); }); button(618, 154, 110, 26, "EVEN x8", "Generate 8 evenly spaced taps", [this] { gen(8, 0.f); }); button(736, 154, 120, 26, "DECAY x6", "Generate 6 evenly spaced taps with falling level", [this] { gen(6, 4.f); }); button(864, 154, 90, 26, "CLEAR", "Remove all taps", [this] { editEx(ctx, [](Extras& x) { for (auto& t : x.designer.t) t = Tap(); }); });
        dyn(1000, 154, 220, 26, [this] { int n = 0; for (auto& t : ctx.s().cur().ex.designer.t) n += t.on; return juce::String(n) + " taps programmed, " + juce::String(host.proc().activeTaps.load()) + " active"; }, 13.f, col::dim);
        panel(238, 490, 1414, 150, "SELECTED TAP");
        dyn(250, 516, 120, 24, [this] { return "TAP " + juce::String(sel.i + 1); }, 16.f, col::orangeHi);
        auto T = [this](std::function<float(const Tap&)> g) { return [this, g] { return g(ctx.s().cur().ex.designer.t[(size_t) sel.i]); }; };
        auto S = [this](std::function<void(Tap&, float)> f) { return [this, f](float v) { editEx(ctx, [&](Extras& x) { f(x.designer.t[(size_t) sel.i], v); }); }; };
        auto num = [](float v) { return juce::String(v, 1); };
        button(250, 548, 70, 30, "ON", "Tap enabled", [this] { toggleTap(0); }, [this] { return tapOf().on; }); button(250, 584, 70, 28, "MUTE", "Mute this tap", [this] { toggleTap(1); }, [this] { return tapOf().mute; }); button(326, 548, 70, 30, "SOLO", "Solo this tap (others are silenced)", [this] { toggleTap(2); }, [this] { return tapOf().solo; }); button(326, 584, 70, 28, "ENG B", "Send this tap through engine B's colour (off = engine A)", [this] { toggleTap(3); }, [this] { return tapOf().engine != 0; });
        struct D { const char* n; const char* tip; float lo, hi, df; std::function<float(const Tap&)> g; std::function<void(Tap&, float)> s; std::function<juce::String(float)> f; };
        std::vector<D> ds = { { "TIME", "Tap time (ms after the input)", 0.f, (float) kMaxDelayMs, 0.f, [](const Tap& t) { return t.offsetMs; }, [](Tap& t, float v) { t.offsetMs = v; }, [](float v) { return v >= 1000 ? juce::String(v / 1000.f, 2) + " s" : juce::String((int) v) + " ms"; } },
            { "LEVEL", "Tap level (dB)", -60.f, 6.f, 0.f, [](const Tap& t) { return t.gainDb; }, [](Tap& t, float v) { t.gainDb = v; }, [](float v) { return juce::String(std::fabs(v) < 0.05f ? 0.f : v, 1) + " dB"; } },
            { "PAN", "Tap pan", -100.f, 100.f, 0.f, [](const Tap& t) { return t.pan; }, [](Tap& t, float v) { t.pan = v; }, [](float v) { return juce::String((int) std::lround(v)); } },
            { "PITCH", "Tap pitch (semitones)", -24.f, 24.f, 0.f, [](const Tap& t) { return t.pitch; }, [](Tap& t, float v) { t.pitch = std::round(v); }, [](float v) { return juce::String((int) std::lround(v)) + " st"; } },
            { "DETUNE", "Tap fine pitch (cents)", -50.f, 50.f, 0.f, [](const Tap& t) { return t.detune; }, [](Tap& t, float v) { t.detune = v; }, [](float v) { return juce::String((int) std::lround(v)) + " ct"; } },
            { "LOW CUT", "Tap low cut (Hz)", 20.f, 2000.f, 20.f, [](const Tap& t) { return t.low; }, [](Tap& t, float v) { t.low = v; }, [](float v) { return juce::String((int) v) + " Hz"; } },
            { "HIGH CUT", "Tap high cut (Hz)", 1000.f, 20000.f, 20000.f, [](const Tap& t) { return t.high; }, [](Tap& t, float v) { t.high = v; }, [](float v) { return juce::String((int) v) + " Hz"; } },
            { "SATURATION", "Tap saturation", 0.f, 100.f, 0.f, [](const Tap& t) { return t.saturation; }, [](Tap& t, float v) { t.saturation = v; }, [](float v) { return juce::String((int) std::lround(v)) + " %"; } },
            { "PROBABILITY", "Chance that this tap sounds on each pass", 0.f, 100.f, 100.f, [](const Tap& t) { return t.prob; }, [](Tap& t, float v) { t.prob = v; }, [](float v) { return juce::String((int) std::lround(v)) + " %"; } } };
        float x = 420; for (auto& d : ds) { put<FnKnob>(x, 520, 94, 106, d.n, d.tip, d.lo, d.hi, d.df, T(d.g), S(d.s), d.f); x += 102; } (void) num;
        panel(238, 648, 1414, 188, "ECHO EVOLUTION (applied to the taps)"); put<EvoEditor>(500, 682, 1140, 148, ctx, sel);
        static const char* nmc[5] = { "VOLUME", "BRIGHTNESS", "SATURATION", "PITCH", "STEREO" }; static const int cid[5] = { 0, 1, 2, 4, 5 };
        for (int i = 0; i < 5; ++i) button(250, 682.f + (float) i * 30.f, 236, 26, nmc[i], juce::String("Edit the ") + juce::String(nmc[i]).toLowerCase() + " evolution curve", [this, i] { sel.curve = cid[i]; }, [this, i] { return sel.curve == cid[i]; });
    }
private:
    const Tap& tapOf() { return ctx.s().cur().ex.designer.t[(size_t) sel.i]; }
    void toggleTap(int w) { editEx(ctx, [&](Extras& x) { auto& t = x.designer.t[(size_t) sel.i]; if (w == 0) t.on = !t.on; else if (w == 1) t.mute = !t.mute; else if (w == 2) t.solo = !t.solo; else t.engine = t.engine ? 0 : 1; }); }
    void gen(int n, float decayDb) { const auto& p = ctx.s().cur().p; double base = p.get(engId(0, eTime)); if (p.get(engId(0, eSync)) > 0.5f) base = subdivisionMs(p.get(gBpm), (int) std::lround(p.get(engId(0, eSub))), 1e9).ms; base = std::max(20.0, std::min((double) kMaxDelayMs / n, base));
        editEx(ctx, [&](Extras& x) { for (auto& t : x.designer.t) t = Tap(); for (int i = 0; i < n && i < kMaxTaps; ++i) { Tap t; t.on = true; t.offsetMs = (float) (base * (i + 1)); t.gainDb = -decayDb * (float) i; t.pan = (i % 2 ? 1.f : -1.f) * 40.f; x.designer.t[(size_t) i] = t; } }); const_cast<Sel&>(sel).i = 0; }
    Sel sel;
};

// ---- SEQUENCER ----
class SequencerScreen : public ScreenBase {
public:
    explicit SequencerScreen(Host& h) : ScreenBase(h) {
        panel(238, 152, 1414, 120, "SEQUENCER"); toggle(250, 184, 110, 34, gSeqOn, { gSeqOn }, "SEQ ON", "Enable the step sequencer (steps become taps)"); choice(370, 184, 130, 34, gSeqStep, subNames(), 0, "Step value (note length of one step)");
        knob(510, 176, 80, 94, gSeqLen, { gSeqLen }, "LENGTH", "Number of steps (1-64)"); knob(594, 176, 80, 94, gSeqSwing, { gSeqSwing }, "SWING", "Delays odd steps"); knob(678, 176, 80, 94, gSeqHuman, { gSeqHuman }, "HUMANIZE", "Random timing variation"); knob(762, 176, 80, 94, gSeqSeed, { gSeqSeed }, "SEED", "Random seed (humanize/probability)");
        label(860, 168, 200, 20, "PLAY MODE", 12, col::dim); seg(860, 190, 360, 34, gSeqMode, { "FWD", "REV", "PING", "RAND" }, 0, "Step order"); label(1240, 168, 200, 20, "DESTINATION", 12, col::dim); seg(1240, 190, 390, 34, gSeqDest, { "A", "B", "A+B" }, 0, "Which engine colour the steps use");
        panel(238, 280, 1000, 430, "STEPS"); put<SeqGrid>(250, 312, 976, 390, ctx);
        panel(1246, 280, 406, 430, "EUCLIDEAN GENERATOR"); toggle(1258, 312, 120, 32, gEucOn, { gEucOn }, "EUCLID ON", "Add the euclidean pattern as taps"); put<EuclidRing>(1258, 352, 382, 240, ctx);
        knob(1262, 604, 100, 100, gEucSteps, { gEucSteps }, "STEPS", "Euclidean steps"); knob(1380, 604, 100, 100, gEucHits, { gEucHits }, "HITS", "Euclidean hits"); knob(1498, 604, 100, 100, gEucRot, { gEucRot }, "ROTATE", "Euclidean rotation");
        panel(238, 718, 1414, 118, "TOOLS");
        button(250, 756, 170, 36, "RANDOMIZE", "Randomize the first LENGTH steps (on/off, level, pan, pitch)", [this] { rnd(); }); button(430, 756, 170, 36, "CLEAR", "Switch all steps off and reset their values", [this] { editEx(ctx, [](Extras& x) { for (auto& s : x.seq.s) s = SeqStep(); }); });
        button(610, 756, 250, 36, "COPY EUCLID TO STEPS", "Write the current euclidean pattern into the TRIG lane", [this] { fromEuc(); });
        put<Note>(880, 752, 760, 60, "Steps feed the same 32-tap limit as the designer. Modes 18-20 (rhythmic pattern, euclid, sequencer) use these steps as taps.", 15.f, 760.f);
    }
private:
    void rnd() { juce::Random r; const int len = (int) std::lround(ctx.get(gSeqLen)); editEx(ctx, [&](Extras& x) { for (int i = 0; i < len; ++i) { auto& s = x.seq.s[(size_t) i]; s.on = r.nextFloat() < 0.5f; s.gainDb = -r.nextFloat() * 12.f; s.pan = std::round((r.nextFloat() * 2 - 1) * 60.f); s.pitch = 0; s.prob = 100; } }); }
    void fromEuc() { const int st = (int) std::lround(ctx.get(gEucSteps)); bool on[64] = {}; bjorklund(st, (int) std::lround(ctx.get(gEucHits)), (int) std::lround(ctx.get(gEucRot)), on); editEx(ctx, [&](Extras& x) { for (int i = 0; i < 64; ++i) x.seq.s[(size_t) i].on = i < st && on[i]; }); ctx.put(gSeqLen, (float) st); }
};

// ---- MAGNETIC ----
class MagneticScreen : public ScreenBase {
public:
    explicit MagneticScreen(Host& h) : ScreenBase(h) {
        for (int e = 0; e < 2; ++e) { const float y0 = 152.f + (float) e * 346.f; panel(238, y0, 1414, 336, juce::String("ENGINE ") + (e ? "B" : "A") + " - TAPE HEADS AND TRANSPORT", (e ? col::cyan : col::orange).darker(0.25f));
            for (int h = 0; h < 4; ++h) { const float x = 252.f + (float) h * 176.f; toggle(x, y0 + 36, 160, 30, engId(e, eHd1On + h), { engId(e, eHd1On + h) }, "HEAD " + juce::String(h + 1), "Enable playback head " + juce::String(h + 1) + " (used by Multi-Head Tape and Magnetic Drum)");
                kE(e, eHd1Off + h, x, y0 + 74, "OFFSET", "Head position as % of the delay time"); kE(e, eHd1Gain + h, x + 80, y0 + 74, "GAIN", "Head level"); kE(e, eHd1Pan + h, x + 40, y0 + 178, "PAN", "Head pan"); }
            const char* nm[6] = { "SPEED", "AGE", "WOW", "FLUTTER", "NOISE", "DRIVE" }; const int id[6] = { eSpeed, eAge, eWow, eFlutter, eNoise, eDrive }; const char* tp[6] = { "Tape speed (changes the delay time and pitch like a real transport)", "Tape wear: dulls highs and adds irregularity", "Slow speed wobble", "Fast speed wobble", "Tape hiss", "Tape saturation" };
            for (int i = 0; i < 6; ++i) kE(e, id[i], 944.f + (float) (i % 3) * 86.f, y0 + 40.f + (float) (i / 3) * 130.f, nm[i], tp[i]);
            put<HeadResponse>(1216, y0 + 40, 424, 280, ctx, e);
            dyn(944, y0 + 300, 270, 28, [this, e] { return juce::String("Heads active: ") + juce::String((int) (ctx.get(engId(e, eHd1On)) + ctx.get(engId(e, eHd2On)) + ctx.get(engId(e, eHd3On)) + ctx.get(engId(e, eHd4On)))); }, 13.f, col::dim);
        }
    }
};

// ---- SPECTRAL ----
class SpectralScreen : public ScreenBase {
public:
    explicit SpectralScreen(Host& h) : ScreenBase(h) {
        for (int e = 0; e < 2; ++e) { const float y0 = 152.f + (float) e * 346.f; panel(238, y0, 1414, 336, juce::String("ENGINE ") + (e ? "B" : "A") + " - SPECTRAL BANDS (Spectral Delay, mode 26)", (e ? col::cyan : col::orange).darker(0.25f));
            for (int b = 0; b < 6; ++b) { const float x = 252.f + (float) b * 146.f; label(x, y0 + 34, 130, 22, "BAND " + juce::String(b + 1), 14, col::orangeHi); toggle(x + 30, y0 + 58, 70, 26, engId(e, eSpOn1 + b), { engId(e, eSpOn1 + b) }, "ON", "Band on/off");
                knobA(x + 25, y0 + 88, 70, 78, e, eSpT1 + b, "TIME", "Delay time of this band"); knobA(x + 25, y0 + 166, 70, 78, e, eSpF1 + b, "FEEDBACK", "Feedback of this band"); knobA(x + 25, y0 + 244, 70, 78, e, eSpG1 + b, "GAIN", "Level of this band"); }
            put<BandView>(1140, y0 + 40, 500, 200, ctx, e);
            for (int i = 0; i < 5; ++i) kE(e, eSpX1 + i, 1140.f + (float) i * 100.f, y0 + 244.f, ("X" + juce::String(i + 1)).toRawUTF8(), "Crossover between bands");
        }
    }
};

// ---- MODULATION (modulacao, pitch, granular, difusao, morph, freeze) ----
class ModulationScreen : public ScreenBase {
public:
    explicit ModulationScreen(Host& h) : ScreenBase(h) {
        for (int e = 0; e < 2; ++e) { const float y0 = 152.f + (float) e * 262.f; panel(238, y0, 1414, 252, juce::String("ENGINE ") + (e ? "B" : "A"), (e ? col::cyan : col::orange).darker(0.25f));
            struct K { int id; const char* n; const char* t; }; const std::vector<K> r1 = { { eModRate, "MOD RATE", "Modulation LFO rate" }, { eModDepth, "MOD DEPTH", "Modulation LFO depth (chorus/vibrato of the repeats)" }, { eWidth, "WIDTH", "Stereo width" }, { eDiffusion, "DIFFUSION", "Smears the repeats (diffused modes)" }, { ePitch, "PITCH", "Pitch shift in semitones (Shimmer/Harmonic modes)" }, { eDetune, "DETUNE", "Fine pitch in cents" }, { eShimmer, "SHIMMER", "Shimmer mix" }, { eHarm1, "HARM 1", "First harmonic interval (Harmonic Delay)" }, { eHarm2, "HARM 2", "Second harmonic interval (Harmonic Delay)" }, { eHarmMix, "HARM MIX", "Harmonic voices mix" } };
            const std::vector<K> r2 = { { eGrSize, "GRAIN SIZE", "Grain length (Granular Delay)" }, { eGrDens, "DENSITY", "Grain density" }, { eGrJit, "JITTER", "Random grain position" }, { eGrSpread, "SPREAD", "Grain stereo spread" }, { eGrMix, "GRAIN MIX", "Granular mix" }, { eRevLen, "REVERSE LEN", "Reverse segment length (Reverse Delay)" }, { eRevXf, "REV XFADE", "Reverse crossfade" }, { eSwell, "SWELL", "Swell amount (Swelling Delay)" }, { eSwellTime, "SWELL TIME", "Swell rise time" }, { eFreezeFade, "FREEZE FADE", "Fade time of the freeze/infinite tail" } };
            for (size_t i = 0; i < r1.size(); ++i) kE(e, r1[i].id, 250.f + (float) i * 140.f, y0 + 36, r1[i].n, r1[i].t); for (size_t i = 0; i < r2.size(); ++i) kE(e, r2[i].id, 250.f + (float) i * 140.f, y0 + 140, r2[i].n, r2[i].t); }
        panel(238, 676, 1414, 160, "TIME MORPH AND FREEZE");
        toggle(250, 712, 190, 38, gMorphOn, { gMorphOn }, "TIME MORPH", "Morph the delay time between the engine's TIME and TIME B"); knob(450, 704, 80, 94, gMorph, { gMorph }, "MORPH", "Morph position (0 = TIME, 100 = TIME B)"); kE(0, eMorphB, 540, 704, "A: TIME B", "Engine A morph target time"); kE(1, eMorphB, 630, 704, "B: TIME B", "Engine B morph target time");
        toggle(790, 712, 160, 38, gFreeze, { gFreeze }, "FREEZE", "Hold the current echoes"); toggle(960, 712, 160, 38, gInfinite, { gInfinite }, "INFINITE", "Feedback stays at maximum (infinite repeats)");
        put<Note>(790, 764, 840, 60, "Controls work only in the modes that implement them (Shimmer, Harmonic, Granular, Reverse, Swelling, Freeze, ...). Changing a mode does not reset these values.", 15.f, 840.f);
    }
};

// ---- VALVE ----
class ValveScreen : public ScreenBase {
public:
    explicit ValveScreen(Host& h) : ScreenBase(h) {
        panel(238, 152, 700, 330, "VALVE STAGE"); knob(256, 196, 100, 112, gDrive, { gDrive }, "DRIVE", "Valve drive: pushes the signal into saturation"); knob(376, 196, 100, 112, gWarmth, { gWarmth }, "WARMTH", "Warmth: rolls off the high end of the valve"); knob(496, 196, 100, 112, gBias, { gBias }, "BIAS", "Bias: asymmetry, adds even harmonics"); knob(616, 196, 100, 112, gValveMix, { gValveMix }, "VALVE MIX", "Blend of the valve in the wet signal");
        label(256, 330, 200, 22, "CHARACTER", 12, col::dim); seg(256, 352, 450, 38, gTubeChar, { "CLEAN", "VINTAGE", "AGGRESSIVE" }, 0, "Valve character"); label(256, 404, 200, 22, "OVERSAMPLING", 12, col::dim); seg(256, 426, 450, 38, gOversample, { "1x", "2x", "4x", "8x" }, 0, "Oversampling reduces aliasing (more CPU, more latency)");
        dyn(256, 459, 450, 20, [this] { return juce::String("Latency: ") + juce::String(host.proc().latencySamples()) + " samples (at the current settings)"; }, 14.f, col::dim);
        panel(946, 152, 706, 330, "TRANSFER CURVE (computed)"); put<ValveGraph>(960, 190, 678, 280, ctx, false);
        panel(238, 492, 940, 344, "HARMONICS OF A 1 kHz SINE (computed)"); put<ValveGraph>(252, 530, 912, 296, ctx, true);
        panel(1186, 492, 466, 344, "OUTPUT"); put<Meter>(1210, 560, 420, 30, [this] { return host.meterOut(); }); label(1210, 528, 300, 24, "OUTPUT PEAK", 12, col::dim, juce::Justification::centredLeft); put<Note>(1210, 620, 420, 180, "The graphs are computed by running the real valve code on a test signal whenever the settings change. They show the stage alone, not the whole delay.", 15.f, 420.f);
    }
};
} // namespace chronosui
