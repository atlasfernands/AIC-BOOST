#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <shellapi.h>
#include "ovpn.hpp"
#include <shlobj.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include "wintun.h"
#include <winsvc.h>
using namespace aic;
namespace {
const wchar_t *title = L"AIC Boost   •   Conexão VPN";
const wchar_t *cls = L"AIC_Boost_04_VPN";
HWND info, bStop;
HANDLE proc = nullptr, stop = nullptr;
NET_LUID adapterId{};
bool pending = false;
ULONGLONG stopAt = 0;
int err(const wstring &x) {
    MessageBoxW(nullptr, x.c_str(), title, MB_ICONWARNING | MB_OK);
    return 1;
}
struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;
    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};
#include "interactive.hpp"
static wstring ws(string msg) {
    int n = MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), int(msg.size()), nullptr, 0);
    wstring y(n, L' ');
    MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), int(msg.size()), y.data(), n);
    return y;
}
static bool addressed() {
    MIB_UNICASTIPADDRESS_TABLE *table = nullptr;
    if (GetUnicastIpAddressTable(AF_UNSPEC, &table) != NO_ERROR)
        return false;
    bool ok = false;
    for (ULONG i = 0; i < table->NumEntries; i++) {
        auto &r = table->Table[i];
        if (r.InterfaceLuid.Value != adapterId.Value || r.DadState != IpDadStatePreferred)
            continue;
        if (r.Address.si_family == AF_INET) {
            auto a = r.Address.Ipv4.sin_addr.S_un.S_un_b;
            if (a.s_b1 != 0 && !(a.s_b1 == 169 && a.s_b2 == 254))
                ok = true;
        } else if (r.Address.si_family == AF_INET6) {
            auto v = r.Address.Ipv6.sin6_addr.u.Byte;
            if ((v[0] & 0xe0) == 0x20 || (v[0] & 0xfe) == 0xfc)
                ok = true;
        }
    }
    FreeMibTable(table);
    return ok;
}
LRESULT CALLBACK control(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        auto make = [h](const wchar_t *kind, const wchar_t *text, int x, int y, int w, int hgt, int code) {
            auto a = CreateWindowExW(
                0, kind, text, WS_CHILD | WS_VISIBLE | (code ? WS_TABSTOP | BS_DEFPUSHBUTTON : SS_LEFT), x,
                y, w, hgt, h, (HMENU)(INT_PTR)code, nullptr, nullptr);
            SendMessageW(a, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
            return a;
        };
        make(L"STATIC", L"AIC BOOST    /    OPENVPN   +   WINTUN", 20, 18, 420, 21, 0);
        info = make(L"STATIC", L"Aguardando o servidor e a autenticação…", 20, 49, 420, 36, 0);
        make(L"STATIC",
             L"Verifique a rota na aba Rede do AIC. Um endereço IP por si só não confirma o caminho do "
             L"jogo. Fechar este painel encerra o túnel.",
             20, 91, 407, 45, 0);
        bStop = make(L"BUTTON", L"Desconectar", 20, 144, 407, 37, 1);
        SetTimer(h, 1, 600, nullptr);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) != 1)
            break;
        [[fallthrough]];
    case WM_CLOSE:
        if (!pending) {
            pending = true;
            stopAt = GetTickCount64() + 15000;
            SetEvent(stop);
            SetWindowTextW(info, L"Encerrando a conexão…");
            EnableWindow(bStop, FALSE);
        }
        return 0;
    case WM_TIMER:
        if ((pending && GetTickCount64() >= stopAt) || WaitForSingleObject(proc, 0) == WAIT_OBJECT_0) {
            DestroyWindow(h);
            return 0;
        }
        if (!pending)
            SetWindowTextW(info, addressed() ? L"O adaptador recebeu um IP. Teste a rota antes de jogar."
                                             : L"Aguardando um IP do servidor…");
        return 0;
    case WM_QUERYENDSESSION:
        SetEvent(stop);
        return TRUE;
    case WM_DESTROY:
        KillTimer(h, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
int run(HINSTANCE inst) {
    SetDllDirectoryW(L"");
    if (HWND other = FindWindowW(cls, nullptr)) {
        ShowWindow(other, SW_RESTORE);
        SetForegroundWindow(other);
        return 0;
    }
    int n = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &n);
    Path profile = argv && n == 2 ? Path(argv[1]) : Path();
    if (argv)
        LocalFree(argv);
    if (profile.empty())
        return err(L"Use Conectar na aba Rede do AIC Boost.");
    if (profile.native().size() >= 240 || !validRoot(profile.parent_path()) || !ordinary(profile) ||
        low(profile.extension().u8string()) != ".ovpn" || profile.lexically_normal() != profile ||
        profile.native().find_first_of(L"\"\r\n", 0) != wstring::npos ||
        profile.native().find(L':', 2) != wstring::npos)
        return err(L"Escolha um perfil .ovpn de uma pasta local, com caminho curto.");
    PWSTR pf = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX64, 0, nullptr, &pf)))
        return 1;
    Path folder = Path(pf) / L"AIC" / L"AIC Boost";
    CoTaskMemFree(pf);
    wchar_t own[1024]{};
    DWORD got = GetModuleFileNameW(nullptr, own, 1024);
    if (!got || got >= 1024 || pathKey(Path(own).parent_path()) != pathKey(folder) || !validRoot(folder))
        return err(L"Instale o AIC Boost pelo instalador para usar a conexão.");
    Path dll = folder / L"wintun.dll", cli = folder / L"openvpn.exe";
    if (!ordinary(dll) || !ordinary(cli))
        return err(L"Componente de rede ausente. Repare a instalação.");
    Handle file{CreateFileW(profile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    if (file.h == INVALID_HANDLE_VALUE || GetFileType(file.h) != FILE_TYPE_DISK)
        return err(L"Não consegui abrir o perfil para leitura.");
    BY_HANDLE_FILE_INFORMATION fi{};
    wchar_t finalName[1024]{};
    auto len = GetFinalPathNameByHandleW(file.h, finalName, 1024, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (!GetFileInformationByHandle(file.h, &fi) || fi.nNumberOfLinks != 1 || fi.nFileSizeHigh ||
        !fi.nFileSizeLow || fi.nFileSizeLow > 2 * MiB || len <= 4 || len >= 1024 ||
        _wcsicmp(profile.c_str(), finalName + 4))
        return err(L"Arquivo não aceito. Use um perfil local sem atalhos.");
    string raw(fi.nFileSizeLow, ' ');
    DWORD done = 0;
    if (!ReadFile(file.h, raw.data(), DWORD(raw.size()), &done, nullptr) || done != raw.size())
        return 1;
    string why = profileCheck(raw);
    SecureZeroMemory(raw.data(), raw.size());
    raw.clear();
    if (!why.empty())
        return err(ws(why));
    auto msg = L"Conectar com o perfil abaixo?\n\n" + profile.wstring() +
               L"\n\nO túnel pode alterar o DNS e as rotas de todo o PC. Use apenas um provedor de "
               L"confiança. A primeira conexão pode instalar o driver Wintun. O painel de VPN permanece "
               L"aberto ao sair do AIC. Desconecte por ele ao terminar.";
    if (MessageBoxW(nullptr, msg.c_str(), title, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return 0;
    Handle one{CreateMutexW(nullptr, TRUE, L"Local\\AICBoost_VPN_04_Only")};
    if (!one.h || GetLastError() == ERROR_ALREADY_EXISTS)
        return err(L"Já existe uma conexão do AIC em andamento.");
    HMODULE lib = LoadLibraryExW(dll.c_str(), nullptr,
                                 LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return err(L"O Windows não carregou o driver Wintun.");
    auto create =
        reinterpret_cast<WINTUN_CREATE_ADAPTER_FUNC *>(GetProcAddress(lib, "WintunCreateAdapter"));
    auto close = reinterpret_cast<WINTUN_CLOSE_ADAPTER_FUNC *>(GetProcAddress(lib, "WintunCloseAdapter"));
    auto luid =
        reinterpret_cast<WINTUN_GET_ADAPTER_LUID_FUNC *>(GetProcAddress(lib, "WintunGetAdapterLUID"));
    if (!create || !close || !luid)
        return err(L"Driver incompatível.");
    wstring name = L"AIC Boost " + to_wstring(GetCurrentProcessId());
    auto handle = create(name.c_str(), L"AIC Boost", nullptr);
    if (!handle)
        return err(L"O Windows não criou o adaptador. Confira as permissões e a instalação. Código " +
                   to_wstring(GetLastError()));
    struct EndAdapter {
        WINTUN_ADAPTER_HANDLE x;
        WINTUN_CLOSE_ADAPTER_FUNC *done;
        ~EndAdapter() { done(x); }
    } cleanup{handle, close};
    luid(handle, &adapterId);
    wstring ev = L"AICBoostStop_" + to_wstring(GetCurrentProcessId()) + L"_" + to_wstring(GetTickCount64());
    Handle event{CreateEventW(nullptr, TRUE, FALSE, ev.c_str())};
    if (!event.h || GetLastError() == ERROR_ALREADY_EXISTS)
        return err(L"Falha ao preparar a desconexão.");
    stop = event.h;
    WNDCLASSW wc{};
    wc.lpfnWndProc = control;
    wc.hInstance = inst;
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
    if (!RegisterClassW(&wc))
        return 1;
    NetworkService svc;
    if (!svc.connect())
        return err(L"O serviço do AIC não iniciou. Use Reparar no instalador e tente novamente.");
    wstring cmd = L"--config \"" + profile.wstring() + L"\" --windows-driver wintun --dev-node \"" + name +
                  L"\" --script-security 1 --auth-nocache --verb 3 --connect-retry-max 3 --auth-retry none "
                  L"--service " +
                  ev + L" 0";
    Handle process{svc.launch(folder, cmd)};
    if (!process.h)
        return err(L"O serviço do AIC não confirmou a abertura do túnel. Confira o perfil e repare a "
                   L"instalação, se necessário.");
    proc = process.h;
    auto h = CreateWindowW(cls, title, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                           CW_USEDEFAULT, CW_USEDEFAULT, 466, 244, nullptr, nullptr, inst, nullptr);
    if (h) {
        ShowWindow(h, SW_SHOW);
        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    SetEvent(stop);
    if (WaitForSingleObject(proc, 1500) != WAIT_OBJECT_0) {
        svc.finish();
        if (WaitForSingleObject(proc, 5000) != WAIT_OBJECT_0)
            return err(L"Desconexão ainda não confirmada. Confira a rede antes de prosseguir.");
    }
    DWORD exit = 0;
    GetExitCodeProcess(proc, &exit);
    if (!pending && exit)
        return err(L"O OpenVPN encerrou a sessão. Confira o perfil, o certificado e a disponibilidade do "
                   L"servidor. Código " +
                   to_wstring(exit));
    return 0;
}
} // namespace
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    try {
        return run(inst);
    } catch (...) {
        return err(L"Falha ao iniciar a sessão de rede. Confira o perfil.");
    }
}
