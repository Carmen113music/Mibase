#include "mibase/PatronsPerParts.h"
#include "mibase/Edicio.h"
#include "mibase/Guitarra.h"
#include "mibase/Midi.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace mibase::guitarra
{
    PartCanco variacioPerPart (const std::string& nomPart)
    {
        std::string n;   // en minúscula i sense guions ni espais; els números i els signes, fora
        for (unsigned char ch : nomPart) if (std::isalpha (ch) || ch >= 0x80) n += (char) std::tolower (ch);
        auto hi = [&n] (const char* s) { return n.find (s) != std::string::npos; };
        if (n.size() == 1 && n[0] >= 'c' && n[0] <= 'z') return PartCanco::Pont;   // C, D, E, F…
        if (hi ("bridge")) return PartCanco::Pont;
        if (hi ("pretorn") || hi ("prechorus") || hi ("preestribillo") || hi ("pont") || hi ("puente")) return PartCanco::PreTornada;
        if (hi ("tornada") || hi ("tornades") || hi ("estribillo") || hi ("chorus") || hi ("solo")) return PartCanco::Tornada;
        if (hi ("estrofa") || hi ("verse") || hi ("intro") || hi ("interludi") || hi ("instrumental")) return PartCanco::Estrofa;
        return PartCanco::Original;
    }

    std::vector<TrosPart> trossosPerParts (const Projecte& p, const Pista& t, const Clip& c)
    {
        std::vector<TrosPart> v;
        const double inici = c.iniciVisible(), t0 = midi::ticks (p, c.pos);
        auto tick = [&] (double s) { return (long long) std::llround (midi::ticks (p, s) - t0); };   // amb el mapa de tempo de la cançó
        double topall = 1.0e12;   // fins on pot créixer: el clip següent
        for (const auto& x : t.clips)
            if (&x != &c && x.iniciVisible() > inici + 1.0e-6) topall = std::min (topall, std::max (x.iniciVisible(), c.fiVisible()));
        auto parts = p.parts;
        std::stable_sort (parts.begin(), parts.end(), [] (const Part& a, const Part& b) { return a.de < b.de; });
        long long lliure = std::max (0LL, tick (inici));
        for (size_t i = 0; i < parts.size(); ++i)
        {
            const auto& x = parts[i];
            const double s0 = std::max (inici, edicio::segonsDeCompas (p, x.de)), s1 = std::min (topall, edicio::segonsDeCompas (p, x.a));
            if (s1 <= s0) continue;
            TrosPart r;
            r.nom = x.nom;
            r.compasIni = x.de;
            r.compasFi = x.a;
            r.ini = std::max (lliure, tick (s0));
            r.dur = tick (s1) - r.ini;
            if (r.dur < 60) continue;
            lliure = r.ini + r.dur;
            r.variacio = variacioPerPart (x.nom);
            // 1.137: un pont entre dues estrofes no empeny cap a cap tornada: el patró tal com és (una «Pre-tornada» sí que empeny)
            if (r.variacio == PartCanco::PreTornada && (i + 1 >= parts.size() || variacioPerPart (parts[i + 1].nom) != PartCanco::Tornada))
            {
                std::string n;
                for (unsigned char ch : x.nom) n += (char) std::tolower (ch);
                if (n.rfind ("pre", 0) != 0) r.variacio = PartCanco::Original;
            }
            v.push_back (r);
        }
        return v;
    }

    int posaPerParts (const Projecte& p, Clip& c, const std::vector<TrosPart>& trossos,
                      const std::function<BlocPatro (PartCanco, long long, long long)>& fes)
    {
        int n = 0;
        for (const auto& t : trossos)
        {
            if (! t.posa || t.dur <= 0) continue;
            // el que queda lliure entre els patrons amb cadenat
            std::vector<std::pair<long long, long long>> fixos;
            for (const auto& b : c.blocs) if (b.fix && b.ini < t.ini + t.dur && b.ini + b.dur > t.ini) fixos.push_back ({ b.ini, b.ini + b.dur });
            std::sort (fixos.begin(), fixos.end());
            fixos.push_back ({ t.ini + t.dur, t.ini + t.dur });
            long long a = t.ini;
            bool posat = false;
            for (const auto& [fi, ff] : fixos)
            {
                if (fi - a >= 30) { posaBloc (c, fes (t.variacio, a, fi - a)); posat = true; }
                a = std::max (a, ff);
            }
            if (! posat) continue;
            ++n;
            const double final = midi::segons (p, midi::ticks (p, c.pos) + (double) (t.ini + t.dur));
            if (final > c.fiVisible() + 1.0e-6) c.fi = final - c.pos;
        }
        return n;
    }

    int posaPerParts (const Projecte& p, Clip& c, const std::vector<TrosPart>& trossos, const std::function<int (Clip&, PartCanco, long long, long long)>& posa)
    {
        int n = 0;
        for (const auto& t : trossos)
        {
            if (! t.posa || t.dur <= 0 || posa (c, t.variacio, t.ini, t.ini + t.dur) == 0) continue;
            ++n;
            const double final = midi::segons (p, midi::ticks (p, c.pos) + (double) (t.ini + t.dur));
            if (final > c.fiVisible() + 1.0e-6) c.fi = final - c.pos;
        }
        return n;
    }
}
