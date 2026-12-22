// 1.119: patrons apresos per Mibase de les cançons de la biblioteca.
#include "mibase/PatronsApresos.h"
namespace
{
    mibase::lector::EstadistiquesAcomp acompDeProva (std::initializer_list<std::pair<int, double>> cops, double sostingut, int compassos = 8)
    {
        mibase::lector::EstadistiquesAcomp e;
        e.compassos = compassos; e.ambSo = compassos;
        for (auto [i, f] : cops) e.atac[(size_t) i] = f * compassos;
        e.sostingut = sostingut * compassos;
        e.nivell = 0.6 * compassos;
        return e;
    }

    void proves1119()
    {
        namespace ap = mibase::apres;
        namespace gt = mibase::guitarra;
        prova ("Après per Mibase: rasgueig i piano d'una part (1.119)", []
        {
            // corxeres: el 1 i el 3 forts, contratemps fluixos, sostingut
            auto e = acompDeProva ({ { 0, 1.0 }, { 2, 0.4 }, { 4, 0.6 }, { 6, 0.4 }, { 8, 1.0 }, { 10, 0.4 }, { 12, 0.6 }, { 14, 0.4 } }, 0.7);
            auto g = ap::rasgueig (e, "apres:x", "Prova · Tornada");
            comprova (g.has_value() && g->pasTicks == 480 && g->passos.size() == 8, "a corxeres (8 passos)");
            if (g) comprova (gt::textPassos (g->passos) == "D> u D u D> u D u", "avall als temps, amunt als contratemps, accents: " + gt::textPassos (g->passos));
            if (g) comprova (g->grup == std::string (ap::grup) && g->nom == "Prova · Tornada" && gt::llegeixPassos (gt::textPassos (g->passos)) == g->passos, "nom, carpeta i es torna a llegir igual");
            // semicorxeres, tallat: amb «!» i silencis
            auto t = acompDeProva ({ { 0, 1.0 }, { 3, 0.8 }, { 6, 0.9 }, { 10, 0.7 }, { 12, 0.9 } }, 0.1);
            auto g2 = ap::rasgueig (t, "apres:y", "Y");
            comprova (g2.has_value() && g2->pasTicks == 240 && g2->passos.size() == 16, "a semicorxeres (16 passos)");
            if (g2) comprova (gt::textPassos (g2->passos).rfind ("D>! _ _ U!", 0) == 0 && g2->passos[1].cop == gt::Cop::Silenci, "tallat: «!» i silencis: " + gt::textPassos (g2->passos));
            // poc so o un sol cop: res
            comprova (! ap::rasgueig (acompDeProva ({ { 0, 1.0 } }, 0.5), "a", "a").has_value(), "un sol cop: cap patró");
            comprova (! ap::rasgueig (mibase::lector::EstadistiquesAcomp {}, "a", "a").has_value(), "sense so: cap patró");
            // piano
            auto p = ap::basePiano (e, "apres:xp", "Prova · Tornada");
            comprova (p.has_value() && p->dreta == "C C C C C C C C" && p->esquerra == "R . R ." && p->pedal == 1 && p->gate > 0.9, "el piano: acords als cops, fonamental al 1 i al 3, pedal");
            auto p2 = ap::basePiano (t, "apres:yp", "Y");
            comprova (p2.has_value() && p2->dreta.rfind ("C . . C", 0) == 0 && p2->pedal == 0 && p2->gate < 0.5, "tallat: curt i sense pedal");
        });

        prova ("Après per Mibase: de la biblioteca als menús (1.119)", []
        {
            mibase::cancons::Biblioteca b;
            auto fitxa = [] (const std::string& fitxer, const std::string& titol)
            {
                mibase::cancons::Fitxa f;
                f.fitxer = fitxer; f.meta.titol = titol; f.analitzada = true;
                f.acomp["Estrofa"] = acompDeProva ({ { 0, 1.0 }, { 4, 0.5 }, { 8, 1.0 }, { 12, 0.5 } }, 0.8);
                f.acomp["Tornada"] = acompDeProva ({ { 0, 1.0 }, { 2, 0.6 }, { 4, 1.0 }, { 6, 0.6 }, { 8, 1.0 }, { 10, 0.6 }, { 12, 1.0 }, { 14, 0.6 } }, 0.5);
                f.acomp["Pont"] = f.acomp["Estrofa"];   // el mateix que l'estrofa: només un cop
                return f;
            };
            b.cancons.push_back (fitxa ("D:/Musica/zeta.mp3", "Zeta"));
            b.cancons.push_back (fitxa ("D:/Musica/alfa.mp3", "Alfa"));
            auto nova = fitxa ("D:/Musica/nova.mp3", "Nova"); nova.analitzada = false; b.cancons.push_back (nova);
            auto tres = fitxa ("D:/Musica/vals.mp3", "Vals"); tres.tempsPerCompas = 3; b.cancons.push_back (tres);
            const auto r = ap::dela (b);
            comprova (r.guitarra.size() == 4 && r.piano.size() == 4, "2 cançons × 2 rasgueigs diferents (sense les no analitzades ni el 3/4)");
            if (r.guitarra.size() == 4) comprova (r.guitarra[0].nom == "Alfa · Estrofa" && r.guitarra[3].nom == "Zeta · Tornada", "per ordre de títol");
            comprova (ap::dela (b).guitarra[0].id == r.guitarra[0].id, "l'id no canvia (els blocs el troben)");
            const auto abans = gt::patrons().size();
            ap::posa (r);
            comprova (gt::patrons().size() == abans + 4 && gt::patro (r.guitarra[1].id) != nullptr, "als patrons de guitarra, i patro() els troba");
            comprova (mibase::piano::patro (r.piano[0].id) != nullptr && gt::patro (r.piano[0].id) != nullptr && gt::patro (r.piano[0].id)->piano, "els de piano també");
            comprova (gt::patro (r.guitarra[1].id + "~tornada") != nullptr, "i les variacions per part");
            {
                mibase::creador::Proposta pr; pr.bpm = 110;
                const auto v = mibase::creador::patronsGuitarra (pr, mibase::creador::PaperAcords);
                comprova (! v.empty() && std::none_of (v.begin(), v.end(), [] (auto& x) { return x.first.rfind ("apres:", 0) == 0; }),
                          "el Song Creator no els tria sol (de moment)");
            }
            // moltes cançons: carpetes de 40
            for (int k = 0; k < 30; ++k) b.cancons.push_back (fitxa ("D:/M/" + std::to_string (k) + ".mp3", "Cançó " + std::to_string (100 + k)));
            const auto m = ap::dela (b);
            std::vector<std::string> grups;
            for (auto& x : m.guitarra) if (std::find (grups.begin(), grups.end(), x.grup) == grups.end()) grups.push_back (x.grup);
            comprova (m.guitarra.size() == 64 && grups.size() == 2 && grups[0].rfind ("Après per Mibase (", 0) == 0, "64 rasgueigs en 2 carpetes: " + (grups.empty() ? std::string() : grups[0]));
            ap::posa ({});
            comprova (gt::patrons().size() == abans && gt::patro (r.guitarra[1].id) == nullptr, "i es poden treure");
        });
    }
}
