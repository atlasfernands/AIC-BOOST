#pragma once
#include "engine.hpp"
namespace aic {
inline Spans nportPlan(const Inventory& inv, const Path& root) {
    struct Entry { const char* name; U off, len; };
    static const Entry entries[] = {
        {"NPort_Scene.i3Pack", 145470, 543},
        {"NPort_Scene.i3Pack", 146514, 17475},
        {"NPort_Scene.i3Pack", 168222, 903},
        {"NPort_Scene.i3Pack", 170816, 3564},
        {"NPort_Scene.i3Pack", 175974, 1098},
        {"NPort_Scene.i3Pack", 177352, 27410},
        {"NPort_SubData.i3Pack", 737, 262527},
        {"NPort_SubData.i3Pack", 525652, 463},
        {"NPort.i3Pack", 4, 7868760},
        {"NPort_Textures.i3Pack", 7514, 348254},
        {"NPort_Textures.i3Pack", 399384, 522440},
        {"NPort_Textures.i3Pack", 965440, 174180},
        {"NPort_Textures.i3Pack", 1183236, 522538},
        {"NPort_Textures.i3Pack", 1792991, 696416},
        {"NPort_Textures.i3Pack", 2511260, 1392736},
        {"NPort_Textures.i3Pack", 3925857, 1392740},
        {"NPort_Textures.i3Pack", 5666859, 4178283},
        {"NPort_Textures.i3Pack", 10193402, 2785562},
        {"NPort_Textures.i3Pack", 13153136, 696412},
        {"NPort_Textures.i3Pack", 13936778, 1567306},
        {"NPort_Textures.i3Pack", 17601339, 5065880},
        {"NPort_Textures.i3Pack", 22754445, 32837},
        {"NPort_Textures.i3Pack", 22874506, 348362},
        {"NPort_Textures.i3Pack", 23386405, 348257},
        {"NPort_Textures.i3Pack", 23756515, 348257},
        {"NPort_Textures.i3Pack", 24148390, 2959843},
        {"NPort_Textures.i3Pack", 27151850, 696421},
        {"NPort_Textures.i3Pack", 27897470, 174175},
        {"NPort_Textures.i3Pack", 28115260, 1392836},
        {"NPort_Col_Hero.i3Pack", 481, 426789},
        {"NPort_Col.i3Pack", 573, 1704378},
        {"NPort_Environment.i3Pack", 1831833, 6791867},
        {"NPort_TabMinimap.i3Pack", 618, 262455},
    };
    Spans result;
    for (const auto& e : entries) {
        size_t found = inv.files.size();
        for (size_t i=0;i<inv.files.size();++i) {
            const auto& f=inv.files[i];
            if (low(f.path.filename().u8string()) != low(e.name)) continue;
            if (low(f.path.parent_path().filename().u8string()) != "pack" || !below(root,f.path)) continue;
            if (found != inv.files.size()) return {};
            found=i;
        }
        if (found==inv.files.size() || inv.files[found].size < e.off+e.len) return {};
        result.push_back({found,e.off,e.len});
    }
    return result;
}
}
