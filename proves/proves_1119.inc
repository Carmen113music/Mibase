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

        prova ("Après per Mibase: un patró per cançó, les parts com a variacions, sense repetits (1.120)", []
        {
            mibase::cancons::Biblioteca b;
            auto fitxa = [] (const std::string& fitxer, const std::string& titol, bool semis)
            {
                mibase::cancons::Fitxa f;
                f.fitxer = fitxer; f.meta.titol = titol; f.analitzada = true;
                if (semis) f.acomp["Estrofa"] = acompDeProva ({ { 0, 1.0 }, { 3, 0.7 }, { 8, 1.0 }, { 11, 0.7 } }, 0.8);
                else f.acomp["Estrofa"] = acompDeProva ({ { 0, 1.0 }, { 4, 0.5 }, { 8, 1.0 }, { 12, 0.5 } }, 0.8);
                f.acomp["Tornada"] = acompDeProva ({ { 0, 1.0 }, { 2, 0.6 }, { 4, 1.0 }, { 6, 0.6 }, { 8, 1.0 }, { 10, 0.6 }, { 12, 1.0 }, { 14, 0.6 } }, 0.1);
                f.acomp["Intro"] = f.acomp["Tornada"];
                return f;
            };
            b.cancons.push_back (fitxa ("D:/Musica/zeta.mp3", "Zeta", true));
            b.cancons.push_back (fitxa ("D:/Musica/alfa.mp3", "Alfa", false));
            b.cancons.push_back (fitxa ("D:/Musica/beta.mp3", "Beta", false));   // el mateix rasgueig que Alfa: fora
            auto nova = fitxa ("D:/Musica/nova.mp3", "Nova", true); nova.analitzada = false; b.cancons.push_back (nova);
            auto tres = fitxa ("D:/Musica/vals.mp3", "Vals", true); tres.tempsPerCompas = 3; b.cancons.push_back (tres);
            const auto r = ap::dela (b);
            comprova (r.guitarra.size() == 2 && r.piano.size() == 2, "un per cançó, sense el repetit (Beta), ni la no analitzada, ni el 3/4");
            if (r.guitarra.size() == 2)
            {
                comprova (r.guitarra[0].nom == "Alfa" && r.guitarra[1].nom == "Zeta", "el nom és només el títol");
                comprova (r.guitarra[0].grup == "Après per Mibase: corxeres, obert" && r.guitarra[1].grup == "Après per Mibase: semicorxeres, obert",
                          "carpetes pel ritme: " + r.guitarra[0].grup + " / " + r.guitarra[1].grup);
            }
            comprova (r.variacionsGuitarra.size() == 4 && r.variacionsPiano.size() == 4, "les variacions: estrofa i tornada de cada cançó (la intro no té botó)");
            const auto abans = gt::patrons().size();
            ap::posa (r);
            comprova (gt::patrons().size() == abans + 2, "a la llista només hi ha les cançons");
            if (r.guitarra.size() == 2)
            {
                const auto* t = gt::patro (r.guitarra[0].id + "~tornada");
                comprova (t != nullptr && gt::textPassos (t->passos) == gt::textPassos (r.variacionsGuitarra[1].passos) && t->nom == "Alfa · Tornada",
                          "el botó «Tornada» és el ritme apres de la tornada");
                const auto* pt = gt::patro (r.guitarra[0].id + "~pretornada");
                comprova (pt != nullptr && pt->passos == gt::variacioPart (r.guitarra[0], mibase::PartCanco::PreTornada).passos, "una part que la cançó no té: la variació automàtica de sempre");
                const auto* pn = gt::patro (r.piano[0].id + "~tornada");
                comprova (pn != nullptr && pn->piano, "i el piano també té les seves variacions");
            }
            {
                mibase::creador::Proposta pr; pr.bpm = 110;
                const auto v = mibase::creador::patronsGuitarra (pr, mibase::creador::PaperAcords);
                comprova (! v.empty() && std::none_of (v.begin(), v.end(), [] (auto& x) { return x.first.rfind ("apres:", 0) == 0; }),
                          "el Song Creator no els tria sol (de moment)");
            }
            // moltes cançons diferents: carpetes de 40 per lletres
            std::mt19937 at (3);
            for (int k = 0; k < 60; ++k)
            {
                mibase::cancons::Fitxa f;
                f.fitxer = "D:/M/" + std::to_string (k) + ".mp3"; f.meta.titol = (k < 30 ? "A" : "M") + std::to_string (100 + k); f.analitzada = true;
                std::vector<std::pair<int, double>> c { { 0, 1.0 } };
                for (int i = 1; i < 16; ++i) if (at() % 2) c.push_back ({ i, 0.6 + 0.01 * (int) (at() % 30) });
                f.acomp["Estrofa"] = acompDeProva ({}, 0.8);
                for (auto [i, x] : c) f.acomp["Estrofa"].atac[(size_t) i] = x * 8;
                b.cancons.push_back (f);
            }
            const auto m = ap::dela (b);
            size_t max = 0;
            std::map<std::string, size_t> perGrup;
            for (auto& x : m.guitarra) max = std::max (max, ++perGrup[x.grup]);
            comprova (max <= 40 && m.guitarra.size() > 40, "cap carpeta passa de 40 (" + std::to_string (m.guitarra.size()) + " patrons, " + std::to_string (perGrup.size()) + " carpetes)");
            ap::posa ({});
            comprova (gt::patrons().size() == abans && (r.guitarra.empty() || gt::patro (r.guitarra[0].id + "~tornada") == nullptr), "i es poden treure");
        });
    }
}
