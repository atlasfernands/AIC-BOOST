#pragma once
#include "engine.hpp"

namespace aic {
// The address published by the Brazilian Point Blank support team for
// route diagnosis. This is an independent ICMP test, not a game capture.
constexpr int NetCount = 12;
constexpr unsigned char supportAddress[4] = {201, 77, 235, 100};
inline bool knownPB(string name) {
    name = low(name);
    return name == "pblauncher.exe" || name == "zlauncher.exe" || name == "zselfupdater.exe" ||
           name == "pb.exe" || name == "pb_x64.exe" ||
           (name.size() > 4 && name.substr(name.size() - 4) == ".exe" &&
            (name.rfind("pointblank", 0) == 0 || name.rfind("point blank", 0) == 0));
}
struct Measure {
    vector<int> times;
    unsigned nic = 0;
    int ok = 0, pairs = 0;
    double med = 0, jitter = 0;
    bool changed = false;
    bool complete() const { return times.size() == NetCount; }
};
inline Measure measure(const vector<int> &times, unsigned nic, bool changed = false) {
    Measure m;
    m.times = times;
    m.nic = nic;
    m.changed = changed;
    vector<double> r;
    int last = -1;
    for (auto t : times) {
        if (t >= 0) {
            r.push_back(t);
            if (last >= 0) {
                m.jitter += abs(t - last);
                m.pairs++;
            }
        }
        last = t;
    }
    m.ok = int(r.size());
    m.med = median(r);
    if (m.pairs)
        m.jitter /= m.pairs;
    return m;
}
inline string compareRoutes(const Measure &a, const Measure &b) {
    if (!a.complete())
        return "Com o PB fechado e a VPN desligada, meça a rota A.";
    if (!b.complete())
        return "Ative a VPN, confirme no cliente e meça a rota B.";
    if (a.changed || b.changed)
        return "A interface mudou durante o teste. Repita as medições.";
    if (!a.ok || !b.ok)
        return "Sem resposta ICMP em uma rota. Teste inconclusivo.";
    if (!a.nic || !b.nic)
        return "O Windows não confirmou as interfaces. Repita o teste.";
    if (a.nic == b.nic)
        return "Mesma interface nas duas rotas. Túnel não confirmado.";
    if (a.ok != NetCount || b.ok != NetCount)
        return "Faltaram respostas. Repita antes de comparar as rotas.";
    if (b.jitter > a.jitter + 3)
        return "B oscilou mais. Repita antes de usar a VPN.";
    if (b.med + 3 < a.med)
        return "B teve menor mediana neste teste. Repita para confirmar.";
    if (a.med + 3 < b.med)
        return "A teve menor mediana neste teste. Repita para confirmar.";
    return "Diferença de até 3 ms. Sem vantagem clara de latência.";
}
} // namespace aic
