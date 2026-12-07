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
        sl.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag); sl.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); sl.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true); sl.setLookAndFeel(&look()); sl.setRange(lo, hi); if (lo > 0 && hi / lo >= 20.f) sl.setSkewFactorFromMidPoint(std::sqrt(lo * hi)); sl.setDoubleClickReturnValue(true, dflt);
        sl.onValueChange = [this] { if (!busy) set((float) sl.getValue()); }; sl.onDragStart = [this] { drag = true; }; sl.onDragEnd = [this] { drag = false; }; sl.setTooltip(tip); setTooltip(tip); addAndMakeVisible(sl);
        addAndMakeVisible(val); val.setJustificationType(juce::Justification::centred); val.setColour(juce::Label::textColourId, col::text); val.setInterceptsMouseClicks(false, false); refresh(); }
    ~FnKnob() override { sl.setLookAndFeel(nullptr); }
    bool logScale = false; bool showName = true, showValue = true; float valFrac = 0.f;   // arte pronta: sem nome (esta na arte), caixa de valor com fracao da altura
    void resized() override { auto b = getLocalBounds(); lh = valFrac > 0.f ? std::max(8, (int) std::lround((float) b.getHeight() * valFrac)) : std::max(10, std::min(b.getHeight() / 6, b.getWidth() / 5)); val.setFont(juce::FontOptions((float) lh * (valFrac > 0.f ? 0.78f : 0.95f))); val.setVisible(showValue); if (showValue) { vb = b.removeFromBottom(lh + 2); val.setBounds(vb.reduced(2, 0)); } if (showName) b.removeFromTop(lh); sl.setBounds(b); }
    void paint(juce::Graphics& g) override { if (showValue && valFrac > 0.f) { g.setColour(juce::Colour(0xff0b0b0c)); g.fillRoundedRectangle(vb.toFloat().reduced(1.f), 5.f); g.setColour(juce::Colour(0xff4a3524)); g.drawRoundedRectangle(vb.toFloat().reduced(1.5f), 5.f, 1.f); } if (!showName) return; g.setColour(col::dim); g.setFont(juce::FontOptions((float) lh * 0.78f).withKerningFactor(0.03f)); g.drawText(name, getLocalBounds().removeFromTop(lh), juce::Justification::centred, false); }
    void refresh() override { const float v = get(); if (!drag && std::fabs((float) sl.getValue() - v) > 1e-5f) { busy = true; sl.setValue(v, juce::dontSendNotification); busy = false; } val.setText(fmt(v), juce::dontSendNotification); }
private:
    juce::String name; std::function<float()> get; std::function<void(float)> set; std::function<juce::String(float)> fmt; juce::Slider sl; juce::Label val; bool busy = false, drag = false; int lh = 14; juce::Rectangle<int> vb;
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

// caixa de valor com setas (cima/baixo): roda do mouse, arrastar na vertical, duplo clique digita
class SpinBox : public juce::Component, public Refreshable, public juce::SettableTooltipClient {
public:
    SpinBox(std::function<float()> g, std::function<void(float)> s, float lo, float hi, float step, std::function<juce::String(float)> f, juce::String tip) : get(std::move(g)), set(std::move(s)), lo_(lo), hi_(hi), st(step), fmt(std::move(f)) { setTooltip(tip + ". Click the arrows, scroll, or drag up/down; double-click to type"); addChildComponent(ed); ed.setJustification(juce::Justification::centred); ed.onReturnKey = [this] { commit(); }; ed.onEscapeKey = [this] { ed.setVisible(false); }; ed.onFocusLost = [this] { ed.setVisible(false); }; refresh(); }
    void refresh() override { const float v = get(); if (v != cur) { cur = v; repaint(); } }
    void resized() override { ed.setBounds(getLocalBounds().reduced(2, 3).withTrimmedRight(18)); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f); g.setColour(juce::Colour(0xff0b0b0c)); g.fillRoundedRectangle(r, 5.f); g.setColour(juce::Colour(0xff4a3524)); g.drawRoundedRectangle(r, 5.f, 1.f);
        g.setColour(col::text); g.setFont(juce::FontOptions(r.getHeight() * 0.62f)); g.drawText(fmt(cur), r.withTrimmedRight(20), juce::Justification::centred);
        const float ax = r.getRight() - 13; g.setColour(col::text.withAlpha(0.85f)); juce::Path u, d; u.addTriangle(ax - 5, r.getCentreY() - 3, ax + 5, r.getCentreY() - 3, ax, r.getCentreY() - 9); d.addTriangle(ax - 5, r.getCentreY() + 3, ax + 5, r.getCentreY() + 3, ax, r.getCentreY() + 9); g.fillPath(u); g.fillPath(d); }
    void mouseDown(const juce::MouseEvent& e) override { y0 = e.position.y; v0 = get(); moved = false; if (e.position.x > (float) getWidth() - 22) { bump(e.position.y < (float) getHeight() * 0.5f ? 1 : -1); arrowHit = true; } else arrowHit = false; }
    void mouseDrag(const juce::MouseEvent& e) override { if (arrowHit) return; const float dy = y0 - e.position.y; if (std::fabs(dy) > 2.f) moved = true; if (moved) apply(v0 + std::round(dy / 6.f) * st); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (std::fabs(w.deltaY) > 0.001f) bump(w.deltaY > 0 ? 1 : -1); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { if (e.position.x > (float) getWidth() - 22) return; ed.setText(juce::String(get(), 2), false); ed.setVisible(true); ed.grabKeyboardFocus(); ed.selectAll(); }
private:
    void bump(int d) { apply(get() + (float) d * st); }
    void apply(float v) { set(std::max(lo_, std::min(hi_, v))); refresh(); repaint(); }
    void commit() { auto t = ed.getText(); float v = t.retainCharacters("0123456789.-").getFloatValue(); if (t.containsIgnoreCase("k") && !t.containsIgnoreCase("ms")) v *= 1000.f; else if (t.containsIgnoreCase("s") && !t.containsIgnoreCase("ms") && hi_ > 1000.f && lo_ >= 0.f && hi_ - lo_ > 5000.f) v *= 1000.f; apply(v); ed.setVisible(false); }
    std::function<float()> get; std::function<void(float)> set; float lo_, hi_, st; std::function<juce::String(float)> fmt; float cur = -1e9f, y0 = 0, v0 = 0; bool moved = false, arrowHit = false; juce::TextEditor ed;
};
// lista suspensa ligada a funcoes (estado fora dos parametros)
class FnChoice : public juce::ComboBox, public Refreshable {
public:
    FnChoice(const juce::StringArray& items, std::function<int()> g, std::function<void(int)> s, juce::String tip) : get(std::move(g)), set(std::move(s)) { setLookAndFeel(&look()); addItemList(items, 1); setTooltip(tip); setJustificationType(juce::Justification::centredLeft); onChange = [this] { if (!busy) set(getSelectedId() - 1); }; refresh(); }
    ~FnChoice() override { setLookAndFeel(nullptr); }
    void refresh() override { const int id = get() + 1; if (getSelectedId() != id) { busy = true; setSelectedId(id, juce::dontSendNotification); busy = false; } }
private: std::function<int()> get; std::function<void(int)> set; bool busy = false;
};

// slider horizontal ligado a funcoes
class FnSlider : public juce::Slider, public Refreshable {
public:
    FnSlider(float lo, float hi, float df, std::function<float()> g, std::function<void(float)> s, juce::String tip) : get(std::move(g)), set(std::move(s)) { setSliderStyle(juce::Slider::LinearHorizontal); setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); setLookAndFeel(&look()); setRange(lo, hi); setDoubleClickReturnValue(true, df); setTooltip(tip); onValueChange = [this] { if (!busy) set((float) getValue()); }; refresh(); }
    ~FnSlider() override { setLookAndFeel(nullptr); }
    void refresh() override { const float v = get(); if (!isMouseButtonDown() && std::fabs((float) getValue() - v) > 1e-5f) { busy = true; setValue(v, juce::dontSendNotification); busy = false; } }
private: std::function<float()> get; std::function<void(float)> set; bool busy = false;
};
// VU de agulha: nivel de pico real da saida do hospedeiro (-20 a +3 dB)
class VuDial : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit VuDial(std::function<float()> f) : get(std::move(f)) { setTooltip("Output level (peak, dBFS). 0 dBFS reads +3 on this face"); }
    void refresh() override { const float v = get(); const float db = v > 1e-5f ? 20.f * std::log10(v) : -60.f; const float t = std::max(-20.f, std::min(3.f, db + 3.f)); const float n = t > pos ? pos + (t - pos) * 0.5f : pos + (t - pos) * 0.12f; if (std::fabs(n - pos) > 0.01f) { pos = n; repaint(); } }
    static float frac(float db) { static const float d[9] = { -20, -10, -7, -5, -3, -1, 0, 1, 3 }, f[9] = { 0.f, 0.28f, 0.42f, 0.53f, 0.65f, 0.78f, 0.84f, 0.90f, 1.f }; db = std::max(-20.f, std::min(3.f, db)); for (int i = 1; i < 9; ++i) if (db <= d[i]) return f[i - 1] + (f[i] - f[i - 1]) * (db - d[i - 1]) / (d[i] - d[i - 1]); return 1.f; }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); juce::ColourGradient gr(juce::Colour(0xffffcc72), r.getCentreX(), r.getBottom(), juce::Colour(0xff9a4d0c), r.getCentreX(), r.getY(), true); g.setGradientFill(gr); g.fillRoundedRectangle(r, 8.f); g.setColour(juce::Colour(0xff2a1a0c)); g.drawRoundedRectangle(r.reduced(1), 8.f, 2.f);
        const float cx = r.getCentreX(), cy = r.getBottom() - 6.f, Rx = r.getWidth() * 0.46f, Ry = r.getHeight() * 0.80f; const float a0 = -0.95f, a1 = 0.95f; auto ang = [&](float db) { return a0 + (a1 - a0) * frac(db); };
        auto P = [&](float db, float k) { const float a = ang(db); return juce::Point<float>(cx + std::sin(a) * Rx * k, cy - std::cos(a) * Ry * k); };
        static const float tk[] = { -20, -10, -7, -5, -3, -1, 0, 1, 3 }; g.setFont(juce::FontOptions(r.getHeight() * 0.15f)); for (float db : tk) { g.setColour(db > 0 ? juce::Colour(0xffc0200f) : juce::Colour(0xff2a1a0c)); const auto p0 = P(db, 0.90f), p1 = P(db, 0.97f), pt = P(db, 0.78f); g.drawLine(p0.x, p0.y, p1.x, p1.y, 1.8f); g.drawText((db > 0 ? "+" : "") + juce::String((int) db), (int) pt.x - 16, (int) pt.y - 8, 32, 16, juce::Justification::centred); }
        { juce::Path red; for (int i = 0; i <= 12; ++i) { const auto q = P(3.f * (float) i / 12.f, 0.94f); if (i == 0) red.startNewSubPath(q); else red.lineTo(q); } g.setColour(juce::Colour(0xffc0200f)); g.strokePath(red, juce::PathStrokeType(4.f)); }
        g.setColour(juce::Colour(0xff2a1a0c)); g.setFont(juce::FontOptions(r.getHeight() * 0.18f).withStyle("Bold")); g.drawText("dB", getLocalBounds().withY((int) (r.getHeight() * 0.50f)).withHeight((int) (r.getHeight() * 0.22f)), juce::Justification::centred);
        const auto np = P(pos, 0.92f); g.setColour(juce::Colour(0xff1a1008)); g.drawLine(cx, cy, np.x, np.y, 2.4f); g.fillEllipse(cx - 5, cy - 5, 10, 10); }
private: std::function<float()> get; float pos = -20.f;
};

struct Note : juce::Component { juce::String t; float px, refW; juce::Colour c; Note(juce::String s, float size, float w, juce::Colour cc = col::dim) : t(std::move(s)), px(size), refW(w), c(cc) { setInterceptsMouseClicks(false, false); } void paint(juce::Graphics& g) override { g.setColour(c); g.setFont(juce::FontOptions(px * (float) getWidth() / refW)); g.drawFittedText(t, getLocalBounds(), juce::Justification::topLeft, 6, 1.f); } };
struct Sel { int i = 0; int curve = 0; float rangeMs = 4000.f; float snapMs = 0.f; };

