#pragma once
// ED AUDIO CHRONOS - plugin (VST3 / AU): o MESMO motor (chronos::Processor) usado no PEDAL BOARD. Os parametros saem da tabela
// unica (Params.h): globais + engine A + engine B, todos automatizaveis. O tempo vem do host (fonte "host" por padrao).
// Entrada/saida estereo. Interface: editor generico de parametros do JUCE. Sequenciador/taps desenhados na UI do pedal nao sao expostos aqui.
// Processor::setParams monta dados fora do tempo real: e chamado por um timer da interface, nunca na thread de audio.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include "Chronos/Processor.h"
#include <vector>

class ChronosPluginProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    ChronosPluginProcessor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
                               apvts(*this, nullptr, "CHRONOS", layout()) {}
    ~ChronosPluginProcessor() override { stopTimer(); }
    const juce::String getName() const override { return "CHRONOS"; }
    void prepareToPlay(double sr, int maxBlock) override { stopTimer(); engine.prepare(sr, maxBlock); lastVals.clear(); applyParams(); setLatencySamples(engine.latencySamples()); startTimerHz(30); }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd; if (b.getNumChannels() < 2) return;
        double bpm = 0.0; bool ok = false;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto t = pos->getBpm()) { bpm = *t; ok = bpm > 0.0; }
        engine.setHostTempo(bpm, ok);
        engine.process(b.getWritePointer(0), b.getWritePointer(1), b.getNumSamples());
    }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override { if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, d); }
    void setStateInformation(const void* data, int size) override { if (auto xml = getXmlFromBinary(data, size)) if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml)); }

private:
    // Slots usados da tabela: globais [0, kGlobalUsed) e, para cada engine (A = 0, B = 1), [0, kEngUsed). Os "reservado" ficam de fora.
    struct Slot { int index; juce::String id, name; };
    static std::vector<Slot> slots() {
        std::vector<Slot> s;
        for (int i = 0; i < chronos::kGlobalUsed; ++i) s.push_back({ i, "g" + juce::String(i), juce::String("Global: ") + chronos::def(i).name });
        for (int e = 0; e < 2; ++e) for (int p = 0; p < chronos::kEngUsed; ++p) s.push_back({ chronos::engId(e, p), juce::String(e == 0 ? "a" : "b") + juce::String(p), juce::String(e == 0 ? "A: " : "B: ") + chronos::def(chronos::engId(e, p)).name });
        return s;
    }
    static bool isInteger(int index) {   // escolhas e contagens (o resto e continuo)
        const int p = index < chronos::kGlobalN ? index : (index - chronos::kGlobalN) % chronos::kEngN;
        if (index < chronos::kGlobalN) { switch (p) { case chronos::gRouting: case chronos::gOversample: case chronos::gTubeChar: case chronos::gTempoSrc: case chronos::gSeqLen: case chronos::gSeqStep: case chronos::gSeqMode: case chronos::gSeqDest: case chronos::gEucSteps: case chronos::gEucHits: case chronos::gEucRot: case chronos::gSeqSeed: return true; default: return false; } }
        switch (p) { case chronos::eMode: case chronos::eSub: case chronos::eBits: case chronos::eSrDiv: case chronos::eTapPat: return true; default: return false; }
    }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
        juce::AudioProcessorValueTreeState::ParameterLayout L; const int v = 1; const auto defs = chronos::Params::defaults();
        for (const auto& s : slots()) {
            const auto& d = chronos::def(s.index); const float def = defs.get(s.index); const juce::ParameterID pid{ s.id, v };
            if (d.lo == 0.f && d.hi == 1.f) L.add(std::make_unique<juce::AudioParameterBool>(pid, s.name, def >= 0.5f));
            else if (isInteger(s.index)) L.add(std::make_unique<juce::AudioParameterInt>(pid, s.name, (int) d.lo, (int) d.hi, juce::jlimit((int) d.lo, (int) d.hi, (int) std::lround(def))));
            else L.add(std::make_unique<juce::AudioParameterFloat>(pid, s.name, juce::NormalisableRange<float>(d.lo, d.hi), juce::jlimit(d.lo, d.hi, def)));
        }
        return L;
    }
    void timerCallback() override { applyParams(); if (getLatencySamples() != engine.latencySamples()) setLatencySamples(engine.latencySamples()); }   // thread da interface
    void applyParams() {
        const auto& sl = cachedSlots();
        std::vector<float> cur; cur.reserve(sl.size()); for (const auto& s : sl) cur.push_back(*apvts.getRawParameterValue(s.id));
        if (cur == lastVals) return; lastVals = cur;
        chronos::Params p = chronos::Params::defaults(); for (size_t i = 0; i < sl.size(); ++i) p.set(sl[i].index, cur[i]);
        engine.setParams(p);
    }
    const std::vector<Slot>& cachedSlots() { if (slotCache.empty()) slotCache = slots(); return slotCache; }
    chronos::Processor engine; std::vector<float> lastVals; std::vector<Slot> slotCache;
    juce::AudioProcessorValueTreeState apvts;
};
