#pragma once
// CHRONOS DELAY - tabela unica de parametros (ids estaveis: nunca renumerar; novos vao no fim de cada bloco).
#include <array>
#include <algorithm>
namespace chronos {
constexpr double kMaxDelayMs = 10000.0;   // capacidade por linha (spec s.5/6)
enum Global { gInTrim, gOutTrim, gMix, gRouting, gBlend, gBpm, gCrossover, gDuck, gDuckAtk, gDuckRel, kGlobalN };
enum EngineParam { eMode, eOn, eTime, eFb, eXFb, eSync, eSub, eLow, eHigh, eModRate, eModDepth, eSpeed, eAge, eWow, eFlutter, eWidth, ePan, eLevel, kEngN };
constexpr int kNumParams = kGlobalN + 2 * kEngN;
inline constexpr int engId(int eng, int p) { return kGlobalN + eng * kEngN + p; }
enum Routing { Parallel = 0, Series = 1, Cross = 2, Split = 3 };
struct ParamDef { const char* name; float lo, hi, def; };
inline const ParamDef& def(int i) {
    static const ParamDef g[kGlobalN] = { {"Input trim dB", -24, 24, 0}, {"Output trim dB", -24, 24, 0}, {"Mix %", 0, 100, 35}, {"Routing", 0, 3, 0}, {"A/B blend %", 0, 100, 50},
        {"Tempo manual BPM", 30, 300, 120}, {"Crossover Hz", 100, 8000, 1200}, {"Ducking %", 0, 100, 0}, {"Duck attack ms", 0.1f, 500, 10}, {"Duck release ms", 10, 5000, 250} };
    static const ParamDef e[kEngN] = { {"Mode", 1, 30, 9}, {"Enable", 0, 1, 1}, {"Time ms", 1, 10000, 375}, {"Feedback %", -95, 95, 35}, {"Cross feedback %", 0, 95, 0}, {"Sync", 0, 1, 0},
        {"Subdivision", 0, 26, 12}, {"Low cut Hz", 20, 2000, 20}, {"High cut Hz", 1000, 20000, 18000}, {"Mod rate Hz", 0.01f, 20, 0.3f}, {"Mod depth %", 0, 100, 0}, {"Tape speed x", 0.25f, 4, 1},
        {"Tape age %", 0, 100, 0}, {"Wow %", 0, 100, 0}, {"Flutter %", 0, 100, 0}, {"Width %", 0, 200, 100}, {"Pan", -100, 100, 0}, {"Level %", 0, 100, 100} };
    if (i < kGlobalN) return g[i];
    return e[(i - kGlobalN) % kEngN];
}
struct Params {
    std::array<float, kNumParams> v{};
    static Params defaults() { Params p; for (int i = 0; i < kNumParams; ++i) p.v[(size_t) i] = def(i).def; p.v[(size_t) engId(0, eMode)] = 4; p.v[(size_t) engId(0, eTime)] = 375; p.v[(size_t) engId(1, eTime)] = 500; return p; }
    float get(int i) const { return v[(size_t) i]; }
    void set(int i, float x) { const auto& d = def(i); v[(size_t) i] = std::min(d.hi, std::max(d.lo, x)); }   // sempre dentro da faixa
};
} // namespace chronos
