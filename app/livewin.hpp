#pragma once
#include "frameswin.hpp"
#include "directtest.hpp"
#include <wlanapi.h>
#include <netioapi.h>
namespace aic {
static HWND hud = nullptr;
static bool menuOpen = false, hudLarge = true;
static int hudPress = 0;
static float hudScale = 1;
static HudLayout activeHud{};
static bool haveHudLayout = false;
static ULONGLONG introUntil = 0, demoUntil = 0, lastFrame = 0, lastPaint = 0;
static AppProc pinned;
static HANDLE readerProc = nullptr;
static vector<AppProc> apps;
static unsigned scanFailures = 0;
static void liveAction(int);
static void showOverlay();
static void noteLive(string s, bool warn = false) {
    m.live.notice = s;
    status(move(s), warn);
    if (hud)
        InvalidateRect(hud, nullptr, FALSE);
}
static void beginProbe();
static void finishProbe(bool);
struct SessionLog {
    ULONGLONG began = 0, ended = 0;
    AppProc app;
    bool energy = false, wireless = false;
    unsigned rounds = 0, responses = 0, missed = 0, inc = 0;
    double rateSum = 0, minRate = 0, maxRate = 0, msSum = 0;
    string lastRoute = "Sem teste";
    vector<double> medians;
    void record(Rate v) {
        if (v.fps <= 0)
            return;
        if (!inc || minRate > v.fps)
            minRate = v.fps;
        maxRate = max(maxRate, v.fps);
        rateSum += v.fps;
        msSum += 1000 / v.fps;
        inc++;
    }
    string render() const {
        auto span = ((ended ? ended : GetTickCount64()) - began) / 1000;
        string s = "AIC Boost 0.7.3   /   Relatório da sessão\r\n\r\nAplicativo    " + app.name +
                   "\r\nPID    " + to_string(app.pid) + "\r\nDuração    " + to_string(span) +
                   " s\r\nAmostras válidas    " + to_string(inc) + "\r\n";
        if (inc)
            s += "Média das leituras    " + num(rateSum / inc) + " FPS\r\nMenor e maior leitura    " +
                 num(minRate) + " a " + num(maxRate) + " FPS\r\nIntervalo médio das leituras    " +
                 num(msSum / inc, 2) + " ms\r\n";
        else
            s += "Sem amostras de apresentação válidas.\r\n";
        s += "Plano temporário usado    " + string(energy ? "sim" : "não") +
             "\r\nModo de mídia Wi-Fi solicitado    " + string(wireless ? "sim" : "não") +
             "\r\nRodadas de diagnóstico    " + to_string(rounds) + "\r\nRespostas ICMP    " +
             to_string(responses) + "\r\nSem resposta    " + to_string(missed) + "\r\nÚltima rota    " +
             lastRoute + "\r\n";
        if (!medians.empty())
            s += "Mediana das rodadas    " + num(median(medians)) + " ms\r\n";
        return s + "\r\nFPS por eventos Present válidos. As amostras usam janelas móveis sobrepostas. O "
                   "resultado não mede quadros exibidos pelo monitor. A rota ICMP de diagnóstico não "
                   "identifica o servidor da partida.\r\n";
    }
};
static SessionLog sessionData;
static void saveSession() {
    if (!sessionData.began || stateDir.empty())
        return;
    writeLocal(stateDir / (sessionData.app.name == "Teste Direct3D 9" ? L"teste-direct3d.txt"
                                                                      : L"ultima-sessao.txt"),
               string("\xEF\xBB\xBF") + sessionData.render());
}
static void sessionReport() {
    if (stateDir.empty()) {
        noteLive("Pasta local indisponível.", true);
        return;
    }
    saveSession();
    auto p = stateDir /
             (sessionData.app.name == "Teste Direct3D 9" ? L"teste-direct3d.txt" : L"ultima-sessao.txt");
    if (!ordinary(p)) {
        noteLive("Ainda não há uma sessão registrada.", true);
        return;
    }
    if ((INT_PTR)ShellExecuteW(win, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32)
        noteLive("Abra ultima-sessao.txt na pasta do AIC.", true);
}
static ULONGLONG nextPing = 0;
static void toggleRouteWatch() {
    auto &l = m.live;
    if (l.watching) {
        l.watching = false;
        finishProbe(true);
        noteLive("Monitor de rede desligado.");
        return;
    }
    beginProbe();
    l.watching = true;
    nextPing = GetTickCount64() + 30000;
}
static void stepRoute() {
    if (m.live.watching && !m.live.probe && m.live.game.pid && GetTickCount64() >= nextPing) {
        nextPing = GetTickCount64() + 30000;
        try {
            beginProbe();
        } catch (...) {
            m.live.watching = false;
            noteLive("Rota de teste indisponível.", true);
        }
    }
}
static void persistHud() {
    try {
        if (stateDir.empty())
            return;
        auto &l = m.live;
        writeLocal(stateDir / L"painel-v62.txt",
                   to_string(l.enabled) + " " + to_string(l.overlay) + " " + to_string(l.corner) + " " + to_string(m.centerDot));
    } catch (...) {
        status("Preferência do painel válida só nesta sessão.", true);
    }
}
static void initHudSettings() {
    if (stateDir.empty())
        return;
    int a, b, c;
    auto file = stateDir / L"painel-v62.txt";
    if (!ordinary(file))
        return;
    ifstream f(file);
    if (f >> a >> b >> c && (a == 0 || a == 1) && (b == 0 || b == 1) && c >= 0 && c < 4) {
        m.live.enabled = a;
        m.live.overlay = b;
        m.live.corner = c;
        int dot = 0;
        if (f >> dot && (dot == 0 || dot == 1))
            m.centerDot = dot != 0;
    }
}
static bool elevatedReader = false;
static void stopReader() {
    if (win)
        RemovePropW(win, observerProperty);
    if (readerProc) {
        WaitForSingleObject(readerProc, 1500);
        MSG old{};
        while (PeekMessageW(&old, win, frameMessage, frameMessage, PM_REMOVE)) {
        }
        CloseHandle(readerProc);
        readerProc = nullptr;
    }
    m.live.rate = {};
    m.live.curve.clear();
    m.live.phase = TraceStep::Off;
    m.live.err = 0;
}
static void startReader(bool elevate) {
    auto &l = m.live;
    if (!l.game.pid || !l.enabled || exiting)
        return;
    stopReader();
    wchar_t full[32768]{};
    if (!GetModuleFileNameW(nullptr, full, 32768) ||
        !SetPropW(win, observerProperty, reinterpret_cast<HANDLE>(ULONG_PTR(l.game.pid)))) {
        l.phase = TraceStep::Error;
        l.err = GetLastError();
        return;
    }
    auto arg = L"--fps " + to_wstring(GetCurrentProcessId()) + L" " + to_wstring(l.game.pid);
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.lpFile = full;
    info.lpParameters = arg.c_str();
    info.lpVerb = elevate ? L"runas" : L"open";
    info.nShow = SW_HIDE;
    info.hwnd = win;
    l.phase = TraceStep::Starting;
    lastFrame = GetTickCount64();
    ModalGuard guard;
    if (!ShellExecuteExW(&info) || !info.hProcess) {
        l.err = GetLastError();
        RemovePropW(win, observerProperty);
        l.phase = elevate ? TraceStep::Permission : TraceStep::Error;
        noteLive(elevate ? "Leitura de FPS não autorizada." : "Falha ao abrir o leitor de FPS.", true);
        return;
    }
    readerProc = info.hProcess;
    elevatedReader = elevate;
}
static void onFrame(WPARAM pid, LPARAM raw) {
    auto &l = m.live;
    U bits = U(raw);
    if (!readerProc || !l.enabled || !pid || pid != l.game.pid || !GetPropW(win, observerProperty) ||
        (bits & 255) > unsigned(TraceStep::Loss))
        return;
    l.phase = TraceStep(bits & 255);
    l.err = 0;
    if (l.phase == TraceStep::Live) {
        double fps = ((bits >> 12) & 0xffffff) * 0.01, low = ((bits >> 36) & 0xffffff) * 0.01;
        unsigned kind = (bits >> 8) & 15;
        if (fps < 1 || fps > 5000 || low > 5000 || kind < 1 || kind > 2)
            return;
        l.rate = {fps, low, kind};
        sessionData.record(l.rate);
        l.curve.push_back(fps);
        if (l.curve.size() > 32)
            l.curve.erase(l.curve.begin());
    } else {
        l.err = unsigned(bits >> 12);
        l.rate = {};
        l.curve.clear();
    }
    lastFrame = GetTickCount64();
    if (!IsIconic(win) && (m.tab == Live || m.tab == Home))
        redraw();
}
static void checkReader() {
    auto &l = m.live;
    if (!readerProc)
        return;
    if (WaitForSingleObject(readerProc, 0) == WAIT_OBJECT_0) {
        DWORD error = 0;
        GetExitCodeProcess(readerProc, &error);
        CloseHandle(readerProc);
        readerProc = nullptr;
        if (l.phase != TraceStep::Permission && l.phase != TraceStep::Error) {
            l.phase = error == ERROR_ACCESS_DENIED ? TraceStep::Permission : TraceStep::Error;
            l.err = error;
        }
        l.rate = {};
        l.curve.clear();
    } else if (GetTickCount64() - lastFrame > 7500) {
        l.rate = {};
        l.curve.clear();
        l.phase = TraceStep::NoData;
    }
}
// Temporary power plan: only select an existing stock scheme. Do not overwrite
// either the user's manual backup or an externally changed active plan.
static constexpr GUID highPlan = {
    0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}};
static GUID initialPlan{};
static Path tempPlanFile() { return stateDir.empty() ? Path{} : stateDir / L"energia-sessao-v5.dat"; }
static void restoreTemporary() {
    if (!m.live.boost)
        return;
    GUID now{};
    auto file = tempPlanFile();
    if (!currentScheme(now)) {
        noteLive("Verifique o plano no Windows.", true);
        return;
    }
    if (now == highPlan &&
        (PowerSetActiveScheme(nullptr, &initialPlan) || !currentScheme(now) || now != initialPlan)) {
        noteLive("Falha na restauração. Confira Energia.", true);
        return;
    }
    m.live.boost = false;
    if (!file.empty())
        DeleteFileW(file.c_str());
    displayPlan();
    noteLive(now == initialPlan ? "Plano de energia restaurado." : "Plano externo preservado.");
}
static void recoverTemporary() {
    auto f = tempPlanFile();
    if (f.empty() || !ordinary(f))
        return;
    try {
        auto b = readIniBytes(f);
        if (b.size() != sizeof(GUID))
            return;
        memcpy(&initialPlan, b.data(), sizeof(GUID));
        GUID now{};
        if (!currentScheme(now))
            return;
        if (now != highPlan) {
            DeleteFileW(f.c_str());
            return;
        }
        m.live.boost = true;
        if (alert(L"O AIC não terminou a última sessão. Voltar ao plano de energia anterior?",
                  MB_YESNO | MB_ICONQUESTION) == IDYES)
            restoreTemporary();
        else {
            m.live.boost = false;
            DeleteFileW(f.c_str());
        }
    } catch (...) {
        noteLive("Confira o plano anterior em Energia.", true);
    }
}
static void tempPower() {
    if (m.live.boost) {
        restoreTemporary();
        return;
    }
    GUID now{};
    auto f = tempPlanFile();
    if (f.empty() || !currentScheme(now)) {
        noteLive("Plano de energia indisponível.", true);
        return;
    }
    if (now == highPlan) {
        noteLive("Alto desempenho já está ativo.");
        return;
    }
    bool exists = false;
    for (ULONG i = 0; i < 96; i++) {
        GUID id{};
        DWORD bytes = sizeof(id);
        if (PowerEnumerate(nullptr, nullptr, nullptr, ACCESS_SCHEME, i, reinterpret_cast<BYTE *>(&id),
                           &bytes))
            break;
        if (id == highPlan) {
            exists = true;
            break;
        }
    }
    if (!exists) {
        noteLive("PC sem plano Alto desempenho.", true);
        return;
    }
    if (alert(
            L"Usar Alto desempenho durante esta sessão?\n\nO ajuste vale para o PC inteiro e pode elevar o "
            L"consumo e a temperatura. O AIC tentará restaurar o plano ao sair do jogo ou do aplicativo.",
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;
    GUID check{};
    if (!m.live.game.pid || !currentScheme(check) || check != now) {
        noteLive("O plano mudou. Tente novamente.", true);
        return;
    }
    initialPlan = now;
    writeLocal(f, string(reinterpret_cast<const char *>(&now), sizeof(GUID)));
    if (PowerSetActiveScheme(nullptr, &highPlan)) {
        DeleteFileW(f.c_str());
        noteLive("O Windows recusou a troca.", true);
        return;
    }
    m.live.boost = true;
    sessionData.energy = true;
    if (!currentScheme(check) || check != highPlan) {
        restoreTemporary();
        return;
    }
    displayPlan();
    noteLive("Alto desempenho nesta sessão.");
}
static HANDLE wlan = nullptr;
static GUID wifiId{};
static bool routedWifi(GUID &id) {
    DWORD ip = 0, nic = 0;
    memcpy(&ip, supportAddress, sizeof(ip));
    NET_LUID luid{};
    return !GetBestInterface(ip, &nic) && !ConvertInterfaceIndexToLuid(nic, &luid) &&
           luid.Info.IfType == IF_TYPE_IEEE80211 && !ConvertInterfaceLuidToGuid(&luid, &id);
}
static bool wifiRequested() {
    if (!wlan)
        return false;
    PVOID data = nullptr;
    DWORD size = 0;
    DWORD rc = WlanQueryInterface(wlan, &wifiId, wlan_intf_opcode_media_streaming_mode, nullptr, &size,
                                  &data, nullptr);
    bool active = !rc && size >= sizeof(BOOL) && data && *static_cast<BOOL *>(data);
    if (data)
        WlanFreeMemory(data);
    return active;
}
static void closeWifi() {
    if (!wlan)
        return;
    BOOL off = FALSE;
    auto rc =
        WlanSetInterface(wlan, &wifiId, wlan_intf_opcode_media_streaming_mode, sizeof(off), &off, nullptr);
    WlanCloseHandle(wlan, nullptr);
    wlan = nullptr;
    m.live.wifi = false;
    noteLive(rc ? "Sessão Wi-Fi encerrada. Confira a rede." : "Pedido de mídia Wi-Fi encerrado.", rc != 0);
}
static void wifiToggle() {
    if (wlan) {
        closeWifi();
        return;
    }
    if (!routedWifi(wifiId)) {
        noteLive("Rota sem Wi-Fi direto. Sem alteração.", true);
        return;
    }
    DWORD ver = 0;
    if (WlanOpenHandle(2, nullptr, &ver, &wlan)) {
        wlan = nullptr;
        noteLive("Wi-Fi indisponível no Windows.", true);
        return;
    }
    BOOL yes = TRUE;
    DWORD rc =
        WlanSetInterface(wlan, &wifiId, wlan_intf_opcode_media_streaming_mode, sizeof(yes), &yes, nullptr);
    if (rc || !wifiRequested()) {
        if (!rc)
            closeWifi();
        else {
            WlanCloseHandle(wlan, nullptr);
            wlan = nullptr;
        }
        noteLive("Modo de mídia Wi-Fi indisponível.", true);
        return;
    }
    m.live.wifi = true;
    sessionData.wireless = true;
    noteLive("Modo de mídia Wi-Fi ativo.");
}
static thread pingThread;
static shared_ptr<Progress> pingProgress;
static atomic<bool> pingDone{false};
static Measure tested;
static string pingError;
static void finishProbe(bool cancel) {
    if (!pingThread.joinable() || (!cancel && !pingDone))
        return;
    if (cancel)
        pingProgress->stop = true;
    pingThread.join();
    m.live.probe = false;
    if (cancel)
        return;
    auto &r = tested;
    m.live.latency = !pingError.empty() || !r.complete() || !r.ok ? "Rota sem resposta ICMP"
                     : r.changed ? "Rota mudou. Repita o teste."
                                 : "Teste " + num(r.med, 0) + " ms  /  " +
                                       (r.pairs ? "var. " + num(r.jitter, 1) + " ms" : "var. —") + "  /  " +
                                       to_string(NetCount - r.ok) + " sem resposta";
    sessionData.lastRoute = m.live.latency;
    if (r.complete()) {
        sessionData.rounds++;
        sessionData.responses += r.ok;
        sessionData.missed += NetCount - r.ok;
        if (r.ok && !r.changed && sessionData.medians.size() < 10000)
            sessionData.medians.push_back(r.med);
    }
    noteLive(m.live.latency);
}
static void beginProbe() {
    if (pingThread.joinable())
        return;
    pingProgress = make_shared<Progress>();
    pingDone = false;
    tested = {};
    pingError.clear();
    pingThread = thread([]() {
        try {
            tested = testRoute(*pingProgress, pingError, true);
        } catch (...) {
            pingError = "erro";
        }
        pingDone = true;
    });
    m.live.probe = true;
    noteLive("Teste ICMP. Não é o ping da partida.");
}
static void bindPanelKeys(bool on) {
    for (int i : {81, 82, 83, 84, 85, 86})
        UnregisterHotKey(win, i);
    if (!on)
        return;
    UINT mod = MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT;
    m.live.menuKey = RegisterHotKey(win, 81, mod, VK_F8);
    m.live.hideKey = RegisterHotKey(win, 82, mod, VK_F9);
}
static void menuKeys(bool on) {
    for (int i : {83, 84, 85, 86})
        UnregisterHotKey(win, i);
    if (on) {
        UINT mod = MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT;
        RegisterHotKey(win, 83, mod, VK_F6);
        RegisterHotKey(win, 84, mod, VK_F7);
        RegisterHotKey(win, 85, mod, VK_F10);
        RegisterHotKey(win, 86, mod, VK_F5);
    }
}
static void setMenu(bool on) {
    menuOpen = on;
    menuKeys(on);
    m.live.hot = 0;
    hudPress = 0;
}
static void endGame() {
    if (hud)
        ShowWindow(hud, SW_HIDE);
    setMenu(false);
    bindPanelKeys(false);
    stopReader();
    m.live.watching = false;
    finishProbe(true);
    if (m.live.game.pid && sessionData.began) {
        sessionData.ended = GetTickCount64();
        try {
            saveSession();
        } catch (...) {
            status("Falha ao salvar o relatório local.", true);
        }
    }
    closeWifi();
    restoreTemporary();
    m.live.game = {};
    m.live.latency = "Sem teste de rota";
    m.live.preview = false;
}
static DWORD foregroundPid() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid;
}
static BOOL CALLBACK findWindows(HWND w, LPARAM data) {
    if (!IsWindowVisible(w) || (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
        return TRUE;
    RECT rc{};
    DWORD pid = 0;
    if (GetClientRect(w, &rc) && rc.right >= 120 && rc.bottom >= 80 && GetWindowThreadProcessId(w, &pid)) {
        auto &x = *reinterpret_cast<set<unsigned> *>(data);
        try {
            x.insert(pid);
        } catch (...) {
            return FALSE;
        }
    }
    return TRUE;
}
static bool refreshApps() {
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session))
        return false;
    set<unsigned> windows;
    if (!EnumWindows(findWindows, reinterpret_cast<LPARAM>(&windows)))
        return false;
    auto snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return false;
    struct Snap {
        HANDLE h;
        ~Snap() { CloseHandle(h); }
    } release{snap};
    PROCESSENTRY32W p{};
    p.dwSize = sizeof(p);
    vector<AppProc> current;
    if (!Process32FirstW(snap, &p))
        return false;
    do {
        auto pid = p.th32ProcessID;
        if (pid <= 4 || pid == GetCurrentProcessId())
            continue;
        DWORD sid = 0;
        if (!ProcessIdToSessionId(pid, &sid) || sid != session)
            continue;
        string name = narrow(p.szExeFile);
        if (name.empty() || low(name) == "aic-boost.exe" || low(name) == "aic-vpn.exe")
            continue;
        current.push_back({pid, name, windows.count(pid) != 0});
    } while (Process32NextW(snap, &p));
    if (GetLastError() != ERROR_NO_MORE_FILES)
        return false;
    apps.swap(current);
    return true;
}
static void scanGames() {
    auto &l = m.live;
    if (!l.enabled || exiting || m.videoOnly || modal)
        return;
    l.pass++;
    if (!refreshApps()) {
        l.scanError = true;
        l.count = 0;
        apps.clear();
        if (++scanFailures >= 3 && l.game.pid)
            endGame();
        return;
    }
    l.scanError = false;
    scanFailures = 0;
    l.count = unsigned(apps.size());
    auto pick = chooseGame(apps, foregroundPid(), pinned, l.game.pid);
    auto demo = demoPID();
    if (!pick.target.pid && demo) {
        auto sample = FindWindowW(L"AIC_Test_Present_05", nullptr);
        DWORD testOwner = 0;
        if (sample)
            GetWindowThreadProcessId(sample, &testOwner);
        pick.target = {demo, "Teste Direct3D 9", testOwner == demo};
    }
    if (pinned.pid && (pinned.pid != pick.target.pid || low(pinned.name) != low(pick.target.name)))
        pinned = {};
    l.manual = pinned.pid != 0;
    l.launcher = pick.launcher;
    l.stages = pick.stages();
    bool difference = pick.target.pid != l.game.pid || low(pick.target.name) != low(l.game.name);
    if (difference) {
        bool was = l.game.pid > 0;
        endGame();
        l.game = pick.target;
        if (l.game.pid) {
            l.notice.clear();
            introUntil = 0;
            sessionData = {};
            sessionData.began = GetTickCount64();
            sessionData.app = l.game;
            bindPanelKeys(true);
            startReader(false);
            status("Detectado   /   " + l.findStatus() + ". Ctrl + Shift + F8 abre o painel.");
        } else if (was)
            status("Jogo encerrado. Detecção automática ativa.");
    } else {
        l.game.window = pick.target.window;
        if (l.wifi) {
            GUID active{};
            if (!routedWifi(active) || active != wifiId || !wifiRequested())
                closeWifi();
        }
    }
    if (m.waiting && l.game.pid && gameName(l.game.name) &&
        low(m.exe.filename().u8string()) != low(l.game.name)) {
        m.waiting = false;
        status("O jogo abriu com outro nome. Monitor ativo, prioridade inalterada.");
    }
    checkReader();
    if (!IsIconic(win) && (m.tab == Live || m.tab == Home))
        redraw();
}
static void selectProcess() {
    if (!refreshApps()) {
        noteLive("Falha ao ler a lista do Windows.", true);
        return;
    }
    auto choices = apps;
    auto rank = [](const AppProc &p) {
        return gameName(p.name) ? 0 : isLauncher(p.name) || low(p.name) == "cb.exe" ? 1 : p.window ? 2 : 3;
    };
    sort(choices.begin(), choices.end(), [&](const auto &a, const auto &b) {
        return rank(a) != rank(b)           ? rank(a) < rank(b)
               : low(a.name) != low(b.name) ? low(a.name) < low(b.name)
                                            : a.pid < b.pid;
    });
    constexpr int page = 15;
    int pos = 0;
    while (!choices.empty()) {
        vector<string> labels;
        int n = min(page, int(choices.size()) - pos);
        for (int i = 0; i < n; i++) {
            auto &p = choices[pos + i];
            string s = p.name;
            replace(s.begin(), s.end(), '&', '_');
            labels.push_back(s + "    /    " + to_string(p.pid) +
                             (isLauncher(s)        ? "    launcher"
                              : low(s) == "cb.exe" ? "    auxiliar"
                              : p.window           ? "    janela"
                                                   : ""));
        }
        if (pos + n < int(choices.size()))
            labels.push_back("Próximos  ›");
        if (pos)
            labels.push_back("‹  Anteriores");
        int k = menuAt(labels, 48, 325);
        if (k < 0)
            return;
        if (k >= n) {
            pos += (k == n && pos + n < int(choices.size())) ? page : -page;
            continue;
        }
        auto selected = choices[pos + k];
        if (isLauncher(selected.name) || low(selected.name) == "cb.exe") {
            noteLive("Escolha a janela do jogo na lista.", true);
            return;
        }
        pinned = selected;
        scanGames();
        if (!pinned.pid)
            noteLive("Processo encerrado. Lista atualizada.", true);
        else
            noteLive("Monitorando o processo " + to_string(selected.pid) + ".");
        return;
    }
    noteLive("Não há processos nesta sessão.", true);
}
static void paintHud(HWND hwnd) {
    PAINTSTRUCT ps{};
    auto dc = BeginPaint(hwnd, &ps);
    if (haveHudLayout && activeHud.panelW > 0 && activeHud.panelH > 0) {
        const auto &a = activeHud;
        gp::Bitmap buf(a.panelW, a.panelH, PixelFormat32bppPARGB);
        {
            gp::Graphics g(&buf);
            g.Clear(color(bg));
            g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
            g.ScaleTransform(hudScale, hudScale);
            Canvas c{g};
            if (m.live.preview) {
                LiveData d;
                d.preview = true;
                d.game = {1234, "Exemplo.exe", true};
                d.rate = {141, 103, 1};
                d.phase = TraceStep::Live;
                d.latency = "Dados de demonstração";
                drawHud(c, d, true, true, m.centerDot);
            } else
                drawHud(c, m.live, hudLarge, !menuOpen, m.centerDot);
        }
        {
            gp::Graphics g(dc);
            g.DrawImage(&buf, a.panelX, a.panelY, a.panelW, a.panelH);
        }
        if (a.dotW && a.dotH) {
            RECT dot{a.dotX, a.dotY, a.dotX + a.dotW, a.dotY + a.dotH};
            SetDCBrushColor(dc, RGB(0, 255, 0));
            FillRect(dc, &dot, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
    }
    EndPaint(hwnd, &ps);
}
static LRESULT CALLBACK hudWindow(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto hitTest = [&]() {
        const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        return menuOpen && !m.live.preview && activeHud.inPanel(x, y)
                   ? hudHit(int((x - activeHud.panelX) / hudScale), int((y - activeHud.panelY) / hudScale))
                   : 0;
    };
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paintHud(h);
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_NCHITTEST: {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        return menuOpen && ScreenToClient(h, &pt) && activeHud.inPanel(pt.x, pt.y) ? HTCLIENT : HTTRANSPARENT;
    }
    case WM_MOUSEMOVE: {
        auto id = hitTest();
        if (m.live.hot != id) {
            m.live.hot = id;
            InvalidateRect(h, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_LBUTTONDOWN:
        hudPress = hitTest();
        return 0;
    case WM_LBUTTONUP: {
        int id = hitTest(), previous = hudPress;
        hudPress = 0;
        if (id && id == previous && m.live.game.pid && foregroundPid() == m.live.game.pid && !modal)
            liveAction(id);
        return 0;
    }
    case WM_CLOSE:
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void installHud(HINSTANCE instance) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = hudWindow;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"AIC_Boost_05_Hud";
    if (RegisterClassW(&wc)) {
        hud = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                                  WS_EX_TOPMOST,
                              wc.lpszClassName, L"AIC Boost • Painel", WS_POPUP, 0, 0, hudW, hudH, nullptr,
                              nullptr, instance, nullptr);
        if (hud && !SetLayeredWindowAttributes(hud, 0, 239, LWA_ALPHA)) {
            DestroyWindow(hud);
            hud = nullptr;
        }
    }
    if (!hud)
        noteLive("Painel indisponível. Use a janela principal.", true);
}
static void showOverlay() {
    if (!hud)
        return;
    auto &l = m.live;
    auto now = GetTickCount64();
    HWND front = GetForegroundWindow();
    DWORD fp = foregroundPid();
    l.preview = now < demoUntil && front == win;
    bool game = l.enabled && l.overlay && l.game.pid && l.game.pid == fp && front && !IsIconic(front) &&
                IsWindowVisible(front);
    RECT r{};
    POINT pt{};
    if (exiting || modal || !(game || l.preview) || !GetClientRect(front, &r) ||
        !ClientToScreen(front, &pt) || r.right < 230 || r.bottom < 160) {
        if (IsWindowVisible(hud))
            ShowWindow(hud, SW_HIDE);
        if (menuOpen && !modal)
            setMenu(false);
        return;
    }
    if (game && !introUntil)
        introUntil = now + 8000;
    bool interactive = menuOpen && game && !l.preview;
    hudLarge = interactive || l.preview || now < introUntil;
    float width = hudLarge ? hudW : miniW, height = hudLarge ? hudH : miniH;
    hudScale =
        min({max(1.f, GetDpiForWindow(front) / 96.f), (r.right - 24) / width, (r.bottom - 24) / height});
    int w = int(width * hudScale), h = int(height * hudScale);
    int x = pt.x + ((l.corner == 0 || l.corner == 3) ? 12 : r.right - w - 12);
    int y = pt.y + (l.corner < 2 ? 12 : r.bottom - h - 12);
    auto style = GetWindowLongPtrW(hud, GWL_EXSTYLE);
    auto wanted = interactive ? style & ~LONG_PTR(WS_EX_TRANSPARENT) : style | WS_EX_TRANSPARENT;
    bool change = style != wanted;
    if (change)
        SetWindowLongPtrW(hud, GWL_EXSTYLE, wanted);
    const auto layout = hudLayout(x, y, w, h, pt.x, pt.y, r.right, r.bottom, m.centerDot);
    if (!haveHudLayout || !(layout == activeHud)) {
        HRGN region = CreateRoundRectRgn(layout.panelX, layout.panelY, layout.panelX + w + 1,
                                         layout.panelY + h + 1, 20, 20);
        HRGN dot = layout.dotW ? CreateRectRgn(layout.dotX, layout.dotY, layout.dotX + layout.dotW,
                                               layout.dotY + layout.dotH) : nullptr;
        const bool ok = region && (!layout.dotW || (dot && CombineRgn(region, region, dot, RGN_OR) != ERROR)) &&
                        SetWindowRgn(hud, region, FALSE);
        if (dot)
            DeleteObject(dot);
        if (!ok) {
            if (region)
                DeleteObject(region);
            ShowWindow(hud, SW_HIDE);
            haveHudLayout = false;
            return;
        }
        activeHud = layout;
        haveHudLayout = true;
        lastPaint = 0;
    }
    RECT pos{};
    GetWindowRect(hud, &pos);
    if (change || !IsWindowVisible(hud) || pos.left != layout.x || pos.top != layout.y ||
        pos.right - pos.left != layout.w || pos.bottom - pos.top != layout.h) {
        SetWindowPos(hud, HWND_TOPMOST, layout.x, layout.y, layout.w, layout.h,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        lastPaint = 0;
    }
    if (now - lastPaint >= 380) {
        InvalidateRect(hud, nullptr, FALSE);
        lastPaint = now;
    }
}
static void liveAction(int id) {
    auto &l = m.live;
    if (exiting || m.videoOnly || modal)
        return;
    try {
        switch (id) {
        case Meter:
            l.enabled = !l.enabled;
            if (!l.enabled) {
                endGame();
                pinned = {};
                l.count = 0;
                l.scanError = false;
                l.launcher = false;
                l.manual = false;
                l.stages.clear();
                apps.clear();
            } else
                scanGames();
            persistHud();
            noteLive(l.enabled ? "Detecção automática ligada." : "Monitor desligado.");
            break;
        case Processes:
            selectProcess();
            break;
        case Rescan:
            scanGames();
            break;
        case AutoGame:
            pinned = {};
            scanGames();
            noteLive("Seleção automática do cliente.");
            break;
        case Reader:
            if (!l.game.pid) {
                startDirectTest();
                break;
            }
            if (l.game.pid) {
                l.notice.clear();
                startReader(l.phase == TraceStep::Permission || (readerProc && elevatedReader));
            }
            break;
        case Overlay:
            l.overlay = !l.overlay;
            demoUntil = 0;
            setMenu(false);
            introUntil = 0;
            persistHud();
            break;
        case TrainingDot:
            m.centerDot = !m.centerDot;
            persistHud();
            noteLive(m.centerDot ? "Ponto verde ligado no painel de FPS." : "Ponto verde desligado.");
            break;
        case FoldHud:
            setMenu(false);
            introUntil = 1;
            break;
        case Corner:
            l.corner = (l.corner + 1) % 4;
            persistHud();
            break;
        case PreviewHud:
            demoUntil = GetTickCount64() + 7000;
            setMenu(false);
            status("Prévia por sete segundos. Valores fictícios.");
            break;
        case TempBoost:
            if(m.sys.locked()){status("Pare a sessão no painel Sistema.",true);return;}
            if (l.game.pid || l.boost)
                tempPower();
            break;
        case WifiMode:
            if (l.game.pid || l.wifi)
                wifiToggle();
            break;
        case ProbeLive:
            if (l.game.pid)
                toggleRouteWatch();
            break;
        case LiveReport:
            sessionReport();
            break;
        case LiveInfo:
            alert(
                L"Use o painel somente onde for permitido. Deixe o AIC aberto. Inicie o PB pelo launcher "
                L"ou escolha a janela em Processos. Prefira janela sem bordas.\n\n"
                L"O painel aparece por 8 segundos e encolhe. Ctrl + Shift + F8 abre ou fecha os controles "
                L"e Ctrl + Shift + F9 alterna a visibilidade. O botão Ponto verde usa a mesma janela do painel. No menu, use Ctrl + Shift com F5 para FPS, "
                L"F6 para energia, F7 para Wi-Fi ou F10 para ligar ou desligar o monitor de rede.\n\n"
                L"Se solicitado, Autorizar FPS abre somente o leitor de eventos do Windows com elevação. "
                L"Verifique o PID quando faltar leitura. Os FPS correspondem às apresentações do "
                L"aplicativo.\n\n"
                L"Acelerar PC tenta usar Alto desempenho. Reduzir lag Wi-Fi pede o modo de mídia do "
                L"adaptador ativo. A rota de teste usa ICMP para 201.77.235.100, separado da partida. Os "
                L"ganhos dependem do PC e da rede.");
            break;
        }
    } catch (const exception &e) {
        noteLive(e.what(), true);
    }
    showOverlay();
    redraw();
}
static void panelShortcut(WPARAM key) {
    if (modal || exiting || !m.live.enabled || !m.live.game.pid || m.live.game.pid != foregroundPid())
        return;
    if (key == 81) {
        if (!m.live.overlay) {
            m.live.overlay = true;
            persistHud();
        }
        introUntil = 1;
        setMenu(!menuOpen);
        showOverlay();
    } else if (key == 82)
        liveAction(Overlay);
    else if (menuOpen) {
        if (key == 83)
            liveAction(TempBoost);
        if (key == 84)
            liveAction(WifiMode);
        if (key == 85)
            liveAction(ProbeLive);
        if (key == 86)
            liveAction(Reader);
    }
}
static void stopPanel() {
    if (m.videoOnly)
        return;
    demoUntil = 0;
    endGame();
    if (demoProcess) {
        CloseHandle(demoProcess);
        demoProcess = nullptr;
    }
    if (hud) {
        DestroyWindow(hud);
        hud = nullptr;
    }
}
} // namespace aic
