#pragma once
// Um engine temporal (A ou B): duas linhas (L/R), laco de feedback filtrado e limitado, modulacao e modos de fase 1.
// Estabilidade: filtros do laco tem |H|<=1, saturacao tem inclinacao <=1 e o limitador tambem; a soma |feedback|+|cross| de cada engine e mantida <= 0.95 pelo Processor.
#include "Dsp.h"
#include "Params.h"
namespace chronos {
// modos implementados (ids da especificacao): 01 Classic Analog BBD, 04 Classic Tape, 09 Crystal Digital, 12 Ping-Pong
inline bool modeSupported(int m) { return m == 1 || m == 4 || m == 9 || m == 12; }
struct EngineCfg { int mode = 9; bool on = true; float timeMs = 375, fb = 0.35f, low = 20, high = 18000, modRate = 0.3f, modDepth = 0, speed = 1, age = 0, wow = 0, flutter = 0, width = 1, pan = 0, level = 1; };
class Engine {
public:
    void prepare(double fs_, uint32_t seed) {
        fs = fs_; cap = (size_t) std::ceil((kMaxDelayMs + 60.0) * 0.001 * fs) + 8; lineL.prepare(cap); lineR.prepare(cap); rng = seed * 2654435761u + 12345u;
        for (Smooth* s : { &sFb, &sLvl, &sW, &sP, &sAct }) s->setTime(fs, 0.010);
        reset();
    }
    void reset() { std::fill(lineL.b.begin(), lineL.b.end(), 0.f); std::fill(lineR.b.begin(), lineR.b.end(), 0.f); resetStates(); first = true; }
    void resetStates() { hpL = hpR = lpL = lpR = OnePole(); lfo = wowPh = flutPh = 0; noise = 0; rawL = rawR = 0; }
    bool clearChunk(size_t& pos, size_t cnt) { size_t p2 = pos; const bool a = lineL.clearChunk(pos, cnt); lineR.clearChunk(p2, cnt); return a; }
    size_t bufferSize() const { return lineL.size(); }
    void setCfg(const EngineCfg& c0) {
        cfg = c0; if (!modeSupported(cfg.mode)) cfg.mode = 9;
        const double baseSamples = (double) cfg.timeMs * 0.001 * fs / (cfg.mode == 4 ? std::max(0.25, std::min(4.0, (double) cfg.speed)) : 1.0);
        limited = baseSamples > (double) cap - 70.0 * 0.001 * fs; tgtD = std::min(baseSamples, (double) cap - 70.0 * 0.001 * fs);
        float hiCap = 20000.f; if (cfg.mode == 1) hiCap = 6000.f; else if (cfg.mode == 4) hiCap = 12000.f - 8000.f * cfg.age;   // BBD e fita perdem agudos (a idade da fita piora)
        const float tgtLow = cfg.low, tgtHigh = std::min(cfg.high, hiCap);
        if (first) { dSm = tgtD; cutLow = tgtLow; cutHigh = tgtHigh; sFb.snap(cfg.fb); sLvl.snap(cfg.level); sW.snap(cfg.width); sP.snap(cfg.pan); sAct.snap(cfg.on ? 1.f : 0.f); first = false; }
        else { cutLow += (tgtLow - cutLow) * 0.35f; cutHigh += (tgtHigh - cutHigh) * 0.35f; }
        hpBy = cutLow <= 20.5f; lpBy = cutHigh >= 19500.f;
        if (!hpBy) { hpL.setCut(cutLow, fs); hpR.setCut(cutLow, fs); }
        if (!lpBy) { lpL.setCut(cutHigh, fs); lpR.setCut(cutHigh, fs); }
        dCoef = 1.0 - std::exp(-1.0 / ((cfg.mode == 4 ? 0.040 : 0.020) * fs));
    }
    bool timeLimited() const { return limited; }
    // inL/inR ja incluem o cross-feedback. fbScale: rampa do PANIC. Saida: oL/oR com largura, pan e nivel. raw*: sinal do engine antes de largura/pan (usado no cross-feedback).
    void tick(float inL, float inR, float fbScale, float& oL, float& oR) {
        const float act = sAct.tick(cfg.on ? 1.f : 0.f), fb = sFb.tick(cfg.fb) * fbScale, lvl = sLvl.tick(cfg.level), wd = sW.tick(cfg.width), pn = sP.tick(cfg.pan);
        dSm += (tgtD - dSm) * dCoef;
        double mod = 0.0; const double msS = 0.001 * fs;
        lfo += cfg.modRate / fs; if (lfo >= 1.0) lfo -= 1.0; mod += std::sin(2 * kPi * lfo) * (cfg.modDepth * 0.04) * 4.0 * msS;
        if (cfg.mode == 4) {
            wowPh += 0.6 / fs; flutPh += 7.3 / fs; if (wowPh >= 1) wowPh -= 1; if (flutPh >= 1) flutPh -= 1;
            rng = rng * 1664525u + 1013904223u; const float nz = (float) (rng >> 8) / 8388608.f - 1.f; noise += (nz - noise) * 0.002f;
            mod += (cfg.wow * 0.01 * 1.5 * std::sin(2 * kPi * wowPh) + cfg.flutter * 0.01 * 0.25 * (0.7 * std::sin(2 * kPi * flutPh) + 8.0 * noise)) * msS;
        }
        const double d = dSm + mod;
        float yL = lineL.read(d), yR = lineR.read(d);
        yL = shape(yL, hpL, lpL); yR = shape(yR, hpR, lpR);
        rawL = yL; rawR = yR; const float fL = softLimit(yL) * fb, fR = softLimit(yR) * fb;
        if (cfg.mode == 12) { const float m = 0.5f * (inL + inR) * act; lineL.push(m + fR); lineR.push(fL); }   // ping-pong: entra na L, o feedback alterna
        else { lineL.push(inL * act + fL); lineR.push(inR * act + fR); }
        float M = 0.5f * (yL + yR), S = 0.5f * (yL - yR) * wd; yL = M + S; yR = M - S;
        const float a = (pn * 0.01f + 1.f) * (float) (kPi / 4), g = lvl * act; oL = yL * std::cos(a) * 1.41421356f * g; oR = yR * std::sin(a) * 1.41421356f * g;
    }
    float rawL = 0, rawR = 0;
private:
    float shape(float x, OnePole& hp, OnePole& lp) {
        if (!hpBy) x = hp.hp(x);
        if (!lpBy) x = lp.lp(x);
        if (cfg.mode == 1) { x = std::tanh(1.5f * x) / 1.5f; }                                         // BBD: saturacao leve
        else if (cfg.mode == 4) { const float k = 1.f + 2.f * cfg.age; x = std::tanh(k * x) / k; }     // fita: satura mais com a idade
        return x;
    }
    double fs = 48000; size_t cap = 0; FractionalDelay lineL, lineR; OnePole hpL, hpR, lpL, lpR; EngineCfg cfg; bool first = true, hpBy = true, lpBy = true, limited = false;
    Smooth sFb, sLvl, sW, sP, sAct; double tgtD = 0, dSm = 0, dCoef = 1, lfo = 0, wowPh = 0, flutPh = 0; float noise = 0, cutLow = 20, cutHigh = 20000; uint32_t rng = 1;
};
} // namespace chronos
