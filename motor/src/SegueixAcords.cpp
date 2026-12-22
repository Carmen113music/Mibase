// 1.117: les notes escrites segueixen la pista d'Acords (com la pista d'acords de Cubase).

#include "mibase/SegueixAcords.h"
#include "mibase/Guitarra.h"
#include "mibase/Harmonia.h"

#include <algorithm>
#include <array>
#include <optional>
#include <tuple>

namespace mibase::segueix
{
    namespace
    {
        // Els graus de l'acord (en semitons sobre l'arrel; -1 = no en té)
        struct Graus { int arrel = -1, tercera = -1, quinta = -1, setena = -1; };

        Graus grausDe (const std::string& nom)
        {
            Graus g;
            const auto a = harmonia::llegeixAcord (nom);
            if (a.buit()) return g;
            const auto n = harmonia::notesPad (a, 4);
            std::array<bool, 12> hi {};
            const int arrel = 12 * 5 + a.arrel - (a.arrel > 7 ? 12 : 0);
            for (int x : n) hi[(size_t) (((x - arrel) % 12) + 12) % 12] = true;
            g.arrel = a.arrel;
            for (int c : { 4, 3, 5, 2 }) if (hi[(size_t) c]) { g.tercera = c; break; }
            for (int c : { 7, 6, 8 }) if (hi[(size_t) c]) { g.quinta = c; break; }
            for (int c : { 10, 11 }) if (hi[(size_t) c]) { g.setena = c; break; }
            if (g.setena < 0 && g.quinta == 6 && hi[9]) g.setena = 9;   // dim7
            return g;
        }

        const AcordClip* acordA (const std::vector<AcordClip>& v, long long t)
        {
            constexpr long long avanc = ticksPerNegra / 4;   // una setzena
            const AcordClip* r = nullptr;
            for (auto& a : v)
            {
                if (a.ini <= t && t < a.ini + a.dur) r = &a;
                if (a.ini > t && a.ini - t <= avanc) return &a;   // la nota s'avança a l'acord que ve
            }
            return r;
        }
    }

    int mouNota (int nota, const std::string& abans, const std::string& ara, const Tonalitat* ton)
    {
        if (abans == ara) return nota;
        const auto a = grausDe (abans), b = grausDe (ara);
        if (a.arrel < 0 || b.arrel < 0) return nota;
        const int rel = (((nota - a.arrel) % 12) + 12) % 12;
        int nou = rel;
        bool deLAcord = true;
        if (rel == 0) nou = 0;
        else if (rel == a.tercera && b.tercera >= 0) nou = b.tercera;
        else if (rel == a.quinta && b.quinta >= 0) nou = b.quinta;
        else if (rel == a.setena) nou = b.setena >= 0 ? b.setena : 0;
        else deLAcord = false;
        const int pc = (b.arrel + nou) % 12;
        // la nota amb aquest nom més propera a la d'abans (si n'hi ha dues, la de sota)
        int millor = nota;
        for (int d = 0; d <= 6; ++d)
        {
            if ((((nota - d) % 12) + 12) % 12 == pc) { millor = nota - d; break; }
            if ((((nota + d) % 12) + 12) % 12 == pc) { millor = nota + d; break; }
        }
        while (millor < 0) millor += 12;
        while (millor > 127) millor -= 12;
        // una nota de pas que era de la tonalitat no se n'ha d'anar
        if (! deLAcord && ton != nullptr && harmonia::aEscala (nota, *ton) && ! harmonia::aEscala (millor, *ton))
            millor = std::clamp (harmonia::ajusta (millor, *ton), 0, 127);
        return millor;
    }

    std::vector<Nota> mou (const std::vector<Nota>& original, const std::vector<AcordClip>& acordsAbans,
                           const std::vector<AcordClip>& acordsAra, const Tonalitat* ton)
    {
        std::vector<Nota> r;
        r.reserve (original.size());
        for (auto n : original)
        {
            const auto* x = acordA (acordsAbans, n.ini);
            const auto* y = acordA (acordsAra, n.ini);
            if (x != nullptr && y != nullptr) n.to = mouNota (n.to, x->acord, y->acord, ton);
            // dues notes que cauen al mateix lloc i alhora: només una
            if (std::any_of (r.begin(), r.end(), [&] (const Nota& m) { return m.ini == n.ini && m.to == n.to && m.canal == n.canal; })) continue;
            r.push_back (n);
        }
        return r;
    }

    std::uint64_t empremta (const std::vector<Nota>& notes)
    {
        // 1.125: no depèn de l'ordre (si algú les reordena, no és un retoc)
        auto v = notes;
        std::sort (v.begin(), v.end(), [] (const Nota& a, const Nota& b)
                   { return std::tie (a.ini, a.to, a.dur, a.vel, a.canal) < std::tie (b.ini, b.to, b.dur, b.vel, b.canal); });
        std::uint64_t h = 1469598103934665603ULL;
        auto suma = [&h] (long long x) { h ^= (std::uint64_t) x; h *= 1099511628211ULL; };
        for (auto& n : v) { suma (n.ini); suma (n.dur); suma (n.to); suma (n.vel); suma (n.canal); }
        return h | 1;   // mai 0
    }

    std::vector<AcordClip> acordsAra (const Projecte& p, const Pista& t, const Clip& c)
    {
        std::vector<AcordClip> r;
        for (auto& x : guitarra::acordsDe (p, t, c)) r.push_back ({ x.ini, x.fi - x.ini, x.acord });
        return r;
    }

    void activa (const Projecte& p, const Pista& t, Clip& c)
    {
        c.segueix.actiu = true;
        c.segueix.original = c.notes;
        c.segueix.acords = acordsAra (p, t, c);
        c.segueix.aplicats = c.segueix.acords;
        c.segueix.empremta = empremta (c.notes);
    }

    bool actualitza (Projecte& p)
    {
        bool canvi = false;
        std::optional<Tonalitat> ton;   // es calcula només si cal
        for (auto& t : p.pistes)
        {
            if (t.tipus != "midi" || ! t.segueixAcords || ! t.files.empty()) continue;   // la bateria no
            for (auto& c : t.clips)
            {
                if (! c.midi || ! c.blocs.empty() || c.acordsPropis) continue;
                if (! c.segueix.actiu || c.segueix.acords.empty())
                {
                    activa (p, t, c);   // el primer cop: comença a seguir els acords d'ara
                    continue;
                }
                if (c.segueix.empremta != empremta (c.notes))
                {
                    // 1.125: retocat a mà: el que hi ha ara és l'original, però escrit sobre els acords de l'últim cop
                    // (no sobre els d'ara: si alhora ha canviat un acord, les notes s'hi han de moure igualment)
                    c.segueix.original = c.notes;
                    if (! c.segueix.aplicats.empty()) c.segueix.acords = c.segueix.aplicats;
                    c.segueix.empremta = empremta (c.notes);
                }
                auto ara = acordsAra (p, t, c);
                if (ara == c.segueix.acords && c.notes == c.segueix.original) continue;
                if (! ton) ton = harmonia::tonalitatEfectiva (p);
                auto noves = mou (c.segueix.original, c.segueix.acords, ara, &*ton);
                if (noves != c.notes) { c.notes = std::move (noves); canvi = true; }
                c.segueix.empremta = empremta (c.notes);
                c.segueix.aplicats = ara;
            }
        }
        return canvi;
    }
}
