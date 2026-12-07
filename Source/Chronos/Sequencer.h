#pragma once
// Sequenciador temporal de ate 64 passos + gerador euclidiano + padroes ritmicos. Gera TAPS (feedforward); o total de taps ativos da instancia e limitado a 32.
// Posicao: o passo i soa em (i+1) x duracao-do-passo (o passo 1 = primeiro eco). Mudancas aplicadas so na fronteira do ciclo (sem duplicar eventos).
#include "TapBank.h"
#include "TempoClock.h"
namespace chronos {
struct SeqStep { bool on = false; float gainDb = 0, pan = 0, pitch = 0, prob = 100; int sub = -1; int dest = -1; };   // sub/dest = -1 usam os globais
struct SeqData { std::array<SeqStep, 64> s{}; };
// 8 padroes ritmicos de 16 passos (Rhythmic Pattern, modo 18)
inline const char* rhythmPattern(int i) {
    static const char* p[8] = { "x...x...x...x...", "x..x..x..x..x..x", "xx.xx.xx.xx.xx.x", "..x...x...x...x.", "x..x..x...x.x...", "x.x.x.x.x.x.x.x.", "....x.......x...", "x.x..x.x..x.x..x" };
    return p[std::max(0, std::min(7, i))];
}
struct SeqOut { int taps = 0; double cycleSamples = 0; bool capped = false, limited = false; };
// monta taps a partir das trilhas. on[] decide quais passos soam (padrao/euclidiano/lane 'on'); humanize em [0,1]; swing em [0,1]
inline SeqOut buildSeqTaps(const bool* on, int len, const SeqData& d, int globalStepIdx, int globalDest, double bpm, float swing, float humanize, Rng& rng, double fs, TapSet& out, int& used) {
    SeqOut r; len = std::max(1, std::min(64, len)); double t = 0; const double maxMs = kMaxDelayMs;
    for (int i = 0; i < len; ++i) {
        const SeqStep& s = d.s[(size_t) i]; const TempoMs sm = subdivisionMs(bpm, s.sub >= 0 ? s.sub : globalStepIdx, 1e9); const double dur = sm.ms; double at = t + dur;
        if (i % 2 == 1) at += swing * 0.33 * dur;                                   // swing: passos impares atrasam ate 33% do passo
        if (humanize > 0.f) at += (double) rng.bi() * humanize * 0.4 * dur * 0.5;   // humanize: +-20% do passo no maximo => preserva a ordem
        t += dur;
        if (!on[i]) continue;
        if (used >= kMaxTaps) { r.capped = true; continue; }
        if (at > maxMs) { r.limited = true; continue; }
        Tap tp; tp.on = true; tp.engine = (s.dest >= 0 ? s.dest : globalDest) == 1 ? 1 : 0; tp.offsetMs = (float) at; tp.gainDb = s.gainDb; tp.pan = s.pan; tp.pitch = s.pitch; tp.prob = s.prob;
        out.t[(size_t) used++] = tp;
        if ((s.dest >= 0 ? s.dest : globalDest) == 2 && used < kMaxTaps) { tp.engine = 1; out.t[(size_t) used++] = tp; } else if ((s.dest >= 0 ? s.dest : globalDest) == 2) r.capped = true;   // destino A+B = um tap para cada engine
    }
    r.taps = used; r.cycleSamples = t * 0.001 * fs; return r;
}
} // namespace chronos
