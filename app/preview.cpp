// Render the same layout without Win32, for design checks. No game data needed.
#include "view.hpp"
#include <iostream>
using namespace aic;
string hex6(Ink i) {
    ostringstream s;
    s << "#" << hex << setw(6) << setfill('0') << i;
    return s.str();
}
struct SVG {
    ofstream out;
    int clipped = 0;
    explicit SVG(string f) : out(f) {
        out << "<svg xmlns='http://www.w3.org/2000/svg' width='960' height='646' viewBox='0 0 960 646'>";
    }
    ~SVG() { out << "</svg>"; }
    void rect(double x, double y, double w, double h, double r, Ink f, Ink edge) {
        out << "<rect x='" << x << "' y='" << y << "' width='" << w << "' height='" << h << "' rx='" << r
            << "' fill='" << hex6(f) << "' stroke='" << hex6(edge) << "'/>";
    }
    void line(double x, double y, double a, double b, Ink col, double w) {
        out << "<path d='M" << x << " " << y << "L" << a << " " << b << "' stroke='" << hex6(col)
            << "' stroke-width='" << w << "'/>";
    }
    void poly(const vector<Point> &pts, Ink color, double w) {
        out << "<polyline fill='none' stroke='" << hex6(color) << "' stroke-width='" << w << "' points='";
        for (auto p : pts)
            out << p.x << "," << p.y << " ";
        out << "'/>";
    }
    void dot(double x, double y, double r, Ink col) {
        out << "<circle cx='" << x << "' cy='" << y << "' r='" << r << "' fill='" << hex6(col) << "'/>";
    }
    void text(int x, int y, int w, int h, string s, int px, Ink col, int bold, int a) {
        out << "<clipPath id='r" << ++clipped << "'><rect x='" << x << "' y='" << y << "' width='" << w
            << "' height='" << h << "'/></clipPath>";
        out << "<text clip-path='url(#r" << clipped << ")' x='"
            << x + (a == 1   ? w / 2
                    : a == 2 ? w
                             : 0)
            << "' y='" << y + h * .5 + px * .345 << "' font-family='Liberation Sans' font-size='" << px
            << "' font-weight='" << (bold ? 700 : 400) << "' fill='" << hex6(col) << "' text-anchor='"
            << (a == 1   ? "middle"
                : a == 2 ? "end"
                         : "start")
            << "'>";
        for (char ch : s) {
            if (ch == '&')
                out << "&amp;";
            else if (ch == '<')
                out << "&lt;";
            else
                out << ch;
        }
        out << "</text>";
    }
};
int main() {
    Model m;
    m.ram = {16 * GiB, 10 * GiB};
    m.replan();
    for (int i = 0; i < 21; ++i) {
        if (i == 0) {
            m.tab = Network;
            m.msg = "O teste de rede é opcional.";
        }
        if (i == 1) {
            m.tab = Prep;
            m.root = Path("C:\\Games\\PointBlank");
            m.recent.push_back(m.root);
            m.inv->files = {{"Map.i3Pack", 100 * MiB, 0}, {"test.i3pack", 3 * GiB, 1}};
            m.inv->bytes = 100 * MiB + 3 * GiB;
            m.replan();
            m.msg = "Simulação da interface com dados fictícios.";
        }
        if (i == 2)
            m.tab = Session;
        if (i == 3)
            m.tab = Compare;
        if (i == 4) {
            m.fresh = true;
            m.groupB = true;
            m.res.sec = 1.51;
            m.times = {{false, 4.5, 0}, {true, 3.2, 1.51}};
        }
        if (i == 5) {
            m.tab = Network;
            m.hasGui = true;
            m.vpn = "Perfil de teste";
            m.routeA = measure({24, 25, 23, 24, 25, 27, 26, 25, 24, 26, 22, 26}, 4);
            m.routeB = measure({18, 22, 19, 20, 21, 19, 18, 19, 22, 21, 19, 20}, 11);
        }
        if (i == 6) {
            m.job = ProbeA;
            m.progress->done = 7;
        }
        if (i == 7) {
            m.tab = Video;
            m.job = Idle;
            m.video.desk = {1920, 1080, 144};
            m.msg = Model{}.msg;
        }
        if (i == 8) {
            auto &v = m.video;
            v.path = "env_settings.ini";
            v.cfg.parse("[Graphics]\nScreenWidth=1920\nScreenHeight=1080\nRefreshRate=144\nVSync="
                        "True\nFPSVal=120\nDynamicLight=1\n");
            v.reset();
            v.target = {1440, 1080, 144};
            v.changeMode = true;
            v.modes.push_back(v.target);
            v.vs = 0;
            v.fps = 200;
            v.light = true;
            m.msg = "Prévia com dados simulados. Nenhum arquivo foi alterado.";
        }
        if (i == 9) {
            m.tab = Session;
            m.fps = {178.4, 11.98, 4321, "Aplicativo de teste", 81.9};
        }
        if (i == 10) {
            m.tab = Home;
            m.pc.busy = 31;
            m.pc.cores = 12;
            m.pc.cpu = "Processador de teste  /  6 núcleos";
            m.pc.gpu = "Adaptador de vídeo de teste";
            m.pc.ac = 1;
            m.pc.plan = "Equilibrado";
            m.pc.backup = true;
            for (int n : {27, 23, 42, 30, 24, 43, 21, 37, 33, 39, 69, 59, 43, 65, 30, 30, 14,
                          23, 25, 51, 56, 23, 26, 31, 46, 39, 52, 59, 61, 59, 47, 44, 39, 31})
                m.pc.push(n);
        }
        if (i == 11) {
            m.tab = Presets;
            m.slots[0] = "1920 × 1080    /    144 Hz    /    200 FPS";
            m.slots[1] = "1440 × 1080    /    144 Hz    /    200 FPS";
        }
        if (i >= 12) {
            m.tab = Live;
            m.live.count = 87;
            m.live.pass = 7;
            m.live.launcher = true;
            m.live.stages = "ZLauncher 812   PBLauncher 4668   CB 5040";
            m.msg = "Prévia do painel com dados de teste.";
            if (i >= 13) {
                m.live.game = {6548, "PointBlank.exe", true};
                m.live.phase = TraceStep::Permission;
            }
            if (i >= 14) {
                m.live.rate = {181.2, 138.4, 2};
                m.live.phase = TraceStep::Live;
                m.live.latency = "Teste 24 ms  /  var. 2,0 ms  /  0 sem resposta";
                m.live.watching = true;
                m.live.curve = {153, 163, 171, 168, 175, 176, 153, 156, 144, 162, 163, 125, 165,
                                170, 166, 163, 179, 177, 171, 178, 162, 156, 164, 172, 181};
            }
            if (i == 15)
                m.tab = Home;
        }
        if(i>=16){
            m.tab=i<18?Home:SysPanel;m.advancedHome=i==17;
            m.msg="Simulação local com dados de teste.";
            m.quick.root=fs::path("D:/Jogos/PointBlank");m.quick.blocked=i==17;m.quick.map="NPort";
            m.autoMap.enabled=i==17;m.autoMap.log=i==17;m.centerDot=i==17;
            if(i==17){
                m.autoMap.stage="NPort";m.autoMap.detail="Pacotes do mapa detectados.";
                m.autoMap.last="Exemplo de leitura";m.autoMap.held=28*MiB;
            }
            if(i==19){m.sys.mode=2;m.sys.pin=100;m.sys.choice="Exemplo";m.sys.ac=true;}
            if(i==20){m.sys.admin=true;m.sys.active=true;m.sys.events.push_back("Exemplo");}
        }
        SVG svg("preview" + to_string(i) + ".svg");
        draw(svg, m);
        auto active=[&](int id){return any_of(m.hits.begin(),m.hits.end(),[&](auto h){return h.id==id;});};
        if(i==16&&(!active(MapAuto)||!active(HomeAdvanced)||!active(Live)||active(TrainingDot)||active(SysPanel)||active(MapPin)||active(Check)))return 10;
        if(i==17&&(!active(MapLog)||!active(MapCSV)||!active(MapPin)||active(QuickGo)||!active(TrainingDot)))return 11;
        if(i==18&&(!active(SysAdmin)||active(SysLevel)||!active(SysBack)))return 12;
        if(i==19&&!active(SysLevel))return 13;
        if(i==20&&(active(SysLevel)||active(SysAdmin)||!active(SysToggle)||!active(SysLog)))return 14;
        if (i == 14) {
            auto off = hudLayout(-1908, 12, 258, 60, -1920, 0, 1920, 1080, false);
            auto left = hudLayout(-1908, 12, 258, 60, -1920, 0, 1920, 1080, true);
            auto right = hudLayout(1610, 710, 290, 52, 0, 0, 1919, 1079, true);
            if (off.w != 258 || off.h != 60 || off.dotW ||
                left.x + left.dotX != -961 || left.y + left.dotY != 539 ||
                left.dotW != 2 || left.dotH != 2 || left.inPanel(left.dotX, left.dotY) ||
                right.x + right.dotX != 959 || right.y + right.dotY != 539 ||
                right.panelX != 651 || right.dotW != 1 || right.dotH != 1 ||
                right.inPanel(right.dotX, right.dotY) || !right.inPanel(right.panelX, right.panelY))
                return 15;
            SVG hud("menu.svg");
            drawHud(hud, m.live, true, false, true);
            SVG mini("mini.svg");
            drawHud(mini, m.live, false, true);
            if (hudHit(52, 134) != TempBoost || hudHit(205, 141) != WifiMode || hudHit(18, 181) != Reader ||
                hudHit(210, 191) != ProbeLive || hudHit(29, 251) != Corner || hudHit(212, 264) != Overlay ||
                hudHit(311, 21) != FoldHud || hudHit(170, 170) != 0 ||
                hudHit(44, 299) != TrainingDot || hudHit(168, 299) != 0)
                return 8;
        }
        for (auto &a : m.hits)
            for (auto &b : m.hits)
                if (&a != &b && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h)
                    return 7;
        for (auto &h : m.hits)
            if (h.x < 0 || h.y < 0 || h.x + h.w > W || h.y + h.h > H)
                return 2;
    }
}
