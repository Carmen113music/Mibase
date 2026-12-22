#pragma once
// 1.127: patrons que en Roger ha amagat de les llistes (els repetits, els que no vol veure). No s'esborren: es poden
// tornar a mostrar. Documents\Mibase\PatronsAmagats.json.
#include "Kits.h"
#include <set>
#include <string>

namespace amagats
{
    inline std::set<std::string>& ids() { static std::set<std::string> s; return s; }
    inline juce::File fitxer() { return kits::carpeta().getParentDirectory().getChildFile ("PatronsAmagats.json"); }
    inline void carrega()
    {
        static bool fet = false;
        if (fet) return;
        fet = true;
        const auto v = juce::JSON::parse (fitxer().loadFileAsString());
        if (auto* a = v.getArray()) for (auto& x : *a) ids().insert (x.toString().toStdString());
    }
    inline void desa()
    {
        juce::Array<juce::var> a;
        for (auto& x : ids()) a.add (juce::String::fromUTF8 (x.c_str()));
        fitxer().replaceWithText (juce::JSON::toString (juce::var (a)));
    }
    inline bool es (const std::string& id) { carrega(); return ids().count (id) > 0; }
    inline void amaga (const std::string& id) { carrega(); ids().insert (id); desa(); }
    inline void mostraTots() { carrega(); ids().clear(); desa(); }
    inline int quants() { carrega(); return (int) ids().size(); }
}
