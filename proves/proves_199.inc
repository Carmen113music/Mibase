// 1.99: el compàs (3/4, 6/8...) que troba el Lector, el que tria en Roger, i els compassos refets amb 3 o 2 temps.
namespace
{
    // Una cançó «sentida» de mentida: N temps per compàs, quatre acords que canvien a cada compàs, el baix que pica a l'u
    // i, si cal, una bateria (bombo a l'u; caixa al 2 i al 4 de 4/4, al 2 i al 3 de 3/4, al 2 de 6/8) amb charles a
    // corxeres (binari) o a tresets (ternari).
    mibase::lector::DadesCanco canco199 (int N, int compassos, double periode, int faseU, bool bateria, bool ternari)
    {
        using namespace mibase::lector;
        DadesCanco d;
        auto& e = d.escoltat;
        const int numT = faseU + compassos * N + 2;
        e.bpm = 60.0 / periode;
        e.durada = 1.0 + (numT + 1) * periode;
        for (int i = 0; i <= numT; ++i) e.temps.push_back (1.0 + i * periode);
        static const int acords[4][3] = { { 0, 4, 7 }, { 7, 11, 2 }, { 9, 0, 4 }, { 5, 9, 0 } };
        unsigned soroll = 12345;
        auto aleatori = [&] { soroll = soroll * 1103515245u + 12345u; return (float) ((soroll >> 16) & 0x7fff) / 32768.0f; };
        e.perTemps.resize ((size_t) numT);
        for (int i = 0; i < numT; ++i)
        {
            auto& p = e.perTemps[(size_t) i];
            const int compas = i < faseU ? -1 : (i - faseU) / N;
            const bool u = i >= faseU && (i - faseU) % N == 0;
            const auto& ac = acords[(compas + 4) % 4];
            for (int k = 0; k < 12; ++k) p.croma[(size_t) k] = 0.05f + 0.05f * aleatori();
            for (int n : ac) p.croma[(size_t) n] += 1.0f;
            p.baix[(size_t) ac[0]] = 1.0f;
            p.atacBaix = u ? 0.9f + 0.1f * aleatori() : 0.15f * aleatori();
            p.eb = u ? 1.0f : 0.6f + 0.1f * aleatori();
            p.em = 0.5f; p.ea = 0.3f;
            p.e = p.eb + p.em + p.ea;
            p.tramesTimbre = 1.0f;
            if (! bateria) continue;
            const double t = e.temps[(size_t) i];
            const int pos = i < faseU ? -1 : (i - faseU) % N;
            if (pos == 0 || (N == 4 && pos == 2)) d.cops[XBombo].push_back ({ t, 0.9f });
            if ((N == 4 && (pos == 1 || pos == 3)) || (N == 3 && pos >= 1) || (N == 2 && pos == 1)) d.cops[XCaixa].push_back ({ t, 0.9f });
            if (ternari) for (int s = 0; s < 3; ++s) d.cops[XCharles].push_back ({ t + periode * s / 3.0, 0.6f });
            else for (int s = 0; s < 2; ++s) d.cops[XCharles].push_back ({ t + periode * s / 2.0, 0.6f });
        }
        return d;
    }