// ---- designer de taps: hastes (x = tempo, y = ganho). clique seleciona; arrastar move; duplo clique no vazio cria; botao direito apaga; roda do mouse muda a escala de tempo ----
class TapGraph : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    TapGraph(Ctx c, Sel& s) : ctx(c), sel(s) { setTooltip("Tap designer: click a stem to select, drag to change time (x) and level (y). Double-click empty space to add a tap, right-click a tap to remove it, mouse wheel changes the time range."); }
    void refresh() override { uint64_t h = 1469598103934665603ull; for (auto& t : ctx.s().cur().ex.designer.t) { uint32_t u; std::memcpy(&u, &t.offsetMs, 4); h = (h ^ u) * 1099511628211ull; std::memcpy(&u, &t.gainDb, 4); h = (h ^ u) * 1099511628211ull; h = (h ^ (uint64_t) (t.on + 2 * t.mute + 4 * t.solo + 8 * t.engine)) * 1099511628211ull; } h ^= (uint64_t) sel.i * 131 + (uint64_t) sel.rangeMs; if (h != last) { last = h; repaint(); } }
    bool art = false; R plotA;   // modo arte: plotA = area do grafico (coordenadas locais); eixo de 0 a -36 dB, numeros dos taps e regua de tempo como no mockup
    void paint(juce::Graphics& g) override {
        if (art) { paintArt(g); return; }
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); area(); const auto& s = ctx.s().cur();
        for (int d = 0; d <= 6; ++d) { const float y = a.getY() + a.getHeight() * (float) d / 6.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, a.getX(), a.getRight()); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); g.drawText(juce::String(-10 * d + 6) + " dB", (int) r.getX() + 2, (int) y - 7, 44, 14, juce::Justification::centredRight); }
        for (int i = 0; i <= 8; ++i) { const float x = a.getX() + a.getWidth() * (float) i / 8.f; g.setColour(juce::Colour(0xff1c1e21)); g.drawVerticalLine((int) x, a.getY(), a.getBottom()); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); const float t = sel.rangeMs * (float) i / 8.f; g.drawText(t >= 1000 ? juce::String(t / 1000.f, 2) + " s" : juce::String((int) t) + " ms", (int) x - 30, (int) a.getBottom() + 2, 60, 14, juce::Justification::centred); }
        for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.ex.designer.t[(size_t) i]; if (!t.on) continue; const auto p = pos(t); const bool se = i == sel.i; const juce::Colour c = (t.engine ? col::cyan : col::orangeHi).withAlpha(t.mute ? 0.3f : 1.f);
            g.setColour(c); g.drawLine(p.x, a.getBottom(), p.x, p.y, se ? 3.f : 1.8f); g.fillEllipse(p.x - (se ? 6.f : 4.f), p.y - (se ? 6.f : 4.f), se ? 12.f : 8.f, se ? 12.f : 8.f); if (t.solo) { g.setColour(col::text); g.setFont(juce::FontOptions(11.f)); g.drawText("S", (int) p.x - 6, (int) p.y - 22, 12, 12, juce::Justification::centred); } g.setColour(col::text); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(i + 1), (int) p.x - 8, (int) a.getBottom() - 14, 16, 12, juce::Justification::centred); }
    }
    void mouseDown(const juce::MouseEvent& e) override { const int i = hit(e.position); if (e.mods.isPopupMenu()) { if (i >= 0) editEx(ctx, [i](Extras& x) { x.designer.t[(size_t) i].on = false; }); return; } if (i >= 0) { sel.i = i; dragging = true; } repaint(); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { if (hit(e.position) >= 0) return; int fr = -1; for (int i = 0; i < kMaxTaps; ++i) if (!ctx.s().cur().ex.designer.t[(size_t) i].on) { fr = i; break; } if (fr < 0) return; const auto p = fromPos(e.position); editEx(ctx, [&](Extras& x) { Tap t; t.on = true; t.offsetMs = p.x; t.gainDb = p.y; x.designer.t[(size_t) fr] = t; }); sel.i = fr; dragging = true; }
    void mouseDrag(const juce::MouseEvent& e) override { if (!dragging) return; auto p = fromPos(e.position); if (sel.snapMs > 1.f) p.x = std::round(p.x / sel.snapMs) * sel.snapMs; const int i = sel.i; editEx(ctx, [&](Extras& x) { x.designer.t[(size_t) i].offsetMs = p.x; x.designer.t[(size_t) i].gainDb = p.y; }); }
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { static const float rg[4] = { 1000, 2000, 4000, 10000 }; int k = 2; for (int i = 0; i < 4; ++i) if (rg[i] == sel.rangeMs) k = i; k = std::max(0, std::min(3, k + (w.deltaY > 0 ? -1 : 1))); sel.rangeMs = rg[k]; repaint(); }
private:
    void area() { if (art) { a = plotA; return; } auto r = getLocalBounds().toFloat(); a = { r.getX() + 52, r.getY() + 8, r.getWidth() - 64, r.getHeight() - 30 }; }
    float top() const { return art ? 0.f : 6.f; } float span() const { return art ? 36.f : 60.f; }
    juce::Point<float> pos(const Tap& t) { area(); return { a.getX() + a.getWidth() * std::min(1.f, t.offsetMs / sel.rangeMs), a.getY() + a.getHeight() * std::max(0.f, std::min(1.f, (top() - t.gainDb) / span())) }; }
    juce::Point<float> fromPos(juce::Point<float> p) { area(); return { std::max(0.f, std::min((float) kMaxDelayMs, sel.rangeMs * (p.x - a.getX()) / a.getWidth())), std::max(art ? -36.f : -54.f, std::min(top(), top() - span() * (p.y - a.getY()) / a.getHeight())) }; }
    void paintArt(juce::Graphics& g) {
        area(); const auto& s = ctx.s().cur(); for (int d = 0; d <= 6; ++d) { const float y = a.getY() + a.getHeight() * (float) d / 6.f; g.setColour(juce::Colours::white.withAlpha(0.07f)); g.drawHorizontalLine((int) y, a.getX() - 28.f, a.getRight()); }
        g.setColour(juce::Colours::white.withAlpha(0.18f)); g.drawVerticalLine((int) (a.getX() - 28.f), a.getY() - 8, a.getBottom());
        for (int i = 0; i <= 10; ++i) { const float x = a.getX() + a.getWidth() * (float) i / 10.f; const float t = sel.rangeMs * (float) i / 10.f; g.setColour(col::text.withAlpha(0.8f)); g.setFont(juce::FontOptions(15.f)); g.drawText(t >= 1000 ? juce::String(t / 1000.f, 2) + " s" : juce::String((int) t) + " ms", (int) x - 34, (int) a.getBottom() + 46, 68, 20, juce::Justification::centred); }
        float lastNum = -100.f; for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.ex.designer.t[(size_t) i]; if (!t.on) continue; const bool se = i == sel.i; if ((pass == 0) == se) continue; const auto p = pos(t); const juce::Colour c = (t.engine ? col::cyan : col::orangeHi).withAlpha(t.mute ? 0.3f : 1.f);
            g.setColour(c.withAlpha(0.9f)); g.drawLine(p.x, a.getBottom(), p.x, p.y, se ? 3.f : 2.f); g.setColour(c.withAlpha(0.25f)); g.fillEllipse(p.x - 9, p.y - 9, 18, 18); g.setColour(c); g.fillEllipse(p.x - (se ? 7.f : 5.f), p.y - (se ? 7.f : 5.f), se ? 14.f : 10.f, se ? 14.f : 10.f);
            if (se) { g.setColour(col::text); const float q = 14.f; juce::Path bx; bx.addRectangle(p.x - q, p.y - q, 2 * q, 2 * q); juce::Path dashed; const float dl[2] = { 4.f, 3.f }; juce::PathStrokeType(1.5f).createDashedStroke(dashed, bx, dl, 2); g.fillPath(dashed); }
            if (t.solo) { g.setColour(col::text); g.setFont(juce::FontOptions(13.f)); g.drawText("S", (int) p.x - 6, (int) p.y - 28, 12, 12, juce::Justification::centred); }
            if (se || p.x - lastNum > 24.f) { g.setColour(se ? col::orangeHi : col::text.withAlpha(0.9f)); g.setFont(juce::FontOptions(se ? 22.f : 15.f)); g.drawText(juce::String(i + 1), (int) p.x - 14, (int) a.getBottom() + 14, 28, 24, juce::Justification::centred); if (!se) lastNum = p.x; } }
        g.setColour(col::text); g.setFont(juce::FontOptions(15.f)); for (int e = 0; e < 2; ++e) { const float lx = getWidth() - (e == 0 ? 280.f : 130.f); g.setColour((e ? col::cyan : col::orangeHi)); g.fillEllipse(lx, 12.f, 14, 14); g.setColour(col::text); g.drawText(e ? "B (Engine B)" : "A (Engine A)", (int) lx + 22, 8, 120, 22, juce::Justification::centredLeft); }
    }
    int hit(juce::Point<float> p) { int best = -1; float bd = 14.f; const auto& s = ctx.s().cur(); for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.ex.designer.t[(size_t) i]; if (!t.on) continue; const auto q = pos(t); const float d = std::fabs(q.x - p.x); if (d < bd && p.y > q.y - 10) { bd = d; best = i; } } return best; }
    Ctx ctx; Sel& sel; R a; bool dragging = false; uint64_t last = 0;
};

// ---- curvas de evolucao (ate 8 pontos): clique cria, arrastar move, duplo clique num ponto remove ----
class EvoEditor : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    EvoEditor(Ctx c, Sel& s) : ctx(c), sel(s) { setTooltip("Echo evolution curve: how the selected property changes from the first to the last echo. Click to add a point, drag to move, double-click a point to remove it."); }
    void refresh() override { const auto& cv = ctx.s().cur().ex.evo.c[(size_t) sel.curve]; uint64_t h = (uint64_t) cv.n * 7 + (uint64_t) sel.curve; for (int i = 0; i < cv.n; ++i) { uint32_t u; std::memcpy(&u, &cv.x[(size_t) i], 4); h = h * 1315423911ull + u; std::memcpy(&u, &cv.y[(size_t) i], 4); h = h * 1315423911ull + u; } if (h != last) { last = h; repaint(); } }
    bool mini = false;   // modo arte: linha fina com pontos, sem moldura nem textos (o nome da curva fica ao lado)
    void paint(juce::Graphics& g) override {
        if (mini) { area(); const auto& cv = ctx.s().cur().ex.evo.c[(size_t) sel.curve]; const juce::Colour cc = sel.curve == 0 ? col::orange : sel.curve == 1 ? col::cyan : sel.curve == 2 ? col::orangeHi : sel.curve == 4 ? col::violet : col::green; g.setColour(juce::Colours::white.withAlpha(0.07f)); g.drawHorizontalLine((int) a.getCentreY(), a.getX(), a.getRight()); juce::Path p; for (int i = 0; i <= 120; ++i) { const float t = (float) i / 120.f; const juce::Point<float> q(a.getX() + a.getWidth() * t, a.getBottom() - a.getHeight() * evoAt(cv, t)); if (i == 0) p.startNewSubPath(q); else p.lineTo(q); } g.setColour(cc); g.strokePath(p, juce::PathStrokeType(2.f)); for (int i = 0; i < cv.n; ++i) { const auto q = pt(cv, i); g.setColour(cc.withAlpha(0.3f)); g.fillEllipse(q.x - 8, q.y - 8, 16, 16); g.setColour(cc.brighter(0.3f)); g.fillEllipse(q.x - 4.5f, q.y - 4.5f, 9, 9); } return; }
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
    void area() { auto r = getLocalBounds().toFloat(); a = mini ? R(r.getX() + 8, r.getY() + 5, r.getWidth() - 16, r.getHeight() - 10) : R(r.getX() + 52, r.getY() + 10, r.getWidth() - 66, r.getHeight() - 30); }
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
        auto r = getLocalBounds().toFloat(); if (!art) { g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); } const int len = (int) std::lround(ctx.get(gSeqLen)); const auto& d = ctx.s().cur().ex.seq; static const char* nm[5] = { "TRIG", "VEL", "PAN", "PITCH", "PROB" };
        const float lw = art ? 0.f : 50.f, cw = (r.getWidth() - lw - (art ? 0.f : 6.f)) / 64.f, lh = r.getHeight() / 5.f;
        for (int l = 0; l < 5; ++l) { const float y = (float) l * lh; if (!art) { g.setColour(col::dim); g.setFont(juce::FontOptions(12.f)); g.drawText(nm[l], 2, (int) y, (int) lw - 4, (int) lh, juce::Justification::centredLeft); }
            for (int i = 0; i < 64; ++i) { const auto& s = d.s[(size_t) i]; const float x = lw + (float) i * cw; juce::Rectangle<float> c(x + 0.5f, y + 2.f, cw - 1.f, lh - 4.f); const float al = i < len ? 1.f : 0.3f; g.setColour(juce::Colour(0xff17191c).withAlpha(al)); g.fillRect(c);
                if (l == 0) { if (s.on) { g.setColour(col::orange.withAlpha(al)); g.fillRect(c.reduced(1)); } } else { const float v = l == 1 ? (s.gainDb + 60.f) / 66.f : l == 2 ? (s.pan + 100.f) / 200.f : l == 3 ? (s.pitch + 24.f) / 48.f : s.prob / 100.f; g.setColour(art ? laneCol(l, s.on).withAlpha(al) : (s.on ? col::orangeHi : col::copper.darker(0.5f)).withAlpha(al)); if (l == 2 || l == 3) { const float mid = c.getCentreY(); const float yy = c.getBottom() - c.getHeight() * std::max(0.f, std::min(1.f, v)); g.fillRect(juce::Rectangle<float>(c.getX() + 1, std::min(mid, yy), c.getWidth() - 2, std::max(1.5f, std::fabs(mid - yy)))); } else g.fillRect(c.getX() + 1, c.getBottom() - c.getHeight() * std::max(0.f, std::min(1.f, v)), c.getWidth() - 2, c.getHeight() * std::max(0.f, std::min(1.f, v))); } }
            if (!art) { g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, lw, r.getRight()); } }
        if (!art) for (int i = 0; i < 64; i += 4) { g.setColour(col::dim.withAlpha(0.7f)); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(i + 1), (int) (lw + (float) i * cw), (int) r.getBottom() - 11, 20, 10, juce::Justification::left); }
    }
    bool art = false;   // arte pronta: sem moldura nem rotulos de trilha (a arte os traz); cores por trilha
    static juce::Colour laneCol(int l, bool on) { static const juce::Colour c[5] = { juce::Colour(0xffe87827), juce::Colour(0xffffa24a), juce::Colour(0xff8fb4e8), juce::Colour(0xffb27de0), juce::Colour(0xff3fc6b8) }; return on ? c[l] : c[l].withMultipliedBrightness(0.55f); }
    void mouseDown(const juce::MouseEvent& e) override { apply(e, true); } void mouseDrag(const juce::MouseEvent& e) override { apply(e, false); }
