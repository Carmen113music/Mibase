// 1.97: el mapa de qui toca a cada compàs (veu, guitarra, piano, la resta, baix i bateria) i el que n'aprèn el Creador:
// quan entra la veu, si s'avança a la tornada i quan entren els acords.
namespace
{
    // la cançó del 1.96 amb el mapa: a l'estrofa la veu entra al 5è compàs, a la tornada s'avança (comença al temps 4
    // del compàs d'abans) i a la intro no hi ha acompanyament
    mibase::cancons::Fitxa canco197 (const std::string& titol)
    {
        using namespace mibase::lector;
        auto f = canco196 (titol);
        f.presencia.assign (80, CompasPresencia {});
        for (int k = 0; k < 80; ++k)
        {
            auto& c = f.presencia[(size_t) k];
            c.valid = true;
            c.nivell = { 3, 3, 0, presenciaDesconeguda, presenciaDesconeguda, 2 };
            if (k < 4) c.nivell[PResta] = 0;                                    // la intro: sense acompanyament
            const bool canta = (k >= 8 && k < 20) || (k >= 28 && k < 44) || (k >= 48 && k < 60) || k >= 60;
            if (canta) { c.nivell[PVeu] = 3; c.veu = 0x0fff; }
            if (k == 27 || k == 59) { c.nivell[PVeu] = 2; c.veu = 0xf000; }    // «i ara...» abans de la tornada
        }
        return f;
    }

