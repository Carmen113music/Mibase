// 1.117: la sessió del Song Creator es desa amb el projecte.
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
    }
}
