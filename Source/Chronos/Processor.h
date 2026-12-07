#pragma once
// CHRONOS DELAY - processador v2. Fluxo: input trim -> engines A/B (roteamento) -> + taps (designer/sequenciador/euclidiano/padrao) -> valvula (wet) -> ducking -> dry/wet -> output trim.
// O dry NAO passa pelo feedback. Latencia = so a da valvula quando drive>0 (oversampling); o dry e o wet nao processado sao atrasados igual. Sem alocacao/lock/log/disco em process().
#include "Engine.h"
#include "TapBank.h"
#include "Sequencer.h"
#include "TempoClock.h"
#include <cstring>
namespace chronos {
struct Bundle { Params p; bool euc[64] = {}; };                 // montado na thread de UI (o euclidiano usa vetores)
struct Extras { TapSet designer; SeqData seq; EvoData evo; };   // dados editados na UI: taps, passos, curvas de evolucao
class Processor {
public:
    // ---- thread de UI/host ----
    void prepare(double fs_, int /*maxBlock*/) {
        fs = fs_; eng[0].prepare(fs, 101); eng[1].prepare(fs, 202); taps.prepare(fs); valve.prepare(fs);
        for (Smooth* s : { &sIn, &sOut, &sMix, &sBlend, &sXab, &sXba, &sDuck, &sVmix }) s->setTime(fs, 0.010);
        setParams(Params::defaults()); extBox.publish(Extras()); first = true; reset();
    }
    void reset() { eng[0].reset(); eng[1].reset(); taps.clear(); valve.reset(); for (auto& b : lr) b.clear(); latClear(); env = 0; pg = 1; state = Run; pendingRelease = false; sanitized.store(0); first = true; cutOld = -1; lastSig = ~0ull; cycPos = 0; cycLen = 0; }
    void setParams(const Params& p) { Bundle b; b.p = p; const int st = std::max(1, std::min(64, (int) std::lround(p.get(gEucSteps)))); bjorklund(st, std::max(0, std::min(st, (int) std::lround(p.get(gEucHits)))), (int) std::lround(p.get(gEucRot)), b.euc); box.publish(b); }
    void setExtras(const Extras& e) { extBox.publish(e); }
    void setTaps(const TapSet& s) { Extras e; e.designer = s; extBox.publish(e); }   // compatibilidade: so os taps do designer
    void setHostTempo(double bpm, bool valid) { hostBpm.store(valid ? (float) bpm : 0.f); }
    // tap tempo (thread de UI): media dos ultimos intervalos; reinicia apos 2 s sem toque
    void tapTempo(double nowSec) {
        if (tapN > 0 && nowSec - tapLast > 2.0) tapN = 0;
        if (tapN > 0) tapIv[(tapN - 1) % 4] = nowSec - tapLast;
        tapLast = nowSec; ++tapN; const int k = std::min(tapN - 1, 4); if (k >= 1) { double s = 0; for (int i = 0; i < k; ++i) s += tapIv[i]; tapBpm.store((float) std::max(30.0, std::min(300.0, 60.0 * k / s))); }
    }
    void panic() { req.store(1); }          // rampa para zero, depois limpa os buffers em etapas; so volta com panicRelease()
    void panicRelease() { req.store(2); }
    int latencySamples() const { return lat.load(); }
    // ---- diagnostico (so leitura) ----
    std::atomic<int> sanitized{0};          // amostras de saida invalidas (NaN/Inf/absurdas) que foram zeradas: deve ficar em 0
    std::atomic<int> activeTaps{0};
    std::atomic<bool> timeLimited{false}, unsupportedMode{false}, panicked{false}, tapsCapped{false};
    std::atomic<float> currentBpm{120.f};

