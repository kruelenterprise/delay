#pragma once
// CHRONOS DELAY - janela principal: cabecalho (preset, undo/redo, A/B, copiar/colar, bypass), abas, barra lateral (valvula + relogio), rodape (entrada/saida) e as 8 telas.
#include "Ui.h"
#include "../Chronos/TempoClock.h"
namespace chronosui {

// ---- base de uma tela: filhos posicionados em coordenadas de referencia (1672 x 941) ----
// ---- brilho da valvula desenhado sobre a arte: escurece quando o drive e baixo (valor real), acende com o drive ----
struct TubeGlow : juce::Component, Refreshable { Ctx ctx; float glow = -1; explicit TubeGlow(Ctx c) : ctx(c) { setInterceptsMouseClicks(false, false); }
    void refresh() override { const float v = ctx.get(gDrive) * 0.01f; if (std::fabs(v - glow) > 0.004f) { glow = v; repaint(); } }
    void paint(juce::Graphics& g) override { const float cx = getWidth() * 0.5f, cy = getHeight() * 0.52f, rr = getWidth() * 0.62f; const float g0 = std::max(0.f, glow);
        juce::ColourGradient dim(juce::Colour(0xff050403).withAlpha((1.f - g0) * 0.62f), cx, cy, juce::Colour(0xff050403).withAlpha(0.f), cx + rr, cy, true); g.setGradientFill(dim); g.fillEllipse(cx - rr, cy - rr, rr * 2, rr * 2);
        juce::ColourGradient hot(juce::Colour(0xffffb050).withAlpha(g0 * 0.28f), cx, cy, juce::Colour(0xffff7a1a).withAlpha(0.f), cx + rr * 0.8f, cy, true); g.setGradientFill(hot); g.fillEllipse(cx - rr, cy - rr, rr * 2, rr * 2); } };

class Screen : public juce::Component {
public:
    explicit Screen(Host& h, int tab = -1) : host(h), ctx{ h }, tabIdx(tab) {}
    void resized() override { k = (float) getWidth() / 1672.f; for (auto& it : items) it.c->setBounds(juce::Rectangle<float>(it.r.getX() * k, it.r.getY() * k, it.r.getWidth() * k, it.r.getHeight() * k).toNearestInt()); }
    void refreshAll() { ensureSkin(); for (auto* r : refs) r->refresh(); for (auto& f : extra) f(); }
    template <class T, class... A> T* put(float x, float y, float w, float h, A&&... a) { auto p = std::make_unique<T>(std::forward<A>(a)...); T* raw = p.get(); addAndMakeVisible(*raw); items.push_back({ raw, { x, y, w, h } }); if (auto* r = dynamic_cast<Refreshable*>(raw)) refs.push_back(r); owned.push_back(std::move(p)); return raw; }
    Knob* knob(float x, float y, float w, float h, int rd, std::vector<int> wr, const juce::String& name, const juce::String& tip) { return put<Knob>(x, y, w, h, ctx, rd, std::move(wr), name, tip); }
    Knob* knobA(float x, float y, float w, float h, int eng, int p, const juce::String& name, const juce::String& tip) { return knob(x, y, w, h, engId(eng, p), { engId(eng, p) }, name, tip); }
    Knob* knobBoth(float x, float y, float w, float h, int p, const juce::String& name, const juce::String& tip) { return knob(x, y, w, h, engId(0, p), { engId(0, p), engId(1, p) }, name, tip); }
    Toggle* toggle(float x, float y, float w, float h, int rd, std::vector<int> wr, const juce::String& text, const juce::String& tip) { return put<Toggle>(x, y, w, h, ctx, rd, std::move(wr), text, tip); }
    Label* label(float x, float y, float w, float h, const juce::String& t, float sz = 14.f, juce::Colour c = col::dim, juce::Justification j = juce::Justification::centred) { auto* l = put<Label>(x, y, w, h, t, sz, c, j); vecOnly.push_back(l); return l; }
    // ---- arte pronta (mockup) ----
    // cover: area da arte onde um controle vivo substitui o desenhado; a cor vem de amostras da propria imagem (interpolacao bilinear dos 4 cantos)
    void cover(float x, float y, float w, float h, bool topOnly = false) { covers.push_back({ x, y, w, h }); cimg.emplace_back(); coverTop.push_back(topOnly); coverRef.push_back({ -1, -1 }); }
    void coverFlat(float x, float y, float w, float h, float rx, float ry) { cover(x, y, w, h); coverRef.back() = { rx, ry }; }   // cor unica amostrada num ponto limpo da arte
    // knob sobre a arte: cobre o botao e o valor desenhados; o nome fica na arte. valFrac = fracao da altura usada pela caixa do valor (0 = sem valor)
    Knob* knobS(float x, float y, float w, float h, float valFrac, int rd, std::vector<int> wr, const juce::String& name, const juce::String& tip, float pad = 4.f, bool topOnly = false) {
        auto* kn = put<Knob>(x, y, w, h, ctx, rd, std::move(wr), name, tip); kn->vf = valFrac; skinKnobs.push_back(kn); cover(x - pad, y, w + 2.f * pad, h, topOnly); return kn; }
    // knob por centro: cx,cy = centro do botao na arte; vy = centro vertical da caixa do valor (ambos na arte); cover cobre botao + valor
    Knob* knobC(float cx, float cy, float vy, int rd, std::vector<int> wr, const juce::String& name, const juce::String& tip, float w = 92.f) {
        const float top = cy - 37.f, h = vy - cy + 53.f; auto* kn = knobS(cx - w * 0.5f, top, w, h, 30.f / h, rd, std::move(wr), name, tip, 6.f); covers.back() = covers.back().withTop(std::max(top, cy - 31.f)); return kn; }
    // rodape de entrada/saida (mesmos controles em todas as abas; so a posicao muda com a arte)
    void footerIO(float ix, float iy, float ivx, float ivy, float imx, float imy, float imw, float ox, float oy, float ovx, float ovy, float omx, float omy, float omw) {
        auto* ki = knobS(ix - 25, iy - 25, 50, 50, 0.f, gInTrim, { gInTrim }, "", "Input trim (-24 to +24 dB)", 2.f, true); ki->noValue = true; cover(ivx - 3, ivy - 3, 76, 31); put<Readout>(ivx, ivy, 70, 25, ctx, gInTrim); cover(imx - 6, imy - 4, imw + 12, 32); put<Meter>(imx, imy, imw, 24, [this] { return host.meterIn(); });
        auto* ko = knobS(ox - 25, oy - 25, 50, 50, 0.f, gOutTrim, { gOutTrim }, "", "Output trim (-24 to +24 dB)", 2.f, true); ko->noValue = true; cover(ovx - 3, ovy - 3, 76, 31); put<Readout>(ovx, ovy, 70, 25, ctx, gOutTrim); cover(omx - 6, omy - 4, omw + 12, 32); put<Meter>(omx, omy, omw, 24, [this] { return host.meterOut(); }); }
    void sideTube(float x, float y, float w, float h) { skinOnly.push_back(put<TubeGlow>(x, y, w, h, ctx)); }
    HitButton* hit(float x, float y, float w, float h, const juce::String& tip, std::function<void()> f, HitButton::Mode m = HitButton::Plain, std::function<bool()> on = {}, juce::Colour c = col::orangeHi, const juce::String& vtext = {}) {
        auto* b = put<HitButton>(x, y, w, h, tip, m, std::move(on), c); b->onClick = std::move(f); b->vecText = vtext; hitBtns.push_back(b); return b; }
    void paint(juce::Graphics& g) override {
        ensureSkin(); g.saveState(); g.addTransform(juce::AffineTransform::scale(k));
        if (skin.isValid()) { g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.drawImage(skin, 0.f, 0.f, 1672.f, 941.f, 0, 0, skin.getWidth(), skin.getHeight()); drawCovers(g); } else paintRef(g);
        if (debugSkin()) { g.setColour(juce::Colours::cyan.withAlpha(0.8f)); for (auto& c : covers) g.drawRect(c, 1.f); g.setColour(juce::Colours::magenta.withAlpha(0.9f)); for (auto& it : items) if (it.c->isVisible()) g.drawRect(it.r, 1.f); }
        g.restoreState(); }
    virtual void paintRef(juce::Graphics&) {}
    bool skinned() const { return skin.isValid(); }
    float k = 1.f;
protected:
    static bool debugSkin() { static const bool d = std::getenv("CHRONOS_SKIN_DEBUG") != nullptr; return d; }
    void ensureSkin() {
        if (skinInit) return; skinInit = true; if (tabIdx >= 0) skin = host.skin(tabIdx); const bool sk = skin.isValid();
        for (auto* c : vecOnly) c->setVisible(!sk); for (auto* c : skinOnly) c->setVisible(sk);
        for (auto* kn : skinKnobs) { kn->showName = !sk; kn->valFrac = sk ? kn->vf : 0.f; kn->showValue = !(sk && kn->vf <= 0.f && kn->noValue); kn->resized(); kn->repaint(); }
        for (auto* b : hitBtns) b->vector = !sk; }
    juce::Colour sample1(float x, float y) const {   // media 5x5 em coordenadas de referencia
        const float sx = (float) skin.getWidth() / 1672.f, sy = (float) skin.getHeight() / 941.f; const int cx = juce::jlimit(2, skin.getWidth() - 3, (int) (x * sx)), cy = juce::jlimit(2, skin.getHeight() - 3, (int) (y * sy)); float r = 0, gg = 0, b = 0;
        for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) { auto c = skin.getPixelAt(cx + i, cy + j); r += c.getFloatRed(); gg += c.getFloatGreen(); b += c.getFloatBlue(); } return juce::Colour::fromFloatRGBA(r / 25.f, gg / 25.f, b / 25.f, 1.f); }
    // canto: o mais escuro entre varios afastamentos para fora (bordas, brilhos e outros controles da arte sao mais claros que o fundo do painel)
    juce::Colour sample(float x, float y, float dx, float dy) const { juce::Colour best = sample1(x + dx * 4, y + dy * 4); for (float o : { 4.f, 8.f, 12.f, 16.f, 20.f }) for (int d = 0; d < 3; ++d) { auto c = sample1(x + (d == 1 ? 0.f : dx) * o, y + (d == 2 ? 0.f : dy) * o); if (c.getPerceivedBrightness() < best.getPerceivedBrightness()) best = c; } return best; }
    void drawCovers(juce::Graphics& g) {
        for (size_t i = 0; i < covers.size(); ++i) { const R c = covers[i]; if (!cimg[i].isValid()) { juce::Image im(juce::Image::RGB, 16, 16, false); const bool tp = coverTop[i]; const bool fl = coverRef[i].first >= 0; const auto fc = fl ? sample1(coverRef[i].first, coverRef[i].second) : juce::Colour(); const auto c00 = sample(c.getX(), c.getY(), -1, -1), c10 = sample(c.getRight(), c.getY(), 1, -1), c01 = tp ? c00 : sample(c.getX(), c.getBottom(), -1, 1), c11 = tp ? c10 : sample(c.getRight(), c.getBottom(), 1, 1); (void) fc;
                for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) { const float fx = (float) x / 15.f, fy = (float) y / 15.f; im.setPixelAt(x, y, fl ? fc : c00.interpolatedWith(c10, fx).interpolatedWith(c01.interpolatedWith(c11, fx), fy)); } cimg[i] = im; }
            g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality); g.drawImage(cimg[i], c); } }
    Host& host; Ctx ctx; int tabIdx; juce::Image skin; bool skinInit = false; std::vector<R> covers; std::vector<bool> coverTop; std::vector<std::pair<float, float>> coverRef; std::vector<juce::Image> cimg; std::vector<juce::Component*> vecOnly, skinOnly; std::vector<Knob*> skinKnobs; std::vector<HitButton*> hitBtns;
    struct Item { juce::Component* c; R r; }; std::vector<Item> items; std::vector<std::unique_ptr<juce::Component>> owned; std::vector<Refreshable*> refs; std::vector<std::function<void()>> extra;
};

