// 1.117: la sessió del Song Creator es desa amb el projecte; les notes escrites segueixen la pista d'Acords.
#include "mibase/SegueixAcords.h"
namespace
{
    void proves1117()
    {
        namespace cr = mibase::creador;
        prova ("Song Creator: la sessió es desa i es torna a llegir igual (1.117)", []
        {
            cr::Peticio pt;
            pt.estils = { "Indie", "Rock" };
            pt.etiquetes = { { "himne", 0.8 }, { "íntima", -0.4 } };
            pt.tempo = 0.73;
            pt.global.sense = { "bateria" };
            pt.parts["Intro"].instruments = { "piano", "veus" };
            pt.parts["Intro"].com["pads"] = "greu";
            pt.tempoDemanat = true;

            cr::Proposta r;
            r.bpm = 132.5; r.to = 9; r.menor = true; r.cadenatTon = true;
            r.groove.hiHa = true; r.groove.bateria[0][0] = 110; r.groove.baix[0] = 0; r.groove.baix[8] = 7; r.groove.origen = "Gun";
            r.banda = "Rock|Straight"; r.fonts[1] = "-"; r.musicsBanda[2] = "Acoustic Grand Piano";
            r.sons[0].instrument = "intern:bateria"; r.sons[0].kit = "Rock"; r.sons[1].instrument = "sinte:subbass"; r.sons[1].estat = "x=1";
            cr::Part a;
            a.nom = "Intro"; a.compassos = 4; a.graus = { "vi", "IV" }; a.acords = { "F#m", "D" }; a.cadenat = true; a.intensitat = 0;
            a.calla[0] = true; a.pads = true; a.variant[2] = 3; a.musicPart[3] = "Clean Guitar"; a.intensitatPaper[1] = 2;
            a.arr.entra[0] = 2; a.arr.paro = 8; a.arr.pujada = true; a.arr.anticipa = 15; a.arr.cancons = 5;
            cr::Part b;
            b.nom = "Tornada"; b.compassos = 8; b.graus = { "I", "V", "vi", "IV" }; b.acords = { "A", "E", "F#m", "D" }; b.intensitat = 3;
            r.parts = { a, b };
            cr::Extra e; e.nom = "Veu"; e.rol = 2; e.font = "-"; e.parts = { "Tornada" }; e.so.instrument = "gm:54";
            r.extres.push_back (e);
            cr::Proposta::BaixApres ba; ba.nota[0] = 0; ba.nota[4] = -128; ba.atac[0] = 100; ba.pes = 2.5; ba.origen = "X";
            r.baixosApresos.push_back (ba);
            r.veu.major["Tornada"].notes = 40; r.veu.major["Tornada"].graus[4] = 12; r.veu.cancons = 3;
            r.acomp["Estrofa"].compassos = 16; r.acomp["Estrofa"].atac[2] = 0.5;
            r.guitarres["acords"] = { "rock8", false };
            r.paraules = "indie himne"; r.cancons = 7; r.avis = "Poques cançons";

            const auto text = cr::sessioAText ("una cançó «indie», força canyera", pt, r);
            std::string frase2; cr::Peticio pt2; cr::Proposta r2;
            comprova (cr::sessioDeText (text, frase2, pt2, r2), "es torna a llegir");
            comprova (cr::sessioAText (frase2, pt2, r2) == text, "llegida i tornada a escriure, és idèntica");
            comprova (frase2 == "una cançó «indie», força canyera", "la frase (amb accents)");
            comprova (r2.parts.size() == 2 && r2.parts[0].arr.paro == 8 && r2.parts[0].variant.at (2) == 3
                      && r2.parts[0].musicPart.at (3) == "Clean Guitar" && r2.parts[1].acords[3] == "D", "les parts, l'arranjament i els acords");
            comprova (r2.bpm == 132.5 && r2.to == 9 && r2.menor && r2.cadenatTon && r2.groove.baix[8] == 7 && r2.groove.bateria[0][0] == 110,
                      "tempo, tonalitat, cadenats i groove");
            comprova (r2.sons[1].instrument == "sinte:subbass" && r2.sons[1].estat == "x=1" && r2.extres.size() == 1 && r2.extres[0].rol == 2,
                      "els sons i els músics extres");
            comprova (r2.guitarres.at ("acords").patro == "rock8" && ! r2.guitarres.at ("acords").soAuto && r2.veu.major.at ("Tornada").graus[4] == 12,
                      "les guitarres i el que s'ha après de les cançons");
            comprova (pt2.etiquetes.size() == 2 && pt2.parts.at ("Intro").com.at ("pads") == "greu" && pt2.tempo == 0.73, "la petició");

            // un text dolent no toca res
            std::string f3 = "queda"; cr::Proposta r3; r3.bpm = 99.0; cr::Peticio p3;
            comprova (! cr::sessioDeText ("{no és json", f3, p3, r3) && f3 == "queda" && r3.bpm == 99.0, "un text que no s'entén no esborra res");
            // un text d'una versió futura amb camps que no coneixem: es llegeix el que se sap
            comprova (cr::sessioDeText (R"({"frase":"x","proposta":{"bpm":"no és un número","to":4,"nou":1}})", f3, p3, r3)
                      && f3 == "x" && r3.to == 4 && r3.bpm == 120.0, "camps estranys: es llegeix el que es pot");

            // amb el projecte: es desa dins el .mibase i es torna a llegir
            namespace fs = std::filesystem;
            const auto dir = fs::temp_directory_path() / "mibase_prova_1117";
            fs::remove_all (dir);
            fs::create_directories (dir);
            mibase::Projecte q;
            q.nom = "Prova";
            q.songCreator = text;
            comprova (mibase::disc::desa (dir / "p.mibase", q, "2026-12-21T19:00:00", "2026-12-21 190000", false).correcte, "desa el projecte");
            const auto llegit = mibase::disc::llegeix (dir / "p.mibase");
            std::string f4; cr::Peticio p4; cr::Proposta r4;
            comprova (llegit.has_value() && cr::sessioDeText (llegit->songCreator, f4, p4, r4) && cr::sessioAText (f4, p4, r4) == text,
                      "el projecte desat i obert porta la mateixa sessió");
            mibase::Projecte buit;
            comprova (mibase::disc::desa (dir / "b.mibase", buit, "2026-12-21T19:00:00", "2026-12-21 190000", false).correcte, "desa un projecte sense sessió");
            const auto l2 = mibase::disc::llegeix (dir / "b.mibase");
            comprova (l2.has_value() && l2->songCreator.empty(), "sense sessió, no n'hi ha");
            fs::remove_all (dir);
        });

        prova ("Song Creator: el Desfés de l'estudi no toca la sessió (1.117)", []
        {
            mibase::Projecte q;
            mibase::edicio::Desfes d;
            q.songCreator = "A";
            d.abans (q);
            mibase::edicio::afegeixPista (q, "X", "midi");
            q.songCreator = "B";
            comprova (d.desfes (q) && q.pistes.empty() && q.songCreator == "B", "desfer treu la pista però deixa la sessió d'ara");
            comprova (d.refes (q) && q.pistes.size() == 1 && q.songCreator == "B", "refer també");
        });

        prova ("Segueix els acords: on va cada nota (1.117)", []
        {
            namespace sg = mibase::segueix;
            comprova (sg::mouNota (64, "C", "Am") == 60 && sg::mouNota (67, "C", "Am") == 64 && sg::mouNota (60, "C", "Am") == 57,
                      "C → Am: E→C, G→E, C→A (cap a la més propera)");
            comprova (sg::mouNota (36, "C", "F") == 41 && sg::mouNota (36, "C", "G") == 31, "el baix: l'arrel a l'arrel (C2 → F2, C2 → G1)");
            comprova (sg::mouNota (72, "Am", "A") == 73 && sg::mouNota (61, "A", "Am") == 60, "la tercera menor ↔ major");
            comprova (sg::mouNota (70, "C7", "F") == 65 && sg::mouNota (70, "C7", "G7") == 65, "la setena: a l'arrel si no n'hi ha, a la setena si n'hi ha");
            comprova (sg::mouNota (62, "C", "G") == 57, "una nota de pas guarda la distància amb l'arrel (la novena)");
            mibase::Tonalitat doMajor;   // C major
            comprova (sg::mouNota (65, "Am", "F") == 61 && sg::mouNota (65, "Am", "F", &doMajor) != 61 && mibase::harmonia::aEscala (sg::mouNota (65, "Am", "F", &doMajor), doMajor),
                      "amb la tonalitat, la nota de pas no en surt");
            comprova (sg::mouNota (64, "C", "???") == 64 && sg::mouNota (64, "C", "C") == 64, "un acord que no s'entén o el mateix: no es mou");
            comprova (sg::mouNota (66, "D7", "Dm7") == 65 && sg::mouNota (72, "Dm7", "Bbmaj7") == 69, "acords de quatre notes");
        });

        prova ("Segueix els acords: al projecte, i els retocs a mà (1.117)", []
        {
            namespace sg = mibase::segueix;
            namespace ed = mibase::edicio;
            mibase::Projecte p;
            p.tempo = 120.0;
            ed::posaAcord (p, ed::segonsDeCompas (p, 1.0), ed::segonsDeCompas (p, 2.0), "C");
            ed::posaAcord (p, ed::segonsDeCompas (p, 2.0), ed::segonsDeCompas (p, 3.0), "G");
            auto& t = ed::afegeixPista (p, "Piano", "midi");
            const auto id = t.id;
            auto c = mibase::midi::clipNou (ed::segonsDeCompas (p, 1.0), ed::segonsDeCompas (p, 3.0));
            const long long compas = 4 * mibase::ticksPerNegra;
            for (int n : { 60, 64, 67 }) c.notes.push_back ({ 0, compas, n, 90, 0 });
            for (int n : { 59, 62, 67 }) c.notes.push_back ({ compas, compas, n, 90, 0 });
            c.notes.push_back ({ compas - 120, 240, 55, 90, 0 });   // s'avança una mica al G
            t.clips.push_back (c);
            auto pista = [&]() -> mibase::Pista& { for (auto& x : p.pistes) if (x.id == id) return x; return p.pistes[0]; };
            auto tons = [&] (long long ini) { std::vector<int> v; for (auto& n : pista().clips[0].notes) if (n.ini == ini) v.push_back (n.to); std::sort (v.begin(), v.end()); return v; };

            comprova (! sg::actualitza (p) && ! pista().clips[0].segueix.actiu, "sense «segueix els acords», res");
            pista().segueixAcords = true;
            sg::actualitza (p);
            comprova (pista().clips[0].segueix.actiu && tons (0) == std::vector<int> ({ 60, 64, 67 }), "en encendre-ho, comença a seguir (sense moure res)");
            // canvio el primer acord: C → Am
            const int pa = ed::pistaAcords (p);
            for (auto& k : p.pistes[(size_t) pa].clips) if (k.acord == "C") k.acord = "Am";
            comprova (sg::actualitza (p), "en canviar un acord, les notes es mouen");
            comprova (tons (0) == std::vector<int> ({ 57, 60, 64 }), "C E G → A C E");
            comprova (tons (compas) == std::vector<int> ({ 59, 62, 67 }), "el segon compàs (G) no es toca");
            comprova (tons (compas - 120) == std::vector<int> ({ 55 }), "la nota que s'avança va amb el G");
            // un retoc a mà: passa a ser l'original
            for (auto& n : pista().clips[0].notes) if (n.ini == 0 && n.to == 64) n.to = 65;
            comprova (! sg::actualitza (p) && tons (0) == std::vector<int> ({ 57, 60, 65 }), "el retoc es queda");
            for (auto& k : p.pistes[(size_t) pa].clips) if (k.acord == "Am") k.acord = "F";
            sg::actualitza (p);
            comprova (tons (0) == std::vector<int> ({ 53, 57, 60 }) || tons (0) == std::vector<int> ({ 53, 57, 62 }),
                      "i el retoc segueix el canvi següent (el fa de pas, dins la tonalitat)");
            // es desa i s'obre igual, i continua seguint
            namespace fs = std::filesystem;
            const auto dir = fs::temp_directory_path() / "mibase_prova_1117b";
            fs::remove_all (dir);
            fs::create_directories (dir);
            comprova (mibase::disc::desa (dir / "p.mibase", p, "2026-12-21T19:00:00", "2026-12-21 190000", false).correcte, "desa");
            auto q = mibase::disc::llegeix (dir / "p.mibase");
            comprova (q.has_value(), "llegeix");
            if (q.has_value())
            {
                mibase::Pista* tq = nullptr;
                for (auto& x : q->pistes) if (x.id == id) tq = &x;
                comprova (tq != nullptr && tq->clips[0].segueix == pista().clips[0].segueix && ! sg::actualitza (*q), "obert, igual i sense canvis");
                for (auto& k : q->pistes[(size_t) ed::pistaAcords (*q)].clips) if (k.acord == "G") k.acord = "Em";
                comprova (sg::actualitza (*q), "obert, continua seguint els acords");
            }
            fs::remove_all (dir);
        });

        prova ("Segueix els acords: «Passa a pistes» del Creador (1.117)", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            musics::posaActual (bib);
            creador::Proposta r;
            r.bpm = 100.0; r.to = 0; r.menor = false;
            creador::Part a; a.nom = "Estrofa"; a.compassos = 4; a.graus = { "I", "V", "vi", "IV" }; a.intensitat = 1;
            r.parts = { a };
            cancons::Biblioteca cb;
            creador::Peticio pt;
            std::mt19937 at (5);
            creador::dauGroove (r, cb, pt, at);
            Projecte p;
            creador::passaAPistes (p, r, 1.0, std::vector<Pista> ((size_t) creador::numMusics (r)), true);
            const Pista* baix = nullptr;
            const Pista* bat = nullptr;
            for (auto& t : p.pistes) { if (t.nom == "Baix") baix = &t; if (t.nom == "Bateria") bat = &t; }
            comprova (baix != nullptr && baix->segueixAcords && baix->clips[0].segueix.actiu && ! baix->clips[0].notes.empty(), "el baix segueix la pista d'Acords");
            comprova (bat == nullptr || ! bat->segueixAcords, "la bateria no");
            if (baix != nullptr && ! baix->clips[0].notes.empty())
            {
                const auto id = baix->id;
                auto primera = [&]() { for (auto& t : p.pistes) if (t.id == id) return t.clips[0].notes[0].to; return -1; };
                const int abans = primera();
                comprova (((abans % 12) + 12) % 12 == 0, "la primera nota del baix és un do (C)");
                for (auto& k : p.pistes[(size_t) edicio::pistaAcords (p)].clips) if (k.acord == "C") { k.acord = "D"; break; }
                mibase::segueix::actualitza (p);
                comprova (((primera() % 12) + 12) % 12 == 2, "canvio C per D a la pista d'Acords: el baix toca re (D)");
            }
            musics::posaActual (nullptr);
        });
    }
}
