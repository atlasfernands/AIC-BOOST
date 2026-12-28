#pragma once
#include "fastauto.hpp"
#include "fastmap.hpp"
#include "engine.hpp"
#include "network.hpp"
#include "live.hpp"
#include "lab.hpp"
namespace aic {
constexpr int W = 960, H = 646;
using Ink = unsigned;
constexpr Ink bg = 0x091017, basePanel = 0x101A24, edge = 0x21313E, fg = 0xF2F7FB, muted = 0xA8BAC9,
              sub = 0x8DA4B7, accent = 0x68F1CD, bright = 0xD0FD71, dark = 0x071B19, chip = 0x1A2A36,
              orange = 0xFFC580;
struct Point {
    double x, y;
};
struct Hit {
    int id, x, y, w, h;
    bool contains(int a, int b) const { return a >= x && b >= y && a < x + w && b < y + h; }
};
enum Act {
    Prep = 1,
    Session,
    Compare,
    Pick,
    Recent,
    Refresh,
    ExportPlan,
    ModeAuto,
    ModeFiles,
    ModeTrace,
    Run,
    Cancel,
    SelectExe,
    BoostCpu,
    GameMode,
    Gpu,
    LoadFps,
    Hot,
    TestA,
    TestB,
    Time,
    Discard,
    ExportTime,
    Reset,
    Power,
    OpenFolder,
    About,
    Check,
    Network,
    Profiles,
    Connect,
    Disconnect,
    OpenGUI,
    VpnHelp,
    Direct,
    Tunnel,
    Limits = 50,
    Video = 60,
    PickIni,
    VideoSave,
    VideoUndo,
    Backups,
    ScreenWindows,
    VideoHelp,
    CheckConfig,
    GuideFPS,
    VideoReset,
    SelectSize,
    SelectHz,
    MaxHz,
    FpsChoice,
    VsyncChoice,
    Light,
    Effects,
    Home = 90,
    Presets,
    Tools,
    Scheme,
    RevertScheme,
    AdminFolder,
    StartBoost,
    Stats,
    Voice,
    ReportPC,
    DnsTest,
    DnsView,
    SaveSlot = 110,
    LoadSlot = 120,
    DiffSlot = 130,
    Live = 140,
    Processes,
    AutoGame,
    Rescan,
    Meter,
    Reader,
    Overlay,
    Corner,
    PreviewHud,
    TempBoost,
    WifiMode,
    ProbeLive,
    FoldHud,
    LiveInfo,
    LiveReport,
    FastMapNPort = 200,
    QuickGo, QuickUndo, QuickFolder, QuickMap, QuickSize, PcPanel, PcFocus, TrainingDot,
    MapAuto, MapLog, MapCSV, MapPin, MapTest, HomeAdvanced, SysPanel=220, SysGame, SysFollow,
    SysPin, SysLevel, SysEnergy, SysAdmin, SysLog, SysHelp, SysToggle, SysTest, SysBack
};
enum Job { Idle, Scanning, Warming, Parsing, Frames, Writing, ProbeA, ProbeB, DNSWork, QuickWarm };
static constexpr int caps[] = {0, 512, 1024, 2048, 4096};
inline string num(double x, int places = 1) {
    ostringstream o;
    o << fixed << setprecision(places) << x;
    auto s = o.str();
    replace(s.begin(), s.end(), '.', ',');
    return s;
}
inline string sizeText(U n) {
    if (n >= GiB)
        return num(double(n) / GiB, 2) + " GiB";
    if (n >= MiB)
        return num(double(n) / MiB, n < 10 * MiB ? 1 : 0) + " MiB";
    return n >= 1024 ? num(n / 1024., 0) + " KiB" : to_string(n) + " B";
}
inline string secs(double s) { return s < .01 ? num(s * 1000, 1) + " ms" : num(s, 2) + " s"; }
struct Model {
    fm::Status autoMap;fm::Sys sys;
    struct Quick {
        Path root;
        string map = "NPort", resolution, videoText, last, blocker;
        DisplayMode smaller{};
        bool reduced = false, blocked = true, restore = false;
        bool done = false, applied = false, videoAvailable = false;
        size_t changes = 0;
    } quick;
    bool advancedHome=false;
    bool pcFocus=false,focusInGame=false,focusPending=false,centerDot=false;
    unsigned focusPid=0;
    Measure routeA, routeB;
    bool hasGui = false, videoOnly = false;
    string vpn;
    Path vpnPath;
    bool vpnPanel = false;
    VideoState video;
    Machine pc;
    DnsSet dns;
    array<string, 3> slots{};
    bool dnsReady = false;
    int tab = Home, hover = 0, focus = 0, pressed = 0, limit = 0, mode = 0;
    Path root, exe;
    vector<Path> recent;
    Job job = Idle;
    shared_ptr<Progress> progress = make_shared<Progress>();
    shared_ptr<Inventory> inv = make_shared<Inventory>();
    Spans selection;
    Plan plan;
    Result res;
    bool fresh = false, finished = false;
    Mem ram;
    U cap = 0;
    Fps fps;
    LiveData live;
    bool priority = false, waiting = false, hot = false, measuring = false, groupB = false;
    Clock::time_point tick{};
    vector<Sample> times;
    string msg = "O AIC salva uma cópia das opções de vídeo antes de aplicar.";
    bool warn = false;
    vector<Hit> hits;
    bool busy() const { return job != Idle; }
    bool locked() const { return busy() || measuring; }
    void clearPrep() {
        res = {};
        fresh = false;
        finished = false;
        groupB = false;
    }
    void replan() {
        cap = budget(ram, caps[limit]);
        plan = makePlan(*inv, cap, mode ? &selection : nullptr);
        if (mode == 3 && (plan.bytes != 43011967ULL || plan.spans.size() != 33)) plan = {};
    }
    string game() const {
        if (root.empty())
            return "Point Blank";
        auto v = root.filename().u8string();
        string u = low(v);
        if (u.find("pointblank") != string::npos || u.find("point blank") != string::npos || u == "pb")
            return "Point Blank";
        return v;
    }
};
inline Ink mix(Ink a, Ink b, double t) {
    Ink v = 0;
    for (int i : {0, 8, 16})
        v |= Ink(((a >> i) & 255) * (1 - t) + ((b >> i) & 255) * t) << i;
    return v;
}
inline string cornerLabel(unsigned p) {
    static const string loc[] = {"Superior esquerdo", "Superior direito", "Inferior direito",
                                 "Inferior esquerdo"};
    return loc[p % 4];
}
constexpr int hudW = 340, hudH = 332, miniW = 258, miniH = 60;
struct HudLayout {
    int x, y, w, h, panelX, panelY, panelW, panelH, dotX, dotY, dotW, dotH;
    bool operator==(const HudLayout &o) const {
        return x == o.x && y == o.y && w == o.w && h == o.h &&
               panelX == o.panelX && panelY == o.panelY && panelW == o.panelW && panelH == o.panelH &&
               dotX == o.dotX && dotY == o.dotY && dotW == o.dotW && dotH == o.dotH;
    }
    bool inPanel(int px, int py) const {
        return px >= panelX && py >= panelY && px < panelX + panelW && py < panelY + panelH;
    }
};
inline HudLayout hudLayout(int x, int y, int w, int h, int gx, int gy, int gw, int gh, bool dot) {
    const int dw = dot ? 2 - (gw & 1) : 0, dh = dot ? 2 - (gh & 1) : 0;
    const int dx = dot ? gx + (gw - dw) / 2 : x, dy = dot ? gy + (gh - dh) / 2 : y;
    const int left = min(x, dx), top = min(y, dy);
    return {left, top, max(x + w, dx + dw) - left, max(y + h, dy + dh) - top,
            x - left, y - top, w, h, dx - left, dy - top, dw, dh};
}
inline int hudHit(int x, int y) {
    if (x >= 14 && x < 166 && y >= 282 && y < 318)
        return TrainingDot;
    if (x >= 294 && x < 330 && y >= 8 && y < 40)
        return FoldHud;
    if (y >= 125 && y < 162 && x >= 14 && x < 326 && (x < 166 || x >= 174))
        return x < 166 ? TempBoost : WifiMode;
    if (y >= 170 && y < 207 && x >= 14 && x < 326 && (x < 166 || x >= 174))
        return x < 166 ? Reader : ProbeLive;
    if (y >= 240 && y < 276 && x >= 14 && x < 326 && (x < 166 || x >= 174))
        return x < 166 ? Corner : Overlay;
    return 0;
}
template <class C> void drawHud(C &c, const LiveData &l, bool full, bool locked, bool dotEnabled = false) {
    const bool got = l.rate.fps > 0;
    const string rate = got ? num(l.rate.fps, 0) + " FPS" : "— FPS";
    const string ms = got                                ? num(1000 / l.rate.fps, 2) + " ms"
                      : l.phase == TraceStep::Permission ? "Autorizar FPS"
                                                         : "Sem leitura";
    auto txt = [&](int x, int y, int w, int h, string s, int sz, Ink ink = fg, int bold = 0,
                   int align = 0) { c.text(x, y, w, h, s, sz, ink, bold, align); };
    auto button = [&](int id, int x, int y, string label, bool selected = false) {
        Ink fill = l.hot == id && !locked ? 0x34485A : selected ? 0x174D46 : 0x1C303E;
        c.rect(x, y, 152, 36, 8, fill, selected ? 0x247765 : fill);
        txt(x + 2, y, 148, 36, label, 13, selected ? accent : fg, 1, 1);
    };
    if (!full) {
        c.rect(0, 0, miniW, miniH, 10, basePanel, edge);
        c.rect(9, 10, 3, 40, 1, accent, accent);
        txt(20, 4, 126, 31, rate, 21, accent, 1);
        txt(132, 6, 114, 27, ms, 13, fg, 1, 2);
        txt(20, 32, 224, 21,
            l.menuKey ? "AIC   /   Ctrl + Shift + F8   menu" : "AIC   /   abra a aba No jogo", 12, muted,
            1);
        return;
    }
    c.rect(0, 0, hudW, hudH, 13, bg, edge);
    c.dot(22, 24, 5, accent);
    txt(35, 10, 253, 28,
        l.preview ? "AIC   /   PRÉVIA"
        : locked  ? (l.menuKey ? "AIC   /   Ctrl + Shift + F8   menu" : "AIC   /   Painel no jogo")
                  : "AIC   /   CONTROLES",
        13, accent, 1);
    txt(292, 7, 38, 30, "−", 23, muted, 1, 1);
    txt(15, 39, 181, 43, rate, 31, fg, 1);
    txt(176, 42, 148, 34, ms, 17, got ? bright : orange, 1, 2);
    txt(16, 82, 310, 19,
        l.rate.low > 0 ? "1% low  " + num(l.rate.low) + " FPS    /    " + l.phaseStatus() : l.phaseStatus(),
        13, muted);
    txt(16, 101, 310, 20, l.probe ? "Medindo rota de diagnóstico…" : l.latency, 13, muted);
    button(TempBoost, 14, 125, l.boost ? "Restaurar PC" : "Acelerar PC", l.boost);
    button(WifiMode, 174, 125, l.wifi ? "Restaurar Wi-Fi" : "Reduzir lag Wi-Fi", l.wifi);
    button(Reader, 14, 170,
           l.phase == TraceStep::Permission ? "Autorizar FPS"
           : got                            ? "Reiniciar FPS"
                                            : "Medir FPS");
    button(ProbeLive, 174, 170, l.watching ? "Parar medição" : "Monitorar rede");
    txt(15, 210, 310, 26,
        l.preview          ? "Amostra simulada. Sem ações nesta prévia."
        : l.notice.empty() ? (locked ? (l.menuKey ? "Use Ctrl + Shift + F8 para interagir."
                                                  : "Atalho indisponível. Use a aba No jogo.")
                                     : "Ctrl + Shift   /   F5 FPS   F6 PC   F7 Wi-Fi   F10 rede")
                           : l.notice,
        12, l.notice.empty() ? muted : orange, 1);
    button(Corner, 14, 240, "Mudar canto");
    button(Overlay, 174, 240, "Ocultar painel");
    button(TrainingDot, 14, 282, dotEnabled ? "Desligar ponto verde" : "Ligar ponto verde", dotEnabled);
}
template <class C> void draw(C &c, Model &m) {
    m.hits.clear();
    auto text = [&](int x, int y, int w, int h, string s, int px = 14, Ink z = fg, int bold = 0,
                    int align = 0) { c.text(x, y, w, h, s, px, z, bold, align); };
    auto box = [&](int x, int y, int w, int h, int r = 14, Ink color = basePanel, Ink border = edge) {
        c.rect(x, y, w, h, r, color, border);
    };
    auto bind = [&](int id, int x, int y, int w, int h, bool enabled) {
        if (enabled)
            m.hits.push_back({id, x, y, w, h});
    };
    auto btn = [&](int id, int x, int y, int w, int h, string label, int kind = 0, bool ok = true,
                   int px = 14) {
        bind(id, x, y, w, h, ok);
        Ink fill = kind == 1 ? accent : kind == 2 ? 0x153D3A : chip;
        if (ok && m.hover == id)
            fill = mix(fill, fg, .1);
        if (ok && m.pressed == id)
            fill = mix(fill, dark, .2);
        if (!ok)
            fill = 0x15212B;
        box(x, y, w, h, min(10, h / 4), fill, m.focus == id ? fg : kind == 2 && ok ? 0x2B685E : fill);
        text(x + 4, y, w - 8, h, label, px,
             !ok         ? 0x788C9C
             : kind == 1 ? dark
             : kind == 2 ? accent
                         : fg,
             1, 1);
    };
    auto tag = [&](int x, int y, string s, Ink color = sub, int width = 380) {
        text(x, y, width, 20, s, 11, color, 1);
    };
    auto rule = [&](int x, int y, int w) { c.line(x, y, x + w, y, edge, 1); };
    auto bar = [&](int x, int y, int w, double f, Ink color) {
        box(x, y, w, 7, 3, chip, chip);
        int n = int(w * clamp(f, 0., 1.));
        if (n > 3)
            box(x, y, n, 7, min(n / 2, 3), color, color);
    };
    bool free = !m.locked(), has = !m.root.empty(), loaded = !m.inv->files.empty(),
         canStart = free && m.plan.bytes > 0;
    c.rect(0, 0, W, H, 0, bg, bg);
    c.dot(48, 36, 16, accent);
    c.dot(54, 30, 14, bg);
    c.dot(60, 30, 4, bright);
    c.line(28, 43, 68, 29, bg, 5);
    c.line(28, 43, 68, 29, accent, 2);
    text(79, 17, 176, 38, "AIC Boost", 24, fg, 1);
    int tx = 202;
    for (int id : {Home, Live, Video, Presets, Network, Prep, Session, Compare}) {
        if (m.tab == Home || m.tab==SysPanel || (m.videoOnly && id != Video && id != Presets))
            continue;
        string title = id == Home      ? "Início"
                       : id == Live    ? "No jogo"
                       : id == Video   ? "Vídeo"
                       : id == Presets ? "Perfis"
                       : id == Network ? "Rede"
                       : id == Prep    ? "Preparar"
                       : id == Session ? "Análise"
                                       : "Teste A/B";
        int tw = id == Prep || id == Compare ? 81 : id == Session || id == Live ? 74 : 65;
        bind(id, tx, 6, tw, 60, true);
        text(tx, 6, tw, 60, title, 14,
             id == m.tab                        ? accent
             : (m.hover == id || m.focus == id) ? fg
                                                : muted,
             1, 1);
        if (id == m.tab || id == m.focus)
            c.line(tx + 16, 70, tx + tw - 16, 70, id == m.focus ? fg : accent, 3);
        tx += tw;
    }
    if (m.tab == Home) {
        c.line(218,24,218,48,edge,1);
        text(233,20,146,32,"Point Blank",15,muted,1);
        if(m.advancedHome){
            btn(SysPanel,370,17,132,38,m.sys.locked()?"Sistema ativo":"Sistema",2,free,14);
            btn(PcPanel,510,17,160,38,"Ferramentas",0,free,14);
        }
        btn(Live,681,17,110,38,"Contador FPS",0,true,13);
        btn(HomeAdvanced,800,17,132,38,m.advancedHome?"Voltar ao básico":"Avançado",0,true,13);
    } else if(m.tab==SysPanel){
        text(239,20,400,32,m.sys.admin?"Sistema   /   Administrador":"Sistema",16,muted,1);
        btn(SysBack,710,17,222,38,m.sys.admin?"Fechar administrador":"Voltar ao início",0,true,14);
    } else {
    c.dot(777, 36, 4, m.ram.free <= reserveRam(m.ram) ? orange : accent);
    text(790, 20, 146, 32, sizeText(m.ram.free) + " livres", 13, muted, 1);
    }
    rule(0, 72, W);
    if (m.tab == Home) {
        if (m.advancedHome) {
#include "home.inc"
        } else {
#include "home-simple.inc"
        }
    } else if(m.tab==SysPanel){
#include "system.inc"
    } else if (m.tab == PcPanel) {
        auto &p = m.pc;
        text(28, 89, 530, 39, "Painel do PC", 28, fg, 1);
        text(29, 128, 610, 22, "AIC Boost     /     Perfil local     •     Sem conta", 14, muted);
        btn(ReportPC, 591, 99, 164, 43, "Relatório do PC", 0, free, 13);
        btn(Tools, 767, 99, 165, 43, "Ferramentas", 2, free);
        box(28, 166, 277, 145);
        box(319, 166, 278, 145);
        box(611, 166, 321, 145);
        tag(48, 183, "USO DA CPU", accent, 151);
        text(48, 207, 223, 37, p.busy < 0 ? "Aguardando" : num(p.busy, 0) + "%", 26, fg, 1);
        text(152, 211, 130, 31, to_string(p.cores) + " lógicos", 13, muted, 0, 2);
        vector<Point> series;
        for (size_t i = 0; i < p.history.size(); i++)
            series.push_back({48. + (34 - p.history.size() + i) * 7.16, 290. - p.history[i] * .38});
        for (int y : {256, 272, 290})
            rule(48, y, 237);
        if (series.size() > 1)
            c.poly(series, accent, 2);
        tag(339, 183, "RAM DISPONÍVEL", accent, 218);
        text(339, 207, 232, 37, sizeText(m.ram.free), 25, fg, 1);
        text(339, 248, 230, 22, "Total de " + sizeText(m.ram.total), 13, muted);
        bar(339, 281, 237, m.ram.total ? double(m.ram.free) / m.ram.total : 0, m.cap ? accent : orange);
        tag(631, 183, "TELA PRINCIPAL", accent, 251);
        text(631, 207, 277, 37, m.video.desk.valid() ? to_string(m.video.desk.hz) + " Hz" : "Indisponível",
             25, fg, 1);
        text(631, 248, 279, 21,
             m.video.desk.valid() ? m.video.desk.size() + "    " + aspect(m.video.desk)
                                  : "Confira o driver",
             14, fg);
        text(631, 273, 280, 22, p.gpu, 13, muted);
        box(28, 326, 521, 258);
        tag(48, 344, "SISTEMA", accent, 238);
        text(273, 341, 254, 25,
             p.ac == 1   ? "Na tomada"
             : p.ac == 0 ? "Na bateria"
                         : "Energia",
             13, p.ac == 0 ? orange : muted, 1, 2);
        text(48, 373, 477, 30, p.cpu, 16, fg, 1);
        text(48, 409, 474, 22, "Plano de energia    /    " + p.plan, 14, muted);
        btn(Scheme, 48, 444, 235, 40, "Trocar plano", 2, free, 14);
        btn(RevertScheme, 294, 444, 233, 40, "Restaurar plano", 0, free && p.backup, 14);
        rule(48, 504, 479);
        tag(48, 519, "DIAGNÓSTICO", sub, 190);
        text(48, 540, 480, 27, gradeTip(p.busy, m.ram, m.video.desk, m.video.modes), 14, fg, 1);
        box(564, 326, 368, 258, 14, 0x10272B, 0x24504D);
        tag(584, 344, "POINT BLANK   /   AO VIVO", accent, 305);
        text(584, 370, 328, 32,
             m.live.rate.fps > 0
                 ? num(m.live.rate.fps, 0) + " FPS    /    " + num(1000 / m.live.rate.fps, 2) + " ms"
             : m.live.game.pid ? "Jogo detectado"
             : m.live.launcher ? "Launcher aberto"
             : m.live.enabled  ? "Detecção automática"
                               : "Monitor desligado",
             20, fg, 1);
        text(584, 403, 328, 24,
             m.live.game.pid    ? m.live.findStatus()
             : m.live.scanError ? "Falha ao listar processos."
             : m.live.launcher  ? "Falta abrir o cliente do jogo."
                                : "Veja os processos e o painel de FPS.",
             13, muted);
        btn(Live, 584, 440, 159, 49, "Painel no jogo", 1, true, 14);
        btn(StartBoost, 752, 440, 160, 49, "Otimizar vídeo", 2, free, 14);
        btn(Stats, 584, 503, 159, 49, "Arena e K/D", 0, free, 14);
        btn(Voice, 752, 503, 160, 49, "Voz local", 0, free, 14);
    } else if (m.tab == Live) {
        auto &l = m.live;
        const bool on = l.game.pid > 0, measured = l.rate.fps > 0;
        text(28, 88, 640, 40, "Painel no jogo", 27, fg, 1);
        text(29, 129, 521, 23, l.findStatus(), 15, on ? accent : muted, 1);
        btn(LiveReport, 565, 98, 153, 42, "Relatório", 0);
        btn(Meter, 731, 98, 201, 42, l.enabled ? "Desligar monitor" : "Ligar monitor", l.enabled ? 0 : 1);
        box(28, 166, 535, 212);
        tag(48, 182, "PROCESSOS   /   " + to_string(l.count) + " NA SESSÃO", accent, 480);
        text(48, 208, 491, 29, l.phaseStatus(), 19, fg, 1);
        text(48, 245, 492, 22,
             !l.stages.empty() ? l.stages
             : l.manual        ? "Escolha manual até o processo terminar."
                               : "Detecção pelo nome do jogo, sem escolher pasta.",
             12, muted);
        text(48, 270, 492, 22,
             l.scanError
                 ? "Não foi possível ler a lista do Windows."
                 : "Leitura " + to_string(l.pass) + "    /    " +
                       (l.game.window ? "Janela encontrada" : "Use Processos para escolher outra janela."),
             13, sub);
        btn(Processes, 48, 310, 181, 44, "Processos", 1, l.enabled);
        btn(AutoGame, 240, 310, 142, 44, "Automático", l.manual ? 0 : 2, l.enabled);
        btn(Rescan, 393, 310, 148, 44, "Atualizar", 0, l.enabled);
        box(578, 166, 354, 212, 14, 0x10272B, 0x24504D);
        tag(598, 182, "FPS DO APLICATIVO", accent, 265);
        text(598, 204, 190, 43, measured ? num(l.rate.fps, 0) + " FPS" : "— FPS", 29, fg, 1);
        text(759, 210, 151, 35, measured ? num(1000 / l.rate.fps, 2) + " ms" : "Sem amostra", 14, muted, 1,
             2);
        vector<Point> curve;
        double ymax = 60;
        for (double t : l.curve)
            ymax = max(ymax, t);
        for (size_t i = 0; i < l.curve.size(); i++)
            curve.push_back({599. + (32 - l.curve.size() + i) * 10., 279. - 27 * l.curve[i] / ymax});
        rule(598, 280, 310);
        if (curve.size() > 1)
            c.poly(curve, accent, 2);
        text(598, 282, 310, 24,
             l.rate.low > 0 ? "1% low     " + num(l.rate.low) + " FPS" : "DXGI e Direct3D 9   /   Present",
             13, muted);
        btn(Reader, 598, 311, 313, 43,
            !on                                ? "Testar FPS no Direct3D"
            : l.phase == TraceStep::Permission ? "Autorizar FPS no Windows"
            : measured                         ? "Reiniciar medição"
                                               : "Tentar medir FPS",
            l.phase == TraceStep::Permission || !on ? 1 : 0, l.enabled);
        box(28, 393, 904, 191);
        tag(48, 408, "PAINEL AUTOMÁTICO", accent, 260);
        text(298, 403, 609, 28,
             l.menuKey && l.hideKey
                 ? "Ctrl + Shift + F8   menu       Ctrl + Shift + F9   ocultar ou mostrar"
                 : "Um atalho está ocupado. Use os controles abaixo.",
             13, muted, 1, 2);
        btn(Overlay, 48, 441, 191, 40, l.overlay ? "Ocultar painel" : "Mostrar painel", l.overlay ? 2 : 1,
            l.enabled);
        btn(Corner, 248, 441, 218, 40, cornerLabel(l.corner), 0, l.enabled);
        btn(PreviewHud, 475, 441, 207, 40, "Ver prévia", 0, l.enabled);
        btn(LiveInfo, 691, 441, 219, 40, "Como usar", 0);
        btn(TempBoost, 48, 494, 278, 40, l.boost ? "Restaurar energia" : "Acelerar PC", l.boost ? 2 : 0,
            on || l.boost);
        btn(WifiMode, 338, 494, 273, 40, l.wifi ? "Restaurar Wi-Fi" : "Reduzir lag Wi-Fi", l.wifi ? 2 : 0,
            on || l.wifi);
        btn(ProbeLive, 623, 494, 287, 40, l.watching ? "Parar monitor de rede" : "Monitorar rede",
            l.watching ? 2 : 0, on);
        btn(TrainingDot, 48, 541, 226, 31, m.centerDot ? "Desligar ponto verde" : "Ligar ponto verde", m.centerDot ? 2 : 0, l.enabled);
        text(290, 543, 620, 26,
             l.notice.empty() ? "Aparece sobre o jogo em foco. Prefira janela sem bordas." : l.notice, 14,
             l.notice.empty() ? muted : fg);
    } else if (m.tab == Presets) {
        bool ready = m.video.loaded() && free;
        text(28, 89, 660, 38, "Perfis de vídeo", 27, fg, 1);
        text(28, 128, 687, 23, "Guarde até 22 opções do INI já salvo pelo jogo. Mantenha o PB fechado.", 14,
             muted);
        btn(PickIni, 737, 99, 195, 43, ready ? "Reabrir o INI" : "Abrir INI do PB", ready ? 0 : 1, free);
        for (int i = 0; i < 3; i++) {
            int y = 169 + i * 109;
            bool saved = !m.slots[i].empty();
            box(28, y, 904, 96);
            box(48, y + 23, 48, 50, 10, 0x153D3A, 0x28665D);
            text(48, y + 23, 48, 50, string(1, char('A' + i)), 21, accent, 1, 1);
            text(115, y + 16, 374, 30, "Perfil " + string(1, char('A' + i)), 18, fg, 1);
            text(115, y + 49, 390, 25, saved ? m.slots[i] : "Nenhum perfil salvo", 14, muted);
            btn(SaveSlot + i, 516, y + 27, 124, 42, saved ? "Substituir" : "Guardar", saved ? 0 : 2, ready,
                13);
            btn(DiffSlot + i, 650, y + 27, 124, 42, "Comparar", 0, saved && ready, 13);
            btn(LoadSlot + i, 784, y + 27, 126, 42, "Aplicar", 2, saved && ready, 13);
        }
        box(28, 505, 904, 79, 12, 0x10272B, 0x254A48);
        text(48, 516, 837, 24,
             "Para testar dois ajustes, guarde A, altere uma opção no PB e depois guarde B.", 15, accent,
             1);
        text(48, 546, 835, 23,
             "O AIC revisa as diferenças antes de gravar e mantém um backup da configuração anterior.", 14,
             muted);
    } else if (m.tab == Video) {
        auto &v = m.video;
        bool ready = v.loaded(), editable = ready && free;
        bool canMode = editable && !v.modes.empty() && decimal(v.cfg.get("refreshrate"));
        bool canFps = editable && decimal(v.cfg.get("fpsval"));
        bool canSync = editable && !booleanValue(v.cfg.get("vsync"), false).empty();
        bool pending = v.changeMode || v.fps || v.vs != -1 || v.light || !v.manual.empty();
        int fps = v.fps ? v.fps : v.cfg.number("fpsval");
        auto mode = v.target;
        string sync =
            v.vs == 0   ? "Desativar"
            : v.vs == 1 ? "Ativar"
            : canSync ? (v.cfg.get("vsync") == booleanValue(v.cfg.get("vsync"), true) ? "Manter ligada"
                                                                                      : "Manter desligada")
                      : "Indisponível";
        text(28, 89, 520, 38, "Vídeo do Point Blank", 27, fg, 1);
        text(29, 128, 520, 24, "Monitor principal    /    " + v.desk.label(), 14, muted);
        if (!m.videoOnly)
            btn(AdminFolder, 388, 99, 165, 42, "Pasta protegida", 2, free, 14);
        btn(ScreenWindows, 565, 99, 171, 42, "Tela no Windows", 0, free);
        btn(PickIni, 748, 99, 184, 42, ready ? "Trocar arquivo" : "Abrir INI do PB", ready ? 0 : 1, free);
        box(28, 168, 546, 416);
        tag(50, 187, "PREFERÊNCIAS DO JOGO", accent, 254);
        text(298, 185, 252, 24, ready ? "EnvSet   /   env_settings.ini" : "Aguardando arquivo", 13,
             ready ? fg : muted, 1, 2);
        rule(50, 223, 502);
        tag(50, 243, "RESOLUÇÃO", sub, 240);
        tag(310, 243, "TAXA DO MONITOR", sub, 182);
        btn(SelectSize, 50, 272, 246, 46,
            ready ? mode.size() + (aspect(mode).empty() ? "" : "    ·    " + aspect(mode))
                  : "Selecionar resolução",
            0, canMode, 15);
        btn(SelectHz, 310, 272, 107, 46, ready && mode.hz ? to_string(mode.hz) + " Hz" : "Taxa", 0, canMode,
            15);
        btn(MaxHz, 429, 272, 123, 46, "Maior Hz", 2, canMode);
        tag(50, 340, "LIMITE SOLICITADO", sub, 250);
        tag(310, 340, "SINCRONIZAÇÃO VERTICAL", sub, 230);
        btn(FpsChoice, 50, 369, 246, 46,
            canFps ? (v.fps ? to_string(v.fps) + " FPS"
                      : fps ? "Manter " + to_string(fps) + " FPS"
                            : "Manter valor")
                   : "FPS indisponível",
            v.fps ? 2 : 0, canFps, 15);
        btn(VsyncChoice, 310, 369, 242, 46, sync, v.vs >= 0 ? 2 : 0, canSync, 15);
        rule(50, 441, 502);
        text(50, 460, 290, 27, "Perfil leve", 18, fg, 1);
        text(50, 490, 297, 22, "Reduz efeitos visuais compatíveis.", 14, muted);
        btn(Light, 370, 464, 182, 45, v.light ? "Perfil selecionado" : "Selecionar perfil", v.light ? 2 : 0,
            editable);
        btn(GuideFPS, 50, 530, 164, 36, "Sugestão de FPS", 2, free, 13);
        btn(CheckConfig, 223, 530, 159, 36, "Conferir INI", 0, editable, 13);
        btn(VideoReset, 391, 530, 161, 36, "Descartar seleção", 0, editable && pending, 13);
        box(590, 168, 342, 416);
        tag(611, 187, ready ? "RESUMO DA SELEÇÃO" : "ANTES DE COMEÇAR", accent, 286);
        if (ready) {
            text(611, 220, 298, 34, fps ? to_string(fps) + " FPS" : "Definido pelo PB", 23, fg, 1);
            text(611, 260, 298, 22,
                 fps ? num(1000. / fps, 2) + " ms por quadro na meta" : "Confira Máx. FPS no jogo.", 14,
                 muted);
            rule(611, 297, 299);
            text(611, 311, 299, 24, fps > 200 ? "Valor experimental" : "Limite e desempenho", 15,
                 fps > 200 ? orange : fg, 1);
            text(611, 341, 297, 21,
                 fps > 200 ? "O PB pode ignorar ou limitar a meta." : "Os FPS reais dependem do jogo,", 13,
                 muted);
            text(611, 362, 297, 21,
                 fps > 200 ? "Confira o resultado dentro do jogo." : "do PC e do driver de vídeo.", 13,
                 muted);
        } else {
            text(611, 222, 300, 27, "1    Feche o jogo e o launcher.", 16, fg, 1);
            text(611, 263, 300, 28, "2    Abra o arquivo do PB.", 16, fg, 1);
            text(641, 292, 270, 22, "EnvSet  /  env_settings.ini", 14, muted);
            text(611, 332, 300, 27, "3    Revise os ajustes.", 16, fg, 1);
            text(641, 361, 270, 22, "O AIC cria um backup ao salvar.", 13, muted);
        }
        btn(VideoHelp, 611, 406, 123, 34, "Sobre FPS", 0, true, 13);
        btn(Effects, 744, 406, 166, 34,
            v.manual.empty() ? "Editar efeitos" : "Efeitos  /  " + to_string(v.manual.size()),
            v.manual.empty() ? 0 : 2, editable, 13);
        btn(Backups, 611, 451, 128, 38, "Backups", 0, free, 13);
        btn(VideoUndo, 749, 451, 161, 38, "Restaurar anterior", 0, editable, 13);
        btn(VideoSave, 611, 508, 299, 57, "Revisar e aplicar", 1, editable && pending, 16);
    } else if (m.tab == Network) {
        const bool running = m.job == ProbeA || m.job == ProbeB || m.job == DNSWork;
        text(28, 89, 690, 38, "Rotas de rede", 27, fg, 1);
        text(30, 129, 895, 23,
             "Compare antes de abrir o Point Blank. A medição usa o endereço de suporte, fora da partida.",
             14, muted);
        box(28, 168, 347, 324);
        box(391, 168, 541, 324);
        tag(49, 187, "VPN INTEGRADA", accent, 290);
        text(48, 212, 300, 32, "OpenVPN  +  Wintun", 20, fg, 1);
        c.dot(52, 266, 4, m.hasGui ? accent : orange);
        text(66, 254, 291, 24,
             m.vpnPanel ? "Painel aberto  /  confira a sessão"
             : m.hasGui ? "Pronta para receber seu perfil"
                        : "Repare a instalação do AIC",
             13, muted);
        btn(Profiles, 48, 291, 307, 39, m.vpn.empty() ? "Escolher arquivo .ovpn" : m.vpn, 0,
            free && m.hasGui && !m.vpnPanel, 14);
        btn(Connect, 48, 343, 171, 43, m.vpnPanel ? "Ver conexão" : "Conectar", 1,
            m.hasGui && free && (m.vpnPanel || !m.vpn.empty()), 14);
        btn(VpnHelp, 230, 343, 125, 43, "Como usar", 0, true, 13);
        btn(DnsTest, 48, 400, 307, 36, m.job == DNSWork ? "Testando o DNS…" : "Testar DNS do Windows", 2,
            free, 13);
        btn(DnsView, 48, 446, 307, 29, "Ver último teste de DNS", 0, free && m.dnsReady, 12);
        tag(412, 187, "DIAGNÓSTICO ANTES DO JOGO", accent, 290);
        text(705, 185, 203, 24, "12 tentativas por rota", 12, muted, 1, 2);
        text(412, 214, 496, 24, "Destino de referência   /   201.77.235.100", 14, fg, 1);
        rule(412, 251, 497);
        text(412, 263, 123, 21, "Rota", 12, sub, 1);
        text(538, 263, 106, 21, "Mediana", 12, sub, 1, 2);
        text(648, 263, 104, 21, "Variação", 12, sub, 1, 2);
        text(752, 263, 157, 21, "Sem resposta", 12, sub, 1, 2);
        auto route = [&](int y, const Measure &q, string label, bool b) {
            text(412, y, 136, 28, label, 15, b ? accent : fg, 1);
            text(535, y, 109, 28, q.ok ? num(q.med, 1) + " ms" : "—", 15, fg, 1, 2);
            text(647, y, 105, 28, q.pairs ? num(q.jitter, 1) + " ms" : "—", 15, fg, 1, 2);
            text(758, y, 150, 28, q.complete() ? to_string(NetCount - q.ok) + " / 12" : "—", 15,
                 q.complete() && q.ok != NetCount ? orange : fg, 1, 2);
        };
        route(293, m.routeA, "A   Direta", false);
        route(334, m.routeB, "B   Com VPN", true);
        rule(412, 375, 497);
        if (running) {
            bar(412, 402, 349, double(m.progress->done) / (m.job == DNSWork ? 9 : NetCount), accent);
            text(412, 420, 350, 32,
                 string("Medindo ") +
                     (m.job == DNSWork  ? "DNS"
                      : m.job == ProbeA ? "A"
                                        : "B") +
                     "   /   " + to_string(m.progress->done) + (m.job == DNSWork ? " de 9" : " de 12"),
                 14, fg, 1);
            btn(Cancel, 780, 397, 130, 47, "Cancelar", 0, !m.progress->stop, 14);
        } else {
            btn(Direct, 412, 392, 242, 44, "Medir A   /   Sem VPN", m.routeA.complete() ? 0 : 1, free, 14);
            btn(Tunnel, 666, 392, 244, 44, "Medir B   /   Com VPN", m.routeA.complete() ? 1 : 0,
                free && m.routeA.complete(), 14);
            text(411, 446, 500, 27, "Aguarde o IP no painel da VPN antes de medir B.", 13, muted);
        }
        box(28, 508, 904, 76, 12, 0x10272B, 0x254A48);
        text(49, 516, 870, 29,
             running ? "Aguarde a conclusão antes de iniciar o jogo." : compareRoutes(m.routeA, m.routeB),
             16, accent, 1);
        text(49, 546, 862, 26,
             "ICMP mede o caminho até a referência. Não mede o registro dos tiros, a cadência ou o ping da "
             "sala.",
             13, muted);
    } else if (m.tab == Prep) {

        // Independent topographic motif for the selected game's banner.
        box(28, 92, 904, 158, 16, 0x10252B, 0x244047);
        for (int j = 0; j < 19; j++) {
            vector<Point> pts;
            for (int k = 0; k <= 125; k++) {
                double t = 6.2831853 * k / 125., s = 1 + .105 * sin(t * 3 + .12 * j) +
                                                     .075 * cos(5 * t - .075 * j) + .06 * sin(2 * t);
                double x = 704 + (26 + j * 9.7) * s * cos(t) + 16 * sin(t),
                       y = 171 + (10 + j * 3.85) * s * sin(t);
                if (x < 922 && x > 464 && y >= 94 && y < 249)
                    pts.push_back({x, y});
                else {
                    if (pts.size() > 1)
                        c.poly(pts, 0x245158, 1);
                    pts.clear();
                }
            }
            if (pts.size() > 1)
                c.poly(pts, 0x245158, 1);
        }
        c.poly({{509, 218},
                {557, 218},
                {599, 176},
                {655, 176},
                {701, 130},
                {764, 130},
                {802, 168},
                {854, 168},
                {883, 139}},
               0x58D3B3, 2);
        for (Point p : vector<Point>{{509, 218}, {599, 176}, {701, 130}, {802, 168}, {883, 139}}) {
            c.dot(p.x, p.y, 6, 0x10252B);
            c.dot(p.x, p.y, 3.5, accent);
        }
        c.dot(701, 130, 11, 0x335E53);
        c.dot(701, 130, 6, bright);
        c.dot(701, 130, 2, dark);
        tag(50, 108, has ? "PERFIL ATIVO" : "PERFIL SUGERIDO", accent);
        text(48, 129, 430, 41, m.game(), 30, fg, 1);
        text(50, 171, 430, 23, has ? m.root.u8string() : "Selecione a pasta do PB ou de outro jogo.", 14,
             muted);
        btn(Pick, 50, 204, 157, 32, has ? "Trocar pasta" : "Escolher pasta", has ? 0 : 1,
            free && !m.priority && !m.waiting, 13);
        btn(Recent, 216, 204, 106, 32, "Perfis", 0, free && !m.recent.empty() && !m.priority && !m.waiting,
            13);
        btn(Refresh, 331, 204, 125, 32, "Reanalisar", 0, has && free, 13);
        box(28, 266, 531, 318);
        box(575, 266, 357, 318);
        text(50, 282, 290, 30, "Pré-carregamento", 21, fg, 1);
        btn(Hot, 354, 282, 183, 32, m.hot ? "Atalhos ativos" : "Ativar atalhos", m.hot ? 2 : 0, free, 13);
        tag(50, 329, "ORIGEM DOS DADOS");
        btn(ModeAuto, 50, 355, 118, 36, "Mapas", m.mode == 0 ? 2 : 0, free, 13);
        btn(FastMapNPort, 174, 355, 120, 36, "FastMap NPort", m.mode == 3 ? 2 : 0, free && loaded, 12);
        btn(ModeFiles, 300, 355, 115, 36, "Pacotes", m.mode == 1 ? 2 : 0, free && loaded, 13);
        btn(ModeTrace, 421, 355, 116, 36, "CSV", m.mode == 2 ? 2 : 0, free && loaded, 13);
        text(50, 398, 487, 24,
             m.mode == 0   ? "Prioriza nomes de mapas, depois os demais pacotes."
             : m.mode == 1 ? "Somente os pacotes que você selecionou."
                           : m.mode == 3 ? "NPort: 33 faixas / 8 pacotes / 41 MiB."
                           : "Usando os intervalos do CSV do Process Monitor.",
             13, muted);
        rule(50, 436, 487);
        tag(50, 448, "LIMITE DE LEITURA");
        text(270, 447, 266, 21, "Teto atual  " + sizeText(m.cap), 13, accent, 1, 2);
        const char *names[] = {"Auto", "512 MiB", "1 GiB", "2 GiB", "4 GiB"};
        for (int i = 0; i < 5; i++)
            btn(Limits + i, 50 + i * 99, 477, 91, 36, names[i], m.limit == i ? 2 : 0, free, 13);
        text(50, 526, 487, 22, "Usa o cache do Windows sem reservar toda essa RAM.", 13, muted);
        text(50, 548, 487, 22, "Prepare com o PB fechado. O painel detecta o jogo ao abrir.", 13, muted);
        tag(597, 285, m.finished ? "ÚLTIMA LEITURA" : "PLANO DE LEITURA", accent, 310);
        string headline = m.job == Scanning  ? "Analisando…"
                          : m.job == Warming ? sizeText(m.progress->done)
                          : !has             ? "Sem pasta"
                          : m.finished       ? sizeText(m.res.bytes)
                                             : sizeText(m.plan.bytes);
        text(595, 309, 316, 44, headline, 31, fg, 1);
        string detail;
        if (m.job == Scanning)
            detail = to_string(m.progress->seen) + " itens verificados";
        else if (m.job == Warming)
            detail = "de " + sizeText(m.progress->total) + " planejados";
        else if (m.finished)
            detail = to_string(m.res.files) + " arquivos em " + secs(m.res.sec);
        else if (loaded)
            detail = to_string(m.plan.count) + " de " + to_string(m.inv->files.size()) + " arquivos  /  " +
                     sizeText(m.inv->bytes);
        else
            detail = has ? "Nenhum pacote compatível" : "Aguardando seleção do jogo";
        text(597, 357, 313, 23, detail, 14, muted);
        double frac = m.finished         ? double(m.res.bytes) / max<U>(1, m.plan.bytes)
                      : m.job == Warming ? double(m.progress->done) / max<U>(1, m.progress->total)
                                         : double(m.plan.bytes) / max<U>(1, m.cap);
        bar(597, 396, 313, frac, m.finished && !m.fresh ? orange : accent);
        text(597, 416, 313, 23,
             m.finished || m.job == Warming ? "Progresso da leitura" : "Uso do limite de leitura", 13,
             muted);
        text(775, 416, 135, 23, num(frac * 100, 0) + "%", 13, fg, 1, 2);
        btn(ExportPlan, 597, 455, 313, 38, "Ver arquivos do plano", 0, loaded && free, 14);
        if (m.busy())
            btn(Cancel, 597, 506, 313, 53, m.progress->stop ? "Cancelando…" : "Cancelar", 0,
                !m.progress->stop, 16);
        else
            btn(Run, 597, 506, 313, 53, m.mode == 3 ? "Ativar FastMap" : m.finished ? "Preparar novamente" : "Preparar jogo", 1, canStart,
                16);
    } else if (m.tab == Session) {
        text(28, 93, 900, 38, "Desempenho da sessão", 26, fg, 1);
        text(29, 135, 894, 25,
             m.game() + "   /   Para FPS em tempo real e detecção automática, abra No jogo.", 14, muted);
        box(28, 178, 442, 273);
        box(486, 178, 446, 273);
        tag(50, 197, "AGENDAMENTO DA CPU", accent);
        text(50, 224, 396, 35,
             m.priority  ? "Acima do normal"
             : m.waiting ? "Busca de prioridade"
                         : "Prioridade temporária",
             21, fg, 1);
        text(50, 267, 396, 25,
             m.exe.empty() ? has ? "Escolha o .exe do jogo dentro da pasta do perfil."
                                 : "Selecione uma pasta na aba Preparar."
                           : m.exe.filename().u8string(),
             14, fg, 1);
        text(50, 303, 396, 22, "Prioridade e monitor são independentes. A classe", 14, muted);
        text(50, 326, 396, 22, "original volta ao desligar ou fechar o AIC.", 14, muted);
        btn(SelectExe, 50, 380, 161, 46, "Escolher .exe", 0, has && free && !m.priority && !m.waiting);
        btn(BoostCpu, 222, 380, 226, 46,
            m.priority  ? "Restaurar"
            : m.waiting ? "Cancelar espera"
                        : "Ativar prioridade",
            m.priority || m.waiting ? 2 : 1, !m.exe.empty() && free);
        tag(508, 197, "ANÁLISE DE QUADROS", accent);
        bool fps = m.fps.n > 0;
        text(508, 224, 398, 35, fps ? num(m.fps.fps) + " FPS" : "Fluidez da partida", 21, fg, 1);
        text(508, 267, 398, 25,
             fps ? m.fps.name + "   /   " + to_string(m.fps.n) + " intervalos"
                 : "Importe uma captura CSV do PresentMon.",
             14, fg, 1);
        text(508, 303, 398, 22,
             fps ? "P99  " + num(m.fps.p99, 2) + " ms    /    1% low  " + num(m.fps.low1) + " FPS"
                 : "Veja o FPS médio e os picos de tempo",
             14, muted);
        text(508, 326, 398, 22,
             fps ? "Em 99% da amostra o intervalo foi até esse valor." : "de quadro depois do teste.", 14,
             muted);
        btn(LoadFps, 508, 380, 402, 46, "Importar CSV de FPS", 0, free);
        box(28, 466, 904, 118);
        tag(50, 482, "CONFIGURAÇÕES DO WINDOWS", sub);
        btn(GameMode, 50, 516, 195, 44, "Modo de Jogo", 0, free);
        btn(Gpu, 256, 516, 195, 44, "Placa de vídeo", 0, free);
        btn(Power, 462, 516, 195, 44, "Energia", 0, free);
        btn(Hot, 668, 516, 242, 44, m.hot ? "Atalhos ativos" : "Ativar atalhos", m.hot ? 2 : 0, free);
    } else {
        auto s = summarize(m.times);
        text(28, 93, 630, 38, "Tempo até poder jogar", 26, fg, 1);
        text(29, 135, 900, 25,
             "Medição manual com o PB fechado. Para acompanhar FPS ao vivo, abra No jogo.", 14, muted);
        btn(Hot, 727, 96, 205, 36, m.hot ? "Atalhos ativos" : "Ativar atalhos", m.hot ? 2 : 0, free);
        box(28, 178, 442, 256);
        box(486, 178, 446, 256);
        tag(50, 197, "CRONÔMETRO", accent);
        btn(TestA, 50, 229, 192, 37, "A   Sem preparo", m.groupB ? 0 : 2, free);
        btn(TestB, 251, 229, 197, 37, "B   Com preparo", m.groupB ? 2 : 0, free && m.fresh);
        auto t = m.measuring ? chrono::duration<double>(Clock::now() - m.tick).count()
                             : (m.times.empty() ? 0 : m.times.back().elapsed);
        text(49, 279, 245, 51, num(t, 2) + " s", 34, fg, 1);
        text(261, 292, 187, 25,
             m.measuring       ? "Cronometrando"
             : m.times.empty() ? "Pronto"
                               : "Última marca",
             14, sub, 1, 2);
        btn(Time, 50, 358, 233, 50, m.measuring ? "Parar e salvar" : "Iniciar", 1, !m.busy() && has);
        btn(Discard, 294, 358, 154, 50, "Descartar", 0, m.measuring);
        tag(508, 197, "MEDIANAS DA SÉRIE", accent);
        auto line = [&](int y, string l, string v, Ink col) {
            text(508, y, 258, 27, l, 14, muted);
            text(762, y, 148, 27, v, 16, col, 1, 2);
        };
        line(234, "A   Sem preparo  (" + to_string(s.na) + ")", s.na ? secs(s.a) : "—", fg);
        line(268, "B   Com preparo  (" + to_string(s.nb) + ")", s.nb ? secs(s.b) : "—", accent);
        line(302, "B   Incluindo o preparo", s.nb ? secs(s.totalB) : "—", fg);
        rule(508, 345, 402);
        string diff = "Colete pelo menos 3 marcas por grupo.";
        if (s.na >= 3 && s.nb >= 3 && s.a > 0)
            diff = "Espera em B   " + string(s.b > s.a ? "+" : "") + num((s.b / s.a - 1) * 100) +
                   "% em relação a A";
        text(508, 365, 402, 36, diff, 15, bright, 1);
        box(28, 450, 904, 134);
        text(50, 466, 858, 22,
             "Ctrl + Alt + F7   Prepara e seleciona B.           Ctrl + Alt + F8   Inicia ou para o "
             "cronômetro.",
             14, fg, 1);
        text(50, 492, 862, 22,
             "Escolher A não esvazia o cache. Reinicie o PC entre medições de partida fria.", 14, muted);
        btn(ExportTime, 50, 526, 211, 39, "Exportar série em CSV", 0, free && !m.times.empty(), 13);
        btn(Reset, 273, 526, 187, 39, "Nova série", 0, free && !m.times.empty(), 13);
        text(475, 531, 433, 26,
             m.fresh ? "Preparo B disponível   /   " + secs(m.res.sec)
                     : "Para medir B, primeiro prepare o jogo.",
             13, sub, 1, 2);
    }
    rule(28, 603, 904);
    c.dot(35, 624, 4, m.warn ? orange : accent);
    text(48, 606, m.tab==SysPanel?610:636, 36, m.msg, 13, m.warn ? orange : muted);
    if(m.tab==SysPanel){
        btn(SysTest,658,610,136,28,"Testar prioridade",0,!m.sys.locked(),12);
        btn(SysHelp,804,610,128,28,"Ajuda  /  0.7.3",0,true,12);
        return;
    }
    if (m.tab != Home || m.advancedHome)
        btn(Check, 690, 610, 100, 28, "Autoteste", 0, free, 12);
    btn(About, 799, 610, 133, 28, "Ajuda   /   0.7.3", 0, true, 12);
}
} // namespace aic
