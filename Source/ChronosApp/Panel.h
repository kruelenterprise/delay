#pragma once
// CHRONOS DELAY - janela principal: cabecalho (preset, undo/redo, A/B, copiar/colar, bypass), abas, barra lateral (valvula + relogio), rodape (entrada/saida) e as 8 telas.
#include "Ui.h"
#include "../Chronos/TempoClock.h"
namespace chronosui {

// ---- base de uma tela: filhos posicionados em coordenadas de referencia (1672 x 941) ----
class Screen : public juce::Component {
public:
    explicit Screen(Host& h) : host(h), ctx{ h } {}
    void resized() override { k = (float) getWidth() / 1672.f; for (auto& it : items) it.c->setBounds(juce::Rectangle<float>(it.r.getX() * k, it.r.getY() * k, it.r.getWidth() * k, it.r.getHeight() * k).toNearestInt()); }
    void refreshAll() { for (auto* r : refs) r->refresh(); for (auto& f : extra) f(); }
    template <class T, class... A> T* put(float x, float y, float w, float h, A&&... a) { auto p = std::make_unique<T>(std::forward<A>(a)...); T* raw = p.get(); addAndMakeVisible(*raw); items.push_back({ raw, { x, y, w, h } }); if (auto* r = dynamic_cast<Refreshable*>(raw)) refs.push_back(r); owned.push_back(std::move(p)); return raw; }
    Knob* knob(float x, float y, float w, float h, int rd, std::vector<int> wr, const juce::String& name, const juce::String& tip) { return put<Knob>(x, y, w, h, ctx, rd, std::move(wr), name, tip); }
    Knob* knobA(float x, float y, float w, float h, int eng, int p, const juce::String& name, const juce::String& tip) { return knob(x, y, w, h, engId(eng, p), { engId(eng, p) }, name, tip); }
    Knob* knobBoth(float x, float y, float w, float h, int p, const juce::String& name, const juce::String& tip) { return knob(x, y, w, h, engId(0, p), { engId(0, p), engId(1, p) }, name, tip); }
    Toggle* toggle(float x, float y, float w, float h, int rd, std::vector<int> wr, const juce::String& text, const juce::String& tip) { return put<Toggle>(x, y, w, h, ctx, rd, std::move(wr), text, tip); }
    Label* label(float x, float y, float w, float h, const juce::String& t, float sz = 14.f, juce::Colour c = col::dim, juce::Justification j = juce::Justification::centred) { return put<Label>(x, y, w, h, t, sz, c, j); }
    void paint(juce::Graphics& g) override { g.saveState(); g.addTransform(juce::AffineTransform::scale(k)); paintRef(g); g.restoreState(); }
    virtual void paintRef(juce::Graphics&) {}
    float k = 1.f;
protected:
    Host& host; Ctx ctx;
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
        for (int d = 0; d <= 6; ++d) { const float y = y0 + hh * (float) d / 6.f; g.setColour(juce::Colour(0xff25282c)); g.drawHorizontalLine((int) y, x0, x0 + w); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); g.drawText(juce::String(-6 * d) + (d == 0 ? " dB" : ""), (int) r.getX() + 2, (int) y - 7, 46, 14, juce::Justification::centredRight); }
        for (int i = 0; i <= 10; ++i) { const float x = x0 + w * (float) i / 10.f; g.setColour(juce::Colour(0xff1c1e21)); g.drawVerticalLine((int) x, y0, y0 + hh); g.setColour(col::dim); g.setFont(juce::FontOptions(11.f)); const float t = maxMs * (float) i / 10.f; g.drawText(t >= 1000.f ? juce::String(t / 1000.f, 2) + " s" : juce::String((int) t) + " ms", (int) std::min(x - 30, r.getRight() - 56), (int) (y0 + hh + 4), 60, 14, juce::Justification::centred); }
        auto stem = [&](double ms, float db, juce::Colour c) { if (ms > (double) maxMs || ms < 0) return; const float x = x0 + w * (float) (ms / (double) maxMs), y = y0 + hh * std::min(1.f, std::max(0.f, -db / -lo)); g.setColour(c.withAlpha(0.85f)); g.drawLine(x, y0 + hh, x, y, 2.f); g.setColour(c); g.fillEllipse(x - 3.5f, y - 3.5f, 7.f, 7.f); };
        for (int e = 0; e < 2; ++e) { if (s.p.get(engId(e, eOn)) < 0.5f) continue; const int mode = (int) std::lround(s.p.get(engId(e, eMode))); if (mode >= 17 && mode <= 20) continue; double t = s.p.get(engId(e, eTime)); if (s.p.get(engId(e, eSync)) > 0.5f) t = subdivisionMs(bpm, (int) std::lround(s.p.get(engId(e, eSub))), kMaxDelayMs).ms;
            const float fb = std::fabs(s.p.get(engId(e, eFb))) * 0.01f; const float lv = s.p.get(engId(e, eLevel)) * 0.01f; for (int n = 1; n < 64; ++n) { const float lin = lv * std::pow(std::max(fb, 1e-4f), (float) (n - 1)); const float db = 20.f * std::log10(std::max(lin, 1e-5f)); if (db < lo) break; stem(t * n + (e ? 0 : 0), db, e == 0 ? col::orange : col::cyan); } }
        if (s.p.get(gTapsOn) > 0.5f) for (auto& t : s.ex.designer.t) if (t.on && !t.mute) stem(t.offsetMs, t.gainDb, t.engine ? col::cyan : col::orangeHi);
    }
