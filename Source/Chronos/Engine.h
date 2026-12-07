#pragma once
// Um engine temporal (A ou B). Os 30 modos da especificacao sao CONFIGURACOES (tabela spec()) sobre modulos compartilhados, nao 30 copias.
// Estabilidade: filtros do laco tem pico de ganho conhecido (loopPeakGain) que o Processor inclui na norma da matriz de feedback; saturacoes e limitador tem inclinacao <= 1.
// Freeze/Infinite sao estados especificos (feedback ~0.9995 com limitador e controle de energia), nao "feedback acima de 100%".
#include "Dsp.h"
#include "Modules.h"
#include "Params.h"
namespace chronos {
struct EngineCfg {
    int mode = 9; bool on = true; float timeMs = 375, fb = 0.35f, low = 20, high = 18000, res = 0.707f, modRate = 0.3f, modDepth = 0, speed = 1, age = 0, wow = 0, flutter = 0, width = 1, pan = 0, level = 1;
    float ratio = 1.5f, diffusion = 0, bits = 24, srDiv = 1, pitch = 0, detune = 0, shimmer = 0.5f, harm1 = 7, harm2 = 12, harmMix = 0.5f;
    float grSize = 120, grDens = 0.75f, grJit = 0.3f, grSpread = 1, grMix = 0.5f, revLen = 400, revXf = 0.2f, swell = 0.5f, swellTime = 1000, freezeFade = 2.5f;
    bool hdOn[4] = { true, false, false, false }; float hdOff[4] = { 0.25f, 0.5f, 0.75f, 1.f }, hdGain[4] = { 0, 0, 0, 0 }, hdPan[4] = { 0, 0, 0, 0 };
    float noise = 0, tone = 0, drive = 0, evoBright = 1, evoSat = 0;
    float spT[6] = { 375, 500, 625, 750, 875, 1000 }, spF[6] = { 0.25f, 0.35f, 0.45f, 0.55f, 0.65f, 0.75f }, spG[6] = { 1, 1, 1, 1, 1, 1 }; bool spOn[6] = { true, true, true, true, true, true }; float spX[5] = { 80, 250, 1000, 3000, 8000 };
    bool freeze = false, infinite = false, bassProt = false;
};
struct ModeSpec { bool bbd = false, tape = false, tube = false, oil = false, vdig = false, studio = false, heads = false, drum = false, ratioDelay = false, dual = false, pingpong = false, crossLR = false, duck = false,
    reverse = false, swell = false, shimmer = false, harmonic = false, granular = false, spectral = false, diffuse = false, glitch = false, infinite = false, hybrid = false, slap = false, tapMode = false; float hiCap = 20000.f, satK = 0.f; };
inline ModeSpec spec(int m) {
    ModeSpec s; switch (m) {
    case 1: s.bbd = true; s.hiCap = 6000; s.satK = 1.5f; break;
    case 2: s.bbd = true; s.hiCap = 3500; s.satK = 2.5f; break;
    case 3: s.tube = true; s.hiCap = 8000; s.satK = 1.8f; break;
    case 4: s.tape = true; break;
    case 5: s.heads = true; s.tape = true; break;
    case 6: s.heads = true; s.drum = true; s.hiCap = 9000; s.satK = 1.3f; break;
    case 7: s.oil = true; s.hiCap = 3000; s.satK = 1.8f; break;
    case 8: s.vdig = true; break;
    case 10: s.studio = true; break;
    case 11: s.dual = true; break;
    case 12: s.pingpong = true; break;
    case 13: s.slap = true; break;
    case 14: s.ratioDelay = true; break;
    case 15: s.crossLR = true; break;
    case 16: s.duck = true; break;
    case 17: case 18: case 19: case 20: s.tapMode = true; break;
    case 21: s.reverse = true; break;
    case 22: s.swell = true; break;
    case 23: s.shimmer = true; break;
    case 24: s.harmonic = true; break;
    case 25: s.granular = true; break;
    case 26: s.spectral = true; break;
    case 27: s.diffuse = true; break;
    case 28: s.glitch = true; break;
    case 29: s.infinite = true; break;
    case 30: s.hybrid = true; s.hiCap = 10000; s.satK = 1.5f; break;
    default: break; }                       // 9 Crystal Digital: transparente
    return s;
}
inline bool modeSupported(int m) { return m >= 1 && m <= 30; }
inline float resPeakGain(float q) { return q <= 0.7072f ? 1.f : q / std::sqrt(1.f - 1.f / (4.f * q * q)); }   // pico do passa-baixas de 2a ordem com Q

class Engine {
public:
    void prepare(double fs_, uint32_t seed) {
        fs = fs_; cap = (size_t) std::ceil((kMaxDelayMs + 60.0) * 0.001 * fs) + 8; rng.seed(seed);
        for (auto& c : ch) { c.line.prepare(cap); c.rev.prepare((size_t) (4.0 * fs) + 16); c.ps.prepare(fs); c.h1.prepare(fs); c.h2.prepare(fs); c.shim.prepare(fs); c.diff.prepare(fs, (int) seed); c.quant.prepare(fs); c.comp.prepare(fs); for (auto& b : c.band) b.prepare((size_t) (4.0 * fs) + 8); }
        bands.prepare(fs); bandsR.prepare(fs); grains.reserve(kMaxGrains);
        for (Smooth* s : { &sFb, &sLvl, &sW, &sP, &sActIn, &sActOut, &sGate }) s->setTime(fs, 0.010);
        reset();
    }
    void reset() { for (auto& c : ch) { std::fill(c.line.b.begin(), c.line.b.end(), 0.f); std::fill(c.rev.b.begin(), c.rev.b.end(), 0.f); for (auto& b : c.band) std::fill(b.b.begin(), b.b.end(), 0.f); } resetStates(); first = true; }
    void resetStates() {
        for (auto& c : ch) { c.hp = c.lp = c.dc = c.tilt = c.bp = OnePole(); c.lpq.clear(); c.ps.reset(); c.h1.reset(); c.h2.reset(); c.diff.reset(); c.quant.reset(); c.comp.prepare(fs); c.shim.reset(); c.raw = 0; }
        bands.reset(); bandsR.reset(); lfo = wowPh = flutPh = 0; noise = oil = 0; grains.clear(); grTimer = 0; glActive = false; swellT = 1e9; swellEnv = 0; loopEnv = 0; revPhase[0] = revPhase[1] = 0; revActive[0] = revActive[1] = false; revCount = 0; rawL = rawR = 0;
    }
    // limpa TODOS os buffers do engine em etapas: cada chamada zera [pos, pos+cnt) de cada um; devolve true quando o maior terminou
    bool clearChunk(size_t& pos, size_t cnt) {
        auto z = [&](std::vector<float>& v) { const size_t e = std::min(v.size(), pos + cnt); for (size_t i = pos; i < e; ++i) v[i] = 0.f; };
        for (auto& c : ch) { z(c.line.b); z(c.rev.b); for (auto& bd : c.band) z(bd.b); }
        pos += cnt; return pos >= bufferSize();
    }
    size_t bufferSize() const { size_t m = ch[0].line.size(); m = std::max(m, ch[0].rev.size()); for (auto& bd : ch[0].band) m = std::max(m, bd.size()); return m; }
    float loopPeakGain() const { return gpeak; }                                          // pico de ganho dos filtros do laco (>= 1): entra na norma da matriz de feedback
    bool isTapMode() const { return sp.tapMode; }
    bool timeLimited() const { return limited; }

