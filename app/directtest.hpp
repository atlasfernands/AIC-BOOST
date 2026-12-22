#pragma once
#include <d3d9.h>
namespace aic {
// A local D3D9 test pattern. The title counts this window's successful
// Present calls. The external monitor receives the usual independent ETW events.
static HANDLE demoProcess = nullptr;
static DWORD demoPID() {
    if (!demoProcess)
        return 0;
    if (WaitForSingleObject(demoProcess, 0) == WAIT_TIMEOUT)
        return GetProcessId(demoProcess);
    CloseHandle(demoProcess);
    demoProcess = nullptr;
    return 0;
}
static void startDirectTest() {
    if (demoPID()) {
        status("O teste já está aberto.");
        return;
    }
    wchar_t full[32768]{};
    if (!GetModuleFileNameW(nullptr, full, 32768))
        return;
    SHELLEXECUTEINFOW s{};
    s.cbSize = sizeof(s);
    s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    s.lpFile = full;
    s.lpParameters = L"--teste-d3d9";
    s.lpVerb = L"open";
    s.nShow = SW_SHOWNORMAL;
    s.hwnd = win;
    if (!ShellExecuteExW(&s) || !s.hProcess) {
        status("Teste Direct3D indisponível.", true);
        return;
    }
    demoProcess = s.hProcess;
    m.live.overlay = true;
    status("Teste Direct3D por até 90 s. Compare o título com o painel. Esc fecha.");
}
static LRESULT CALLBACK demoProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_KEYDOWN && w == VK_ESCAPE) {
        DestroyWindow(h);
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
static int directTest(HINSTANCE inst) {
    HWND parent = FindWindowW(L"AIC_Boost_05", nullptr);
    if (!parent)
        return 1;
    WNDCLASSW wc{};
    wc.lpfnWndProc = demoProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"AIC_Test_Present_05";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
    if (!RegisterClassW(&wc))
        return 2;
    HWND h = CreateWindowW(wc.lpszClassName, L"AIC   /   Teste Direct3D 9   /   Esc para sair",
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT,
                           CW_USEDEFAULT, 820, 478, nullptr, nullptr, inst, nullptr);
    if (!h)
        return 3;
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    auto d = Direct3DCreate9(D3D_SDK_VERSION);
    IDirect3DDevice9 *device = nullptr;
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = h;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    if (!d || FAILED(d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, h,
                                     D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &device))) {
        MessageBoxW(h,
                    L"Não foi possível iniciar o teste Direct3D 9. Verifique o driver da placa de vídeo.",
                    L"AIC Boost", MB_OK);
        if (d)
            d->Release();
        DestroyWindow(h);
        return 4;
    }
    auto first = GetTickCount64(), mark = first;
    unsigned frames = 0;
    MSG msg{};
    bool go = true;
    while (go && IsWindow(parent) && IsWindow(h) && GetTickCount64() - first < 90000) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                go = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!go || !IsWindow(h))
            break;
        if (IsIconic(h)) {
            Sleep(100);
            mark = GetTickCount64();
            frames = 0;
            continue;
        }
        auto t = GetTickCount64() - first;
        device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(9, 16, 23), 1, 0);
        D3DRECT lines[25]{};
        for (LONG i = 0; i < 25; i++) {
            LONG x = 38 + 30 * i;
            lines[i] = {x, 137, x + 2, 331};
        }
        device->Clear(25, lines, D3DCLEAR_TARGET, D3DCOLOR_XRGB(28, 55, 68), 1, 0);
        LONG x = 38 + LONG(t % 3000) * 714 / 3000;
        D3DRECT cursor{x, 127, x + 6, 341};
        device->Clear(1, &cursor, D3DCLEAR_TARGET, D3DCOLOR_XRGB(104, 241, 205), 1, 0);
        if (device->Present(nullptr, nullptr, nullptr, nullptr) == D3D_OK)
            frames++;
        else
            Sleep(35);
        auto now = GetTickCount64();
        if (now - mark >= 1000) {
            auto title = L"AIC   /   Referência interna   " +
                         to_wstring(int(lround(frames * 1000. / (now - mark)))) +
                         L" FPS     •     Ctrl + Shift + F8 abre o painel     •     Esc fecha o teste";
            SetWindowTextW(h, title.c_str());
            mark = now;
            frames = 0;
        }
        Sleep(1);
    }
    device->Release();
    d->Release();
    if (IsWindow(h))
        DestroyWindow(h);
    return 0;
}
} // namespace aic
