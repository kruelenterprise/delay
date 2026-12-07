#pragma once
// CHRONOS DELAY - tabela unica de parametros. IDS ESTAVEIS: blocos com espaco reservado (global 64, engine 128) para novos parametros nunca renumerarem os antigos.
#include <array>
#include <algorithm>
namespace chronos {
constexpr double kMaxDelayMs = 10000.0;   // capacidade por linha (spec s.5/6)
enum Global { gInTrim, gOutTrim, gMix, gRouting, gBlend, gBpm, gCrossover, gDuck, gDuckAtk, gDuckRel,
    gDrive, gWarmth, gBias, gValveMix, gOversample, gTubeChar, gTempoSrc, gFreeze, gInfinite, gMorphOn, gMorph, gBassProt, gTransProt, gSpill,
    gSeqOn, gSeqLen, gSeqSwing, gSeqHuman, gSeqStep, gSeqMode, gSeqDest, gEucOn, gEucSteps, gEucHits, gEucRot, gSeqSeed, gEvoOn, gTapsOn, kGlobalUsed, kGlobalN = 64 };
enum EngineParam { eMode, eOn, eTime, eFb, eXFb, eSync, eSub, eLow, eHigh, eModRate, eModDepth, eSpeed, eAge, eWow, eFlutter, eWidth, ePan, eLevel,
    eRes, eRatio, eDiffusion, eBits, eSrDiv, ePitch, eDetune, eShimmer, eHarm1, eHarm2, eHarmMix,
    eGrSize, eGrDens, eGrJit, eGrSpread, eGrMix, eRevLen, eRevXf, eSwell, eSwellTime, eFreezeFade,
    eHd1On, eHd2On, eHd3On, eHd4On, eHd1Off, eHd2Off, eHd3Off, eHd4Off, eHd1Gain, eHd2Gain, eHd3Gain, eHd4Gain, eHd1Pan, eHd2Pan, eHd3Pan, eHd4Pan,
    eNoise, eTone, eDrive, eMorphB,
    eSpT1, eSpT2, eSpT3, eSpT4, eSpT5, eSpT6, eSpF1, eSpF2, eSpF3, eSpF4, eSpF5, eSpF6, eSpG1, eSpG2, eSpG3, eSpG4, eSpG5, eSpG6, eSpOn1, eSpOn2, eSpOn3, eSpOn4, eSpOn5, eSpOn6,
    eSpX1, eSpX2, eSpX3, eSpX4, eSpX5, eTapPat, kEngUsed, kEngN = 128 };
constexpr int kNumParams = kGlobalN + 2 * kEngN;
inline constexpr int engId(int eng, int p) { return kGlobalN + eng * kEngN + p; }
enum Routing { Parallel = 0, Series = 1, Cross = 2, Split = 3 };
struct ParamDef { const char* name; float lo, hi, def; };
namespace detail {
struct Tables { ParamDef g[kGlobalN]; ParamDef e[kEngN]; Tables() {
    for (auto& d : g) d = { "reservado", 0, 0, 0 };
    for (auto& d : e) d = { "reservado", 0, 0, 0 };
    g[gInTrim] = { "Input trim dB", -24, 24, 0 }; g[gOutTrim] = { "Output trim dB", -24, 24, 0 }; g[gMix] = { "Mix %", 0, 100, 35 }; g[gRouting] = { "Routing", 0, 3, 0 }; g[gBlend] = { "A/B blend %", 0, 100, 50 };
    g[gBpm] = { "Tempo manual BPM", 30, 300, 120 }; g[gCrossover] = { "Crossover Hz", 100, 8000, 1200 }; g[gDuck] = { "Ducking %", 0, 100, 0 }; g[gDuckAtk] = { "Duck attack ms", 0.1f, 500, 10 }; g[gDuckRel] = { "Duck release ms", 10, 5000, 250 };
    g[gDrive] = { "Tube drive %", 0, 100, 0 }; g[gWarmth] = { "Warmth %", 0, 100, 50 }; g[gBias] = { "Bias", -100, 100, 0 }; g[gValveMix] = { "Valve mix %", 0, 100, 100 }; g[gOversample] = { "Oversampling (0=1x 1=2x 2=4x 3=8x)", 0, 3, 1 };
    g[gTubeChar] = { "Tube character (0 clean 1 vintage 2 aggressive)", 0, 2, 1 }; g[gTempoSrc] = { "Tempo source (0 host 1 manual 2 tap)", 0, 2, 0 }; g[gFreeze] = { "Freeze", 0, 1, 0 }; g[gInfinite] = { "Infinite", 0, 1, 0 };
    g[gMorphOn] = { "Time morph on", 0, 1, 0 }; g[gMorph] = { "Time morph %", 0, 100, 50 }; g[gBassProt] = { "Bass protect", 0, 1, 0 }; g[gTransProt] = { "Transient protect", 0, 1, 0 }; g[gSpill] = { "Spillover", 0, 1, 1 };
    g[gSeqOn] = { "Sequencer on", 0, 1, 0 }; g[gSeqLen] = { "Sequencer length", 1, 64, 16 }; g[gSeqSwing] = { "Sequencer swing %", 0, 100, 0 }; g[gSeqHuman] = { "Sequencer humanize %", 0, 100, 0 }; g[gSeqStep] = { "Sequencer step value", 0, 26, 7 };
    g[gSeqMode] = { "Play mode (0 fwd 1 rev 2 pingpong 3 random)", 0, 3, 0 }; g[gSeqDest] = { "Sequencer destination (0 A 1 B 2 A+B)", 0, 2, 2 }; g[gEucOn] = { "Euclidean on", 0, 1, 0 }; g[gEucSteps] = { "Euclidean steps", 1, 64, 16 };
    g[gEucHits] = { "Euclidean hits", 0, 64, 5 }; g[gEucRot] = { "Euclidean rotation", 0, 63, 0 }; g[gSeqSeed] = { "Seed", 0, 65535, 1 }; g[gEvoOn] = { "Echo evolution on", 0, 1, 0 }; g[gTapsOn] = { "Tap designer on", 0, 1, 0 };
    e[eMode] = { "Mode", 1, 30, 9 }; e[eOn] = { "Enable", 0, 1, 1 }; e[eTime] = { "Time ms", 1, 10000, 375 }; e[eFb] = { "Feedback %", -95, 95, 35 }; e[eXFb] = { "Cross feedback %", 0, 95, 0 }; e[eSync] = { "Sync", 0, 1, 0 };
    e[eSub] = { "Subdivision", 0, 26, 12 }; e[eLow] = { "Low cut Hz", 20, 2000, 20 }; e[eHigh] = { "High cut Hz", 1000, 20000, 18000 }; e[eModRate] = { "Mod rate Hz", 0.01f, 20, 0.3f }; e[eModDepth] = { "Mod depth %", 0, 100, 0 };
    e[eSpeed] = { "Tape speed x", 0.25f, 4, 1 }; e[eAge] = { "Tape age %", 0, 100, 0 }; e[eWow] = { "Wow %", 0, 100, 0 }; e[eFlutter] = { "Flutter %", 0, 100, 0 }; e[eWidth] = { "Width %", 0, 200, 100 }; e[ePan] = { "Pan", -100, 100, 0 }; e[eLevel] = { "Level %", 0, 100, 100 };
    e[eRes] = { "Resonance Q", 0.1f, 12, 0.707f }; e[eRatio] = { "Ratio", 0.25f, 4, 1.5f }; e[eDiffusion] = { "Diffusion %", 0, 100, 0 }; e[eBits] = { "Bit depth", 4, 24, 24 }; e[eSrDiv] = { "Sample-rate divider", 1, 32, 1 };
    e[ePitch] = { "Pitch st", -24, 24, 0 }; e[eDetune] = { "Detune cents", -50, 50, 0 }; e[eShimmer] = { "Shimmer mix %", 0, 100, 50 }; e[eHarm1] = { "Harmonic interval 1 st", -24, 24, 7 }; e[eHarm2] = { "Harmonic interval 2 st", -24, 24, 12 }; e[eHarmMix] = { "Harmonic mix %", 0, 100, 50 };
    e[eGrSize] = { "Grain size ms", 10, 500, 120 }; e[eGrDens] = { "Grain density %", 0, 100, 75 }; e[eGrJit] = { "Grain jitter %", 0, 100, 30 }; e[eGrSpread] = { "Grain spread %", 0, 100, 100 }; e[eGrMix] = { "Grain mix %", 0, 100, 50 };
    e[eRevLen] = { "Reverse segment ms", 20, 4000, 400 }; e[eRevXf] = { "Reverse crossfade %", 1, 50, 20 }; e[eSwell] = { "Swell %", 0, 100, 50 }; e[eSwellTime] = { "Swell time ms", 100, 4000, 1000 }; e[eFreezeFade] = { "Freeze fade s", 0.05f, 10, 2.5f };
    for (int h = 0; h < 4; ++h) { e[eHd1On + h] = { "Head enable", 0, 1, h == 0 ? 1.f : 0.f }; e[eHd1Off + h] = { "Head offset %", 0, 100, 100.f * (float) (h + 1) / 4.f }; e[eHd1Gain + h] = { "Head gain dB", -60, 6, 0 }; e[eHd1Pan + h] = { "Head pan", -100, 100, 0 }; }
    e[eNoise] = { "Noise %", 0, 100, 0 }; e[eTone] = { "Tone", -100, 100, 0 }; e[eDrive] = { "Drive %", 0, 100, 0 }; e[eMorphB] = { "Time B ms (morph)", 1, 10000, 1500 };
    for (int b = 0; b < 6; ++b) { e[eSpT1 + b] = { "Band time ms", 1, 4000, 375.f + 125.f * (float) b }; e[eSpF1 + b] = { "Band feedback %", -95, 95, 25.f + 10.f * (float) b }; e[eSpG1 + b] = { "Band gain dB", -24, 12, 0 }; e[eSpOn1 + b] = { "Band enable", 0, 1, 1 }; }
    e[eTapPat] = { "Rhythmic pattern", 0, 7, 0 };
    const float xo[5] = { 80, 250, 1000, 3000, 8000 }; for (int i = 0; i < 5; ++i) e[eSpX1 + i] = { "Spectral crossover Hz", 20, 20000, xo[i] };
} };
inline const Tables& tables() { static const Tables t; return t; }
} // namespace detail
inline const ParamDef& def(int i) { return i < kGlobalN ? detail::tables().g[i] : detail::tables().e[(i - kGlobalN) % kEngN]; }
struct Params {
    std::array<float, kNumParams> v{};
    static Params defaults() { Params p; for (int i = 0; i < kNumParams; ++i) p.v[(size_t) i] = def(i).def; p.v[(size_t) engId(0, eMode)] = 4; p.v[(size_t) engId(0, eTime)] = 375; p.v[(size_t) engId(1, eTime)] = 500; return p; }
    float get(int i) const { return v[(size_t) i]; }
    void set(int i, float x) { const auto& d = def(i); v[(size_t) i] = std::min(d.hi, std::max(d.lo, x)); }   // sempre dentro da faixa
};
} // namespace chronos
