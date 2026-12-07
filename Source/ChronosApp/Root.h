#pragma once
// CHRONOS DELAY - janela raiz: cabecalho (preset, undo/redo, A/B, copiar/colar, bypass), 8 abas, barra lateral (valvula + relogio) e rodape (entrada/saida).
#include "Screens.h"
namespace chronosui {

// barra lateral das telas que nao sao a MAIN: valvula (brilho = drive real), drive/warmth e relogio
class SideBar : public Screen {
public:
    explicit SideBar(Host& h) : Screen(h) { put<TubeView>(32, 108, 186, 250, ctx); label(30, 360, 190, 26, "VALVE ENGINE", 13, col::text); knob(30, 398, 92, 100, gDrive, { gDrive }, "DRIVE", "Tube drive (0% = valve stage off)"); knob(122, 398, 92, 100, gWarmth, { gWarmth }, "WARMTH", "Valve warmth (high-end roll-off)"); put<ClockView>(30, 520, 190, 190, host); }
    bool hitTest(int x, int) override { return (float) x < 236.f * k; }
};
class Footer : public Screen {
public:
    explicit Footer(Host& h) : Screen(h) {
        knob(30, 850, 70, 64, gInTrim, { gInTrim }, "", "Input trim (-24 to +24 dB)"); put<Meter>(215, 868, 220, 26, [this] { return host.meterIn(); }); label(110, 862, 90, 40, "INPUT", 13, col::text);
        knob(1215, 850, 70, 64, gOutTrim, { gOutTrim }, "", "Output trim (-24 to +24 dB)"); put<Meter>(1395, 868, 215, 26, [this] { return host.meterOut(); }); label(1285, 862, 95, 40, "OUTPUT", 13, col::text); }
    bool hitTest(int x, int y) override { return (float) y > 840.f * k && ((float) x < 450.f * k || (float) x > 1200.f * k); }
};

// caixa de preset do cabecalho (desenha por cima da arte): "Preset: nome" + seta; clique abre a lista, roda do mouse troca
class PresetBox : public juce::Button {
public:
    PresetBox(std::function<juce::String()> name, std::function<void()> open, std::function<void(int)> step) : juce::Button({}), nm(std::move(name)), op(std::move(open)), st(std::move(step)) { setTooltip("Preset browser: click to open the list (factory and your own presets). Mouse wheel: previous / next preset"); onClick = [this] { op(); }; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (std::fabs(w.deltaY) > 0.01f) st(w.deltaY > 0 ? -1 : 1); }
private:
    void paintButton(juce::Graphics& g, bool over, bool) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f); const float cr = r.getHeight() * 0.28f; g.setColour(juce::Colour(0xff0b0b0c)); g.fillRoundedRectangle(r, cr); g.setColour(over ? col::copper : juce::Colour(0xff4a3524)); g.drawRoundedRectangle(r, cr, 1.3f);
        g.setFont(juce::FontOptions(r.getHeight() * 0.5f)); g.setColour(col::dim); const juce::String lab = "Preset:  "; const float lw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), lab); g.drawText(lab, r.withTrimmedLeft(14), juce::Justification::centredLeft); g.setColour(col::text); g.drawText(nm(), r.withTrimmedLeft(14 + lw).withTrimmedRight(34), juce::Justification::centredLeft);
        juce::Path p; const float ax = r.getRight() - 22, ay = r.getCentreY(); p.addTriangle(ax - 7, ay - 4, ax + 7, ay - 4, ax, ay + 5); g.setColour(col::text); g.fillPath(p); }
    std::function<juce::String()> nm; std::function<void()> op; std::function<void(int)> st;
};
// A/B de snapshots: a metade do slot ativo acende; a outra escurece
class AbButton : public juce::Button, public Refreshable {
public:
    AbButton(std::function<int()> slot) : juce::Button({}), sl(std::move(slot)) { setTooltip("Switch between two complete settings to compare (not the same as engine A/B). The lit letter is the active slot"); }
    void refresh() override { const int v = sl(); if (v != cur) { cur = v; repaint(); } }
private:
    void paintButton(juce::Graphics& g, bool over, bool) override {
        cur = sl(); auto r = getLocalBounds().toFloat().reduced(1.f); const float cr = r.getHeight() * 0.25f; const float hw = r.getWidth() * 0.5f; R inactive = cur == 0 ? R(r.getX() + hw, r.getY(), hw, r.getHeight()) : R(r.getX(), r.getY(), hw, r.getHeight());
        g.setColour(juce::Colour(0xff0d0d0e).withAlpha(0.7f)); g.fillRoundedRectangle(inactive.reduced(1.f), cr * 0.6f); R act = cur == 0 ? R(r.getX(), r.getY(), hw, r.getHeight()) : R(r.getX() + hw, r.getY(), hw, r.getHeight()); g.setColour(col::orangeHi.withAlpha(0.16f)); g.fillRoundedRectangle(act.reduced(1.f), cr * 0.6f); g.setColour(col::orangeHi); g.drawRoundedRectangle(act.reduced(1.5f), cr * 0.6f, 1.8f);
        if (over) { g.setColour(juce::Colours::white.withAlpha(0.06f)); g.fillRoundedRectangle(r, cr); } }
    std::function<int()> sl; int cur = -1;
};