    void proves197()
    {
        using namespace mibase;
        using namespace mibase::lector;

        prova ("1.97 Mapa: el nivell de cada instrument per setzenes i per compassos", []
        {
            // 16 compassos a 120 bpm (un temps cada 0,5 s), a 22 050 Hz
            const double fs = 22050.0;
            std::vector<double> temps;
            for (int i = 0; i <= 64; ++i) temps.push_back (i * 0.5);
            const size_t n = (size_t) (32.0 * fs);
            std::vector<float> veu (n, 0.0f), gtr (n, 0.0f), soroll (n, 0.0f);
            auto seg = [&] (double t) { return (size_t) (t * fs); };
            for (size_t i = seg (4 * 2.0 + 1.5); i < seg (8 * 2.0); ++i) veu[i] = 0.3f * (float) std::sin (2.0 * 3.14159265 * 220.0 * i / fs);   // des del temps 4 del compàs 4
            for (size_t i = seg (8 * 2.0); i < n; ++i) gtr[i] = 0.2f * (float) std::sin (2.0 * 3.14159265 * 330.0 * i / fs);
            for (size_t i = 0; i < n; ++i) soroll[i] = 0.0005f * (float) std::sin (2.0 * 3.14159265 * 50.0 * i / fs);                   // la fuita: molt fluixa
            for (size_t i = seg (4 * 2.0); i < seg (4 * 2.0 + 1.5); ++i) veu[i] = soroll[i];
            const auto nv = nivellPerSetzenes (veu.data(), veu.size(), fs, temps);
            comprova (nv.size() == 64 * 4, "una dada per setzena");
            std::array<std::vector<uint8_t>, numFontsPresencia> niv;
            niv[PVeu] = nv;
            niv[PGuitarra] = nivellPerSetzenes (gtr.data(), gtr.size(), fs, temps);
            niv[PResta] = nivellPerSetzenes (soroll.data(), soroll.size(), fs, temps);
            std::vector<uint8_t> valid (64, 1);
            for (int t = 56; t < 64; ++t) valid[(size_t) t] = 0;                // els dos últims compassos, no separats
            const auto m = presenciaPerCompas (niv, valid, 0, 16);
            comprova (m.size() == 16 && m[0].valid && ! m[14].valid && ! m[15].valid, "els compassos separats i els que no");
            comprova (! m[3].toca (PVeu) && m[5].toca (PVeu) && m[7].toca (PVeu) && ! m[9].toca (PVeu), "la veu canta als compassos 5 a 8");
            comprova (m[4].veu == 0xf000, "al compàs 4, la veu només canta l'últim temps → " + std::to_string (m[4].veu));
            comprova (! m[2].toca (PGuitarra) && m[8].toca (PGuitarra) && m[13].nivell[PGuitarra] == 3, "la guitarra entra al compàs 9, forta");
            comprova (m[5].nivell[PResta] == 0, "un instrument que gairebé no sona a la cançó, calla");
            comprova (! m[0].sap (PPiano) && m[0].nivell[PPiano] == presenciaDesconeguda, "el piano no s'ha separat: no se sap");
            comprova (anticipacioVeu (m[4], m[5]) == 12, "la veu s'avança: comença a la setzena 12 del compàs d'abans");
            comprova (anticipacioVeu (m[6], m[7]) == 0, "si ja cantava, no s'avança");
        });

        prova ("1.97 Mapa: en text (per desar-lo a la biblioteca) i a les dades de la cançó", []
        {
            CompasPresencia c;
            c.valid = true;
            c.nivell = { 3, 2, 1, presenciaDesconeguda, presenciaDesconeguda, 0 };
            c.veu = 0xf00f;
            const auto t = codificaPresencia (c);
            CompasPresencia d;
            comprova (t == "321--0:f00f" && descodificaPresencia (t, d) && d.nivell == c.nivell && d.veu == c.veu && d.valid, "anada i tornada: " + t);
            comprova (codificaPresencia (CompasPresencia {}) == "x" && descodificaPresencia ("x", d) && ! d.valid, "no separat: «x»");
            comprova (! descodificaPresencia ("39", d) && ! descodificaPresencia ("321--0:zz", d), "els textos dolents no es llegeixen");

            DadesCanco dc;
            dc.escoltat.temps = { 0.0, 0.5, 1.0 };
            dc.escoltat.perTemps.resize (2);
            dc.fontValid = { 1, 0 };
            dc.font16[PVeu] = { 10, 20, 30, 40, 50, 60, 70, 80 };
            dc.font16[PBateria] = { 200, 0, 0, 0, 200, 0, 0, 0 };
            const auto llegides = llegeixDades (desa (dc));
            comprova (llegides && llegides->fontValid == dc.fontValid && llegides->font16[PVeu] == dc.font16[PVeu]
                      && llegides->font16[PBateria] == dc.font16[PBateria] && llegides->font16[PPiano].empty(), "les dades desades el tornen a tenir");
            DadesCanco antiga = dc;
            antiga.fontValid.clear();
            const auto ll2 = llegeixDades (desa (antiga));
            comprova (ll2 && ll2->fontValid.empty(), "les dades sense mapa (d'abans) es llegeixen igual");

            cancons::Biblioteca b;
            auto f = canco197 ("Mapa");
            b.cancons.push_back (f);
            const auto text = cancons::desa (b);
            const auto b2 = cancons::llegeix (text);
            comprova (b2 && b2->cancons.size() == 1 && b2->cancons[0].presencia.size() == 80
                      && b2->cancons[0].presencia[27].veu == 0xf000 && b2->cancons[0].presencia[0].nivell[PResta] == 0, "la biblioteca desa i llegeix el mapa");
        });

        prova ("1.97 Arranjament: la veu i els acords, del mapa", []
        {
            const auto s = arranjament::analitza (canco197 ("A"));
            comprova (s.size() == 7, "7 parts");
            if (s.size() != 7) return;
            comprova (s[1].dades[arranjament::InsVeu] && s[1].entra[arranjament::InsVeu] == 4, "a la primera estrofa la veu entra al 5è compàs → "
                      + std::to_string (s[1].entra[arranjament::InsVeu]));
            comprova (s[0].entra[arranjament::InsVeu] == 4 && s[2].entra[arranjament::InsVeu] == 8, "a la intro i al pont no canta");
            comprova (s[3].potAnticipa && s[3].anticipa == 12 && s[5].anticipa == 12, "la veu s'avança a les dues tornades (setzena 12)");
            comprova (s[1].anticipa == 0, "a l'estrofa, no");
            comprova (s[0].entra[arranjament::InsAcords] == 4 && s[1].entra[arranjament::InsAcords] == 0, "a la intro no hi ha acords");
            auto sense = canco196 ("Sense");
            const auto s2 = arranjament::analitza (sense);
            comprova (s2.size() == 7 && ! s2[1].dades[arranjament::InsVeu] && ! s2[3].potAnticipa, "sense mapa, de la veu no se sap res");
        });

        prova ("1.97 Creador: la veu entra quan toca i s'avança a la tornada", []
        {
            static cancons::Biblioteca bib;
            for (int i = 0; i < 4; ++i) bib.cancons.push_back (canco197 ("C" + std::to_string (i)));
            creador::Proposta r;
            r.bpm = 120.0;
            for (auto [nom, c] : std::vector<std::pair<const char*, int>> { { "Intro", 4 }, { "Estrofa", 16 }, { "Pont", 8 },
                                                                            { "Tornada", 16 }, { "Estrofa", 16 }, { "Tornada", 16 }, { "Final", 4 } })
            {
                creador::Part pt;
                pt.nom = nom;
                pt.compassos = c;
                pt.intensitat = creador::intensitatPerDefecte (nom, creador::Peticio {}, false);
                r.parts.push_back (pt);
            }
            std::mt19937 atzar (7);
            creador::dauArranjament (r, bib, creador::Peticio {}, atzar);
            comprova (r.parts[1].arr.entra[2] == 4, "la primera estrofa: la veu entra al compàs 5 → " + std::to_string (r.parts[1].arr.entra[2]));
            comprova (r.parts[3].arr.anticipa == 12 && r.parts[1].arr.anticipa == 0, "la tornada: la veu s'avança");
            comprova (r.parts[0].arr.entra[3] == 4, "la intro: sense acords");
            bool text = false;
            for (auto& l : creador::textArranjament (r)) text = text || l.find ("la veu s'avan\xC3\xA7" "a") != std::string::npos;
            comprova (text, "«He entès» ho explica");

            // les notes: amb el músic Veu
            creador::Extra ex;
            ex.nom = "Veu"; ex.rol = 2; ex.font = "-";
            r.extres.push_back (ex);
            const int v = creador::musicVeu (r);
            comprova (v >= creador::numPapers, "hi ha la veu");
            if (v < 0) return;
            const auto nn = creador::notesPerPaper (r, -1)[(size_t) v];
            const int64_t tc = musics::ticksCompas;
            int estrofaAbans = 0, estrofaDespres = 0, entrada = 0, pontAbans = 0;
            for (auto& x : nn)
            {
                const int64_t k = x.tick / tc;
                estrofaAbans += k >= 4 && k < 8;
                estrofaDespres += k >= 8 && k < 20;
                if (k == 27) { if (x.tick >= 27 * tc + 12 * tc / 16) ++entrada; else ++pontAbans; }
            }
            comprova (estrofaAbans == 0 && estrofaDespres > 0, "a l'estrofa la veu calla els 4 primers compassos");
            comprova (entrada >= 1, "abans de la tornada hi ha les notes d'entrada (" + std::to_string (entrada) + ")");
            bool solapa = false;
            for (size_t i = 0; i + 1 < nn.size(); ++i) if (nn[i].tick + nn[i].durada > nn[i + 1].tick) solapa = true;
            comprova (! solapa, "la veu és una sola línia (no s'encavalquen notes)");
        });
    }
}
