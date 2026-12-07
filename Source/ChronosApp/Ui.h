#pragma once
// CHRONOS DELAY - widgets e moldura da interface (JUCE, header-only). Cada controle le/escreve o ESTADO REAL pela Session (undo/redo, A/B); nenhum controle existe sem DSP por tras.
// Tooltips (balao) em todos os controles. Layout em coordenadas de referencia 1672 x 941, escalado.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <vector>
#include "../Chronos/Session.h"
namespace chronosui {
using namespace chronos;
using R = juce::Rectangle<float>;
namespace col {
inline const juce::Colour bg(0xff101215), panel(0xff171a1e), panel2(0xff1d2024), edge(0xff3a2c20), copper(0xffb8733a), orange(0xffe87827), orangeHi(0xffffa24a), cyan(0xff35c6dc), text(0xffeae3d6), dim(0xff9a9388), green(0xff49d060), red(0xffe0412f), violet(0xffa56bd9);
}
// ---- interface com o hospedeiro (pedal / plugin / app) ----
struct RecorderIface {   // gravador compartilhado (PRISM/AETHER): implementado pelo hospedeiro; a MAIN o mostra obrigatoriamente quando existe
    virtual ~RecorderIface() = default;
    enum State { Idle, Rec, Play, Paused, Error };
    virtual State state() const = 0; virtual void record() = 0; virtual void stop() = 0; virtual void play() = 0; virtual void pause() = 0; virtual void rewind() = 0; virtual void forward() = 0;
    virtual void setLoop(bool) = 0; virtual bool loop() const = 0; virtual int source() const = 0; virtual void setSource(int) = 0;   // fonte de REPRODUCAO: 0 DRY (toca pelo delay), 1 WET (como gravado); a gravacao guarda os dois
    virtual double positionSec() const = 0; virtual double lengthSec() const = 0; virtual std::vector<std::pair<float, float>> peaks() const = 0; virtual void seekFraction(double) = 0;
    virtual double loopA() const = 0; virtual double loopB() const = 0; virtual std::string error() const = 0;
};
struct Host {
    virtual ~Host() = default;
    virtual Session& session() = 0; virtual Processor& proc() = 0;
    virtual bool bypassed() const { return false; } virtual void toggleBypass() {}
    virtual float meterIn() const { return 0.f; } virtual float meterOut() const { return 0.f; }
    virtual juce::Image logo() const { return {}; } virtual juce::Image clockArt() const { return {}; }
    virtual RecorderIface* recorder() { return nullptr; }
    virtual juce::File dataDir() const { return {}; }
    virtual void applied() {}   // depois de qualquer mudanca na sessao (o hospedeiro grava nos atomics do pedal)
};
inline double nowSec() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

// ---- aparencia ----
struct Look : juce::LookAndFeel_V4 {
    Look() { setColour(juce::PopupMenu::backgroundColourId, col::panel); setColour(juce::PopupMenu::textColourId, col::text); setColour(juce::PopupMenu::highlightedBackgroundColourId, col::orange.darker(0.3f)); setColour(juce::ComboBox::backgroundColourId, col::panel2); setColour(juce::ComboBox::textColourId, col::text); setColour(juce::ComboBox::outlineColourId, col::copper.darker(0.3f)); setColour(juce::ComboBox::arrowColourId, col::orange); setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff15171a)); setColour(juce::TooltipWindow::textColourId, col::text); setColour(juce::TooltipWindow::outlineColourId, col::copper); }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override {
        const float d = (float) std::min(w, h) - 6.f, cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f, r = d * 0.5f, ang = a0 + pos * (a1 - a0); const bool on = s.isEnabled();
        juce::Path tr; tr.addCentredArc(cx, cy, r, r, 0, a0, a1, true); g.setColour(juce::Colour(0xff2a2d31)); g.strokePath(tr, juce::PathStrokeType(3.f));
        juce::Path vl; vl.addCentredArc(cx, cy, r, r, 0, a0, ang, true); g.setColour(on ? col::orange : col::dim); g.strokePath(vl, juce::PathStrokeType(3.f));
        const float k = r * 0.78f; juce::ColourGradient gr(juce::Colour(0xff6b6258), cx - k * 0.4f, cy - k * 0.6f, juce::Colour(0xff1b1a19), cx + k * 0.5f, cy + k * 0.7f, true); g.setGradientFill(gr); g.fillEllipse(cx - k, cy - k, 2 * k, 2 * k);
        g.setColour(juce::Colour(0xff8a7b68)); g.drawEllipse(cx - k, cy - k, 2 * k, 2 * k, 1.2f);
        juce::Path p; p.addRoundedRectangle(-1.6f, -k + 2.f, 3.2f, k * 0.5f, 1.2f); g.setColour(on ? col::orangeHi : col::dim); g.fillPath(p, juce::AffineTransform::rotation(ang).translated(cx, cy));
    }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hot, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f); const bool on = b.getToggleState(); juce::ColourGradient gr(on ? col::orange.darker(0.55f) : juce::Colour(0xff26292e), 0, r.getY(), on ? col::orange.darker(0.85f) : juce::Colour(0xff17191c), 0, r.getBottom(), false);
        g.setGradientFill(gr); g.fillRoundedRectangle(r, 5.f); g.setColour(on ? col::orange : (hot ? col::copper : col::edge)); g.drawRoundedRectangle(r, 5.f, on ? 1.6f : 1.f); if (down) { g.setColour(juce::Colours::white.withAlpha(0.08f)); g.fillRoundedRectangle(r, 5.f); } }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override { g.setColour(b.isEnabled() ? (b.getToggleState() ? col::orangeHi : col::text) : col::dim); g.setFont(juce::FontOptions((float) b.getHeight() * 0.42f)); g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred); }
    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, const juce::Slider::SliderStyle, juce::Slider&) override {
        const float cy = (float) y + (float) h * 0.5f; g.setColour(juce::Colour(0xff2a2d31)); g.fillRoundedRectangle((float) x, cy - 3.f, (float) w, 6.f, 3.f); g.setColour(col::orange); g.fillRoundedRectangle((float) x, cy - 3.f, pos - (float) x, 6.f, 3.f);
        juce::ColourGradient gr(juce::Colour(0xff8a8174), pos, cy - 9.f, juce::Colour(0xff2b2825), pos, cy + 9.f, false); g.setGradientFill(gr); g.fillRoundedRectangle(pos - 6.f, cy - 10.f, 12.f, 20.f, 3.f); g.setColour(col::orangeHi); g.drawLine(pos, cy - 8.f, pos, cy + 8.f, 1.5f); }
    juce::Font getComboBoxFont(juce::ComboBox& c) override { return juce::Font(juce::FontOptions((float) c.getHeight() * 0.5f)); }
    juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(16.f)); }
};
inline Look& look() { static Look l; return l; }
inline void panelBox(juce::Graphics& g, R r, const juce::String& title = {}, juce::Colour edge = col::copper) {
    juce::ColourGradient gr(juce::Colour(0xff1f2226), r.getX(), r.getY(), juce::Colour(0xff121417), r.getX(), r.getBottom(), false); g.setGradientFill(gr); g.fillRoundedRectangle(r, 8.f); g.setColour(edge.withAlpha(0.8f)); g.drawRoundedRectangle(r.reduced(0.5f), 8.f, 1.4f);
    if (title.isNotEmpty()) { g.setColour(col::orangeHi); g.setFont(juce::FontOptions(15.f).withKerningFactor(0.06f)); g.drawText(title, r.withTrimmedLeft(14).withHeight(26), juce::Justification::centredLeft); } }

