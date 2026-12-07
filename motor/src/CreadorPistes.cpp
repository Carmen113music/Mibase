// 1.79: «Passa a pistes»: la proposta del Creador, al projecte obert (una pista MIDI per instrument, la pista d'Acords
// i les parts a la regla). Les notes són les mateixes que se senten en escoltar-la.

#include "mibase/Creador.h"
#include "mibase/Edicio.h"
#include "mibase/Midi.h"

#include <algorithm>

namespace mibase::creador
{
    ResultatPistes passaAPistes (Projecte& p, const Proposta& r, double compas0, const std::vector<Pista>& plantilles, bool posaTempo)
    {
        ResultatPistes res;
        if (r.parts.empty()) return res;
        if (posaTempo)
        {
            p.tempo = r.bpm;
            p.compasNum = 4;
            p.compasDen = 4;
            p.tonalitat.to = ((r.to % 12) + 12) % 12;
            p.tonalitat.escala = r.menor ? 1 : 0;
            p.tonalitatAuto = false;
        }
        for (auto& pt : r.parts) res.compassos += std::max (1, pt.compassos);
        const double ini = edicio::segonsDeCompas (p, compas0), fi = edicio::segonsDeCompas (p, compas0 + res.compassos);
        // els ticks del Creador (120 per temps) als del projecte (960 per negra)
        const long long factor = ticksPerNegra / musics::ticksTemps;
        const auto notes = notesPerPaper (r, -1);
        for (int paper = 0; paper < (int) notes.size(); ++paper)   // 1.81: tants músics com hi hagi
        {
            const auto& nn = notes[(size_t) paper];
            if (nn.empty()) continue;
            const Pista pl = paper < (int) plantilles.size() ? plantilles[(size_t) paper] : Pista {};
            std::vector<int> kit;
            for (auto& f : pl.files) kit.push_back (f.nota);
            auto& t = edicio::afegeixPista (p, nomMusic (r, paper), "midi");
            const auto id = t.id, nom = t.nom;
            const int color = t.color;
            t = pl;                          // l'instrument, el preset, el kit...
            t.id = id; t.nom = nom; t.color = color; t.tipus = "midi";
            t.clips.clear();
            auto c = midi::clipNou (ini, fi);
            for (auto& x : nn)
            {
                Nota n;
                n.ini = x.tick * factor;
                n.dur = std::max<long long> (1, (long long) x.durada * factor);
                n.to = paper == PaperBateria && ! kit.empty() ? notaDeKit (x.nota, kit) : x.nota;
                n.vel = std::clamp (x.vel, 1, 127);
                if (n.to < 0 || n.to > 127) continue;
                c.notes.push_back (n);
            }
            std::sort (c.notes.begin(), c.notes.end(), [] (const Nota& a, const Nota& b) { return a.ini < b.ini; });
            t.clips.push_back (c);
            ++res.pistes;
        }
        // la pista d'Acords: un acord per compàs (els iguals seguits, junts) i les parts a la regla
        double c = compas0;
        for (auto& pt : r.parts)
        {
            const int n = std::max (1, pt.compassos);
            edicio::creaPart (p, pt.nom, c, c + n, 0);
            ++res.parts;
            int k = 0;
            while (k < n)
            {
                std::string acord;
                if (! pt.graus.empty()) acord = acordDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, r.menor);
                int k2 = k + 1;
                while (k2 < n && ! pt.graus.empty() && acordDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k2)], r.to, r.menor) == acord) ++k2;
                if (! acord.empty() && edicio::posaAcord (p, edicio::segonsDeCompas (p, c + k), edicio::segonsDeCompas (p, c + k2), acord) >= 0) ++res.acords;
                k = k2;
            }
            c += n;
        }
        return res;
    }
}
