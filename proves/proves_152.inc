// 1.52: la bateria amb la xarxa entrenada (ADTOF).
#include "mibase/XarxaBateria.h"
#include <fstream>

namespace
{
    void proves152()
    {
        using namespace mibase;
        using namespace mibase::lector;
        auto pesos = []
        {
            std::ifstream f (MIBASE_PESOS_ADTOF, std::ios::binary);
            return std::vector<char> ((std::istreambuf_iterator<char> (f)), {});
        };

        prova ("1.52 Xarxa de bateria: carrega els pesos (i rebutja els dolents)", [=]
        {
            const auto p = pesos();
            XarxaBateria x;
            comprova (p.size() > 1000000 && x.carrega (p.data(), p.size()) && x.llesta(), "pesos carregats");
            XarxaBateria y;
            comprova (! y.carrega (p.data(), p.size() - 4) && ! y.llesta(), "un fitxer tallat no es carrega");
            comprova (y.activacions (nullptr, 0, 44100.0).empty(), "sense pesos ni so, res");
        });

        prova ("1.52 Xarxa de bateria: troba el bombo i la caixa on toca", [=]
        {
            const auto p = pesos();
            XarxaBateria x;
            if (! x.carrega (p.data(), p.size())) { comprova (false, "pesos"); return; }
            using bateria134::Compas;
            const Compas c1 { "x.......x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "................" };
            const auto c = bateria134::fes (22050.0, 110.0, { { { c1, c1, c1, c1, c1, c1, c1, c1 }, 8 } });
            const auto act = x.activacions (c.so.data(), c.so.size(), 22050.0);
            comprova (std::abs ((double) act.size() - c.so.size() / 22050.0 * 100.0) < 3.0, "100 trames per segon");
            const auto g = graellaDeCops (copsXarxa (act), c.a);
            comprova (g.size() == c.veritat.size(), "un compàs per compàs");
            if (g.size() != c.veritat.size()) return;
            for (int carril : { (int) Bombo, (int) Caixa })
            {
                int be = 0, falten = 0, sobren = 0;
                for (size_t k = 0; k < g.size(); ++k)
                    for (int s = 0; s < 16; ++s)
                    {
                        const bool hi = c.veritat[k][(size_t) carril][(size_t) s] > 0, t = g[k][(size_t) carril][(size_t) s] > 0;
                        if (hi && t) ++be; else if (hi) ++falten; else if (t) ++sobren;
                    }
                comprova (falten <= be / 5 && sobren <= std::max (2, be / 5),
                          std::string (nomCarril (carril)) + ": " + std::to_string (be) + " bé, " + std::to_string (falten) + " falten, " + std::to_string (sobren) + " sobren");
            }
        });

        prova ("1.52 Toms: les fitxes d'abans (4 carrils) es continuen llegint", []
        {
            cancons::Fitxa f;
            f.fitxer = "a.mp3"; f.analitzada = true;
            Graella g {};
            g[Bombo][0] = 100; g[Toms][6] = 90;
            f.bateria = { g };
            cancons::Biblioteca b; b.cancons.push_back (f);
            auto text = cancons::desa (b);
            auto r = cancons::llegeix (text);
            comprova (r && r->cancons[0].bateria.size() == 1 && r->cancons[0].bateria[0][Toms][6] > 0, "els toms es desen");
            // una fitxa de la 1.51: 4 carrils (128 xifres)
            const auto p = text.find ("\"bateria\":[\"");
            comprova (p != std::string::npos, "format");
            if (p == std::string::npos) return;
            text.erase (p + 12 + 128, 32);
            auto v = cancons::llegeix (text);
            comprova (v && v->cancons[0].bateria.size() == 1 && v->cancons[0].bateria[0][Bombo][0] > 0 && v->cancons[0].bateria[0][Toms][6] == 0, "una de 4 carrils es llegeix");
        });
    }
}
