#pragma once
// 1.133: els patrons preferits i els fets servir fa poc, i com es vol la finestra de patrons (escoltar en triar, tots els
// compassos i on és). Documents\Mibase\PatronsPreferits.json.
#include "Kits.h"
#include <algorithm>
#include <string>
#include <vector>

namespace preferits
{
    struct Dades
    {
        std::vector<std::string> preferits, recents;   // recents: el més nou primer
        bool escoltaEnTriar = false, totsCompassos = false;
        int x = -1, y = -1;
    };
    inline juce::File fitxer() { return kits::carpeta().getParentDirectory().getChildFile ("PatronsPreferits.json"); }
    inline Dades& dades()
    {
        static Dades d = []
        {
            Dades r;
            const auto v = juce::JSON::parse (fitxer().loadFileAsString());
            auto llista = [&v] (const char* clau, std::vector<std::string>& on)
            {
                if (auto* a = v.getProperty (clau, {}).getArray()) for (auto& e : *a) on.push_back (e.toString().toStdString());
            };
            llista ("preferits", r.preferits);
            llista ("recents", r.recents);
            r.escoltaEnTriar = (bool) v.getProperty ("escoltaEnTriar", false);
            r.totsCompassos = (bool) v.getProperty ("totsCompassos", false);
            r.x = (int) v.getProperty ("x", -1);
            r.y = (int) v.getProperty ("y", -1);
            return r;
        }();
        return d;
    }
    inline void desa()
    {
        const auto& d = dades();
        auto* o = new juce::DynamicObject();
        auto llista = [] (const std::vector<std::string>& v)
        {
            juce::Array<juce::var> a;
            for (auto& s : v) a.add (juce::String::fromUTF8 (s.c_str()));
            return juce::var (a);
        };
        o->setProperty ("preferits", llista (d.preferits));
        o->setProperty ("recents", llista (d.recents));
        o->setProperty ("escoltaEnTriar", d.escoltaEnTriar);
        o->setProperty ("totsCompassos", d.totsCompassos);
        o->setProperty ("x", d.x);
        o->setProperty ("y", d.y);
        fitxer().replaceWithText (juce::JSON::toString (juce::var (o)));
    }
    inline bool es (const std::string& id) { const auto& v = dades().preferits; return std::find (v.begin(), v.end(), id) != v.end(); }
    inline void commuta (const std::string& id)
    {
        auto& v = dades().preferits;
        if (es (id)) std::erase (v, id); else v.push_back (id);
        desa();
    }
    /** S'ha fet servir (posat a la pista o triat amb doble clic). */
    inline void usat (const std::string& id)
    {
        auto& v = dades().recents;
        if (! v.empty() && v.front() == id) return;
        std::erase (v, id);
        v.insert (v.begin(), id);
        if (v.size() > 60) v.resize (60);
        desa();
    }
}