private:
    void apply(const juce::MouseEvent& e, bool down) {
        auto r = getLocalBounds().toFloat(); const float lw = art ? 0.f : 50.f, cw = (r.getWidth() - lw - (art ? 0.f : 6.f)) / 64.f, lh = r.getHeight() / 5.f; const int i = (int) std::floor((e.position.x - lw) / cw), l = (int) std::floor(e.position.y / lh); if (i < 0 || i > 63 || l < 0 || l > 4) return;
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
    bool art = false;
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat(); if (art) { const int st = std::max(1, std::min(64, (int) std::lround(ctx.get(gEucSteps)))), hi = std::max(0, std::min(st, (int) std::lround(ctx.get(gEucHits)))), ro = (int) std::lround(ctx.get(gEucRot)); bool on[64] = {}; bjorklund(st, hi, ro, on); const auto c = r.getCentre(); const float R0 = std::min(r.getWidth(), r.getHeight()) * 0.5f - 7.f; for (int i = 0; i < st; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) st - juce::MathConstants<float>::halfPi; const juce::Point<float> p(c.x + R0 * std::cos(a), c.y + R0 * std::sin(a)); if (on[i]) { g.setColour(col::orange.withAlpha(0.3f)); g.fillEllipse(p.x - 8, p.y - 8, 16, 16); g.setColour(col::orangeHi); g.fillEllipse(p.x - 4.5f, p.y - 4.5f, 9, 9); } else { g.setColour(col::orange.withAlpha(0.35f)); g.fillEllipse(p.x - 2.2f, p.y - 2.2f, 4.4f, 4.4f); } } return; } panelBox(g, r); const int st = std::max(1, std::min(64, (int) std::lround(ctx.get(gEucSteps)))), hi = std::max(0, std::min(st, (int) std::lround(ctx.get(gEucHits)))), ro = (int) std::lround(ctx.get(gEucRot)); bool on[64] = {}; bjorklund(st, hi, ro, on);
        const auto c = r.getCentre(); const float R0 = std::min(r.getWidth(), r.getHeight()) * 0.38f; juce::Path poly; bool first = true; for (int i = 0; i < st; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) st - juce::MathConstants<float>::halfPi; const juce::Point<float> p(c.x + R0 * std::cos(a), c.y + R0 * std::sin(a)); g.setColour(on[i] ? col::orange : juce::Colour(0xff3a3e44)); g.fillEllipse(p.x - (on[i] ? 7.f : 4.f), p.y - (on[i] ? 7.f : 4.f), on[i] ? 14.f : 8.f, on[i] ? 14.f : 8.f); if (on[i]) { if (first) { poly.startNewSubPath(p); first = false; } else poly.lineTo(p); } }
        if (!first) { poly.closeSubPath(); g.setColour(col::copper.withAlpha(0.6f)); g.strokePath(poly, juce::PathStrokeType(1.5f)); } g.setColour(col::orangeHi); g.setFont(juce::FontOptions(20.f)); g.drawText(juce::String(hi) + " / " + juce::String(st), getLocalBounds().withSizeKeepingCentre(120, 30), juce::Justification::centred); }
private: Ctx ctx; int last = -1;
};

// ---- resposta calculada das cabecas de fita (pente): |soma g_i e^{-jw d_i}| ----
class HeadResponse : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    HeadResponse(Ctx c, int e) : ctx(c), eng(e) { setTooltip("Computed tone response of the tape path: sum of the enabled head levels, low cut and high cut. It is a calculation from the settings, not a measurement of the audio (the comb effect of the head spacing is not drawn)."); }
    void refresh() override { uint64_t h = 0; for (int p : { eTime, eSync, eSub, eHd1On, eHd2On, eHd3On, eHd4On, eHd1Off, eHd2Off, eHd3Off, eHd4Off, eHd1Gain, eHd2Gain, eHd3Gain, eHd4Gain, eHigh, eLow, eAge }) { float v = ctx.get(engId(engNow(), p)); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } h ^= (uint64_t) std::lround(ctx.get(gBpm) * 10); if (h != last) { last = h; repaint(); } }
    bool art = false;   // arte: eixos e rotulos ja estao na arte; faixa de +12 a -12 dB
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); if (!art) { g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f); } const R a = art ? r : R(r.getX() + 36, r.getY() + 8, r.getWidth() - 44, r.getHeight() - 24); double ms = ctx.get(engId(engNow(), eTime)); if (ctx.get(engId(engNow(), eSync)) > 0.5f) ms = subdivisionMs(ctx.get(gBpm), (int) std::lround(ctx.get(engId(engNow(), eSub))), 1e9).ms;
        if (art) { for (int d = 0; d <= 4; ++d) { g.setColour(juce::Colours::white.withAlpha(0.06f)); g.drawHorizontalLine((int) (a.getY() + a.getHeight() * (float) d / 4.f), a.getX(), a.getRight()); } } else
        for (int d = 0; d <= 4; ++d) { const float y = a.getY() + a.getHeight() * (float) d / 4.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, a.getX(), a.getRight()); g.setColour(col::dim); g.setFont(juce::FontOptions(10.f)); g.drawText(juce::String(6 - 12 * d), (int) r.getX(), (int) y - 6, 32, 12, juce::Justification::centredRight); }
        if (!art) for (float f : { 100.f, 1000.f, 10000.f }) { const float x = a.getX() + a.getWidth() * std::log10(f / 20.f) / 3.f; g.setColour(juce::Colour(0xff1c1e21)); g.drawVerticalLine((int) x, a.getY(), a.getBottom()); g.setColour(col::dim); g.setFont(juce::FontOptions(10.f)); g.drawText(f >= 1000 ? juce::String((int) (f / 1000)) + "k" : juce::String((int) f), (int) x - 16, (int) a.getBottom() + 2, 32, 12, juce::Justification::centred); }
        juce::Path p; bool any = false; for (int i = 0; i <= 200; ++i) { const double f = 20.0 * std::pow(1000.0, (double) i / 200.0); double re = 0, im = 0; for (int h = 0; h < 4; ++h) { if (ctx.get(engId(engNow(), eHd1On + h)) < 0.5f) continue; const double d = ms * 0.001 * ctx.get(engId(engNow(), eHd1Off + h)) * 0.01, gn = std::pow(10.0, ctx.get(engId(engNow(), eHd1Gain + h)) / 20.0); if (art) { re += gn * gn; any = true; continue; } re += gn * std::cos(6.283185307 * f * d); im -= gn * std::sin(6.283185307 * f * d); any = true; }
            const double lo = ctx.get(engId(engNow(), eLow)), hi = ctx.get(engId(engNow(), eHigh)); double mag = (art ? std::sqrt(re) : std::sqrt(re * re + im * im)) / (1.0 + std::pow(lo / f, 2.0)) * 1.0 / std::sqrt(1.0 + std::pow(f / hi, 2.0)) ; const float db = (float) (20.0 * std::log10(std::max(1e-4, mag))); const juce::Point<float> q(a.getX() + a.getWidth() * (float) i / 200.f, a.getY() + a.getHeight() * std::max(0.f, std::min(1.f, ((art ? 12.f : 6.f) - db) / (art ? 24.f : 48.f)))); if (i == 0) p.startNewSubPath(q); else p.lineTo(q); }
        if (any) { if (art) { juce::Path fill = p; fill.lineTo(a.getRight(), a.getBottom()); fill.lineTo(a.getX(), a.getBottom()); fill.closeSubPath(); g.setColour(col::orange.withAlpha(0.12f)); g.fillPath(fill); } g.setColour(col::orange); g.strokePath(p, juce::PathStrokeType(art ? 2.6f : 2.f)); } else { g.setColour(col::dim); g.setFont(juce::FontOptions(14.f)); g.drawText("No head enabled", a, juce::Justification::centred); }
    }
public: std::function<int()> engSel;
private: int engNow() const { return engSel ? engSel() : eng; }
    Ctx ctx; int eng; uint64_t last = 0;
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

// ---- janelinha com controles (balao): usada para parametros que a arte nao mostra (extras do engine, ajustes globais) ----
class ExtrasPanel : public juce::Component, private juce::Timer {
public:
    ExtrasPanel(Host& h, const juce::String& title, int cols, int rows) : ctx{ h }, ttl(title), nc(cols), nr(rows) { setSize(cols * 104 + 20, rows * 118 + 44); startTimerHz(20); }
    ~ExtrasPanel() override { stopTimer(); }
    Knob* knob(int c, int r, int rd, std::vector<int> wr, const juce::String& nm, const juce::String& tip) { auto k = std::make_unique<Knob>(ctx, rd, std::move(wr), nm, tip); k->setBounds(10 + c * 104, 36 + r * 118, 98, 112); addAndMakeVisible(*k); refs.push_back(k.get()); own.push_back(std::move(k)); return static_cast<Knob*>(own.back().get()); }
    template <class T, class... A> T* add(int x, int y, int w, int h, A&&... a) { auto c = std::make_unique<T>(std::forward<A>(a)...); c->setBounds(x, y, w, h); addAndMakeVisible(*c); if (auto* r = dynamic_cast<Refreshable*>(c.get())) refs.push_back(r); own.push_back(std::move(c)); return static_cast<T*>(own.back().get()); }
    Ctx ctx;
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff14161a)); g.setColour(col::copper); g.drawRect(getLocalBounds(), 1); g.setColour(col::orangeHi); g.setFont(juce::FontOptions(16.f).withKerningFactor(0.06f)); g.drawText(ttl, 12, 6, getWidth() - 24, 26, juce::Justification::centredLeft); }
private:
    void timerCallback() override { for (auto* r : refs) r->refresh(); }
    juce::String ttl; int nc, nr; std::vector<std::unique_ptr<juce::Component>> own; std::vector<Refreshable*> refs;
};
inline void showExtras(juce::Component& from, std::unique_ptr<ExtrasPanel> p) { juce::CallOutBox::launchAsynchronously(std::move(p), from.getScreenBounds(), nullptr); }

// ---- diagrama do fluxo de sinal (redesenhado conforme o roteamento e os engines ligados) ----
class FlowView : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit FlowView(Ctx c) : ctx(c) { setTooltip("Signal flow: drawn from the real routing and engine on/off state"); }
    void refresh() override { const int h = (int) std::lround(ctx.get(gRouting)) * 4 + (int) (ctx.get(engId(0, eOn)) > 0.5f) * 2 + (int) (ctx.get(engId(1, eOn)) > 0.5f); if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        const float s = (float) getWidth() / 474.f; g.addTransform(juce::AffineTransform::scale(s)); const int rt = (int) std::lround(ctx.get(gRouting)); const bool oa = ctx.get(engId(0, eOn)) > 0.5f, ob = ctx.get(engId(1, eOn)) > 0.5f;
        auto line = [&](float x0, float y0, float x1, float y1) { g.setColour(juce::Colours::white.withAlpha(0.85f)); g.drawLine(x0, y0, x1, y1, 1.6f); };
        auto dot = [&](float x, float y, bool filled = true) { g.setColour(juce::Colours::white.withAlpha(0.9f)); if (filled) g.fillEllipse(x - 5, y - 5, 10, 10); else g.drawEllipse(x - 5, y - 5, 10, 10, 1.6f); };
        auto arrow = [&](float x, float y) { juce::Path p; p.addTriangle(x, y, x - 9, y - 5, x - 9, y + 5); g.setColour(juce::Colours::white.withAlpha(0.9f)); g.fillPath(p); };
        auto box = [&](R r, const juce::String& t, juce::Colour c, bool on, float sz) { g.setColour(juce::Colour(0xff0d0e10)); g.fillRoundedRectangle(r, 8.f); g.setColour(on ? c : c.withAlpha(0.3f)); g.drawRoundedRectangle(r.reduced(1), 8.f, on ? 2.4f : 1.4f); g.setFont(juce::FontOptions(sz)); g.setColour(on ? c.brighter(0.2f) : col::dim); g.drawText(t, r, juce::Justification::centred); };
        const float cy = 81.f; const R IN(20, cy - 15, 76, 30), OUT(390, cy - 15, 70, 30);
        box(IN, "IN", juce::Colours::white.withAlpha(0.85f), true, 20.f); box(OUT, "OUT", juce::Colours::white.withAlpha(0.85f), true, 20.f);
        if (rt == 0 || rt == 2) {   // paralelo (e cross: paralelo + realimentacao cruzada)
            const R A(187, 25, 105, 40), B(187, 100, 105, 40); line(96, cy, 110, cy); dot(110, cy); line(110, cy, 110, 45); line(110, 45, 187, 45); line(110, cy, 110, 120); line(110, 120, 187, 120); line(292, 45, 345, 45); line(345, 45, 345, cy); line(292, 120, 345, 120); line(345, 120, 345, cy); dot(345, cy, false); line(345, cy, 390, cy); arrow(390, cy);
            box(A, "A", col::orange, oa, 30.f); box(B, "B", col::cyan, ob, 30.f);
            if (rt == 2) { g.setColour(col::violet); juce::Path p; p.startNewSubPath(240, 66); p.cubicTo(262, 76, 262, 92, 240, 100); g.strokePath(p, juce::PathStrokeType(1.8f)); juce::Path q; q.startNewSubPath(220, 100); q.cubicTo(198, 92, 198, 76, 220, 66); g.strokePath(q, juce::PathStrokeType(1.8f)); g.setFont(juce::FontOptions(12.f)); g.drawText("cross feedback", 255, 74, 90, 18, juce::Justification::centredLeft); }
        } else if (rt == 1) {   // serie
            const R A(130, cy - 20, 105, 40), B(262, cy - 20, 105, 40); line(96, cy, 130, cy); arrow(130, cy); box(A, "A", col::orange, oa, 30.f); line(235, cy, 262, cy); arrow(262, cy); box(B, "B", col::cyan, ob, 30.f); line(367, cy, 390, cy); arrow(390, cy);
        } else {   // split: cruzamento de frequencia
            const R X(110, cy - 16, 56, 32), A(212, 25, 105, 40), B(212, 100, 105, 40); line(96, cy, 110, cy); box(X, "X-OVER", col::violet, true, 11.f); line(166, cy, 180, cy); dot(180, cy); line(180, cy, 180, 45); line(180, 45, 212, 45); line(180, cy, 180, 120); line(180, 120, 212, 120);
            g.setColour(col::dim); g.setFont(juce::FontOptions(12.f)); g.drawText("LOW/MID", 120, 30, 70, 14, juce::Justification::centredLeft); g.drawText("HIGH", 140, 102, 40, 14, juce::Justification::centredLeft);
            box(A, "A", col::orange, oa, 30.f); box(B, "B", col::cyan, ob, 30.f); line(317, 45, 358, 45); line(358, 45, 358, cy); line(317, 120, 358, 120); line(358, 120, 358, cy); dot(358, cy, false); line(358, cy, 390, cy); arrow(390, cy); }
    }
private: Ctx ctx; int last = -1;
};
// realce do roteamento ativo sobre os 4 mini-diagramas da arte
class RouteHint : public juce::Component, public Refreshable { public: explicit RouteHint(Ctx c) : ctx(c) { setInterceptsMouseClicks(false, false); }
    void refresh() override { const int r = (int) std::lround(ctx.get(gRouting)); if (r != last) { last = r; repaint(); } }
    void paint(juce::Graphics& g) override { static const float x[4] = { 8, 120, 240, 350 }, w[4] = { 97, 100, 100, 112 }; const float s = (float) getWidth() / 470.f; g.addTransform(juce::AffineTransform::scale(s)); for (int i = 0; i < 4; ++i) { g.setColour(i == last ? col::orangeHi.withAlpha(0.14f) : juce::Colours::black.withAlpha(0.35f)); g.fillRoundedRectangle(x[i], 2, w[i], 62, 6.f); if (i == last) { g.setColour(col::orangeHi); g.drawRoundedRectangle(x[i], 2, w[i], 62, 6.f, 1.8f); } } }
private: Ctx ctx; int last = -1; };

