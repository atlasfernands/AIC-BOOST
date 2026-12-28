#pragma once
#include "network.hpp"
#include "live.hpp"
#include "lab.hpp"
#include "ovpn.hpp"
#include <stdexcept>
namespace aic {
inline bool selftest(ostream &log) {
    Path root = fs::temp_directory_path() /
                ("AIC_Boost_Test_" + to_string(Clock::now().time_since_epoch().count()));
    error_code ec;
    if (!fs::create_directory(root, ec)) {
        log << "Pasta temporária indisponível\n";
        return false;
    }
    struct Cleanup {
        Path p;
        ~Cleanup() {
            error_code e;
            fs::remove_all(p, e);
        }
    } clean{root};
    try {
        int checks = 0;
        auto check = [&](bool ok, string s) {
            if (!ok)
                throw runtime_error(s);
            ++checks;
            log << "OK  " << s << "\n";
        };
        {
            vector<AppProc> boot{{11, "ZLauncher.exe", true},
                                 {12, "PBLauncher.exe", true},
                                 {13, "CB.exe", true},
                                 {14, "ZSelfUpdater.exe", true}};
            auto st = chooseGame(boot, 13, {}, 0);
            check(st.launcher && st.z == 11 && st.cb == 13 && st.pb == 12 && st.updater == 14 &&
                      !st.target.pid,
                  "launcher, atualizador e CB não são o jogo");
            boot.push_back({20, "PointBlank.exe", false});
            check(chooseGame(boot, 11, {}, 0).target.pid == 20, "jogo aberto antes de aparecer a janela");
            boot[4].window = true;
            boot.push_back({22, "POINTBLANK_x64.EXE", true});
            check(chooseGame(boot, 22, {}, 20).target.pid == 22 &&
                      chooseGame(boot, 0, {}, 22).target.pid == 22,
                  "janela em foco e continuidade após Alt+Tab");
            check(chooseGame(boot, 0, {20, "PointBlank.exe", true}, 22).target.pid == 20,
                  "PID selecionado manualmente");
            boot.push_back({101, "Demo.exe", true});
            check(chooseGame(boot, 20, boot.back(), 20).target.pid == 101,
                  "escolha explícita de outro nome");
            check(chooseGame(boot, 22, {101, "Outra.exe", true}, 20).target.pid == 22,
                  "PID reaproveitado com outro nome");
            const vector<AppProc> restarted = {{99, "PointBlank.exe", true}};
            check(!chooseGame({}, 0, boot[4], 20).target.pid &&
                      chooseGame(restarted, 0, boot[4], 20).target.pid == 99,
                  "fechamento e reinício do jogo");
            check(!gameName("PointBlankLauncher.exe") && !gameName("CB.exe") &&
                      !gameName("PointBlankTools.exe") && gameName("Point Blank.exe") &&
                      gameName("PB_x64.exe"),
                  "nomes do cliente sem confundir utilitários");
            for (unsigned api : {1, 2})
                for (int hz : {30, 60, 144, 240, 500, 1000}) {
                    FrameBook b;
                    b.pid = 1234;
                    auto pair = [&](int pid, U id, double t, unsigned flags, int ret) {
                        b.event(pid, api, api == 1 ? 42 : 1, 7, id, flags, 0, t);
                        b.event(pid, api, api == 1 ? 43 : 2, 7, id, 0, ret, t + .0001);
                    };
                    for (int i = 0; i <= hz * 4; ++i) {
                        double t = 1. + double(i) / hz;
                        pair(1234, 9, t, 0, 0);
                        if (i % 2 == 0)
                            pair(1234, 14, t, 0, 0);
                        pair(1234, 9, t + .0004, 0, -1);
                        if (api == 1)
                            pair(1234, 9, t + .0003, 1, 0);
                        pair(202, 9, t + .0002, 0, 0);
                    }
                    auto measured = b.read(5.1);
                    check(abs(measured.fps - hz) < .01 && abs(measured.low - hz) < .01 &&
                              measured.kind == api && b.read(8).fps == 0,
                          string(api == 1 ? "DXGI" : "D3D9") + " · " + to_string(hz) +
                              " FPS, descarte e amostra expirada");
                }
            FrameBook b;
            b.pid = 55;
            b.event(55, 1, 43, 5, 0, 0, 0, 3);
            b.event(55, 1, 42, 5, 0, 0, 0, 3);
            b.event(55, 1, 43, 6, 0, 0, 0, 3);
            check(!b.read(3).fps && b.streams.empty(), "par incompleto ou thread diferente");
            Stream slow;
            for (int i = 0; i < 120; i++)
                slow.push(1. + i * .01);
            slow.push(2.29);
            auto j = slow.sample(2.3, 1);
            check(j.low > 17 && j.low < 19 && j.fps > 80 && j.fps < 100,
                  "1% low com pico sintético de 100 ms");
            slow.push(8);
            check(!slow.sample(8.1, 1).fps, "retomada sem apresentar FPS antigo");
        }
        Mem roomy{16 * GiB, 10 * GiB}, lowram{8 * GiB, 1200 * MiB};
        check(budget(roomy, 0) == 2048 * MiB && budget(roomy, 512) == 512 * MiB,
              "teto automático e manual");
        check(budget(lowram, 1024) == 0 && budget({16 * GiB, 4 * GiB}, 4096) < GiB, "reserva sob pressão");
        check(!validRoot(root.root_path()) && validRoot(root), "recusa de raiz de volume");
        fs::create_directory(root / "Maps");
        auto mapPath = root / "Maps" / fs::u8path("Estação.i3Pack");
        auto make = [](const Path &f, size_t n) {
            ofstream out(f, ios::binary);
            out << string(n, 'Z');
        };
        make(mapPath, 3 * MiB);
        make(root / "Base.i3pack", 4 * MiB);
        make(root / "AUDIO.PAK", MiB);
        make(root / "Skip.exe", 4096);
        make(root / "Skip.dll", 128);
        make(root / "Skip.txt", 32);
#ifndef _WIN32
        fs::create_symlink(mapPath, root / "other.pak");
        fs::create_directory_symlink(root, root / "round");
#endif
        Progress p;
        auto inv = scan(root, p);
        check(inv.files.size() == 3 && inv.bytes == 8 * MiB, "seleção de dados e exclusão de binários");
        check(inv.top == 1 && inv.files.front().path == mapPath, "ordem de mapas e Unicode");
        auto q = makePlan(inv, 5 * MiB);
        check(q.count == 2 && q.bytes == 5 * MiB && q.spans[0].len == 3 * MiB, "limite e leitura parcial");
        auto m = [&] { return roomy; };
        auto r = warm(root, inv, q, p, m);
        check(!r.errors && r.bytes == 5 * MiB && r.files == 2 && p.done == q.bytes,
              "leitura real de dois arquivos");
        check(warm(root, inv, q, p, [&] { return lowram; }).pressure, "parada por memória");
        p.stop = true;
        auto stop = warm(root, inv, q, p, m);
        check(stop.stopped && !stop.bytes, "cancelamento");
        p.stop = false;
        check(!below(root, root / ".." / "escape.pak") &&
                  !below(root, Path(root.native() + Path("2").native()) / "a.pak"),
              "limite do diretório");
        auto line = [&](string details, string res = "SUCCESS") {
            return "\"ReadFile\",\"" + mapPath.u8string() + "\",\"" + res + "\",\"" + details + "\"\n";
        };
        istringstream csv("Operation,Path,Result,Detail\n" + line("Offset: 8,192, Length: 4,096") +
                          line("Offset: 0, Length: 10,000") + line("Offset: 60,000, Length: 10", "FAIL") +
                          line("Offset: 3,145,720, Length: 200") +
                          line("Offset: 999999999999999999999, Length: 1") +
                          "ReadFile,X:/outside.pak,SUCCESS,\"Offset: 0, Length: 100\"\n");
        auto trace = tracePlan(csv, inv, p);
        auto sub = makePlan(inv, MiB, &trace);
        check(trace.size() == 2 && sub.bytes == 12296 && trace[0].start == 0,
              "CSV, união de intervalos e corte no fim");
        check(warm(root, inv, sub, p, m).bytes == 12296, "releitura seletiva");
        make(mapPath, 1024);
        r = warm(root, inv, q, p, m);
        check(r.errors == 1 && r.bytes == 2 * MiB, "detecção de troca de tamanho");
        string table = "Application,ProcessID,SwapChainAddress,MsBetweenPresents\n";
        for (int i = 0; i < 101; i++)
            table += "PB,11,0x1,10\nOther,12,0x2,20\n";
        istringstream frames(table + "PB,11,0x1,10\nPB,11,0x1,nan\n");
        auto fps = readFPS(frames, p);
        check(fps.n == 102 && fps.fps == 100 && fps.p99 == 10 && fps.name == "PB",
              "FPS e P99 por processo e swap chain");
        string pt = "Application;FrameTime\n";
        for (int i = 0; i < 80; i++)
            pt += "PB;12,5\n";
        istringstream brasil(pt);
        check(readFPS(brasil, p).fps == 80, "CSV com vírgula decimal");
        string starts = "Application,ProcessID,CPUStartTime\n";
        for (int i = 0; i < 80; i++)
            starts += "PB,1," + to_string(i * 10) + "\nOther,2," + to_string(i * 20) + "\n";
        istringstream ts(starts);
        auto fr = readFPS(ts, p, "PB");
        check(fr.n == 79 && fr.fps == 100, "intervalos por processo a partir de CPUStartTime");
        istringstream other(starts);
        check(readFPS(other, p, "other").fps == 50, "seleção do executável correto em caso de empate");
        istringstream bad("X,Y\n100,200");
        check(!readFPS(bad, p).n, "descarte de cabeçalho inválido");
        auto summary = summarize({{false, 2, 0}, {false, 6, 0}, {true, 3, 1}, {true, 1, 4}, {true, 2, 1}});
        check(summary.na == 2 && summary.nb == 3 && summary.a == 4 && summary.b == 2 && summary.totalB == 4,
              "mediana independente do custo total");
        check(makePlan(inv, 0).spans.empty(), "teto zero");
        Inventory wide;
        wide.files = {{"a", 20 * MiB, 0}, {"b", 21 * MiB, 0}};
        auto split = makePlan(wide, 10 * MiB);
        check(split.count == 2 && split.spans[1].len == 5 * MiB, "distribuição entre pacotes");
        check(knownPB("pointblank.exe") && knownPB("PointBlank_x64.EXE") && !knownPB("AIC-Boost.exe"),
              "reconhecimento do processo por nome");
        auto a = measure(vector<int>(12, 35), 2);
        auto b = measure(vector<int>(12, 22), 8);
        check(a.med == 35 && a.ok == NetCount && a.jitter == 0, "mediana e respostas da referência");
        check(compareRoutes(a, b).find("B teve") != string::npos, "mediana menor pela VPN");
        check(compareRoutes(b, a).find("A teve") != string::npos, "rota direta mais rápida");
        check(compareRoutes(a, measure(vector<int>(12, 33), 8)).find("Sem vantagem") != string::npos,
              "diferença pequena");
        auto shared = b;
        shared.nic = a.nic;
        check(compareRoutes(a, shared).find("Mesma interface") != string::npos,
              "sem atribuição de ganho na mesma interface");
        auto partial = measure({10, 12, -1, 50, 52}, 4);
        check(partial.pairs == 2 && partial.jitter == 2 && partial.med == 31 && !partial.complete(),
              "variação não salta respostas ausentes");
        auto gaps = measure({30, 20, 19, 19, 19, 20, -1, 17, 17, 19, 19, 20}, 8);
        check(compareRoutes(a, gaps).find("Faltaram") != string::npos, "amostra com ausência de resposta");
        check(compareRoutes(a, measure(vector<int>(12, -1), 4)).find("Sem resposta") != string::npos,
              "destino sem ICMP");
        auto noisy = measure({3, 17, 3, 17, 3, 17, 3, 17, 3, 17, 3, 17}, 7);
        check(compareRoutes(a, noisy).find("oscilou") != string::npos, "menos latência e maior oscilação");
        b.changed = true;
        check(compareRoutes(a, b).find("interface mudou") != string::npos, "mudança no meio da medição");
        {
            auto fails = [](auto task) {
                try {
                    task();
                    return false;
                } catch (const runtime_error &) {
                    return true;
                }
            };
            string ini =
                "[Graphics]\r\nScreenWidth = 1920\r\nScreenHeight=1080\r\nRefreshRate=60\r\nFPSVal = 120 ; "
                "limite\r\nFPSType=7\r\nVSync=True\r\nDynamicLight=1\r\nAntiAlias=2\r\nOutro=direção\r\n["
                "Audio]\r\nFPSVal=12\r\n";
            VideoState v;
            v.path = "env_settings.ini";
            v.cfg.parse(ini);
            v.reset();
            check(v.loaded() && v.cfg.video() == DisplayMode{1920, 1080, 60} && v.patch().empty(),
                  "leitura do INI e seleção inicialmente vazia");
            v.modes = {{1440, 1080, 144}, {1280, 720, 75}, {1440, 1080, 60},
                       {1440, 1080, 144}, {120, 800, 60},  {1920, 1080, 1}};
            auto sizes = sizesFor(v.modes);
            auto hz = modesFor(v.modes, 1440, 1080);
            check(sizes.size() == 2 && hz.size() == 2 && sizes.back().hz == 144 && hz[0].hz == 60,
                  "maior Hz por resolução e filtro de modos");
            check(aspect(hz[0]) == "4:3" && aspect(sizes[0]) == "16:9", "proporção da tela");
            v.target = sizes.back();
            v.fps = 360;
            v.changeMode = true;
            v.light = true;
            v.vs = 0;
            auto delta = v.patch();
            Settings applied;
            applied.parse(v.cfg.edit(delta));
            check(applied.video() == v.target && applied.number("fpsval") == 360 &&
                      applied.get("fpstype") == "7",
                  "resolução, Hz, meta de FPS e preservação de FPSType");
            check(applied.get("vsync") == "False" && applied.get("antialias") == "0" &&
                      applied.get("dynamiclight") == "0" && !applied.has("ssao"),
                  "perfil leve e VSync apenas em chaves existentes");
            check(applied.raw.find("FPSVal = 360 ; limite\r\n") != string::npos &&
                      applied.raw.find("Outro=direção\r\n[Audio]\r\nFPSVal=12\r\n") != string::npos,
                  "comentários, espaços, acentos e outras seções");
            check(applied.edit(undoPatch(v.cfg, applied, applied)) == ini, "restauração byte a byte");
            Settings later;
            later.parse(applied.raw + "Volume=3\r\n");
            check(later.edit(undoPatch(v.cfg, applied, later)) == ini + "Volume=3\r\n",
                  "restaurar sem perder edição de áudio posterior");
            later.parse(applied.edit({{"fpsval", "250"}}));
            check(fails([&] { undoPatch(v.cfg, applied, later); }),
                  "restauração interrompida após conflito");
            v.target.hz = 166;
            check(fails([&] { v.patch(); }), "rejeição de modo ausente na lista do monitor");
            check(fails([&] { v.cfg.edit({{"fpstype", "4"}}); }) &&
                      fails([&] { v.cfg.edit({{"outro", "0"}}); }),
                  "bloqueio de opções fora da lista");
            check(fails([&] { v.cfg.edit({{"fpsval", "0\nX=4"}}); }) &&
                      fails([&] { v.cfg.edit({{"vsync", "no"}}); }),
                  "formato de valor inválido");
            auto badIni = [&](string src) {
                return fails([&] {
                    Settings x;
                    x.parse(src);
                });
            };
            check(badIni(ini + "[Graphics]\n") &&
                      badIni("[Graphics]\nScreenWidth=2\nScreenHeight=5\nscreenwidth=3"),
                  "seções e chaves repetidas");
            check(badIni("simples") && badIni(ini + char(0)) && badIni(string(MiB + 1, 'a')) &&
                      badIni("\xff\xfeX"),
                  "bloqueio de arquivo binário, truncado ou extenso");
            auto utf = [](const string &s) {
                string z = "\xff\xfe";
                for (char c : s) {
                    z += c;
                    z += char(0);
                }
                return z;
            };
            auto base = string("[Graphics]\nScreenWidth=800\nScreenHeight=600\nFPSVal=");
            later.parse(utf(base + "60"));
            check(later.edit({{"fpsval", "1500"}}) == utf(base + "1500"), "edição UTF-16 LE");
            later.parse("\xef\xbb\xbf" + base + "60");
            check(later.edit({{"fpsval", "200"}}) == "\xef\xbb\xbf" + base + "200",
                  "preservação de BOM UTF-8");
            v.reset();
            v.cfg = later;
            v.changeMode = true;
            v.target = sizes.back();
            check(fails([&] { v.patch(); }), "sem criação de RefreshRate ausente");
            v.changeMode = false;
            v.fps = 1501;
            check(fails([&] { v.patch(); }), "meta fora do intervalo");
            ostringstream rows;
            rows << "Application,MsBetweenPresents\n";
            for (int i = 0; i < 198; i++)
                rows << "Demo,5\n";
            rows << "Demo,12\nDemo,28\n";
            istringstream is(rows.str());
            Progress pg;
            auto results = readFPS(is, pg);
            check(results.n == 200 && results.p99 == 5 && results.low1 == 50,
                  "1% low pela média dos intervalos mais lentos");
        }
        {
            Settings applied, after;
            applied.parse("[Graphics]\nScreenWidth=800\nScreenHeight=600\nFPSVal=240\nFPSType=4\nVSync="
                          "YES\nHDR=yes\nEnableNormalMap=On\nIBL=True\n");
            after.parse(applied.raw + "[Audio]\nVolume=1");
            check(settingsChanged(applied, after).empty(), "conferência ignora mudanças externas ao vídeo");
            after.parse(applied.edit({{"fpsval", "200"}}));
            check(settingsChanged(applied, after) == vector<string>{"fpsval"},
                  "conferência detecta meta de FPS revertida");
            after.parse("[Graphics]\nScreenWidth=800\nScreenHeight=600\n");
            check(settingsChanged(applied, after).size() == 6, "conferência detecta opções removidas");
            VideoState cfg;
            cfg.cfg = applied;
            cfg.vs = 0;
            cfg.light = true;
            auto v = cfg.patch();
            check(v.at("vsync") == "NO" && v.at("hdr") == "no" && v.at("enablenormalmap") == "Off" &&
                      v.at("ibl") == "False",
                  "efeitos, grafia e formato Yes/No");
            check(monitorTip(60).find("Personalizada") != string::npos &&
                      monitorTip(240).find("Padrão") != string::npos,
                  "orientação conforme frequência do monitor");
            check(monitorTip(200).find("não especifica") != string::npos &&
                      monitorTip(0).find("Confirme") != string::npos,
                  "frequência desconhecida ou igual a 200 Hz");
        }
        {
            auto fails = [](auto f) {
                try {
                    f();
                    return false;
                } catch (const exception &) {
                    return true;
                }
            };
            check(cpuBusy({0, 0, 0}, {10, 20, 30}) < 0, "primeira amostra sem valor artificial");
            check(cpuBusy({20, 40, 40}, {30, 70, 60}) == 80, "uso de CPU por diferenças de contadores");
            check(cpuBusy({20, 40, 40}, {10, 90, 60}) < 0, "contadores diminuíram");
            Machine pc;
            for (int i = 0; i < 40; ++i)
                pc.push(i);
            check(pc.history.size() == 34 && pc.history.front() == 6, "janela de histórico da CPU");
            DnsSet dns;
            dns.times[0] = {9, 2, 4};
            dns.times[1] = {1};
            check(dns.summary(0).find("4 ms") == 0 && dns.summary(1).find("1 de 3") == 0,
                  "mediana do DNS e ausência de respostas");
            check(gradeTip(90, lowram, {}, {}).find("RAM") != string::npos, "aviso sob pressão de RAM");
            check(gradeTip(90, roomy, {}, {}).find("CPU") != string::npos, "alerta de uso alto de CPU");
            check(gradeTip(0, roomy, {800, 600, 60}, {{800, 600, 120}}).find("120 Hz") != string::npos,
                  "maior taxa disponível");
            string file = "C:/Teste/EnvSet/env_settings.ini",
                   data =
                       "[Graphics]\nScreenWidth=800\nScreenHeight=600\nRefreshRate=60\nFPSVal=200\nVSync="
                       "Yes\nAntiAlias=0\nGammaVal=2.20\nFovValue=75,0\nFPSType=2\nShadowQualityType="
                       "1\nTextureQualityType=2\nSpecularQualityType=1\nEffectQuality=3\n";
            for (auto &e : visualEffects())
                data += e.first + "=1\n";
            data += "[Audio]\nVolume=8\n";
            Settings ref;
            ref.parse(data);
            auto text = encodeSlot(ref, file);
            auto slot = decodeSlot(text, file);
            check(slot.slots.size() == 22 && slot.get("gammaval") == "2.20" &&
                      slot.get("fovvalue") == "75,0",
                  "22 campos de vídeo em um perfil");
            check(text.find("Volume") == string::npos, "isolamento das preferências de áudio");
            check(fails([&] { decodeSlot(text, file + "x"); }), "perfil de instalação diferente");
            check(fails([&] { decodeSlot(text + "exec=other\n", file); }), "perfil com chave desconhecida");
            check(!slotOK("gammaval", "../../") && !slotOK("fpsval", "2000") && !slotOK("vsync", "-1"),
                  "valores inválidos de perfil");
            Settings now;
            now.parse(ref.edit(
                {{"gammaval", "1.10"}, {"fovvalue", "80,5"}, {"fpsval", "144"}, {"refreshrate", "144"}},
                true));
            check(fails([&] { slotChanges(now, slot, {{800, 600, 144}}); }),
                  "bloqueio de taxa incompatível");
            Settings applied;
            applied.parse(now.edit(slotChanges(now, slot, {{800, 600, 60}}), true));
            check(applied.raw == data, "restauração dos campos gravados no perfil");
            check(applied.edit(undoPatch(now, applied, applied), true) == now.raw,
                  "desfazer perfil estendido");
            VideoState v;
            v.cfg = ref;
            v.light = true;
            v.manual["hdr"] = true;
            auto diff = stagedGraphics(v);
            check(!diff.count("hdr") && diff.at("ssao") == "0", "controle individual sobre perfil leve");
            v.manual["novo"] = true;
            check(fails([&] { stagedGraphics(v); }), "efeito fora da lista permitida");
            const string vpn =
                "client\ndev tun\nremote vpn.example.invalid 1194 udp\nremote-cert-tls "
                "server\n<ca>\nEXAMPLE\n</ca>\n<cert>\nEXAMPLE\n</cert>\n<key>\nEXAMPLE\n</key>\n";
            check(profileCheck(vpn).empty() && profileCheck(vpn + "auth-nocache\n").empty(),
                  "estrutura do perfil TUN autocontido, sem conexão");
            check(!profileCheck(vpn.substr(7)).empty() && !profileCheck("").empty(),
                  "cliente ausente ou arquivo vazio");
            for (auto &line :
                 {"auth-user-pass", "auth-user-pass senha.txt", "dev tap", "config outro", "plugin externo",
                  "remote-cert-tls client", "up programa", "<ca>", "<tls-auth>", "log exemplo",
                  "setenv OUTRO valor", "allow-compression yes", "verb 7"})
                check(!profileCheck(vpn + line + "\n").empty(),
                      "perfil incompatível rejeitado / " + string(line));
            check(!profileCheck(vpn + char(0)).empty() && !profileCheck(string(2 * MiB + 1, 'a')).empty(),
                  "perfil binário ou grande demais");
        }
        log << checks << " verificações concluídas.\n";
        return true;
    } catch (const exception &e) {
        log << "FALHA  " << e.what() << "\n";
        return false;
    }
}
} // namespace aic
