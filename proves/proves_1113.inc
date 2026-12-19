// 1.113: l'afinador i el Mode assaig.
namespace
{
    namespace af = mibase::afinador;
    namespace as = mibase::assaig;
    constexpr double kPi1113 = 3.14159265358979323846;

    /** Una corda pulsada senzilla (Karplus-Strong): harmònics que s'apaguen, com una guitarra o un baix. */
    std::vector<float> corda (double hz, double fs, double seg, unsigned llavor = 1)
    {
        const size_t n = (size_t) (seg * fs);
        std::vector<float> y (n);
        // el llaç fa: N mostres + 0,5 (la mitjana) + d (un passa-tot): N + 0,5 + d = fs / hz
        const double per = fs / hz;
        int N = (int) std::floor (per - 0.5);
        double d = per - 0.5 - N;
        if (d < 0.2) { --N; d += 1.0; }
        const double a = (1.0 - d) / (1.0 + d);
        std::vector<double> buf ((size_t) N);
        std::mt19937 rng (llavor);
        std::uniform_real_distribution<double> u (-1.0, 1.0);
        for (auto& b : buf) b = u (rng);
        double ant = buf.back(), xa = 0.0, ya = 0.0;
        size_t k = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double x = buf[k];
            const double m = 0.4995 * (x + ant);   // mitjana (pèrdues)
            ant = x;
            const double o = a * m + xa - a * ya;  // passa-tot (afinació fina)
            xa = m; ya = o;
            buf[k] = o;
            y[i] = (float) (0.5 * x);
            k = (k + 1) % buf.size();
        }
        return y;
    }
    std::vector<float> sinusM (double hz, double fs, double seg, double amp = 0.4)
    {
        std::vector<float> y ((size_t) (seg * fs));
        for (size_t i = 0; i < y.size(); ++i) y[i] = (float) (amp * std::sin (2 * kPi1113 * hz * (double) i / fs));
        return y;
    }
    double centsDe (double hz, double ref) { return 1200.0 * std::log2 (hz / ref); }

    void proves1113()
    {
        prova ("1.113 Afinador: les cordes de totes les afinacions, amb menys d'1 cèntim d'error", []
        {
            for (double fs : { 44100.0, 48000.0, 96000.0 })
                for (const auto& a : af::afinacions())
                    for (int nota : a.notes)
                    {
                        const double hz = 440.0 * std::pow (2.0, (nota - 69) / 12.0);
                        const auto y = sinusM (hz, fs, 0.2);
                        const auto r = af::analitzaBloc (y.data(), (int) std::min<size_t> (y.size(), (size_t) (0.09 * fs)), fs);
                        comprova (r.to && std::abs (centsDe (r.hz, hz)) < 1.0,
                                  std::string (a.nom) + " " + af::nomNota (nota) + " a " + std::to_string ((int) fs) + " Hz: " + std::to_string (centsDe (r.hz, hz)) + " cèntims");
                    }
        });

        prova ("1.113 Afinador: una corda real (amb harmònics) no es confon d'octava i diu la corda més propera", []
        {
            const double fs = 48000.0;
            const auto& est = af::afinacions()[0];
            const auto& baix = af::afinacions()[4];
            for (const auto* a : { &est, &baix })
                for (int nota : a->notes)
                    for (double desafinat : { -23.0, 0.0, 17.0 })
                    {
                        const double hz = 440.0 * std::pow (2.0, (nota - 69 + desafinat / 100.0) / 12.0);
                        const auto y = corda (hz, fs, 0.5, (unsigned) nota);
                        const auto r = af::analitzaBloc (y.data() + (size_t) (0.1 * fs), (int) (0.09 * fs), fs);
                        const auto p = af::mesProper (*a, r.nota);
                        comprova (r.to && p.nota == nota && std::abs (p.cents - desafinat) < 2.0,
                                  af::nomNota (nota) + " " + std::to_string ((int) desafinat) + " c: llegeix " + af::nomNota (p.nota) + " "
                                      + std::to_string (p.cents) + " c");
                    }
        });

        prova ("1.113 Afinador: silenci i soroll no donen nota; La de referència i cromàtic; per l'anell, com a la targeta", []
        {
            const double fs = 48000.0;
            std::vector<float> silenci (4320, 0.0f);
            comprova (! af::analitzaBloc (silenci.data(), 4320, fs).to, "el silenci no dona cap nota");
            std::mt19937 rng (9); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
            std::vector<float> soroll (4320); for (auto& x : soroll) x = u (rng);
            comprova (! af::analitzaBloc (soroll.data(), 4320, fs).to, "el soroll no dona cap nota");
            const auto y = sinusM (442.0, fs, 0.2);
            const auto r = af::analitzaBloc (y.data(), 4320, fs, 442.0);
            comprova (std::abs (r.nota - 69.0) < 0.01, "amb La = 442 Hz, un La de 442 Hz està afinat");
            const auto p = af::mesProper (af::afinacions().back(), 61.3);
            comprova (p.nota == 61 && std::abs (p.cents - 30.0) < 1e-6 && af::nomNota (61) == "C#4", "cromàtic: la nota més propera, amb sostinguts");
            af::Afinador a;
            a.prepara (fs);
            a.actiu.store (true);
            const auto c = corda (82.41, fs, 1.0, 3);
            for (size_t i = 0; i + 256 <= c.size(); i += 256) a.alimenta (c.data() + i, 256);
            const auto l = a.analitza();
            comprova (l.to && std::abs (centsDe (l.hz, 82.41)) < 2.0, "pel camí de la targeta (a trossos de 256): Mi greu (" + std::to_string (l.hz) + " Hz)");
        });

        prova ("1.113 Mode assaig: acords amb sostinguts i transportats, les dades van i tornen en JSON", []
        {
            comprova (as::ambSostinguts ("Bb") == "A#" && as::ambSostinguts ("Ebm") == "D#m" && as::ambSostinguts ("Ab/C") == "G#/C", "bemolls a sostinguts");
            comprova (as::ambSostinguts ("Am", 2) == "Bm" && as::ambSostinguts ("C/E", -1) == "B/D#" && as::ambSostinguts ("F#7", 1) == "G7", "transportats");
            as::Dades d;
            d.durada = 10.0; d.bpm = 120.0; d.tonalitat = "Am"; d.compassos = { 0.0, 2.0, 4.0, 6.0 };
            d.acords = { { 0.0, 2.0, "Am" }, { 2.0, 4.0, "F" } };
            d.parts = { { 0.0, 4.0, "Estrofa", 'A' }, { 4.0, 6.0, "Tornada", 'B' } };
            d.correcte = true;
            as::Dades e;
            comprova (as::deJson (as::aJson (d), e) && e.acords.size() == 2 && e.acords[1].nom == "F" && e.parts[1].nom == "Tornada"
                      && e.compassos.size() == 4 && std::abs (e.bpm - 120.0) < 1e-9, "JSON d'anada i tornada");
            comprova (as::compasA (d, 2.5) == 1 && as::compasA (d, 7.0) == -1, "quin compàs és a cada segon");
        });

        prova ("1.113 Mode assaig: sona, bucle sense clics, instruments silenciables, velocitat sense canviar el to i transport", []
        {
            const double fsS = 48000.0, fsF = 44100.0;
            // la «cançó»: un La (bateria → soroll curt) i un Mi (baix); la mescla és la suma
            auto fes = [&] (double hz) { auto s = std::make_shared<as::So>(); s->fs = fsF; s->L = sinusM (hz, fsF, 6.0, 0.25); return s; };
            as::Versio o;
            o.so[as::Bateria] = fes (440.0);
            o.so[as::Baix] = fes (164.81);
            o.so[as::Veu] = fes (659.25);
            o.so[as::Resta] = fes (880.0);
            auto mx = std::make_shared<as::So>(); mx->fs = fsF; mx->L.assign (o.so[1]->L.size(), 0.0f);
            for (int f = 1; f < as::numFonts; ++f) for (size_t i = 0; i < mx->L.size(); ++i) mx->L[i] += o.so[(size_t) f]->L[i];
            o.so[as::Mescla] = mx;
            auto v1 = as::fesVersio (o, 1.0, 0);
            comprova (v1 != nullptr && v1->so[as::Mescla] == o.so[as::Mescla], "a 100 % i 0 semitons, els originals (sense refer res)");

            as::Reproductor r;
            r.prepara (fsS);
            r.posaVersio (v1);
            r.toca();
            std::vector<float> L ((size_t) (3 * fsS), 0.0f), R = L;
            for (size_t a = 0; a < L.size(); a += 512) r.processa (L.data() + a, R.data() + a, (int) std::min<size_t> (512, L.size() - a));
            comprova (std::abs (r.posicio() - 3.0) < 0.02, "avança al ritme de la cançó (" + std::to_string (r.posicio()) + " s)");
            comprova (pic (L, (size_t) fsS, L.size()) > 0.3f, "sona");

            // silenciar la bateria (La 440) i el La agut (880): només queden 165 i 659
            r.guany[as::Bateria].store (0.0f); r.guany[as::Resta].store (0.0f);
            std::vector<float> M ((size_t) fsS, 0.0f), MR = M;
            for (size_t a = 0; a < M.size(); a += 512) r.processa (M.data() + a, MR.data() + a, (int) std::min<size_t> (512, M.size() - a));
            const double a440 = to (M, (size_t) (0.3 * fsS), 16384, 440.0, fsS), a165 = to (M, (size_t) (0.3 * fsS), 16384, 164.81, fsS);
            comprova (dbDe (a440) < dbDe (a165) - 40.0, "la bateria silenciada no se sent (" + std::to_string (dbDe (a440) - dbDe (a165)) + " dB)");
            r.guany[as::Bateria].store (1.0f); r.guany[as::Resta].store (1.0f);

            // bucle de 1 a 2 s: sense clics en tornar a començar
            r.vesA (0.9);
            r.posaBucle (1.0, 2.0);
            std::vector<float> B ((size_t) (4 * fsS), 0.0f), BR = B;
            for (size_t a = 0; a < B.size(); a += 256) r.processa (B.data() + a, BR.data() + a, (int) std::min<size_t> (256, B.size() - a));
            comprova (r.posicio() >= 1.0 && r.posicio() < 2.0, "el bucle torna a començar (" + std::to_string (r.posicio()) + " s)");
            comprova (crestaD2 (B, (size_t) (0.3 * fsS), fsS) < 6.0f, "el bucle no fa clic (" + std::to_string (crestaD2 (B, (size_t) (0.3 * fsS), fsS)) + ")");
            r.posaBucle (0.0, 0.0);

            // 75 %: el to no canvia i el temps s'allarga
            const auto t0 = std::chrono::steady_clock::now();
            auto v75 = as::fesVersio (o, 0.75, 0);
            const double seg = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("        versió al 75 %% (5 sons de 6 s): %.2f s\n", seg);
            comprova (v75 != nullptr && std::abs ((double) v75->so[as::Mescla]->mida() / fsF - 8.0) < 0.05, "al 75 % el so dura 8 s");
            as::Reproductor r2; r2.prepara (fsS); r2.posaVersio (v75); r2.guany[as::Bateria].store (0.0f); r2.guany[as::Veu].store (0.0f); r2.guany[as::Resta].store (0.0f);
            r2.vesA (1.0); r2.toca();
            std::vector<float> S ((size_t) (2 * fsS), 0.0f), SR = S;
            for (size_t a = 0; a < S.size(); a += 512) r2.processa (S.data() + a, SR.data() + a, (int) std::min<size_t> (512, S.size() - a));
            comprova (std::abs (r2.posicio() - 2.5) < 0.02, "al 75 %, en 2 s la cançó avança 1,5 s");
            const auto l75 = af::analitzaBloc (S.data() + (size_t) fsS, 8192, fsS);
            comprova (l75.to && std::abs (centsDe (l75.hz, 164.81)) < 5.0, "al 75 % el baix continua sent un Mi (" + std::to_string (l75.hz) + " Hz)");
            // +2 semitons: el Mi passa a Fa#
            auto vT = as::fesVersio (o, 1.0, 2);
            as::Reproductor r3; r3.prepara (fsS); r3.posaVersio (vT); r3.guany[as::Bateria].store (0.0f); r3.guany[as::Veu].store (0.0f); r3.guany[as::Resta].store (0.0f);
            r3.vesA (1.0); r3.toca();
            std::vector<float> T ((size_t) (2 * fsS), 0.0f), TR = T;
            for (size_t a = 0; a < T.size(); a += 512) r3.processa (T.data() + a, TR.data() + a, (int) std::min<size_t> (512, T.size() - a));
            const auto lt = af::analitzaBloc (T.data() + (size_t) fsS, 8192, fsS);
            comprova (lt.to && std::abs (centsDe (lt.hz, 164.81 * std::pow (2.0, 2.0 / 12.0))) < 5.0, "+2 semitons: Mi → Fa# (" + std::to_string (lt.hz) + " Hz)");
            comprova (std::abs (r3.posicio() - 3.0) < 0.02, "transportat, el temps no canvia");

            // canviar de versió mentre sona: continua al mateix lloc i sense clic
            as::Reproductor r4; r4.prepara (fsS); r4.posaVersio (v1); r4.toca();
            std::vector<float> C ((size_t) (3 * fsS), 0.0f), CR = C;
            for (size_t a = 0; a < C.size(); a += 512)
            {
                if (a == (size_t) (1.5 * fsS) / 512 * 512) r4.posaVersio (v75);
                r4.processa (C.data() + a, CR.data() + a, (int) std::min<size_t> (512, C.size() - a));
            }
            comprova (std::abs (r4.posicio() - (1.5 + 1.5 * 0.75)) < 0.03, "canviar la velocitat no fa saltar la cançó (" + std::to_string (r4.posicio()) + " s)");
        });
    }
}
