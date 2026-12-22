#pragma once
#include "engine.hpp"
#include <stdexcept>
namespace aic {
struct DisplayMode {
    int width = 0, height = 0, hz = 0;
    bool operator==(const DisplayMode &v) const {
        return width == v.width && height == v.height && hz == v.hz;
    }
    bool operator<(const DisplayMode &v) const {
        return tie(width, height, hz) < tie(v.width, v.height, v.hz);
    }
    bool valid() const { return width >= 640 && height >= 480 && hz >= 20 && hz <= 1500; }
    string size() const { return to_string(width) + " × " + to_string(height); }
    string label() const { return valid() ? size() + "   /   " + to_string(hz) + " Hz" : "Não detectado"; }
};
inline string aspect(DisplayMode d) {
    if (!d.valid())
        return "";
    double r = double(d.width) / d.height;
    for (auto e : vector<pair<double, string>>{
             {4. / 3, "4:3"}, {16. / 9, "16:9"}, {1.6, "16:10"}, {1.25, "5:4"}, {21. / 9, "21:9"}})
        if (fabs(r - e.first) < .021)
            return e.second;
    return "";
}
inline vector<DisplayMode> modesFor(const vector<DisplayMode> &v, int width, int height) {
    set<DisplayMode> out;
    for (auto d : v)
        if (d.valid() && d.width == width && d.height == height)
            out.insert(d);
    return {out.begin(), out.end()};
}
inline vector<DisplayMode> sizesFor(vector<DisplayMode> v) {
    map<pair<int, int>, DisplayMode> out;
    for (auto d : v)
        if (d.valid()) {
            auto &best = out[{d.width, d.height}];
            if (d.hz > best.hz)
                best = d;
        }
    vector<DisplayMode> sizes;
    for (auto &x : out)
        sizes.push_back(x.second);
    return sizes;
}
using Values = map<string, string>;
inline const set<string> &allowedVideo() {
    static const set<string> names = {"screenwidth",
                                      "screenheight",
                                      "refreshrate",
                                      "fpsval",
                                      "vsync",
                                      "antialias",
                                      "dynamiclight",
                                      "enableterraineffect",
                                      "trilinearfilter",
                                      "ssao",
                                      "ssr",
                                      "rimlight",
                                      "hdr",
                                      "enablenormalmap",
                                      "ibl"};
    return names;
}
inline bool decimal(const string &v) {
    return !v.empty() && v.size() <= 7 && v.find_first_not_of("0123456789") == string::npos;
}
inline string booleanValue(const string &v, bool b) {
    if (v == "0" || v == "1")
        return b ? "1" : "0";
    if (v == "True" || v == "False")
        return b ? "True" : "False";
    if (v == "TRUE" || v == "FALSE")
        return b ? "TRUE" : "FALSE";
    if (v == "true" || v == "false")
        return b ? "true" : "false";
    if (v == "YES" || v == "NO")
        return b ? "YES" : "NO";
    if (v == "Yes" || v == "No")
        return b ? "Yes" : "No";
    if (v == "yes" || v == "no")
        return b ? "yes" : "no";
    if (v == "On" || v == "Off")
        return b ? "On" : "Off";
    if (v == "ON" || v == "OFF")
        return b ? "ON" : "OFF";
    if (v == "on" || v == "off")
        return b ? "on" : "off";
    return "";
}
// Byte-preserving parser. Only ASCII scalar values are substituted.
// UTF-16 is scanned as one code unit per character without transcoding other bytes.
inline bool profileScalar(const string &k, const string &value) {
    if (k == "gammaval" || k == "fovvalue") {
        auto split = value.find_first_of(".,");
        if (split == string::npos)
            return decimal(value) && stoi(value) <= 360;
        auto a = value.substr(0, split), b = value.substr(split + 1);
        return decimal(a) && stoi(a) < 360 && decimal(b);
    }
    if (k == "fpstype" || k == "shadowqualitytype" || k == "texturequalitytype" ||
        k == "specularqualitytype" || k == "effectquality")
        return decimal(value) && stoi(value) <= 100;
    return false;
}
inline bool profileOnly(const string &k) {
    static const set<string> keys = {"gammaval",          "fovvalue",           "fpstype",
                                     "shadowqualitytype", "texturequalitytype", "specularqualitytype",
                                     "effectquality"};
    return keys.count(k);
}
struct Settings {
    struct Slot {
        size_t begin, size;
        string old;
    };
    map<string, Slot> slots;
    string raw;
    bool utf16 = false;
    bool has(const string &k) const { return slots.count(k) > 0; }
    string get(const string &k) const {
        auto i = slots.find(k);
        return i == slots.end() ? "" : i->second.old;
    }
    int number(const string &k) const {
        auto s = get(k);
        return decimal(s) ? stoi(s) : 0;
    }
    DisplayMode video() const {
        return {number("screenwidth"), number("screenheight"), number("refreshrate")};
    }
    void parse(const string &source) {
        raw = source;
        slots.clear();
        if (raw.empty() || raw.size() > MiB)
            throw runtime_error("Tamanho de INI incompatível.");
        utf16 = raw.rfind("\xff\xfe", 0) == 0;
        size_t step = utf16 ? 2 : 1, offset = utf16 ? 2 : (raw.rfind("\xef\xbb\xbf", 0) == 0 ? 3 : 0);
        if (utf16 && raw.size() % 2)
            throw runtime_error("UTF-16 incompleto.");
        string s;
        for (size_t i = offset; i < raw.size(); i += step) {
            char c = (utf16 && raw[i + 1]) ? '?' : raw[i];
            if (c >= 0 && c < ' ' && c != '\t' && c != '\r' && c != '\n')
                throw runtime_error("Use as opções do jogo. O arquivo não é um INI de texto.");
            s += c;
        }
        bool graphics = false, seen = false;
        size_t pos = 0;
        while (pos < s.size()) {
            size_t end = s.find_first_of("\r\n", pos);
            if (end == string::npos)
                end = s.size();
            size_t skip = end + 1;
            size_t comment = s.substr(pos, end - pos).find_first_of(";#");
            if (comment != string::npos)
                end = pos + comment;
            while (pos < end && (s[pos] == ' ' || s[pos] == '\t'))
                pos++;
            while (end > pos && (s[end - 1] == ' ' || s[end - 1] == '\t'))
                end--;
            if (end > pos && s[pos] == '[') {
                graphics = low(s.substr(pos, end - pos)) == "[graphics]";
                if (graphics && seen)
                    throw runtime_error("Seção Graphics repetida.");
                if (graphics)
                    seen = true;
            } else if (graphics && pos < end) {
                size_t eq = pos;
                while (eq < end && s[eq] != '=')
                    ++eq;
                if (eq < end) {
                    size_t q = eq;
                    while (q > pos && (s[q - 1] == ' ' || s[q - 1] == '\t'))
                        q--;
                    auto k = low(s.substr(pos, q - pos));
                    if (allowedVideo().count(k) || profileOnly(k)) {
                        if (slots.count(k))
                            throw runtime_error("Opção duplicada em Graphics.");
                        q = eq + 1;
                        while (q < end && (s[q] == ' ' || s[q] == '\t'))
                            q++;
                        if (end - q > 32)
                            throw runtime_error("Valor gráfico fora do formato.");
                        slots[k] = {offset + q * step, (end - q) * step, s.substr(q, end - q)};
                    }
                }
            }
            pos = skip;
        }
        if (!seen || !number("screenwidth") || !number("screenheight"))
            throw runtime_error("Graphics incompatível. Configure o vídeo no PB e feche o jogo.");
    }
    string edit(const Values &updates, bool recorded = false) const {
        map<size_t, pair<size_t, string>, greater<size_t>> replacements;
        for (const auto &item : updates) {
            auto &k = item.first;
            auto &v = item.second;
            if ((!allowedVideo().count(k) && !(recorded && profileOnly(k))) || !has(k))
                throw runtime_error("Opção de vídeo desconhecida.");
            if (v == get(k))
                continue;
            string old = get(k);
            if (profileOnly(k)) {
                if (!recorded || !profileScalar(k, v) || !profileScalar(k, old))
                    throw runtime_error("Formato de perfil inválido.");
            } else if (k == "screenwidth" || k == "screenheight" || k == "refreshrate" || k == "fpsval" ||
                       k == "antialias") {
                if (!decimal(v) || !decimal(old))
                    throw runtime_error("Valor numérico incompatível.");
            } else if (booleanValue(old, true).empty() ||
                       (v != booleanValue(old, true) && v != booleanValue(old, false)))
                throw runtime_error("Formato de opção incompatível.");
            auto &a = slots.at(k);
            string value;
            for (char c : v) {
                value += c;
                if (utf16)
                    value += '\0';
            }
            replacements[a.begin] = {a.size, value};
        }
        string out = raw;
        for (auto &item : replacements)
            out.replace(item.first, item.second.first, item.second.second);
        return out;
    }
};
struct VideoState {
    Path path;
    Settings cfg;
    DisplayMode desk{}, target{};
    vector<DisplayMode> modes;
    int fps = 0, vs = -1;
    map<string, bool> manual;
    bool light = false, changeMode = false;
    bool loaded() const { return !path.empty() && !cfg.raw.empty(); }
    void reset() {
        target = loaded() ? cfg.video() : desk;
        fps = 0;
        vs = -1;
        manual.clear();
        light = false;
        changeMode = false;
    }
    Values patch() const {
        Values updates;
        auto set = [&](string k, string value) {
            if (cfg.has(k) && cfg.get(k) != value)
                updates[k] = value;
        };
        if (changeMode) {
            if (!target.valid() || find(modes.begin(), modes.end(), target) == modes.end() ||
                !cfg.has("refreshrate"))
                throw runtime_error("Escolha um modo compatível com o monitor e o arquivo.");
            set("screenwidth", to_string(target.width));
            set("screenheight", to_string(target.height));
            set("refreshrate", to_string(target.hz));
        }
        if (fps) {
            if (fps < 30 || fps > 1500 || !cfg.has("fpsval"))
                throw runtime_error("Não há uma meta de FPS válida.");
            set("fpsval", to_string(fps));
        }
        if (vs >= 0) {
            auto v = booleanValue(cfg.get("vsync"), vs == 1);
            if (v.empty())
                throw runtime_error("Formato de VSync incompatível.");
            set("vsync", v);
        }
        if (light) {
            if (decimal(cfg.get("antialias")))
                set("antialias", "0");
            for (string k : {"dynamiclight", "enableterraineffect", "trilinearfilter", "ssao", "ssr",
                             "rimlight", "hdr", "enablenormalmap", "ibl"}) {
                auto v = booleanValue(cfg.get(k), false);
                if (!v.empty())
                    set(k, v);
            }
        }
        return updates;
    }
};
inline vector<string> settingsChanged(const Settings &applied, const Settings &now) {
    vector<string> keys;
    for (const auto &k : allowedVideo())
        if (applied.has(k) != now.has(k) || applied.get(k) != now.get(k))
            keys.push_back(k);
    for (string k : {"fpstype", "gammaval", "fovvalue", "shadowqualitytype", "texturequalitytype",
                     "specularqualitytype", "effectquality"})
        if (applied.get(k) != now.get(k))
            keys.push_back(k);
    return keys;
}
inline string monitorTip(int hz) {
    if (hz < 20)
        return "Confirme a frequência do monitor em Tela no Windows.";
    if (hz < 200)
        return "Abaixo de 200 Hz, a FAQ recomenda Personalizada em 200 FPS.";
    if (hz == 200)
        return "Para 200 Hz exatos, a FAQ não especifica um modo. Confira o menu do PB.";
    return "Acima de 200 Hz, a FAQ recomenda o modo Padrão no jogo.";
}
inline Values undoPatch(const Settings &original, const Settings &applied, const Settings &now) {
    Values result;
    for (const auto &k : settingsChanged(original, applied)) {
        if (original.get(k) == applied.get(k))
            continue;
        if (!original.has(k) || !applied.has(k) || !now.has(k))
            throw runtime_error("Layout mudou. Use o backup original.");
        if (now.get(k) == original.get(k))
            continue;
        if (now.get(k) != applied.get(k))
            throw runtime_error("Uma opção foi alterada depois. Confira o backup antes de restaurar.");
        result[k] = original.get(k);
    }
    return result;
}
} // namespace aic
