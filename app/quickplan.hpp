#pragma once
#include "view.hpp"
namespace aic {
// Aplique somente opções gráficas que o arquivo já contém.
inline DisplayMode lighterMode(DisplayMode source, const vector<DisplayMode> &modes) {
    if (!source.valid()) return {};
    DisplayMode best{};
    double score = 1;
    for (auto d : modes) {
        if (!d.valid() || d.hz != source.hz || d.width < 800 || d.height < 600 ||
            d.width >= source.width || d.height >= source.height) continue;
        double shape = double(d.width)*source.height/(double(d.height)*source.width);
        double fraction = double(d.width)*d.height/(double(source.width)*source.height);
        if (abs(shape-1.) > .015 || fraction < .60 || fraction > .90) continue;
        if (abs(fraction-.70) < score) {
            score = abs(fraction-.70);
            best = d;
        }
    }
    return best;
}
inline void lightVideo(VideoState &v, DisplayMode target) {
    v.reset();
    v.light = true;
    if (target.valid()) {
        v.target = target;
        v.changeMode = true;
    }
}
inline bool validMapName(const string &name) {
    return !name.empty() && name.size() <= 80 &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == string::npos;
}
inline vector<string> availableMaps(const Path &root) {
    vector<string> names;
    auto pack = root / L"Pack";
    if (!validRoot(pack)) return names;
    error_code ec;
    string suffix = "_scene.i3pack";
    for (fs::directory_iterator it(pack, ec), end; !ec && it != end; it.increment(ec)) {
        auto file = it->path().filename().u8string();
        if (file.size() <= suffix.size() || low(file.substr(file.size()-suffix.size())) != suffix) continue;
        auto name = file.substr(0, file.size()-suffix.size());
        if (validMapName(name) && ordinary(it->path()) && it->is_regular_file(ec)) names.push_back(name);
    }
    sort(names.begin(),names.end(),[](const string &a,const string &b){return low(a)<low(b);});
    return names;
}
struct MapLoad { Inventory inv; Plan plan; };
inline MapLoad prepareMap(const Path &root, const string &name, U cap) {
    auto pack = root / L"Pack";
    if (!validMapName(name) || !validRoot(pack)) throw runtime_error("Confira a pasta Pack e o mapa escolhido.");
    MapLoad load;
    const bool np = low(name)=="nport";
    // Tamanhos da instalação medida. Só NPort tem um plano de intervalos observado.
    static const pair<const char*,U> packages[] = {
        {"_Scene",204950},{"_SubData",526403},{"",7868764},{"_Textures",29595516},
        {"_Col_Hero",427458},{"_Col",1705139},{"_Environment",8623984},{"_TabMinimap",263357}
    };
    for (auto item:packages) {
        Path f = pack / fs::u8path(name+item.first+".i3Pack");
        error_code ec;
        if (!ordinary(f) || !fs::is_regular_file(f,ec) || ec) {
            if (np || string(item.first)=="_Scene") throw runtime_error("Mapa incompleto. Selecione outro mapa ou apenas vídeo.");
            continue;
        }
        U n=fs::file_size(f,ec);
        if(ec || !n || n>128*MiB || (np && n!=item.second))
            throw runtime_error("Os pacotes mudaram. Selecione outro mapa ou apenas vídeo.");
        load.inv.files.push_back({f,n,0});
        load.inv.bytes+=n;
    }
    if(np) {
        auto spans=nportPlan(load.inv,root);
        load.plan=makePlan(load.inv,cap,&spans);
        if(load.plan.bytes!=43011967 || load.plan.count!=8 || load.plan.spans.size()!=33)
            throw runtime_error("Não foi possível preparar NPort dentro da memória disponível.");
    } else {
        if(load.inv.files.size()<2 || load.inv.bytes>min<U>(128*MiB,cap))
            throw runtime_error("Pacotes insuficientes ou acima do limite. Escolha outro mapa.");
        load.plan=makePlan(load.inv,cap);
        if(load.plan.bytes!=load.inv.bytes)throw runtime_error("Leitura parcial recusada. Escolha outro mapa.");
    }
    return load;
}
} // namespace aic