class ChronosPanel : public juce::Component, private juce::Timer {
public:
    explicit ChronosPanel(Host& h) : host(h), tips(this, 600) {
        setOpaque(true); auto add = [this](std::unique_ptr<Screen> s) { addChildComponent(*s); screens.push_back(std::move(s)); };
        add(std::make_unique<MainScreen>(h)); add(std::make_unique<EnginesScreen>(h)); add(std::make_unique<TemporalScreen>(h)); add(std::make_unique<SequencerScreen>(h)); add(std::make_unique<MagneticScreen>(h)); add(std::make_unique<SpectralScreen>(h)); add(std::make_unique<ModulationScreen>(h)); add(std::make_unique<ValveScreen>(h));
        side = std::make_unique<SideBar>(h); foot = std::make_unique<Footer>(h); addChildComponent(*side); addChildComponent(*foot);
        static const char* tn[8] = { "MAIN", "ENGINES", "TEMPORAL", "SEQUENCER", "MAGNETIC", "SPECTRAL", "MODULATION", "VALVE" };
        static const char* tt[8] = { "Main performance screen", "Both engines: mode, time, feedback, filters, routing", "Tap designer and echo evolution", "Step sequencer and euclidean generator", "Tape heads and transport", "Spectral bands", "Modulation, pitch, granular, morph and freeze", "Valve stage" };
        auto hb_ = [this](const juce::String& vt, const juce::String& tip, std::function<void()> f, HitButton::Mode m = HitButton::Plain, std::function<bool()> on = {}) { auto b = std::make_unique<HitButton>(tip, m, std::move(on)); b->vecText = vt; b->onClick = std::move(f); addAndMakeVisible(*b); hit.push_back(std::move(b)); return hit.back().get(); };
        for (int i = 0; i < 8; ++i) tabs.push_back(hb_(tn[i], tt[i], [this, i] { showTab(i); }, HitButton::Plain, [this, i] { return tab == i; }));
        presetB = std::make_unique<PresetBox>([this] { return presetName; }, [this] { menu(); }, [this](int d) { step(d); }); addAndMakeVisible(*presetB);
        undoB = hb_("UNDO", "Undo the last change", [this] { host.session().undo(); }); redoB = hb_("REDO", "Redo", [this] { host.session().redo(); });
        abB = std::make_unique<AbButton>([this] { return host.session().activeSlot(); }); abB->onClick = [this] { host.session().toggleAB(); }; addAndMakeVisible(*abB);
        copyB = hb_("COPY", "Copy the current settings", [this] { host.session().copy(); }); pasteB = hb_("PASTE", "Paste the copied settings (can be undone)", [this] { host.session().paste(); });
        gear = hb_("SET", "Global settings: tempo source, manual BPM, ducking attack/release, bass protect", [this] { globalSettings(*gear); });
        more = hb_("...", "More: copy, paste, save preset, copy this A/B slot to the other, reset", [this] { moreMenu(); });
        byp = hb_("BYPASS", "Bypass the effect (the echo tail keeps ringing out)", [this] { host.toggleBypass(); }, HitButton::Glow, [this] { return host.bypassed(); });
        presets = factoryPresets(); showTab(0); startTimerHz(30);
    }
    ~ChronosPanel() override { stopTimer(); }
    void resized() override {
        k = (float) getWidth() / 1672.f; auto B = [this](juce::Component& c, float x, float y, float w, float h) { c.setBounds(juce::Rectangle<float>(x * k, y * k, w * k, h * k).toNearestInt()); };
        for (auto& s : screens) s->setBounds(getLocalBounds()); side->setBounds(getLocalBounds()); foot->setBounds(getLocalBounds());
        layoutHeader(); }
    void layoutHeader() {
        auto B = [this](juce::Component& c, float x, float y, float w, float h) { c.setBounds(juce::Rectangle<float>(x * k, y * k, w * k, h * k).toNearestInt()); };
        const bool sk = screens[(size_t) tab]->skinned();
        if (sk && tab == 0) {   // cabecalho do mockup da MAIN
            B(*presetB, 1185, 57, 245, 27); B(*byp, 1442, 57, 194, 27); B(*undoB, 1215, 18, 48, 38); B(*redoB, 1265, 18, 46, 38); B(*abB, 1330, 18, 70, 38); B(*copyB, 1402, 18, 84, 38); B(*pasteB, 1488, 18, 86, 38); B(*more, 1578, 18, 60, 38); gear->setVisible(false); copyB->setVisible(true); pasteB->setVisible(true); byp->drawBox = true; gear->drawBox = false;
            static const float tx[8] = { 243, 388, 553, 719, 895, 1068, 1252, 1476 }, tw[8] = { 134, 153, 154, 164, 161, 172, 214, 161 }; for (int i = 0; i < 8; ++i) B(*tabs[(size_t) i], tx[i], 88, tw[i], 47); }
        else if (sk) {   // cabecalho comum das demais abas
            B(*presetB, 931, 18, 310, 40); B(*undoB, 1255, 18, 49, 40); B(*redoB, 1306, 18, 48, 40); B(*abB, 1366, 18, 66, 40); B(*byp, 1439, 18, 96, 40); B(*gear, 1541, 18, 50, 40); B(*more, 1598, 18, 52, 40); gear->setVisible(true); copyB->setVisible(false); pasteB->setVisible(false); byp->drawBox = false; gear->drawBox = false;
            static const float tx[8] = { 210, 378, 553, 736, 916, 1101, 1284, 1490 }, tw[8] = { 157, 165, 172, 169, 174, 172, 196, 156 }; for (int i = 0; i < 8; ++i) B(*tabs[(size_t) i], tx[i], 85, tw[i], 47); }
        else { B(*presetB, 280, 12, 360, 38); B(*undoB, 776, 12, 70, 38); B(*redoB, 852, 12, 70, 38); B(*abB, 936, 12, 90, 38); B(*copyB, 1034, 12, 70, 38); B(*pasteB, 1110, 12, 80, 38); B(*gear, 1198, 12, 50, 38); B(*more, 1254, 12, 44, 38); B(*byp, 1540, 12, 112, 38);
            for (int i = 0; i < 8; ++i) B(*tabs[(size_t) i], 238.f + (float) i * 176.f, 58, 172, 40); for (auto& h : hit) h->vector = true; gear->setVisible(true); copyB->setVisible(true); pasteB->setVisible(true); }
    }
    void paint(juce::Graphics& g) override { g.fillAll(col::bg); if (screens[(size_t) tab]->skinned()) return; g.saveState(); g.addTransform(juce::AffineTransform::scale(k)); g.setColour(col::orangeHi); g.setFont(juce::FontOptions(30.f).withKerningFactor(0.08f)); g.drawText("CHRONOS", 30, 8, 200, 40, juce::Justification::centredLeft); g.setColour(col::dim); g.setFont(juce::FontOptions(13.f).withKerningFactor(0.2f)); g.drawText("DELAY", 32, 44, 120, 18, juce::Justification::centredLeft); g.restoreState(); }
    void showTab(int i) { tab = i; screens[(size_t) i]->refreshAll(); layoutHeader(); const bool sk = screens[(size_t) i]->skinned(); for (size_t j = 0; j < screens.size(); ++j) screens[j]->setVisible((int) j == i); side->setVisible(i != 0 && !sk); foot->setVisible(i != 0 && !sk); for (auto& h : hit) h->refresh(); side->toFront(false); foot->toFront(false); repaint(); }
    int currentTab() const { return tab; }
private:
    void moreMenu() {
        juce::PopupMenu m; m.setLookAndFeel(&look()); m.addItem(4, "Copy settings"); m.addItem(5, "Paste settings", host.session().hasClipboard()); m.addSeparator(); m.addItem(3, "Save current sound as my preset..."); m.addItem(1, "Copy current A/B slot to the other slot"); m.addItem(2, "Reset to default settings (can be undone)"); m.addSeparator(); m.addItem(6, "Global settings...");
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(more), [this](int r) { if (r == 3) saveDialog(); else if (r == 1) host.session().copyToOther(); else if (r == 2) { Snapshot d; host.session().load(d); presetName = "Init"; } else if (r == 4) host.session().copy(); else if (r == 5) host.session().paste(); else if (r == 6) globalSettings(*more); }); }
    void globalSettings(juce::Component& from) {
        auto p = std::make_unique<ExtrasPanel>(host, "GLOBAL SETTINGS", 3, 2);
        p->knob(0, 0, gBpm, { gBpm }, "MANUAL BPM", "Tempo used when the source is MANUAL (30-300 BPM)"); p->knob(1, 0, gDuckAtk, { gDuckAtk }, "DUCK ATTACK", "Ducking attack time"); p->knob(2, 0, gDuckRel, { gDuckRel }, "DUCK REL", "Ducking release time");
        p->add<Seg>(10, 160, 190, 34, p->ctx, gTempoSrc, std::vector<int>{ gTempoSrc }, juce::StringArray{ "HOST", "MANUAL", "TAP" }, 0, "Tempo source"); p->add<Toggle>(210, 160, 110, 34, p->ctx, gBassProt, std::vector<int>{ gBassProt }, "BASS PROTECT", "Keeps low frequencies out of the echoes");
        p->setSize(p->getWidth(), 210); showExtras(from, std::move(p)); }
    void step(int d) { if (presets.empty()) return; int n = (int) presets.size(); idx = ((idx < 0 ? (d > 0 ? -1 : 0) : idx) + d + n) % n; host.session().load(presets[(size_t) idx].snap); presetName = presets[(size_t) idx].category + " / " + presets[(size_t) idx].name; }
    juce::File userDir() const { auto d = host.dataDir(); return d == juce::File() ? juce::File() : d.getChildFile("presets"); }
    void menu() {
        juce::PopupMenu m; m.setLookAndFeel(&look()); std::vector<std::string> cats; for (auto& p : presets) if (std::find(cats.begin(), cats.end(), p.category) == cats.end()) cats.push_back(p.category);
        for (auto& c : cats) { juce::PopupMenu sub; for (size_t i = 0; i < presets.size(); ++i) if (presets[i].category == c) sub.addItem(1000 + (int) i, presets[i].name, true, (int) i == idx); m.addSubMenu(c, sub); }
        users.clear(); auto ud = userDir(); if (ud != juce::File() && ud.isDirectory()) { juce::PopupMenu sub; for (auto& f : ud.findChildFiles(juce::File::findFiles, false, "*.chronos")) { users.push_back(f); sub.addItem(2000 + (int) users.size() - 1, f.getFileNameWithoutExtension()); } if (!users.empty()) { m.addSeparator(); m.addSubMenu("My presets", sub); } }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(presetB.get()), [this](int r) { if (r >= 2000 && r - 2000 < (int) users.size()) loadFile(users[(size_t) (r - 2000)]); else if (r >= 1000 && r < 2000) { idx = r - 1000; host.session().load(presets[(size_t) idx].snap); presetName = presets[(size_t) idx].category + " / " + presets[(size_t) idx].name; } });
    }
    void loadFile(const juce::File& f) { Snapshot s; if (deserialize(f.loadFileAsString().toStdString(), s) && validate(s) == 0) { host.session().load(s); presetName = "My / " + f.getFileNameWithoutExtension(); idx = -1; } else presetName = "Could not read " + f.getFileName(); }
    void saveDialog() {
        auto ud = userDir(); if (ud == juce::File()) { presetName = "Cannot save: no data folder"; return; }
        auto* w = new juce::AlertWindow("Save preset", "Name of your preset:", juce::MessageBoxIconType::NoIcon); w->addTextEditor("n", "My preset"); w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, ud](int r) { if (r == 1) { auto n = w->getTextEditorContents("n").trim().retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-"); if (n.isNotEmpty()) { ud.createDirectory(); auto f = ud.getChildFile(n + ".chronos"); if (f.replaceWithText(juce::String(serialize(host.session().cur())))) presetName = "My / " + n; else presetName = "Could not save"; } } }), true);
    }
    void timerCallback() override {
        auto& s = host.session(); undoB->setEnabled(s.canUndo()); redoB->setEnabled(s.canRedo()); pasteB->setEnabled(s.hasClipboard()); for (auto& h : hit) h->refresh();
        presetB->repaint(); abB->refresh(); screens[(size_t) tab]->refreshAll(); if (side->isVisible()) side->refreshAll(); if (foot->isVisible()) foot->refreshAll();
    }
    Host& host; juce::TooltipWindow tips; std::vector<std::unique_ptr<Screen>> screens; std::unique_ptr<SideBar> side; std::unique_ptr<Footer> foot; std::vector<HitButton*> tabs; std::vector<std::unique_ptr<HitButton>> hit;
    std::unique_ptr<PresetBox> presetB; std::unique_ptr<AbButton> abB; HitButton *undoB, *redoB, *copyB, *pasteB, *gear, *more, *byp; std::vector<Preset> presets; std::vector<juce::File> users; juce::String presetName = "Init"; int idx = -1, tab = 0; float k = 1.f;
};
} // namespace chronosui
