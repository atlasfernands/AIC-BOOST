#pragma once
// Use the documented OpenVPN interactive service API, isolated by the AICBoost instance name.
// The service handles Wintun ring registration. The client process runs as the requesting user.
struct NetworkService {
    SC_HANDLE manager = nullptr, service = nullptr;
    HANDLE pipe = INVALID_HANDLE_VALUE;
    bool started = false;
    SERVICE_STATUS_PROCESS state{};
    bool query() {
        DWORD need = 0;
        return QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, (LPBYTE)&state, sizeof(state),
                                    &need) != 0;
    }
    void finish() {
        if (started && service) {
            SERVICE_STATUS status{};
            if (ControlService(service, SERVICE_CONTROL_STOP, &status))
                for (int i = 0; i < 80 && query() && state.dwCurrentState != SERVICE_STOPPED; i++)
                    Sleep(100);
            started = false;
        }
    }
    ~NetworkService() {
        if (pipe != INVALID_HANDLE_VALUE)
            CloseHandle(pipe);
        finish();
        if (service)
            CloseServiceHandle(service);
        if (manager)
            CloseServiceHandle(manager);
    }
    bool connect() {
        manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
        if (!manager)
            return false;
        service =
            OpenServiceW(manager, L"AICBoostVPN", SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS);
        if (!service)
            return false;
        auto until = GetTickCount64() + 15000;
        while (GetTickCount64() < until) {
            if (!query())
                return false;
            if (state.dwCurrentState == SERVICE_STOPPED && !started) {
                if (StartServiceW(service, 0, nullptr))
                    started = true;
                else if (GetLastError() != ERROR_SERVICE_ALREADY_RUNNING)
                    return false;
            } else if (state.dwCurrentState == SERVICE_RUNNING) {
                pipe = CreateFileW(LR"(\\.\pipe\openvpnAICBoost\service)", GENERIC_WRITE | GENERIC_READ, 0,
                                   nullptr, OPEN_EXISTING, 0, nullptr);
                if (pipe != INVALID_HANDLE_VALUE) {
                    ULONG pid = 0;
                    if (!GetNamedPipeServerProcessId(pipe, &pid) || !pid || pid != state.dwProcessId)
                        return false;
                    DWORD mode = PIPE_READMODE_MESSAGE;
                    return SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr) != 0;
                }
            } else if (started && state.dwCurrentState == SERVICE_STOPPED)
                return false;
            Sleep(120);
        }
        return false;
    }
    HANDLE launch(const Path &folder, const wstring &options) {
        wstring msg = folder.native();
        msg += wchar_t(0);
        msg += options;
        msg += wchar_t(0);
        msg += wchar_t(0);
        DWORD bytes = DWORD(msg.size() * sizeof(wchar_t)), written = 0;
        if (bytes > 2048 || !WriteFile(pipe, msg.data(), bytes, &written, nullptr) || written != bytes)
            return nullptr;
        wchar_t reply[2048]{};
        DWORD count = 0;
        auto until = GetTickCount64() + 15000;
        do {
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &count, nullptr))
                return nullptr;
            if (!count)
                Sleep(80);
        } while (!count && GetTickCount64() < until);
        if (!count || !ReadFile(pipe, reply, sizeof(reply) - sizeof(wchar_t), &count, nullptr))
            return nullptr;
        wstring s = reply;
        if (s.rfind(L"0x00000000\n0x", 0) || s.size() < 22 || s[21] != L'\n')
            return nullptr;
        DWORD pid = wcstoul(s.substr(11, 10).c_str(), nullptr, 16);
        if (!pid)
            return nullptr;
        HANDLE child = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!child)
            return nullptr;
        wchar_t path[1024]{};
        DWORD sz = 1024;
        if (!QueryFullProcessImageNameW(child, 0, path, &sz) ||
            _wcsicmp(path, (folder / L"openvpn.exe").c_str())) {
            CloseHandle(child);
            return nullptr;
        }
        return child;
    }
};
