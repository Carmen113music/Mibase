// 1.133: patrons per parts de la cançó
#include "mibase/PatronsPerParts.h"
namespace
{
    void proves1133()
    {
        namespace gt = mibase::guitarra;
        using mibase::PartCanco;
        prova ("Patrons: els noms de les parts i la variació de cadascuna (1.133)", []
        {
            comprova (std::string (mibase::nomPart (PartCanco::PreTornada)) == "Pont" && std::string (mibase::nomPart (PartCanco::Pont)) == "C", "Pont i C");
            comprova (std::string (mibase::sufixPart (PartCanco::PreTornada)) == "pretornada" && std::string (mibase::sufixPart (PartCanco::Pont)) == "pont",
                      "per dins, igual que abans (els projectes desats)");
            const std::vector<std::pair<const char*, PartCanco>> v = {
                { "Intro", PartCanco::Estrofa }, { "Estrofa", PartCanco::Estrofa }, { "ESTROFA 2", PartCanco::Estrofa }, { "Pont", PartCanco::PreTornada },
                { "Pre-tornada", PartCanco::PreTornada }, { "Pre Chorus", PartCanco::PreTornada }, { "Tornada", PartCanco::Tornada }, { "Tornada final", PartCanco::Tornada },
                { "2a tornada", PartCanco::Tornada }, { "Solo", PartCanco::Tornada }, { "Interludi", PartCanco::Estrofa }, { "C", PartCanco::Pont }, { "D", PartCanco::Pont },
                { "F 2", PartCanco::Pont }, { "Bridge", PartCanco::Pont }, { "Final", PartCanco::Original }, { "Cosa rara", PartCanco::Original }, { "", PartCanco::Original } };
            for (auto& [n, p] : v) comprova (gt::variacioPerPart (n) == p, std::string ("«") + n + "»");
        });

        prova ("Patrons: posa'l per parts (1.133)", []
        {
            Projecte p;
            p.tempo = 120.0;
            mibase::edicio::afegeixPista (p, "Guitarra", "midi");
            auto& t = p.pistes.back();
            t.clips.push_back (mibase::midi::clipNou (0.0, 8.0));   // 4 compassos
            const long long tc = 3840;
            p.parts.push_back ({ "m2", "Tornada", 4, 8 });
            p.parts.push_back ({ "m1", "Estrofa", 0, 4 });
            p.parts.push_back ({ "m3", "C", 8, 12 });
            auto v = gt::trossosPerParts (p, t, t.clips[0]);
            comprova (v.size() == 3 && v[0].nom == "Estrofa" && v[1].ini == 4 * tc && v[1].dur == 4 * tc && v[2].variacio == PartCanco::Pont, "totes les parts, per ordre");
            auto fes = [] (PartCanco x, long long ini, long long dur) { return gt::blocDe (gt::patro (gt::idPart ("folk", x)), ini, dur, 0.0, 1, 88); };
            auto c = t.clips[0];
            v[2].posa = false;
            comprova (gt::posaPerParts (p, c, v, fes) == 2 && c.blocs.size() == 2 && gt::partDe (c.blocs[0].patro) == PartCanco::Estrofa
                      && gt::partDe (c.blocs[1].patro) == PartCanco::Tornada, "cada part amb la seva variació; les no triades, no");
            comprova (std::abs (c.fiVisible() - 16.0) < 1e-6, "el clip s'allarga fins on cal");

            // amb cadenat al mig de l'estrofa
            c = t.clips[0];
            auto fix = gt::blocDe (gt::patro ("balada"), tc, tc, 0.0, 1, 88);
            fix.fix = true;
            gt::posaBloc (c, fix);
            c.notes.push_back ({ tc + 10, 200, 61, 90, 0 });
            v[2].posa = true;
            comprova (gt::posaPerParts (p, c, v, fes) == 3 && c.blocs.size() == 5 && c.blocs[1] == fix && c.blocs[0].dur == tc && c.blocs[2].ini == 2 * tc && c.blocs[2].dur == 2 * tc
                      && c.notes.size() == 1, "el bloquejat (i les seves notes) no es toca");

            // 1.137: el Pont, segons el que ve després
            {
                Projecte q = p;
                q.parts.clear();
                q.parts.push_back ({ "a", "Estrofa", 0, 2 }); q.parts.push_back ({ "b", "Pont", 2, 4 }); q.parts.push_back ({ "c", "Estrofa 2", 4, 6 });
                q.parts.push_back ({ "d", "Pont", 6, 8 }); q.parts.push_back ({ "e", "Tornada", 8, 10 }); q.parts.push_back ({ "f", "Pre-tornada", 10, 12 });
                const auto w = gt::trossosPerParts (q, q.pistes.back(), q.pistes.back().clips[0]);
                comprova (w.size() == 6 && w[1].variacio == PartCanco::Original && w[3].variacio == PartCanco::PreTornada && w[5].variacio == PartCanco::PreTornada, "el Pont empeny només si ve una tornada");
            }

            // un altre clip a sobre de la tornada: no el trepitja
            t.clips.push_back (mibase::midi::clipNou (12.0, 20.0));
            v = gt::trossosPerParts (p, t, t.clips[0]);
            comprova (v.size() == 2 && v[1].ini + v[1].dur == 6 * tc, "arriba fins al clip següent");
            // parts solapades i sense parts
            p.parts.push_back ({ "m4", "Pont", 2, 5 });
            v = gt::trossosPerParts (p, t, t.clips[0]);
            bool be = ! v.empty();
            for (size_t i = 1; i < v.size(); ++i) be = be && v[i].ini >= v[i - 1].ini + v[i - 1].dur;
            comprova (be, "no se solapen");
            p.parts.clear();
            comprova (gt::trossosPerParts (p, t, t.clips[0]).empty(), "sense parts, res");
        });

        prova ("Patrons: posar-ne un al mig d'un de llarg no en deixa anar la cua (1.133)", []
        {
            const long long tc = 3840;
            Clip c = mibase::midi::clipNou (0.0, 16.0);
            gt::posaBloc (c, gt::blocDe (gt::patro ("folk"), 0, 8 * tc, 0.0, 1, 88));
            gt::posaBloc (c, gt::blocDe (gt::patro ("balada"), 2 * tc, tc, 0.0, 1, 88));
            comprova (c.blocs.size() == 3 && c.blocs[0].dur == 2 * tc && c.blocs[1].patro == "balada" && c.blocs[2].ini == 3 * tc && c.blocs[2].dur == 5 * tc
                      && c.blocs[2].patro == "folk" && c.blocs[2].passos == c.blocs[0].passos, "abans, el nou i després");
            // un patró de dos compassos: la cua continua pel segon
            Clip d = mibase::midi::clipNou (0.0, 16.0);
            auto dos = gt::blocDe (gt::patro ("folk"), 0, 4 * tc, 0.0, 1, 88);
            dos.passos = "D . . . . . . . U . . . . . . ."; dos.pasTicks = 480;
            gt::posaBloc (d, dos);
            gt::posaBloc (d, gt::blocDe (gt::patro ("balada"), 0 + tc, 0 + 2 * tc, 0.0, 1, 88));
            comprova (d.blocs.size() == 3 && d.blocs[2].ini == 3 * tc && d.blocs[2].passos == "U . . . . . . . D . . . . . . .", "el ritme continua on era");
        });

        prova ("Après per Mibase: el Pont i la C de les cançons van al seu lloc (1.133)", []
        {
            mibase::cancons::Biblioteca b;
            mibase::cancons::Fitxa f;
            f.fitxer = "D:/M/a.mp3"; f.meta.titol = "Alfa"; f.analitzada = true;
            f.clars["Estrofa"].e = acompDeProva ({ { 0, 1.0 }, { 8, 1.0 } }, 0.8);
            f.clars["Pont"].e = acompDeProva ({ { 0, 1.0 }, { 4, 0.6 }, { 8, 1.0 } }, 0.8);
            f.clars["C"].e = acompDeProva ({ { 0, 1.0 }, { 6, 0.6 }, { 8, 1.0 } }, 0.8);
            b.cancons.push_back (f);
            const auto r = mibase::apres::dela (b);
            bool pont = false, c = false;
            for (auto& x : r.variacionsGuitarra)
            {
                pont = pont || (x.nom == "Alfa · Pont" && x.id.find ("~pretornada") != std::string::npos);
                c = c || (x.nom == "Alfa · C" && x.id.find ("~pont") != std::string::npos);
            }
            comprova (pont && c, "Pont i C");
        });
    }
}
