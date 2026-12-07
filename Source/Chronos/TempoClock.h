#pragma once
// Tempo: ms = 60000/BPM x duracao em semínimas. Indice de subdivisao = base*3 + variante (0 normal, 1 pontuada x1.5, 2 tercina x2/3).
// Bases: 1/64 1/32 1/16 1/8 1/4 1/2 1 compasso 2 compassos 4 compassos (compasso = 4 semínimas). Acima do limite NAO trunca em silencio: devolve limited=true.
#include <algorithm>
namespace chronos {
struct TempoMs { double ms; bool limited; };
inline TempoMs subdivisionMs(double bpm, int idx, double maxMs) {
    static const double beats[9] = { 0.0625, 0.125, 0.25, 0.5, 1, 2, 4, 8, 16 }; static const double mod[3] = { 1.0, 1.5, 2.0 / 3.0 };
    idx = std::max(0, std::min(26, idx)); bpm = std::max(30.0, std::min(300.0, bpm));
    const double ms = 60000.0 / bpm * beats[idx / 3] * mod[idx % 3]; return { std::min(ms, maxMs), ms > maxMs };
}
} // namespace chronos