    void setCfg(const EngineCfg& c0) {
        cfg = c0; if (!modeSupported(cfg.mode)) cfg.mode = 9; sp = spec(cfg.mode);
        float tms = cfg.timeMs; if (sp.slap) tms = std::min(tms, 200.f);
        const double spd = sp.tape && !sp.heads ? std::max(0.25, std::min(4.0, (double) cfg.speed)) : (sp.heads && sp.tape ? std::max(0.25, std::min(4.0, (double) cfg.speed)) : 1.0);
        const double base = (double) tms * 0.001 * fs / spd, lim = (double) cap - 70.0 * 0.001 * fs;
        limited = base > lim || (sp.dual && base * cfg.ratio > lim) || (sp.ratioDelay && base * 4.0 > lim); tgtD = std::min(base, lim);
        float hiCap = sp.hiCap; if (sp.tape && !sp.heads) hiCap = 12000.f - 8000.f * cfg.age; else if (sp.heads && sp.tape) hiCap = 12000.f - 8000.f * cfg.age;
        if (sp.hybrid) hiCap = 10000.f;
        float tgtLow = cfg.low; if (sp.bbd && cfg.mode == 2) tgtLow = std::max(tgtLow, 120.f); if (cfg.bassProt) tgtLow = std::max(tgtLow, 120.f);
        const float evoC = 20000.f * std::pow(0.25f, 1.f - std::max(0.f, std::min(1.f, cfg.evoBright))); (void) evoC;
        float tgtHigh = std::min(std::min(cfg.high, hiCap), 20000.f * (0.25f + 0.75f * std::max(0.f, std::min(1.f, cfg.evoBright))));
        const float q = std::max(0.1f, std::min(12.f, cfg.res)); gpeak = resPeakGain(q);
        if (first) { dSm = tgtD; cutLow = tgtLow; cutHigh = tgtHigh; sFb.snap(cfg.fb); sLvl.snap(cfg.level); sW.snap(cfg.width); sP.snap(cfg.pan); sActIn.snap(cfg.on ? 1.f : 0.f); sActOut.snap(cfg.on ? 1.f : 0.f); sGate.snap(1.f); first = false; }
        else { cutLow += (tgtLow - cutLow) * 0.35f; cutHigh += (tgtHigh - cutHigh) * 0.35f; }
        hpBy = cutLow <= 20.5f; lpBy = cutHigh >= 19500.f && q <= 0.7072f;
        for (auto& c : ch) { if (!hpBy) c.hp.setCut(cutLow, fs); if (!lpBy) c.lpq.design(false, std::min<double>(cutHigh, 0.45 * fs), fs, q); c.dc.setCut(10.0, fs); c.bp.setCut(120.0, fs); c.tilt.setCut(1000.0, fs); }
        const bool needTone = std::fabs(cfg.tone) > 0.5f; toneOn = needTone; tone = cfg.tone * 0.01f;
        std::array<float, 5> x; for (int i = 0; i < 5; ++i) x[(size_t) i] = cfg.spX[i]; if (sp.spectral && (x != lastX)) { bands.setCrossovers(x); bandsR.setCrossovers(x); lastX = x; }
        ps1.st = cfg.pitch; for (auto& c : ch) { c.ps.setSemitones(cfg.pitch, cfg.detune); c.h1.setSemitones(cfg.harm1); c.h2.setSemitones(cfg.harm2); c.shim.setSemitones(std::fabs(cfg.pitch) < 0.01f ? 12.f : cfg.pitch, cfg.detune); }
        dCoef = 1.0 - std::exp(-1.0 / ((sp.tape ? 0.040 : 0.020) * fs)); gateCoef = (float) (1.0 - std::exp(-1.0 / (std::max(0.05f, cfg.freezeFade) * fs)));
    }
    // inL/inR ja incluem o cross-feedback. inEnv: envelope da ENTRADA (ducking/swelling). fbScale: rampa do PANIC.
    void tick(float inL, float inR, float fbScale, float inEnv, float& oL, float& oR) {
        const bool frozen = cfg.freeze, inf = cfg.infinite || sp.infinite;
        const float actIn = sActIn.tick(cfg.on ? 1.f : 0.f), actOut = sActOut.tick(cfg.on || spill ? 1.f : 0.f), lvl = sLvl.tick(cfg.level), wd = sW.tick(cfg.width), pn = sP.tick(cfg.pan);
        float fbT = cfg.fb; if (sp.slap) fbT = std::max(-0.2f, std::min(0.2f, fbT)); if (inf || frozen) fbT = 0.9995f;   // estados Freeze/Infinite: sustentacao controlada
        const float fb = sFb.tick(fbT) * fbScale;
        gate += ((frozen ? 0.f : 1.f) - gate) * gateCoef; const float gIn = gate * actIn;
        if (sp.tapMode) { oL = oR = 0; rawL = rawR = 0; for (auto& c : ch) c.line.push(0.f); return; }   // modos de taps: a saida vem do TapBank (Processor)
        dSm += (tgtD - dSm) * dCoef; const double msS = 0.001 * fs; double mod = 0.0;
        { const float dep = (sp.drum ? std::max(cfg.modDepth, 20.f) : cfg.modDepth); lfo += cfg.modRate / fs; if (lfo >= 1.0) lfo -= 1.0; mod += std::sin(2 * kPi * lfo) * (dep * 0.04) * 4.0 * msS; }
        if (sp.tape) {
            wowPh += 0.6 / fs; flutPh += 7.3 / fs; if (wowPh >= 1) wowPh -= 1; if (flutPh >= 1) flutPh -= 1; noise += (rng.bi() - noise) * 0.002f;
            mod += (cfg.wow * 0.01 * 1.5 * std::sin(2 * kPi * wowPh) + cfg.flutter * 0.01 * 0.25 * (0.7 * std::sin(2 * kPi * flutPh) + 8.0 * noise)) * msS;
        }
        if (sp.oil) { oil += (rng.bi() - oil) * 0.0008f; mod += (double) oil * std::max(cfg.modDepth, 35.f) * 0.01 * 6.0 * 8.0 * msS; }   // modulacao irregular suavizada
        const double dL = std::max(2.0, dSm + mod); double dR = dL;
        if (sp.dual) dR = std::min((double) cap - 70.0 * msS, dL * (double) cfg.ratio); else if (sp.ratioDelay) { static const float rt[11] = { 0.25f, 1.f / 3, 0.5f, 2.f / 3, 0.75f, 1.f, 4.f / 3, 1.5f, 2.f, 3.f, 4.f }; int k = 0; float bd = 1e9f; for (int i = 0; i < 11; ++i) { const float e = std::fabs(rt[i] - cfg.ratio); if (e < bd) { bd = e; k = i; } } dR = std::max(2.0, dL * (double) rt[k]); }
        float y[2]; float in[2] = { inL, inR }; const double dd[2] = { dL, dR };
        if (sp.spectral) { spectralTick(inL, inR, gIn, fbScale, y); }
        else {
            for (int c = 0; c < 2; ++c) {
                float v;
                if (sp.heads) {
                    float acc = 0;
                    for (int h = 0; h < 4; ++h) {
                        if (sp.drum) { acc += ch[c].line.read(std::max(2.0, dd[c] * (0.25 * (h + 1)))) * 0.5f; continue; }   // tambor: 4 cabecas igualmente espacadas
                        if (!cfg.hdOn[h]) continue;
                        const float ang = (cfg.hdPan[h] * 0.01f + 1.f) * (float) (kPi / 4), pg = (c == 0 ? std::cos(ang) : std::sin(ang)) * 1.41421356f;
                        acc += ch[c].line.read(std::max(2.0, dd[c] * (double) cfg.hdOff[h])) * dbToLin(cfg.hdGain[h]) * pg;
                    }
                    v = acc;
                }
                else v = ch[c].line.read(dd[c]);
                y[c] = v;
            }
            if (sp.granular) granularTick(y, dL);
            if (sp.reverse) reverseTick(y);
            if (sp.glitch) glitchTick(y, dL);
        }
        // pos-processamento do wet (nao entra no laco, exceto quando indicado)
        float w[2], f[2];
        for (int c = 0; c < 2; ++c) {
            Ch& C = ch[c]; float x = y[c];
            if (sp.diffuse || sp.hybrid || cfg.diffusion > 0.f) x = C.diff.tick(x, std::max(cfg.diffusion * 0.01f, sp.diffuse ? 0.6f : (sp.hybrid ? 0.4f : 0.f)));
            if (!hpBy) x = C.hp.hp(x);
            if (!lpBy) x = C.lpq.tick(x);
            if (toneOn) { const float lo = C.tilt.lp(x), hi = x - lo; x = tone >= 0 ? hi + lo * (1.f - tone * 0.6f) : lo + hi * (1.f + tone * 0.8f); }
            if (sp.bbd || sp.oil || sp.drum) x = std::tanh(sp.satK * x) / sp.satK;
            else if (sp.tape) { const float k = 1.f + 2.f * cfg.age + 1.5f * cfg.drive * 0.01f; x = std::tanh(k * x) / k; }
            else if (sp.tube) { const float k = sp.satK, b = 0.15f; x = C.dc.hp((std::tanh(k * (x + b)) - std::tanh(k * b)) / k); }
            else if (sp.hybrid) { x = std::tanh(sp.satK * x) / sp.satK; }
            if (cfg.evoSat > 0.f) { const float k = 1.f + 2.f * cfg.evoSat; x = std::tanh(k * x) / k; }
            if (cfg.drive > 0.f && !sp.tape) { const float k = 1.f + cfg.drive * 0.03f; x = std::tanh(k * x) / k; }
            if (sp.vdig) x = C.quant.tick(x, (int) std::lround(cfg.bits), (int) std::lround(cfg.srDiv));
            if (sp.studio) x = C.comp.tick(x);
            C.raw = x; w[c] = x;
            float fv = softLimit(x); if (sp.shimmer || sp.hybrid) { const float mix = sp.hybrid ? 0.25f : cfg.shimmer; fv = fv * (1.f - mix) + C.shim.tick(fv) * mix; }
            f[c] = fv * fb;
        }
        // energia: o laco infinito reduz a entrada conforme o nivel interno cresce (controle de energia)
        float inGain = gIn; if (inf) { const float pk = std::max(std::fabs(w[0]), std::fabs(w[1])); loopEnv += (pk - loopEnv) * (pk > loopEnv ? 0.01f : 0.0005f); inGain *= std::max(0.05f, 1.f - loopEnv); }
        if (sp.pingpong) { const float m = 0.5f * (in[0] + in[1]) * inGain; ch[0].line.push(m + f[1]); ch[1].line.push(f[0]); }
        else if (sp.crossLR) { ch[0].line.push(in[0] * inGain + f[1]); ch[1].line.push(in[1] * inGain + f[0]); }
        else { ch[0].line.push(in[0] * inGain + f[0]); ch[1].line.push(in[1] * inGain + f[1]); }
        rawL = w[0]; rawR = w[1];
        // saida: harmonicos, pitch do wet, ganho de crescimento (swelling), ducking de modo, ruido de fita
        float o[2] = { w[0], w[1] };
        for (int c = 0; c < 2; ++c) {
            Ch& C = ch[c]; float x = o[c];
            if (sp.harmonic) x += cfg.harmMix * 0.5f * (C.h1.tick(x) + C.h2.tick(x));
            if (std::fabs(cfg.pitch) >= 0.01f && !sp.shimmer) x = C.ps.tick(x); else if (std::fabs(cfg.detune) >= 0.01f && !sp.shimmer) x = C.ps.tick(x);
            if (sp.tape && cfg.noise > 0.f) x += rng.bi() * cfg.noise * 0.00003f * 100.f;
            o[c] = x;
        }
        if (sp.swell) { const float lvlIn = std::max(std::fabs(inL), std::fabs(inR)); swellEnv += (lvlIn - swellEnv) * 0.0005f; if (lvlIn > 0.02f && lvlIn > 4.f * swellEnv) swellT = 0; swellT += 1.0; const float r = (float) std::min(1.0, swellT / (cfg.swellTime * msS)); const float g = (1.f - cfg.swell) + cfg.swell * r; o[0] *= g; o[1] *= g; }
        if (sp.duck) { const float g = 1.f - 0.8f * std::min(1.f, inEnv * 4.f); o[0] *= g; o[1] *= g; }
        float M = 0.5f * (o[0] + o[1]), S = 0.5f * (o[0] - o[1]) * wd; const float yl = M + S, yr = M - S;
        const float a = (pn * 0.01f + 1.f) * (float) (kPi / 4), g = lvl * actOut; oL = yl * std::cos(a) * 1.41421356f * g; oR = yr * std::sin(a) * 1.41421356f * g;
    }
    // estagio de saida compartilhado com os taps deste engine (nivel, filtros, pan e habilitacao do engine)
    float rawL = 0, rawR = 0; bool spill = true;
private:
    static constexpr int kMaxGrains = 48;
    struct Ch { FractionalDelay line, rev; PitchShifter ps, h1, h2, shim; Diffuser diff; Quantizer quant; SoftCompressor comp; OnePole hp, lp, dc, tilt, bp; Biquad lpq; float raw = 0; std::array<FractionalDelay, 6> band; std::array<float, 6> dummy{}; };
    struct Grain { double delay; double pos; double len; float pan; };
    void granularTick(float* y, double d) {
        // agenda graos: intervalo = tamanho / sobreposicao (densidade 0..100% => 1..8 graos sobrepostos); cada grao le a linha a um atraso fixo (d +- jitter) com janela de Hann
        const double len = std::max(10.0, (double) cfg.grSize) * 0.001 * fs; const double overlap = 1.0 + 7.0 * (double) cfg.grDens; const double interval = len / overlap;
        grTimer -= 1.0; if (grTimer <= 0 && (int) grains.size() < kMaxGrains) { Grain g; g.delay = std::max(2.0, d + (double) rng.bi() * cfg.grJit * 0.5 * len); g.pos = 0; g.len = len; g.pan = rng.bi() * cfg.grSpread; grains.push_back(g); grTimer += interval * (1.0 + 0.3 * rng.bi() * cfg.grJit); }
        float aL = 0, aR = 0; const float norm = 1.f / std::sqrt((float) overlap);
        for (size_t i = 0; i < grains.size();) { Grain& g = grains[i]; const float w = 0.5f - 0.5f * std::cos(2 * kPi * g.pos / g.len); const float sL = ch[0].line.read(g.delay) * w, sR = ch[1].line.read(g.delay) * w; const float a = (g.pan * 0.5f + 0.5f) * (float) (kPi / 2); aL += sL * std::cos(a) * 1.41421356f * 0.7071f * 1.f; aR += sR * std::sin(a) * 1.41421356f * 0.7071f; g.pos += 1.0; if (g.pos >= g.len) { grains[i] = grains.back(); grains.pop_back(); } else ++i; }
        y[0] = y[0] * (1.f - cfg.grMix) + aL * norm * cfg.grMix * 1.f; y[1] = y[1] * (1.f - cfg.grMix) + aR * norm * cfg.grMix * 1.f;
    }
    void reverseTick(float* y) {
        // dois leitores com janela trapezoidal (rampa = revXf), um novo a cada (len - rampa): le o historico do proprio wet de tras para frente
        const double len = std::max(20.0, (double) cfg.revLen) * 0.001 * fs, ramp = std::max(2.0, len * (double) cfg.revXf), hop = len - ramp;
        for (int c = 0; c < 2; ++c) ch[c].rev.push(y[c]);
        revCount += 1.0; if (revCount >= hop) { revCount -= hop; const int k = revActive[0] ? 1 : 0; revActive[(size_t) k] = true; revPhase[(size_t) k] = 0; revStart[(size_t) k] = (double) ch[0].rev.w; }
        float o[2] = { 0, 0 };
        for (int k = 0; k < 2; ++k) { if (!revActive[(size_t) k]) continue; const double p = revPhase[(size_t) k]; const float w = (float) std::min({ 1.0, p / ramp, (len - p) / ramp }); for (int c = 0; c < 2; ++c) o[c] += ch[c].rev.at((size_t) (revStart[(size_t) k] - 1.0 - p)) * std::max(0.f, w); revPhase[(size_t) k] += 1.0; if (revPhase[(size_t) k] >= len) revActive[(size_t) k] = false; }
        y[0] = o[0]; y[1] = o[1];
    }
    void glitchTick(float* y, double d) {
        // a cada periodo (= tempo) pode disparar um stutter: repete o ultimo trecho (periodo/4) ate o fim do periodo, com fade curto de 3 ms em cada repeticao
        const double period = std::max(0.04 * fs, d); glCount += 1.0;
        if (glCount >= period) { glCount = 0; glActive = rng.uni() < std::max(0.15f, cfg.grJit); glLen = std::max(0.02 * fs, std::min(period * 0.25, 1.0 * fs)); glStart = (double) ch[0].line.w; glPhase = 0; }
        if (glActive) { const double fade = 0.003 * fs; const double p = std::fmod(glPhase, glLen); const float w = (float) std::min({ 1.0, p / fade, (glLen - p) / fade }); for (int c = 0; c < 2; ++c) y[c] = ch[c].line.at((size_t) (glStart - glLen + p)) * std::max(0.f, w); glPhase += 1.0; }
    }
    void spectralTick(float inL, float inR, float gIn, float fbScale, float* y) {
        float bl[6], br[6]; bands.split(0, inL, bl); bandsR.split(1, inR, br); float oL = 0, oR = 0;
        for (int b = 0; b < 6; ++b) {
            if (!cfg.spOn[b]) { ch[0].band[(size_t) b].push(0.f); ch[1].band[(size_t) b].push(0.f); continue; }
            const double d = std::max(2.0, std::min((double) cfg.spT[b] * 0.001 * fs, 3.9 * fs)); const float g = cfg.spG[b], fbb = std::max(-0.95f, std::min(0.95f, cfg.spF[b])) * fbScale;
            const float yl = ch[0].band[(size_t) b].read(d), yr = ch[1].band[(size_t) b].read(d);
            ch[0].band[(size_t) b].push(bl[b] * gIn + softLimit(yl) * fbb); ch[1].band[(size_t) b].push(br[b] * gIn + softLimit(yr) * fbb); oL += yl * g; oR += yr * g;
        }
        y[0] = oL; y[1] = oR;
    }
    double fs = 48000; size_t cap = 0; std::array<Ch, 2> ch; BandSplit bands, bandsR; EngineCfg cfg; ModeSpec sp; bool first = true, hpBy = true, lpBy = true, limited = false, toneOn = false;
    Smooth sFb, sLvl, sW, sP, sActIn, sActOut, sGate; double tgtD = 0, dSm = 0, dCoef = 1, lfo = 0, wowPh = 0, flutPh = 0; float noise = 0, oil = 0, cutLow = 20, cutHigh = 20000, tone = 0, gpeak = 1, gate = 1, gateCoef = 0.001f, loopEnv = 0; Rng rng;
    std::array<float, 5> lastX{ 0, 0, 0, 0, 0 }; struct { float st = 0; } ps1; std::vector<Grain> grains; double grTimer = 0, swellT = 1e9, revPhase[2] = { 0, 0 }, revStart[2] = { 0, 0 }, revCount = 0, glCount = 0, glLen = 0, glStart = 0, glPhase = 0; float swellEnv = 0; bool revActive[2] = { false, false }, glActive = false;
};
} // namespace chronos
