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

class ChronosPanel : public juce::Component, private juce::Timer {
public:
    explicit ChronosPanel(Host& h) : host(h), tips(this, 600) {
        setOpaque(true); auto add = [this](std::unique_ptr<Screen> s) { addChildComponent(*s); screens.push_back(std::move(s)); };
        add(std::make_unique<MainScreen>(h)); add(std::make_unique<EnginesScreen>(h)); add(std::make_unique<TemporalScreen>(h)); add(std::make_unique<SequencerScreen>(h)); add(std::make_unique<MagneticScreen>(h)); add(std::make_unique<SpectralScreen>(h)); add(std::make_unique<ModulationScreen>(h)); add(std::make_unique<ValveScreen>(h));
        side = std::make_unique<SideBar>(h); foot = std::make_unique<Footer>(h); addChildComponent(*side); addChildComponent(*foot);
        static const char* tn[8] = { "MAIN", "ENGINES", "TEMPORAL", "SEQUENCER", "MAGNETIC", "SPECTRAL", "MODULATION", "VALVE" };
        static const char* tt[8] = { "Main performance screen", "Both engines: mode, time, feedback, filters, routing", "Tap designer and echo evolution", "Step sequencer and euclidean generator", "Tape heads and transport", "Spectral bands", "Modulation, pitch, granular, morph and freeze", "Valve stage" };
        for (int i = 0; i < 8; ++i) { auto b = std::make_unique<juce::TextButton>(tn[i]); b->setLookAndFeel(&look()); b->setTooltip(tt[i]); b->onClick = [this, i] { showTab(i); }; addAndMakeVisible(*b); tabs.push_back(std::move(b)); }
        auto mk = [this](const juce::String& t, const juce::String& tip, std::function<void()> f) { auto b = std::make_unique<juce::TextButton>(t); b->setLookAndFeel(&look()); b->setTooltip(tip); b->onClick = std::move(f); addAndMakeVisible(*b); hb.push_back(std::move(b)); return hb.back().get(); };
        prev = mk("<", "Previous preset", [this] { step(-1); }); presetB = mk("Preset", "Open the preset browser (factory and your own presets)", [this] { menu(); }); next = mk(">", "Next preset", [this] { step(1); });
        save = mk("SAVE", "Save the current sound as your own preset", [this] { saveDialog(); });
        undoB = mk("UNDO", "Undo the last change", [this] { host.session().undo(); }); redoB = mk("REDO", "Redo", [this] { host.session().redo(); });
        abB = mk("A/B", "Switch between two complete settings to compare (not the same as engine A/B)", [this] { host.session().toggleAB(); });
        copyB = mk("COPY", "Copy the current settings", [this] { host.session().copy(); }); pasteB = mk("PASTE", "Paste the copied settings (can be undone)", [this] { host.session().paste(); });
        more = mk("...", "More: copy this A/B slot to the other", [this] { juce::PopupMenu m; m.setLookAndFeel(&look()); m.addItem(1, "Copy current A/B slot to the other slot"); m.addItem(2, "Reset to default settings (can be undone)"); m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(more), [this](int r) { if (r == 1) host.session().copyToOther(); else if (r == 2) { Snapshot d; host.session().load(d); presetName = "Init"; } }); });
        byp = mk("BYPASS", "Bypass the effect (the echo tail keeps ringing out)", [this] { host.toggleBypass(); });
        presets = factoryPresets(); showTab(0); startTimerHz(30);
    }
    ~ChronosPanel() override { stopTimer(); for (auto& b : tabs) b->setLookAndFeel(nullptr); for (auto& b : hb) b->setLookAndFeel(nullptr); }
    void resized() override {
        k = (float) getWidth() / 1672.f; auto B = [this](juce::Component& c, float x, float y, float w, float h) { c.setBounds(juce::Rectangle<float>(x * k, y * k, w * k, h * k).toNearestInt()); };
        for (auto& s : screens) s->setBounds(getLocalBounds()); side->setBounds(getLocalBounds()); foot->setBounds(getLocalBounds());
        B(*prev, 238, 12, 34, 38); B(*presetB, 280, 12, 360, 38); B(*next, 644, 12, 34, 38); B(*save, 688, 12, 70, 38); B(*undoB, 776, 12, 70, 38); B(*redoB, 852, 12, 70, 38); B(*abB, 936, 12, 90, 38); B(*copyB, 1034, 12, 70, 38); B(*pasteB, 1110, 12, 80, 38); B(*more, 1198, 12, 44, 38); B(*byp, 1540, 12, 112, 38);
        for (int i = 0; i < 8; ++i) B(*tabs[(size_t) i], 238.f + (float) i * 176.f, 58, 172, 40);
    }
    void paint(juce::Graphics& g) override { g.fillAll(col::bg); g.saveState(); g.addTransform(juce::AffineTransform::scale(k)); g.setColour(col::orangeHi); g.setFont(juce::FontOptions(30.f).withKerningFactor(0.08f)); g.drawText("CHRONOS", 30, 8, 200, 40, juce::Justification::centredLeft); g.setColour(col::dim); g.setFont(juce::FontOptions(13.f).withKerningFactor(0.2f)); g.drawText("DELAY", 32, 44, 120, 18, juce::Justification::centredLeft); g.restoreState(); }
    void showTab(int i) { tab = i; for (size_t j = 0; j < screens.size(); ++j) screens[j]->setVisible((int) j == i); side->setVisible(i != 0); foot->setVisible(i != 0); for (size_t j = 0; j < tabs.size(); ++j) tabs[j]->setToggleState((int) j == i, juce::dontSendNotification); screens[(size_t) i]->refreshAll(); side->toFront(false); foot->toFront(false); repaint(); }
    int currentTab() const { return tab; }
