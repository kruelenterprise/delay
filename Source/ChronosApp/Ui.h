#pragma once
// CHRONOS DELAY - widgets e moldura da interface (JUCE, header-only). Cada controle le/escreve o ESTADO REAL pela Session (undo/redo, A/B); nenhum controle existe sem DSP por tras.
// Tooltips (balao) em todos os controles. Layout em coordenadas de referencia 1672 x 941, escalado.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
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
struct RecorderIface {   // gravador: implementado pelo hospedeiro; a MAIN o mostra obrigatoriamente quando existe
    virtual ~RecorderIface() = default;
    enum State { Idle, Rec, Play, Paused, Error };
    virtual State state() const = 0; virtual void record() = 0; virtual void stop() = 0; virtual void play() = 0; virtual void pause() = 0; virtual void rewind() = 0; virtual void forward() = 0;
    virtual void setLoop(bool) = 0; virtual bool loop() const = 0;
    virtual int source() const = 0; virtual void setSource(int) = 0;   // o gravador sempre grava DRY e WET juntos; source = o que TOCA: 0 DRY pelo delay (re-amp), 1 WET como gravado
    virtual bool tail() const = 0; virtual void setTail(bool) = 0;     // RECORD TAIL: ao parar, continua gravando alguns segundos para capturar o fim dos ecos
    virtual double positionSec() const = 0; virtual double lengthSec() const = 0; virtual std::vector<std::pair<float, float>> peaks() const = 0; virtual void seekFraction(double) = 0;
    virtual double loopA() const = 0; virtual double loopB() const = 0; virtual void setLoopAB(double a, double b) = 0; virtual std::string error() const = 0;
};
struct Host {
    virtual ~Host() = default;
    virtual Session& session() = 0; virtual Processor& proc() = 0;
    virtual bool bypassed() const { return false; } virtual void toggleBypass() {}
    virtual float meterIn() const { return 0.f; } virtual float meterOut() const { return 0.f; }
    virtual juce::Image logo() const { return {}; } virtual juce::Image clockArt() const { return {}; }
    virtual RecorderIface* recorder() { return nullptr; }
    virtual juce::Image skin(int /*tab 0..7*/) { return {}; }   // fundo (mockup) de cada aba; vazio = aparencia vetorial de reserva
    virtual juce::File dataDir() const { return {}; }
    virtual void applied() {}   // depois de qualquer mudanca na sessao (o hospedeiro grava nos atomics do pedal)
};
inline double nowSec() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