private: Ctx ctx; uint64_t last = 0; };


// ---- gravador (obrigatorio na MAIN): interface sobre o gravador compartilhado do hospedeiro ----
class RecorderStrip : public juce::Component, public Refreshable {
public:
    explicit RecorderStrip(Host& h) : host(h) {
        auto mk = [&](const juce::String& t, const juce::String& tip, std::function<void()> f) { auto b = std::make_unique<juce::TextButton>(t); b->setLookAndFeel(&look()); b->setTooltip(tip); b->onClick = std::move(f); addAndMakeVisible(*b); btn.push_back(std::move(b)); return btn.back().get(); };
        auto* r = host.recorder();
        rec = mk("REC", "Record (source below). Closing the editor does not stop a recording", [this, r] { if (r) { if (r->state() == RecorderIface::Rec) r->stop(); else r->record(); } });
        mk("REW", "Rewind 5 s", [r] { if (r) r->rewind(); }); play = mk("PLAY", "Play the selected take (DRY take plays into the delay; WET take plays back as recorded)", [r] { if (r) r->play(); });
        mk("PAUSE", "Pause", [r] { if (r) r->pause(); }); mk("STOP", "Stop", [r] { if (r) r->stop(); }); mk("FF", "Forward 5 s", [r] { if (r) r->forward(); });
        loopB = mk("LOOP", "Loop the take (or the A-B region)", [this, r] { if (r) { r->setLoop(!r->loop()); refresh(); } });
        for (int i = 0; i < 3; ++i) { static const char* n[3] = { "DRY", "WET", "BOTH" }; src[i] = mk(n[i], juce::String("Record source: ") + n[i] + " (DRY = input before the delay, WET = output, BOTH = two takes)", [this, r, i] { if (r) { r->setSource(i); refresh(); } }); }
        tailB = mk("TAIL", "Record tail: keep recording after you press stop so the last echoes are captured", [this, r] { if (r) { r->setTail(!r->tail()); refresh(); } });
        setInterceptsMouseClicks(true, true);
    }
    ~RecorderStrip() override { for (auto& b : btn) b->setLookAndFeel(nullptr); }
    void resized() override {
        auto b = getLocalBounds(); const int bh = (int) (b.getHeight() * 0.28f); auto row = b.removeFromBottom(bh); const int n = (int) 7; const int bw = row.getWidth() / n; for (int i = 0; i < n; ++i) btn[(size_t) i]->setBounds(row.removeFromLeft(bw).reduced(4, 2));
        auto top = b.reduced(10, 6); auto lft = top.removeFromLeft((int) (top.getWidth() * 0.22f)); lft.removeFromTop(lft.getHeight() / 3); auto sr = lft.removeFromTop(lft.getHeight() / 2).reduced(0, 2); const int sw = sr.getWidth() / 3; for (int i = 0; i < 3; ++i) src[i]->setBounds(sr.removeFromLeft(sw).reduced(2, 0)); tailB->setBounds(lft.reduced(2, 2).withWidth(sw * 2));
        wave = top.reduced(4, 0).toFloat();
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); panelBox(g, r, "CHRONOS RECORDER"); auto* rc = host.recorder(); g.setColour(juce::Colour(0xff0b0c0e)); g.fillRoundedRectangle(wave, 4.f); g.setColour(col::edge); g.drawRoundedRectangle(wave, 4.f, 1.f);
        if (!rc) { g.setColour(col::dim); g.setFont(juce::FontOptions(16.f)); g.drawText("Recorder not available in this host", wave, juce::Justification::centred); return; }
        const auto pk = rc->peaks(); const double len = rc->lengthSec(); if (!pk.empty()) { juce::Path p; const float cy = wave.getCentreY(), hh = wave.getHeight() * 0.45f; for (size_t i = 0; i < pk.size(); ++i) { const float x = wave.getX() + wave.getWidth() * (float) i / (float) pk.size(); p.addRectangle(x, cy - hh * pk[i].second, 1.5f, hh * (pk[i].second + std::fabs(pk[i].first)) + 1.f); } g.setColour(col::orange); g.fillPath(p); }
        else { g.setColour(col::dim); g.setFont(juce::FontOptions(15.f)); g.drawText(rc->error().empty() ? "No take yet - press REC" : juce::String(rc->error()), wave, juce::Justification::centred); }
        if (len > 0) { const float x = wave.getX() + wave.getWidth() * (float) (rc->positionSec() / len); g.setColour(col::text); g.drawVerticalLine((int) x, wave.getY(), wave.getBottom()); const double a = rc->loopA(), b = rc->loopB(); if (b > a) for (double t : { a, b }) { const float xx = wave.getX() + wave.getWidth() * (float) (t / len); g.setColour(col::orangeHi); g.drawVerticalLine((int) xx, wave.getY(), wave.getBottom()); g.setFont(juce::FontOptions(13.f)); g.drawText(t == a ? "A" : "B", (int) xx - 6, (int) wave.getY(), 14, 14, juce::Justification::centred); } }
        auto tm = [](double s) { const int ms = (int) std::lround(s * 1000.0); return juce::String::formatted("%02d:%02d:%02d.%03d", ms / 3600000, (ms / 60000) % 60, (ms / 1000) % 60, ms % 1000); };
        g.setColour(col::orangeHi); g.setFont(juce::FontOptions(16.f)); g.drawText(tm(rc->positionSec()) + " / " + tm(len), wave.withTrimmedLeft(wave.getWidth() - 260).withHeight(22).translated(-6, -22), juce::Justification::centredRight);
    }
    void mouseDown(const juce::MouseEvent& e) override { auto* rc = host.recorder(); if (rc && wave.contains(e.position)) rc->seekFraction((double) ((e.position.x - wave.getX()) / wave.getWidth())); }
    void refresh() override {
        auto* r = host.recorder(); if (!r) return; const auto st = r->state(); const bool recording = st == RecorderIface::Rec; rec->setToggleState(recording, juce::dontSendNotification); rec->setButtonText(recording ? "STOP REC" : "REC"); play->setToggleState(st == RecorderIface::Play, juce::dontSendNotification); loopB->setToggleState(r->loop(), juce::dontSendNotification); tailB->setToggleState(r->tail(), juce::dontSendNotification);
        for (int i = 0; i < 3; ++i) src[i]->setToggleState(r->source() == i, juce::dontSendNotification);
        const double pos = r->positionSec(), len = r->lengthSec(); if (std::fabs(pos - lastPos) > 0.02 || std::fabs(len - lastLen) > 0.02 || st != lastSt) { lastPos = pos; lastLen = len; lastSt = st; repaint(); }
    }
