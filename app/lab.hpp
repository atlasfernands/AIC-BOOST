#pragma once
#include "video.hpp"
namespace aic {
struct CpuSample {
    U idle = 0, kernel = 0, user = 0;
};
inline double cpuBusy(CpuSample a, CpuSample b) {
    if ((!a.kernel && !a.user) || b.kernel < a.kernel || b.user < a.user || b.idle < a.idle)
        return -1;
    double all = double(b.kernel - a.kernel) + double(b.user - a.user);
    double idle = double(b.idle - a.idle);
    if (all <= 0 || idle > all)
        return -1;
    return 100. * (all - idle) / all;
}
struct Machine {
    double busy = -1;
    vector<double> history;
    string cpu = "Processador", gpu = "Adaptador principal", plan = "Indisponível";
    int cores = 0;
    bool backup = false;
    int ac = -1;
    void push(double n) {
        busy = n;
        if (n < 0 || n > 100)
            return;
        history.push_back(n);
        if (history.size() > 34)
            history.erase(history.begin());
    }
};
struct DnsSet {
    array<vector<double>, 3> times;
    string summary(int i) const {
        auto &v = times.at(i);
        if (v.size() != 3)
            return to_string(v.size()) + " de 3 respostas";
        return to_string(int(round(median(v)))) + " ms   /   3 de 3";
    }
};
inline string gradeTip(double busy, Mem mem, DisplayMode desk, const vector<DisplayMode> &supported) {
    if (mem.total && budget(mem, 0) == 0)
        return "Pouca RAM livre. Adie a leitura dos mapas.";
    if (busy >= 85.)
        return "CPU ocupada. Confira os apps em segundo plano.";
    const auto choices = modesFor(supported, desk.width, desk.height);
    if (!choices.empty() && desk.valid() && desk.hz < choices.back().hz)
        return "O driver lista " + to_string(choices.back().hz) + " Hz nesta resolução. Confira sua tela.";
    return "Compare os FPS e o 1% low antes e depois do ajuste.";
}
inline bool slotOK(const string &k, const string &v) {
    if (profileOnly(k))
        return profileScalar(k, v);
    if (!allowedVideo().count(k))
        return false;
    if (k == "screenwidth" || k == "screenheight")
        return decimal(v) && stoi(v) >= 320 && stoi(v) <= 32768;
    if (k == "refreshrate" || k == "fpsval")
        return decimal(v) && stoi(v) <= 1500;
    if (k == "antialias")
        return decimal(v) && stoi(v) <= 64;
    return !booleanValue(v, true).empty();
}
// User slots store graphics fields only. Other sections never reach a slot.
inline string encodeSlot(const Settings &s, const string &file) {
    if (file.empty() || file.find_first_of("\r\n") != string::npos)
        throw runtime_error("Caminho inválido.");
    string data = "AICvideo1\n" + file + "\n[Graphics]\n";
    for (const auto &kv : s.slots) {
        auto val = kv.second.old;
        if (slotOK(kv.first, val))
            data += kv.first + "=" + val + "\n";
    }
    return data;
}
inline Settings decodeSlot(const string &data, const string &file) {
    string expected = "AICvideo1\n" + file + "\n";
    if (data.rfind(expected, 0) || data.size() > 65536)
        throw runtime_error("Perfil de outra instalação ou formato inválido.");
    Settings x;
    x.parse(data.substr(expected.size()));
    if (encodeSlot(x, file) != data)
        throw runtime_error("Perfil local incompleto ou alterado.");
    return x;
}
inline Values slotChanges(const Settings &now, const Settings &saved, const vector<DisplayMode> &modes) {
    Values changes;
    for (const auto &kv : saved.slots) {
        const auto &k = kv.first;
        auto value = kv.second.old;
        if (!slotOK(k, value) || !now.has(k) || !slotOK(k, now.get(k)))
            throw runtime_error("Layout ou valor mudou. Salve um novo perfil desta versão.");
        if (!booleanValue(value, false).empty() && !profileOnly(k) && k != "fpsval" && k != "refreshrate" &&
            k != "antialias") {
            bool active = value == booleanValue(value, true);
            value = booleanValue(now.get(k), active);
        }
        if (value != now.get(k))
            changes[k] = value;
    }
    if (changes.count("screenwidth") || changes.count("screenheight") || changes.count("refreshrate")) {
        auto d = saved.video();
        if (!d.valid() || find(modes.begin(), modes.end(), d) == modes.end())
            throw runtime_error("O monitor não oferece o modo salvo. Confira a resolução no PB.");
    }
    return changes;
}
inline Values stagedGraphics(const VideoState &v) {
    auto s = v.patch();
    for (const auto &kv : v.manual) {
        if (!v.cfg.has(kv.first) || booleanValue(v.cfg.get(kv.first), false).empty())
            throw runtime_error("Efeito não reconhecido.");
        auto value = booleanValue(v.cfg.get(kv.first), kv.second);
        if (value == v.cfg.get(kv.first))
            s.erase(kv.first);
        else
            s[kv.first] = value;
    }
    return s;
}
inline const vector<pair<string, string>> &visualEffects() {
    static const vector<pair<string, string>> labels = {{"dynamiclight", "Luz dinâmica"},
                                                        {"enableterraineffect", "Efeitos do terreno"},
                                                        {"trilinearfilter", "Filtro trilinear"},
                                                        {"ssao", "Oclusão ambiental"},
                                                        {"ssr", "Reflexos de tela"},
                                                        {"rimlight", "Luz de contorno"},
                                                        {"hdr", "HDR"},
                                                        {"enablenormalmap", "Mapa de normais"},
                                                        {"ibl", "Iluminação por imagem"}};
    return labels;
}
} // namespace aic