// ---- aparencia ----
struct Look : juce::LookAndFeel_V4 {
    Look() { setColour(juce::PopupMenu::backgroundColourId, col::panel); setColour(juce::PopupMenu::textColourId, col::text); setColour(juce::PopupMenu::highlightedBackgroundColourId, col::orange.darker(0.3f)); setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff0b0b0c)); setColour(juce::ComboBox::textColourId, col::text); setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff4a3524)); setColour(juce::ComboBox::arrowColourId, col::text); setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff15171a)); setColour(juce::TooltipWindow::textColourId, col::text); setColour(juce::TooltipWindow::outlineColourId, col::copper); }
    // botao de metal escovado (disco com brilho conico, aro de cobre), arco laranja de valor e ponteiro, como nos mockups
    static juce::Image& knobSprite(int d) {
        static std::map<int, juce::Image> cache; auto it = cache.find(d); if (it != cache.end()) return it->second;
        juce::Image im(juce::Image::ARGB, d, d, true); juce::Image::BitmapData bd(im, juce::Image::BitmapData::writeOnly); const float R = (float) d * 0.5f;
        for (int y = 0; y < d; ++y) for (int x = 0; x < d; ++x) {
            const float dx = (float) x + 0.5f - R, dy = (float) y + 0.5f - R, r = std::sqrt(dx * dx + dy * dy) / R; float a = 1.f - juce::jlimit(0.f, 1.f, (r - 0.985f) * R); if (a <= 0.f) continue;
            const float th = std::atan2(dy, dx); float br, rr, gg, bb;
            if (r > 0.86f) { const float t = (r - 0.86f) / 0.14f; br = 0.55f + 0.45f * (1.f - std::fabs(t - 0.4f) * 1.6f); rr = 0.72f * br; gg = 0.45f * br; bb = 0.22f * br; }
            else { const float k = 0.5f + 0.5f * std::cos(2.f * th - 0.9f); const float con = 0.30f + 0.62f * std::pow(k, 1.6f); const float bev = r > 0.78f ? 0.55f + 0.5f * (0.86f - r) / 0.08f : 1.f; br = con * bev; rr = br * 0.86f + 0.04f; gg = br * 0.78f + 0.03f; bb = br * 0.68f + 0.02f; }
            bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(juce::jlimit(0.f, 1.f, rr), juce::jlimit(0.f, 1.f, gg), juce::jlimit(0.f, 1.f, bb), a));
        }
        return cache[d] = im;
    }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override {
        const float D = (float) std::min(w, h), cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f, ang = a0 + pos * (a1 - a0); const bool on = s.isEnabled();
        const float disc = D * 0.72f, ra = D * 0.5f - 2.f;
        juce::Path tr; tr.addCentredArc(cx, cy, ra, ra, 0, a0, a1, true); g.setColour(juce::Colour(0xff1c1812)); g.strokePath(tr, juce::PathStrokeType(D * 0.035f + 1.f));
        juce::Path vl; vl.addCentredArc(cx, cy, ra, ra, 0, a0, ang, true); if (on) { g.setColour(col::orange.withAlpha(0.28f)); g.strokePath(vl, juce::PathStrokeType(D * 0.08f + 2.f)); } g.setColour(on ? col::orangeHi : col::dim); g.strokePath(vl, juce::PathStrokeType(D * 0.035f + 1.f));
        const int di = std::max(8, (int) std::lround(disc)); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.drawImage(knobSprite(di), juce::Rectangle<float>(cx - disc * 0.5f, cy - disc * 0.5f, disc, disc));
        juce::Path p; p.addRoundedRectangle(-1.8f, -disc * 0.46f, 3.6f, disc * 0.28f, 1.5f); g.setColour(on ? col::orangeHi : col::dim); g.fillPath(p, juce::AffineTransform::rotation(ang).translated(cx, cy));
    }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hot, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f); const bool on = b.getToggleState(); juce::ColourGradient gr(on ? col::orange.darker(0.55f) : juce::Colour(0xff26292e), 0, r.getY(), on ? col::orange.darker(0.85f) : juce::Colour(0xff17191c), 0, r.getBottom(), false);
        g.setGradientFill(gr); g.fillRoundedRectangle(r, 5.f); g.setColour(on ? col::orange : (hot ? col::copper : col::edge)); g.drawRoundedRectangle(r, 5.f, on ? 1.6f : 1.f); if (down) { g.setColour(juce::Colours::white.withAlpha(0.08f)); g.fillRoundedRectangle(r, 5.f); } }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override { g.setColour(b.isEnabled() ? (b.getToggleState() ? col::orangeHi : col::text) : col::dim); g.setFont(juce::FontOptions((float) b.getHeight() * (b.getProperties().getWithDefault("big", false) ? 0.62f : (float) b.getProperties().getWithDefault("fs", 0.42f)))); g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred); }
    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, const juce::Slider::SliderStyle, juce::Slider&) override {
        const float cy = (float) y + (float) h * 0.5f; g.setColour(juce::Colour(0xff2a2d31)); g.fillRoundedRectangle((float) x, cy - 3.f, (float) w, 6.f, 3.f); g.setColour(col::orange); g.fillRoundedRectangle((float) x, cy - 3.f, pos - (float) x, 6.f, 3.f);
        juce::ColourGradient gr(juce::Colour(0xff8a8174), pos, cy - 9.f, juce::Colour(0xff2b2825), pos, cy + 9.f, false); g.setGradientFill(gr); g.fillRoundedRectangle(pos - 6.f, cy - 10.f, 12.f, 20.f, 3.f); g.setColour(col::orangeHi); g.drawLine(pos, cy - 8.f, pos, cy + 8.f, 1.5f); }
    juce::Font getComboBoxFont(juce::ComboBox& c) override { return juce::Font(juce::FontOptions((float) c.getHeight() * 0.56f)); }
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
    void resized() override { auto b = getLocalBounds(); lh = valFrac > 0.f ? std::max(8, (int) std::lround((float) b.getHeight() * valFrac)) : std::max(10, std::min(b.getHeight() / 6, b.getWidth() / 5)); val.setFont(juce::FontOptions((float) lh * (valFrac > 0.f ? 0.78f : 0.95f))); val.setVisible(showValue); if (showValue) { vb = b.removeFromBottom(lh + 2); val.setBounds(vb.reduced(2, 0)); } if (showName) b.removeFromTop(lh); s.setBounds(b); }
    void paint(juce::Graphics& g) override { if (showValue && valFrac > 0.f) { g.setColour(juce::Colour(0xff0b0b0c)); g.fillRoundedRectangle(vb.toFloat().reduced(1.f), 5.f); g.setColour(juce::Colour(0xff4a3524)); g.drawRoundedRectangle(vb.toFloat().reduced(1.5f), 5.f, 1.f); } if (!showName) return; g.setColour(col::dim); g.setFont(juce::FontOptions((float) lh * 0.78f).withKerningFactor(0.03f)); g.drawText(name, getLocalBounds().removeFromTop(lh), juce::Justification::centred, false); }
    void refresh() override { const float v = ctx.get(rdId); if (!drag && std::fabs((float) s.getValue() - v) > 1e-5f) { busy = true; s.setValue(v, juce::dontSendNotification); busy = false; } if (!val.isBeingEdited()) val.setText(fmt ? fmt(v) : fmtValue(rdId, v), juce::dontSendNotification); }
    bool showName = true, showValue = true, noValue = false; float valFrac = 0.f, vf = 0.f; std::function<juce::String(float)> fmt;   // fmt: texto alternativo do valor (ex.: tempo em sync)
    void setEnabledLook(bool e) { s.setEnabled(e); }
