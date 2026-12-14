// 1.96: l'arranjament après de les teves cançons (intensitat, entrades, parons i pujades) i el Creador que el fa servir.
namespace
{
    // Una cançó de mentida: Intro 4 (sense bateria ni baix) · Estrofa 16 (la bateria entra al compàs 9) · Pont 8 (paró al
    // temps 2 de l'últim compàs) · Tornada 16 · Estrofa 16 (pujada als dos últims) · Tornada 16 · Final 4
    mibase::cancons::Fitxa canco196 (const std::string& titol)
    {
        using namespace mibase;
        using namespace mibase::lector;
        cancons::Fitxa f;
        f.fitxer = titol + ".mp3";
        f.meta.titol = titol;
        f.analitzada = true;
        f.bpm = 120.0;
        const std::vector<std::tuple<const char*, int, int, float>> parts {
            { "Intro", 0, 4, 0.45f }, { "Estrofa", 4, 20, 0.70f }, { "Pont", 20, 28, 0.78f }, { "Tornada", 28, 44, 0.95f },
            { "Estrofa", 44, 60, 0.70f }, { "Tornada", 60, 76, 0.97f }, { "Final", 76, 80, 0.50f } };
        f.energia.assign (80, 0.0f);
        f.bateria.assign (80, Graella {});
        f.baix.assign (80, CompasBaix {});
        Graella groove {};
        groove[Bombo][0] = groove[Bombo][8] = 110;
        groove[Caixa][4] = groove[Caixa][12] = 115;
        for (int st = 0; st < 16; st += 2) groove[Charles][(size_t) st] = 80;
        CompasBaix baix;
        for (int st = 0; st < 16; ++st) baix.nota[(size_t) st] = 40;
        baix.atac[0] = baix.atac[8] = 1;
        for (auto& [nom, a, b, e] : parts)
        {
            Seccio s;
            s.nom = nom; s.compasIni = a; s.compasFi = b; s.energia = e;
            f.seccions.push_back (s);
            for (int k = a; k < b; ++k)
            {
                f.energia[(size_t) k] = e;
                const bool intro = std::string (nom) == "Intro";
                const bool sensePrimera = std::string (nom) == "Estrofa" && a == 4 && k < 12;   // la bateria entra al compàs 9
                if (! intro && ! sensePrimera) f.bateria[(size_t) k] = groove;
                if (! intro) f.baix[(size_t) k] = baix;
            }
        }
        // el paró del pont: l'últim compàs (27), només el primer temps
        f.bateria[27] = Graella {};
        f.bateria[27][Bombo][0] = 110; f.bateria[27][Caixa][0] = 115; f.bateria[27][Plat][0] = 110;
        f.baix[27] = CompasBaix {};
        f.baix[27].nota[0] = f.baix[27].nota[1] = 40; f.baix[27].atac[0] = 1;
        // la pujada de la segona estrofa: els dos últims compassos (58, 59), més energia i la caixa a setzenes
        for (int k : { 58, 59 })
        {
            f.energia[(size_t) k] = 0.82f;
            for (int st = 0; st < 16; ++st) f.bateria[(size_t) k][Caixa][(size_t) st] = 118;
        }
        return f;
    }

