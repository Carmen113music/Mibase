// 1.94: la revisió harmònica del Creador. Abans de sonar i de passar a pistes, cada nota (baix, acords, piano, cordes,
// guitarres, pads, veu) es comprova amb l'acord del compàs i la tonalitat: si no hi encaixa, va a la nota de l'acord més
// propera; i si s'allarga dins d'un acord on ja no encaixa, es talla al canvi d'acord.

#include "mibase/Creador.h"

#include <algorithm>
#include <cstdlib>

namespace mibase::creador
{
    namespace
    {
        int pc (int n) { return ((n % 12) + 12) % 12; }

        bool deLacord (int nota, int arrel, bool menorAcord)
        {
            const int d = pc (nota - arrel);
            return d == 0 || d == (menorAcord ? 3 : 4) || d == 7;
        }

        bool deLaTonalitat (int nota, int to, bool tonMenor)
        {
            static const bool maj[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
            static const bool men[12] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };
            return (tonMenor ? men : maj)[pc (nota - to)];
        }

        /** Mig to per sobre d'una nota de l'acord: frega (la 4a sobre un acord major, la 6a menor sobre un de menor...). */
        bool frega (int nota, int arrel, bool menorAcord) { return deLacord (nota - 1, arrel, menorAcord); }

        /** El que pot quedar-se sonant dins d'un acord nou (sense haver-hi començat): de l'acord, o de la tonalitat sense fregar. */
        bool potAllargar (int nota, int arrel, bool menorAcord, int to, bool tonMenor)
        {
            return deLacord (nota, arrel, menorAcord) || (deLaTonalitat (nota, to, tonMenor) && ! frega (nota, arrel, menorAcord));
        }

        bool esBateria (const musics::NotaSona& x)
        {
            return x.rol == musics::Rol::Bateria || x.rol == musics::Rol::Peca || x.rol == musics::Rol::Redobles;
        }
    }

    bool encaixa (int nota, int64_t tick, int durada, int arrel, bool menorAcord, int to, bool tonMenor,
                  const ToleranciaHarmonia& tol, int seguent)
    {
        if (deLacord (nota, arrel, menorAcord)) return true;
        const bool primer = tick % musics::ticksCompas == 0;
        const bool aTemps = tick % musics::ticksTemps == 0;
        if (deLaTonalitat (nota, to, tonMenor))
            return ! primer && durada <= tol.pas && ! frega (nota, arrel, menorAcord);
        // cromàtica: només una nota d'aproximació (curta, fora de temps, que va a parar a mig to)
        return ! aTemps && durada <= musics::ticksTemps / 4 && seguent >= 0 && std::abs (seguent - nota) == 1;
    }

    int notaDeLacord (int nota, int arrel, bool menorAcord)
    {
        for (int d = 0; d <= 6; ++d)
        {
            if (deLacord (nota - d, arrel, menorAcord)) return nota - d;
            if (deLacord (nota + d, arrel, menorAcord)) return nota + d;
        }
        return nota;
    }

