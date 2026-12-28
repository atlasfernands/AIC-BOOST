#pragma once
#include <powrprof.h>
namespace aic {
static string narrow(const wstring &w) {
    if (w.empty())
        return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    string out(n, ' ');
    if (n)
        WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}
static string schemeLabel(const GUID &id) {
    wchar_t name[512]{};
    DWORD size = sizeof(name) - sizeof(wchar_t);
    if (!PowerReadFriendlyName(nullptr, &id, nullptr, nullptr, (UCHAR *)name, &size) && *name)
        return narrow(name);
    return "Plano sem nome";
}
static bool currentScheme(GUID &out) {
    GUID *g = nullptr;
    if (PowerGetActiveScheme(nullptr, &g) || !g)
        return false;
    out = *g;
    LocalFree(g);
    return true;
}
static Path schemeFile() {
    if (stateDir.empty() || !validRoot(stateDir))
        return {};
    return stateDir / L"energia-aic.dat";
}
static void displayPlan() {
    GUID g{};
    auto f = schemeFile();
    m.pc.plan = currentScheme(g) ? schemeLabel(g) : "Indisponível";
    m.pc.backup = !f.empty() && ordinary(f);
}
static void writeLocal(const Path &file, const string &data) {
    if (file.empty() || !validRoot(file.parent_path()))
        throw runtime_error("Pasta de dados indisponível.");
    error_code ec;
    if (fs::exists(file, ec) && !ordinary(file))
        throw runtime_error("Arquivo de dados indisponível.");
    auto tmp = file.wstring() + L"." + to_wstring(GetCurrentProcessId()) + L"." +
               to_wstring(GetTickCount64()) + L".new";
    if (!newFile(tmp, data))
        throw runtime_error("Falha ao criar arquivo local.");
    if (!MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_WRITE_THROUGH | MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        throw runtime_error("Falha ao concluir arquivo local.");
    }
}
static void planAction(bool restore) {
    GUID now{};
    if (!currentScheme(now))
        throw runtime_error("Plano indisponível. Consulte Energia do Windows.");
    Path f = schemeFile();
    if (f.empty())
        throw runtime_error("Sem pasta para o histórico.");
    GUID next{};
    if (restore) {
        auto data = readIniBytes(f);
        GUID expected{};
        if (data.size() != 2 * sizeof(GUID))
            throw runtime_error("Não há uma troca registrada.");
        memcpy(&next, data.data(), sizeof(GUID));
        memcpy(&expected, data.data() + sizeof(GUID), sizeof(GUID));
        if (next == now) {
            DeleteFileW(f.c_str());
            displayPlan();
            status("O plano original já está em uso.");
            return;
        }
        if (now != expected)
            throw runtime_error("O plano mudou fora do AIC. Confira a seleção de energia.");
    } else {
        vector<GUID> ids;
        vector<string> names;
        for (ULONG i = 0; i < 64; i++) {
            GUID g{};
            DWORD cb = sizeof(g);
            auto r = PowerEnumerate(nullptr, nullptr, nullptr, ACCESS_SCHEME, i, (UCHAR *)&g, &cb);
            if (r != ERROR_SUCCESS)
                break;
            if (g != now) {
                ids.push_back(g);
                names.push_back(schemeLabel(g));
            }
        }
        if (ids.empty()) {
            alert(L"Este PC só expõe um plano de energia. Use as opções de Energia do Windows para "
                  L"consultar os modos disponíveis.");
            openSettings(L"ms-settings:powersleep");
            return;
        }
        int k = menuAt(names, 52, 483);
        if (k < 0)
            return;
        next = ids.at(k);
    }
    wstring question =
        L"Trocar o plano de energia do Windows?\n\n" + wide(schemeLabel(now)) + L"  →  " +
        wide(schemeLabel(next)) +
        L"\n\nA troca permanece após fechar o AIC. Um plano de maior desempenho pode aumentar consumo e "
        L"temperatura. O botão Restaurar volta ao plano anterior à última troca.";
    if (alert(question, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;
    GUID cur{};
    if (!currentScheme(cur) || cur != now)
        throw runtime_error("A seleção mudou. Tente novamente.");
    string prior;
    if (!restore) {
        if (ordinary(f))
            prior = readIniBytes(f);
        string data((char *)&now, sizeof(now));
        data.append((char *)&next, sizeof(next));
        writeLocal(f, data);
    }
    if (PowerSetActiveScheme(nullptr, &next)) {
        if (!restore) {
            if (prior.empty())
                DeleteFileW(f.c_str());
            else
                writeLocal(f, prior);
        }
        displayPlan();
        throw runtime_error("O Windows recusou a troca de plano.");
    }
    if (!currentScheme(cur) || cur != next) {
        displayPlan();
        throw runtime_error("Não foi possível confirmar o plano. Confira Energia do Windows.");
    }
    if (restore)
        DeleteFileW(f.c_str());
    displayPlan();
    status(restore ? "Plano de energia anterior restaurado."
                   : "Plano alterado. Use Restaurar quando terminar de jogar.");
}
static void machineTick() {
    static CpuSample prev;
    auto asNum = [](FILETIME v) { return U(v.dwLowDateTime) | (U(v.dwHighDateTime) << 32); };
    FILETIME a{}, b{}, c{};
    if (GetSystemTimes(&a, &b, &c)) {
        CpuSample now = {asNum(a), asNum(b), asNum(c)};
        m.pc.push(cpuBusy(prev, now));
        prev = now;
    }
    SYSTEM_POWER_STATUS pw{};
    m.pc.ac = GetSystemPowerStatus(&pw) && pw.ACLineStatus <= 1 ? int(pw.ACLineStatus) : -1;
}
static void readMachine() {
    SYSTEM_INFO sys{};
    GetNativeSystemInfo(&sys);
    m.pc.cores = sys.dwNumberOfProcessors;
    wchar_t cpu[256]{};
    DWORD size = sizeof(cpu) - sizeof(wchar_t);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                     L"ProcessorNameString", RRF_RT_REG_SZ, nullptr, cpu, &size) == ERROR_SUCCESS)
        m.pc.cpu = narrow(cpu);
    DISPLAY_DEVICEW d{};
    d.cb = sizeof(d);
    for (DWORD i = 0; i < 32 && EnumDisplayDevicesW(nullptr, i, &d, 0); i++) {
        if (d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) {
            m.pc.gpu = narrow(d.DeviceString);
            break;
        }
        d = {};
        d.cb = sizeof(d);
    }
    displayPlan();
    displayList();
}
static Path slotFile(int idx) {
    if (idx < 0 || idx > 2 || stateDir.empty() || !validRoot(stateDir))
        return {};
    return stateDir / (wstring(L"video-") + wchar_t('A' + idx) + L".profile");
}
static Settings readSlot(int i) { return decodeSlot(readIniBytes(slotFile(i)), pathKey(m.video.path)); }
static void reloadSlots() {
    for (int i = 0; i < 3; i++) {
        auto &info = m.slots[i];
        info.clear();
        auto f = slotFile(i);
        if (f.empty() || !ordinary(f))
            continue;
        if (!m.video.loaded()) {
            info = "Abra o INI correspondente";
            continue;
        }
        try {
            auto a = readSlot(i);
            auto d = a.video();
            info = d.size() + "    /    " + (d.hz ? to_string(d.hz) + " Hz" : "— Hz") + "    /    " +
                   (a.has("fpsval") ? a.get("fpsval") + " FPS" : "FPS do jogo");
        } catch (...) {
            info = "Outra instalação ou formato";
        }
    }
}
static void slotAction(int id) {
    auto &v = m.video;
    if (!v.loaded() || !beforeGame())
        return;
    auto idx = id % 10;
    auto f = slotFile(idx);
    if (f.empty())
        throw runtime_error("Armazenamento local indisponível.");
    checkPath(v.path);
    Settings now;
    now.parse(readIniBytes(v.path));
    if (now.raw != v.cfg.raw)
        throw runtime_error("O arquivo mudou. Reabra o INI antes de prosseguir.");
    if (id >= SaveSlot && id < SaveSlot + 3) {
        wstring msg = L"Guardar os valores atuais do arquivo no perfil ";
        msg += wchar_t('A' + idx);
        msg += L"?\n\nA seleção ainda não aplicada no painel fica de fora. Só serão salvos campos de vídeo "
               L"reconhecidos e a localização do arquivo.";
        if (ordinary(f))
            msg += L"\n\nIsso substitui o conteúdo anterior deste perfil.";
        if (alert(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return;
        string content = encodeSlot(now, pathKey(v.path));
        auto verified = decodeSlot(content, pathKey(v.path));
        writeLocal(f, content);
        reloadSlots();
        status("Perfil salvo com " + to_string(verified.slots.size()) + " opções de vídeo.");
    } else {
        auto profile = readSlot(idx);
        if (id >= DiffSlot) {
            wstring report = L"Arquivo atual   →   perfil ";
            report += wchar_t('A' + idx);
            int n = 0;
            for (auto &kv : profile.slots)
                if (now.get(kv.first) != kv.second.old) {
                    if (n++ % 2 == 0)
                        report += L"\n";
                    report += L"\n" + wide(kv.first) + L"    " + wide(now.get(kv.first)) + L"   →   " +
                              wide(kv.second.old);
                }
            if (!n)
                report += L"\n\nTodos os campos salvos coincidem.";
            alert(report);
        } else
            commitVideo(false, &profile);
    }
}
static void component(const wchar_t *name, const wchar_t *params = nullptr, bool elevate = false) {
    auto folder = appFolder();
    auto f = folder / name;
    if (folder.empty() || !validRoot(folder) || !ordinary(f))
        throw runtime_error("Componente ausente. Use Reparar no instalador.");
    auto r = (INT_PTR)ShellExecuteW(win, elevate ? L"runas" : L"open", f.c_str(), params, folder.c_str(),
                                    SW_SHOWNORMAL);
    if (r <= 32)
        throw runtime_error("Abertura cancelada ou componente indisponível.");
}
static void hostAction(int id) {
    try {
        if (id >= SaveSlot && id < DiffSlot + 3) {
            slotAction(id);
            return;
        }
        if (id == Scheme || id == RevertScheme) {
            planAction(id == RevertScheme);
            return;
        }
        if (id == AdminFolder) {
            if (beforeGame() && !m.videoOnly) {
                if (alert(
                        L"Abrir a janela de vídeo como administrador?\n\nConfira o arquivo na nova janela "
                        L"e selecione os ajustes nela. Esta ação não muda as permissões das pastas.",
                        MB_YESNO | MB_ICONQUESTION) == IDYES)
                    component(L"AIC-Boost.exe", L"--video", true);
            }
            return;
        }
        if (id == Stats || id == Voice) {
            component(id == Stats ? L"AIC-Arena.html" : L"AIC-Voz.html");
            return;
        }
        if (id == ReportPC) {
            readMachine();
            auto &v = m.pc;
            auto s = "AIC Boost 0.7.1   /   Relatório local\r\n\r\nProcessador    " + v.cpu +
                     "\r\nProcessadores lógicos    " + to_string(v.cores) + "\r\nUso de CPU    " +
                     (v.busy < 0 ? "Aguardando" : num(v.busy) + "%") + "\r\nVídeo principal    " + v.gpu +
                     "\r\nTela    " + m.video.desk.label() + "\r\nMemória disponível    " +
                     sizeText(m.ram.free) + " de " + sizeText(m.ram.total) + "\r\nPlano    " + v.plan +
                     "\r\n\r\n" + gradeTip(v.busy, m.ram, m.video.desk, m.video.modes) + "\r\n";
            if (m.fps.n)
                s += "\r\nFPS médio    " + num(m.fps.fps) + "\r\n1% low    " + num(m.fps.low1) +
                     " FPS\r\nP99    " + num(m.fps.p99) + " ms\r\n";
            if (m.routeA.ok)
                s += "Mediana A    " + num(m.routeA.med) + " ms\r\n";
            if (m.routeB.ok)
                s += "Mediana B    " + num(m.routeB.med) + " ms\r\n";
            if (stateDir.empty())
                throw runtime_error("Pasta local indisponível.");
            auto file = stateDir / L"Relatorio-PC.txt";
            writeLocal(file, "\xef\xbb\xbf" + s);
            status("Relatório salvo na pasta local do AIC.");
            ShellExecuteW(win, L"open", file.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        if (id == StartBoost) {
            if (!beforeGame())
                return;
            if (!m.video.loaded()) {
                selectIni();
                if (!m.video.loaded())
                    return;
            }
            auto &v = m.video;
            displayList();
            v.reset();
            v.light = true;
            if (!booleanValue(v.cfg.get("vsync"), false).empty())
                v.vs = 0;
            if (v.desk.valid() && v.desk.hz < 200 && decimal(v.cfg.get("fpsval")))
                v.fps = 200;
            auto modes = modesFor(v.modes, v.target.width, v.target.height);
            if (decimal(v.cfg.get("refreshrate")) && !modes.empty() && v.target.hz < v.desk.hz) {
                for (auto d : modes)
                    if (d.hz == v.desk.hz) {
                        v.target = d;
                        v.changeMode = true;
                    }
            }
            m.tab = Video;
            m.focus = m.hover = 0;
            status("Perfil preparado. Confira os ajustes e clique em Revisar e aplicar.");
            return;
        }
        if (id == Tools) {
            vector<string> titles = {"Acesso a pasta protegida (administrador)",
                                     "Abrir a calculadora de cadência",
                                     "Tela e frequência",
                                     "Gráficos por aplicativo",
                                     "Modo de Jogo",
                                     "Mixer de volume",
                                     "Microfone",
                                     "Mouse",
                                     "Apps de inicialização",
                                     "Capturas de jogos",
                                     "Notificações",
                                     "Energia",
                                     "Armazenamento",
                                     "Configuração de rede",
                                     "Pasta de dados do AIC",
                                     "Guia de uso",
                                     "Privacidade e publicidade do Windows",
                                     "Sugestões e aplicativos do Iniciar",
                                     "Laboratório de entrada no mapa"};
            const wchar_t *pages[] = {L"ms-settings:display-advanced",
                                      L"ms-settings:display-advancedgraphics",
                                      L"ms-settings:gaming-gamemode",
                                      L"ms-settings:apps-volume",
                                      L"ms-settings:sound-defaultinputproperties",
                                      L"ms-settings:mousetouchpad",
                                      L"ms-settings:startupapps",
                                      L"ms-settings:gaming-gamedvr",
                                      L"ms-settings:notifications",
                                      L"ms-settings:powersleep",
                                      L"ms-settings:storagesense",
                                      L"ms-settings:network-status"};
            auto k = menuAt(titles, 575, 140);
            if (k < 0)
                return;
            if (k == 0) {
                if (beforeGame())
                    component(L"AIC-Boost.exe", L"--video", true);
            } else if (k == 1)
                component(L"Cadencia.html");
            else if (k == 14) {
                if (!stateDir.empty())
                    ShellExecuteW(win, L"open", stateDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            } else if (k == 15)
                component(L"LEIA-ME.txt");
            else if (k == 16)
                openSettings(L"ms-settings:privacy-general");
            else if (k == 17)
                openSettings(L"ms-settings:personalization-start");
            else if (k == 18)
                component(L"LOADINGMAP-Laboratorio.html");
            else
                openSettings(pages[k - 2]);
        }
    } catch (const exception &e) {
        status(e.what(), true);
    }
}
} // namespace aic
