#pragma once
// CHRONOS DELAY - processador (fase 1). Fluxo: input trim -> engines A/B (roteamento) -> wet (blend) + taps -> ducking -> dry/wet -> output trim.
// O dry NAO passa pelo feedback. Latencia: 0 (nenhum modo da fase 1 adiciona latencia). Sem alocacao/lock/log/disco em process().
#include "Engine.h"
#include "TapBank.h"
#include "TempoClock.h"
namespace chronos {
class Processor {
public:
    // ---- thread de UI/host ----
    void prepare(double fs_, int /*maxBlock*/) {
        fs = fs_; eng[0].prepare(fs, 101); eng[1].prepare(fs, 202); taps.prepare(fs); for (Smooth* s : { &sIn, &sOut, &sMix, &sBlend, &sXab, &sXba, &sDuck }) s->setTime(fs, 0.010);
        box.publish(Params::defaults()); tapBox.publish(TapSet()); first = true; reset();
    }
    void reset() { eng[0].reset(); eng[1].reset(); taps.clear(); for (auto& b : lr) b.clear(); env = 0; pg = 1; state = Run; pendingRelease = false; sanitized.store(0); first = true; cutOld = -1; }
    void setParams(const Params& p) { box.publish(p); }
    void setTaps(const TapSet& s) { tapBox.publish(s); }
    void setHostTempo(double bpm, bool valid) { hostBpm.store(valid ? (float) bpm : 0.f); }
    void panic() { req.store(1); }          // rampa para zero, depois limpa os buffers em etapas; so volta com panicRelease()
    void panicRelease() { req.store(2); }
    int latencySamples() const { return 0; }
    // ---- diagnostico (so leitura) ----
    std::atomic<int> sanitized{0};          // amostras de saida invalidas (NaN/Inf/absurdas) que foram zeradas: deve ficar em 0
    std::atomic<bool> timeLimited{false}, unsupportedMode{false}, panicked{false};

