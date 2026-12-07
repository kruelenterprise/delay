#pragma once
// CHRONOS - sessao de edicao (sem JUCE, testavel): snapshot (parametros + taps/passos/curvas), undo/redo com coalescencia de gestos, comparacao A/B (distinta do engine A/B),
// copiar/colar, serializacao VERSIONADA em texto (ids desconhecidos sao ignorados = migracao segura; ausentes ficam no padrao) e os presets de fabrica da spec (secao 12).
#include "Processor.h"
#include <functional>
#include <sstream>
#include <string>
#include <vector>
namespace chronos {
struct Snapshot { Params p = Params::defaults(); Extras ex; };
constexpr int kStateVersion = 1;

// ---- serializacao ----
inline std::string serialize(const Snapshot& s) {
    std::ostringstream o; o.precision(9); o << "CHRONOS " << kStateVersion << "\n";
    for (int i = 0; i < kGlobalUsed; ++i) o << "p " << i << ' ' << s.p.get(i) << '\n';
    for (int e = 0; e < 2; ++e) for (int i = 0; i < kEngUsed; ++i) o << "p " << engId(e, i) << ' ' << s.p.get(engId(e, i)) << '\n';
    for (int i = 0; i < kMaxTaps; ++i) { const Tap& t = s.ex.designer.t[(size_t) i]; if (!t.on && !t.mute && !t.solo) continue; o << "t " << i << ' ' << t.on << ' ' << t.mute << ' ' << t.solo << ' ' << t.offsetMs << ' ' << t.gainDb << ' ' << t.pan << ' ' << t.pitch << ' ' << t.detune << ' ' << t.low << ' ' << t.high << ' ' << t.diffusion << ' ' << t.saturation << ' ' << t.prob << ' ' << t.engine << '\n'; }
    for (int i = 0; i < 64; ++i) { const SeqStep& t = s.ex.seq.s[(size_t) i]; if (!t.on && t.gainDb == 0 && t.pan == 0 && t.pitch == 0 && t.prob == 100 && t.sub < 0 && t.dest < 0) continue; o << "s " << i << ' ' << t.on << ' ' << t.gainDb << ' ' << t.pan << ' ' << t.pitch << ' ' << t.prob << ' ' << t.sub << ' ' << t.dest << '\n'; }
    for (int c = 0; c < 6; ++c) { const EvoCurve& v = s.ex.evo.c[(size_t) c]; o << "e " << c << ' ' << v.n; for (int i = 0; i < v.n; ++i) o << ' ' << v.x[(size_t) i] << ' ' << v.y[(size_t) i]; o << '\n'; }
    return o.str();
}
inline bool deserialize(const std::string& txt, Snapshot& out) {
    std::istringstream in(txt); std::string tag; int ver = 0; if (!(in >> tag >> ver) || tag != "CHRONOS" || ver < 1) return false;   // versoes futuras: le o que conhece
    Snapshot s; std::string line; std::getline(in, line);
    auto fin = [](float& v, float lo, float hi, float d) { if (!std::isfinite(v)) v = d; v = std::max(lo, std::min(hi, v)); };
    while (std::getline(in, line)) {
        std::istringstream l(line); std::string k; if (!(l >> k)) continue;
        if (k == "p") { int id; float v; if ((l >> id >> v) && id >= 0 && id < kNumParams && std::isfinite(v)) { const int sub = id < kGlobalN ? id : (id - kGlobalN) % kEngN; const int lim = id < kGlobalN ? (int) kGlobalUsed : (int) kEngUsed; if (sub < lim) s.p.set(id, v); } }
        else if (k == "t") { int i; Tap t; int on, mu, so, en; if ((l >> i >> on >> mu >> so >> t.offsetMs >> t.gainDb >> t.pan >> t.pitch >> t.detune >> t.low >> t.high >> t.diffusion >> t.saturation >> t.prob >> en) && i >= 0 && i < kMaxTaps) {
            t.on = on; t.mute = mu; t.solo = so; t.engine = en ? 1 : 0; fin(t.offsetMs, 0.f, (float) kMaxDelayMs, 0.f); fin(t.gainDb, -60.f, 6.f, 0.f); fin(t.pan, -100.f, 100.f, 0.f); fin(t.pitch, -24.f, 24.f, 0.f); fin(t.detune, -50.f, 50.f, 0.f); fin(t.low, 20.f, 20000.f, 20.f); fin(t.high, 20.f, 20000.f, 20000.f); fin(t.diffusion, 0.f, 100.f, 0.f); fin(t.saturation, 0.f, 100.f, 0.f); fin(t.prob, 0.f, 100.f, 100.f); s.ex.designer.t[(size_t) i] = t; } }
        else if (k == "s") { int i, on; SeqStep t; if ((l >> i >> on >> t.gainDb >> t.pan >> t.pitch >> t.prob >> t.sub >> t.dest) && i >= 0 && i < 64) { t.on = on; fin(t.gainDb, -60.f, 6.f, 0.f); fin(t.pan, -100.f, 100.f, 0.f); fin(t.pitch, -24.f, 24.f, 0.f); fin(t.prob, 0.f, 100.f, 100.f); t.sub = std::max(-1, std::min(26, t.sub)); t.dest = std::max(-1, std::min(2, t.dest)); s.ex.seq.s[(size_t) i] = t; } }
        else if (k == "e") { int c, n; if ((l >> c >> n) && c >= 0 && c < 6 && n >= 2 && n <= 8) { EvoCurve v; v.n = n; bool ok = true; for (int i = 0; i < n; ++i) { float x, y; if (!(l >> x >> y) || !std::isfinite(x) || !std::isfinite(y)) { ok = false; break; } v.x[(size_t) i] = std::max(0.f, std::min(1.f, x)); v.y[(size_t) i] = std::max(0.f, std::min(1.f, y)); } if (ok) s.ex.evo.c[(size_t) c] = v; } }
    }
    out = s; return true;
}
// conta valores fora da faixa/nao finitos (auditoria de presets)
inline int validate(const Snapshot& s) {
    int bad = 0; auto chk = [&](int id) { const ParamDef& d = def(id); const float v = s.p.v[(size_t) id]; if (!std::isfinite(v) || v < d.lo - 1e-6f || v > d.hi + 1e-6f) ++bad; };
    for (int i = 0; i < kGlobalUsed; ++i) chk(i);
    for (int e = 0; e < 2; ++e) for (int i = 0; i < kEngUsed; ++i) chk(engId(e, i));
    return bad;
}

// comparacao campo a campo (memcmp seria errado: ha preenchimento nas structs)
inline bool sameExtras(const Extras& a, const Extras& b) {
    for (int i = 0; i < kMaxTaps; ++i) { const Tap& x = a.designer.t[(size_t) i]; const Tap& y = b.designer.t[(size_t) i]; if (x.on != y.on || x.mute != y.mute || x.solo != y.solo || x.offsetMs != y.offsetMs || x.gainDb != y.gainDb || x.pan != y.pan || x.pitch != y.pitch || x.detune != y.detune || x.low != y.low || x.high != y.high || x.diffusion != y.diffusion || x.saturation != y.saturation || x.prob != y.prob || x.engine != y.engine) return false; }
    for (int i = 0; i < 64; ++i) { const SeqStep& x = a.seq.s[(size_t) i]; const SeqStep& y = b.seq.s[(size_t) i]; if (x.on != y.on || x.gainDb != y.gainDb || x.pan != y.pan || x.pitch != y.pitch || x.prob != y.prob || x.sub != y.sub || x.dest != y.dest) return false; }
    for (int c = 0; c < 6; ++c) { const EvoCurve& x = a.evo.c[(size_t) c]; const EvoCurve& y = b.evo.c[(size_t) c]; if (x.n != y.n) return false; for (int i = 0; i < 8; ++i) if (x.x[(size_t) i] != y.x[(size_t) i] || x.y[(size_t) i] != y.y[(size_t) i]) return false; }
    return true;
}

// ---- sessao ----
class Session {
public:
    explicit Session(const Snapshot& init = Snapshot()) : cur_(init), slot_{ init, init } {}
    const Snapshot& cur() const { return cur_; }
    std::function<void(const Snapshot&)> onChange;                    // chamado depois de qualquer mudanca (edicao, undo/redo, preset, A/B, colar)
    // gestos continuos (arrastar um knob) do mesmo parametro em ate 0,6 s viram UM passo de undo
    void set(int cid, float v, double now = 0.0) { Params q = cur_.p; q.set(cid, v); if (q.v[(size_t) cid] == cur_.p.v[(size_t) cid]) return; push(cid, now); cur_.p = q; notify(); }
    void setExtras(const Extras& e, double now = 0.0) { push(-1, now); cur_.ex = e; notify(); }
    void adopt(const Snapshot& s) { cur_ = s; }   // o hospedeiro mudou o estado por fora (automacao, projeto): assume sem historico e sem notificar
    void load(const Snapshot& s) { push(-2, -1e9); cur_ = s; notify(); }   // preset/colar: sempre um passo proprio
    bool canUndo() const { return !undo_.empty(); } bool canRedo() const { return !redo_.empty(); }
    void undo() { if (undo_.empty()) return; redo_.push_back(cur_); cur_ = undo_.back().s; undo_.pop_back(); lastKey_ = -3; notify(); }
    void redo() { if (redo_.empty()) return; undo_.push_back({ cur_, -3, 0.0 }); cur_ = redo_.back(); redo_.pop_back(); lastKey_ = -3; notify(); }
    // A/B: o estado atual vai para o slot ativo e o outro slot vira o atual (sem tocar no historico de undo)
    int activeSlot() const { return ab_; }
    void toggleAB() { slot_[ab_] = cur_; ab_ ^= 1; if (!init_[ab_]) { slot_[ab_] = cur_; init_[ab_] = true; } cur_ = slot_[ab_]; notify(); }
    void copyToOther() { slot_[ab_] = cur_; slot_[ab_ ^ 1] = cur_; init_[ab_ ^ 1] = true; }
    void copy() { clip_ = cur_; hasClip_ = true; } bool hasClipboard() const { return hasClip_; } void paste() { if (hasClip_) load(clip_); }
    size_t undoDepth() const { return undo_.size(); }
private:
    struct Entry { Snapshot s; int key; double t; };
    void push(int key, double now) { if (!undo_.empty() && key >= -1 && key == lastKey_ && now - lastT_ <= 0.6) { lastT_ = now; return; } undo_.push_back({ cur_, key, now }); if (undo_.size() > 100) undo_.erase(undo_.begin()); redo_.clear(); lastKey_ = key; lastT_ = now; }
    void notify() { if (onChange) onChange(cur_); }
    Snapshot cur_; Snapshot slot_[2]; int ab_ = 0; bool init_[2] = { true, false }; std::vector<Entry> undo_; std::vector<Snapshot> redo_; int lastKey_ = -3; double lastT_ = -1e9; Snapshot clip_; bool hasClip_ = false;
};

// ---- presets de fabrica (spec s.12): 25 nomes na lista da spec ----
struct Preset { std::string category, name; Snapshot snap; };
namespace pr_ {
struct B {
    Snapshot s; B() { for (int e = 0; e < 2; ++e) { s.p.v[(size_t) engId(e, eOn)] = e == 0 ? 1.f : 0.f; } s.p.v[(size_t) gTempoSrc] = 1; }
    B& g(int id, float v) { s.p.v[(size_t) id] = v; return *this; }
    B& e(int eng, int id, float v) { s.p.v[(size_t) engId(eng, id)] = v; return *this; }
    B& A(int mode, float ms, float fb) { return e(0, eMode, (float) mode).e(0, eOn, 1).e(0, eTime, ms).e(0, eFb, fb); }
    B& Bn(int mode, float ms, float fb) { return e(1, eMode, (float) mode).e(1, eOn, 1).e(1, eTime, ms).e(1, eFb, fb); }
};
}
inline std::vector<Preset> factoryPresets() {
    using pr_::B; std::vector<Preset> v; auto add = [&](const char* c, const char* n, B& b) { v.push_back({ c, n, b.s }); };
    { B b; b.A(4, 420, 38).e(0, eAge, 30).e(0, eWow, 20).e(0, eFlutter, 15).e(0, eHigh, 7000).g(gMix, 30).g(gBlend, 0); add("Guitar", "Vintage Tape", b); }
    { B b; b.A(1, 340, 40).e(0, eModDepth, 25).e(0, eModRate, 0.4f).g(gMix, 30).g(gBlend, 0); add("Guitar", "Classic BBD", b); }
    { B b; b.A(9, 375, 35).e(0, eSync, 1).e(0, eSub, 10).Bn(9, 500, 25).e(1, eSync, 1).e(1, eSub, 12).g(gTempoSrc, 1).g(gBpm, 110).g(gBlend, 40).g(gMix, 28); add("Guitar", "Lead Echo", b); }
    { B b; b.A(12, 300, 40).e(0, eWidth, 150).g(gMix, 25).g(gBlend, 0); add("Guitar", "Stereo Rock", b); }
    { B b; b.A(3, 130, 12).e(0, eDrive, 25).g(gMix, 25).g(gBlend, 0); add("Blues", "Tube Slapback", b); }
    { B b; b.A(2, 380, 45).e(0, eLow, 120).e(0, eHigh, 4500).Bn(1, 560, 30).g(gBlend, 30).g(gMix, 30); add("Blues", "Warm Analog", b); }
    { B b; b.A(5, 450, 30).e(0, eAge, 40).e(0, eHd1On, 1).e(0, eHd2On, 1).e(0, eHd3On, 1).e(0, eHd1Off, 33).e(0, eHd2Off, 66).e(0, eHd3Off, 100).e(0, eHd2Gain, -3).e(0, eHd3Gain, -6).g(gMix, 30).g(gBlend, 0); add("Blues", "Magnetic Blues", b); }
    { B b; b.A(9, 375, 40).e(0, eSync, 1).e(0, eSub, 10).Bn(9, 500, 25).e(1, eSync, 1).e(1, eSub, 12).g(gBpm, 100).g(gBlend, 50).g(gMix, 30); add("Worship", "Dotted Eighth", b); }
    { B b; b.A(27, 520, 50).e(0, eDiffusion, 70).Bn(23, 700, 45).e(1, eShimmer, 30).e(1, ePitch, 12).g(gBlend, 40).g(gMix, 35); add("Worship", "Heavenly Echo", b); }
    { B b; b.A(23, 600, 60).e(0, eShimmer, 100).e(0, ePitch, 12).Bn(27, 800, 45).e(1, eDiffusion, 80).g(gRouting, Series).g(gBlend, 60).g(gMix, 40); add("Worship", "Eternal Shimmer", b); }
    { B b; b.A(2, 180, 20).g(gBassProt, 1).g(gMix, 20).g(gBlend, 0); add("Bass", "Tight Analog", b); }
    { B b; b.A(13, 90, 8).g(gBassProt, 1).g(gMix, 22).g(gBlend, 0); add("Bass", "Bass Slap", b); }
    { B b; b.A(7, 450, 65).e(0, eHigh, 3000).e(0, eLow, 120).Bn(4, 675, 50).e(1, eLow, 120).g(gBlend, 50).g(gMix, 35); add("Bass", "Deep Dub", b); }
    { B b; b.A(10, 110, 10).g(gMix, 18).g(gBlend, 0); add("Vocal", "Studio Slap", b); }
    { B b; b.A(16, 375, 35).e(0, eSync, 1).e(0, eSub, 12).g(gDuck, 60).g(gDuckAtk, 5).g(gDuckRel, 400).g(gBpm, 100).g(gMix, 30).g(gBlend, 0); add("Vocal", "Vocal Ducking", b); }
    { B b; b.A(9, 300, 28).e(0, eHigh, 14000).Bn(9, 450, 22).e(1, eHigh, 14000).g(gBlend, 50).g(gMix, 25); add("Vocal", "Crystal Echo", b); }
    { B b; b.A(21, 600, 45).e(0, eRevLen, 800).Bn(27, 900, 50).e(1, eDiffusion, 70).g(gRouting, Series).g(gBlend, 50).g(gMix, 40); add("Cinematic", "Time Portal", b); }
    { B b; b.A(29, 2000, 50).Bn(27, 1500, 60).e(1, eDiffusion, 80).g(gBlend, 50).g(gMix, 45); add("Cinematic", "Infinite Space", b); }
    { B b; b.A(30, 700, 55).Bn(26, 400, 40).g(gRouting, Cross).e(0, eXFb, 20).e(1, eXFb, 20).g(gBlend, 50).g(gMix, 40); add("Cinematic", "Temporal Atmosphere", b); }
    { B b; b.A(21, 400, 40).e(0, eRevLen, 500).Bn(9, 600, 20).g(gBlend, 40).g(gMix, 40); add("Experimental", "Reverse Time", b); }
    { B b; b.A(25, 500, 40).e(0, eGrSize, 80).e(0, eGrDens, 80).e(0, eGrJit, 50).g(gMix, 40).g(gBlend, 0); add("Experimental", "Granular Clock", b); }
    { B b; b.A(26, 400, 40).e(0, eSpT1, 120).e(0, eSpT2, 260).e(0, eSpT3, 410).e(0, eSpT4, 590).e(0, eSpT5, 800).e(0, eSpT6, 1100).g(gMix, 45).g(gBlend, 0); add("Experimental", "Spectral Ghost", b); }
    { B b; b.A(19, 375, 0).Bn(9, 500, 30).e(1, eSync, 1).e(1, eSub, 10).g(gEucOn, 1).g(gEucSteps, 16).g(gEucHits, 7).g(gEucRot, 2).g(gSeqStep, 6).g(gSeqDest, 2).g(gBpm, 120).g(gMix, 35).g(gBlend, 50); add("Rhythmic", "Euclidean Orbit", b); }
    { B b; b.A(18, 375, 0).e(0, eTapPat, 7).Bn(18, 500, 0).e(1, eTapPat, 1).g(gSeqDest, 2).g(gBpm, 110).g(gMix, 35).g(gBlend, 50); add("Rhythmic", "PolyRhythm", b); }
    { B b; b.A(20, 375, 0).g(gSeqOn, 1).g(gSeqLen, 12).g(gSeqStep, 6).g(gSeqDest, 2).g(gSeqSwing, 20).g(gBpm, 120).g(gMix, 35).g(gBlend, 50).Bn(9, 500, 25);
      for (int i : { 0, 2, 3, 5, 7, 9, 10 }) { b.s.ex.seq.s[(size_t) i].on = true; b.s.ex.seq.s[(size_t) i].pan = (i % 2) ? 40.f : -40.f; b.s.ex.seq.s[(size_t) i].gainDb = -2.f * (float) (i % 4); } add("Rhythmic", "Sequential Echo", b); }
    return v;
}
} // namespace chronos