// ---- ENGINES (arte: mockup 125) ----
class EnginesScreen : public ScreenBase {
public:
    explicit EnginesScreen(Host& h) : ScreenBase(h, 1) {
        sideTube(48, 124, 126, 250);
        static const float cxA[4] = { 275, 383, 490, 595 }, cxB[4] = { 1241, 1358, 1472, 1586 }; static const float cyR[3] = { 382, 527, 673 }, vyR[3] = { 430, 573, 721 };
        static const int pid[3][4] = { { eTime, eFb, eLevel, eDrive }, { eLow, eHigh, eRes, eTone }, { eModRate, eModDepth, ePan, eWidth } };
        static const char* nm[3][4] = { { "TIME", "FEEDBACK", "MIX", "DRIVE" }, { "LOW CUT", "HIGH CUT", "RESONANCE", "TONE" }, { "MOD RATE", "MOD DEPTH", "PAN", "WIDTH" } };
        static const char* tp[3][4] = { { "Delay time (1 ms to 10 s). With SYNC on it follows the tempo", "Feedback: how much of the echo returns to the input (negative = inverted)", "Engine level in the A/B blend", "Engine drive (saturation of the repeats)" }, { "Low cut (high-pass) in the feedback path", "High cut (low-pass) in the feedback path", "Filter resonance (Q) - the effect depends on the mode", "Tone tilt of the repeats (negative = darker, positive = brighter)" }, { "Modulation speed", "Modulation depth", "Engine pan", "Stereo width of the engine" } };
        for (int e = 0; e < 2; ++e) { const float* cx = e == 0 ? cxA : cxB; const juce::String N = e == 0 ? "A" : "B"; const float px = e == 0 ? 234.f : 1192.f;
            cover(px, 164, 38, 38); skinOnly.push_back(put<PowerButton>(px, 164, 38, 38, ctx, engId(e, eOn), e == 0 ? col::orange : col::cyan, "Engine " + N + " on/off (spillover keeps the tail when switched off)"));
            coverFlat(e == 0 ? 525.f : 1518.f, 164, 112.f, 38, e == 0 ? 470.f : 1450.f, 183);
            cover(e == 0 ? 238.f : 1198.f, 247, e == 0 ? 396.f : 432.f, 43); put<Choice>(e == 0 ? 242.f : 1202.f, 251, e == 0 ? 388.f : 424.f, 35, ctx, engId(e, eMode), std::vector<int>{ engId(e, eMode) }, modeNames(), 1, "Delay mode of engine " + N + " (30 modes)");
            for (int r = 0; r < 3; ++r) for (int i = 0; i < 4; ++i) { auto* kn = knobC(cx[i], cyR[r], vyR[r], engId(e, pid[r][i]), { engId(e, pid[r][i]) }, nm[r][i], tp[r][i], 100.f); if (r == 0 && i == 0) kn->fmt = [this, e](float v) { const auto& s = ctx.s().cur(); if (s.p.get(engId(e, eSync)) > 0.5f) { const auto m = subdivisionMs(s.p.get(gBpm), (int) std::lround(s.p.get(engId(e, eSub))), kMaxDelayMs); return fmtValue(engId(e, eTime), (float) m.ms) + " ~"; } return fmtValue(engId(e, eTime), v); }; }
            const float sx = e == 0 ? 309.f : 1280.f; hit(sx - 26, 786, 52, 38, "Lock the time to the tempo (note value at the right)", [this, e] { ctx.put(engId(e, eSync), ctx.get(engId(e, eSync)) > 0.5f ? 0.f : 1.f); }, HitButton::DimOff, [this, e] { return ctx.get(engId(e, eSync)) > 0.5f; }, e == 0 ? col::orange : col::cyan, "SYNC");
            cover(e == 0 ? 410.f : 1388.f, 782, 186, 42); put<Choice>(e == 0 ? 413.f : 1391.f, 785, 176, 36, ctx, engId(e, eSub), std::vector<int>{ engId(e, eSub) }, subNames(), 0, "Note value when SYNC is on");
            auto* ex = hit(e == 0 ? 600.f : 1594.f, 786, 34, 34, "More controls of engine " + N + ": cross feedback source, ratio, diffusion, bit depth, sample-rate divider, noise", [this, e] { extras(e); }, HitButton::Plain, {}, col::orangeHi, "+"); ex->vecText = "+"; ex->drawBox = true; }
        // roteamento e fluxo
        cover(674, 192, 468, 42); put<Seg>(678, 195, 462, 36, ctx, gRouting, std::vector<int>{ gRouting }, juce::StringArray{ "PARALLEL", "SERIES", "CROSS", "SPLIT" }, 0, "How the engines connect");
        put<RouteHint>(683, 237, 470, 66, ctx); skinOnly.push_back(items.back().c);
        cover(676, 321, 474, 164); put<FlowView>(676, 322, 474, 162, ctx);
        knobC(740, 583, 627, engId(0, eXFb), { engId(0, eXFb) }, "A>B", "Cross feedback A to B: feedback of engine A sent into engine B (used by CROSS routing)", 100.f); knobC(845, 583, 627, engId(1, eXFb), { engId(1, eXFb) }, "B>A", "Cross feedback B to A: feedback of engine B sent into engine A (used by CROSS routing)", 100.f);
        knobC(1047, 578, 627, gCrossover, { gCrossover }, "CROSSOVER", "Crossover frequency used by SPLIT routing", 110.f);
        cover(836, 672, 240, 38); put<HSlider>(840, 676, 232, 30, ctx, gBlend, "Blend between engine A (left) and engine B (right)"); cover(1080, 672, 66, 36); put<Readout>(1084, 674, 58, 32, ctx, gBlend);
        cover(836, 726, 240, 38); put<HSlider>(840, 730, 232, 30, ctx, gMix, "Dry/wet mix of the whole delay"); cover(1080, 726, 66, 36); put<Readout>(1084, 728, 58, 32, ctx, gMix);
        cover(838, 788, 62, 38); put<Pill>(842, 792, 50, 30, [this] { return ctx.get(gSpill) > 0.5f; }, [this](bool v) { ctx.put(gSpill, v ? 1.f : 0.f); }, "Spillover: echo tails keep ringing when a time or mode change happens");
        { auto* pn = hit(932, 782, 213, 46, "Panic: fades the output out in 50 ms and clears every buffer. Click again to resume", [this] { if (host.proc().panicked.load()) host.proc().panicRelease(); else host.proc().panic(); }, HitButton::Plain, [this] { return host.proc().panicked.load(); }, col::red, "PANIC"); pn->overText = "RESUME"; pn->overFill = juce::Colour(0xff5a1810); }
        footerIO(167, 885, 212, 873, 302, 876, 236, 1288, 885, 1332, 873, 1417, 876, 210);
        resized();
    }
private:
    void extras(int e) {
        auto p = std::make_unique<ExtrasPanel>(host, juce::String("ENGINE ") + (e ? "B" : "A") + " - MORE", 3, 2);
        p->knob(0, 0, engId(e, eRatio), { engId(e, eRatio) }, "RATIO", "Time ratio - used by Ratio Delay and similar modes"); p->knob(1, 0, engId(e, eDiffusion), { engId(e, eDiffusion) }, "DIFFUSION", "Diffusion amount - used by the diffused modes"); p->knob(2, 0, engId(e, eNoise), { engId(e, eNoise) }, "NOISE", "Tape/analog noise floor");
        p->knob(0, 1, engId(e, eBits), { engId(e, eBits) }, "BITS", "Bit depth - used by the lo-fi digital modes"); p->knob(1, 1, engId(e, eSrDiv), { engId(e, eSrDiv) }, "SR DIV", "Sample-rate divider - used by the lo-fi digital modes");
        showExtras(*this, std::move(p)); }
};

