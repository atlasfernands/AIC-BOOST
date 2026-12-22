#pragma once
#include "network.hpp"
#include <deque>
namespace aic {
struct AppProc {
    unsigned pid = 0;
    string name;
    bool window = false;
};
inline bool isLauncher(string s) {
    s = low(s);
    return s == "zlauncher.exe" || s == "zselfupdater.exe" || s == "pblauncher.exe" ||
           ((knownPB(s) || s.rfind("pb", 0) == 0) &&
            (s.find("launcher") != string::npos || s.find("patch") != string::npos ||
             s.find("update") != string::npos));
}
inline bool gameName(string n) {
    string s = low(n);
    if (isLauncher(s))
        return false;
    if (s.size() <= 4 || s.substr(s.size() - 4) != ".exe")
        return false;
    s.resize(s.size() - 4);
    s.erase(remove_if(s.begin(), s.end(), [](char ch) { return ch == ' ' || ch == '_' || ch == '-'; }),
            s.end());
    for (string base : {"pointblank", "pb"})
        for (string suffix : {"", "x64", "64", "x86", "32", "client", "client64", "clientx64", "br", "br64",
                              "brx64", "game", "dx9", "dx11", "win64shipping", "win32shipping"})
            if (s == base + suffix)
                return true;
    return false;
}
struct GamePick {
    AppProc target;
    bool launcher = false;
    unsigned z = 0, pb = 0, cb = 0, updater = 0;
    string stages() const {
        string out;
        auto add = [&](const string &n, unsigned id) {
            if (id)
                out += (out.empty() ? "" : "   ") + n + " " + to_string(id);
        };
        add("ZLauncher", z);
        add("PBLauncher", pb);
        add("CB", cb);
        add("Updater", updater);
        return out;
    }
};
inline GamePick chooseGame(const vector<AppProc> &rows, unsigned front, const AppProc &pinned,
                           unsigned last) {
    GamePick pick;
    int top = 0;
    for (auto &p : rows) {
        if (!p.pid)
            continue;
        auto n = low(p.name);
        if (n == "zlauncher.exe")
            pick.z = p.pid;
        if (n == "pblauncher.exe")
            pick.pb = p.pid;
        if (n == "zselfupdater.exe")
            pick.updater = p.pid;
        if (n == "cb.exe") {
            pick.cb = p.pid;
            continue;
        }
        if (isLauncher(p.name)) {
            pick.launcher = true;
            continue;
        }
        bool exact = pinned.pid == p.pid && low(pinned.name) == low(p.name);
        if (!exact && !gameName(p.name))
            continue;
        int score = 1 + int(p.pid == last) + 2 * int(p.window) + 4 * int(p.pid == front) + 8 * int(exact);
        if (score > top) {
            pick.target = p;
            top = score;
        }
    }
    return pick;
}
struct Rate {
    double fps = 0, low = 0;
    unsigned kind = 0;
};
struct Stream {
    deque<double> times;
    void push(double t) {
        if (!isfinite(t) || t <= 0 || (!times.empty() && t <= times.back()))
            return;
        if (!times.empty() && t - times.back() > 1.5)
            times.clear();
        times.push_back(t);
        while (times.size() > 16000 || t - times.front() > 5)
            times.pop_front();
    }
    Rate sample(double now, unsigned kind) const {
        if (times.size() < 4 || now - times.back() > 2.5 || now < times.back() - .1)
            return {};
        auto it = lower_bound(times.begin(), times.end(), times.back() - 1.05);
        if (times.end() - it < 4 || times.back() - *it < .25)
            return {};
        double fps = (times.end() - it - 1) / (times.back() - *it);
        if (fps > 5000 || fps < 1)
            return {};
        double low = 0;
        if (times.size() >= 101) {
            vector<double> d;
            d.reserve(times.size());
            for (size_t j = 1; j < times.size(); ++j)
                d.push_back(times[j] - times[j - 1]);
            size_t count = (d.size() + 99) / 100;
            nth_element(d.begin(), d.begin() + count, d.end(), greater<double>());
            double total = 0;
            for (size_t j = 0; j < count; j++)
                total += d[j];
            low = count / total;
        }
        return {fps, low, kind};
    }
};
// One outstanding call per runtime + thread. Choose the busiest recent swap chain,
// never sum DXGI and D3D9. No memory from the game is opened.
struct FrameBook {
    struct Entry {
        U chain;
        double start;
        bool test;
    };
    map<pair<unsigned, unsigned>, Entry> pending;
    map<pair<unsigned, U>, Stream> streams;
    unsigned pid = 0;
    void event(unsigned who, unsigned api, unsigned id, unsigned tid, U swap, unsigned flags, int result,
               double t) {
        if (!pid || who != pid || !tid || (api != 1 && api != 2))
            return;
        bool start = id == (api == 1 ? 42u : 1u), stop = id == (api == 1 ? 43u : 2u);
        if (!start && !stop)
            return;
        auto key = make_pair(api, tid);
        if (start) {
            if (pending.size() >= 256)
                pending.clear();
            pending[key] = {swap, t, api == 1 && (flags & 1) != 0};
        } else {
            auto i = pending.find(key);
            if (i == pending.end())
                return;
            auto e = i->second;
            pending.erase(i);
            if (e.test || result != 0 || t < e.start || t - e.start > 2)
                return;
            auto channel = make_pair(api, e.chain);
            if (streams.size() >= 32 && !streams.count(channel)) {
                auto oldest = min_element(streams.begin(), streams.end(), [](auto &a, auto &b) {
                    return (a.second.times.empty() ? 0 : a.second.times.back()) <
                           (b.second.times.empty() ? 0 : b.second.times.back());
                });
                streams.erase(oldest);
            }
            streams[channel].push(e.start);
        }
    }
    Rate read(double now) const {
        Rate best{};
        for (auto &x : streams) {
            auto r = x.second.sample(now, x.first.first);
            if (r.fps > best.fps)
                best = r;
        }
        return best;
    }
};
enum class TraceStep : unsigned { Off, Starting, Ready, Live, Permission, Error, NoData, Loss };
struct LiveData {
    AppProc game;
    bool watching = false, launcher = false, scanError = false, manual = false, enabled = true,
         overlay = true, compact = false, boost = false, wifi = false, menuKey = true, hideKey = true,
         probe = false, preview = false;
    unsigned count = 0, err = 0, corner = 1, pass = 0;
    int hot = 0;
    string stages, notice, latency = "Sem teste de rota";
    TraceStep phase = TraceStep::Off;
    Rate rate;
    vector<double> curve;
    string findStatus() const {
        if (scanError)
            return "Erro ao listar processos";
        if (!enabled)
            return "Monitor desligado";
        if (game.pid)
            return game.name + "   /   PID " + to_string(game.pid);
        return launcher          ? "Launcher aberto · falta o jogo"
               : !stages.empty() ? "Processo auxiliar · falta o jogo"
                                 : "PB fechado · detecção automática";
    }
    string phaseStatus() const {
        if (!game.pid)
            return launcher ? "Inicie o jogo no launcher." : "Abra o jogo ou selecione o processo.";
        if (!game.window)
            return "Processo ativo, sem janela visível.";
        switch (phase) {
        case TraceStep::Starting:
            return "Abrindo leitura de FPS…";
        case TraceStep::Permission:
            return "FPS precisa de permissão do Windows.";
        case TraceStep::Live:
            return string(rate.kind == 1 ? "DXGI" : "Direct3D 9") + "   /   " + to_string(game.pid);
        case TraceStep::Ready:
            return "Lendo eventos de vídeo…";
        case TraceStep::Error:
            return "Leitor indisponível · erro " + to_string(err);
        case TraceStep::Loss:
            return "Eventos perdidos. Recalculando…";
        case TraceStep::NoData:
            return "Sem quadros. Confira o PID e a janela.";
        default:
            return "Medição em pausa";
        }
    }
};
} // namespace aic
