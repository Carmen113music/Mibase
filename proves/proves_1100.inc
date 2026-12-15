// 1.100: el baix com a notes i els cops dels instruments, en segons (per poder fer ritmes en tresets sense tornar a analitzar).
namespace
{
    void proves1100()
    {
        using namespace mibase::lector;
        constexpr double fs = 44100.0;
        const double temps = 0.6;   // 100 bpm
        const int numTemps = 12;
        Analisi a;
        a.correcte = true; a.bpm = 100.0; a.iniciCompas = 0.5;
        for (int i = 0; i <= numTemps + 2; ++i) a.temps.push_back (0.5 + i * temps);
        a.energiaCompas.assign (3, 0.5f);

        for (int parts : { 3, 4 })
        prova (parts == 3 ? "1.100 El baix com a notes: tresets" : "1.100 El baix com a notes: setzenes (la mateixa nota repetida)", [&, parts]
        {
            // tres notes per temps (tresets de corxera): La1, Si1, Do2; o quatre setzenes: La1, La1, Mi2, La1
            const int midis3[3] = { 45, 47, 48 }, midis4[4] = { 45, 45, 52, 45 };
            const int* midis = parts == 3 ? midis3 : midis4;
            std::vector<float> x ((size_t) ((a.temps.back() + 1.0) * fs), 0.0f);
            std::vector<std::pair<double, int>> veritat;
            for (int i = 0; i < numTemps; ++i)
                for (int k = 0; k < parts; ++k)
                {
                    const double t0 = a.temps[(size_t) i] + k * temps / parts;
                    const int m = midis[k];
                    veritat.push_back ({ t0, m });
                    const double f = 440.0 * std::pow (2.0, (m - 69) / 12.0);
                    for (int s = 0; s < (int) ((temps / parts - 0.01) * fs); ++s)
                    {
                        const double t = s / fs;
                        x[(size_t) (t0 * fs) + (size_t) s] += (float) (0.5 * std::min (1.0, t / 0.003) * std::exp (-t * 6.0) * std::sin (2.0 * 3.14159265358979 * f * t));
                    }
                }
            const auto n = notesBaix (x.data(), x.size(), fs, a);
            if (std::getenv ("MIBASE_DEPURA")) for (size_t q = 0; q < std::min<size_t> (12, n.size()); ++q) std::printf ("  %.3f-%.3f %d\n", n[q].ini, n[q].fi, n[q].midi);
            int bons = 0;
            for (auto& [t, m] : veritat)
                for (auto& nb : n)
                    if (std::abs (nb.ini - t) < 0.035 && nb.midi == m) { ++bons; break; }
            comprova (bons >= (int) veritat.size() * 85 / 100, "les notes en tresets: " + std::to_string (bons) + "/" + std::to_string (veritat.size())
                      + " (n'ha trobat " + std::to_string (n.size()) + ")");
            comprova (n.size() <= veritat.size() + 4, "sense notes de més");
        });

        prova ("1.100 Els cops d'un instrument, en segons", [&]
        {
            std::vector<float> x ((size_t) ((a.temps.back() + 1.0) * fs), 0.0f);
            std::vector<double> veritat;
            unsigned soroll = 777;
            for (int i = 0; i < numTemps; ++i)
                for (int k = 0; k < 3; ++k)
                {
                    if (k == 1 && i % 2) continue;   // un ritme: no tots els tresets
                    const double t0 = a.temps[(size_t) i] + k * temps / 3.0;
                    veritat.push_back (t0);
                    for (int s = 0; s < (int) (0.15 * fs); ++s)
                    {
                        soroll = soroll * 1103515245u + 12345u;
                        const float r = (float) ((soroll >> 16) & 0x7fff) / 16384.0f - 1.0f;
                        x[(size_t) (t0 * fs) + (size_t) s] += 0.4f * r * (float) std::exp (-s / fs * 25.0);
                    }
                }
            const auto c = copsInstrument (x.data(), x.size(), fs);
            int bons = 0;
            for (double t : veritat) for (auto& [tc, f] : c) if (std::abs (tc - t) < 0.015) { ++bons; break; }
            comprova (bons == (int) veritat.size(), "tots els cops: " + std::to_string (bons) + "/" + std::to_string (veritat.size()));
            comprova (c.size() <= veritat.size() + 2, "sense cops de més: " + std::to_string (c.size()));
        });

        prova ("1.100 Les notes i els cops es desen amb les dades", []
        {
            auto d = canco199 (4, 8, 0.5, 0, false, false);
            d.baixNotes = { { 1.0, 1.4, 40 }, { 1.5, 1.6, 43 } };
            d.copsFont[PGuitarra] = { { 1.0, 1.0f }, { 1.1667, 0.5f } };
            d.copsFont[PResta] = { { 2.0, 0.8f } };
            arrodoneix (d);
            const auto l = llegeixDades (desa (d));
            comprova (l && l->baixNotes.size() == 2 && l->baixNotes[1].midi == 43 && std::abs (l->baixNotes[0].fi - 1.4) < 1e-6
                      && l->copsFont[PGuitarra].size() == 2 && std::abs (l->copsFont[PGuitarra][1].first - 1.1667) < 1e-4
                      && l->copsFont[PResta].size() == 1 && l->copsFont[PPiano].empty(), "es llegeixen igual");
            auto sense = d;
            sense.baixNotes.clear();
            for (auto& c : sense.copsFont) c.clear();
            const auto l2 = llegeixDades (desa (sense));
            comprova (l2 && ! l2->teEsdeveniments() && desa (sense).find ("ESDV") == std::string::npos, "si no n'hi ha, el fitxer és com abans");
        });
    }
}