// ---- TEMPORAL (arte: mockup 130): designer de taps + gerador + curvas de evolucao ----
class TemporalScreen : public ScreenBase {
public:
    explicit TemporalScreen(Host& h) : ScreenBase(h, 2) {
        // barra lateral: valvula + drive/warmth
        sideTube(44, 122, 130, 250); knobC(108, 480, 528, gDrive, { gDrive }, "DRIVE", "Tube drive (0% = valve stage off)", 100.f); knobC(108, 610, 657, gWarmth, { gWarmth }, "WARMTH", "Valve warmth (high-end roll-off)", 100.f);
        // designer
        cover(224, 163, 44, 40); skinOnly.push_back(put<PowerButton>(226, 161, 44, 44, ctx, gTapsOn, col::orange, "Enable the programmed taps (32-tap designer)"));
        { auto* tg = put<TapGraph>(308, 212, 955, 310, ctx, sel); tg->art = true; tg->plotA = { 23.f, 31.f, 914.f, 203.f }; tgraph = tg; cover(308, 212, 955, 310); }
        // tap selecionado
        cover(1296, 204, 346, 34); coverFlat(1296, 204, 346, 34, 1296, 200);
        hit(1356, 207, 44, 30, "Previous tap", [this] { moveSel(-1); }, HitButton::Plain, {}, col::orangeHi, "<"); hit(1545, 207, 44, 30, "Next tap", [this] { moveSel(1); }, HitButton::Plain, {}, col::orangeHi, ">");
        { auto* d = dyn(1405, 207, 136, 30, [this] { return "Tap " + juce::String(sel.i + 1) + " / " + juce::String(genCount()); }, 20.f, col::text, juce::Justification::centred); (void) d; }
        const float rx = 1513.f, rw = 124.f;
        auto T = [this](std::function<float(const Tap&)> g) { return [this, g] { return g(ctx.s().cur().ex.designer.t[(size_t) sel.i]); }; };
        auto S = [this](std::function<void(Tap&, float)> f) { return [this, f](float v) { editTap([&](Tap& t) { f(t, v); }); }; };
        auto ms = [](float v) { return v >= 1000.f ? juce::String(v / 1000.f, 2) + " s" : juce::String((int) std::lround(v)) + " ms"; };
        // linha TIME (sem botao) + SYNC (acerta o tempo do tap na grade)
        cover(1405, 249, 143, 40); put<SpinBox>(1409, 253, 136, 31, T([](const Tap& t) { return t.offsetMs; }), S([](Tap& t, float v) { t.offsetMs = v; }), 0.f, (float) kMaxDelayMs, 5.f, ms, "Tap time (ms after the input)");
        hit(1568, 253, 71, 32, "Snap this tap's time to the grid (grid step from GRID SNAP; if SNAP is off, from the current BPM at 1/16)", [this] { editTap([&](Tap& t) { const float g = gridMs() > 1.f ? gridMs() : (float) (60000.0 / std::max(30.0, (double) ctx.get(gBpm)) / 4.0); t.offsetMs = std::round(t.offsetMs / g) * g; }); }, HitButton::Plain, {}, col::orangeHi, "SYNC");
        struct Row { float y; const char* tip; float lo, hi, df, step; std::function<float(const Tap&)> g; std::function<void(Tap&, float)> s; std::function<juce::String(float)> f; const char* label; };
        std::vector<Row> rows = {
            { 320, "Tap level (dB)", -60.f, 6.f, 0.f, 0.5f, [](const Tap& t) { return t.gainDb; }, [](Tap& t, float v) { t.gainDb = v; }, [](float v) { return juce::String(std::fabs(v) < 0.05f ? 0.f : v, 1) + " dB"; }, nullptr },
            { 365, "Tap pan (-100 left to +100 right)", -100.f, 100.f, 0.f, 1.f, [](const Tap& t) { return t.pan; }, [](Tap& t, float v) { t.pan = v; }, [](float v) { return juce::String((int) std::lround(v)) + " %"; }, nullptr },
            { 411, "Tap pitch (semitones)", -24.f, 24.f, 0.f, 1.f, [](const Tap& t) { return t.pitch; }, [](Tap& t, float v) { t.pitch = std::round(v); }, [](float v) { return (v >= 0 ? "+" : "") + juce::String(v, 1) + " ct"; }, nullptr },
            { 457, "Tap low cut (Hz)", 20.f, 2000.f, 20.f, 10.f, [](const Tap& t) { return t.low; }, [](Tap& t, float v) { t.low = v; }, [](float v) { return juce::String((int) v) + " Hz"; }, nullptr },
            { 503, "Tap high cut (Hz)", 1000.f, 20000.f, 20000.f, 250.f, [](const Tap& t) { return t.high; }, [](Tap& t, float v) { t.high = v; }, [](float v) { return v >= 1000.f ? juce::String(v / 1000.f, 0) + " kHz" : juce::String((int) v) + " Hz"; }, nullptr },
            { 550, "Tap saturation (0-100 %)", 0.f, 100.f, 0.f, 1.f, [](const Tap& t) { return t.saturation; }, [](Tap& t, float v) { t.saturation = v; }, [](float v) { return juce::String((int) std::lround(v)) + " %"; }, "SATURATION" },
            { 597, "Chance that this tap sounds on each pass (0-100 %)", 0.f, 100.f, 100.f, 1.f, [](const Tap& t) { return t.prob; }, [](Tap& t, float v) { t.prob = v; }, [](float v) { return juce::String((int) std::lround(v)) + " %"; }, "PROBABILITY" } };
        for (auto& r : rows) {
            if (r.label) { cover(1298, r.y - 17, 150, 34); put<Label>(1305, r.y - 14, 150, 28, juce::String(r.label), 13.f, col::text, juce::Justification::centredLeft); items.back().c->setInterceptsMouseClicks(false, false); skinOnly.push_back(items.back().c); }
            auto* fk = put<FnKnob>(rx - 70.f, r.y - 28, 54, 56, "", r.tip, r.lo, r.hi, r.df, T(r.g), S(r.s), r.f); fk->showName = false; fk->showValue = false; cover(rx - 74.f, r.y - 28, 62, 56, true); skinFk.push_back(fk);
            cover(rx - 2, r.y - 19, rw + 6, 38); put<SpinBox>(rx, r.y - 16, rw, 32, T(r.g), S(r.s), r.lo, r.hi, r.step, r.f, r.tip); }
        // origem do tap: A / B (o terceiro botao da arte, A+B, nao existe no DSP de taps: coberto)
        cover(1318, 662, 310, 44); put<FnSeg>(1324, 667, 190, 34, juce::StringArray{ "A", "B" }, [this] { return ctx.s().cur().ex.designer.t[(size_t) sel.i].engine ? 1 : 0; }, [this](int i) { editTap([&](Tap& t) { t.engine = i; }); }, "Engine that plays this tap");
        // ligado / mudo / solo / detune do tap (areas livres no painel)
        auto tb = [this](float x, const char* t, const char* tip, std::function<bool(const Tap&)> g, std::function<void(Tap&)> f) { auto* b = hit(x, 714, 98, 30, tip, [this, f] { editTap(f); }, HitButton::Glow, [this, g] { return g(ctx.s().cur().ex.designer.t[(size_t) sel.i]); }, col::orangeHi, t); b->drawBox = true; };
        tb(1300, "ON", "This tap sounds (off = removed from the pattern)", [](const Tap& t) { return t.on; }, [](Tap& t) { t.on = !t.on; }); tb(1405, "MUTE", "Mute this tap", [](const Tap& t) { return t.mute; }, [](Tap& t) { t.mute = !t.mute; }); tb(1510, "SOLO", "Solo this tap (the others are silenced)", [](const Tap& t) { return t.solo; }, [](Tap& t) { t.solo = !t.solo; });
        put<Label>(1305, 752, 100, 28, "DETUNE", 13.f, col::text, juce::Justification::centredLeft); items.back().c->setInterceptsMouseClicks(false, false); skinOnly.push_back(items.back().c);
        { auto* fk = put<FnKnob>(rx - 70.f, 744, 50, 46, "", "Tap fine pitch (cents)", -50.f, 50.f, 0.f, T([](const Tap& t) { return t.detune; }), S([](Tap& t, float v) { t.detune = v; }), [](float v) { return juce::String((int) std::lround(v)) + " ct"; }); fk->showName = false; fk->showValue = false; skinFk.push_back(fk); put<SpinBox>(rx, 750, rw, 32, T([](const Tap& t) { return t.detune; }), S([](Tap& t, float v) { t.detune = v; }), -50.f, 50.f, 1.f, [](float v) { return (v >= 0 ? "+" : "") + juce::String((int) std::lround(v)) + " ct"; }, "Tap fine pitch (cents)"); }
        // controles temporais (gerador)
        cover(236, 634, 100, 38, true); put<SpinBox>(240, 636, 90, 32, [this] { return (float) genCount(); }, [this](float v) { gen.count = (int) v; regen(); }, 1.f, 32.f, 1.f, [](float v) { return juce::String((int) std::lround(v)); }, "Number of taps the generator creates (changing it regenerates the pattern; UNDO restores it)");
        struct G { float cx; const char* nm; float* f; float lo, hi, df; const char* tip; }; const G gs[5] = { { 391, "SPREAD", &gen.spread, 10, 300, 100, "Spread: distance between taps as a percentage of the base step (changing it regenerates the pattern; UNDO restores it)" }, { 500, "DECAY", &gen.decay, 0, 100, 62, "Decay: level kept from one tap to the next (100% = all equal). Regenerates the pattern" }, { 607, "PAN SPREAD", &gen.panSpread, 0, 100, 0, "Pan spread: alternates taps left/right. Regenerates the pattern" }, { 714, "SWING", &gen.swing, 0, 100, 0, "Swing: delays every second tap. Regenerates the pattern" }, { 824, "HUMANIZE", &gen.human, 0, 100, 0, "Humanize: random time offset of each tap (fixed pattern, repeatable). Regenerates the pattern" } };
        for (auto& g : gs) { float* f = g.f; auto* fk = put<FnKnob>(g.cx - 46, 615, 92, 94, g.nm, g.tip, g.lo, g.hi, g.df, [f] { return *f; }, [this, f](float v) { *f = v; regen(); }, [](float v) { return juce::String((int) std::lround(v)) + " %"; }); fk->showName = false; fk->valFrac = 0.27f; skinFk.push_back(fk); cover(g.cx - 52, 622, 104, 86); }
        hit(244, 745, 46, 32, "SYNC: the generator and the grid follow the tempo (BPM and SUBDIVISION) instead of engine A's time", [this] { gen.sync = !gen.sync; regen(); }, HitButton::DimOff, [this] { return gen.sync; }, col::orangeHi, "SYNC");
        cover(312, 740, 104, 40); put<SpinBox>(316, 743, 96, 33, [this] { return ctx.get(gBpm); }, [this](float v) { ctx.put(gBpm, v); ctx.put(gTempoSrc, 1); if (gen.sync) regen(); }, 30.f, 300.f, 0.5f, [](float v) { return juce::String(v, 1); }, "Tempo (BPM). Sets the manual tempo");
        cover(434, 740, 176, 40); put<FnChoice>(437, 743, 170, 34, subNames(), [this] { return gen.sub; }, [this](int i) { gen.sub = i; if (gen.sync) regen(); }, "Base note value of the generator when SYNC is on");
        cover(644, 740, 104, 40); put<FnChoice>(647, 743, 98, 34, juce::StringArray{ "25 %", "50 %", "100 %", "200 %", "400 %" }, [this] { return zoomIdx; }, [this](int i) { zoomIdx = i; static const float rg[5] = { 10000.f, 8000.f, 4000.f, 2000.f, 1000.f }; sel.rangeMs = rg[i]; }, "Time zoom of the tap graph (100% = 4 s)");
        cover(766, 740, 108, 40); put<FnChoice>(770, 743, 100, 34, juce::StringArray{ "Off", "1/4", "1/8", "1/16", "1/32" }, [this] { return snapIdx; }, [this](int i) { snapIdx = i; sel.snapMs = gridMs(); }, "Grid snap: dragging a tap in the graph snaps its time to this note value (at the current BPM)");
        // evolucao
        cover(922, 594, 340, 190); static const char* en[5] = { "VOL", "TONE", "SAT", "PITCH", "STEREO" }; static const int ec[5] = { 0, 1, 2, 4, 5 }; static const char* etip[5] = { "volume", "brightness", "saturation", "pitch", "stereo aperture" };
        for (int i = 0; i < 5; ++i) { const float y = 600.f + (float) i * 36.f; evoSel[i].curve = ec[i]; put<Label>(926, y, 76, 32, en[i], 12.f, col::text, juce::Justification::centredLeft); items.back().c->setInterceptsMouseClicks(false, false); skinOnly.push_back(items.back().c); auto* ee = put<EvoEditor>(1004, y, 244, 34, ctx, evoSel[i]); ee->mini = true; ee->setTooltip(juce::String("Echo evolution: ") + etip[i] + " from the first to the last echo. Click to add a point, drag to move, double-click a point to remove it"); }
        toggleEvo = hit(1150, 556, 98, 28, "Apply the evolution curves to the taps", [this] { ctx.put(gEvoOn, ctx.get(gEvoOn) > 0.5f ? 0.f : 1.f); }, HitButton::Glow, [this] { return ctx.get(gEvoOn) > 0.5f; }, col::orangeHi, "ON"); toggleEvo->drawBox = true;
        // rodape: entrada, dry/wet, blend, saida
        footerIO(145, 883, 178, 871, 266, 874, 174, 1372, 886, 1420, 871, 1495, 874, 140);
        cover(626, 868, 168, 34); put<HSlider>(630, 872, 160, 26, ctx, gMix, "Dry/wet mix of the whole delay"); cover(793, 866, 70, 34); put<Readout>(797, 869, 62, 29, ctx, gMix);
        cover(1000, 868, 164, 34); put<HSlider>(1004, 872, 156, 26, ctx, gBlend, "Blend between engine A (left) and engine B (right)"); cover(1164, 866, 70, 34); put<Readout>(1168, 869, 62, 29, ctx, gBlend);
        extra.push_back([this] { for (auto* f : skinFk) f->setVisible(!skinned() ? true : true); });
        resized();
    }
private:
    int genCount() { int n = 0; for (auto& t : ctx.s().cur().ex.designer.t) n += t.on; return std::max(1, n); }
    float gridMs() const { static const float f[5] = { 0.f, 1.f, 0.5f, 0.25f, 0.125f }; return snapIdx == 0 ? 0.f : (float) (60000.0 / std::max(30.0, (double) ctx.s().cur().p.get(gBpm)) * f[snapIdx]); }
    void editTap(const std::function<void(Tap&)>& f) { editEx(ctx, [&](Extras& x) { f(x.designer.t[(size_t) sel.i]); }); }
    void moveSel(int d) { int n = 0; for (int k = 1; k <= kMaxTaps; ++k) { const int i = ((sel.i + d * k) % kMaxTaps + kMaxTaps) % kMaxTaps; if (ctx.s().cur().ex.designer.t[(size_t) i].on) { sel.i = i; break; } ++n; } (void) n; }
    void regen() {
        const auto& p = ctx.s().cur().p; double base = p.get(engId(0, eTime)); if (gen.sync) base = subdivisionMs(p.get(gBpm), gen.sub, 1e9).ms; else if (p.get(engId(0, eSync)) > 0.5f) base = subdivisionMs(p.get(gBpm), (int) std::lround(p.get(engId(0, eSub))), 1e9).ms;
        const double sp = std::max(5.0, base * (double) gen.spread * 0.01); const bool both = p.get(engId(1, eOn)) > 0.5f; const double dbStep = gen.decay >= 99.5f ? 0.0 : 20.0 * std::log10(std::max(0.01, (double) gen.decay * 0.01));
        editEx(ctx, [&](Extras& x) { const int keep = sel.i; for (auto& t : x.designer.t) t = Tap(); const int n = std::max(1, std::min(kMaxTaps, gen.count)); for (int i = 0; i < n; ++i) { Tap t; t.on = true; double at = sp * (double) (i + 1); if (i % 2 == 1) at += sp * 0.5 * (double) gen.swing * 0.01; const uint32_t hsh = (uint32_t) (i + 1) * 2654435761u; at += ((double) (hsh >> 8) / 16777216.0 * 2.0 - 1.0) * sp * 0.25 * (double) gen.human * 0.01; t.offsetMs = (float) std::max(0.0, std::min((double) kMaxDelayMs, at)); t.gainDb = (float) (dbStep * (double) i); t.pan = (i % 2 ? 1.f : -1.f) * gen.panSpread; t.engine = both && (i % 2) ? 1 : 0; x.designer.t[(size_t) i] = t; } (void) keep; });
        if (sel.i >= std::min(kMaxTaps, gen.count)) sel.i = 0; }
    struct Gen { int count = 8; float spread = 100.f, decay = 62.f, panSpread = 0.f, swing = 0.f, human = 0.f; bool sync = false; int sub = 10; } gen;
    Sel sel, evoSel[5]; int zoomIdx = 2, snapIdx = 3; TapGraph* tgraph = nullptr; HitButton* toggleEvo = nullptr; std::vector<FnKnob*> skinFk;
};

// ---- SEQUENCER ----
// grafico de barras do padrao (calculado dos passos reais): altura = nivel do passo, apagado quando o passo esta desligado
class PatternView : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit PatternView(Ctx c) : ctx(c) { setInterceptsMouseClicks(false, true); setTooltip("Pattern view: level of each of the first LENGTH steps (dim = step off). Computed from the step lanes"); }
    void refresh() override { uint64_t h = (uint64_t) std::lround(ctx.get(gSeqLen)); for (auto& s : ctx.s().cur().ex.seq.s) { uint32_t u; std::memcpy(&u, &s.gainDb, 4); h = h * 1099511628211ull ^ (u + (uint32_t) s.on); } if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat(); const int len = std::max(1, std::min(64, (int) std::lround(ctx.get(gSeqLen)))); const auto& d = ctx.s().cur().ex.seq; const float cw = r.getWidth() / (float) len;
        for (int i = 0; i < len; ++i) { const auto& s = d.s[(size_t) i]; const float v = s.on ? std::max(0.12f, std::min(1.f, (s.gainDb + 60.f) / 66.f)) : 0.06f; const float h = r.getHeight() * v; juce::ColourGradient gr(col::orangeHi.withAlpha(s.on ? 1.f : 0.35f), 0, r.getBottom() - h, col::orange.darker(0.5f).withAlpha(s.on ? 1.f : 0.35f), 0, r.getBottom(), false); g.setGradientFill(gr); g.fillRect(r.getX() + (float) i * cw + cw * 0.15f, r.getBottom() - h, cw * 0.7f, h); } }
