// 1.62: el primer temps es pot moure a mà, i els acords surten de l'acompanyament (el baix només ajuda).
namespace
{
    void proves162()
    {
        using namespace mibase;
        using namespace mibase::lector;
        prova ("1.62 Moure el primer temps del compàs", []
        {
            const auto c = canco133::fes (11025.0, 120.0, { { "Estrofa", { { 9, true }, { 5, false }, { 0, false }, { 7, false } }, 8, 0.8f, true },
                                                            { "Tornada", { { 5, false }, { 7, false }, { 0, false }, { 0, false } }, 8, 1.0f, true } });
            const auto a = analitza (c.so.data(), c.so.size(), 11025.0);
            comprova (a.correcte, "s'analitza");
            GraellaExterna g;
            g.desplacament = 2;
            const auto b = analitza (c.so.data(), c.so.size(), 11025.0, {}, &g);
            comprova (b.correcte, "amb el temps mogut, també");
            const double t = 60.0 / a.bpm;
            const double d = std::fmod (std::abs (b.iniciCompas - a.iniciCompas) + 0.25 * t, 4.0 * t) - 0.25 * t;
            comprova (std::abs (std::abs (d) - 2.0 * t) < 0.3 * t, "l'u passa a mig compàs (2 temps)");
            g.desplacament = 4;
            const auto e = analitza (c.so.data(), c.so.size(), 11025.0, {}, &g);
            comprova (std::abs (e.iniciCompas - a.iniciCompas) < 0.05, "4 temps: el mateix que sense moure'l");
        });

        prova ("1.62 Acords de l'acompanyament: un baix que dibuixa no s'inventa acords", []
        {
            Analisi a = baix135::graella (120.0, 4);
            a.to = 9; a.menor = false;   // La major
            a.puntsMig.assign (8, {});
            a.energiaMig.assign (8, 1.0f);
            // la mescla, enganyada pel baix: cada mig compàs guanya un acord diferent
            const int falsos[8] = { 9, 2, 4, 9 + 12, 6 + 12, 2, 4, 1 + 12 };
            for (int m = 0; m < 8; ++m) { a.puntsMig[(size_t) m].fill (0.4f); a.puntsMig[(size_t) m][(size_t) falsos[m]] = 0.85f; a.puntsMig[(size_t) m][9] = 0.7f; }
            Seccio s; s.compasIni = 0; s.compasFi = 4; s.nom = "Intro";
            a.seccions.push_back (s);
            // la guitarra: un La major tot el rato
            const double fs = 22050.0;
            std::vector<float> g ((size_t) (fs * (a.temps.back() + 1.0)), 0.0f);
            for (size_t i = 0; i < g.size(); ++i)
                for (double hz : { 220.0, 277.18, 329.63, 440.0 })
                    g[i] += 0.1f * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / fs);
            milloraAmbHarmonia (a, g.data(), g.size(), fs, std::vector<bool> (4, true));
            milloraAmbBaix (a, { 9, 1, 4, 6, 2, 4, 1, 9 });   // el baix camina
            comprova (a.acords.size() == 1 && a.acords[0].arrel == 9 && ! a.acords[0].menor, "un sol acord: A");
            // i on l'acompanyament no és separat (compassos copiats), es queda el que deia la mescla
            Analisi b = baix135::graella (120.0, 4);
            b.to = 9; b.puntsMig = std::vector<std::array<float, 24>> (8); b.energiaMig.assign (8, 1.0f);
            for (auto& p : b.puntsMig) { p.fill (0.4f); p[2] = 0.9f; }
            b.seccions.push_back (s);
            milloraAmbHarmonia (b, g.data(), g.size(), fs, std::vector<bool> (4, false));
            comprova (b.acords.empty() || (b.acords.size() == 1 && b.acords[0].arrel == 2), "els no separats no es toquen");
        });
    }
}
