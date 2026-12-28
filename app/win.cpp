#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <winsock2.h>
#include "view.hpp"
#include "quickplan.hpp"
#include "verify.hpp"
#include <objbase.h>
#include <gdiplus.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <commdlg.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <thread>
#include <cwchar>
#include <ctime>

namespace aic {
namespace gp = Gdiplus;
static HWND win = nullptr;
static Model m;
static float scale = 1;
static bool exiting = false, modal = false;
static Path stateDir;
static thread worker;
static HANDLE target = nullptr;
static DWORD oldClass = 0;
static Clock::time_point until{};
static constexpr UINT Completed = WM_APP + 8;
static wstring wide(const string &s) {
    if (s.empty())
        return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring z(n, L' ');
    if (n > 0)
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), z.data(), n);
    return z;
}
static wstring testReport(const string &log, bool ok) {
    string trimmed = log;
    while (!trimmed.empty() && (trimmed.back() == '\n' || trimmed.back() == '\r'))
        trimmed.pop_back();
    auto pos = trimmed.rfind('\n');
    string line = trimmed.substr(pos == string::npos ? 0 : pos + 1);
    if (!ok)
        return L"O autoteste falhou.\n\n" + wide(line);
    return wide(line) +
           L"\n\nMemória e leitura de arquivos, medições, vídeo, restauração e comparação de rotas.\n\nO "
           L"teste usa dados de exemplo. Não abre o jogo, não conecta a VPN e não altera o INI do PB.";
}
static Mem memory() {
    MEMORYSTATUSEX z{};
    z.dwLength = sizeof(z);
    if (!GlobalMemoryStatusEx(&z))
        return {};
    return {z.ullTotalPhys, z.ullAvailPhys};
}
static void redraw() { InvalidateRect(win, nullptr, FALSE); }
static void status(string s, bool warn = false) {
    m.msg = move(s);
    m.warn = warn;
    redraw();
}
struct ModalGuard {
    bool old;
    ModalGuard() : old(modal) { modal = true; }
    ~ModalGuard() { modal = old; }
};
static int alert(const wstring &msg, UINT flags = MB_OK | MB_ICONINFORMATION) {
    ModalGuard guard;
    return MessageBoxW(win, msg.c_str(), L"AIC Boost", flags);
}
} // namespace aic
#include "netwin.hpp"
#include "videowin.hpp"
namespace aic {
static gp::Color color(Ink c) { return gp::Color(0xFF000000u | c); }
struct Canvas {
    gp::Graphics &g;
    void rect(float x, float y, float w, float h, float r, Ink fill, Ink edge) {
        gp::SolidBrush b(color(fill));
        if (r <= 0) {
            g.FillRectangle(&b, x, y, w, h);
            return;
        }
        gp::GraphicsPath path;
        float d = 2 * r;
        path.AddArc(x, y, d, d, 180, 90);
        path.AddArc(x + w - d, y, d, d, 270, 90);
        path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        path.AddArc(x, y + h - d, d, d, 90, 90);
        path.CloseFigure();
        g.FillPath(&b, &path);
        if (edge != fill) {
            gp::Pen p(color(edge), 1);
            g.DrawPath(&p, &path);
        }
    }
    void dot(float x, float y, float r, Ink z) {
        gp::SolidBrush b(color(z));
        g.FillEllipse(&b, x - r, y - r, 2 * r, 2 * r);
    }
    void line(float x, float y, float a, float b, Ink z, float w) {
        gp::Pen p(color(z), w);
        g.DrawLine(&p, x, y, a, b);
    }
    void poly(const vector<Point> &v, Ink z, float w) {
        vector<gp::PointF> pts;
        pts.reserve(v.size());
        for (auto a : v)
            pts.emplace_back(float(a.x), float(a.y));
        gp::Pen p(color(z), w);
        p.SetLineJoin(gp::LineJoinRound);
        g.DrawLines(&p, pts.data(), int(pts.size()));
    }
    void text(int x, int y, int w, int h, const string &s, int px, Ink z, int bold, int align) {
        if (s.empty())
            return;
        gp::Font font(L"Segoe UI", float(px), bold ? gp::FontStyleBold : gp::FontStyleRegular,
                      gp::UnitPixel);
        gp::StringFormat fmt(gp::StringFormatFlagsNoWrap);
        fmt.SetTrimming(gp::StringTrimmingEllipsisCharacter);
        fmt.SetLineAlignment(gp::StringAlignmentCenter);
        fmt.SetAlignment(align == 1   ? gp::StringAlignmentCenter
                         : align == 2 ? gp::StringAlignmentFar
                                      : gp::StringAlignmentNear);
        gp::SolidBrush b(color(z));
        auto v = wide(s);
        g.DrawString(v.c_str(), (int)v.size(), &font, gp::RectF(float(x), float(y), float(w), float(h)),
                     &fmt, &b);
    }
};
static void paint() {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(win, &ps);
    RECT r{};
    GetClientRect(win, &r);
    if (r.right > 0 && r.bottom > 0) {
        gp::Bitmap buf(r.right, r.bottom, PixelFormat32bppPARGB);
        {
            gp::Graphics g(&buf);
            g.Clear(color(bg));
            g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
            scale = min(float(r.right) / W, float(r.bottom) / H);
            g.ScaleTransform(scale, scale);
            Canvas c{g};
            draw(c, m);
        }
        gp::Graphics out(dc);
        out.DrawImage(&buf, 0, 0, r.right, r.bottom);
    }
    EndPaint(win, &ps);
}
static int hit(int x, int y) {
    for (auto h : m.hits)
        if (h.contains(int(x / scale), int(y / scale)))
            return h.id;
    return 0;
}
static bool can(int id) {
    for (auto h : m.hits)
        if (id == h.id)
            return true;
    return false;
}

static Path chooseDir() {
    ModalGuard guard;
    Path out;
    IFileOpenDialog *dlg = nullptr;
    if (SUCCEEDED(
            CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) {
        DWORD flags = 0;
        dlg->GetOptions(&flags);
        dlg->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                        FOS_DONTADDTORECENT);
        dlg->SetTitle(L"Escolha a pasta de instalação do jogo");
        if (gameClosed()) {
            auto ini = m.video.loaded() ? m.video.path : suggestedIni();
            auto start = !m.root.empty() ? m.root : ini.parent_path().parent_path();
            IShellItem *base = nullptr;
            if (!start.empty() && validRoot(start) &&
                SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&base)))) {
                dlg->SetFolder(base);
                base->Release();
            }
        }
        if (SUCCEEDED(dlg->Show(win))) {
            IShellItem *item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item))) {
                PWSTR s = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &s))) {
                    out = s;
                    CoTaskMemFree(s);
                }
                item->Release();
            }
        }
        dlg->Release();
    } else
        status("O Windows não conseguiu abrir o seletor de pastas.", true);
    return out;
}
static vector<Path> chooseFile(int which) {
    ModalGuard guard;
    vector<Path> out;
    vector<wchar_t> name(65536, 0);
    bool multi = which == ModeFiles;
    OPENFILENAMEW op{};
    op.lStructSize = sizeof(op);
    op.hwndOwner = win;
    op.lpstrFile = name.data();
    op.nMaxFile = (DWORD)name.size();
    op.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (multi)
        op.Flags |= OFN_ALLOWMULTISELECT;
    if (multi || which == SelectExe)
        op.lpstrInitialDir = m.root.c_str();
    if (multi) {
        op.lpstrTitle = L"Escolha um ou mais pacotes já analisados";
        op.lpstrFilter = L"Todos os arquivos\0*.*\0";
    } else if (which == SelectExe) {
        op.lpstrTitle = L"Selecione o executável do jogo, não o launcher";
        op.lpstrFilter = L"Aplicativos do jogo\0*.exe\0";
    } else {
        op.lpstrTitle = which == ModeTrace ? L"CSV do Process Monitor (ReadFile)" : L"CSV do PresentMon";
        op.lpstrFilter = L"Tabela CSV\0*.csv\0";
    }
    if (GetOpenFileNameW(&op)) {
        const wchar_t *first = name.data(), *cursor = first + wcslen(first) + 1;
        if (!multi || !*cursor)
            out.emplace_back(first);
        else
            while (*cursor) {
                out.push_back(Path(first) / cursor);
                cursor += wcslen(cursor) + 1;
            }
    } else if (CommDlgExtendedError())
        status("Seleção muito grande ou indisponível.", true);
    return out;
}
static Path localDir() {
    PWSTR w = nullptr;
    Path q;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &w))) {
        q = Path(w) / "AIC" / "Boost";
        CoTaskMemFree(w);
        error_code ec;
        fs::create_directories(q, ec);
        if (ec)
            q.clear();
    }
    return q;
}
struct Profile {
    Path dir, exe;
    int limit = 0;
    vector<Sample> times;
};
static vector<Profile> profiles;
static void readState() {
    if (stateDir.empty())
        return;
    ifstream in(stateDir / "profiles.txt", ios::binary);
    if (!in)
        return;
    string line;
    while (profiles.size() < 8 && getline(in, line)) {
        if (line.empty() || line.size() > 16000)
            break;
        istringstream s(line);
        int lim, n;
        string a, b;
        if (!(s >> lim >> n >> quoted(a) >> quoted(b)) || lim < 0 || lim > 4 || n < 0 || n > 2000)
            break;
        Profile p{fs::u8path(a), fs::u8path(b), lim, {}};
        if (!p.dir.is_absolute() || p.dir.root_name().native().size() != 2 ||
            p.dir != p.dir.lexically_normal())
            break;
        if (!p.exe.empty() && (!below(p.dir, p.exe) || low(p.exe.extension().u8string()) != ".exe"))
            p.exe.clear();
        for (int i = 0; i < n; i++) {
            Sample z;
            if (!(in >> z.boost >> z.elapsed >> z.prep) ||
                !(z.elapsed >= 0 && z.elapsed < 86400 && z.prep >= 0 && z.prep < 86400))
                return;
            in.ignore(1024, '\n');
            p.times.push_back(z);
        }
        profiles.push_back(p);
        m.recent.push_back(p.dir);
    }
}
static bool persist() {
    if (m.root.empty())
        return true;
    if (m.times.size() > 2000)
        m.times.erase(m.times.begin(), m.times.end() - 2000);
    profiles.erase(remove_if(profiles.begin(), profiles.end(), [](auto &p) { return p.dir == m.root; }),
                   profiles.end());
    profiles.insert(profiles.begin(), {m.root, m.exe, m.limit, m.times});
    if (profiles.size() > 8)
        profiles.resize(8);
    m.recent.clear();
    for (auto &p : profiles)
        m.recent.push_back(p.dir);
    if (stateDir.empty())
        return false;
    auto tmp = stateDir / "profiles.new";
    ofstream f(tmp, ios::binary | ios::trunc);
    f << setprecision(12);
    for (auto &p : profiles) {
        f << p.limit << " " << p.times.size() << " " << quoted(p.dir.u8string()) << " "
          << quoted(p.exe.u8string()) << "\n";
        for (auto t : p.times)
            f << t.boost << " " << t.elapsed << " " << t.prep << "\n";
    }
    f.close();
    return f && MoveFileExW(tmp.c_str(), (stateDir / "profiles.txt").c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static void save() {
    if (!persist())
        status("Não foi possível salvar o perfil local. Exporte a série antes de sair.", true);
}
static void exportTimes() {
    ModalGuard guard;
    wchar_t name[2048] = L"AIC-Boost-AB.csv";
    OPENFILENAMEW op{};
    op.lStructSize = sizeof(op);
    op.hwndOwner = win;
    op.lpstrFile = name;
    op.nMaxFile = 2048;
    op.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT | OFN_DONTADDTORECENT;
    op.lpstrDefExt = L"csv";
    op.lpstrFilter = L"Resultados CSV\0*.csv\0";
    if (!GetSaveFileNameW(&op))
        return;
    Path dest = name;
    if (below(m.root, dest) || low(dest.extension().u8string()) != ".csv") {
        status("Salve como .csv fora da pasta do jogo.", true);
        return;
    }
    ofstream f(dest, ios::binary);
    f << "\xef\xbb\xbf"
         "teste;grupo;loading_s;preparo_s;total_s\r\n";
    int i = 0;
    for (auto t : m.times)
        f << ++i << ";" << (t.boost ? "B" : "A") << ";" << num(t.elapsed, 4) << ";" << num(t.prep, 4) << ";"
          << num(t.elapsed + t.prep, 4) << "\r\n";
    f.close();
    if (!f)
        status("Falha ao salvar CSV.", true);
    else
        status("Série salva em " + dest.u8string());
}
static void showPlan() {
    if (!m.plan.count) {
        status("Sem leituras no plano atual.", true);
        return;
    }
    map<size_t, U> bytes;
    for (auto q : m.plan.spans)
        bytes[q.file] += q.len;
    wstring s = L"Leitura planejada    " + wide(sizeText(m.plan.bytes)) + L"\n\n";
    int i = 0;
    for (auto kv : bytes) {
        if (++i > 12)
            break;
        auto &f = m.inv->files.at(kv.first);
        auto rel = f.path.lexically_relative(m.root).wstring();
        if (rel.size() > 62)
            rel = L"…" + rel.substr(rel.size() - 61);
        s += rel + L"   •   " + wide(sizeText(kv.second)) + L"\n";
    }
    if (bytes.size() > 12)
        s += L"\nE mais " + to_wstring(bytes.size() - 12) + L" arquivos.";
    s += L"\n\nUse Selecionar pacotes para focar nos arquivos de um mapa.";
    alert(s);
}
static void recentMenu();
static void stopPriority(bool quiet = false) {
    m.waiting = false;
    if (target) {
        bool ok = true;
        if (WaitForSingleObject(target, 0) == WAIT_TIMEOUT) {
            auto current = GetPriorityClass(target);
            if (!current)
                ok = false;
            else if (current == ABOVE_NORMAL_PRIORITY_CLASS)
                ok = SetPriorityClass(target, oldClass) != FALSE;
        }
        if (!ok && !quiet) {
            status("Não consegui restaurar. Feche o jogo para encerrar a prioridade.", true);
            return;
        }
        CloseHandle(target);
        target = nullptr;
    }
    m.priority = false;
    if (!quiet)
        status("Prioridade temporária encerrada.");
}
static void pollPriority() {
    if (m.priority && target) {
        if (WaitForSingleObject(target, 0) == WAIT_OBJECT_0) {
            stopPriority(true);
            status("Jogo fechado. Sessão encerrada.");
        } else if (GetPriorityClass(target) != ABOVE_NORMAL_PRIORITY_CLASS) {
            stopPriority(true);
            status("A prioridade mudou fora do AIC. Controle liberado.");
        }
        return;
    }
    if (!m.waiting)
        return;
    if (Clock::now() >= until) {
        m.waiting = false;
        status("Tempo de espera esgotado. Abra o jogo e tente novamente.", true);
        return;
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        m.waiting = false;
        status("O Windows não permitiu consultar a sessão.", true);
        return;
    }
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool denied = false, wrongPath = false;
    if (Process32FirstW(snap, &pe))
        do {
            if (pe.th32ProcessID == GetCurrentProcessId() ||
                _wcsicmp(pe.szExeFile, m.exe.filename().c_str()))
                continue;
            HANDLE h =
                OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION | SYNCHRONIZE,
                            FALSE, pe.th32ProcessID);
            if (!h) {
                denied = true;
                continue;
            }
            wchar_t buf[32768];
            DWORD n = 32768;
            if (!QueryFullProcessImageNameW(h, 0, buf, &n) || _wcsicmp(m.exe.c_str(), buf)) {
                wrongPath = true;
                CloseHandle(h);
                continue;
            }
            DWORD cur = GetPriorityClass(h);
            m.waiting = false;
            if (cur != NORMAL_PRIORITY_CLASS) {
                CloseHandle(h);
                status("Prioridade já personalizada ou inacessível. Mantive o valor atual.", true);
                break;
            }
            if (!SetPriorityClass(h, ABOVE_NORMAL_PRIORITY_CLASS)) {
                CloseHandle(h);
                status("O Windows recusou a mudança. Prioridade mantida.", true);
                break;
            }
            target = h;
            oldClass = cur;
            m.priority = true;
            status("Prioridade acima do normal aplicada ao executável escolhido.");
            break;
        } while (Process32NextW(snap, &pe));
    CloseHandle(snap);
    if (m.waiting && wrongPath) {
        m.waiting = false;
        status("O caminho diverge da seleção. Confira Processos em No jogo.", true);
    }
    if (m.waiting && denied) {
        m.waiting = false;
        status("O Windows recusou a prioridade. Consulte o monitor na aba No jogo.", true);
    }
}
struct Output {
    Measure route;
    DnsSet dns;
    shared_ptr<Inventory> inv;
    Spans selection;
    Result res;
    Fps fps;
    string error;
};
static shared_ptr<Output> result;
#include "quickwin.hpp"
static void start(Job kind, const Path &input = {}) {
    if (m.locked() || exiting)
        return;
    if ((kind == Scanning || kind == Warming || kind == ProbeA || kind == ProbeB || kind == DNSWork) &&
        !beforeGame())
        return;
    m.progress = make_shared<Progress>();
    m.job = kind;
    result = make_shared<Output>();
    auto p = m.progress;
    auto out = result;
    auto root = m.root;
    auto inv = m.inv;
    auto q = kind == Warming ? m.plan : Plan{};
    if (kind == DNSWork) {
        p->total = 9;
        status("Medindo resolução DNS de pointblank.zepetto.com pelo Windows.");
    } else if (kind == ProbeA || kind == ProbeB) {
        p->total = NetCount;
        if (kind == ProbeA)
            m.routeA = {};
        m.routeB = {};
        status("Medição ICMP em andamento. Mantenha o jogo fechado.");
    } else if (kind == Warming) {
        m.clearPrep();
        p->total = q.bytes;
        status("Lendo em segundo plano. Você pode minimizar esta janela.");
    } else if (kind == Scanning)
        status("Analisando os pacotes do jogo…");
    else
        status("Lendo o CSV local…");
    try {
        worker = thread(
            [p, out, root, inv, kind, input, preferred = m.exe.filename().u8string(), q = move(q)]() {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                try {
                    if (kind == DNSWork)
                        probeDNS(*p, out->dns);
                    else if (kind == ProbeA || kind == ProbeB)
                        out->route = testRoute(*p, out->error);
                    else if (kind == Scanning)
                        out->inv = make_shared<Inventory>(scan(root, *p));
                    else if (kind == Warming)
                        out->res = warm(root, *inv, q, *p, memory);
                    else {
                        error_code ec;
                        U n = fs::file_size(input, ec);
                        if (ec || !n || n > 96 * MiB || !ordinary(input) ||
                            low(input.extension().u8string()) != ".csv")
                            out->error = "Selecione um CSV local, de até 96 MiB.";
                        else {
                            ifstream f(input, ios::binary);
                            if (!f)
                                out->error = "Não consigo abrir esse CSV.";
                            else if (kind == Parsing) {
                                out->selection = tracePlan(f, *inv, *p);
                                if (out->selection.empty())
                                    out->error = "Sem leituras compatíveis. Use um CSV UTF-8 do Process "
                                                 "Monitor com ReadFile e SUCCESS.";
                            } else if (kind == Frames) {
                                out->fps = readFPS(f, *p, preferred);
                                if (!out->fps.n)
                                    out->error = "CSV sem 30 intervalos válidos. Exporte FrameTime ou "
                                                 "MsBetweenPresents do PresentMon.";
                            }
                        }
                    }
                } catch (...) {
                    out->error = "Erro de leitura. Confira se os arquivos e o CSV ainda estão disponíveis.";
                }
                PostMessageW(win, Completed, 0, 0);
            });
    } catch (...) {
        m.job = Idle;
        status("O Windows não conseguiu iniciar o trabalho.", true);
    }
}
static void showDns() {
    string info = "DNS do Windows   /   pointblank.zepetto.com\nMediana por tipo de consulta\n\n";
    int n = 0;
    for (string label : {"Normal", "Sem usar o cache", "Só o cache local"})
        info += label + "    " + m.dns.summary(n++) + "\n";
    alert(wide(info + "\nO teste não troca o servidor DNS nem mede o ping da partida. A falta de uma "
                      "entrada em cache pode ser normal."));
}
static void complete() {
    if (!worker.joinable())
        return;
    worker.join();
    auto out = move(result);
    Job kind = m.job;
    m.job = Idle;
    if (exiting) {
        DestroyWindow(win);
        return;
    }
    if (kind == QuickWarm) {
        finishQuick(*out);
        return;
    }
    if (m.progress->stop) {
        status("Operação cancelada. Nenhum resultado desta operação foi salvo.");
        return;
    }
    if (!out->error.empty()) {
        status(out->error, true);
        return;
    }
    if (kind == DNSWork) {
        m.dns = out->dns;
        m.dnsReady = true;
        status("Diagnóstico de DNS concluído.");
        showDns();
        return;
    }
    if (kind == ProbeA || kind == ProbeB) {
        if (!out->route.complete()) {
            status("Medição interrompida. Nenhuma conclusão.", true);
            return;
        }
        if (kind == ProbeA) {
            m.routeA = out->route;
            m.routeB = {};
        } else
            m.routeB = out->route;
        status(kind == ProbeA ? "A medida. Confira o cliente de VPN antes de iniciar B."
                              : "B medida. O resultado vale apenas para este destino e horário.");
    } else if (kind == Scanning) {
        m.inv = out->inv;
        m.ram = memory();
        m.replan();
        if (m.inv->files.empty())
            status("Nenhum pacote compatível. Escolha a pasta que contém os arquivos de dados.", true);
        else if (!m.cap)
            status("RAM disponível abaixo da reserva. Libere memória antes de preparar.", true);
        else if (m.inv->limited)
            status("Varredura limitada. Escolha uma subpasta mais específica.", true);
        else
            status(to_string(m.inv->files.size()) + " pacotes encontrados. Pronto para preparar.");
    } else if (kind == Warming) {
        m.res = out->res;
        m.finished = true;
        m.fresh = m.res.bytes > 0 && !m.res.pressure && !m.res.errors && m.res.bytes == m.plan.bytes;
        m.groupB = m.fresh;
        if (m.res.pressure)
            status("Leitura interrompida para preservar memória. Reduza o limite.", true);
        else if (m.res.errors)
            status(to_string(m.res.errors) +
                       " falhas de leitura. Reanalise a pasta após o jogo terminar a atualização.",
                   true);
        else if (m.fresh)
            status("Leitura concluída. Abra o jogo pelo launcher e veja a aba No jogo.");
        else
            status("Leitura incompleta. Reanalise a pasta.", true);
        if (m.hot && m.fresh)
            MessageBeep(MB_OK);
    } else if (kind == Parsing) {
        m.mode = 2;
        m.selection = move(out->selection);
        m.clearPrep();
        m.ram = memory();
        m.replan();
        status(to_string(m.selection.size()) +
               " intervalos localizados. O teto de leitura continua valendo.");
    } else if (kind == Frames) {
        m.fps = out->fps;
        status("CSV processado. Confira o nome do aplicativo acima antes de comparar os resultados.");
    }
}
static void pickRoot(Path root) {
    if (root.empty() || m.locked() || m.priority || m.waiting)
        return;
    if (!beforeGame())
        return;
    root = root.lexically_normal();
    if (root.filename().empty() && root != root.root_path())
        root = root.parent_path();
    if (!validRoot(root)) {
        status("Escolha uma pasta local existente, fora da raiz do disco, sem atalhos de pasta.", true);
        return;
    }
    if (root != m.root) {
        m.exe.clear();
        m.limit = 0;
        m.times.clear();
        m.fps = {};
        for (auto &pr : profiles)
            if (pr.dir == root) {
                m.exe = pr.exe;
                m.limit = pr.limit;
                m.times = pr.times;
                break;
            }
    }
    m.root = move(root);
    m.mode = 0;
    m.clearPrep();
    m.inv = make_shared<Inventory>();
    m.selection.clear();
    m.replan();
    save();
    start(Scanning);
}
static void recentMenu() {
    ModalGuard guard;
    HMENU menu = CreatePopupMenu();
    for (size_t i = 0; i < m.recent.size(); i++) {
        wstring title = m.recent[i].native();
        for (size_t pos = 0; (pos = title.find(L'&', pos)) != wstring::npos; pos += 2)
            title.insert(pos, L"&");
        AppendMenuW(menu, MF_STRING | (m.root == m.recent[i] ? MF_CHECKED : 0), i + 1, title.c_str());
    }
    POINT pt{int(212 * scale), int(236 * scale)};
    ClientToScreen(win, &pt);
    auto id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN, pt.x, pt.y, 0, win, nullptr);
    DestroyMenu(menu);
    if (id > 0 && size_t(id) <= m.recent.size())
        pickRoot(m.recent[id - 1]);
}
static void choosePackages() {
    auto v = chooseFile(ModeFiles);
    if (v.empty())
        return;
    set<string> names;
    for (auto &f : v)
        names.insert(pathKey(f));
    Spans subset;
    for (size_t i = 0; i < m.inv->files.size(); i++) {
        auto &f = m.inv->files[i];
        if (names.count(pathKey(f.path)))
            subset.push_back({i, 0, f.size});
    }
    if (subset.empty() || subset.size() != names.size()) {
        status("Selecione somente pacotes compatíveis dentro da pasta analisada.", true);
        return;
    }
    m.mode = 1;
    m.clearPrep();
    m.selection = move(subset);
    m.ram = memory();
    m.replan();
    status("Apenas os pacotes selecionados serão preparados.");
}
static void unbind() {
    UnregisterHotKey(win, 71);
    UnregisterHotKey(win, 72);
    m.hot = false;
}
static void hotkeys() {
    if (m.hot) {
        unbind();
        status("Atalhos desligados.");
        return;
    }
    UINT mods = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
    if (!RegisterHotKey(win, 71, mods, VK_F7) || !RegisterHotKey(win, 72, mods, VK_F8)) {
        unbind();
        status("Atalhos ocupados por outro aplicativo. Use os botões da janela.", true);
        return;
    }
    m.hot = true;
    status("Ctrl + Alt + F7 prepara o jogo. Ctrl + Alt + F8 inicia ou para a medição.");
}
static void timerMark() {
    if (m.busy() || m.root.empty()) {
        status("Selecione o jogo e aguarde a análise.", true);
        return;
    }
    if (!m.measuring) {
        m.tick = Clock::now();
        m.measuring = true;
        status(m.groupB ? "Medindo B com preparo…" : "Medindo A sem preparo…");
    } else {
        double t = chrono::duration<double>(Clock::now() - m.tick).count();
        m.measuring = false;
        if (t < 0.05 || t >= 86400) {
            status("Intervalo inválido. Marca descartada.", true);
            return;
        }
        m.times.push_back({m.groupB, t, m.groupB ? m.res.sec : 0.});
        status(string(m.groupB ? "B" : "A") + " registrado em " + secs(t) +
               ". Para um novo teste frio, reinicie o PC.");
        save();
    }
    if (m.hot)
        MessageBeep(MB_OK);
}
static void openSettings(const wchar_t *uri) {
    auto v = (INT_PTR)ShellExecuteW(win, L"open", uri, nullptr, nullptr, SW_SHOWNORMAL);
    if (v <= 32)
        status("A tela não está disponível nesta edição do Windows.", true);
    else
        status("Configurações abertas. Você decide se quer alterar algo.");
}
static void doPrepare() {
    if (m.locked() || !beforeGame())
        return;
    m.ram = memory();
    m.replan();
    if (!m.cap) {
        status("RAM insuficiente para preparar sem ultrapassar a reserva.", true);
        return;
    }
    if (!m.plan.bytes) {
        status("Selecione uma pasta com pacotes compatíveis.", true);
        return;
    }
    start(Warming);
}
} // namespace aic
#include "machine.hpp"
#include "livewin.hpp"
#include "focuswin.hpp"
#include "systemwin.hpp"
namespace aic {
static bool videoAdmin = false;
static void action(int id) {
    if (exiting || modal || !can(id))
        return;
    if(id>=SysPanel&&id<=SysBack){sysctrl::action(id);redraw();return;}
    if(m.sys.admin)return;
    if(m.sys.locked()&&(id==BoostCpu||id==Scheme||id==RevertScheme||id==PcFocus)){
        status("Pare a sessão no painel Sistema antes de usar este ajuste.",true);return;
    }
    if(id==HomeAdvanced){m.advancedHome=!m.advancedHome;m.focus=m.hover=0;redraw();return;}
    if(id>=MapAuto&&id<=MapTest){
        if(id==MapAuto)fm::toggle();
        if(id==MapLog)fm::logs(m.autoMap.events,true);
        if(id==MapPin){m.autoMap.ram=!m.autoMap.ram;fm::releaseRam();}
        if(id==MapCSV)fm::save();
        if(id==MapTest)fm::testRam();
        redraw();return;
    }
    if(id==PcFocus){focusToggle();redraw();return;}
    if(id==TrainingDot){liveAction(TrainingDot);return;}
    if (id >= QuickGo && id <= QuickSize) {
        quickAction(id);
        redraw();
        return;
    }
    if (id == PcPanel) {
        readMachine();
        m.tab = PcPanel;
        m.focus = m.hover = 0;
        redraw();
        return;
    }
    if (id >= Processes && id <= LiveReport) {
        liveAction(id);
        return;
    }
    if (id == Scheme || id == RevertScheme) {
        if (m.live.boost) {
            status("Restaure a energia na aba No jogo primeiro.", true);
            return;
        }
    }
    if (id == Home || id == Live || id == Presets || id == Video || id == Network || id == Prep ||
        id == Session || id == Compare) {
        if (id == Presets)
            reloadSlots();
        if (id == Home && !m.busy()) {
            displayList();
            quickPreview();
        }
        if (id == Video)
            displayList();
        if (id == Network)
            m.hasGui = !guiPath().empty();
        m.tab = id;
        m.focus = 0;
        m.hover = 0;
        redraw();
        return;
    }
    if (id >= Tools && id <= ReportPC) {
        hostAction(id);
        redraw();
        return;
    }
    if (id >= SaveSlot && id < DiffSlot + 3) {
        hostAction(id);
        redraw();
        return;
    }
    if (id >= PickIni && id <= Effects) {
        videoAction(id);
        if (m.tab == Presets)
            reloadSlots();
        redraw();
        return;
    }
    if (id >= Limits && id < Limits + 5) {
        m.limit = id - Limits;
        m.clearPrep();
        m.ram = memory();
        m.replan();
        status("Teto calculado com a RAM disponível. A reserva de memória tem prioridade.");
        save();
        return;
    }
    if ((id == Pick || id == ModeFiles || id == ModeTrace || id == SelectExe || id == Refresh ||
         id == Profiles || id == Connect || id == Direct || id == Tunnel) &&
        !beforeGame())
        return;
    switch (id) {
    case Profiles:
        setProfile();
        break;
    case OpenGUI:
        controlVpn(0);
        break;
    case Connect:
        controlVpn(1);
        break;
    case Disconnect:
        controlVpn(-1);
        break;
    case Direct:
        start(ProbeA);
        break;
    case Tunnel:
        start(ProbeB);
        break;
    case DnsTest:
        start(DNSWork);
        break;
    case DnsView:
        showDns();
        break;
    case VpnHelp:
        alert(
            L"Meça A antes de conectar. Escolha um arquivo .ovpn confiável do seu provedor, do tipo TUN "
            L"com CA, certificado e chave incorporados, sem solicitação de senha. O cliente e o driver vêm "
            L"no pacote. O AIC não fornece servidor ou assinatura.\n\nAo clicar em Conectar, autorize o "
            L"Windows. O serviço de rede do AIC inicia sob demanda. Aguarde o adaptador receber um IP no "
            L"painel. Após a conexão, use Medir B. Para sair da VPN, clique em Desconectar na janela de "
            L"conexão.\n\nO teste usa o destino de diagnóstico do PB. A rota da partida pode ser outra.");
        break;
    case Pick:
        if (beforeGame())
            pickRoot(chooseDir());
        break;
    case Recent:
        recentMenu();
        break;
    case Refresh:
        pickRoot(m.root);
        break;
    case FastMapNPort: {
        if (!beforeGame()) break;
        auto ranges = nportPlan(*m.inv, m.root);
        if (ranges.size() != 33) {
            status("FastMap: pacotes NPort ausentes, ambiguos ou incompatíveis.", true);
            break;
        }
        m.mode = 3;
        m.selection = move(ranges);
        m.clearPrep();
        m.ram = memory();
        m.replan();
        if (!m.plan.bytes) status("FastMap: memória disponível insuficiente.", true);
        else status("FastMap NPort pronto. Clique em Ativar FastMap antes de abrir o PB.");
        break;
    }
    case ModeAuto:
        m.mode = 0;
        m.clearPrep();
        m.selection.clear();
        m.ram = memory();
        m.replan();
        status("Priorizando nomes de mapas na pasta analisada.");
        break;
    case ModeFiles:
        choosePackages();
        break;
    case ModeTrace:
    case LoadFps: {
        auto files = chooseFile(id);
        if (!files.empty())
            start(id == ModeTrace ? Parsing : Frames, files[0]);
        break;
    }
    case Run:
        doPrepare();
        break;
    case Cancel:
        m.progress->stop = true;
        status("Finalizando a leitura atual…");
        break;
    case ExportPlan:
        showPlan();
        break;
    case Hot:
        hotkeys();
        break;
    case GameMode:
        openSettings(L"ms-settings:gaming-gamemode");
        break;
    case Gpu:
        openSettings(L"ms-settings:display-advancedgraphics");
        break;
    case Power:
        openSettings(L"ms-settings:powersleep");
        break;
    case SelectExe: {
        auto files = chooseFile(id);
        if (files.empty())
            break;
        auto f = files.front();
        error_code ec;
        if (!below(m.root, f) || !ordinary(f) || low(f.extension().u8string()) != ".exe" ||
            !fs::is_regular_file(f, ec)) {
            status("Escolha o .exe do jogo que fica dentro da pasta do perfil.", true);
            break;
        }
        m.exe = f;
        if (knownPB(f.filename().u8string()))
            status("A aba No jogo identifica o PB sem precisar mudar a prioridade.", true);
        else
            status("Executável selecionado. Use prioridade somente se o jogo permitir.");
        save();
        break;
    }
    case BoostCpu:
        if (m.priority || m.waiting)
            stopPriority();
        else if (isLauncher(m.exe.filename().u8string()) || low(m.exe.filename().u8string()) == "cb.exe") {
            status("Este processo não é o cliente. Confira a aba No jogo.", true);
        } else {
            m.waiting = true;
            until = Clock::now() + chrono::minutes(10);
            status("Aguardando o executável selecionado por até 10 minutos.");
            pollPriority();
        }
        break;
    case TestA:
        m.groupB = false;
        status("Grupo A. O cache do Windows pode conter dados de uma leitura anterior.");
        break;
    case TestB:
        m.groupB = true;
        status("Grupo B. O tempo de preparo será registrado em separado.");
        break;
    case Time:
        timerMark();
        break;
    case Discard:
        m.measuring = false;
        status("Medição descartada.");
        break;
    case Reset:
        if (alert(L"Apagar as marcas deste perfil e começar outra série? Exporte o CSV se quiser guardar "
                  L"as marcas.",
                  MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
            m.times.clear();
            status("Série reiniciada.");
            save();
        }
        break;
    case ExportTime:
        exportTimes();
        break;
    case Check: {
        ostringstream log;
        bool ok = false;
        try {
            ok = selftest(log);
        } catch (...) {
            log << "Falha na pasta temporária.";
        }
        alert(testReport(log.str(), ok), MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
        status(ok ? "Autoteste do motor concluído. Não mede o desempenho do jogo."
                  : "Falha no autoteste. Verifique a pasta temporária e as permissões.",
               !ok);
        break;
    }
    case About:
        alert(L"AIC Boost   •   0.7.3   /   Windows x64\n\n"
              L"FastMap Auto observa as aberturas de pacotes e tenta antecipar texturas. Autorize o observador antes de abrir o PB. Mapa e fase são estimativas. O ponto verde é independente.\n\n"
              L"1. Feche o PB e o launcher. Confira a pasta, a resolução e o mapa em Início. Clique em "
              L"Acelerar e aguarde. Desfazer ajuste de vídeo recupera as opções alteradas.\n\n"
              L"2. Foco no PB reduz a prioridade do AIC, Busca, Widgets e Vincular ao Celular enquanto o jogo "
              L"está em primeiro plano. Volta ao normal ao sair ou trocar de janela. O ponto verde fica no centro da janela do jogo quando o painel de FPS está visível.\n\n"
              L"3. Em Outras ferramentas, No jogo permite ativar a detecção. Ctrl + Shift + F8 abre o menu. "
              L"Ctrl + Shift + F9 oculta o painel. Use apenas onde permitido.\n\n"
              L"4. No PB, use um cronômetro externo. Em outros jogos, só use os atalhos e o teste A/B se o "
              L"uso simultâneo for permitido.\n\n"
              L"O CSV de leituras é do Process Monitor. O CSV de FPS é do PresentMon. Ambos são opcionais. "
              L"Confira o guia para os formatos.\n\n"
              L"Use a prioridade apenas se o jogo permitir. Nenhuma opção garante mais FPS ou menor "
              L"latência. Os perfis ficam em %LOCALAPPDATA%\\AIC\\Boost.");
        break;
    }
    redraw();
}
static void fit(UINT dpi) {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi);
    auto r = mi.rcWork;
    int sw = r.right - r.left, sh = r.bottom - r.top;
    float s = min({dpi / 96.f, (sw - 24.f) / W, (sh - 68.f) / H});
    s = max(s, .45f);
    RECT a{0, 0, LONG(W * s), LONG(H * s)};
    AdjustWindowRectEx(&a, DWORD(GetWindowLongPtrW(win, GWL_STYLE)), FALSE, 0);
    int w = a.right - a.left, h = a.bottom - a.top;
    SetWindowPos(win, nullptr, r.left + (sw - w) / 2, r.top + (sh - h) / 2, w, h,
                 SWP_NOACTIVATE | SWP_NOZORDER);
}
static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        if (win) {
            paint();
            return 0;
        }
        break;
    case WM_DISPLAYCHANGE:
        showOverlay();
        displayList();
        redraw();
        return 0;
    case WM_DPICHANGED:
        if (win) {
            fit(HIWORD(wp));
            return 0;
        }
        break;
    case WM_MOUSEMOVE: {
        int id = hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (m.hover != id) {
            m.hover = id;
            redraw();
        }
        TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        m.hover = 0;
        redraw();
        return 0;
    case WM_LBUTTONDOWN:
        m.focus = 0;
        m.pressed = hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        SetCapture(h);
        redraw();
        return 0;
    case WM_LBUTTONUP: {
        int id = hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        int prev = m.pressed;
        m.pressed = 0;
        ReleaseCapture();
        if (prev && id == prev)
            action(id);
        redraw();
        return 0;
    }
    case WM_CAPTURECHANGED:
        m.pressed = 0;
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_TAB && !m.hits.empty()) {
            int n = int(m.hits.size()), k = -1;
            for (int i = 0; i < n; i++)
                if (m.hits[i].id == m.focus)
                    k = i;
            int step = (GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1;
            if (k < 0 && step < 0)
                k = 0;
            m.focus = m.hits[(n + k + step) % n].id;
            redraw();
            return 0;
        }
        if ((wp == VK_RETURN || wp == VK_SPACE) && !(lp & (1L << 30))) {
            action(m.focus);
            return 0;
        }
        if (wp == VK_F1) {
            action(About);
            return 0;
        }
        if (wp == VK_ESCAPE) {
            if (m.busy())
                m.progress->stop = true;
            else if (m.measuring)
                action(Discard);
            return 0;
        }
        break;
    case fm::watchMsg:case fm::signalMsg:
        if(!m.sys.admin&&!videoAdmin&&!exiting)fm::receive(msg,wp,lp);
        return 0;
    case WM_WTSSESSION_CHANGE:
        if(wp==WTS_SESSION_LOCK||wp==WTS_CONSOLE_DISCONNECT){fm::paused=true;if(m.autoMap.enabled)fm::idle();}
        if(wp==WTS_SESSION_UNLOCK||wp==WTS_CONSOLE_CONNECT)fm::paused=false;
        return 0;
    case frameMessage:
        if (!m.sys.admin&&!exiting && !videoAdmin)
            onFrame(wp, lp);
        return 0;
    case WM_HOTKEY:
        if(m.sys.admin)return 0;
        if (wp >= 81 && wp <= 86) {
            panelShortcut(wp);
            return 0;
        }
        if (!modal && !exiting && m.hot) {
            if (wp == 71)
                doPrepare();
            if (wp == 72)
                timerMark();
        }
        return 0;
    case WM_TIMER:
        if(wp==8&&!videoAdmin&&!exiting){
            sysctrl::tick();if(!m.sys.admin)fm::tick();
            return 0;
        }
        if(m.sys.admin)return 0;
        if (!videoAdmin && !exiting) {
            if (wp == 3) {
                try {
                    focusTick();
                    scanGames();
                    stepRoute();
                } catch (...) {
                    releaseFocus();
                    m.live.scanError = true;
                }
                return 0;
            }
            if (wp == 2) {
                if(m.focusInGame && foregroundPid()!=m.focusPid)releaseFocus();
                finishProbe(false);
                showOverlay();
            }
        }
        if (wp == 1) {
            if (!videoAdmin && m.tab == Home && !modal && !m.busy()) {
                string reason;
                if (m.quick.blocked == gameClosed(&reason) || reason != m.quick.blocker) {
                    m.quick.done=false;
                    if(reason.empty() && m.quick.root.empty())m.quick.root=defaultGame();
                    displayList();
                    quickPreview();
                    if(m.advancedHome && !m.autoMap.enabled)status(m.quick.blocked ? "Aguarde o fechamento do jogo e do launcher." :
                        "Tudo pronto para aplicar. Confira o vídeo e o mapa.");
                }
            }
            if ((m.job == Warming || m.job == Scanning || m.job == QuickWarm) && !gameClosed()) {
                m.progress->stop = true;
            }
            if (!exiting && !modal)
                pollPriority();
            if(m.focusInGame && m.tab==Home && !m.busy())return 0;
            machineTick();
            m.vpnPanel = vpnWindow() != nullptr;
            auto prev = m.ram;
            m.ram = memory();
            if (!m.busy() && !m.finished && m.cap / MiB != budget(m.ram, caps[m.limit]) / MiB)
                m.replan();
            if (!IsIconic(h) &&
                (prev.free / MiB != m.ram.free / MiB || m.busy() || m.tab == Home || m.tab == PcPanel || m.tab == Network))
                redraw();
        } else if (wp == 2 && !IsIconic(h) && (m.busy() || (m.measuring && m.tab == Compare)))
            redraw();
        return 0;
    case Completed:
        if(!m.sys.admin&&m.busy()&&result)complete();
        return 0;
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION:
        if (wp) {
            sysctrl::stop();fm::off();if(m.sys.admin)return 0;
            exiting = true;
            releaseFocus();stopPanel();
            stopPriority(true);
        }
        return 0;
    case WM_CLOSE:
        if (modal)
            return 0;
        sysctrl::stop();
        if(m.sys.pending&&alert(L"Não foi possível confirmar a restauração. Sair mesmo assim?",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return 0;
        if(m.sys.admin){exiting=true;DestroyWindow(h);return 0;}
        fm::off();
        unbind();
        stopPriority();
        if (m.priority && alert(L"O Windows não confirmou a restauração da prioridade. Sair mesmo assim? A "
                                L"prioridade termina com o jogo.",
                                MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
            return 0;
        exiting = true;
        releaseFocus();stopPanel();
        stopPriority(true);
        if (m.busy()) {
            m.progress->stop = true;
            status("Encerrando…");
            return 0;
        }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        WTSUnRegisterSessionNotification(h);sysctrl::stop();fm::off();
        if(m.sys.admin){PostQuitMessage(0);return 0;}
        if (!exiting) {
            exiting = true;
            releaseFocus();stopPanel();
        }
        unbind();
        stopPriority(true);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static int run(HINSTANCE instance, int cmd) {
    if(!m.sys.admin)stateDir = localDir();
    m.ram = memory();
    m.replan();
    try {
        if(!m.sys.admin)readState();
    } catch (...) {
        profiles.clear();
        m.recent.clear();
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = m.sys.admin?fm::panel:videoAdmin ? L"AIC_Boost_05_Admin" : L"AIC_Boost_05";
    if (!RegisterClassW(&wc))
        return 2;
    win = CreateWindowExW(0, wc.lpszClassName, L"AIC Boost",
                          WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT,
                          CW_USEDEFAULT, W, H, nullptr, nullptr, instance, nullptr);
    if (!win)
        return 3;
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(win, 20, &darkMode, sizeof(darkMode));
    fit(GetDpiForWindow(win));
    if(!videoAdmin){
        if(!SetTimer(win,8,250,nullptr)){DestroyWindow(win);return 7;}
        WTSRegisterSessionNotification(win,NOTIFY_FOR_THIS_SESSION);
    }
    if(m.sys.admin){
        m.tab=SysPanel;m.msg="Administrador · só os controles desta janela usam elevação.";
        SetWindowTextW(win,L"AIC Boost   /   Sistema   /   Administrador");
        ShowWindow(win,cmd);UpdateWindow(win);
        MSG event{};
        while(GetMessageW(&event,nullptr,0,0)>0){TranslateMessage(&event);DispatchMessageW(&event);}
        return 0;
    }
    readMachine();
    machineTick();
    m.vpnPanel = vpnWindow() != nullptr;
    if (videoAdmin) {
        m.videoOnly = true;
        m.tab = Video;
        m.msg = "Acesso a pasta protegida. Feche esta janela ao concluir.";
        SetWindowTextW(win, L"AIC Boost   /   Configuração de vídeo");
    }
    if (!videoAdmin) {
        displayList();
        if(gameClosed())m.quick.root = defaultGame();
        quickPreview(true);
        m.live.enabled=false;
        m.live.overlay=false;
        initHudSettings();
        installHud(instance);
        recoverTemporary();sysctrl::recover();
        try {
            scanGames();
        } catch (...) {
            m.live.scanError = true;
        }
    }
    ShowWindow(win, cmd);
    if (videoAdmin)
        videoAction(PickIni);
    UpdateWindow(win);
    if (!videoAdmin)
        SetTimer(win, 3, 1250, nullptr);
    SetTimer(win, 1, 1600, nullptr);
    SetTimer(win, 2, 150, nullptr);
    m.hasGui = !guiPath().empty();
    redraw();
    MSG event{};
    while (GetMessageW(&event, nullptr, 0, 0) > 0) {
        TranslateMessage(&event);
        DispatchMessageW(&event);
    }
    if (worker.joinable()) {
        m.progress->stop = true;
        worker.join();
    }
    return 0;
}
} // namespace aic
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int cmd) {
    using namespace aic;
    SetDllDirectoryW(L"");
    if (!wcscmp(args, L"--teste-d3d9"))
        return directTest(instance);
    if (wcsncmp(args, L"--fps ", 6) == 0)
        return framesMain(args);
    if (wcscmp(args, L"--autoteste") == 0) {
        ostringstream s;
        bool ok = false;
        try {
            ok = selftest(s);
        } catch (...) {
            s << "Falha na pasta temporária.";
        }
        MessageBoxW(nullptr, testReport(s.str(), ok).c_str(), L"AIC Boost • Autoteste",
                    MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
        return ok ? 0 : 1;
    }
    if(wcsncmp(args,L"--fastmap ",10)==0){
        try{return fm::parentOK(args+10)?fm::observe():ERROR_ACCESS_DENIED;}catch(...){return 1;}
    }
    if(wcsncmp(args,L"--sistema ",10)==0){
        if(!fm::parentOK(args+10))return 6;
        m.sys.admin=true;
    }
    videoAdmin = wcscmp(args, L"--video") == 0;
    HANDLE guard = CreateMutexW(nullptr, TRUE,
                                m.sys.admin?L"Local\\AIC_Boost_071_Admin":videoAdmin ? L"Local\\AIC_Boost_05_Video" : L"Local\\AIC_Boost_05_Window");
    if (!guard || GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(m.sys.admin?fm::panel:videoAdmin ? L"AIC_Boost_05_Admin" : L"AIC_Boost_05", nullptr);
        if (other) {
            ShowWindow(other, SW_RESTORE);
            SetForegroundWindow(other);
        }
        if (guard)
            CloseHandle(guard);
        return 0;
    }
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    gp::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (gp::GdiplusStartup(&token, &input, nullptr) != gp::Ok)
        return 4;
    int rc = run(instance, cmd);
    gp::GdiplusShutdown(token);
    if (SUCCEEDED(com))
        CoUninitialize();
    ReleaseMutex(guard);
    CloseHandle(guard);
    return rc;
}
