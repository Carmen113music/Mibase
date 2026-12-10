// 1.82: cada instrument que es demana és un músic amb el seu nom; «Comença...» és la intro; «només el bombo»; com a màxim 4:30.
namespace
{
    void proves182()
    {
        using namespace mibase;
        prova ("1.82 Creador: la frase d'en Roger (intro, pont només amb el bombo, músics amb nom)", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            auto afegeix = [&] (musics::Rol rol, const char* instrument, std::vector<NotaMsty> notes)
            {
                for (auto* part : { "Intro", "Groove 1", "Groove 2" })
                {
                    musics::Music m;
                    const auto d = mstyDeProva (0, 480, notes);
                    musics::llegeixMsty (d.data(), d.size(), m, true);
                    m.rol = rol; m.estil = "Pop"; m.variant = "Gran"; m.part = part; m.instrument = instrument;
                    bib->musics.push_back (m);
                }
            };
            afegeix (musics::Rol::Bateria, "Drummer", { { 0, 36, 100, 20, 0x40 }, { 240, 38, 100, 20, 0x40 }, { 120, 42, 80, 20, 0x40 } });
            afegeix (musics::Rol::Baix, "Bass", { { 0, 36, 90, 400, 0x70 } });
            afegeix (musics::Rol::Ritme, "Guitar Picking", { { 60, 64, 80, 50, 0x70 } });
            afegeix (musics::Rol::Ritme, "Acoustic Guitar Strum", { { 180, 55, 80, 50, 0x70 } });
            afegeix (musics::Rol::Ritme, "Rock Organ", { { 300, 48, 80, 50, 0x70 } });   // 1.92: les guitarres de Jammer ja no compten
            musics::posaActual (bib);   // no hi ha cap pianista: el piano toca amb el patró d'un altre (l'orgue)
            cancons::Biblioteca b;
            const auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 ballable i emotiva. Comen\xC3\xA7" "a suau amb bateria i pads i veu, a l'estrofa hi ha una guitarra arpegiada "
                                                "i un piano marcant acords ademes del pad, hi ha un pont que es queda nom\xC3\xA9s amb el bombo de bateria i la veu "
                                                "i dona pas a l'a tornada amb bateria amb ritme a bombo i caixa", b);
            comprova (p.parts.count ("Intro") && p.parts.at ("Intro").intensitat < 0.0, "«Comença suau» és la intro");
            comprova (p.global.instruments.empty(), "res per a tota la cançó (els pads són de la intro)");
            comprova (p.parts.count ("Pont") && p.parts.at ("Pont").com.count ("peces") && p.parts.at ("Pont").com.at ("peces") == "bombo", "pont: només el bombo");
            comprova (p.parts.count ("Tornada") && ! p.parts.at ("Tornada").com.count ("peces"), "tornada: tota la bateria");
            std::mt19937 at (3);
            const auto r = creador::proposa (b, p, at);
            const double d = creador::duradaSegons (r);
            comprova (d >= creador::duradaMinima && d <= creador::duradaMaxima, "entre 2:30 i 4:30 (" + std::to_string ((int) d) + " s)");
            std::set<std::string> noms;
            for (auto& e : r.extres) noms.insert (e.nom);
            comprova (noms.count ("Guitarra arpegiada") && noms.count ("Piano") && noms.count ("Pad"), "músics amb nom: guitarra arpegiada, piano i pad");
            const auto nomAcords = creador::nomMusic (r, creador::PaperAcords);
            comprova (nomAcords.rfind ("Orgue", 0) == 0, "l'Acords de la resta de parts es diu com el seu instrument (" + nomAcords + ")");
            {
                int arp = -1;
                for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].nom == "Guitarra arpegiada") arp = (int) k + creador::numPapers;
                comprova (arp > 0 && creador::esGuitarraMibase (r, arp), "1.92: la guitarra arpegiada toca amb un patró de Mibase");
            }
            const auto notes = creador::notesPerPaper (r, -1);
            std::vector<std::pair<int64_t, int64_t>> llocs;
            int64_t t = 0;
            for (auto& pt : r.parts) { llocs.push_back ({ t, t + (int64_t) pt.compassos * musics::ticksCompas }); t += (int64_t) pt.compassos * musics::ticksCompas; }
            auto a = [&] (const musics::NotaSona& x, const char* nom)
            { for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == nom && x.tick >= llocs[i].first && x.tick < llocs[i].second) return true; return false; };
            int bomboPont = 0, altresPont = 0, charlesTornada = 0;
            for (auto& x : notes[creador::PaperBateria])
            {
                if (a (x, "Pont")) { if (x.nota == 36) ++bomboPont; else ++altresPont; }
                if (a (x, "Tornada") && x.nota == 42) ++charlesTornada;
            }
            comprova (bomboPont > 0 && altresPont == 0, "pont: el bombo i res més de la bateria");
            comprova (charlesTornada > 0, "tornada: la bateria sencera");
            int piano = -1;
            for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].nom == "Piano") piano = (int) k + creador::numPapers;
            int pianoEstrofa = 0;
            if (piano > 0) for (auto& x : notes[(size_t) piano]) pianoEstrofa += a (x, "Estrofa");
            comprova (pianoEstrofa > 0, "el piano toca a l'estrofa (amb el patró d'un altre músic)");
            std::string tot;
            for (auto& l : creador::entes (r, p)) tot += l + "\n";
            comprova (tot.find ("Pont: nom\xC3\xA9s el bombo") != std::string::npos, "què he entès: el pont, només el bombo");
            comprova (tot.find ("piano (amb el patr\xC3\xB3 de") != std::string::npos, "què he entès: el piano diu de qui fa servir el patró (" + tot + ")");
            musics::posaActual (nullptr);
        });

        prova ("1.82 Creador: el nom de l'instrument de cada músic", []
        {
            comprova (creador::nomInstrument ("Acoustic Guitar Strum") == "Guitarra rasguejada", "rasguejada");
            comprova (creador::nomInstrument ("Acoustic Grand Piano") == "Piano", "piano");
            comprova (creador::nomInstrument ("Electric Piano") == "Piano el\xC3\xA8" "ctric", "piano elèctric");
            comprova (creador::nomInstrument ("Rock Organ") == "Orgue", "orgue");
            comprova (creador::nomInstrument ("Bass").empty(), "no se sap: buit");
        });

        prova ("1.82 Creador: com a màxim 4:30", []
        {
            creador::Proposta r;
            r.bpm = 80.0;
            for (auto* n : { "Intro", "Estrofa", "Tornada", "Estrofa", "Tornada", "Pont", "Tornada", "Tornada", "Final" })
            { creador::Part pt; pt.nom = n; pt.compassos = 24; r.parts.push_back (pt); }
            creador::retallaMaxim (r);
            comprova (creador::duradaSegons (r) <= creador::duradaMaxima, "retallada (" + std::to_string ((int) creador::duradaSegons (r)) + " s)");
            comprova (r.parts.front().nom == "Intro" && r.parts.back().nom == "Final", "la intro i el final hi són");
            std::set<std::string> n;
            for (auto& pt : r.parts) n.insert (pt.nom);
            comprova (n.count ("Estrofa") && n.count ("Tornada") && n.count ("Pont"), "cada part hi és com a mínim una vegada");
        });
    }
}