    int revisaHarmonia (std::vector<musics::NotaSona>& nn, const std::vector<std::pair<int, bool>>& acords, int to,
                        bool tonMenor, const ToleranciaHarmonia& tol)
    {
        if (nn.empty() || acords.empty()) return 0;
        std::stable_sort (nn.begin(), nn.end(), [] (const musics::NotaSona& a, const musics::NotaSona& b) { return a.tick < b.tick; });
        const int64_t tc = musics::ticksCompas;
        auto acordDe = [&] (int64_t tick) -> const std::pair<int, bool>*
        {
            const int64_t k = tick / tc;
            return tick < 0 || k >= (int64_t) acords.size() ? nullptr : &acords[(size_t) k];
        };
        int tocades = 0;
        for (size_t i = 0; i < nn.size(); ++i)
        {
            auto& x = nn[i];
            if (esBateria (x)) continue;
            const auto* a = acordDe (x.tick);
            if (a == nullptr) continue;
            // la nota que ve després (si és de l'acord on cau): per a les notes d'aproximació
            int seguent = -1;
            for (size_t j = i + 1; j < nn.size(); ++j)
                if (nn[j].tick > x.tick && ! esBateria (nn[j]))
                {
                    if (const auto* a2 = acordDe (nn[j].tick); a2 != nullptr && deLacord (nn[j].nota, a2->first, a2->second)) seguent = nn[j].nota;
                    break;
                }
            if (! encaixa (x.nota, x.tick, x.durada, a->first, a->second, to, tonMenor, tol, seguent))
            {
                x.nota = notaDeLacord (x.nota, a->first, a->second);
                ++tocades;
            }
            // s'allarga dins d'un altre acord?
            const int64_t fi = x.tick + std::max (1, x.durada);
            for (int64_t b = (x.tick / tc + 1) * tc; b < fi; b += tc)
            {
                const auto* a2 = acordDe (b);
                if (a2 == nullptr) break;
                if (! potAllargar (x.nota, a2->first, a2->second, to, tonMenor))
                {
                    x.durada = (int) std::max<int64_t> (1, b - x.tick - 4);
                    ++tocades;
                    break;
                }
            }
        }
        // les notes repetides (el mateix to al mateix moment), una sola vegada (la més forta i llarga)
        std::stable_sort (nn.begin(), nn.end(), [] (const musics::NotaSona& a, const musics::NotaSona& b)
                          { return a.tick != b.tick ? a.tick < b.tick : a.nota != b.nota ? a.nota < b.nota : a.grup < b.grup; });
        std::vector<musics::NotaSona> net;
        net.reserve (nn.size());
        for (auto& x : nn)
        {
            if (! net.empty() && ! esBateria (x) && net.back().tick == x.tick && net.back().nota == x.nota && net.back().grup == x.grup)
            {
                net.back().vel = std::max (net.back().vel, x.vel);
                net.back().durada = std::max (net.back().durada, x.durada);
                continue;
            }
            net.push_back (x);
        }
        nn = std::move (net);
        return tocades;
    }

    int revisaHarmoniaBaix (std::vector<lector::CompasBaix>& bx, const std::vector<std::pair<int, bool>>& acords, int to, bool tonMenor)
    {
        const int n = (int) std::min (bx.size(), acords.size());
        const int total = n * 16, pas = musics::ticksCompas / 16;
        auto nota = [&] (int g) -> int8_t& { return bx[(size_t) (g / 16)].nota[(size_t) (g % 16)]; };
        auto atac = [&] (int g) { return bx[(size_t) (g / 16)].atac[(size_t) (g % 16)] != 0; };
        ToleranciaHarmonia tol;
        tol.pas = pas;   // el baix: només notes de pas d'una setzena
        int tocades = 0;
        for (int g = 0; g < total; ++g)
        {
            if (nota (g) < 0 || ! atac (g)) continue;
            const int original = nota (g);
            int fi = g + 1;
            while (fi < total && ! atac (fi) && nota (fi) == original) ++fi;
            // la nota que ve després (si és de l'acord del seu compàs)
            int seguent = -1;
            for (int h = fi; h < total; ++h)
                if (nota (h) >= 0 && atac (h))
                {
                    const auto& a2 = acords[(size_t) (h / 16)];
                    if (deLacord (nota (h), a2.first, a2.second)) seguent = nota (h);
                    break;
                }
            const auto& a = acords[(size_t) (g / 16)];
            int nova = original;
            if (! encaixa (original, (int64_t) g * pas, (fi - g) * pas, a.first, a.second, to, tonMenor, tol, seguent))
            {
                nova = notaDeLacord (original, a.first, a.second);
                ++tocades;
            }
            for (int h = g; h < fi; ++h)
            {
                if (h > g && h % 16 == 0)   // s'allarga dins del compàs següent
                {
                    const auto& a2 = acords[(size_t) (h / 16)];
                    if (! potAllargar (nova, a2.first, a2.second, to, tonMenor))
                    {
                        for (int q = h; q < fi; ++q) nota (q) = -1;
                        ++tocades;
                        break;
                    }
                }
                nota (h) = (int8_t) nova;
            }
            g = fi - 1;
        }
        return tocades;
    }
}
