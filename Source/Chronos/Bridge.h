#pragma once
// CHRONOS - ponte entre a Session da interface e um "pedal" (hospedeiro): a Session escreve nos parametros/extras do pedal (que alimentam o audio e o estado salvo);
// mudancas vindas de fora (projeto carregado, automacao) sao assumidas SEM historico. Generica no tipo do pedal (precisa de getC/setC/editExtras/commitExtras/extrasVersion) => testavel sem JUCE.
#include "Session.h"
namespace chronos {
template <class P> class PedalBridge {
public:
    PedalBridge(P& p, Session& s) : pedal(p), sess(s) { lastEx = pedal.editExtras(); lastVer = pedal.extrasVersion(); }
    static void readParams(const P& p, Params& out) { for (int i = 0; i < kGlobalUsed; ++i) out.set(i, p.getC(i)); for (int e = 0; e < 2; ++e) for (int i = 0; i < kEngUsed; ++i) out.set(engId(e, i), p.getC(engId(e, i))); }
    static Snapshot read(const P& p) { Snapshot s; readParams(p, s.p); s.ex = const_cast<P&>(p).editExtras(); return s; }
    // interface -> pedal (chamar de Session::onChange)
    void push(const Snapshot& n) {
        for (int i = 0; i < kGlobalUsed; ++i) if (std::fabs(pedal.getC(i) - n.p.get(i)) > 1e-6f) pedal.setC(i, n.p.get(i));
        for (int e = 0; e < 2; ++e) for (int i = 0; i < kEngUsed; ++i) { const int c = engId(e, i); if (std::fabs(pedal.getC(c) - n.p.get(c)) > 1e-6f) pedal.setC(c, n.p.get(c)); }
        if (!sameExtras(lastEx, n.ex)) { pedal.editExtras() = n.ex; pedal.commitExtras(); lastEx = n.ex; lastVer = pedal.extrasVersion(); }
    }
    // pedal -> interface (chamar periodicamente); devolve true se assumiu algo
    bool poll() {
        Snapshot s = sess.cur(); Params q = s.p; readParams(pedal, q); bool diff = false;
        for (int i = 0; i < kGlobalUsed && !diff; ++i) if (std::fabs(q.v[(size_t) i] - s.p.v[(size_t) i]) > 1e-5f) diff = true;
        for (int e = 0; e < 2 && !diff; ++e) for (int i = 0; i < kEngUsed && !diff; ++i) if (std::fabs(q.v[(size_t) engId(e, i)] - s.p.v[(size_t) engId(e, i)]) > 1e-5f) diff = true;
        if (diff) s.p = q;
        if (pedal.extrasVersion() != lastVer) { lastVer = pedal.extrasVersion(); if (!sameExtras(pedal.editExtras(), s.ex)) { s.ex = pedal.editExtras(); lastEx = s.ex; diff = true; } }
        if (diff) sess.adopt(s);
        return diff;
    }
private:
    P& pedal; Session& sess; Extras lastEx; uint32_t lastVer = 0;
};
} // namespace chronos