    void proves199()
    {
        using namespace mibase::lector;

        prova ("1.99 Compàs: el Lector troba el 3/4 i el 4/4 (sense bateria)", []
        {
            const auto d3 = canco199 (3, 40, 0.5, 1, false, false);
            const auto m3 = detectaMetrica (d3);
            comprova (m3.nom == "3/4" && m3.fase3 == 1 && m3.seguretat > 0.3f, "3/4 amb l'u al segon temps: " + m3.nom + " fase " + std::to_string (m3.fase3)
                      + " (3: " + std::to_string (m3.punts3) + ", 4: " + std::to_string (m3.punts4) + ")");
            const auto d4 = canco199 (4, 32, 0.5, 2, false, false);
            const auto m4 = detectaMetrica (d4);
            comprova (m4.nom == "4/4", "4/4: " + m4.nom + " (3: " + std::to_string (m4.punts3) + ", 4: " + std::to_string (m4.punts4) + ")");
            // en cas de dubte, 4/4: una cançó sense canvis d'acord ni atacs (tot igual a cada temps)
            auto pla = canco199 (4, 32, 0.5, 0, false, false);
            for (auto& p : pla.escoltat.perTemps) { p.croma = pla.escoltat.perTemps[0].croma; p.atacBaix = 0.5f; p.eb = 0.8f; }
            comprova (detectaMetrica (pla).nom == "4/4", "sense res clar, 4/4");
            // 4/4 amb els acords cada dos compassos
            auto lent = canco199 (8, 16, 0.5, 0, false, false);
            comprova (detectaMetrica (lent).nom == "4/4", "acords cada dos compassos: 4/4");
        });

        prova ("1.99 Compàs: amb bateria, i el 6/8", []
        {
            const auto m3 = detectaMetrica (canco199 (3, 40, 0.5, 0, true, false));
            comprova (m3.nom == "3/4" && ! m3.ternari, "3/4 amb bateria: " + m3.nom);
            const auto m4 = detectaMetrica (canco199 (4, 32, 0.5, 0, true, false));
            comprova (m4.nom == "4/4" && ! m4.ternari, "4/4 amb bateria: " + m4.nom);
            const auto m68 = detectaMetrica (canco199 (2, 48, 1.0, 1, true, true));
            comprova (m68.nom == "6/8" && m68.ternari && m68.fase2 == 1, "6/8 lent amb tresets: " + m68.nom + " (ternari " + std::to_string (m68.proporcioTernaria) + ")");
            const auto m128 = detectaMetrica (canco199 (4, 32, 0.5, 0, true, true));
            comprova (m128.nom == "12/8", "un shuffle ràpid de 4 temps és 12/8 (els compassos no canvien): " + m128.nom);
        });

        prova ("1.99 Compàs: els compassos de 3 i de 2 temps", []
        {
            auto d = canco199 (3, 40, 0.5, 1, false, false);
            const auto m = posaMetrica (d);
            const auto a = reagrupa (d.escoltat, 0);
            comprova (a.correcte && a.tempsPerCompas == 3 && a.nomCompas == "3/4", "l'anàlisi és de 3 temps");
            comprova (std::abs (a.iniciCompas - d.escoltat.temps[1]) < 1e-9, "l'u al segon temps");
            comprova (a.numCompassos() == 40, "40 compassos: " + std::to_string (a.numCompassos()));
            comprova (std::abs (iniciDeCompas (a, 5) - d.escoltat.temps[1 + 15]) < 1e-9, "el compàs 5 comença 15 temps després");
            // els acords: un per compàs (els de la cançó, a l'ordre)
            int bons = 0;
            static const int arrels[4] = { 0, 7, 9, 5 };
            for (auto& ac : a.acords) if ((int) std::floor (ac.compas) < 40 && ac.arrel == arrels[(int) std::floor (ac.compas) % 4]) ++bons;
            comprova (bons >= (int) a.acords.size() * 9 / 10 && a.acords.size() >= 30, "els acords cauen a cada compàs: " + std::to_string (bons) + "/" + std::to_string (a.acords.size()));
            // forçat a 4/4: com sempre
            auto d4 = d;
            posaMetrica (d4, "4/4");
            comprova (reagrupa (d4.escoltat, 0).tempsPerCompas == 4, "si en Roger diu 4/4, de 4 temps");
            // 6/8 lent: de 2 temps
            auto d68 = canco199 (2, 48, 1.0, 1, true, true);
            posaMetrica (d68);
            const auto a68 = reagrupa (d68.escoltat, 0);
            comprova (a68.tempsPerCompas == 2 && a68.nomCompas == "6/8" && std::abs (a68.iniciCompas - d68.escoltat.temps[1]) < 1e-9, "6/8: compassos de 2 temps");
            comprova (tempsDelCompas ("6/8", false, 120.0) == 3 && tempsDelCompas ("6/8", false, 60.0) == 2 && tempsDelCompas ("12/8", true, 60.0) == 4,
                      "6/8 ràpid sense tresets: 3 temps (dues corxeres per temps)");
            (void) m;
        });

        prova ("1.99 Compàs: moure l'u i la reconstrucció amb 3 temps", []
        {
            auto d = canco199 (3, 40, 0.5, 1, false, false);
            posaMetrica (d, "3/4");
            const auto c0 = mibase::estructura::compassosDe (d, 0, {});
            comprova (c0.size() > 30 && std::abs (c0[1] - c0[0] - 1.5) < 1e-6, "compassos de 3 temps (1,5 s)");
            const auto c1 = mibase::estructura::compassosDe (d, 1, {});
            comprova (! c1.empty() && std::abs (c1[0] - d.escoltat.temps[2]) < 1e-9, "moure l'u un temps");
            // un ajust a partir del compàs 10: l'u un temps més tard; abans no canvia, després va un temps més tard
            const double t10 = d.escoltat.temps[1 + 30];
            const auto ca = mibase::estructura::compassosDe (d, 0, { AjustU { t10, 1 } });
            comprova (ca.size() > 12 && std::abs (ca[5] - c0[5]) < 1e-9 && std::abs (ca[11] - d.escoltat.temps[1 + 33 + 1]) < 1e-6, "l'ajust de l'u, de 3 en 3");
            // el baix: 12 setzenes per compàs (les 4 últimes, buides)
            d.baixNota.assign (d.escoltat.perTemps.size() * 4, 40);
            d.baixAtac.assign (d.baixNota.size(), 1);
            d.baixValid.assign (d.baixNota.size(), 1);
            const auto r = reconstrueix (d, 0);
            comprova (r.analisi.tempsPerCompas == 3 && r.baix.size() == 40, "la reconstrucció és de 3 temps");
            if (r.baix.size() > 3) comprova (r.baix[3].nota[11] == 40 && r.baix[3].nota[12] == -1, "el baix omple 12 setzenes");
            comprova (std::abs (mibase::estructura::bpmDeCompassos (std::vector<double> (c0.begin(), c0.begin() + 11), 3) - 120.0) < 0.5, "el tempo amb compassos de 3 temps");
        });

        prova ("1.99 Compàs: la fitxa el desa i, si és corregit, l'anàlisi no el toca", []
        {
            namespace cn = mibase::cancons;
            cn::Biblioteca b;
            cn::Fitxa f; f.fitxer = "C:/m/v.mp3"; f.compas = "6/8"; f.compasCorregit = true; f.tempsPerCompas = 2; f.ternari = true; f.seguretatCompas = 0.7f;
            b.cancons.push_back (f);
            const auto l = cn::llegeix (cn::desa (b));
            comprova (l && l->cancons[0].compas == "6/8" && l->cancons[0].compasCorregit && l->cancons[0].tempsPerCompas == 2 && l->cancons[0].ternari,
                      "es desa i es llegeix");
            comprova (cn::compasForcat (f) == "6/8" && cn::compasForcat (cn::Fitxa {}).empty(), "el que es demana al Lector");
            auto d = canco199 (3, 40, 0.5, 1, false, false);
            posaMetrica (d);
            const auto a = reagrupa (d.escoltat, 0);
            cn::Fitxa g; cn::aplicaAnalisi (g, a);
            comprova (g.compas == "3/4" && g.tempsPerCompas == 3 && ! g.compasCorregit, "l'anàlisi hi posa el compàs trobat");
            cn::Fitxa h; h.compas = "6/8"; h.compasCorregit = true;
            cn::aplicaAnalisi (h, a);
            comprova (h.compas == "6/8", "si l'ha corregit en Roger, no es toca");
            cn::Fitxa vella;
            comprova (vella.compas == "4/4" && vella.tempsPerCompas == 4, "les fitxes d'abans són de 4/4");
        });
    }
}