private:
    Ctx ctx; int rdId; std::vector<int> wrIds; juce::String name; juce::Slider s; juce::Label val; bool busy = false, drag = false; int lh = 14; juce::Rectangle<int> vb;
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
        for (int i = 0; i < items.size(); ++i) { auto b = std::make_unique<juce::TextButton>(items[i]); b->setLookAndFeel(&look()); b->getProperties().set("fs", 0.5f); b->setTooltip(tip + ": " + items[i]); b->onClick = [this, i] { for (int id : wrIds) ctx.put(id, (float) (i + first)); refresh(); }; addAndMakeVisible(*b); btn.push_back(std::move(b)); } refresh(); }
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
struct Label : juce::Component, juce::SettableTooltipClient { juce::String t; float sz; juce::Colour c; juce::Justification j; bool box = false; Label(juce::String s, float size = 14.f, juce::Colour cc = col::dim, juce::Justification jj = juce::Justification::centred) : t(std::move(s)), sz(size), c(cc), j(jj) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics& g) override { if (box) { auto r = getLocalBounds().toFloat().reduced(1.f); g.setColour(juce::Colour(0xff1b1c1f)); g.fillRoundedRectangle(r, 7.f); g.setColour(juce::Colour(0xff6a4a30)); g.drawRoundedRectangle(r, 7.f, 1.3f); } g.setColour(c); g.setFont(juce::FontOptions(sz * (float) getHeight() / 22.f).withKerningFactor(0.05f)); g.drawText(t, getLocalBounds(), j); } };