private: Ctx ctx; uint64_t last = 0;
};
// ---- SEQUENCER (arte: mockup 123) ----
class SequencerScreen : public ScreenBase {
public:
    explicit SequencerScreen(Host& h) : ScreenBase(h, 3) {
        sideTube(48, 124, 126, 250);
        cover(560, 166, 120, 36); dyn(572, 166, 112, 36, [this] { return juce::String((int) std::lround(ctx.get(gSeqLen))) + " STEPS"; }, 13.f, col::text, juce::Justification::centredLeft);
        cover(672, 166, 34, 36); skinOnly.push_back(put<PowerButton>(672, 168, 32, 32, ctx, gSeqOn, col::orange, "Enable the step sequencer (steps become taps)"));
        cover(722, 198, 218, 44); put<Seg>(727, 203, 207, 34, ctx, gSeqDest, std::vector<int>{ gSeqDest }, juce::StringArray{ "A", "B", "A+B" }, 0, "Which engine plays the steps");
        cover(984, 196, 190, 46); put<FnChoice>(988, 200, 182, 38, juce::StringArray{ "Off", "Euclidean" }, [this] { return ctx.get(gEucOn) > 0.5f ? 1 : 0; }, [this](int i) { ctx.put(gEucOn, i ? 1.f : 0.f); }, "Pattern generator: adds a euclidean pattern as taps (GENERATE writes it into the TRIG lane)");
        auto sp = [this](float x, int id, float lo, float hi, const char* tip) { cover(x - 4, 201, 92, 40); put<SpinBox>(x, 205, 84, 32, [this, id] { return ctx.get(id); }, [this, id](float v) { ctx.put(id, v); }, lo, hi, 1.f, [](float v) { return juce::String((int) std::lround(v)); }, tip); };
        sp(1196, gEucSteps, 1, 64, "Euclidean steps"); sp(1297, gEucHits, 0, 64, "Euclidean hits"); sp(1397, gEucRot, 0, 63, "Euclidean rotation");
        hit(1492, 185, 135, 47, "GENERATE: write the euclidean pattern (STEPS, HITS, ROTATE) into the TRIG lane and set LENGTH to STEPS", [this] { fromEuc(); }, HitButton::Plain, {}, col::orangeHi, "GENERATE");
        { auto* sg = put<SeqGrid>(326, 309, 1300, 245, ctx); sg->art = true; cover(326, 309, 1300, 245); }
        cover(234, 504, 88, 52); { auto* l = put<Label>(238, 510, 80, 40, "PROB", 12.f, col::text); l->box = true; l->setTooltip("Lane: probability that the step sounds (0-100 %)"); l->setInterceptsMouseClicks(false, true); skinOnly.push_back(l); }
        cover(245, 608, 128, 46); put<Choice>(247, 612, 124, 38, ctx, gSeqStep, std::vector<int>{ gSeqStep }, subNames(), 0, "Step value (note length of one step)");
        { auto* k1 = knobS(414, 604, 52, 52, 0.f, gSeqSwing, { gSeqSwing }, "SWING", "Swing: delays odd steps", 2.f); k1->noValue = true; cover(476, 612, 66, 36); put<Readout>(478, 614, 60, 32, ctx, gSeqSwing);
          auto* k2 = knobS(557, 604, 52, 52, 0.f, gSeqHuman, { gSeqHuman }, "HUMANIZE", "Humanize: random timing variation", 2.f); k2->noValue = true; cover(618, 612, 66, 36); put<Readout>(620, 614, 60, 32, ctx, gSeqHuman); }
        cover(736, 608, 110, 46); put<SpinBox>(738, 612, 104, 38, [this] { return ctx.get(gSeqLen); }, [this](float v) { ctx.put(gSeqLen, v); }, 1.f, 64.f, 1.f, [](float v) { return juce::String((int) std::lround(v)); }, "Number of steps (1-64)");
        cover(878, 608, 166, 46); put<Choice>(881, 612, 160, 38, ctx, gSeqMode, std::vector<int>{ gSeqMode }, juce::StringArray{ "Forward", "Reverse", "Ping-Pong", "Random" }, 0, "Play order of the steps");
        coverFlat(1060, 580, 600, 90, 1090, 572);   // SYNC, HOLD, PATTERN: sem DSP por tras -> ferramentas reais no lugar
        { auto* b1 = hit(1070, 607, 140, 42, "Randomize the first LENGTH steps (on/off, level, pan, pitch)", [this] { rnd(); }, HitButton::Plain, {}, col::orangeHi, "RANDOMIZE"); b1->drawBox = true; auto* b2 = hit(1222, 607, 90, 42, "Switch all steps off and reset their values", [this] { editEx(ctx, [](Extras& x) { for (auto& s : x.seq.s) s = SeqStep(); }); }, HitButton::Plain, {}, col::orangeHi, "CLEAR"); b2->drawBox = true;
          auto* l = put<Label>(1332, 616, 70, 26, "SEED", 14.f, col::text, juce::Justification::centredRight); l->setInterceptsMouseClicks(false, false); skinOnly.push_back(l); put<SpinBox>(1412, 612, 140, 38, [this] { return ctx.get(gSeqSeed); }, [this](float v) { ctx.put(gSeqSeed, v); }, 0.f, 9999.f, 1.f, [](float v) { return juce::String((int) std::lround(v)); }, "Random seed (humanize and probability): same seed = same pattern"); }
        cover(232, 722, 950, 112); put<PatternView>(240, 726, 934, 104, ctx);
        cover(1240, 690, 220, 26); dyn(1243, 692, 220, 24, [this] { return "EUCLIDEAN PREVIEW (" + juce::String((int) std::lround(ctx.get(gEucSteps))) + ")"; }, 15.f, col::text);
        { auto* er = put<EuclidRing>(1273, 722, 130, 122, ctx); er->art = true; cover(1268, 720, 140, 124); }
        cover(1462, 716, 164, 112); dyn(1480, 722, 142, 26, [this] { return "STEPS:    " + juce::String((int) std::lround(ctx.get(gEucSteps))); }, 14.f, col::text); dyn(1480, 749, 142, 26, [this] { return "HITS:     " + juce::String((int) std::lround(ctx.get(gEucHits))); }, 14.f, col::text);
        dyn(1480, 776, 142, 26, [this] { return "DENSITY:  " + juce::String((int) std::lround(100.0 * ctx.get(gEucHits) / std::max(1.f, ctx.get(gEucSteps)))) + " %"; }, 14.f, col::text); dyn(1480, 802, 142, 26, [this] { return "ROTATE:   " + juce::String((int) std::lround(ctx.get(gEucRot))); }, 14.f, col::text);
        footerIO(167, 886, 210, 873, 308, 877, 226, 1287, 886, 1332, 873, 1427, 877, 200);
        resized();
    }
private:
    void rnd() { juce::Random r((int) ctx.get(gSeqSeed) + 1); const int len = (int) std::lround(ctx.get(gSeqLen)); editEx(ctx, [&](Extras& x) { for (int i = 0; i < len; ++i) { auto& s = x.seq.s[(size_t) i]; s.on = r.nextFloat() < 0.5f; s.gainDb = -r.nextFloat() * 12.f; s.pan = std::round((r.nextFloat() * 2 - 1) * 60.f); s.pitch = 0; s.prob = 100; } }); }
    void fromEuc() { const int st = (int) std::lround(ctx.get(gEucSteps)); bool on[64] = {}; bjorklund(st, (int) std::lround(ctx.get(gEucHits)), (int) std::lround(ctx.get(gEucRot)), on); editEx(ctx, [&](Extras& x) { for (int i = 0; i < 64; ++i) x.seq.s[(size_t) i].on = i < st && on[i]; }); ctx.put(gSeqLen, (float) st); }
};

// ---- MAGNETIC (arte: mockup 127): o ENGINE TARGET escolhe qual engine os controles mostram e editam (A+B edita os dois) ----
class MagneticScreen : public ScreenBase {
public:
    explicit MagneticScreen(Host& h) : ScreenBase(h, 4) {
        sideTube(48, 124, 126, 250);
        cover(412, 162, 255, 46); put<FnSeg>(418, 167, 243, 36, juce::StringArray{ "A", "B", "A+B" }, [this] { return tgt; }, [this](int i) { tgt = i; }, "Which engine these controls show and edit (A+B edits both)");
        cover(926, 163, 276, 44); put<FnChoice>(930, 167, 268, 36, modeNames(), [this] { return (int) std::lround(rd(eMode)) - 1; }, [this](int i) { wr(eMode, (float) (i + 1)); }, "Delay mode of the target engine (30 modes)");
        cover(1440, 162, 200, 46); put<FnSeg>(1445, 167, 190, 36, juce::StringArray{ "1", "2", "3", "4" }, [this] { int n = 0; for (int i = 0; i < 4; ++i) n += rd(eHd1On + i) > 0.5f; return n - 1; }, [this](int i) { for (int k = 0; k < 4; ++k) wr(eHd1On + k, k <= i ? 1.f : 0.f); }, "Head configuration: number of playback heads in use (1 to 4)");
        static const float hx[4] = { 549, 681, 814, 947 };
        for (int i = 0; i < 4; ++i) hit(hx[i] - 28, 462, 56, 56, "Head " + juce::String(i + 1) + " on/off (used by Multi-Head Tape and Magnetic Drum)", [this, i] { wr(eHd1On + i, rd(eHd1On + i) > 0.5f ? 0.f : 1.f); }, HitButton::DimOff, [this, i] { return rd(eHd1On + i) > 0.5f; }, col::orangeHi);
        cover(620, 255, 276, 112); put<VuDial>(622, 257, 272, 108, [this] { return host.meterOut(); });
        // coluna da direita
        static const float ry[4] = { 265, 345, 425, 507 }; static const int rp[4] = { eSpeed, eWow, eFlutter, eAge }; static const char* rt[4] = { "Tape speed (changes the delay time and pitch like a real transport)", "Wow: slow speed wobble", "Flutter: fast speed wobble", "Tape age: dulls the highs and adds irregularity" }; static const float rs[4] = { 0.01f, 1.f, 1.f, 1.f };
        for (int i = 0; i < 4; ++i) rowCtl(1450, ry[i], 1523, 110, rp[i], rt[i], rs[i], 62.f);
        { auto* mb = hit(1545, 228, 88, 20, "More tape controls: noise, drive and the position (offset) of each head", [this] { more(); }, HitButton::Plain, {}, col::orangeHi, "MORE"); mb->drawBox = true; mb->fontScale = 0.72f; }
        // faixa inferior
        rowCtl(397, 603, 447, 75, eFb, "Feedback: how much of the echo returns to the input (negative = inverted)", 1.f, 60.f, 590, 30); rowCtl(661, 603, 711, 70, eLevel, "Engine level in the A/B blend", 1.f, 60.f, 590, 30); rowCtl(929, 603, 977, 72, eTone, "Tone tilt of the repeats (negative = darker, positive = brighter)", 1.f, 60.f, 590, 30);
        rowCtl(1200, 603, 1251, 76, eLow, "Low cut (high-pass) in the feedback path", 5.f, 60.f, 590, 30); rowCtl(1495, 603, 1546, 86, eHigh, "High cut (low-pass) in the feedback path", 100.f, 60.f, 590, 30);
        // resposta da fita (calculada)
        cover(274, 692, 654, 110); { auto* hr = put<HeadResponse>(274, 701, 654, 97, ctx, 0); hr->art = true; hr->engSel = [this] { return eng(); }; }
        // nivel e pan das cabecas
        static const float cx[4] = { 1063, 1231, 1399, 1568 };
        for (int i = 0; i < 4; ++i) { const int gi = eHd1Gain + i, pi = eHd1Pan + i;
            cover(cx[i] - 64, 706, 128, 28); put<FnSlider>(cx[i] - 60, 708, 120, 24, -60.f, 6.f, 0.f, [this, gi] { return rd(gi); }, [this, gi](float v) { wr(gi, v); }, "Head " + juce::String(i + 1) + " level (dB)");
            cover(cx[i] - 56, 731, 112, 22); dyn(cx[i] - 50, 731, 100, 22, [this, gi] { return juce::String(rd(gi), 1) + " dB"; }, 15.f, col::text, juce::Justification::centred);
            cover(cx[i] - 26, 755, 52, 50); { auto* fk = put<FnKnob>(cx[i] - 24, 757, 48, 46, "", "Head " + juce::String(i + 1) + " pan", -100.f, 100.f, 0.f, [this, pi] { return rd(pi); }, [this, pi](float v) { wr(pi, v); }, [](float v) { return juce::String(v); }); fk->showName = false; fk->showValue = false; }
            cover(cx[i] - 44, 800, 88, 22); dyn(cx[i] - 40, 800, 80, 22, [this, pi] { const int v = (int) std::lround(rd(pi)); return v == 0 ? juce::String("C") : (v < 0 ? "L " : "R ") + juce::String(std::abs(v)); }, 15.f, col::text, juce::Justification::centred); }
        footerIO(167, 886, 210, 873, 308, 877, 226, 1287, 886, 1332, 873, 1427, 877, 200);
        resized();
    }
private:
    int eng() const { return tgt == 1 ? 1 : 0; }
    float rd(int p) const { return ctx.get(engId(eng(), p)); }
    void wr(int p, float v) { if (tgt == 2) { ctx.put(engId(0, p), v); ctx.put(engId(1, p), v); } else ctx.put(engId(eng(), p), v); }
    // knob (FnKnob sem nome/valor) + caixa de valor ao lado; os dois ligados ao engine alvo
    void rowCtl(float kx, float ky, float vx, float vw, int p, const char* tip, float step, float ksz, float vy = -1.f, float vh = 36.f) {
        const ParamDef& d = def(engId(0, p)); const float lo = d.lo, hi = d.hi, df = Params::defaults().get(engId(0, p)); if (vy < 0) vy = ky - 18.f;
        cover(kx - ksz * 0.5f - 4.f, ky - ksz * 0.5f - 4.f, ksz + 8.f, ksz + 8.f, true); auto* fk = put<FnKnob>(kx - ksz * 0.5f, ky - ksz * 0.5f, ksz, ksz, "", tip, lo, hi, df, [this, p] { return rd(p); }, [this, p](float v) { wr(p, v); }, [p](float v) { return fmtValue(engId(0, p), v); }); fk->showName = false; fk->showValue = false;
        cover(vx - 4.f, vy - 4.f, vw + 8.f, vh + 8.f); put<SpinBox>(vx, vy, vw, vh, [this, p] { return rd(p); }, [this, p](float v) { wr(p, v); }, lo, hi, step, [p](float v) { return p == eSpeed ? juce::String(v, 2) + " x" : fmtValue(engId(0, p), v); }, tip); }
    void more() {
        auto p = std::make_unique<ExtrasPanel>(host, juce::String("MAGNETIC - MORE (engine ") + (tgt == 1 ? "B" : (tgt == 2 ? "A+B" : "A")) + ")", 3, 2); const int e = eng(); auto w = [this, e](int id) { return tgt == 2 ? std::vector<int>{ engId(0, id), engId(1, id) } : std::vector<int>{ engId(e, id) }; };
        p->knob(0, 0, engId(e, eNoise), w(eNoise), "NOISE", "Tape hiss"); p->knob(1, 0, engId(e, eDrive), w(eDrive), "DRIVE", "Tape saturation");
        for (int i = 0; i < 4; ++i) p->knob(i < 1 ? 2 : (i - 1), i < 1 ? 0 : 1, engId(e, eHd1Off + i), w(eHd1Off + i), "HEAD " + juce::String(i + 1) + " OFFSET", "Head " + juce::String(i + 1) + " position as % of the delay time");
        showExtras(*this, std::move(p)); }
    int tgt = 0;
};

