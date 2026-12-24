#pragma once
// 1.138: els ritmes de bateria d'en Roger. Documents\Mibase\RitmesBateria.json (un text de 64 caselles per tambor).
#include "Kits.h"
#include "Text.h"
#include <mibase/PatronsBateria.h>
#include <algorithm>
#include <vector>

namespace ritmesPropis
{
    namespace bt = mibase::bateria;
    inline constexpr const char* grup = "Els meus ritmes";
    inline juce::File fitxer() { return kits::carpeta().getParentDirectory().getChildFile ("RitmesBateria.json"); }
    /** Els llegeix el primer cop que calen. */
    inline void carrega()
    {
        static bool fet = false;
        if (fet) return;
        fet = true;
        std::vector<bt::PatroPropi> v;
        const auto j = juce::JSON::parse (fitxer().loadFileAsString());
        if (auto* a = j.getProperty ("ritmes", {}).getArray())
            for (auto& e : *a)
            {
                bt::PatroPropi p;
                p.num = (int) e.getProperty ("num", 0);
                p.nom = e.getProperty ("nom", {}).toString().toStdString();
                p.caselles = juce::jlimit (6, 16, (int) e.getProperty ("caselles", 16));
                p.temps = juce::jlimit (1, 4, (int) e.getProperty ("temps", 4));
                p.grup = grup;
                p.ajuda = "Un ritme teu";
                auto* files = e.getProperty ("files", {}).getArray();
                if (p.num < bt::primerPropi || p.num >= bt::primerApres || p.nom.empty() || files == nullptr) continue;
                for (int i = 0; i < bt::numPistesPatro && i < files->size(); ++i) p.g.p[(size_t) i] = (*files)[i].toString().toStdString();
                v.push_back (std::move (p));
            }
        bt::posaPropis (std::move (v));
    }
    inline bool desa()
    {
        juce::Array<juce::var> a;
        for (auto& p : bt::propis())
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("num", p.num);
            o->setProperty ("nom", juce::String::fromUTF8 (p.nom.c_str()));
            o->setProperty ("caselles", p.caselles);
            o->setProperty ("temps", p.temps);
            juce::Array<juce::var> f;
            for (auto& s : p.g.p) f.add (juce::String (s));
            o->setProperty ("files", f);
            a.add (juce::var (o));
        }
        auto* r = new juce::DynamicObject();
        r->setProperty ("ritmes", a);
        return fitxer().replaceWithText (juce::JSON::toString (juce::var (r)));
    }
    inline bool existeix (const juce::String& nom)
    {
        carrega();
        return std::any_of (bt::propis().begin(), bt::propis().end(), [&] (auto& p) { return juce::String::fromUTF8 (p.nom.c_str()).equalsIgnoreCase (nom.trim()); });
    }
    /** El desa (si ja n'hi ha un amb aquest nom, el canvia). Torna el seu número, o 0 si no s'ha pogut escriure. */
    inline int afegeix (const juce::String& nom, const bt::GraellaPatro& g, int caselles, int temps)
    {
        carrega();
        auto v = bt::propis();
        bt::PatroPropi p;
        p.num = bt::primerPropi;
        for (auto& x : v) p.num = std::max (p.num, x.num + 1);
        for (auto it = v.begin(); it != v.end();)
            if (juce::String::fromUTF8 (it->nom.c_str()).equalsIgnoreCase (nom.trim())) { p.num = it->num; it = v.erase (it); } else ++it;
        p.nom = nom.trim().toStdString();
        p.grup = grup;
        p.ajuda = "Un ritme teu";
        p.g = g;
        p.caselles = caselles;
        p.temps = temps;
        const int num = p.num;
        v.push_back (std::move (p));
        bt::posaPropis (std::move (v));
        return desa() ? num : 0;
    }
    inline void esborra (int num)
    {
        auto v = bt::propis();
        std::erase_if (v, [num] (auto& p) { return p.num == num; });
        bt::posaPropis (std::move (v));
        desa();
    }
}