// ---- formatacao de valores ----
inline juce::String fmtValue(int cid, float v) {
    const ParamDef& d = def(cid); const std::string n = d.name; auto has = [&](const char* s) { return n.find(s) != std::string::npos; }; auto ends = [&](const char* s) { const std::string t(s); return n.size() >= t.size() && n.compare(n.size() - t.size(), t.size(), t) == 0; };
    if (cid == gTempoSrc) return v < 0.5f ? "HOST" : (v < 1.5f ? "MANUAL" : "TAP");
    if (has(" ms")) return v >= 1000.f ? juce::String(v / 1000.f, 2) + " s" : juce::String((int) std::lround(v)) + " ms";
    if (has(" Hz") || has("Hz")) return v >= 1000.f ? juce::String(v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : (v < 10.f ? juce::String(v, 2) : juce::String((int) std::lround(v))) + " Hz";
    if (has("dB")) return juce::String(v, 1) + " dB"; if (has("%")) return juce::String((int) std::lround(v)) + " %"; if (ends(" st")) return (v >= 0 ? "+" : "") + juce::String(v, 1) + " st"; if (has("cents")) return (v >= 0 ? "+" : "") + juce::String((int) std::lround(v)) + " ct";
    if (has("Q")) return juce::String(v, 2) + " Q"; if (has("BPM")) return juce::String(v, 1) + " BPM"; if (ends(" s")) return juce::String(v, 1) + " s"; if (ends(" x")) return juce::String(v, 2) + " x"; return juce::String(v, std::fabs(v - std::round(v)) < 0.005f ? 0 : 2);
}
inline const char* kSubNames[27] = { "1/64", "1/64 D", "1/64 T", "1/32", "1/32 D", "1/32 T", "1/16", "1/16 D", "1/16 T", "1/8", "1/8 D", "1/8 T", "1/4", "1/4 D", "1/4 T", "1/2", "1/2 D", "1/2 T", "1 bar", "1 bar D", "1 bar T", "2 bars", "2 bars D", "2 bars T", "4 bars", "4 bars D", "4 bars T" };
inline const char* kModeNames[30] = { "Classic Analog BBD", "Vintage Analog", "Tube Analog", "Classic Tape", "Multi-Head Tape", "Magnetic Drum", "Oil Can", "Vintage Digital", "Crystal Digital", "Studio Digital", "Dual Delay", "Ping-Pong", "Slapback", "Ratio Delay", "Stereo Cross Delay", "Dynamic Ducking", "MultiTap 32", "Rhythmic Pattern", "Euclidean Delay", "Sequence Delay", "Reverse Delay", "Swelling Delay", "Shimmer Delay", "Harmonic Delay", "Granular Delay", "Spectral Delay", "Diffuse Delay", "Glitch Delay", "Infinite Freeze", "CHRONOS Hybrid" };

// ---- widgets ligados ao estado ----
struct Refreshable { virtual ~Refreshable() = default; virtual void refresh() = 0; };
struct Ctx { Host& h; Session& s() const { return h.session(); } float get(int cid) const { return h.session().cur().p.get(cid); } void put(int cid, float v) const { h.session().set(cid, v, nowSec()); } };

class Knob : public juce::Component, public Refreshable, public juce::SettableTooltipClient {
public:
    // wr: ids escritos (ex.: o mesmo parametro nos dois engines); rd: id lido
    Knob(Ctx c, int rd, std::vector<int> wr, juce::String label, juce::String tip) : ctx(c), rdId(rd), wrIds(std::move(wr)), name(std::move(label)) {
        const ParamDef& d = def(rd); s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); s.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        s.setLookAndFeel(&look()); s.setRange(d.lo, d.hi); if (d.lo > 0 && d.hi / d.lo >= 20.f) s.setSkewFactorFromMidPoint(std::sqrt(d.lo * d.hi)); s.setDoubleClickReturnValue(true, Params::defaults().get(rd));
        s.onValueChange = [this] { if (!busy) for (int id : wrIds) ctx.put(id, (float) s.getValue()); }; s.setPopupDisplayEnabled(false, false, nullptr); addAndMakeVisible(s); s.setTooltip(tip); setTooltip(tip);
        s.onDragStart = [this] { drag = true; }; s.onDragEnd = [this] { drag = false; };
        addAndMakeVisible(val); val.setJustificationType(juce::Justification::centred); val.setColour(juce::Label::textColourId, col::text); val.setEditable(false, true, false); val.setTooltip("Double-click to type a value"); val.onTextChange = [this] { const auto t = val.getText().retainCharacters("0123456789.-"); const float x = t.getFloatValue(); const ParamDef& dd = def(rdId); float v = x; const std::string nn = dd.name; if (nn.find(" ms") != std::string::npos && val.getText().containsIgnoreCase("s") && !val.getText().containsIgnoreCase("ms")) v = x * 1000.f; if (nn.find("Hz") != std::string::npos && val.getText().containsIgnoreCase("k")) v = x * 1000.f; for (int id : wrIds) ctx.put(id, v); refresh(); };
        refresh();
    }
    ~Knob() override { s.setLookAndFeel(nullptr); }
    void resized() override { auto b = getLocalBounds(); lh = std::max(10, std::min(b.getHeight() / 6, b.getWidth() / 5)); val.setFont(juce::FontOptions((float) lh * 0.95f)); val.setBounds(b.removeFromBottom(lh + 2)); if (showName) b.removeFromTop(lh); s.setBounds(b); }
    void paint(juce::Graphics& g) override { if (!showName) return; g.setColour(col::dim); g.setFont(juce::FontOptions((float) lh * 0.78f).withKerningFactor(0.03f)); g.drawText(name, getLocalBounds().removeFromTop(lh), juce::Justification::centred, false); }
    void refresh() override { const float v = ctx.get(rdId); if (!drag && std::fabs((float) s.getValue() - v) > 1e-5f) { busy = true; s.setValue(v, juce::dontSendNotification); busy = false; } if (!val.isBeingEdited()) val.setText(fmt ? fmt(v) : fmtValue(rdId, v), juce::dontSendNotification); }
    bool showName = true; std::function<juce::String(float)> fmt;   // fmt: texto alternativo do valor (ex.: tempo em sync)
    void setEnabledLook(bool e) { s.setEnabled(e); }
private:
    Ctx ctx; int rdId; std::vector<int> wrIds; juce::String name; juce::Slider s; juce::Label val; bool busy = false, drag = false; int lh = 14;
};
class Toggle : public juce::TextButton, public Refreshable {
public:
    Toggle(Ctx c, int rd, std::vector<int> wr, juce::String text, juce::String tip) : ctx(c), rdId(rd), wrIds(std::move(wr)) { setButtonText(text); setClickingTogglesState(false); setLookAndFeel(&look()); setTooltip(tip); onClick = [this] { const float nv = ctx.get(rdId) > 0.5f ? 0.f : 1.f; for (int id : wrIds) ctx.put(id, nv); refresh(); }; refresh(); }
    ~Toggle() override { setLookAndFeel(nullptr); }
    void refresh() override { const bool on = ctx.get(rdId) > 0.5f; if (getToggleState() != on) setToggleState(on, juce::dontSendNotification); }
private:
    Ctx ctx; int rdId; std::vector<int> wrIds;
};
class Choice : public juce::ComboBox, public Refreshable {
public:
    Choice(Ctx c, int rd, std::vector<int> wr, const juce::StringArray& items, int firstValue, juce::String tip) : ctx(c), rdId(rd), wrIds(std::move(wr)), first(firstValue) { setLookAndFeel(&look()); addItemList(items, 1); setTooltip(tip); setJustificationType(juce::Justification::centredLeft);
        onChange = [this] { if (!busy) for (int id : wrIds) ctx.put(id, (float) (getSelectedId() - 1 + first)); }; refresh(); }
    ~Choice() override { setLookAndFeel(nullptr); }
    void refresh() override { const int id = (int) std::lround(ctx.get(rdId)) - first + 1; if (getSelectedId() != id) { busy = true; setSelectedId(id, juce::dontSendNotification); busy = false; } }
private:
    Ctx ctx; int rdId; std::vector<int> wrIds; int first; bool busy = false;
};
// grupo de botoes exclusivos (roteamento, destino, ...): valor inteiro em um parametro
class Seg : public juce::Component, public Refreshable {
public:
    Seg(Ctx c, int rd, std::vector<int> wr, const juce::StringArray& items, int firstValue, juce::String tip) : ctx(c), rdId(rd), wrIds(std::move(wr)), first(firstValue) {
        for (int i = 0; i < items.size(); ++i) { auto b = std::make_unique<juce::TextButton>(items[i]); b->setLookAndFeel(&look()); b->setTooltip(tip + ": " + items[i]); b->onClick = [this, i] { for (int id : wrIds) ctx.put(id, (float) (i + first)); refresh(); }; addAndMakeVisible(*b); btn.push_back(std::move(b)); } refresh(); }
    ~Seg() override { for (auto& b : btn) b->setLookAndFeel(nullptr); }
    void resized() override { const int n = (int) btn.size(); const float w = (float) getWidth() / (float) n; for (int i = 0; i < n; ++i) btn[(size_t) i]->setBounds(juce::Rectangle<float>((float) i * w + 1.f, 0.f, w - 2.f, (float) getHeight()).toNearestInt()); }
    void refresh() override { const int v = (int) std::lround(ctx.get(rdId)) - first; for (size_t i = 0; i < btn.size(); ++i) { const bool on = (int) i == v; if (btn[i]->getToggleState() != on) btn[i]->setToggleState(on, juce::dontSendNotification); } }
private:
    Ctx ctx; int rdId; std::vector<int> wrIds; int first; std::vector<std::unique_ptr<juce::TextButton>> btn;
};
class HSlider : public juce::Slider, public Refreshable {
public:
    HSlider(Ctx c, int rd, juce::String tip) : ctx(c), rdId(rd) { const ParamDef& d = def(rd); setSliderStyle(juce::Slider::LinearHorizontal); setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); setLookAndFeel(&look()); setRange(d.lo, d.hi); setDoubleClickReturnValue(true, Params::defaults().get(rd)); setTooltip(tip);
        onValueChange = [this] { if (!busy) ctx.put(rdId, (float) getValue()); }; refresh(); }
    ~HSlider() override { setLookAndFeel(nullptr); }
    void refresh() override { const float v = ctx.get(rdId); if (!isMouseButtonDown() && std::fabs((float) getValue() - v) > 1e-5f) { busy = true; setValue(v, juce::dontSendNotification); busy = false; } }