    void proves196()
    {
        using namespace mibase;
        using namespace mibase::creador;

        prova ("1.96 Arranjament: què fa una cançó a cada part", []
        {
            const auto s = arranjament::analitza (canco196 ("A"));
            comprova (s.size() == 7, "7 parts → " + std::to_string (s.size()));
            if (s.size() != 7) return;
            comprova (s[0].nom == "Intro" && s[0].entra[0] == 4 && s[0].entra[1] == 4, "a la intro no hi ha ni bateria ni baix");
            comprova (s[1].entra[0] == 8 && s[1].entra[1] == 0, "a la primera estrofa la bateria entra al compàs 9; el baix, des del principi");
            comprova (s[4].entra[0] == 0, "a la segona estrofa la bateria hi és des del principi");
            comprova (s[2].potParo && s[2].paro == 4, "el pont acaba amb un paró al temps 2 → " + std::to_string (s[2].paro));
            comprova (s[1].paro == 0 && s[3].paro == 0, "les altres parts no en tenen");
            comprova (s[4].pujada && ! s[1].pujada && ! s[3].pujada, "la segona estrofa puja cap a la tornada (les altres, no)");
            comprova (s[0].nivell == 0 && s[3].nivell == 3 && s[5].nivell == 3 && s[1].nivell >= 1 && s[1].nivell < s[3].nivell,
                      "intensitats: intro suau, tornades a dalt, estrofa al mig");
            comprova (s[1].ordre == 1 && ! s[1].ultima && s[4].ordre == 2 && s[4].ultima, "primera i última estrofa");
            comprova (arranjament::clau ("Tornada", 2, true) == "Tornada|U" && arranjament::clau ("Tornada", 0, false) == "Tornada|*", "les claus");
        });

        prova ("1.96 Arranjament: fraccions de part en compassos (frases)", []
        {
            comprova (arranjament::aCompassos (0.5, 16) == 8 && arranjament::aCompassos (0.5, 8) == 4, "la meitat");
            comprova (arranjament::aCompassos (0.1, 16) == 0, "poca cosa: des del principi");
            comprova (arranjament::aCompassos (1.0, 4) == 4, "tota la part");
            comprova (arranjament::aCompassos (0.3, 6) == 2, "part curta: de 2 en 2");
            comprova (std::abs (arranjament::mediana ({ { 0.25, 1.0 }, { 0.5, 3.0 }, { 0.75, 1.0 } }) - 0.5) < 1e-9, "la mediana ponderada");
        });

        // una biblioteca amb 4 cançons iguals
        static cancons::Biblioteca bib;
        for (int i = 0; i < 4; ++i) bib.cancons.push_back (canco196 ("C" + std::to_string (i)));
        auto proposta = [] (const Peticio& p)
        {
            creador::Proposta r;
            r.bpm = 120.0;
            for (auto [nom, c] : std::vector<std::pair<const char*, int>> { { "Intro", 4 }, { "Estrofa", 16 }, { "Pont", 8 },
                                                                            { "Tornada", 16 }, { "Estrofa", 16 }, { "Tornada", 16 }, { "Final", 4 } })
            {
                creador::Part pt;
                pt.nom = nom;
                pt.compassos = c;
                pt.intensitat = intensitatPerDefecte (nom, p, false);
                r.parts.push_back (pt);
            }
            r.groove.hiHa = true;
            r.groove.bateria[lector::Bombo][0] = r.groove.bateria[lector::Bombo][8] = 110;
            r.groove.bateria[lector::Caixa][4] = r.groove.bateria[lector::Caixa][12] = 110;
            for (int st = 0; st < 16; st += 2) r.groove.bateria[lector::Charles][(size_t) st] = 80;
            r.groove.baix[0] = 0; r.groove.atacBaix[0] = 1;
            std::mt19937 atzar (7);
            dauArranjament (r, bib, p, atzar);
            return r;
        };

        prova ("1.96 Creador: l'arranjament après a la proposta", [&]
        {
            const auto st = arranjament::apren (bib, pesos (bib, Peticio {}));
            comprova (st.count ("Estrofa|1") && st.at ("Estrofa|1").num == 4, "4 cançons en parlen");
            const auto r = proposta (Peticio {});
            comprova (r.parts[0].arr.entra[0] == 4 && r.parts[0].arr.entra[1] == 4, "intro: sense bateria ni baix");
            comprova (r.parts[1].arr.entra[0] == 8 && r.parts[1].arr.entra[1] == 0, "1a estrofa: la bateria entra al compàs 9");
            comprova (r.parts[4].arr.entra[0] == 0 && r.parts[4].arr.pujada, "2a estrofa: bateria des del principi i pujada al final");
            comprova (r.parts[2].arr.paro == 4, "pont: paró al temps 2");
            comprova (r.parts.back().arr.paro == 0 && ! r.parts.back().arr.pujada, "l'última part no en té");
            comprova (r.parts[0].intensitat == 0 && r.parts[3].intensitat == 3 && r.parts[5].intensitat == 3 && r.parts[3].intensitatApresa,
                      "intensitats apreses (la tornada ja és a dalt; l'última no en suma)");
            bool text = false;
            for (auto& l : textArranjament (r)) text = text || l.find ("la bateria entra al comp\xC3\xA0s 9") != std::string::npos;
            comprova (text, "«He entès» ho explica");
        });

        prova ("1.96 Creador: el que diu la frase mana sobre l'après", [&]
        {
            Peticio p;
            p.parts["Intro"].instruments.push_back ("bateria");
            p.parts["Tornada"].intensitat = -1.0;
            const auto r = proposta (p);
            comprova (r.parts[0].arr.entra[0] == 0 && r.parts[0].arr.entra[1] == 4, "«intro amb bateria»: la bateria hi toca (el baix, com sempre)");
            comprova (r.parts[3].intensitat == 0 && ! r.parts[3].intensitatApresa, "la tornada suau que s'ha demanat");
            cancons::Biblioteca poca;
            poca.cancons.push_back (canco196 ("Sola"));
            std::mt19937 atzar (1);
            auto r2 = proposta (Peticio {});
            dauArranjament (r2, poca, Peticio {}, atzar);
            bool buit = true;
            for (auto& pt : r2.parts) buit = buit && pt.arr.buit() && ! pt.intensitatApresa;
            comprova (buit, "amb menys de 3 cançons no s'aprèn res (i la intensitat torna a la de sempre)");
        });

        prova ("1.96 Creador: les notes segueixen l'arranjament (entrades, paró, pujada)", [&]
        {
            const auto r = proposta (Peticio {});
            const auto notes = notesPerPaper (r, -1);
            const int64_t tc = musics::ticksCompas;
            int batIntro = 0, batEstrofa = 0, batDespres = 0, baixIntro = 0, baixEstrofa = 0;
            for (auto& x : notes[PaperBateria])
            {
                const int64_t k = x.tick / tc;
                batIntro += k < 4; batEstrofa += k >= 4 && k < 12; batDespres += k >= 12 && k < 20;
            }
            for (auto& x : notes[PaperBaix]) { const int64_t k = x.tick / tc; baixIntro += k < 4; baixEstrofa += k >= 4 && k < 12; }
            comprova (batIntro == 0 && batEstrofa == 0 && batDespres > 0, "la bateria calla a la intro i als 8 primers compassos de l'estrofa");
            comprova (baixIntro == 0 && baixEstrofa > 0, "el baix calla a la intro i toca a l'estrofa");
            // el paró: compàs 27 (l'últim del pont), res de la banda a partir del temps 2, i res que hi arribi sonant
            const int64_t tall = 27 * tc + tc / 4;
            bool paro = true;
            for (int p = 0; p < (int) notes.size(); ++p)
                for (auto& x : notes[(size_t) p]) if (x.tick < 28 * tc && x.tick + x.durada > tall) paro = false;
            comprova (paro, "al paró del pont no sona res de la banda");
            // la pujada: l'últim compàs de la 2a estrofa (global 4+16+8+16+16-1 = 59)
            int caixes = 0, altres = 0;
            for (auto& x : notes[PaperBateria])
                if (x.tick / tc == 59) { if (x.nota == 38) ++caixes; else if (x.nota != 36) ++altres; }
            comprova (caixes == 10 && altres == 0, "la pujada: caixa a corxeres i setzenes al final (" + std::to_string (caixes) + "), sense charles");
            // fer-ho per una sola part dona el mateix (cada part comença a 0)
            const auto pont = notesPerPaper (r, 2);
            bool paroPart = true;
            for (auto& x : pont[PaperBateria]) if (x.tick >= 7 * tc + tc / 4) paroPart = false;
            comprova (paroPart, "escoltant només el pont, també hi ha el paró");
        });
    }
}
