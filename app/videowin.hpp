#pragma once
namespace aic {
static DisplayMode displayMode(const DEVMODEW &d) {
    return {int(d.dmPelsWidth), int(d.dmPelsHeight), int(d.dmDisplayFrequency)};
}
static bool supportedMode(const DEVMODEW &d) {
    return d.dmBitsPerPel >= 24 && !(d.dmDisplayFlags & DM_INTERLACED) && displayMode(d).valid();
}
static void displayList() {
    auto &v = m.video;
    DEVMODEW d{};
    d.dmSize = sizeof(d);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d)) {
        v.modes.clear();
        v.desk = {};
        return;
    }
    v.desk = displayMode(d);
    auto orientation = d.dmDisplayOrientation;
    set<DisplayMode> modes;
    for (DWORD i = 0; i < 4096; i++) {
        d = {};
        d.dmSize = sizeof(d);
        if (!EnumDisplaySettingsW(nullptr, i, &d))
            break;
        if (supportedMode(d) && d.dmDisplayOrientation == orientation)
            modes.insert(displayMode(d));
    }
    v.modes.assign(modes.begin(), modes.end());
    if (!v.loaded())
        v.target = v.desk;
}
static bool checkVideoMode(DisplayMode want) {
    for (DWORD i = 0; i < 4096; i++) {
        DEVMODEW d{};
        d.dmSize = sizeof(d);
        if (!EnumDisplaySettingsW(nullptr, i, &d))
            break;
        if (supportedMode(d) && displayMode(d) == want &&
            ChangeDisplaySettingsExW(nullptr, &d, nullptr, CDS_TEST, nullptr) == DISP_CHANGE_SUCCESSFUL)
            return true;
    }
    return false;
}
static int menuAt(const vector<string> &options, int x, int y) {
    if (options.empty())
        return -1;
    ModalGuard guard;
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return -1;
    for (size_t i = 0; i < options.size(); ++i)
        AppendMenuW(menu, MF_STRING, i + 1, wide(options[i]).c_str());
    POINT pt{int(x * scale), int(y * scale)};
    ClientToScreen(win, &pt);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN, pt.x, pt.y, 0, win, nullptr);
    DestroyMenu(menu);
    return id > 0 && size_t(id) <= options.size() ? id - 1 : -1;
}
static string readIniBytes(const Path &f) {
    error_code ec;
    auto n = fs::file_size(f, ec);
    if (ec || !n || n > MiB || !ordinary(f))
        throw runtime_error("Não consigo ler esse arquivo local.");
    ifstream s(f, ios::binary);
    string bytes(size_t(n), ' ');
    if (!s.read(bytes.data(), bytes.size()) || s.peek() != EOF)
        throw runtime_error("O arquivo mudou. Selecione de novo.");
    return bytes;
}
static void checkPath(const Path &f) {
    error_code ec;
    if (!f.is_absolute() || f.root_name().native().size() != 2 ||
        f.native().find(L':', 2) != wstring::npos || f.lexically_normal() != f ||
        low(f.filename().u8string()) != "env_settings.ini" ||
        low(f.parent_path().filename().u8string()) != "envset" || !validRoot(f.parent_path()) ||
        !ordinary(f) || !fs::is_regular_file(f, ec) || fs::hard_link_count(f, ec) != 1 || ec)
        throw runtime_error("Selecione o arquivo original EnvSet\\env_settings.ini em uma pasta local.");
}
static void writeLocal(const Path &, const string &);
static Path suggestedIni() {
    vector<Path> choices;
    if (!stateDir.empty() && validRoot(stateDir))
        try {
            auto saved = readIniBytes(stateDir / L"Ultimo-video.txt");
            if (saved.size() < 32768 && saved.find_first_of("\r\n") == string::npos &&
                saved.find(char(0)) == string::npos)
                choices.push_back(Path(wide(saved)));
        } catch (...) {
        }
    vector<Path> base;
    if (!m.root.empty())
        base.push_back(m.root);
    for (auto &d : m.recent)
        base.push_back(d);
    for (auto &d : {specialDir(FOLDERID_ProgramFilesX64), specialDir(FOLDERID_ProgramFilesX86),
                    specialDir(FOLDERID_Windows).root_path()}) {
        if (d.empty())
            continue;
        for (auto name : {L"PointBlank", L"Point Blank", L"Zepetto/PointBlank", L"Zepetto/Point Blank",
                          L"ONGAME/PointBlank", L"Games/PointBlank"})
            base.push_back(d / name);
    }
    for (auto &d : base)
        choices.push_back(d / L"EnvSet" / L"env_settings.ini");
    for (auto file : choices)
        try {
            file.make_preferred();
            auto path = file.native();
            if (!file.is_absolute() || file.root_name().native().size() != 2 ||
                path.find(L':', 2) != wstring::npos || file.lexically_normal() != file)
                continue;
            checkPath(file);
            return file;
        } catch (...) {
        }
    return {};
}
static void selectIni() {
    if (!beforeGame())
        return;
    ModalGuard guard;
    vector<wchar_t> file(32768, 0);
    OPENFILENAMEW op{};
    op.lStructSize = sizeof(op);
    op.hwndOwner = win;
    op.lpstrFile = file.data();
    op.nMaxFile = DWORD(file.size());
    op.lpstrFilter = L"Preferências de vídeo do PB\0env_settings.ini\0";
    op.lpstrTitle = L"Point Blank   /   EnvSet   /   env_settings.ini";
    Path start;
    if (!m.video.path.empty())
        start = m.video.path.parent_path();
    else if (!m.root.empty())
        start = m.root / L"EnvSet";
    if (!start.empty())
        op.lpstrInitialDir = start.c_str();
    op.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    Path f;
    if (!m.video.loaded()) {
        auto last = suggestedIni();
        if (!last.empty()) {
            auto answer = alert(L"Abrir este arquivo de vídeo do Point Blank?\n\n" + last.wstring() +
                                    L"\n\nEscolha Não para localizar outra instalação.",
                                MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDCANCEL)
                return;
            if (answer == IDYES)
                f = last;
        }
    }
    if (f.empty()) {
        if (!GetOpenFileNameW(&op))
            return;
        f = file.data();
    }
    if (!beforeGame())
        return;
    checkPath(f);
    Settings s;
    s.parse(readIniBytes(f));
    m.video.cfg = move(s);
    m.video.path = f;
    if (!stateDir.empty())
        try {
            writeLocal(stateDir / L"Ultimo-video.txt", f.u8string());
        } catch (...) {
        }
    displayList();
    m.video.reset();
    status("Preferências carregadas. Confira o resumo antes de aplicar.");
}
static Path videoRoot() {
    if (stateDir.empty())
        throw runtime_error("A pasta de backup não está disponível.");
    auto dir = stateDir / L"Video";
    error_code ec;
    fs::create_directories(dir, ec);
    if (ec || !validRoot(dir))
        throw runtime_error("Não foi possível preparar a pasta de backup.");
    return dir;
}
static bool newFile(const Path &path, const string &data) {
    HANDLE f =
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD n = 0;
    bool ok = WriteFile(f, data.data(), DWORD(data.size()), &n, nullptr) && n == data.size() &&
              FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok)
        DeleteFileW(path.c_str());
    return ok;
}
static Path recentVideoBackup(const Path &target) {
    auto root = videoRoot();
    error_code ec;
    vector<Path> all;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        if (ordinary(it->path()) && it->is_directory(ec) &&
            it->path().filename().native().rfind(L"PB-", 0) == 0)
            all.push_back(it->path());
    }
    sort(all.rbegin(), all.rend());
    for (const auto &d : all) {
        if (!fs::exists(d / L"complete.txt", ec) || fs::exists(d / L"restored.txt", ec))
            continue;
        if (readIniBytes(d / L"location.txt") == pathKey(target))
            return d;
    }
    throw runtime_error("Nenhum ajuste anterior do AIC para este arquivo.");
}
static void commitVideo(bool restore, const Settings *fromSlot = nullptr, bool quick = false, bool *committed = nullptr) {
    if (!beforeGame())
        return;
    auto &v = m.video;
    if (!v.loaded())
        return;
    auto f = v.path;
    checkPath(f);
    Settings current;
    current.parse(readIniBytes(f));
    Values patch;
    Path backup;
    if (restore) {
        backup = recentVideoBackup(f);
        if (quick && !ordinary(backup / L"quick.txt"))
            throw runtime_error("O ajuste mais recente foi feito na aba Vídeo. Restaure por lá.");
        Settings old, after;
        old.parse(readIniBytes(backup / L"original.ini"));
        after.parse(readIniBytes(backup / L"applied.ini"));
        patch = undoPatch(old, after, current);
    } else {
        if (current.raw != v.cfg.raw)
            throw runtime_error("O arquivo mudou. Reabra o INI antes de salvar.");
        if (fromSlot) {
            displayList();
            patch = slotChanges(current, *fromSlot, v.modes);
            if ((patch.count("screenwidth") || patch.count("screenheight") || patch.count("refreshrate")) &&
                !checkVideoMode(fromSlot->video()))
                throw runtime_error("O driver não confirmou o modo salvo.");
        } else {
            if (v.changeMode && !checkVideoMode(v.target))
                throw runtime_error("O driver não confirmou o modo. Nenhuma mudança aplicada.");
            patch = stagedGraphics(v);
        }
    }
    auto proposal = current.edit(patch, restore || fromSlot);
    if (proposal == current.raw) {
        if (restore) {
            if (!newFile(backup / L"restored.txt", "unchanged"))
                throw runtime_error("Os valores já coincidem. Histórico indisponível.");
            v.cfg = move(current);
            v.reset();
        }
        status("Os valores já coincidem. Nenhum arquivo foi alterado.");
        return;
    }
    Settings checked;
    checked.parse(proposal);
    if (quick && restore && !(checked.video() == current.video()) && !checkVideoMode(checked.video()))
        throw runtime_error("O monitor não aceita a resolução anterior. Confira a aba Vídeo.");
    wstring note =
        restore ? L"Restaurar os campos abaixo?" : L"Aplicar ao INI do Point Blank com o jogo fechado?";
    note += L"\n\n" + f.wstring() + L"\n";
    for (auto &it : patch) {
        if (checked.get(it.first) != it.second)
            throw runtime_error("Validação do INI falhou.");
        note +=
            L"\n" + wide(it.first) + L"    " + wide(current.get(it.first)) + L"   →   " + wide(it.second);
    }
    if (!restore && checked.number("fpsval") > 200)
        note += L"\n\nAcima de 200 FPS é uma solicitação experimental. O PB pode limitar, ignorar ou "
                L"reverter esse valor. Use apenas opções permitidas.";
    if (!restore && !fromSlot && v.fps)
        note += L"\nO modo FPSType é preservado. Use Personalizada no menu do jogo antes de fechar o PB.";
    note += L"\n\nCópia local antes da gravação. O modo de vídeo do Windows não será trocado.";
    if ((!quick && alert(note, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) || !beforeGame())
        return;
    auto root = videoRoot();
    FILETIME t{};
    GetSystemTimeAsFileTime(&t);
    U stamp = (U(t.dwHighDateTime) << 32) | t.dwLowDateTime;
    auto dir = root / (wstring(restore ? L"Undo-" : L"PB-") + to_wstring(stamp));
    error_code ec;
    if (!fs::create_directory(dir, ec) || !newFile(dir / L"original.ini", current.raw) ||
        (quick && !restore && !newFile(dir / L"quick.txt", "1")) ||
        !newFile(dir / L"applied.ini", proposal) || !newFile(dir / L"location.txt", pathKey(f)) ||
        readIniBytes(dir / L"original.ini") != current.raw ||
        readIniBytes(dir / L"applied.ini") != proposal)
        throw runtime_error("Falha ao verificar o backup. Nenhum ajuste aplicado.");
    auto tmp = f.parent_path() / (L"AICBoost-" + to_wstring(stamp) + L".tmp");
    if (!newFile(tmp, proposal))
        throw runtime_error("Sem gravação. Use Início, Ferramentas, Acesso a pasta protegida.");
    struct CleanTemp {
        Path p;
        ~CleanTemp() {
            if (!p.empty())
                DeleteFileW(p.c_str());
        }
    } temp{tmp};
    checkPath(f);
    if (readIniBytes(tmp) != proposal || readIniBytes(f) != current.raw || !gameClosed())
        throw runtime_error("O jogo abriu ou o INI mudou. Operação cancelada.");
    if (!ReplaceFileW(f.c_str(), tmp.c_str(), nullptr, 0, nullptr, nullptr))
        throw runtime_error("O Windows recusou a troca. Verifique o arquivo e a cópia em Backups.");
    temp.p.clear();
    if (readIniBytes(f) != proposal)
        throw runtime_error("O resultado mudou no disco. Confira o backup original.");
    v.cfg = move(checked);
    v.reset();
    if (!newFile(dir / L"complete.txt", "ok") || (restore && !newFile(backup / L"restored.txt", "ok"))) {
        status("INI salvo, mas o histórico não foi concluído. Confira Backups.", true);
        return;
    }
    if (committed) *committed = true;
    status(restore ? "Ajustes restaurados. Use o launcher oficial para abrir o PB."
                   : "Preferências salvas. Confira o resultado no menu do jogo.");
}
static void videoAction(int id) {
    auto &v = m.video;
    try {
        if (id == PickIni) {
            selectIni();
            return;
        }
        if (id == VideoSave || id == VideoUndo) {
            commitVideo(id == VideoUndo);
            return;
        }
        if (id == Backups) {
            if ((INT_PTR)ShellExecuteW(win, L"open", videoRoot().c_str(), nullptr, nullptr,
                                       SW_SHOWNORMAL) <= 32)
                status("Pasta de backup indisponível.", true);
            return;
        }
        if (id == ScreenWindows) {
            ShellExecuteW(win, L"open", L"ms-settings:display-advanced", nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        if (id == CheckConfig) {
            if (!beforeGame() || !v.loaded())
                return;
            checkPath(v.path);
            Settings applied, now;
            now.parse(readIniBytes(v.path));
            auto folder = recentVideoBackup(v.path);
            applied.parse(readIniBytes(folder / L"applied.ini"));
            auto changes = settingsChanged(applied, now);
            wstring report =
                changes.empty()
                    ? L"As opções de vídeo conferidas continuam iguais às da última gravação do AIC."
                    : L"Diferenças entre a última gravação do AIC e o arquivo de agora";
            for (const auto &k : changes) {
                auto fmt = [](string value) -> wstring {
                    if (value.empty())
                        return L"ausente";
                    return wide(value);
                };
                report += L"\n" + wide(k) + L"    " + fmt(applied.get(k)) + L"   →   " + fmt(now.get(k));
            }
            report += L"\n\nA comparação lê o arquivo em disco. Só o contador do jogo pode confirmar os "
                      L"FPS reais. Se houve alterações, reabra o INI para atualizar o painel.";
            alert(report);
            return;
        }
        if (id == GuideFPS) {
            displayList();
            auto rates = modesFor(v.modes, v.desk.width, v.desk.height);
            wstring info = L"Tela principal no Windows    /    " + wide(v.desk.label());
            if (!rates.empty() && rates.back().hz > v.desk.hz)
                info += L"\nO driver lista até " + to_wstring(rates.back().hz) +
                        L" Hz nesta resolução. Confira a frequência de fábrica antes de mudar.";
            info += L"\n\n" + wide(monitorTip(v.desk.hz)) +
                    L" A orientação para o PB é desligar a sincronização vertical. Se a imagem rasgar, "
                    L"reavalie o ajuste.\n\nO modo Padrão ou Personalizada deve ser escolhido no próprio "
                    L"jogo com o AIC fechado.";
            bool fpsOk = v.loaded() && v.desk.hz >= 20 && v.desk.hz < 200 && decimal(v.cfg.get("fpsval"));
            bool syncOk = v.loaded() && !booleanValue(v.cfg.get("vsync"), false).empty();
            if (!fpsOk && !syncOk) {
                alert(info);
                return;
            }
            info += L"\n\nSelecionar no painel os campos compatíveis?";
            if (fpsOk)
                info += L"\n• Meta de 200 FPS";
            if (syncOk)
                info += L"\n• VSync desativado";
            if (!fpsOk)
                info += L"\n• Manter o valor de FPS do arquivo";
            info += L"\nNada será gravado agora.";
            if (alert(info, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
                v.fps = fpsOk ? 200 : 0;
                if (syncOk)
                    v.vs = 0;
                status("Sugestão selecionada. Confira o modo de FPS no menu do PB com o AIC fechado.");
            }
            return;
        }
        if (id == VideoHelp) {
            alert(
                L"Resolução e Hz são modos do monitor principal informados pelo Windows. Aplicar grava "
                L"apenas preferências reconhecidas do PB. Se o jogo não oferecer o modo, ele pode voltar "
                L"ao anterior.\n\nPara reduzir limites de FPS, confira Máx. FPS no próprio PB, a "
                L"sincronização vertical e o limite do driver da GPU. A Zepetto BR recomenda Personalizada "
                L"em 200 para monitores abaixo de 200 Hz e Padrão acima de 200 Hz. Não há confirmação de "
                L"um código numérico universal para FPS ilimitado.\n\nO perfil leve desliga somente opções "
                L"visuais presentes e compatíveis. Revise a lista antes de confirmar. O arquivo deve estar "
                L"em EnvSet. Se o INI não for compatível, use o menu do jogo.");
            return;
        }
        if (id == Effects) {
            auto changes = stagedGraphics(v);
            vector<string> opts, keys;
            for (auto &kv : visualEffects()) {
                auto old = v.cfg.get(kv.first);
                if (booleanValue(old, false).empty())
                    continue;
                auto value = changes.count(kv.first) ? changes.at(kv.first) : old;
                bool on = value == booleanValue(old, true);
                opts.push_back(kv.second + "    /    " + (on ? "Desativar" : "Ativar"));
                keys.push_back(kv.first);
            }
            if (keys.empty())
                throw runtime_error("Não encontrei opções de efeitos compatíveis.");
            opts.push_back("Limpar escolhas individuais");
            int pick = menuAt(opts, 640, 441);
            if (pick < 0)
                return;
            if (size_t(pick) == keys.size())
                v.manual.clear();
            else {
                auto k = keys[pick];
                auto old = v.cfg.get(k);
                auto now = changes.count(k) ? changes.at(k) : old;
                v.manual[k] = now != booleanValue(old, true);
            }
            status("Escolhas individuais têm prioridade sobre o perfil leve. Confira antes de salvar.");
            return;
        }
        if (id == VideoReset) {
            v.reset();
            status("Seleção descartada. Nada gravado.");
            return;
        }
        if (id == SelectSize || id == SelectHz) {
            displayList();
            auto opts =
                id == SelectSize ? sizesFor(v.modes) : modesFor(v.modes, v.target.width, v.target.height);
            vector<string> names;
            for (auto &o : opts)
                names.push_back(id == SelectSize
                                    ? o.size() + "    " + aspect(o) + "    até " + to_string(o.hz) + " Hz"
                                    : to_string(o.hz) + " Hz");
            if (opts.empty()) {
                status("Escolha primeiro uma resolução oferecida pelo monitor principal.", true);
                return;
            }
            int index = menuAt(names, id == SelectSize ? 50 : 336, 326);
            if (index < 0)
                return;
            v.target = opts.at(index);
            v.changeMode = true;
        } else if (id == MaxHz) {
            auto opts = modesFor(v.modes, v.target.width, v.target.height);
            if (opts.empty()) {
                status("Resolução indisponível. Escolha outra para ver a maior taxa.", true);
                return;
            }
            v.target = opts.back();
            v.changeMode = true;
        } else if (id == FpsChoice) {
            const vector<int> rates = {0,   60,  75,  90,  100, 120, 144, 165, 180,
                                       200, 240, 250, 300, 360, 500, 777, 999, 1500};
            vector<string> names;
            for (int rate : rates)
                names.push_back(!rate ? "Manter valor do jogo"
                                      : to_string(rate) + " FPS" + (rate > 200 ? "    experimental" : ""));
            int index = menuAt(names, 50, 424);
            if (index < 0)
                return;
            v.fps = rates.at(index);
        } else if (id == VsyncChoice) {
            int index = menuAt({"Manter", "Desativar", "Ativar"}, 336, 424);
            if (index < 0)
                return;
            v.vs = index - 1;
        } else if (id == Light) {
            v.light = !v.light;
        }
        status(v.fps > 200 ? "Meta experimental. O PB pode ignorar valores acima de 200."
                           : "Seleção pendente. Revise os valores antes de gravar.",
               v.fps > 200);
    } catch (const std::exception &e) {
        status(e.what(), true);
    }
}
} // namespace aic