// valvula desenhada (brilho = drive real) e relogio (arte do hospedeiro, se houver)
struct TubeView : juce::Component, juce::SettableTooltipClient, Refreshable { Ctx ctx; float glow = 0; explicit TubeView(Ctx c) : ctx(c) { setTooltip("Valve stage: glow follows the real drive amount"); }
    void refresh() override { const float v = ctx.get(gDrive) * 0.01f; if (std::fabs(v - glow) > 0.004f) { glow = v; repaint(); } }
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat().reduced(4); panelBox(g, getLocalBounds().toFloat().reduced(1)); const float cx = r.getCentreX(), w = r.getWidth() * 0.5f; juce::Path t; t.addRoundedRectangle(cx - w * 0.5f, r.getY() + r.getHeight() * 0.08f, w, r.getHeight() * 0.8f, w * 0.5f); g.setColour(juce::Colour(0xff0a0b0c)); g.fillPath(t);
        juce::ColourGradient gr(juce::Colour(0xffffd28a).withAlpha(0.35f + 0.65f * glow), cx, r.getCentreY(), juce::Colour(0xff7a2b08).withAlpha(0.2f + 0.5f * glow), cx, r.getY(), true); g.setGradientFill(gr); g.fillPath(t);
        g.setColour(col::copper); g.strokePath(t, juce::PathStrokeType(2.f)); g.setColour(juce::Colour(0xfff7b04a).withAlpha(0.4f + 0.6f * glow)); g.fillRoundedRectangle(cx - 3, r.getCentreY() - r.getHeight() * 0.22f, 6, r.getHeight() * 0.38f, 3.f);
        g.setColour(juce::Colour(0xff2a2420)); g.fillRoundedRectangle(cx - w * 0.6f, r.getBottom() - r.getHeight() * 0.14f, w * 1.2f, r.getHeight() * 0.12f, 5.f); } };