private:
    Host& host; std::vector<std::unique_ptr<juce::TextButton>> btn; juce::TextButton *rec = nullptr, *play = nullptr, *loopB = nullptr, *tailB = nullptr, *src[3] = {}; R wave; double lastPos = -1, lastLen = -1; RecorderIface::State lastSt = RecorderIface::Idle;
};

// ---- tela MAIN ----
class MainScreen : public Screen {
public:
    explicit MainScreen(Host& h) : Screen(h) {
        put<TubeView>(32, 108, 186, 250, ctx); label(30, 360, 190, 26, "VALVE ENGINE", 13, col::text); knob(30, 398, 92, 100, gDrive, { gDrive }, "DRIVE", "Tube drive: how hard the valve stage saturates the echoes (0% = stage off, no latency)"); knob(122, 398, 92, 100, gWarmth, { gWarmth }, "WARMTH", "Warmth: darkens the valve stage (low-pass inside the stage)");
        for (int e = 0; e < 2; ++e) { const float X = e == 0 ? 238.f : 1085.f; const auto nm = e == 0 ? "ENGINE A" : "ENGINE B"; const auto cc = e == 0 ? col::orange : col::cyan; (void) cc;
            toggle(X + 14, 168, 44, 40, engId(e, eOn), { engId(e, eOn) }, "ON", juce::String("Engine ") + (e ? "B" : "A") + " on/off (spillover keeps the tail when switched off)"); label(X + 66, 172, 200, 32, nm, 22, e == 0 ? col::orangeHi : col::cyan, juce::Justification::centredLeft);
            put<Choice>(X + 130, 208, 250, 40, ctx, engId(e, eMode), std::vector<int>{ engId(e, eMode) }, modeList(), 1, "Delay mode (30 modes)");
            auto* t = knobA(X + 30, 258, 84, 130, e, eTime, "TIME", "Delay time (1 ms to 10 s). With SYNC on it follows the tempo"); t->fmt = [this, e](float v) { const auto& s = ctx.s().cur(); if (s.p.get(engId(e, eSync)) > 0.5f) { const auto m = subdivisionMs(s.p.get(gBpm), (int) std::lround(s.p.get(engId(e, eSub))), kMaxDelayMs); return fmtValue(engId(e, eTime), (float) m.ms) + " ~"; } return fmtValue(engId(e, eTime), v); };
            knobA(X + 130, 258, 84, 130, e, eFb, "FEEDBACK", "Feedback: how much of the echo returns to the input (limited for stability)"); knobA(X + 230, 258, 84, 130, e, eLevel, "MIX", "Engine level in the A/B blend"); knobA(X + 330, 258, 84, 130, e, eTone, "TONE", "Tone tilt of the repeats (negative = darker, positive = brighter)"); }
        clock = put<ClockView>(715, 140, 360, 300, host);
        label(250, 424, 140, 24, "ROUTING", 14, col::text, juce::Justification::centredLeft); put<Seg>(250, 450, 430, 40, ctx, gRouting, std::vector<int>{ gRouting }, juce::StringArray{ "PARALLEL", "SERIES", "CROSS", "SPLIT" }, 0, "Routing");
        label(710, 424, 200, 24, "BLEND A/B", 14, col::text, juce::Justification::centredLeft); put<HSlider>(715, 456, 300, 30, ctx, gBlend, "Blend between engine A (left) and engine B (right)"); put<Readout>(1030, 454, 62, 34, ctx, gBlend);
        label(1130, 424, 120, 24, "TEMPO", 14, col::text, juce::Justification::centredLeft); bpm = put<juce::Label>(1135, 452, 140, 40); bpm->setEditable(false, true); bpm->setJustificationType(juce::Justification::centred); bpm->setColour(juce::Label::textColourId, col::orangeHi); bpm->setColour(juce::Label::backgroundColourId, juce::Colour(0xff0d0e10)); bpm->setTooltip("Manual tempo (30-300 BPM). Double-click to type. Source: Host / Manual / Tap");
        bpm->onTextChange = [this] { ctx.put(gBpm, bpm->getText().retainCharacters("0123456789.").getFloatValue()); ctx.put(gTempoSrc, 1); };
        auto* tap = put<juce::TextButton>(1285, 452, 70, 40, "TAP"); tap->setLookAndFeel(&look()); tap->setTooltip("Tap tempo: tap at least twice"); tap->onClick = [this] { host.proc().tapTempo(nowSec()); ctx.put(gTempoSrc, 2); }; taps.push_back(tap);
        toggle(1372, 452, 60, 40, engId(0, eSync), { engId(0, eSync), engId(1, eSync) }, "SYNC", "Sync both engines to the tempo (uses the subdivision at the right)");
        put<Choice>(1450, 452, 190, 40, ctx, engId(0, eSub), std::vector<int>{ engId(0, eSub), engId(1, eSub) }, subList(), 0, "Subdivision (1/64 to 4 bars, dotted and triplet)");
        put<Label>(1450, 424, 190, 24, "SUBDIVISION", 14.f, col::text, juce::Justification::centredLeft); items.back().c->setInterceptsMouseClicks(false, false);
        put<EchoTimeline>(40, 545, 950, 160, ctx);
        label(40, 514, 600, 28, "ECHO TIMELINE - ENGINE A + B", 15, col::orangeHi, juce::Justification::centredLeft);
        knobBoth(1000, 535, 90, 150, eWidth, "WIDTH", "Stereo width of the echoes (0 = mono, 200% = extra wide)"); knob(1090, 535, 90, 150, gDuck, { gDuck }, "DUCKING", "Ducking: the echoes get quieter while you play"); knobBoth(1180, 535, 90, 150, eDiffusion, "DIFFUSION", "Diffusion: smears the repeats with an all-pass network"); knobBoth(1270, 535, 90, 150, eModRate, "MOD RATE", "Modulation speed"); knobBoth(1360, 535, 90, 150, eModDepth, "MOD DEPTH", "Modulation depth");
        toggle(1480, 538, 150, 56, gFreeze, { gFreeze }, "FREEZE", "Freeze: holds what is in the delay (energy-controlled)"); auto* pn = put<juce::TextButton>(1480, 606, 150, 56, "PANIC"); pn->setLookAndFeel(&look()); pn->setTooltip("Panic: fades the output out in 50 ms and clears every buffer. Click again to resume"); pn->onClick = [this, pn] { if (host.proc().panicked.load()) { host.proc().panicRelease(); pn->setButtonText("PANIC"); } else { host.proc().panic(); pn->setButtonText("RESUME"); } }; taps.push_back(pn);
        put<RecorderStrip>(30, 716, 1620, 130, host);
        knob(30, 850, 70, 64, gInTrim, { gInTrim }, "", "Input trim (-24 to +24 dB)"); put<Meter>(205, 868, 230, 26, [this] { return host.meterIn(); }); label(110, 862, 90, 40, "INPUT", 13, col::text);
        knob(1215, 850, 70, 64, gOutTrim, { gOutTrim }, "", "Output trim (-24 to +24 dB)"); put<Meter>(1380, 868, 230, 26, [this] { return host.meterOut(); }); label(1285, 862, 95, 40, "OUTPUT", 13, col::text);
        extra.push_back([this] { if (!bpm->isBeingEdited()) bpm->setText(juce::String(host.proc().currentBpm.load(), 1) + " BPM", juce::dontSendNotification); });
        resized();
    }
    ~MainScreen() override { for (auto* b : taps) b->setLookAndFeel(nullptr); }
    void paintRef(juce::Graphics& g) override {
        panelBox(g, { 238, 155, 470, 255 }, {}, col::orange.darker(0.2f)); panelBox(g, { 1078, 155, 572, 255 }, {}, col::cyan.darker(0.3f)); panelBox(g, { 238, 418, 450, 84 }); panelBox(g, { 700, 418, 400, 84 }); panelBox(g, { 1118, 418, 532, 84 }); panelBox(g, { 30, 508, 960, 204 }); panelBox(g, { 995, 508, 485, 204 });
    }
    static juce::StringArray modeList() { juce::StringArray a; for (int i = 0; i < 30; ++i) a.add(juce::String(i + 1).paddedLeft('0', 2) + "  " + kModeNames[i]); return a; }
    static juce::StringArray subList() { juce::StringArray a; for (auto* n : kSubNames) a.add(n); return a; }
private: ClockView* clock = nullptr; juce::Label* bpm = nullptr; std::vector<juce::TextButton*> taps;
};
} // namespace chronosui