    void process(float* l, float* r, int n) noexcept {
        const Bundle& bd = box.read(); const Params& p = bd.p; const Extras& ex = extBox.read(); configure(p, bd, ex);
        const int rq = req.exchange(0); if (rq == 1) { state = Ramp; pendingRelease = false; panicked.store(true); } else if (rq == 2 && state != Run) pendingRelease = true;
        if (state == Muted && pendingRelease) { state = Release; pendingRelease = false; }
        for (int i = 0; i < n; ++i) {
            const float inG = sIn.tick(inTrim), outG = sOut.tick(outTrim), mx = sMix.tick(mixT), bl = sBlend.tick(blendT), xab = sXab.tick(xabT), xba = sXba.tick(xbaT), dk = sDuck.tick(duckT), vm = sVmix.tick(vmixT);
            if (state == Ramp) { pg = std::max(0.f, pg - 1.f / (0.05f * (float) fs)); if (pg <= 0.f) { state = Clearing; posA = posB = posT = 0; } } else if (state == Release) { pg = std::min(1.f, pg + 1.f / (0.02f * (float) fs)); if (pg >= 1.f) { state = Run; panicked.store(false); } }
            const float dL = l[i] * inG, dR = r[i] * inG;
            const float a = std::max(std::fabs(dL), std::fabs(dR)); env += (a - env) * (a > env ? atk : rel);
            float aL = 0, aR = 0, bL = 0, bR = 0, wl = 0, wr = 0, tp[2][2] = {};
            if (tapsOn) taps.tick(0.5f * (dL + dR), tp);
            const float ga = std::cos(bl * (float) kPi * 0.5f), gb = std::sin(bl * (float) kPi * 0.5f);
            switch (routing) {
            case Series: eng[0].tick(dL, dR, pg, env, aL, aR); eng[1].tick(aL, aR, pg, env, bL, bR); wl = aL * ga + bL * gb; wr = aR * ga + bR * gb; break;
            case Split: { const float lowL = lowpass(0, dL), lowR = lowpass(1, dR), hiL = highpass(0, dL), hiR = highpass(1, dR);
                eng[0].tick(lowL, lowR, pg, env, aL, aR); eng[1].tick(hiL, hiR, pg, env, bL, bR); wl = aL + bL; wr = aR + bR; } break;
            default: {   // Parallel e Cross: cross-feedback usa a saida da amostra ANTERIOR (atraso minimo de 1 amostra, sem laco de latencia zero)
                const float pAL = eng[0].rawL, pAR = eng[0].rawR;
                eng[0].tick(dL + xba * eng[1].rawL, dR + xba * eng[1].rawR, pg, env, aL, aR); eng[1].tick(dL + xab * pAL, dR + xab * pAR, pg, env, bL, bR);
                wl = aL * ga + bL * gb; wr = aR * ga + bR * gb; } break; }
            if (tapsOn) { if (routing == Split) { wl += tp[0][0] + tp[1][0]; wr += tp[0][1] + tp[1][1]; } else { wl += tp[0][0] * ga + tp[1][0] * gb; wr += tp[0][1] * ga + tp[1][1] * gb; } }
            // valvula no wet (so quando drive>0); o wet nao processado e o dry esperam a mesma latencia
            float ul = wl, ur = wr; latWet.push(wl, wr); latWet.get(latD, ul, ur);
            if (valveOn) { float vl = wl, vr = wr; valve.tick(vl, vr); wl = ul + (vl - ul) * vm; wr = ur + (vr - ur) * vm; } else { wl = ul; wr = ur; }
            latDry.push(dL, dR); float cl = dL, cr = dR; latDry.get(latD, cl, cr);
            const float duck = 1.f - dk * std::min(1.f, env * 4.f); wl *= duck * pg; wr *= duck * pg;
            const float cm = mx >= 0.9999f ? 0.f : std::cos(mx * (float) kPi * 0.5f), sm = std::sin(mx * (float) kPi * 0.5f);
            float oL = (cl * cm + wl * sm) * outG, oR = (cr * cm + wr * sm) * outG;
            if (!(std::fabs(oL) < 1e4f) || !(std::fabs(oR) < 1e4f)) { oL = oR = 0; sanitized.fetch_add(1, std::memory_order_relaxed); }
            l[i] = oL; r[i] = oR;
        }
        // ciclo do sequenciador: probabilidade sorteada e mudancas pendentes aplicadas so na fronteira do ciclo
        if (tapsOn) { cycPos += (double) n; if (cycLen > 0 && cycPos >= cycLen) { cycPos = std::fmod(cycPos, cycLen); if (pendingTaps) { rebuildTaps(p, bd, ex); } taps.redraw(rngCycle); } }
        if (state == Clearing) {   // limpa os buffers em etapas de 4096 amostras por bloco (nunca tudo de uma vez no callback)
            const size_t chunk = 4096; const bool a = eng[0].clearChunk(posA, chunk), b = eng[1].clearChunk(posB, chunk), t = taps.clearChunk(posT, chunk);
            if (a && b && t) { eng[0].resetStates(); eng[1].resetStates(); valve.reset(); latClear(); for (auto& q : lr) q.clear(); env = 0; state = Muted; if (pendingRelease) { state = Release; pendingRelease = false; } }
        }
    }
private:
    enum State { Run, Ramp, Clearing, Muted, Release };
    static uint64_t mixh(uint64_t h, float x) { uint32_t u; std::memcpy(&u, &x, 4); return (h ^ u) * 1099511628211ull; }
    double tempoBpm(const Params& p) const {
        const double man = p.get(gBpm); const int src = (int) std::lround(p.get(gTempoSrc));
        if (src == 0) { const float h = hostBpm.load(); return h > 0.f ? (double) h : man; }
        if (src == 2) { const float t = tapBpm.load(); return t > 0.f ? (double) t : man; }
        return man;
    }
    // monta os taps (designer + sequenciador + euclidiano + padrao ritmico); sem alocacao
    void rebuildTaps(const Params& p, const Bundle& bd, const Extras& ex) {
        pendingTaps = false; const int m0 = (int) std::lround(p.get(engId(0, eMode))), m1 = (int) std::lround(p.get(engId(1, eMode)));
        auto anyMode = [&](int m) { return m0 == m || m1 == m; };
        TapSet ts; int used = 0; bool capped = false, lim = false; double cyc = 0; const double bpm = tempoBpm(p);
        if (p.get(gTapsOn) > 0.5f || anyMode(17)) for (auto& t : ex.designer.t) { if (!t.on) continue; if (used >= kMaxTaps) { capped = true; break; } ts.t[(size_t) used++] = t; }
        const float swing = p.get(gSeqSwing) * 0.01f, human = p.get(gSeqHuman) * 0.01f; const int stepIdx = (int) std::lround(p.get(gSeqStep)), dest = (int) std::lround(p.get(gSeqDest)), pm = (int) std::lround(p.get(gSeqMode));
        rngSeq.seed((uint32_t) p.get(gSeqSeed));
        auto addSeq = [&](const bool* on, int len, const SeqData& sd) {
            bool o2[64] = {}; SeqData s2; int idx[64]; int cnt = 0;
            for (int i = 0; i < len; ++i) idx[cnt++] = i;
            if (pm == 1) for (int i = 0; i < len; ++i) idx[i] = len - 1 - i;
            else if (pm == 2) { cnt = 0; for (int i = 0; i < len; ++i) idx[cnt++] = i; for (int i = len - 2; i >= 1 && cnt < 64; --i) idx[cnt++] = i; }
            else if (pm == 3) for (int i = len - 1; i > 0; --i) { const int j = (int) (rngSeq.uni() * (float) (i + 1)); std::swap(idx[i], idx[std::min(j, i)]); }
            for (int k = 0; k < cnt; ++k) { o2[k] = on[idx[k]]; s2.s[(size_t) k] = sd.s[(size_t) idx[k]]; }
            const SeqOut so = buildSeqTaps(o2, cnt, s2, stepIdx, dest, bpm, swing, human, rngSeq, fs, ts, used); capped |= so.capped; lim |= so.limited; cyc = std::max(cyc, so.cycleSamples);
        };
        if (p.get(gSeqOn) > 0.5f || anyMode(20)) { bool on[64]; for (int i = 0; i < 64; ++i) on[i] = ex.seq.s[(size_t) i].on; addSeq(on, (int) std::lround(p.get(gSeqLen)), ex.seq); }
        if (p.get(gEucOn) > 0.5f || anyMode(19)) { addSeq(bd.euc, std::max(1, std::min(64, (int) std::lround(p.get(gEucSteps)))), ex.seq); }
        if (anyMode(18)) { const int pat = (int) std::lround(p.get(engId(m0 == 18 ? 0 : 1, eTapPat))); const char* s = rhythmPattern(pat); bool on[64] = {}; for (int i = 0; i < 16; ++i) on[i] = s[i] == 'x'; SeqData flat; addSeq(on, 16, flat); }
        taps.setTaps(ts, p.get(gEvoOn) > 0.5f ? &ex.evo : nullptr); cycLen = cyc; if (cycPos >= cycLen) cycPos = 0; rngCycle.seed((uint32_t) p.get(gSeqSeed) + 7u);
        taps.redraw(rngCycle); activeTaps.store(taps.activeCount()); tapsCapped.store(capped || lim);
    }
    void configure(const Params& p, const Bundle& bd, const Extras& ex) {
        const double bpm = tempoBpm(p); currentBpm.store((float) bpm); bool lim = false; EngineCfg c[2]; const bool morph = p.get(gMorphOn) > 0.5f; const float mp = p.get(gMorph) * 0.01f;
        const bool frz = p.get(gFreeze) > 0.5f, inf = p.get(gInfinite) > 0.5f, bass = p.get(gBassProt) > 0.5f, evo = p.get(gEvoOn) > 0.5f; float pk[2], own[2]; bool spec_[2];
        for (int e = 0; e < 2; ++e) {
            auto g = [&](int k) { return p.get(engId(e, k)); }; EngineCfg& q = c[e];
            q.mode = (int) std::lround(g(eMode)); q.on = g(eOn) > 0.5f; q.timeMs = g(eTime);
            if (g(eSync) > 0.5f) { const TempoMs t = subdivisionMs(bpm, (int) std::lround(g(eSub)), kMaxDelayMs); q.timeMs = (float) t.ms; lim |= t.limited; }
            if (morph) { const float a = std::max(1.f, q.timeMs), b = std::max(1.f, g(eMorphB)); q.timeMs = a * std::pow(b / a, mp); }
            q.fb = g(eFb) * 0.01f; q.low = g(eLow); q.high = g(eHigh); q.res = g(eRes); q.modRate = g(eModRate); q.modDepth = g(eModDepth); q.speed = g(eSpeed); q.age = g(eAge) * 0.01f; q.wow = g(eWow); q.flutter = g(eFlutter);
            q.width = g(eWidth) * 0.01f; q.pan = g(ePan); q.level = g(eLevel) * 0.01f; q.ratio = g(eRatio); q.diffusion = g(eDiffusion); q.bits = g(eBits); q.srDiv = g(eSrDiv); q.pitch = g(ePitch); q.detune = g(eDetune);
            q.shimmer = g(eShimmer) * 0.01f; q.harm1 = g(eHarm1); q.harm2 = g(eHarm2); q.harmMix = g(eHarmMix) * 0.01f;
            q.grSize = g(eGrSize); q.grDens = g(eGrDens) * 0.01f; q.grJit = g(eGrJit) * 0.01f; q.grSpread = g(eGrSpread) * 0.01f; q.grMix = g(eGrMix) * 0.01f;
            q.revLen = g(eRevLen); q.revXf = g(eRevXf) * 0.01f; q.swell = g(eSwell) * 0.01f; q.swellTime = g(eSwellTime); q.freezeFade = g(eFreezeFade);
            for (int h = 0; h < 4; ++h) { q.hdOn[h] = g(eHd1On + h) > 0.5f; q.hdOff[h] = g(eHd1Off + h) * 0.01f; q.hdGain[h] = g(eHd1Gain + h); q.hdPan[h] = g(eHd1Pan + h); }
            q.noise = g(eNoise) * 0.01f; q.tone = g(eTone); q.drive = g(eDrive);
            for (int b = 0; b < 6; ++b) { q.spT[b] = g(eSpT1 + b); q.spF[b] = g(eSpF1 + b) * 0.01f; q.spG[b] = dbToLin(g(eSpG1 + b)); q.spOn[b] = g(eSpOn1 + b) > 0.5f; }
            for (int b = 0; b < 5; ++b) q.spX[b] = g(eSpX1 + b);
            q.freeze = frz; q.infinite = inf; q.bassProt = bass;
            if (evo) { q.evoBright = evoAt(ex.evo.c[1], 1.f); q.evoSat = evoAt(ex.evo.c[2], 1.f); }   // no laco do engine a evolucao entra como o valor FINAL da curva (taps usam a curva inteira)
            pk[e] = std::max(1.f, resPeakGain(std::max(0.1f, std::min(12.f, q.res))));
            // espectral: o laco proprio e o de cada banda (spF), e a saida soma as bandas (ganho ate soma dos spG): entram na norma como pior caso
            spec_[e] = spec(q.mode).spectral; const ModeSpec ms_ = spec(q.mode);
            if (ms_.heads) {   // cabecas somam no laco de feedback: o pior caso por canal e a soma dos ganhos (tambor: 4 x 0.5; fita multi-cabeca: ganho x pan)
                float sg = 0; if (ms_.drum) sg = 2.f; else for (int h = 0; h < 4; ++h) if (q.hdOn[h]) { const float ang = (q.hdPan[h] * 0.01f + 1.f) * (float) (kPi / 4); sg += dbToLin(q.hdGain[h]) * std::max(std::cos(ang), std::sin(ang)) * 1.41421356f; }
                pk[e] = std::max(1.f, pk[e] * sg); }
            own[e] = std::fabs(q.fb) * pk[e];
            if (spec_[e]) { float mf = 0, sg = 0; for (int b = 0; b < 6; ++b) if (q.spOn[b]) { mf = std::max(mf, std::fabs(q.spF[b])); sg += q.spG[b]; } own[e] = std::min(0.95f, mf); pk[e] = std::max(1.f, pk[e] * sg); }
        }
        routing = (int) std::lround(p.get(gRouting)); const bool cross = routing == Cross && !frz && !inf;
        float xab = cross ? p.get(engId(0, eXFb)) * 0.01f : 0.f, xba = cross ? p.get(engId(1, eXFb)) * 0.01f : 0.f;   // A->B e B->A
        // matriz de feedback: por linha, |fb proprio| x pico do filtro proprio + cross recebido x pico do filtro de origem <= 0.95  =>  norma infinito < 1
        float rowA = own[0] + xba * pk[1], rowB = own[1] + xab * pk[0];
        auto fit = [&](int e, float& cross, float row) { if (row <= 0.95f) return; if (spec_[e]) { cross = std::max(0.f, 0.95f - own[e]) / std::max(1.f, pk[1 - e]); return; } const float k = 0.95f / row; c[e].fb *= k; cross *= k; };
        fit(0, xba, rowA); fit(1, xab, rowB);
        const bool spill = p.get(gSpill) > 0.5f;
        for (int e = 0; e < 2; ++e) { eng[e].spill = spill; eng[e].setCfg(c[e]); lim |= eng[e].timeLimited(); }
        timeLimited.store(lim); unsupportedMode.store(!modeSupported(c[0].mode) || !modeSupported(c[1].mode));
        inTrim = dbToLin(p.get(gInTrim)); outTrim = dbToLin(p.get(gOutTrim)); mixT = p.get(gMix) * 0.01f; blendT = p.get(gBlend) * 0.01f; xabT = xab; xbaT = xba; duckT = p.get(gDuck) * 0.01f; vmixT = p.get(gValveMix) * 0.01f;
        atk = (float) (1.0 - std::exp(-1.0 / (std::max(0.1f, p.get(gDuckAtk)) * 0.001 * fs))); rel = (float) (1.0 - std::exp(-1.0 / (std::max(10.f, p.get(gDuckRel)) * 0.001 * fs)));
        const float xo = p.get(gCrossover); if (xo != cutOld) { cutOld = xo; for (int ch = 0; ch < 2; ++ch) for (int s = 0; s < 2; ++s) { lr[(size_t) (ch * 4 + s)].design(false, xo, fs); lr[(size_t) (ch * 4 + 2 + s)].design(true, xo, fs); } }
        // valvula
        const float drv = p.get(gDrive) * 0.01f; const int os = (int) std::lround(p.get(gOversample)); valveOn = drv > 0.f;
        if (valveOn) valve.setup(drv, p.get(gWarmth) * 0.01f, p.get(gBias) * 0.01f, (int) std::lround(p.get(gTubeChar)), os);
        const int L = valveOn ? (int) std::lround(ValveStage::latencyFor(std::max(0, std::min(3, os)))) : 0; if (L != latD) { latD = L; lat.store(L); }
        // taps
        const int m0 = c[0].mode, m1 = c[1].mode; tapsOn = p.get(gTapsOn) > 0.5f || p.get(gSeqOn) > 0.5f || p.get(gEucOn) > 0.5f || (m0 >= 17 && m0 <= 20) || (m1 >= 17 && m1 <= 20);
        uint64_t sg = 1469598103934665603ull; for (int k : { gBpm, gTempoSrc, gSeqOn, gSeqLen, gSeqSwing, gSeqHuman, gSeqStep, gSeqMode, gSeqDest, gEucOn, gEucSteps, gEucHits, gEucRot, gSeqSeed, gEvoOn, gTapsOn }) sg = mixh(sg, p.get(k));
        sg = mixh(sg, (float) m0); sg = mixh(sg, (float) m1); sg = mixh(sg, p.get(engId(0, eTapPat))); sg = mixh(sg, p.get(engId(1, eTapPat))); sg = mixh(sg, (float) bpm);
        { uint64_t a; const void* q = &ex; std::memcpy(&a, &q, sizeof a); sg ^= a * 0x9e3779b97f4a7c15ull; }
        if (sg != lastSig) { lastSig = sg; pendingTaps = true; }
        if (pendingTaps && tapsOn && (cycLen <= 0 || first)) rebuildTaps(p, bd, ex);   // sem ciclo em andamento: aplica ja; com ciclo: espera a fronteira
        if (!tapsOn) { pendingTaps = false; cycLen = 0; }
        if (first) { sIn.snap(inTrim); sOut.snap(outTrim); sMix.snap(mixT); sBlend.snap(blendT); sXab.snap(xab); sXba.snap(xba); sDuck.snap(duckT); sVmix.snap(vmixT); first = false; }
    }
    float lowpass(int ch, float x) { return lr[(size_t) (ch * 4 + 1)].tick(lr[(size_t) (ch * 4)].tick(x)); }
    float highpass(int ch, float x) { return lr[(size_t) (ch * 4 + 3)].tick(lr[(size_t) (ch * 4 + 2)].tick(x)); }
    // atraso curto (<= 63 amostras) para alinhar dry e wet nao processado com a latencia da valvula
    struct Lat { float b[2][64] = {}; unsigned w = 0; void clear() { std::memset(b, 0, sizeof b); w = 0; } void push(float x, float y) { b[0][w & 63] = x; b[1][w & 63] = y; ++w; } void get(int d, float& x, float& y) const { const unsigned i = (w - 1 - (unsigned) d) & 63; x = b[0][i]; y = b[1][i]; } };
    void latClear() { latDry.clear(); latWet.clear(); }
    double fs = 48000; Engine eng[2]; TapBank taps; ValveStage valve; Mailbox<Bundle> box; Mailbox<Extras> extBox; bool first = true;
    Smooth sIn, sOut, sMix, sBlend, sXab, sXba, sDuck, sVmix; float inTrim = 1, outTrim = 1, mixT = 0.35f, blendT = 0.5f, xabT = 0, xbaT = 0, duckT = 0, vmixT = 1, atk = 0.01f, rel = 0.001f, env = 0, pg = 1; int routing = 0;
    std::array<Biquad, 8> lr; float cutOld = -1; std::atomic<float> hostBpm{0.f}, tapBpm{0.f}; std::atomic<int> req{0}, lat{0}; State state = Run; bool pendingRelease = false; size_t posA = 0, posB = 0, posT = 0;
    bool valveOn = false, tapsOn = false, pendingTaps = false; int latD = 0; uint64_t lastSig = ~0ull; double cycPos = 0, cycLen = 0; Rng rngSeq, rngCycle; Lat latDry, latWet;
    double tapIv[4] = {}, tapLast = 0; int tapN = 0;
};
} // namespace chronos