struct ClockView : juce::Component { Host& h; explicit ClockView(Host& hh) : h(hh) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics& g) override { auto im = h.clockArt(); if (im.isValid()) { g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.drawImage(im, getLocalBounds().toFloat(), juce::RectanglePlacement::centred); return; }
        auto r = getLocalBounds().toFloat().reduced(6); const float c = std::min(r.getWidth(), r.getHeight()) * 0.5f; g.setColour(col::copper); g.drawEllipse(r.getCentreX() - c, r.getCentreY() - c, 2 * c, 2 * c, 3.f); g.setColour(col::orange); juce::Path p; p.addTriangle(r.getCentreX() - c * 0.4f, r.getCentreY() - c * 0.6f, r.getCentreX() + c * 0.4f, r.getCentreY() - c * 0.6f, r.getCentreX(), r.getCentreY()); p.addTriangle(r.getCentreX() - c * 0.4f, r.getCentreY() + c * 0.6f, r.getCentreX() + c * 0.4f, r.getCentreY() + c * 0.6f, r.getCentreX(), r.getCentreY()); g.fillPath(p); } };

// ---- grafico: linha do tempo dos ecos (MODELO calculado do estado atual: repeticoes por feedback + taps programados) ----
class EchoTimeline : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit EchoTimeline(Ctx c) : ctx(c) { setTooltip("Echo timeline: computed from the current settings (feedback repeats of each engine and the programmed taps). It is a model, not a recording."); }
    void refresh() override { uint64_t h = 1469598103934665603ull; const auto& s = ctx.s().cur(); for (int e = 0; e < 2; ++e) for (int p : { eOn, eTime, eFb, eSync, eSub, eMode, eLevel }) { float v = s.p.get(engId(e, p)); uint32_t u; std::memcpy(&u, &v, 4); h = (h ^ u) * 1099511628211ull; }
        for (int p : { gBpm, gBlend, gTapsOn, gSeqOn, gEucOn, gRouting }) { float v = s.p.get(p); uint32_t u; std::memcpy(&u, &v, 4); h = (h ^ u) * 1099511628211ull; } for (auto& t : s.ex.designer.t) { uint32_t u; std::memcpy(&u, &t.offsetMs, 4); h = (h ^ u) * 1099511628211ull; h ^= (uint64_t) t.on; }
        if (h != last) { last = h; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); const auto& s = ctx.s().cur(); const double bpm = s.p.get(gBpm); const float lo = -36.f; const float x0 = r.getX() + 52, w = r.getWidth() - 64, y0 = r.getY() + 8, hh = r.getHeight() - 34; float maxMs = 3750.f;
        g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(r, 4.f);
        for (int d = 0; d <= 6; ++d) { const float y = y0 + hh * (float) d / 6.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, x0, x0 + w); g.setColour(col::dim); g.setFont(juce::FontOptions(13.f)); g.drawText(juce::String(-6 * d) + (d == 0 ? " dB" : ""), (int) r.getX() + 2, (int) y - 7, 46, 14, juce::Justification::centredRight); }
        for (int i = 0; i <= 10; ++i) { const float x = x0 + w * (float) i / 10.f; g.setColour(juce::Colour(0xff1c1e21)); g.drawVerticalLine((int) x, y0, y0 + hh); g.setColour(col::dim); g.setFont(juce::FontOptions(13.f)); const float t = maxMs * (float) i / 10.f; g.drawText(t >= 1000.f ? juce::String(t / 1000.f, 2) + " s" : juce::String((int) t) + " ms", (int) std::min(x - 30, r.getRight() - 56), (int) (y0 + hh + 4), 60, 14, juce::Justification::centred); }
        auto stem = [&](double ms, float db, juce::Colour c) { if (ms > (double) maxMs || ms < 0) return; const float x = x0 + w * (float) (ms / (double) maxMs), y = y0 + hh * std::min(1.f, std::max(0.f, -db / -lo)); g.setColour(c.withAlpha(0.85f)); g.drawLine(x, y0 + hh, x, y, 2.f); g.setColour(c); g.fillEllipse(x - 3.5f, y - 3.5f, 7.f, 7.f); };
        for (int e = 0; e < 2; ++e) { if (s.p.get(engId(e, eOn)) < 0.5f) continue; const int mode = (int) std::lround(s.p.get(engId(e, eMode))); if (mode >= 17 && mode <= 20) continue; double t = s.p.get(engId(e, eTime)); if (s.p.get(engId(e, eSync)) > 0.5f) t = subdivisionMs(bpm, (int) std::lround(s.p.get(engId(e, eSub))), kMaxDelayMs).ms;
            const float fb = std::fabs(s.p.get(engId(e, eFb))) * 0.01f; const float lv = s.p.get(engId(e, eLevel)) * 0.01f; for (int n = 1; n < 64; ++n) { const float lin = lv * std::pow(std::max(fb, 1e-4f), (float) (n - 1)); const float db = 20.f * std::log10(std::max(lin, 1e-5f)); if (db < lo) break; stem(t * n + (e ? 0 : 0), db, e == 0 ? col::orange : col::cyan); } }
        if (s.p.get(gTapsOn) > 0.5f) for (auto& t : s.ex.designer.t) if (t.on && !t.mute) stem(t.offsetMs, t.gainDb, t.engine ? col::cyan : col::orangeHi);
    }