// botao de ligar ligado a funcoes (icone de energia)
class FnPower : public juce::Button, public Refreshable {
public:
    FnPower(std::function<bool()> g, std::function<void(bool)> s, juce::Colour cc, juce::String tip) : juce::Button({}), get(std::move(g)), set(std::move(s)), colour(cc) { setTooltip(tip); onClick = [this] { set(!get()); refresh(); }; refresh(); }
    void refresh() override { const bool v = get(); if (v != on) { on = v; repaint(); } }
private:
    void paintButton(juce::Graphics& g, bool over, bool) override {
        auto r = getLocalBounds().toFloat().reduced(3.f); const float c = std::min(r.getWidth(), r.getHeight()) * 0.5f, cx = r.getCentreX(), cy = r.getCentreY(); const auto cc = on ? colour : juce::Colour(0xff5a554e); if (on) { g.setColour(colour.withAlpha(0.22f)); g.fillEllipse(cx - c * 1.15f, cy - c * 1.15f, c * 2.3f, c * 2.3f); }
        juce::Path p; p.addCentredArc(cx, cy, c * 0.72f, c * 0.72f, 0, 0.62f, juce::MathConstants<float>::twoPi - 0.62f, true); p.startNewSubPath(cx, cy - c * 0.84f); p.lineTo(cx, cy - c * 0.12f); g.setColour(cc); g.strokePath(p, juce::PathStrokeType(c * 0.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); if (over) { g.setColour(juce::Colours::white.withAlpha(0.08f)); g.fillEllipse(r); } }
    std::function<bool()> get; std::function<void(bool)> set; juce::Colour colour; bool on = false;
};
inline juce::Colour bandColour(int b) { static const juce::Colour c[6] = { juce::Colour(0xffe87827), juce::Colour(0xffe8c32a), juce::Colour(0xff49d060), juce::Colour(0xff35c6dc), juce::Colour(0xff3a7be0), juce::Colour(0xffa56bd9) }; return c[std::max(0, std::min(5, b))]; }
// grafico das 6 bandas (arte): regioes coloridas entre os cruzamentos; ponto = ganho da banda (arrastar na vertical); linhas divisorias arrastaveis na horizontal = cruzamentos
class SpectrumBands : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    SpectrumBands(std::function<float(int)> r, std::function<void(int, float)> w) : rd(std::move(r)), wr(std::move(w)) { setTooltip("Spectral bands: each point is the GAIN of a band (drag up/down, double-click resets to 0 dB). Drag a dividing line left/right to move the crossover frequency. Calculated from the settings (no audio analysis)."); }
    void refresh() override { uint64_t h = 0; for (int i = 0; i < 6; ++i) for (int base : { eSpG1, eSpOn1 }) { float v = rd(base + i); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } for (int i = 0; i < 5; ++i) { float v = rd(eSpX1 + i); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat(); float ed[7]; edges(ed);
        for (int b = 0; b < 6; ++b) { const float x0 = fx(ed[b]), x1 = fx(ed[b + 1]); g.setColour(bandColour(b).withAlpha(rd(eSpOn1 + b) > 0.5f ? 0.13f : 0.04f)); g.fillRect(x0, r.getY(), x1 - x0, r.getHeight()); if (b > 0) { g.setColour(juce::Colours::white.withAlpha(0.13f)); g.drawVerticalLine((int) x0, r.getY(), r.getBottom()); } }
        for (int d = 0; d <= 6; ++d) { g.setColour(juce::Colours::white.withAlpha(d == 2 ? 0.16f : 0.06f)); g.drawHorizontalLine((int) fy(12.f - 6.f * (float) d), r.getX(), r.getRight()); }
        juce::Point<float> pt[6]; for (int b = 0; b < 6; ++b) pt[b] = { fx(std::sqrt(ed[b] * ed[b + 1])), fy(rd(eSpG1 + b)) };
        for (int b = 0; b < 5; ++b) { juce::Path p; const auto p0 = b > 0 ? pt[b - 1] : pt[b] - juce::Point<float>(60.f, 0.f), p1 = pt[b], p2 = pt[b + 1], p3 = b < 4 ? pt[b + 2] : pt[b + 1] + juce::Point<float>(60.f, 0.f); p.startNewSubPath(p1); for (int k = 1; k <= 16; ++k) { const float t = (float) k / 16.f, t2 = t * t, t3 = t2 * t; auto q = (p1 * 2.f + (p2 - p0) * t + (p0 * 2.f - p1 * 5.f + p2 * 4.f - p3) * t2 + (p1 * 3.f - p0 - p2 * 3.f + p3) * t3) * 0.5f; p.lineTo(q); }
            juce::ColourGradient gr(bandColour(b), p1.x, 0, bandColour(b + 1), p2.x, 0, false); g.setGradientFill(gr); g.strokePath(p, juce::PathStrokeType(2.6f)); }
        for (int b = 0; b < 6; ++b) { const bool on = rd(eSpOn1 + b) > 0.5f; g.setColour(bandColour(b).withAlpha(on ? 0.3f : 0.1f)); g.fillEllipse(pt[b].x - 13, pt[b].y - 13, 26, 26); g.setColour(on ? bandColour(b) : bandColour(b).withMultipliedBrightness(0.4f)); g.fillEllipse(pt[b].x - 8, pt[b].y - 8, 16, 16); g.setColour(juce::Colours::white.withAlpha(on ? 0.9f : 0.4f)); g.drawEllipse(pt[b].x - 8, pt[b].y - 8, 16, 16, 1.4f); }
    }
    void mouseDown(const juce::MouseEvent& e) override { float ed[7]; edges(ed); drag = -1; dragEdge = -1; float best = 14.f; for (int b = 0; b < 6; ++b) { const float d = e.position.getDistanceFrom({ fx(std::sqrt(ed[b] * ed[b + 1])), fy(rd(eSpG1 + b)) }); if (d < best) { best = d; drag = b; } } if (drag < 0) { float bd = 7.f; for (int i = 1; i <= 5; ++i) { const float d = std::fabs(e.position.x - fx(ed[i])); if (d < bd) { bd = d; dragEdge = i - 1; } } } }
    void mouseDrag(const juce::MouseEvent& e) override { if (drag >= 0) wr(eSpG1 + drag, std::round(std::max(-24.f, std::min(12.f, 12.f - 36.f * e.position.y / (float) getHeight())) * 10.f) / 10.f); else if (dragEdge >= 0) { float f = 20.f * std::pow(1000.f, std::max(0.f, std::min(1.f, e.position.x / (float) getWidth()))); const float lo = dragEdge > 0 ? rd(eSpX1 + dragEdge - 1) * 1.05f : 25.f, hi = dragEdge < 4 ? rd(eSpX1 + dragEdge + 1) * 0.95f : 19000.f; wr(eSpX1 + dragEdge, std::max(lo, std::min(hi, f))); } }
    void mouseDoubleClick(const juce::MouseEvent& e) override { float ed[7]; edges(ed); for (int b = 0; b < 6; ++b) if (e.position.getDistanceFrom({ fx(std::sqrt(ed[b] * ed[b + 1])), fy(rd(eSpG1 + b)) }) < 14.f) wr(eSpG1 + b, 0.f); }
private:
    void edges(float* ed) const { ed[0] = 20.f; for (int i = 0; i < 5; ++i) ed[i + 1] = rd(eSpX1 + i); ed[6] = 20000.f; for (int i = 1; i < 7; ++i) ed[i] = std::max(ed[i - 1] * 1.001f, ed[i]); }
    float fx(float f) const { return (float) getWidth() * std::log10(std::max(20.f, f) / 20.f) / 3.f; } float fy(float db) const { return (float) getHeight() * (12.f - db) / 36.f; }
    std::function<float(int)> rd; std::function<void(int, float)> wr; int drag = -1, dragEdge = -1; uint64_t last = 0;
};
// barras da resposta de realimentacao espectral: feedback de cada banda (calculado dos parametros), colorido por banda
class FbBars : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit FbBars(std::function<float(int)> r) : rd(std::move(r)) { setTooltip("Spectral feedback response: feedback amount of each band across the spectrum (calculated from the band settings)"); }
    void refresh() override { uint64_t h = 0; for (int i = 0; i < 6; ++i) { float v = rd(eSpF1 + i) + rd(eSpOn1 + i) * 1000.f; uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } for (int i = 0; i < 5; ++i) { float v = rd(eSpX1 + i); uint32_t u; std::memcpy(&u, &v, 4); h = h * 1099511628211ull + u; } if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override { const auto r = getLocalBounds().toFloat(); const int n = 42; float ed[7]; ed[0] = 20.f; for (int i = 0; i < 5; ++i) ed[i + 1] = rd(eSpX1 + i); ed[6] = 20000.f;
        for (int i = 0; i < n; ++i) { const float f = 20.f * std::pow(1000.f, ((float) i + 0.5f) / (float) n); int b = 5; for (int k = 0; k < 6; ++k) if (f < ed[k + 1]) { b = k; break; } const bool on = rd(eSpOn1 + b) > 0.5f; const float v = on ? std::max(0.03f, std::min(1.f, std::fabs(rd(eSpF1 + b)) / 95.f)) : 0.03f; const float h = (r.getHeight() - 4.f) * v; g.setColour(bandColour(b).withAlpha(on ? 1.f : 0.3f)); g.fillRect(r.getX() + (float) i * r.getWidth() / (float) n + 1.5f, r.getBottom() - h, r.getWidth() / (float) n - 3.f, h); } }
private: std::function<float(int)> rd; uint64_t last = 0;
};

// ---- SPECTRAL (arte: mockup 128) ----
class SpectralScreen : public ScreenBase {
public:
    explicit SpectralScreen(Host& h) : ScreenBase(h, 5) {
        sideTube(48, 124, 126, 250);
        cover(404, 160, 254, 42); put<FnSeg>(409, 164, 245, 34, juce::StringArray{ "A", "B", "A+B" }, [this] { return tgt; }, [this](int i) { tgt = i; }, "Which engine these controls show and edit (A+B edits both)");
        cover(1270, 159, 205, 42); put<FnChoice>(1274, 163, 198, 34, modeNames(), [this] { return (int) std::lround(rd(eMode)) - 1; }, [this](int i) { wr(eMode, (float) (i + 1)); }, "Delay mode of the target engine. The spectral bands act in mode 26 (Spectral Delay)");
        coverFlat(1498, 155, 150, 52, 1490, 200);   // LINK: sem DSP por tras
        dyn(700, 190, 640, 24, [this] { return (int) std::lround(rd(eMode)) == 26 ? juce::String() : juce::String("Bands act only in mode 26 (Spectral Delay) - pick it in MODE"); }, 15.f, col::orangeHi, juce::Justification::centred);
        cover(270, 440, 1095, 28); { static const char* fl[] = { "20 Hz", "100 Hz", "1 kHz", "10 kHz", "20 kHz" }; static const float ff[] = { 20.f, 100.f, 1000.f, 10000.f, 20000.f }; for (int i = 0; i < 5; ++i) { const float x = 285.f + 1063.f * std::log10(ff[i] / 20.f) / 3.f; auto* l = put<Label>(std::max(266.f, std::min(1300.f, x - 40.f)), 444, 80, 22, fl[i], 13.f, col::text); skinOnly.push_back(l); l->setInterceptsMouseClicks(false, false); } }
        cover(284, 230, 1066, 210); put<SpectrumBands>(285, 233, 1063, 204, [this](int p) { return rd(p); }, [this](int p, float v) { wr(p, v); });
        // analisador: sem dados de espectro do hospedeiro -> coberto; fica so a faixa (RANGE nao existe: a escala e fixa em +12/-24 dB)
        coverFlat(1384, 218, 262, 254, 1500, 480); { auto* n = put<Note>(1398, 300, 236, 110, "Analyzer: not available. The host does not provide spectrum data to the plug-in, so nothing is drawn here instead of showing made-up bars.", 16.f, 236.f); skinOnly.push_back(n); }
        static const char* bn[6] = { "SUB", "LOW", "LOW MID", "HIGH MID", "HIGH", "AIR" }; (void) bn; static const float px[6] = { 258, 498, 737, 977, 1219, 1459 }, kx[6][3] = { { 268, 340, 413 }, { 509, 582, 655 }, { 748, 821, 893 }, { 988, 1061, 1134 }, { 1228, 1301, 1373 }, { 1469, 1542, 1613 } };
        for (int b = 0; b < 6; ++b) {
            cover(px[b] - 20, 500, 42, 42); skinOnly.push_back(put<FnPower>(px[b] - 17, 503, 36, 36, [this, b] { return rd(eSpOn1 + b) > 0.5f; }, [this, b](bool v) { wr(eSpOn1 + b, v ? 1.f : 0.f); }, bandColour(b), "Band " + juce::String(b + 1) + " on/off"));
            cover(px[b] + 50, 524, 100, 24); dyn(px[b] + 52, 524, 100, 24, [this, b] { return rangeText(b); }, 12.f, col::text, juce::Justification::centredLeft);
            static const int pr[3] = { eSpT1, eSpF1, eSpG1 }; static const char* tp[3] = { "Delay time of this band", "Feedback of this band", "Level of this band" };
            for (int i = 0; i < 3; ++i) knobX(kx[b][i], 612, 655, pr[i] + b, tp[i], 74.f); }
        // cruzamentos
        cover(250, 768, 168, 46); { auto* t = put<Label>(252, 772, 164, 38, "24 dB/oct (fixed)", 12.f, col::dim); t->setTooltip("The band filters are 4th-order Linkwitz-Riley (24 dB/oct); the slope is not adjustable"); skinOnly.push_back(t); }
        static const float fcx[5] = { 493, 608, 724, 841, 957 }; for (int i = 0; i < 5; ++i) knobX(fcx[i], 765, 811, eSpX1 + i, "Crossover frequency between bands " + juce::String(i + 1) + " and " + juce::String(i + 2), 100.f);
        cover(1070, 735, 570, 94); put<FbBars>(1078, 742, 550, 80, [this](int p) { return rd(p); });
        footerIO(167, 886, 210, 873, 308, 877, 226, 1287, 886, 1332, 873, 1427, 877, 200);
        resized();
    }
private:
    int eng() const { return tgt == 1 ? 1 : 0; }
    float rd(int p) const { return ctx.get(engId(eng(), p)); }
    void wr(int p, float v) { if (tgt == 2) { ctx.put(engId(0, p), v); ctx.put(engId(1, p), v); } else ctx.put(engId(eng(), p), v); }
    juce::String rangeText(int b) const { auto f = [](float v) { return v >= 1000.f ? juce::String(v / 1000.f, v >= 10000.f ? 0 : (std::fabs(v / 1000.f - std::round(v / 1000.f)) < 0.01f ? 0 : 1)) + " kHz" : juce::String((int) std::lround(v)) + " Hz"; }; const float lo = b == 0 ? 20.f : rd(eSpX1 + b - 1), hi = b == 5 ? 20000.f : rd(eSpX1 + b); return f(lo) + " - " + f(hi); }
    void knobX(float cx, float cy, float vy, int p, const juce::String& tip, float w) {
        const ParamDef& d = def(engId(0, p)); const float top = cy - 33.f, h = vy - cy + 49.f; const float lo = d.lo, hi = d.hi, df = Params::defaults().get(engId(0, p));
        auto* fk = put<FnKnob>(cx - w * 0.5f, top, w, h, "", tip, lo, hi, df, [this, p] { return rd(p); }, [this, p](float v) { wr(p, v); }, [p](float v) { return fmtValue(engId(0, p), v); }); fk->showName = false; fk->valFrac = 30.f / h; if (lo > 0 && hi / lo >= 20.f) fk->logScale = true; skinFk.push_back(fk);
        cover(cx - w * 0.5f - 2.f, std::max(top, cy - 30.f), w + 4.f, h); }
    int tgt = 0; std::vector<FnKnob*> skinFk;
};

// vista do LFO (calculada dos parametros: taxa e profundidade; seno, a unica forma do DSP)
class LfoView : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    LfoView(std::function<float()> rate, std::function<float()> depth) : rt(std::move(rate)), dp(std::move(depth)) { setTooltip("LFO shape: sine, drawn from RATE and DEPTH (calculated, not measured). The DSP LFO is always a sine; it modulates the delay time."); setInterceptsMouseClicks(false, true); }
    void refresh() override { const float a = rt(), b = dp(); if (a != r0 || b != d0) { r0 = a; d0 = b; repaint(); } }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat(); g.setColour(juce::Colours::white.withAlpha(0.18f)); g.drawHorizontalLine((int) r.getCentreY(), r.getX(), r.getRight());
        const float cycles = 1.5f + 3.f * std::log10(std::max(0.05f, r0) / 0.05f) / std::log10(40.f), amp = std::max(0.04f, std::min(1.f, d0 / 100.f)) * 0.42f * r.getHeight();
        juce::Path p; for (int i = 0; i <= 200; ++i) { const float t = (float) i / 200.f, x = r.getX() + t * r.getWidth(), y = r.getCentreY() - amp * std::sin(juce::MathConstants<float>::twoPi * cycles * t); if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y); }
        g.setColour(col::orange.withAlpha(0.25f)); g.strokePath(p, juce::PathStrokeType(7.f)); g.setColour(col::orangeHi); g.strokePath(p, juce::PathStrokeType(2.6f)); }