private:
    void step(int d) { if (presets.empty()) return; int n = (int) presets.size(); idx = ((idx < 0 ? (d > 0 ? -1 : 0) : idx) + d + n) % n; host.session().load(presets[(size_t) idx].snap); presetName = presets[(size_t) idx].category + " / " + presets[(size_t) idx].name; }
    juce::File userDir() const { auto d = host.dataDir(); return d == juce::File() ? juce::File() : d.getChildFile("presets"); }
    void menu() {
        juce::PopupMenu m; m.setLookAndFeel(&look()); std::vector<std::string> cats; for (auto& p : presets) if (std::find(cats.begin(), cats.end(), p.category) == cats.end()) cats.push_back(p.category);
        for (auto& c : cats) { juce::PopupMenu sub; for (size_t i = 0; i < presets.size(); ++i) if (presets[i].category == c) sub.addItem(1000 + (int) i, presets[i].name, true, (int) i == idx); m.addSubMenu(c, sub); }
        users.clear(); auto ud = userDir(); if (ud != juce::File() && ud.isDirectory()) { juce::PopupMenu sub; for (auto& f : ud.findChildFiles(juce::File::findFiles, false, "*.chronos")) { users.push_back(f); sub.addItem(2000 + (int) users.size() - 1, f.getFileNameWithoutExtension()); } if (!users.empty()) { m.addSeparator(); m.addSubMenu("My presets", sub); } }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(presetB), [this](int r) { if (r >= 2000 && r - 2000 < (int) users.size()) loadFile(users[(size_t) (r - 2000)]); else if (r >= 1000 && r < 2000) { idx = r - 1000; host.session().load(presets[(size_t) idx].snap); presetName = presets[(size_t) idx].category + " / " + presets[(size_t) idx].name; } });
    }
    void loadFile(const juce::File& f) { Snapshot s; if (deserialize(f.loadFileAsString().toStdString(), s) && validate(s) == 0) { host.session().load(s); presetName = "My / " + f.getFileNameWithoutExtension(); idx = -1; } else presetName = "Could not read " + f.getFileName(); }
    void saveDialog() {
        auto ud = userDir(); if (ud == juce::File()) { presetName = "Cannot save: no data folder"; return; }
        auto* w = new juce::AlertWindow("Save preset", "Name of your preset:", juce::MessageBoxIconType::NoIcon); w->addTextEditor("n", "My preset"); w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, ud](int r) { if (r == 1) { auto n = w->getTextEditorContents("n").trim().retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-"); if (n.isNotEmpty()) { ud.createDirectory(); auto f = ud.getChildFile(n + ".chronos"); if (f.replaceWithText(juce::String(serialize(host.session().cur())))) presetName = "My / " + n; else presetName = "Could not save"; } } }), true);
    }
    void timerCallback() override {
        auto& s = host.session(); undoB->setEnabled(s.canUndo()); redoB->setEnabled(s.canRedo()); pasteB->setEnabled(s.hasClipboard()); abB->setButtonText(s.activeSlot() == 0 ? "A/B: A" : "A/B: B"); abB->setToggleState(s.activeSlot() == 1, juce::dontSendNotification); byp->setToggleState(host.bypassed(), juce::dontSendNotification);
        if (presetB->getButtonText() != presetName) presetB->setButtonText(presetName); screens[(size_t) tab]->refreshAll(); if (side->isVisible()) side->refreshAll(); if (foot->isVisible()) foot->refreshAll();
    }
    Host& host; juce::TooltipWindow tips; std::vector<std::unique_ptr<Screen>> screens; std::unique_ptr<SideBar> side; std::unique_ptr<Footer> foot; std::vector<std::unique_ptr<juce::TextButton>> tabs, hb;
    juce::TextButton *prev, *presetB, *next, *save, *undoB, *redoB, *abB, *copyB, *pasteB, *more, *byp; std::vector<Preset> presets; std::vector<juce::File> users; juce::String presetName = "Init"; int idx = -1, tab = 0; float k = 1.f;
};
} // namespace chronosui