private:
    Ctx ctx; int rdId; bool busy = false;
};
class Readout : public juce::Component, public Refreshable {   // texto que acompanha um slider/knob (valor formatado)
public:
    Readout(Ctx c, int rd) : ctx(c), rdId(rd) {} void refresh() override { const auto t = fmtValue(rdId, ctx.get(rdId)); if (t != txt) { txt = t; repaint(); } }
    void paint(juce::Graphics& g) override { g.setColour(juce::Colour(0xff0d0e10)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.f); g.setColour(col::edge); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 4.f, 1.f); g.setColour(col::orangeHi); g.setFont(juce::FontOptions((float) getHeight() * 0.55f)); g.drawText(txt, getLocalBounds(), juce::Justification::centred); }
private:
    Ctx ctx; int rdId; juce::String txt;
};
// medidor de nivel (valor lido do hospedeiro): dBFS de -60 a 0
class Meter : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit Meter(std::function<float()> f) : get(std::move(f)) { setTooltip("Peak level (dBFS)"); }
    void refresh() override { const float v = get(); const float db = v > 1e-6f ? 20.f * std::log10(v) : -90.f; const float n = std::max(0.f, std::min(1.f, (db + 60.f) / 60.f)); const float nn = std::max(n, level * 0.88f); if (std::fabs(nn - level) > 0.002f) { level = nn; repaint(); } }
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat(); g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(r, 3.f); const float w = r.getWidth() * level; juce::ColourGradient gr(col::green, r.getX(), 0, col::red, r.getRight(), 0, false); gr.addColour(0.7, juce::Colour(0xffe2c43b)); g.setGradientFill(gr); g.fillRoundedRectangle(r.withWidth(w).reduced(0, 2), 2.f); g.setColour(col::edge); g.drawRoundedRectangle(r.reduced(0.5f), 3.f, 1.f); }
private:
    std::function<float()> get; float level = 0;
    JUCE_DECLARE_NON_COPYABLE(Meter)
};
// rotulo simples
struct Label : juce::Component { juce::String t; float sz; juce::Colour c; juce::Justification j; Label(juce::String s, float size = 14.f, juce::Colour cc = col::dim, juce::Justification jj = juce::Justification::centred) : t(std::move(s)), sz(size), c(cc), j(jj) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics& g) override { g.setColour(c); g.setFont(juce::FontOptions(sz * (float) getHeight() / 22.f).withKerningFactor(0.05f)); g.drawText(t, getLocalBounds(), j); } };
} // namespace chronosui