// ---- controles para telas com arte pronta (mockup): areas de clique transparentes + realce de estado ----
// Plain: so o clique (flash ao apertar). Glow: se ligado, aro/brilho na cor. DimOff: a arte ja mostra o botao aceso; desligado escurece.
class HitButton : public juce::Button, public Refreshable {
public:
    enum Mode { Plain, Glow, DimOff };
    HitButton(juce::String tip, Mode m = Plain, std::function<bool()> on = {}, juce::Colour c = col::orangeHi) : juce::Button({}), mode(m), isOn(std::move(on)), colour(c) { setTooltip(tip); }
    void refresh() override { const bool v = isOn ? isOn() : false; if (v != state) { state = v; repaint(); } }
    juce::String vecText; bool vector = false, drawBox = false; float fontScale = 0.46f;   // drawBox: desenha caixa tambem sobre a arte (botoes que nao existem na arte)   // sem arte: botao desenhado
    bool toggles() const { return mode != Plain; }   // botao com estado (liga/desliga)
    juce::String overText; juce::Colour overFill;   // com texto no estado ligado (ex.: PANIC -> RESUME)
private:
    void paintButton(juce::Graphics& g, bool over, bool down) override {
        auto r = getLocalBounds().toFloat().reduced(1.f); const float cr = std::min(12.f, r.getHeight() * 0.25f);
        if (vector) { g.setColour(state ? colour.darker(0.6f) : juce::Colour(0xff1f2226)); g.fillRoundedRectangle(r, cr); g.setColour(state ? colour : col::copper); g.drawRoundedRectangle(r, cr, 1.4f); g.setColour(state ? col::orangeHi : col::text); g.setFont(juce::FontOptions(r.getHeight() * 0.38f)); g.drawText(vecText, getLocalBounds(), juce::Justification::centred); return; }
        if (!isEnabled()) { g.setColour(juce::Colour(0xff0d0d0e).withAlpha(0.5f)); g.fillRoundedRectangle(r, cr); }
        if (drawBox) { g.setColour(juce::Colour(0xff1b1c1f)); g.fillRoundedRectangle(r, cr); g.setColour(col::copper); g.drawRoundedRectangle(r, cr, 1.3f); g.setColour(col::orangeHi); g.setFont(juce::FontOptions(r.getHeight() * fontScale)); g.drawText(vecText, getLocalBounds(), juce::Justification::centred); }
        if (mode == DimOff && !state) { g.setColour(juce::Colour(0xff0d0d0e).withAlpha(0.62f)); g.fillRoundedRectangle(r, cr); }
        if (mode == Glow && state) { g.setColour(colour.withAlpha(0.18f)); g.fillRoundedRectangle(r, cr); g.setColour(colour); g.drawRoundedRectangle(r, cr, 2.4f); }
        if (overText.isNotEmpty() && state) { g.setColour(overFill); g.fillRoundedRectangle(r, cr); g.setColour(col::text); g.setFont(juce::FontOptions(r.getHeight() * 0.36f)); g.drawText(overText, getLocalBounds(), juce::Justification::centred); }
        if (down) { g.setColour(juce::Colours::white.withAlpha(0.16f)); g.fillRoundedRectangle(r, cr); } else if (over) { g.setColour(juce::Colours::white.withAlpha(0.06f)); g.fillRoundedRectangle(r, cr); }
    }
    Mode mode; std::function<bool()> isOn; juce::Colour colour; bool state = false;
};
// botao de ligar (icone de energia) ligado a um parametro: laranja/ciano quando ligado, apagado quando desligado
class PowerButton : public juce::Button, public Refreshable {
public:
    PowerButton(Ctx c, int rd, juce::Colour cc, juce::String tip) : juce::Button({}), ctx(c), rdId(rd), colour(cc) { setTooltip(tip); onClick = [this] { ctx.put(rdId, ctx.get(rdId) > 0.5f ? 0.f : 1.f); refresh(); }; refresh(); }
    void refresh() override { const bool v = ctx.get(rdId) > 0.5f; if (v != on) { on = v; repaint(); } }
private:
    void paintButton(juce::Graphics& g, bool over, bool) override {
        auto r = getLocalBounds().toFloat().reduced(3.f); const float c = std::min(r.getWidth(), r.getHeight()) * 0.5f, cx = r.getCentreX(), cy = r.getCentreY(); const auto cc = on ? colour : juce::Colour(0xff5a554e);
        if (on) { g.setColour(colour.withAlpha(0.22f)); g.fillEllipse(cx - c * 1.15f, cy - c * 1.15f, c * 2.3f, c * 2.3f); }
        juce::Path p; p.addCentredArc(cx, cy, c * 0.72f, c * 0.72f, 0, 0.62f, juce::MathConstants<float>::twoPi - 0.62f, true); p.startNewSubPath(cx, cy - c * 0.84f); p.lineTo(cx, cy - c * 0.12f);
        g.setColour(cc); g.strokePath(p, juce::PathStrokeType(c * 0.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); if (over) { g.setColour(juce::Colours::white.withAlpha(0.08f)); g.fillEllipse(r); } }
    Ctx ctx; int rdId; juce::Colour colour; bool on = false;
};
// interruptor tipo pilula (RECORD TAIL e afins)
class Pill : public juce::Button, public Refreshable {
public:
    Pill(std::function<bool()> get, std::function<void(bool)> set, juce::String tip) : juce::Button({}), g_(std::move(get)), s_(std::move(set)) { setTooltip(tip); onClick = [this] { s_(!g_()); refresh(); repaint(); }; refresh(); }
    void refresh() override { const bool v = g_(); if (v != on) { on = v; repaint(); } }
private:
    void paintButton(juce::Graphics& g, bool, bool) override {
        auto r = getLocalBounds().toFloat().reduced(1.f); g.setColour(on ? col::orange.darker(0.5f) : juce::Colour(0xff1b1c1f)); g.fillRoundedRectangle(r, r.getHeight() * 0.5f); g.setColour(on ? col::orangeHi : col::copper.darker(0.4f)); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.8f);
        const float d = r.getHeight() * 0.62f; g.setColour(on ? col::orangeHi : juce::Colour(0xff6a655d)); g.fillEllipse(on ? r.getRight() - d - r.getHeight() * 0.19f : r.getX() + r.getHeight() * 0.19f, r.getCentreY() - d * 0.5f, d, d); }
    std::function<bool()> g_; std::function<void(bool)> s_; bool on = false;
};
// grupo exclusivo ligado a funcoes (estado fora dos parametros, ex.: fonte do gravador)
class FnSeg : public juce::Component, public Refreshable {
public:
    FnSeg(const juce::StringArray& items, std::function<int()> get, std::function<void(int)> set, juce::String tip) : g_(std::move(get)), s_(std::move(set)) {
        for (int i = 0; i < items.size(); ++i) { auto b = std::make_unique<juce::TextButton>(items[i]); b->setLookAndFeel(&look()); b->getProperties().set("fs", 0.5f); b->setTooltip(tip + ": " + items[i]); b->onClick = [this, i] { s_(i); refresh(); }; addAndMakeVisible(*b); btn.push_back(std::move(b)); } refresh(); }
    ~FnSeg() override { for (auto& b : btn) b->setLookAndFeel(nullptr); }
    void resized() override { const int n = (int) btn.size(); const float w = (float) getWidth() / (float) n; for (int i = 0; i < n; ++i) btn[(size_t) i]->setBounds(juce::Rectangle<float>((float) i * w + 1.f, 0.f, w - 2.f, (float) getHeight()).toNearestInt()); }
    void refresh() override { const int v = g_(); for (size_t i = 0; i < btn.size(); ++i) { const bool on = (int) i == v; if (btn[i]->getToggleState() != on) btn[i]->setToggleState(on, juce::dontSendNotification); } }
private:
    std::function<int()> g_; std::function<void(int)> s_; std::vector<std::unique_ptr<juce::TextButton>> btn;
};
} // namespace chronosui
