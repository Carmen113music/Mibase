// Mibase 1.93: netejar la bateria i el baix extrets de les cançons (shaker pres per caixa; baix a destemps).
// Es fa servir en el moment de fer-los servir (Creador, escoltar): les dades desades queden tal com es van sentir.
#include "mibase/LectorBaix.h"

#include <algorithm>
#include <map>

namespace mibase::lector
{
    std::vector<Graella> bateriaNeta (const std::vector<Graella>& entrada)
    {
        auto g = entrada;
        for (auto& c : g)
        {
            auto& caixa = c[Caixa];
            auto& ch = c[Charles];
            int cops = 0, vMax = 0;
            for (auto v : caixa) { cops += v > 0; vMax = std::max (vMax, (int) v); }
            if (cops < 5) continue;   // un groove normal (2 i 4, algun cop més)
            const int contra = std::max ((int) caixa[4], (int) caixa[12]);   // el 2 i el 4
            auto alCharles = [&] (int st) { ch[(size_t) st] = std::max (ch[(size_t) st], caixa[(size_t) st]); caixa[(size_t) st] = 0; };
            if (contra > 0)
            {
                // els cops que no són al 2 ni al 4, clarament més fluixos: el shaker (els forts són un redoble)
                for (int st = 0; st < 16; ++st)
                    if (st != 4 && st != 12 && caixa[(size_t) st] > 0 && caixa[(size_t) st] < 0.8 * contra) alCharles (st);
            }
            else
            {
                // cap cop al 2 ni al 4 i molts cops semblants: no és una caixa
                int vMin = 127;
                for (auto v : caixa) if (v > 0) vMin = std::min (vMin, (int) v);
                if (cops >= 6 && vMin >= 0.6 * vMax) for (int st = 0; st < 16; ++st) if (caixa[(size_t) st] > 0) alCharles (st);
            }
        }
        return g;
    }

    std::vector<CompasBaix> baixQuadrat (const std::vector<CompasBaix>& entrada, const std::vector<Graella>& bat)
    {
        auto b = entrada;
        if (b.empty() || bat.empty()) return b;
        const int total = (int) b.size() * 16;
        auto cop = [&] (int g)   // hi ha bombo o caixa a aquesta setzena (de tota la cançó)?
        {
            if (g < 0 || g >= total || g / 16 >= (int) bat.size()) return 0;
            const auto& c = bat[(size_t) (g / 16)];
            return c[Bombo][(size_t) (g % 16)] > 0 ? 2 : c[Caixa][(size_t) (g % 16)] > 0 ? 1 : 0;
        };
        auto atac = [&] (int g) { return g >= 0 && g < total && b[(size_t) (g / 16)].atac[(size_t) (g % 16)] != 0 && b[(size_t) (g / 16)].nota[(size_t) (g % 16)] >= 0; };
        auto nota = [&] (int g) -> int8_t& { return b[(size_t) (g / 16)].nota[(size_t) (g % 16)]; };
        auto at = [&] (int g) -> uint8_t& { return b[(size_t) (g / 16)].atac[(size_t) (g % 16)]; };

        // 1. Desplaçament de tota la cançó: si els atacs cauen sistemàticament una (o dues) setzenes abans o després dels
        //    cops (un retard de la detecció), es mou tot el baix
        std::map<int, int> despl;
        int ambCop = 0;
        for (int g = 0; g < total; ++g)
        {
            if (! atac (g)) continue;
            for (int d : { 0, -1, 1, -2, 2 })
                if (cop (g + d) > 0) { ++despl[d]; ++ambCop; break; }
        }
        int millor = 0;
        for (auto& [d, n] : despl) if (n > despl[millor]) millor = d;
        if (millor != 0 && despl[millor] > 1.5 * despl[0] && despl[millor] >= 0.3 * ambCop)
        {
            std::vector<CompasBaix> mogut (b.size());
            for (int g = 0; g < total; ++g)
            {
                const int o = g - millor;   // la setzena d'on ve
                if (o < 0 || o >= total) continue;
                mogut[(size_t) (g / 16)].nota[(size_t) (g % 16)] = b[(size_t) (o / 16)].nota[(size_t) (o % 16)];
                mogut[(size_t) (g / 16)].atac[(size_t) (g % 16)] = b[(size_t) (o / 16)].atac[(size_t) (o % 16)];
            }
            b = std::move (mogut);
        }

        // 2. Cada atac sense cop al seu lloc però amb un cop de bombo (o de caixa) just al costat: amb el cop
        for (int g = 0; g < total; ++g)
        {
            if (! atac (g) || cop (g) > 0) continue;
            int d = 0;
            if (cop (g - 1) == 2 && ! atac (g - 1)) d = -1;
            else if (cop (g + 1) == 2 && ! atac (g + 1)) d = 1;
            else if (cop (g - 1) == 1 && ! atac (g - 1)) d = -1;
            else if (cop (g + 1) == 1 && ! atac (g + 1)) d = 1;
            if (d == 0) continue;
            const int8_t n = nota (g);
            if (d == -1)
            {
                nota (g - 1) = n; at (g - 1) = 1;
                at (g) = 0;   // la nota continua sonant
            }
            else
            {
                at (g) = 0;
                nota (g) = g > 0 ? nota (g - 1) : (int8_t) -1;   // la d'abans s'allarga (o silenci)
                nota (g + 1) = n; at (g + 1) = 1;
                ++g;   // ja és al seu lloc
            }
        }
        return b;
    }
}