    void process(float* l, float* r, int n) noexcept {
        const Params& p = box.read(); const TapSet& ts = tapBox.read(); if (&ts != lastTaps) { lastTaps = &ts; taps.setTaps(ts); }   // slot novo = publicacao nova
        configure(p);
        const int rq = req.exchange(0); if (rq == 1) { state = Ramp; pendingRelease = false; panicked.store(true); } else if (rq == 2 && state != Run) pendingRelease = true;
        if (state == Muted && pendingRelease) { state = Release; pendingRelease = false; }
        for (int i = 0; i < n; ++i) {
            const float inG = sIn.tick(inTrim), outG = sOut.tick(outTrim), mx = sMix.tick(mixT), bl = sBlend.tick(blendT), xab = sXab.tick(xabT), xba = sXba.tick(xbaT), dk = sDuck.tick(duckT);
            if (state == Ramp) { pg = std::max(0.f, pg - 1.f / (0.05f * (float) fs)); if (pg <= 0.f) { state = Clearing; posA = posB = posT = 0; } } else if (state == Release) { pg = std::min(1.f, pg + 1.f / (0.02f * (float) fs)); if (pg >= 1.f) { state = Run; panicked.store(false); } }
            const float dL = l[i] * inG, dR = r[i] * inG;
            const float a = std::max(std::fabs(dL), std::fabs(dR)); env += (a - env) * (a > env ? atk : rel);
            float aL, aR, bL, bR, wl = 0, wr = 0;
            switch (routing) {
            case Series: eng[0].tick(dL, dR, pg, aL, aR); eng[1].tick(aL, aR, pg, bL, bR); { const float ga = std::cos(bl * (float) kPi * 0.5f), gb = std::sin(bl * (float) kPi * 0.5f); wl = aL * ga + bL * gb; wr = aR * ga + bR * gb; } break;
            case Split: { const float lowL = lowpass(0, dL), lowR = lowpass(1, dR), hiL = highpass(0, dL), hiR = highpass(1, dR);
                eng[0].tick(lowL, lowR, pg, aL, aR); eng[1].tick(hiL, hiR, pg, bL, bR); wl = aL + bL; wr = aR + bR; } break;
            default: {   // Parallel e Cross: cross-feedback usa a saida da amostra ANTERIOR (atraso minimo de 1 amostra, sem laco de latencia zero)
                const float pAL = eng[0].rawL, pAR = eng[0].rawR;   // saida de A da amostra anterior
                eng[0].tick(dL + xba * eng[1].rawL, dR + xba * eng[1].rawR, pg, aL, aR); eng[1].tick(dL + xab * pAL, dR + xab * pAR, pg, bL, bR);
                const float ga = std::cos(bl * (float) kPi * 0.5f), gb = std::sin(bl * (float) kPi * 0.5f); wl = aL * ga + bL * gb; wr = aR * ga + bR * gb; } break; }
            float tl, tr; taps.tick(0.5f * (dL + dR), tl, tr); wl += tl; wr += tr;
            const float duck = 1.f - dk * std::min(1.f, env * 4.f); wl *= duck * pg; wr *= duck * pg;
            const float cm = mx >= 0.9999f ? 0.f : std::cos(mx * (float) kPi * 0.5f), sm = std::sin(mx * (float) kPi * 0.5f);
            float oL = (dL * cm + wl * sm) * outG, oR = (dR * cm + wr * sm) * outG;
            if (!(std::fabs(oL) < 1e4f) || !(std::fabs(oR) < 1e4f)) { oL = oR = 0; sanitized.fetch_add(1, std::memory_order_relaxed); }
            l[i] = oL; r[i] = oR;
        }
        if (state == Clearing) {   // limpa os buffers em etapas de 4096 amostras por bloco (nunca tudo de uma vez no callback)
            const size_t chunk = 4096; const bool a = eng[0].clearChunk(posA, chunk), b = eng[1].clearChunk(posB, chunk), t = taps.clearChunk(posT, chunk);
            if (a && b && t) { eng[0].resetStates(); eng[1].resetStates(); for (auto& q : lr) q.clear(); env = 0; state = Muted; if (pendingRelease) { state = Release; pendingRelease = false; } }
        }
    }
private:
    enum State { Run, Ramp, Clearing, Muted, Release };
    void configure(const Params& p) {
        const float hb = hostBpm.load(); const double bpm = hb > 0.f ? hb : (double) p.get(gBpm); bool lim = false; EngineCfg c[2];
        for (int e = 0; e < 2; ++e) {
            auto g = [&](int k) { return p.get(engId(e, k)); }; EngineCfg& q = c[e];
            q.mode = (int) std::lround(g(eMode)); q.on = g(eOn) > 0.5f; q.timeMs = g(eTime);
            if (g(eSync) > 0.5f) { const TempoMs t = subdivisionMs(bpm, (int) std::lround(g(eSub)), kMaxDelayMs); q.timeMs = (float) t.ms; lim |= t.limited; }
            q.fb = g(eFb) * 0.01f; q.low = g(eLow); q.high = g(eHigh); q.modRate = g(eModRate); q.modDepth = g(eModDepth); q.speed = g(eSpeed); q.age = g(eAge) * 0.01f; q.wow = g(eWow); q.flutter = g(eFlutter); q.width = g(eWidth) * 0.01f; q.pan = g(ePan); q.level = g(eLevel) * 0.01f;
        }
        routing = (int) std::lround(p.get(gRouting)); const bool cross = routing == Cross;
        float xab = cross ? p.get(engId(0, eXFb)) * 0.01f : 0.f, xba = cross ? p.get(engId(1, eXFb)) * 0.01f : 0.f;   // A->B e B->A
        // matriz de feedback: soma por linha (|fb proprio| + cross recebido) <= 0.95  =>  norma infinito < 1 (estavel mesmo com filtros e saturacao de ganho <= 1)
        float rowA = std::fabs(c[0].fb) + xba, rowB = std::fabs(c[1].fb) + xab;
        if (rowA > 0.95f) { const float k = 0.95f / rowA; c[0].fb *= k; xba *= k; } if (rowB > 0.95f) { const float k = 0.95f / rowB; c[1].fb *= k; xab *= k; }
        for (int e = 0; e < 2; ++e) { eng[e].setCfg(c[e]); lim |= eng[e].timeLimited(); } timeLimited.store(lim); unsupportedMode.store(!modeSupported(c[0].mode) || !modeSupported(c[1].mode));
        inTrim = dbToLin(p.get(gInTrim)); outTrim = dbToLin(p.get(gOutTrim)); mixT = p.get(gMix) * 0.01f; blendT = p.get(gBlend) * 0.01f; xabT = xab; xbaT = xba; duckT = p.get(gDuck) * 0.01f;
        atk = (float) (1.0 - std::exp(-1.0 / (std::max(0.1f, p.get(gDuckAtk)) * 0.001 * fs))); rel = (float) (1.0 - std::exp(-1.0 / (std::max(10.f, p.get(gDuckRel)) * 0.001 * fs)));
        const float xo = p.get(gCrossover); if (xo != cutOld) { cutOld = xo; for (int ch = 0; ch < 2; ++ch) for (int s = 0; s < 2; ++s) { lr[(size_t) (ch * 4 + s)].design(false, xo, fs); lr[(size_t) (ch * 4 + 2 + s)].design(true, xo, fs); } }
        if (first) { sIn.snap(inTrim); sOut.snap(outTrim); sMix.snap(mixT); sBlend.snap(blendT); sXab.snap(xab); sXba.snap(xba); sDuck.snap(duckT); first = false; }
    }
    float lowpass(int ch, float x) { return lr[(size_t) (ch * 4 + 1)].tick(lr[(size_t) (ch * 4)].tick(x)); }
    float highpass(int ch, float x) { return lr[(size_t) (ch * 4 + 3)].tick(lr[(size_t) (ch * 4 + 2)].tick(x)); }
    double fs = 48000; Engine eng[2]; TapBank taps; Mailbox<Params> box; Mailbox<TapSet> tapBox; bool first = true;
    Smooth sIn, sOut, sMix, sBlend, sXab, sXba, sDuck; float inTrim = 1, outTrim = 1, mixT = 0.35f, blendT = 0.5f, xabT = 0, xbaT = 0, duckT = 0, atk = 0.01f, rel = 0.001f, env = 0, pg = 1; int routing = 0;
    std::array<Biquad, 8> lr; float cutOld = -1; std::atomic<float> hostBpm{0.f}; std::atomic<int> req{0}; State state = Run; bool pendingRelease = false; size_t posA = 0, posB = 0, posT = 0; const TapSet* lastTaps = nullptr;
};
} // namespace chronos
