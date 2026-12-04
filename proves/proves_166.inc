// 1.66: el que s'ha sentit es guarda temps a temps; moure l'u és tornar a agrupar (instantani i igual que analitzar).
#include "mibase/DadesCanco.h"

namespace
{
    void proves166()
    {
        using namespace mibase;
        using namespace mibase::lector;
        const auto c = canco133::fes (11025.0, 120.0, { { "Estrofa", { { 9, true }, { 5, false }, { 0, false }, { 7, false } }, 8, 0.8f, true },
                                                        { "Tornada", { { 5, false }, { 7, false }, { 0, false }, { 0, false } }, 8, 1.0f, true } });
        auto iguals = [] (const Analisi& x, const Analisi& y)
        {
            if (x.correcte != y.correcte || x.to != y.to || x.menor != y.menor || std::abs (x.iniciCompas - y.iniciCompas) > 1e-9) return false;
            if (x.acords.size() != y.acords.size() || x.seccions.size() != y.seccions.size()) return false;
            for (size_t i = 0; i < x.acords.size(); ++i)
                if (x.acords[i].arrel != y.acords[i].arrel || x.acords[i].menor != y.acords[i].menor || x.acords[i].compas != y.acords[i].compas) return false;
            for (size_t i = 0; i < x.seccions.size(); ++i)
                if (x.seccions[i].nom != y.seccions[i].nom || x.seccions[i].compasIni != y.seccions[i].compasIni) return false;
            return true;
        };
        prova ("1.66 Tornar a agrupar = tornar a analitzar", [&]
        {
            const auto a = analitza (c.so.data(), c.so.size(), 11025.0);
            comprova (a.correcte && a.escoltat != nullptr, "l'anàlisi guarda el que ha sentit");
            if (a.escoltat == nullptr) return;
            comprova (iguals (reagrupa (*a.escoltat, 0), a), "sense moure l'u: el mateix");
            for (int d : { 1, 2, 3 })
            {
                GraellaExterna g;
                g.desplacament = d;
                const auto b = analitza (c.so.data(), c.so.size(), 11025.0, {}, &g);
                comprova (iguals (reagrupa (*a.escoltat, d), b), "l'u mogut " + std::to_string (d) + " temps: igual que analitzant-la de nou");
            }
        });

        prova ("1.66 Les dades d'una cançó: es desen, es llegeixen i el baix es mou amb l'u", [&]
        {
            const auto a = analitza (c.so.data(), c.so.size(), 11025.0);
            if (a.escoltat == nullptr) { comprova (false, "sense dades"); return; }
            DadesCanco d;
            d.escoltat = *a.escoltat;
            const size_t nT = d.escoltat.perTemps.size();
            // un baix inventat: a cada compàs, la nota 40 + el número de setzena a la primera setzena de cada temps
            std::vector<CompasBaix> bx ((size_t) a.numCompassos());
            for (auto& cb : bx) for (int j = 0; j < 16; j += 4) { cb.nota[(size_t) j] = (int8_t) (40 + j); cb.atac[(size_t) j] = 1; }
            compassosASetzenes (bx, temps1 (a), nT, d.baixNota, d.baixAtac);
            d.baixValid.assign (d.baixNota.size(), 1);
            d.cops[0] = { { 1.0, 0.9f }, { 2.0, 0.8f } };
            d.veu = { { 1.0, 1.5, 60 } };
            d.separada = true;
            arrodoneix (d);
            const auto bytes = desa (d);
            comprova (bytes.size() < 60000, "poc espai (" + std::to_string (bytes.size() / 1024) + " kB)");
            const auto e = llegeixDades (bytes);
            comprova (e.has_value() && e->baixNota == d.baixNota && e->cops[0].size() == 2 && e->veu.size() == 1 && e->separada, "es llegeixen igual");
            comprova (! llegeixDades (bytes.substr (0, bytes.size() - 3)).has_value(), "un fitxer tallat no es llegeix");
            if (! e) return;
            const auto r0 = reconstrueix (*e, 0);
            comprova (iguals (reagrupa (e->escoltat, 0), a) && r0.baix.size() == (size_t) a.numCompassos() && r0.baix[0].nota[4] == 44, "sense moure: el baix al seu lloc");
            const auto r2 = reconstrueix (*e, 2);
            const int dt = temps1 (r2.analisi) - temps1 (a);
            comprova (r2.analisi.correcte && (dt == 2 || dt == -2), "l'u, 2 temps més enllà");
            comprova (! r2.baix.empty() && r2.baix[1].nota[0] == (dt == 2 ? 48 : 48) && r2.baix[1].nota[8] == 40, "el baix, mig compàs desplaçat");
            comprova (! r2.bateria.empty(), "la bateria es torna a fer amb els cops");
        });
    }
}
