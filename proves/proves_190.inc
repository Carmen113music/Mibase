// 1.90: el BUMP (bombeig / trèmolo amb corba Bézier al tempo).
namespace
{
    void proves190()
    {
        using namespace mibase;
        using namespace mibase::bump;

        // Fa sonar un BUMP amb so constant (1,0) i la cançó sonant des de «s0»; retorna el guany a cada mostra (L i R).
        struct Sortida { std::vector<float> l, r; };
        auto toca = [] (Bump& b, ContextMusical& cm, double fs, double s0, double segons, int bloc, bool sonant = true)
        {
            Sortida o;
            const int n = (int) (segons * fs);
            o.l.resize ((size_t) n); o.r.resize ((size_t) n);
            cm.sonant.store (sonant);
            for (int i = 0; i < n; i += bloc)
            {
                const int m = std::min (bloc, n - i);
                cm.segons.store (s0 + i / fs);
                std::vector<float> L ((size_t) m, 1.0f), R ((size_t) m, 1.0f);
                b.processa (L.data(), R.data(), m);
                std::copy (L.begin(), L.end(), o.l.begin() + i);
                std::copy (R.begin(), R.end(), o.r.begin() + i);
            }
            return o;
        };
        auto gate = [] (Bump& b, const char* div)
        {
            b.posa (Div, (float) divisioPerNom (div));
            b.posa (Maxim, 0.0f); b.posa (Minim, silenciDb); b.posa (Quantitat, 100.0f); b.posa (Suavitat, 0.0f); b.posa (DesfaseLR, 0.0f);
            Corba c;
            c.punts = { { 0.0, 1.0 }, { 0.5, 1.0 }, { 0.5, 0.0 }, { 1.0, 0.0 } };
            b.posaCorba (c);
        };

        prova ("1.90 BUMP: el cicle va exacte al tempo i no es desplaça (200 temps)", [&]
        {
            ContextMusical cm;
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            Bump b; b.posaContext (&cm); b.prepara (48000.0, 512);
            gate (b, "1/4");
            const auto o = toca (b, cm, 48000.0, 0.0, 100.0, 457);   // 200 temps de 0,5 s, blocs de mida estranya
            bool ok = true;
            for (int t = 0; t < 200; ++t)
            {
                const size_t a = (size_t) t * 24000;
                ok = ok && o.l[a + 100] > 0.999f && o.l[a + 11900] > 0.999f && o.l[a + 12100] < 1e-6f && o.l[a + 23900] < 1e-6f;
            }
            comprova (ok, "sona a la primera meitat de cada negra i calla a la segona, de l'inici al final");
        });

        prova ("1.90 BUMP: segueix els canvis de tempo, i aturar i tornar a tocar", [&]
        {
            ContextMusical cm;
            // 120 bpm fins als 2 s (4 negres) i 90 bpm després
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 }, { 2.0, 4.0, 90.0 } });
            Bump b; b.posaContext (&cm); b.prepara (48000.0, 256);
            gate (b, "1/4");
            const auto o = toca (b, cm, 48000.0, 0.0, 6.0, 256);
            const double negra = 60.0 / 90.0;
            bool ok = true;
            for (int k = 0; k < 5; ++k)
            {
                const double t0 = 2.0 + k * negra;
                ok = ok && o.l[(size_t) ((t0 + 0.05) * 48000)] > 0.999f && o.l[(size_t) ((t0 + negra * 0.75) * 48000)] < 1e-6f;
            }
            comprova (ok, "a 90 bpm, el cicle dura una negra de 90 bpm i comença al canvi");
            // aturat: el cicle va lliure; en tornar a tocar al segon 10,25 (mitja negra), el cicle hi és
            toca (b, cm, 48000.0, 0.0, 0.37, 256, false);
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            const auto o2 = toca (b, cm, 48000.0, 10.25, 0.2, 256);
            comprova (o2.l[2400] < 1e-6f, "en tornar a tocar a mitja negra, cau on toca (callat)");
            comprova (totFinit (o2.l) && totFinit (o.l), "valors vàlids");
        });

        prova ("1.90 BUMP: les nanses Bézier canvien de debò la forma", [&]
        {
            Corba lineal, corba;
            lineal.punts = { { 0.0, 0.0 }, { 0.5, 1.0 } };
            corba.punts = { { 0.0, 0.0, 0, 0, 0.4, 0.0 }, { 0.5, 1.0, -0.05, 0.0, 0, 0 } };   // pujada lenta al principi
            lineal.normalitza(); corba.normalitza();
            comprova (std::abs (lineal.valor (0.25) - 0.5) < 1e-3, "sense nanses, una recta (0,5 a mig camí)");
            comprova (corba.valor (0.25) < 0.35, "amb nanses, la pujada és lenta al principi");
            comprova (std::abs (corba.valor (0.0)) < 1e-6 && std::abs (corba.valor (0.4999) - 1.0) < 0.01, "els extrems no es mouen");
            // les nanses no deixen sortir la corba del seu tram ni tornar enrere
            Corba boja;
            boja.punts = { { 0.0, 0.0, -3.0, 0, 5.0, 4.0 }, { 0.5, 1.0, -9.0, -3.0, 2.0, 0 } };
            boja.normalitza();
            bool dins = true;
            for (int i = 0; i < 1000; ++i) { const double v = boja.valor (i / 1000.0); dins = dins && v >= 0.0 && v <= 1.0 && std::isfinite (v); }
            comprova (dins && boja.punts[0].outX <= 0.5 && boja.punts[1].inX >= -0.5, "nanses limitades al seu tram");
        });

        prova ("1.90 BUMP: es respecten el màxim i el mínim; el mínim pot ser silenci", [&]
        {
            ContextMusical cm;
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            Bump b; b.posaContext (&cm); b.prepara (48000.0, 256);
            gate (b, "1/8");
            b.posa (Maxim, -6.0f); b.posa (Minim, -18.0f); b.posa (Suavitat, 1.0f);
            const auto o = toca (b, cm, 48000.0, 0.0, 4.0, 256);
            float mx = 0.0f, mn = 9.0f;
            for (size_t i = 4800; i < o.l.size(); ++i) { mx = std::max (mx, o.l[i]); mn = std::min (mn, o.l[i]); }
            comprova (std::abs (mx - std::pow (10.0f, -6.0f / 20.0f)) < 0.002f, "el màxim és -6 dB");
            comprova (std::abs (mn - std::pow (10.0f, -18.0f / 20.0f)) < 0.002f, "el mínim és -18 dB");
            b.posa (Minim, silenciDb);
            const auto o2 = toca (b, cm, 48000.0, 0.0, 1.0, 256);
            comprova (o2.l[(size_t) (0.2 * 48000)] < 1e-6f, "a -60 dB és silenci total");
            b.posa (Quantitat, 0.0f);
            const auto o3 = toca (b, cm, 48000.0, 0.0, 0.5, 256);
            comprova (std::abs (o3.l[12000] - 1.0f) < 1e-4f && std::abs (o3.l[5000] - 1.0f) < 1e-4f, "amb quantitat 0 el so no canvia");
        });

        prova ("1.90 BUMP: sense clics (suavitat, canvis de corba i de paràmetres sonant)", [&]
        {
            ContextMusical cm;
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            Bump b; b.posaContext (&cm); b.prepara (48000.0, 64);
            gate (b, "1/8");
            b.posa (Suavitat, 1.0f);
            auto salt = [] (const std::vector<float>& v) { float s = 0.0f; for (size_t i = 1; i < v.size(); ++i) s = std::max (s, std::fabs (v[i] - v[i - 1])); return s; };
            const auto o = toca (b, cm, 48000.0, 0.0, 2.0, 64);
            comprova (salt (o.l) < 0.03f, "el gate amb 1 ms de suavitat no fa salts (màx " + std::to_string (salt (o.l)) + ")");
            // canvi de preset (corba i mínim) mentre sona
            Sortida tot;
            for (int k = 0; k < 20; ++k)
            {
                const auto& p = presetsFabrica()[(size_t) k % presetsFabrica().size()];
                b.posaEstat (p.estat);
                b.posa (Suavitat, std::max (1.0f, b.valor (Suavitat)));
                const auto t = toca (b, cm, 48000.0, k * 0.1, 0.1, 64);
                tot.l.insert (tot.l.end(), t.l.begin(), t.l.end());
            }
            comprova (salt (tot.l) < 0.04f, "canviant de preset sonant, cap salt (màx " + std::to_string (salt (tot.l)) + ")");
            comprova (totFinit (tot.l), "valors vàlids");
        });

        prova ("1.90 BUMP: autopan (desfase L/R al 50 %)", [&]
        {
            ContextMusical cm;
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            Bump b; b.posaContext (&cm); b.prepara (48000.0, 256);
            gate (b, "1/4");
            b.posa (DesfaseLR, 50.0f);
            const auto o = toca (b, cm, 48000.0, 0.0, 2.0, 256);
            comprova (o.l[3000] > 0.999f && o.r[3000] < 1e-6f, "a la primera meitat sona l'esquerre");
            comprova (o.l[15000] < 1e-6f && o.r[15000] > 0.999f, "a la segona meitat sona el dret");
        });

        prova ("1.90 BUMP: presets de fàbrica i desar / tornar a obrir conserva la corba", []
        {
            const auto& v = presetsFabrica();
            int trobats = 0;
            for (const char* nom : { "Classic Tremolo", "Soft Pump", "Deep Pump", "Sidechain Style", "Trance Gate", "Triangle", "Hard Gate", "Slow Swell" })
                for (const auto& p : v) if (p.nom == nom) ++trobats;
            comprova (trobats == 8, "hi són els 8 presets demanats");
            bool iguals = true, diferents = true;
            for (size_t i = 0; i < v.size(); ++i)
            {
                Bump a; a.posaEstat (v[i].estat);
                Bump c; c.posaEstat (a.estat());
                iguals = iguals && a.estat() == c.estat() && a.estat() == v[i].estat && a.corba().punts.size() >= 2;
                for (size_t j = 0; j < i; ++j) diferents = diferents && v[i].estat != v[j].estat;
            }
            comprova (iguals, "cada preset es desa i es torna a llegir igual (corba i ajustos)");
            comprova (diferents, "tots els presets són diferents");
            Bump x;
            x.posaEstat ("res a veure");
            comprova (x.corba().punts.size() >= 2, "un estat dolent no trenca res");
        });

        prova ("1.90 BUMP: desar el projecte i tornar-lo a obrir conserva la corba", []
        {
            namespace fs = std::filesystem;
            const auto arrel = fs::temp_directory_path() / "mibase_proves190";
            fs::remove_all (arrel);
            fs::create_directories (arrel);
            Projecte p; p.nom = "Bump"; p.tempo = 120;
            auto r = disc::creaProjecte (arrel, p, "2026-12-09T11:00:00", "09/12/2026 11:00");
            auto q = *disc::llegeix (r.fitxer);
            Bump b;
            b.posaEstat (presetsFabrica()[5].estat);
            Corba c = b.corba();
            c.punts[1].outX = 0.123; c.punts[1].outY = 0.37;
            b.posaCorba (c);
            Insert x; x.id = "i1"; x.plugin = idPlugin; x.nom = nomPlugin; x.estat = b.estat();
            q.insertsMaster.push_back (x);
            comprova (disc::desa (r.fitxer, q, "2026-12-09T11:01:00", "x", false).correcte, "desat");
            const auto l = disc::llegeix (r.fitxer);
            comprova (l.has_value() && ! l->insertsMaster.empty() && l->insertsMaster[0].estat == x.estat, "l'estat del BUMP torna igual");
            if (l.has_value() && ! l->insertsMaster.empty())
            {
                Bump b2;
                b2.posaEstat (l->insertsMaster[0].estat);
                comprova (b2.corba().text() == b.corba().text() && b2.valor (Div) == b.valor (Div), "la corba i la divisió tornen igual");
            }
            fs::remove_all (arrel);
        });

        prova ("1.90 BUMP: poca CPU", [&]
        {
            ContextMusical cm;
            cm.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            Bump b; b.posaContext (&cm); b.prepara (48000.0, 128);
            b.posaEstat (presetsFabrica()[0].estat);
            const auto t0 = std::chrono::steady_clock::now();
            toca (b, cm, 48000.0, 0.0, 60.0, 128);
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("        (60 s de so en %.3f s)\n", s);
            comprova (s < 1.0, "60 s de so es processen en menys d'1 s");
        });
    }
}
