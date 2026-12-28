#pragma once
#include "install-id.hpp"
// Included after the Win32 window and status helpers in win.cpp.
#include <iphlpapi.h>
#include <icmpapi.h>
#include <windns.h>

namespace aic {
static Path specialDir(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    Path path;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw))) {
        path = raw;
        CoTaskMemFree(raw);
    }
    return path;
}
#ifdef AIC_UI_TEST
static const Path *isolatedClient=nullptr;
#endif
static bool gameClosed(string *reason=nullptr) {
    if(reason)*reason="Verifique se o jogo está fechado";
#ifdef AIC_UI_TEST
    if (isolatedClient && m.quick.root==*isolatedClient && stateDir==isolatedClient->parent_path()/L"Historico") {
        if(reason)reason->clear();
        return true;
    }
#endif
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return false;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    bool clear = false;
    if (Process32FirstW(snap, &e)) {
        do {
            wstring w = e.szExeFile;
            string name;
            for (auto c : w)
                name += c < 128 ? char(c) : '?';
            auto id = low(name);
            if (knownPB(name) || gameName(name) || isLauncher(name) || id=="pbconfig.exe") {
                if(reason) *reason = id=="zlauncher.exe" ? "Feche o Z-Launcher" :
                    id=="pbconfig.exe" ? "Feche o PBConfig" : isLauncher(name) ?
                    "Feche o launcher do PB" : "Feche o Point Blank";
                CloseHandle(snap);
                return false;
            }
        } while (Process32NextW(snap, &e));
        clear = GetLastError() == ERROR_NO_MORE_FILES;
    }
    CloseHandle(snap);
    if(clear && reason)reason->clear();
    return clear;
}
static bool beforeGame() {
    if (gameClosed())
        return true;
    status("Feche o Point Blank antes do preparo ou teste. Não consegui confirmar que está fechado.", true);
    return false;
}
static Path legacyFolder() {
    auto d = specialDir(FOLDERID_ProgramFilesX64);
    return d.empty() ? Path() : d / L"AIC" / L"AIC Boost";
}
static Path appFolder(){auto d=specialDir(FOLDERID_ProgramFilesX64);return d.empty()?Path{}:d/InstallTitle;}
static Path guiPath() {
    auto d = legacyFolder();
    if (d.empty() || !validRoot(d))
        return {};
    for (auto name : {L"AIC-VPN.exe", L"wintun.dll", L"openvpn.exe", L"openvpnserv.exe"}) {
        auto item = d / name;
        error_code ec;
        if (!ordinary(item) || !fs::is_regular_file(item, ec))
            return {};
    }
    return d / L"AIC-VPN.exe";
}
static HWND vpnWindow() { return FindWindowW(L"AIC_Boost_04_VPN", nullptr); }
static void setProfile() {
    ModalGuard g;
    vector<wchar_t> path(32768, 0);
    OPENFILENAMEW f{};
    f.lStructSize = sizeof(f);
    f.hwndOwner = win;
    f.lpstrTitle = L"Selecione o perfil autorizado do provedor";
    f.lpstrFilter = L"Perfil OpenVPN de cliente\0*.ovpn\0";
    f.lpstrFile = path.data();
    f.nMaxFile = DWORD(path.size());
    f.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (!GetOpenFileNameW(&f))
        return;
    Path p = path.data();
    if (low(p.extension().u8string()) != ".ovpn" || !ordinary(p) || !validRoot(p.parent_path()) ||
        p.native().size() >= 240) {
        status("Escolha um .ovpn local com caminho curto.", true);
        return;
    }
    m.vpnPath = p;
    m.vpn = p.filename().u8string();
    m.routeB = {};
    status("Perfil escolhido. Use Conectar para autorizar a sessão.");
}
static void controlVpn(int op) {
    if (HWND h = vpnWindow()) {
        ShowWindow(h, SW_RESTORE);
        SetForegroundWindow(h);
        status("Use Desconectar no painel da VPN para encerrar a sessão.");
        return;
    }
    if (op < 1) {
        status("Nenhuma sessão do AIC em execução.", true);
        return;
    }
    auto exe = guiPath();
    if (exe.empty() || m.vpnPath.empty()) {
        status("Instale o pacote completo e escolha o perfil do provedor.", true);
        return;
    }
    auto params = L"\"" + m.vpnPath.wstring() + L"\"";
    ModalGuard guard;
    auto r = (INT_PTR)ShellExecuteW(win, L"runas", exe.c_str(), params.c_str(), exe.parent_path().c_str(),
                                    SW_SHOWNORMAL);
    status(r > 32 ? "Painel aberto. Confira a conexão no painel antes de medir B."
                  : "A sessão foi cancelada ou o Windows não autorizou a abertura.",
           r <= 32);
}
static void probeDNS(Progress &p, DnsSet &out) {
    for (int i = 0; i < 3; ++i)
        for (int mode = 0; mode < 3; ++mode) {
            if (p.stop || !gameClosed()) {
                p.stop = true;
                return;
            }
            DWORD opt = DNS_QUERY_NO_NETBT | DNS_QUERY_NO_MULTICAST;
            if (mode == 1)
                opt |= DNS_QUERY_BYPASS_CACHE;
            if (mode == 2)
                opt |= DNS_QUERY_NO_WIRE_QUERY;
            PDNS_RECORD head = nullptr;
            auto a = Clock::now();
            auto result = DnsQuery_W(L"pointblank.zepetto.com.", DNS_TYPE_A, opt, nullptr, &head, nullptr);
            double dt = chrono::duration<double, milli>(Clock::now() - a).count();
            bool has = false;
            for (auto r = head; r; r = r->pNext)
                if (r->wType == DNS_TYPE_A)
                    has = true;
            if (head)
                DnsRecordListFree(head, DnsFreeRecordList);
            if (result == ERROR_SUCCESS && has)
                out.times.at(mode).push_back(dt);
            p.done++;
        }
}
static Measure testRoute(Progress &p, string &error, bool inSession = false) {
    DWORD ip = 0;
    static_assert(sizeof(ip) == sizeof(supportAddress));
    memcpy(&ip, supportAddress, sizeof(ip));
    HANDLE h = IcmpCreateFile();
    if (h == INVALID_HANDLE_VALUE) {
        error = "O Windows não permitiu iniciar o teste de latência.";
        return {};
    }
    struct IcmpOwner {
        HANDLE h;
        ~IcmpOwner() { IcmpCloseHandle(h); }
    } owner{h};
    DWORD initial = 0;
    bool changed = false;
    auto iface = [&]() {
        DWORD x = 0;
        return GetBestInterface(ip, &x) == NO_ERROR ? x : DWORD(0);
    };
    initial = iface();
    vector<int> times;
    for (int i = 0; i < NetCount && !p.stop; ++i) {
        if (!inSession && !gameClosed()) {
            error = "Teste interrompido. Mantenha o PB fechado até o fim da medição.";
            return {};
        }
        auto begin = Clock::now();
        if (iface() != initial)
            changed = true;
        char request[] = "AIC route test";
        alignas(ICMP_ECHO_REPLY) unsigned char response[512]{};
        DWORD count =
            IcmpSendEcho(h, ip, request, (WORD)sizeof(request), nullptr, response, sizeof(response), 850);
        int v = -1;
        if (count) {
            ICMP_ECHO_REPLY reply{};
            memcpy(&reply, response, sizeof(reply));
            if (reply.Status == IP_SUCCESS && reply.Address == ip)
                v = int(reply.RoundTripTime);
        } else {
            DWORD e = GetLastError();
            if (e == ERROR_ACCESS_DENIED || e == ERROR_INVALID_PARAMETER ||
                e == ERROR_INSUFFICIENT_BUFFER) {
                error = "Teste ICMP indisponível neste Windows.";
                return {};
            }
        }
        times.push_back(v);
        p.done = i + 1;
        if (i < NetCount - 1)
            while (!p.stop && Clock::now() - begin < chrono::milliseconds(650))
                Sleep(30);
    }
    return measure(times, initial, changed || iface() != initial);
}
} // namespace aic