private: std::function<float()> rt, dp; float r0 = -1, d0 = -1;
};

// ---- MODULATION (arte: mockup 122) ----
class ModulationScreen : public ScreenBase {
public:
    explicit ModulationScreen(Host& h) : ScreenBase(h, 6) {
        sideTube(48, 124, 126, 250);
        cover(405, 160, 246, 42); put<FnSeg>(410, 164, 236, 34, juce::StringArray{ "A", "B", "A+B" }, [this] { return tgt; }, [this](int i) { tgt = i; }, "Which engine these controls show and edit (A+B edits both)");
        cover(1120, 158, 156, 46); put<FnChoice>(1126, 163, 146, 36, juce::StringArray{ "Parallel", "Serial", "Cross", "Split" }, [this] { return (int) std::lround(ctx.get(gRouting)); }, [this](int i) { ctx.put(gRouting, (float) i); }, "Routing between engines A and B (same as on MAIN)");
        coverFlat(1456, 158, 188, 46, 1440, 200); { auto* n = put<Label>(1462, 170, 176, 22, "LFO (only source)", 12.f, col::dim); n->setTooltip("The DSP has a single modulation source: the LFO. There is no source selector."); skinOnly.push_back(n); }
        // LFO
        coverFlat(236, 226, 36, 40, 240, 300); coverFlat(692, 226, 122, 42, 600, 290);   // power e SYNC/link: sem DSP
        cover(238, 272, 497, 172); put<LfoView>(240, 275, 493, 166, [this] { return rd(eModRate); }, [this] { return rd(eModDepth); });
        cover(244, 450, 495, 62); { auto* n = put<Note>(250, 462, 485, 46, "Waveform: sine (fixed). The DSP has no other LFO shapes, S&H or random.", 15.f, 485.f); skinOnly.push_back(n); }
        knobE(792, 322, 363, eModRate, "LFO rate: speed of the delay-time modulation", 82.f); knobE(792, 452, 498, eModDepth, "LFO depth: how much the delay time moves (chorus/vibrato of the repeats)", 82.f);
        cover(752, 270, 80, 22);
        // HARMONIC & PITCH
        coverFlat(878, 226, 40, 40, 884, 330);
        knobE(915, 345, 391, ePitch, "Pitch shift in semitones (Shimmer and Harmonic modes)", 90.f); knobE(1011, 345, 391, eDetune, "Fine pitch in cents", 90.f); knobE(1103, 345, 391, eShimmer, "Shimmer mix", 90.f); knobE(1197, 345, 391, eHarmMix, "Harmonic voices mix (Harmonic Delay)", 90.f);
        { auto* n = put<Note>(890, 440, 340, 60, "These act only in the modes that use pitch (Shimmer, Harmonic, Pitch...).", 15.f, 340.f); skinOnly.push_back(n); }
        cover(878, 420, 360, 96);
        // GRANULAR
        coverFlat(1272, 226, 40, 40, 1275, 330);
        knobE(1310, 340, 386, eGrSize, "Grain length (Granular Delay)", 90.f); knobE(1407, 340, 386, eGrDens, "Grain density", 90.f); knobE(1502, 340, 386, eGrSpread, "Grain stereo spread", 90.f); knobE(1598, 340, 386, eGrMix, "Granular mix", 90.f);
        coverFlat(1274, 412, 362, 108, 1450, 520);
        // DIFFUSION & SPACE
        coverFlat(236, 548, 40, 40, 240, 640);
        knobE(298, 637, 676, eDiffusion, "Diffusion: smears the repeats", 90.f);
        knobG(433, 637, 676, 0.f, 100.f, 0.f, [this] { return ctx.get(gSeqHuman); }, [this](float v) { ctx.put(gSeqHuman, v); }, [](float v) { return juce::String((int) std::lround(v)) + " %"; }, "Humanize: random timing of the sequencer steps (global; same as on SEQUENCER)", 90.f);
        knobE(571, 637, 676, eWidth, "Stereo width of the echoes (0 = mono, 200% = extra wide)", 90.f);
        // TIME MORPH
        cover(682, 546, 44, 44); skinOnly.push_back(put<FnPower>(684, 548, 40, 40, [this] { return ctx.get(gMorphOn) > 0.5f; }, [this](bool v) { ctx.put(gMorphOn, v ? 1.f : 0.f); }, col::orange, "Time morph on/off: morphs the delay time between TIME (A) and TIME B"));
        cover(684, 596, 74, 62); put<SpinBox>(685, 616, 72, 28, [this] { return rd(eTime); }, [this](float v) { wr(eTime, v); }, 1.f, 4000.f, 5.f, [](float v) { return juce::String((int) std::lround(v)) + " ms"; }, "Delay time of the target engine (morph start, A)");
        cover(1040, 596, 78, 62); put<SpinBox>(1041, 616, 76, 28, [this] { return rd(eMorphB); }, [this](float v) { wr(eMorphB, v); }, 1.f, 10000.f, 10.f, [](float v) { return v >= 1000.f ? juce::String(v / 1000.f, 2) + " s" : juce::String((int) std::lround(v)) + " ms"; }, "Morph target time (B)");
        cover(772, 614, 256, 36); put<FnSlider>(776, 620, 248, 24, 0.f, 100.f, 50.f, [this] { return ctx.get(gMorph); }, [this](float v) { ctx.put(gMorph, v); }, "Morph position (0 = TIME, 100 = TIME B)");
        cover(850, 650, 100, 28); dyn(850, 652, 100, 24, [this] { return juce::String((int) std::lround(ctx.get(gMorph))) + " %"; }, 15.f, col::text, juce::Justification::centred);
        // FREEZE & INFINITE
        coverFlat(1170, 546, 40, 40, 1176, 640);
        hit(1182, 602, 146, 52, "Freeze: hold the current echoes", [this] { ctx.put(gFreeze, ctx.get(gFreeze) > 0.5f ? 0.f : 1.f); }, HitButton::Glow, [this] { return ctx.get(gFreeze) > 0.5f; }, col::orangeHi);
        hit(1354, 602, 148, 52, "Infinite: feedback stays at maximum (infinite repeats)", [this] { ctx.put(gInfinite, ctx.get(gInfinite) > 0.5f ? 0.f : 1.f); }, HitButton::Glow, [this] { return ctx.get(gInfinite) > 0.5f; }, col::orangeHi);
        knobE(1582, 612, 656, eFreezeFade, "Fade time of the freeze / infinite tail", 90.f);
        // MATRIZ e RESPOSTA: sem DSP
        cover(238, 740, 685, 100); { auto* n = put<Note>(256, 770, 650, 56, "Modulation matrix: not available. The DSP has no routable sources/destinations; the LFO is wired to the delay time (RATE and DEPTH above).", 16.f, 650.f); skinOnly.push_back(n); }
        cover(962, 744, 668, 90); put<LfoView>(964, 748, 664, 82, [this] { return rd(eModRate); }, [this] { return rd(eModDepth); });
        footerIO(167, 886, 210, 873, 308, 877, 226, 1287, 886, 1332, 873, 1427, 877, 200);
        resized();
    }
private:
    int eng() const { return tgt == 1 ? 1 : 0; }
    float rd(int p) const { return ctx.get(engId(eng(), p)); }
    void wr(int p, float v) { if (tgt == 2) { ctx.put(engId(0, p), v); ctx.put(engId(1, p), v); } else ctx.put(engId(eng(), p), v); }
    void knobG(float cx, float cy, float vy, float lo, float hi, float df, std::function<float()> g, std::function<void(float)> s, std::function<juce::String(float)> f, const juce::String& tip, float w) {
        const float top = cy - 33.f, h = vy - cy + 49.f;
        auto* fk = put<FnKnob>(cx - w * 0.5f, top, w, h, "", tip, lo, hi, df, std::move(g), std::move(s), std::move(f)); fk->showName = false; fk->valFrac = 30.f / h; if (lo > 0 && hi / lo >= 20.f) fk->logScale = true;
        cover(cx - w * 0.5f - 2.f, std::max(top, cy - 30.f), w + 4.f, h); }
    void knobE(float cx, float cy, float vy, int p, const juce::String& tip, float w) { const ParamDef& d = def(engId(0, p)); knobG(cx, cy, vy, d.lo, d.hi, Params::defaults().get(engId(0, p)), [this, p] { return rd(p); }, [this, p](float v) { wr(p, v); }, [p](float v) { return fmtValue(engId(0, p), v); }, tip, w); }
    int tgt = 0;
};

// ---- VALVE (arte: mockup 124). Os parametros da valvula sao globais (valem para os dois engines) ----
class ValveScreen : public ScreenBase {
public:
    explicit ValveScreen(Host& h) : ScreenBase(h, 7) {
        sideTube(48, 124, 126, 250);
        coverFlat(404, 158, 262, 48, 395, 200); { auto* n = put<Label>(412, 168, 246, 28, "BOTH ENGINES (global valve)", 12.f, col::dim); n->setTooltip("The valve stage is one global stage after the engines' blend; its settings apply to both engines. There is no per-engine valve."); skinOnly.push_back(n); }
        cover(1376, 158, 246, 48); put<FnChoice>(1380, 164, 238, 36, juce::StringArray{ "12AX7 model (single model)" }, [] { return 0; }, [](int) {}, "The valve stage models one tube type. Use TUBE CHARACTER below for clean / vintage / aggressive.");
        static const float kx[5] = { 365, 568, 771, 972, 1168 };
        { auto* k = knobS(kx[0] - 78, 282, 156, 186, 0.2f, gDrive, { gDrive }, "", "Tube drive: how hard the valve stage saturates the echoes (0% = stage off, no latency)", 4.f); k->showName = false; }
        { auto* k = knobS(kx[1] - 78, 282, 156, 186, 0.2f, gWarmth, { gWarmth }, "", "Warmth: darkens the valve stage (low-pass inside the stage)", 4.f); k->showName = false; }
        { auto* k = knobS(kx[2] - 78, 282, 156, 186, 0.2f, gBias, { gBias }, "", "Bias: asymmetry of the valve, adds even harmonics", 4.f); k->showName = false; }
        cover(kx[2] - 90, 240, 180, 42); { auto* n = put<Label>(kx[2] - 80, 246, 160, 30, "BIAS", 22.f, col::text); n->setInterceptsMouseClicks(false, false); skinOnly.push_back(n); }
        coverFlat(kx[3] - 96, 240, 192, 240, 880, 290); { auto* n = put<Note>(kx[3] - 85, 330, 170, 90, "Harmonics: no separate control. Harmonics come from DRIVE and BIAS (see the spectrum below).", 14.f, 170.f); skinOnly.push_back(n); }
        { auto* k = knobS(kx[4] - 78, 282, 156, 186, 0.2f, gValveMix, { gValveMix }, "", "Valve mix: blend of the valve stage in the wet signal", 4.f); k->showName = false; }
        cover(1280, 255, 366, 206); put<VuDial>(1290, 262, 346, 170, [this] { return host.meterOut(); });
        cover(470, 532, 170, 52); put<FnChoice>(478, 538, 156, 40, juce::StringArray{ "1x", "2x", "4x", "8x" }, [this] { return (int) std::lround(ctx.get(gOversample)); }, [this](int i) { ctx.put(gOversample, (float) i); }, "Oversampling of the valve stage: reduces aliasing (more CPU and latency)");
        coverFlat(820, 528, 100, 60, 800, 560); { auto* n = put<Label>(826, 545, 94, 26, "(no auto gain)", 11.f, col::dim); n->setTooltip("Auto gain does not exist in the DSP."); skinOnly.push_back(n); }
        cover(1186, 530, 440, 56); put<FnSeg>(1190, 534, 432, 48, juce::StringArray{ "CLEAN", "VINTAGE", "AGGRESSIVE" }, [this] { return (int) std::lround(ctx.get(gTubeChar)); }, [this](int i) { ctx.put(gTubeChar, (float) i); }, "Valve character");
        cover(222, 655, 806, 176); put<ValveGraph>(226, 658, 798, 170, ctx, true);
        cover(1060, 655, 590, 176); put<ValveGraph>(1062, 658, 586, 170, ctx, false);
        footerIO(167, 886, 210, 873, 308, 877, 226, 1287, 886, 1332, 873, 1427, 877, 200);
        resized();
    }
};
} // namespace chronosui