private: Ctx ctx; uint64_t last = 0; };




// ---- gravador (obrigatorio na MAIN): onda com marcadores A/B, tempo e transporte sobre o gravador compartilhado do hospedeiro ----
class RecWave : public juce::Component, public juce::SettableTooltipClient, public Refreshable {
public:
    explicit RecWave(Host& h) : host(h) { setTooltip("Take waveform. Click to seek. Drag the A/B markers to set the loop region (minimum 100 ms). Right-click: set A / set B / clear"); }
    void refresh() override { auto* r = host.recorder(); if (!r) return; const double pos = r->positionSec(), len = r->lengthSec(); const auto st = r->state(); const double a = r->loopA(), b = r->loopB(); if (std::fabs(pos - lp) > 0.02 || std::fabs(len - ll) > 0.02 || st != ls || a != la || b != lb) { lp = pos; ll = len; ls = st; la = a; lb = b; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto w = getLocalBounds().toFloat(); auto* rc = host.recorder(); g.setColour(juce::Colour(0xff0b0b0c)); g.fillRoundedRectangle(w, 6.f); g.setColour(juce::Colour(0xff5a3b22)); g.drawRoundedRectangle(w.reduced(0.5f), 6.f, 1.2f);
        if (!rc) { g.setColour(col::dim); g.setFont(juce::FontOptions(w.getHeight() * 0.18f)); g.drawText("Recorder not available in this host", w, juce::Justification::centred); return; }
        const auto pk = rc->peaks(); const double len = rc->lengthSec(); const float cy = w.getCentreY(), hh = w.getHeight() * 0.40f;
        if (!pk.empty()) { juce::Path p; for (size_t i = 0; i < pk.size(); ++i) { const float x = w.getX() + 4 + (w.getWidth() - 8) * (float) i / (float) pk.size(); const float top = std::max(0.f, pk[i].second), bot = std::max(0.f, -pk[i].first); p.addRectangle(x, cy - hh * top, std::max(1.2f, (w.getWidth() - 8) / (float) pk.size()), std::max(1.5f, hh * (top + bot))); } g.setColour(col::orange); g.fillPath(p); }
        else { g.setColour(col::dim); g.setFont(juce::FontOptions(w.getHeight() * 0.16f)); g.drawText(rc->state() == RecorderIface::Rec ? "RECORDING..." : (rc->error().empty() ? "No take yet - press REC" : juce::String(rc->error())), w, juce::Justification::centred); }
        if (len > 0) { auto X = [&](double t) { return w.getX() + 4 + (w.getWidth() - 8) * (float) (t / len); }; const float x = X(rc->positionSec()); g.setColour(juce::Colours::white.withAlpha(0.85f)); g.fillRect(x - 1.f, w.getY() + 2, 2.f, w.getHeight() - 4);
            const double a = rc->loopA(), b = rc->loopB(); if (b > a) { g.setColour(col::orangeHi.withAlpha(0.10f)); g.fillRect(X(a), w.getY() + 2, X(b) - X(a), w.getHeight() - 4); for (int i = 0; i < 2; ++i) { const double t = i ? b : a; const float xx = X(t); g.setColour(col::orangeHi); g.fillRect(xx - 1.f, w.getY() + 2, 2.f, w.getHeight() - 4); R tag(xx - 11, w.getY() - 1, 22, 20); g.fillRoundedRectangle(tag, 4.f); g.setColour(juce::Colour(0xff1a1008)); g.setFont(juce::FontOptions(15.f).withStyle("Bold")); g.drawText(i ? "B" : "A", tag, juce::Justification::centred); } } }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        auto* rc = host.recorder(); if (!rc || rc->lengthSec() <= 0) return; const double t = timeAt(e.position.x);
        if (e.mods.isPopupMenu()) { juce::PopupMenu m; m.setLookAndFeel(&look()); m.addItem(1, "Set A here"); m.addItem(2, "Set B here"); m.addItem(3, "Clear A-B loop"); m.showMenuAsync({}, [this, t](int r) { auto* c = host.recorder(); if (!c) return; const double len = c->lengthSec(); double a = c->loopA(), b = c->loopB(); const bool has = b > a; if (r == 1) c->setLoopAB(t, has && b > t + 0.1 ? b : std::min(len, t + 2.0)); else if (r == 2) c->setLoopAB(has && a < t - 0.1 ? a : std::max(0.0, t - 2.0), t); else if (r == 3) c->setLoopAB(0, 0); }); return; }
        drag = 0; const double a = rc->loopA(), b = rc->loopB(); if (b > a) { const float xa = xOf(a), xb = xOf(b); if (std::fabs(e.position.x - xa) < 9) drag = 1; else if (std::fabs(e.position.x - xb) < 9) drag = 2; }
        if (!drag) rc->seekFraction(t / rc->lengthSec()); }
    void mouseDrag(const juce::MouseEvent& e) override { auto* rc = host.recorder(); if (!rc || !drag) return; const double t = timeAt(e.position.x); double a = rc->loopA(), b = rc->loopB(); if (drag == 1) a = std::min(t, b - 0.1); else b = std::max(t, a + 0.1); rc->setLoopAB(std::max(0.0, a), std::min(rc->lengthSec(), b)); repaint(); }
    void mouseUp(const juce::MouseEvent&) override { drag = 0; }
private:
    double timeAt(float x) const { auto* rc = host.recorder(); const float w = (float) getWidth() - 8.f; return std::max(0.0, std::min(1.0, (double) ((x - 4.f) / w))) * (rc ? rc->lengthSec() : 0.0); }
    float xOf(double t) const { auto* rc = host.recorder(); return 4.f + ((float) getWidth() - 8.f) * (float) (t / std::max(1e-9, rc ? rc->lengthSec() : 1.0)); }
    Host& host; int drag = 0; double lp = -1, ll = -1, la = -1, lb = -1; RecorderIface::State ls = RecorderIface::Idle;
};
struct RecTime : juce::Component, Refreshable { Host& host; juce::String txt; explicit RecTime(Host& h) : host(h) { setInterceptsMouseClicks(false, false); }
    void refresh() override { auto* r = host.recorder(); juce::String t; if (r) { auto tm = [](double s) { const int ms = (int) std::lround(s * 1000.0); return juce::String::formatted("%02d:%02d:%02d.%03d", ms / 3600000, (ms / 60000) % 60, (ms / 1000) % 60, ms % 1000); }; t = tm(r->positionSec()) + " / " + tm(r->lengthSec()); } if (t != txt) { txt = t; repaint(); } }
    void paint(juce::Graphics& g) override { g.setColour(col::orangeHi); g.setFont(juce::FontOptions((float) getHeight() * 0.62f)); g.drawText(txt, getLocalBounds(), juce::Justification::centredRight); } };

// ---- tela MAIN (arte: mockup 126) ----
class MainScreen : public Screen {
public:
    explicit MainScreen(Host& h) : Screen(h, 0) {
        // barra lateral: valvula + drive/warmth
        put<TubeView>(32, 108, 186, 250, ctx); vecOnly.push_back(items.back().c); label(30, 360, 190, 26, "VALVE ENGINE", 13, col::text);
        skinOnly.push_back(put<TubeGlow>(52, 112, 140, 238, ctx));
        { auto* d = knobS(36, 422, 74, 74, 0.f, gDrive, { gDrive }, "DRIVE", "Tube drive: how hard the valve stage saturates the echoes (0% = stage off, no latency)", 3.f); d->noValue = true; auto* w = knobS(131, 422, 74, 74, 0.f, gWarmth, { gWarmth }, "WARMTH", "Warmth: darkens the valve stage (low-pass inside the stage)", 3.f); w->noValue = true; }
        // engines
        static const float cxA[4] = { 307, 425, 540, 650 }, cxB[4] = { 1155, 1297, 1435, 1577 }; static const int pid[4] = { eTime, eFb, eLevel, eTone }; static const char* nm[4] = { "TIME", "FEEDBACK", "MIX", "TONE" };
        static const char* tip[4] = { "Delay time (1 ms to 10 s). With SYNC on it follows the tempo", "Feedback: how much of the echo returns to the input (limited for stability)", "Engine level in the A/B blend", "Tone tilt of the repeats (negative = darker, positive = brighter)" };
        for (int e = 0; e < 2; ++e) { const float* cx = e == 0 ? cxA : cxB; const float X = e == 0 ? 238.f : 1085.f;
            cover(e == 0 ? 254.f : 1091.f, 164, 38, 38); skinOnly.push_back(put<PowerButton>(e == 0 ? 254.f : 1091.f, 164, 38, 38, ctx, engId(e, eOn), e == 0 ? col::orange : col::cyan, juce::String("Engine ") + (e ? "B" : "A") + " on/off (spillover keeps the tail when switched off)"));
            coverFlat(e == 0 ? 572.f : 1518.f, 162, 125.f, 40, e == 0 ? 520.f : 1470.f, 190);   // S/M da arte: sem DSP por tras, ficam cobertos
            if (e == 0) { cover(368, 206, 258, 44); put<Choice>(371, 209, 252, 38, ctx, engId(e, eMode), std::vector<int>{ engId(e, eMode) }, modeList(), 1, "Delay mode (30 modes)"); } else { cover(1214, 206, 341, 44); put<Choice>(1217, 209, 335, 38, ctx, engId(e, eMode), std::vector<int>{ engId(e, eMode) }, modeList(), 1, "Delay mode (30 modes)"); }
            for (int i = 0; i < 4; ++i) { auto* kn = knobS(cx[i] - 48, 282, 96, 108, 0.27f, engId(e, pid[i]), { engId(e, pid[i]) }, nm[i], tip[i], 6.f); if (i == 0) kn->fmt = [this, e](float v) { const auto& s = ctx.s().cur(); if (s.p.get(engId(e, eSync)) > 0.5f) { const auto m = subdivisionMs(s.p.get(gBpm), (int) std::lround(s.p.get(engId(e, eSub))), kMaxDelayMs); return fmtValue(engId(e, eTime), (float) m.ms) + " ~"; } return fmtValue(engId(e, eTime), v); }; }
            (void) X; }
        // clock: so arte
        clock = put<ClockView>(715, 140, 360, 300, host); vecOnly.push_back(clock);
        // roteamento, blend, tempo
        cover(308, 447, 364, 44); put<Seg>(313, 451, 354, 36, ctx, gRouting, std::vector<int>{ gRouting }, juce::StringArray{ "PARALLEL", "SERIES", "CROSS", "SPLIT" }, 0, "Routing");
        cover(720, 450, 290, 38); put<HSlider>(722, 454, 285, 30, ctx, gBlend, "Blend between engine A (left) and engine B (right)"); cover(1015, 450, 76, 40); put<Readout>(1020, 454, 66, 32, ctx, gBlend);
        cover(1134, 448, 146, 42); bpm = put<juce::Label>(1138, 452, 138, 34); bpm->setEditable(false, true); bpm->setJustificationType(juce::Justification::centred); bpm->setColour(juce::Label::textColourId, col::orangeHi); bpm->setColour(juce::Label::backgroundColourId, juce::Colour(0xff0d0e10)); bpm->setColour(juce::Label::outlineColourId, juce::Colour(0xff5a3b22)); bpm->setTooltip("Manual tempo (30-300 BPM). Double-click to type. Source: Host / Manual / Tap");
        bpm->onTextChange = [this] { ctx.put(gBpm, bpm->getText().retainCharacters("0123456789.").getFloatValue()); ctx.put(gTempoSrc, 1); };
        hit(1291, 452, 61, 34, "Tap tempo: tap at least twice", [this] { host.proc().tapTempo(nowSec()); ctx.put(gTempoSrc, 2); }, HitButton::Plain, {}, col::orangeHi, "TAP");
        hit(1377, 452, 47, 34, "Sync both engines to the tempo (uses the subdivision at the right)", [this] { const float nv = ctx.get(engId(0, eSync)) > 0.5f ? 0.f : 1.f; ctx.put(engId(0, eSync), nv); ctx.put(engId(1, eSync), nv); }, HitButton::DimOff, [this] { return ctx.get(engId(0, eSync)) > 0.5f; }, col::orangeHi, "SYNC");
        cover(1474, 449, 162, 41); put<Choice>(1477, 452, 155, 35, ctx, engId(0, eSub), std::vector<int>{ engId(0, eSub), engId(1, eSub) }, subList(), 0, "Subdivision (1/64 to 4 bars, dotted and triplet)");
        // linha do tempo + knobs de ambiente
        cover(50, 543, 936, 152); put<EchoTimeline>(50, 543, 934, 152, ctx);
        static const float cw[5] = { 1028, 1127, 1230, 1330, 1430 };
        knobS(cw[0] - 46, 556, 92, 112, 0.24f, engId(0, eWidth), { engId(0, eWidth), engId(1, eWidth) }, "WIDTH", "Stereo width of the echoes (0 = mono, 200% = extra wide)", 6.f); knobS(cw[1] - 46, 556, 92, 112, 0.24f, gDuck, { gDuck }, "DUCKING", "Ducking: the echoes get quieter while you play", 6.f);
        knobS(cw[2] - 46, 556, 92, 112, 0.24f, engId(0, eDiffusion), { engId(0, eDiffusion), engId(1, eDiffusion) }, "DIFFUSION", "Diffusion: smears the repeats with an all-pass network", 6.f); knobS(cw[3] - 46, 556, 92, 112, 0.24f, engId(0, eModRate), { engId(0, eModRate), engId(1, eModRate) }, "MOD RATE", "Modulation speed", 6.f); knobS(cw[4] - 46, 556, 92, 112, 0.24f, engId(0, eModDepth), { engId(0, eModDepth), engId(1, eModDepth) }, "MOD DEPTH", "Modulation depth", 6.f);
        hit(1488, 535, 142, 58, "Freeze: holds what is in the delay (energy-controlled)", [this] { ctx.put(gFreeze, ctx.get(gFreeze) > 0.5f ? 0.f : 1.f); }, HitButton::Glow, [this] { return ctx.get(gFreeze) > 0.5f; }, col::cyan, "FREEZE");
        { auto* pn = hit(1488, 610, 142, 58, "Panic: fades the output out in 50 ms and clears every buffer. Click again to resume", [this] { if (host.proc().panicked.load()) host.proc().panicRelease(); else host.proc().panic(); }, HitButton::Plain, [this] { return host.proc().panicked.load(); }, col::red, "PANIC"); pn->overText = "RESUME"; pn->overFill = juce::Colour(0xff5a1810); }
        // gravador
        cover(62, 784, 212, 42); put<FnSeg>(66, 788, 126, 34, juce::StringArray{ "DRY", "WET" }, [this] { auto* r = host.recorder(); return r ? r->source() : 0; }, [this](int i) { if (auto* r = host.recorder()) r->setSource(i); }, "What PLAY plays (the recorder always records DRY and WET together). DRY: the recorded input plays through the delay, so you can hear new settings on the same performance. WET: the take plays back exactly as recorded");
        cover(326, 786, 52, 36); put<Pill>(328, 790, 44, 28, [this] { auto* r = host.recorder(); return r && r->tail(); }, [this](bool v) { if (auto* r = host.recorder()) r->setTail(v); }, "RECORD TAIL: when you stop, keeps recording about 3 s so the end of the echoes is captured");
        cover(399, 731, 1098, 102); put<RecWave>(401, 733, 1094, 98, host); cover(1205, 716, 292, 36); put<RecTime>(1210, 718, 282, 32, host);
        auto st = [this](RecorderIface::State s) { return [this, s] { auto* r = host.recorder(); return r && r->state() == s; }; };
        hit(413, 846, 110, 66, "Record DRY (input) and WET (output) together. Closing the editor does not stop a recording", [this] { if (auto* r = host.recorder()) { if (r->state() == RecorderIface::Rec) r->stop(); else r->record(); } }, HitButton::Glow, st(RecorderIface::Rec), col::red, "REC");
        hit(546, 846, 104, 66, "Rewind 5 s", [this] { if (auto* r = host.recorder()) r->rewind(); }, HitButton::Plain, {}, col::orangeHi, "REW");
        hit(666, 846, 116, 66, "Play the take (DRY plays through the delay; WET plays back as recorded: see SOURCE)", [this] { if (auto* r = host.recorder()) r->play(); }, HitButton::Glow, st(RecorderIface::Play), col::orangeHi, "PLAY");
        hit(792, 846, 122, 66, "Pause", [this] { if (auto* r = host.recorder()) r->pause(); }, HitButton::Glow, st(RecorderIface::Paused), col::orangeHi, "PAUSE");
        hit(916, 846, 110, 66, "Stop", [this] { if (auto* r = host.recorder()) r->stop(); }, HitButton::Plain, {}, col::orangeHi, "STOP");
        hit(1042, 846, 106, 66, "Forward 5 s", [this] { if (auto* r = host.recorder()) r->forward(); }, HitButton::Plain, {}, col::orangeHi, "FF");
        hit(1157, 846, 123, 66, "Loop the take (or the A-B region)", [this] { if (auto* r = host.recorder()) r->setLoop(!r->loop()); }, HitButton::DimOff, [this] { auto* r = host.recorder(); return r && r->loop(); }, col::orangeHi, "LOOP");
        // entrada / saida
        { auto* ki = knobS(106, 839, 48, 48, 0.f, gInTrim, { gInTrim }, "", "Input trim (-24 to +24 dB)", 2.f, true); ki->noValue = true; cover(168, 848, 68, 30); put<Readout>(172, 850, 60, 26, ctx, gInTrim); cover(60, 882, 296, 36); put<Meter>(66, 888, 284, 24, [this] { return host.meterIn(); });
          auto* ko = knobS(1515, 839, 48, 48, 0.f, gOutTrim, { gOutTrim }, "", "Output trim (-24 to +24 dB)", 2.f, true); ko->noValue = true; cover(1576, 848, 68, 30); put<Readout>(1580, 850, 60, 26, ctx, gOutTrim); cover(1342, 882, 286, 36); put<Meter>(1346, 888, 274, 24, [this] { return host.meterOut(); }); }
        extra.push_back([this] { if (!bpm->isBeingEdited()) bpm->setText(juce::String(host.proc().currentBpm.load(), 1) + " BPM", juce::dontSendNotification); });
        resized();
    }
    void paintRef(juce::Graphics& g) override {
        panelBox(g, { 238, 155, 470, 255 }, {}, col::orange.darker(0.2f)); panelBox(g, { 1078, 155, 572, 255 }, {}, col::cyan.darker(0.3f)); panelBox(g, { 238, 418, 450, 84 }); panelBox(g, { 700, 418, 400, 84 }); panelBox(g, { 1118, 418, 532, 84 }); panelBox(g, { 30, 508, 960, 204 }); panelBox(g, { 995, 508, 485, 204 }); panelBox(g, { 30, 716, 1620, 130 }, "CHRONOS RECORDER");
    }
    void resized() override { Screen::resized(); bpm->setFont(juce::FontOptions(26.f * k)); }
    static juce::StringArray modeList() { juce::StringArray a; for (int i = 0; i < 30; ++i) a.add(juce::String(i + 1).paddedLeft('0', 2) + "  " + kModeNames[i]); return a; }
    static juce::StringArray subList() { juce::StringArray a; for (auto* n : kSubNames) a.add(n); return a; }
private: ClockView* clock = nullptr; juce::Label* bpm = nullptr;
};
} // namespace chronosui
