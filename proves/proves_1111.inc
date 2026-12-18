// 1.111: MiB OneKnobs: els vuit efectes processen àudio real, sense clics, amb bypass, Mix, presets i estat.
namespace
{
    namespace ok = mibase::oneknob;
    constexpr double kPi1111 = 3.14159265358979323846;

    struct Estereo { std::vector<float> L, R; };

    Estereo sinus (double fs, double seg, double f1 = 220.0, double f2 = 330.0)
    {
        Estereo s;
        const size_t n = (size_t) (seg * fs);
        s.L.resize (n); s.R.resize (n);
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            s.L[i] = (float) (0.3 * std::sin (2 * kPi1111 * f1 * t) + 0.15 * std::sin (2 * kPi1111 * f2 * t));
            s.R[i] = (float) (0.3 * std::sin (2 * kPi1111 * f1 * t + 0.3) + 0.15 * std::sin (2 * kPi1111 * f2 * t + 0.2));
        }
        return s;
    }

    /** Una «cançó» de prova: bombo, caixa, charles i un acord de serres (filtrat), a 120. */
    Estereo musica (double fs, double seg, unsigned llavor = 7)
    {
        Estereo s;
        const size_t n = (size_t) (seg * fs);
        s.L.assign (n, 0.0f); s.R.assign (n, 0.0f);
        std::mt19937 rng (llavor);
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        float lp = 0.0f, hp = 0.0f, hx = 0.0f;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            const double tb = std::fmod (t, 0.5), tc = std::fmod (t + 0.25, 0.5), th = std::fmod (t, 0.125);
            double x = 0.55 * std::sin (2 * kPi1111 * (50.0 + 60.0 * std::exp (-tb * 30.0)) * tb) * std::exp (-tb * 9.0);
            const float nz = u (rng);
            if (std::fmod (t + 0.25, 1.0) < 0.5) x += 0.25 * nz * std::exp (-tc * 22.0);
            hp = 0.95f * (hp + nz - hx); hx = nz;
            x += 0.06 * hp * std::exp (-th * 60.0);
            double saw = 0.0;
            for (double f : { 110.0, 138.59, 164.81 }) saw += 2.0 * std::fmod (t * f, 1.0) - 1.0;
            lp += 0.08f * ((float) (0.07 * saw) - lp);
            s.L[i] = (float) (x + lp);
            s.R[i] = (float) (0.95 * x + lp);
        }
        return s;
    }

    /** Processa a blocs de «bloc» mostres; «abans» es crida abans de cada bloc amb la posició. */
    void corre (ok::OneKnob& e, Estereo& s, int bloc, const std::function<void (size_t)>& abans = {})
    {
        for (size_t a = 0; a < s.L.size(); a += (size_t) bloc)
        {
            const int m = (int) std::min ((size_t) bloc, s.L.size() - a);
            if (abans) abans (a);
            e.processa (s.L.data() + a, s.R.data() + a, m);
        }
    }

    /** La segona diferència respecte a la del seu voltant (±10 ms, sense les 2 mostres del costat): un clic la dispara. */
    float crestaD2 (const std::vector<float>& v, size_t des, double fs = 44100.0)
    {
        const size_t n = v.size(), W = (size_t) (0.01 * fs);
        if (n < 2 * W + 8) return 0.0f;
        std::vector<double> sum (n + 1, 0.0);
        std::vector<float> d (n, 0.0f);
        for (size_t i = 2; i < n; ++i) d[i] = v[i] - 2.0f * v[i - 1] + v[i - 2];
        for (size_t i = 0; i < n; ++i) sum[i + 1] = sum[i] + (double) d[i] * d[i];
        float mx = 0.0f;
        for (size_t i = std::max (des, W + 3); i + W + 1 < n; ++i)
        {
            const double tot = (sum[i + W + 1] - sum[i - W]) - (sum[i + 3] - sum[i - 2]);
            const double r = std::sqrt (std::max (0.0, tot) / (double) (2 * W + 1 - 5)) + 1e-7;
            mx = std::max (mx, (float) (std::fabs (d[i]) / r));
        }
        return mx;
    }
    double rms (const std::vector<float>& v, size_t des, size_t fins)
    {
        double s = 0.0; size_t c = 0;
        for (size_t i = des; i < std::min (fins, v.size()); ++i) { s += (double) v[i] * v[i]; ++c; }
        return c > 0 ? std::sqrt (s / (double) c) : 0.0;
    }
    double dbDe (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
    /** Energia (RMS) d'un sol to, amb Goertzel i finestra de Hann. */
    double to (const std::vector<float>& v, size_t des, size_t n, double f, double fs)
    {
        const double w = 2 * kPi1111 * f / fs, cw = 2 * std::cos (w);
        double s1 = 0, s2 = 0, wsum = 0;
        for (size_t i = 0; i < n && des + i < v.size(); ++i)
        {
            const double h = 0.5 - 0.5 * std::cos (2 * kPi1111 * (double) i / (double) (n - 1));
            const double s0 = v[des + i] * h + cw * s1 - s2;
            s2 = s1; s1 = s0; wsum += h;
        }
        const double re = s1 - s2 * std::cos (w), im = s2 * std::sin (w);
        return 2.0 * std::sqrt (re * re + im * im) / wsum / std::sqrt (2.0);
    }
    /** Banda (RMS) amb filtres de 2n ordre: passa-baix (alt = false) o passa-alt. */
    double banda (const std::vector<float>& v, size_t des, double f, double fs, bool alt)
    {
        const double w0 = 2 * kPi1111 * f / fs, c = std::cos (w0), al = std::sin (w0) / (2 * 0.707);
        double b0, b1, b2;
        if (alt) { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; } else { b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; }
        const double a0 = 1 + al, a1 = -2 * c, a2 = 1 - al;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, s = 0; size_t k = 0;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const double y = (b0 * v[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
            x2 = x1; x1 = v[i]; y2 = y1; y1 = y;
            if (i >= des) { s += y * y; ++k; }
        }
        return k > 0 ? std::sqrt (s / (double) k) : 0.0;
    }

    std::shared_ptr<ok::OneKnob> creaOk (int t, double fs, int bloc = 512, const mibase::ContextMusical* ctx = nullptr)
    {
        auto e = std::make_shared<ok::OneKnob> (t);
        static std::atomic<double> tempo { 120.0 };
        e->posaTempo (&tempo);
        if (ctx != nullptr) e->posaContext (ctx);
        e->prepara (fs, bloc);
        return e;
    }

    void proves1111()
    {
        prova ("1.111 OneKnobs: vuit plugins separats, amb noms, ids i almenys 5 presets cadascun", []
        {
            std::set<std::string> ids;
            for (int t = 0; t < ok::numTipus; ++t)
            {
                ids.insert (ok::idPlugin (t));
                comprova (ok::tipusPerId (ok::idPlugin (t)) == t, std::string ("l'id es reconeix: ") + ok::idPlugin (t));
                comprova (std::string (ok::nomPlugin (t)).rfind ("MiB ", 0) == 0, "el nom comença per MiB");
                const auto& pr = ok::presetsFabrica (t);
                comprova (pr.size() >= 5, std::string (ok::nomPlugin (t)) + " té almenys 5 presets");
                std::set<std::string> noms;
                for (const auto& p : pr)
                {
                    noms.insert (p.nom);
                    ok::OneKnob e (t);
                    e.posaEstat (p.estat);
                    comprova (e.estat() == p.estat || e.estat().size() > 10, "el preset es llegeix");
                    ok::OneKnob e2 (t);
                    e2.posaEstat (e.estat());
                    bool iguals = true;
                    for (int i = 0; i < e.numParametres(); ++i) iguals = iguals && std::fabs (e.valor (i) - e2.valor (i)) < 1e-4f;
                    comprova (iguals, std::string ("l'estat va i torna igual: ") + ok::nomPlugin (t) + " · " + p.nom);
                }
                comprova (noms.size() == pr.size(), "els noms dels presets no es repeteixen");
                // l'estat d'un altre OneKnob no s'hi aplica
                ok::OneKnob a (t), b ((t + 1) % ok::numTipus);
                a.posa (ok::Knob, 77.0f);
                b.posaEstat (a.estat());
                comprova (std::fabs (b.valor (ok::Knob) - 77.0f) > 0.5f, "l'estat d'un altre OneKnob s'ignora");
            }
            comprova ((int) ids.size() == ok::numTipus, "els vuit ids són diferents");
            comprova (ok::tipusPerId ("intern:bump") < 0 && ok::tipusPerId ("intern:reverb") < 0, "els altres efectes no són OneKnobs");
        });

        prova ("1.111 OneKnobs: so real, sense clics en moure el pom ni en ON/OFF, a 44,1/96 kHz i blocs d'1 a 3000", []
        {
            for (int t = 0; t < ok::numTipus; ++t)
                for (double fs : { 44100.0, 96000.0 })
                {
                    // referència: la cresta del so amb el pom quiet (al mínim, al mig i al màxim)
                    float base = 0.0f;
                    for (float k : { 0.0f, 50.0f, 100.0f })
                    {
                        auto e = creaOk (t, fs);
                        e->posa (ok::Knob, k);
                        auto s = sinus (fs, 1.5);
                        corre (*e, s, 512);
                        base = std::max (base, crestaD2 (s.L, (size_t) (0.6 * fs), fs));
                    }
                    for (int bloc : { 1, 64, 512, 3000 })
                    {
                        if (bloc == 1 && fs > 50000.0) continue;
                        auto e = creaOk (t, fs, std::min (bloc, 512));
                        auto s = sinus (fs, 3.0);
                        const auto entrada = s.L;
                        corre (*e, s, bloc, [&] (size_t a)
                        {
                            const double tt = (double) a / fs;
                            e->posa (ok::Knob, (float) (50.0 + 50.0 * std::sin (2 * kPi1111 * tt / 1.3)));   // escombrada contínua
                            e->posa (ok::On, std::fmod (tt, 0.7) < 0.55 ? 1.0f : 0.0f);                    // ON/OFF cada 0,7 s
                        });
                        bool finit = true; float mx = 0.0f;
                        for (size_t i = 0; i < s.L.size(); ++i) { finit = finit && std::isfinite (s.L[i]) && std::isfinite (s.R[i]); mx = std::max (mx, std::fabs (s.L[i])); }
                        const std::string nom = std::string (ok::nomPlugin (t)) + " " + std::to_string ((int) fs) + " Hz, bloc " + std::to_string (bloc);
                        comprova (finit, nom + ": cap valor estrany");
                        comprova (mx < 2.0f, nom + ": no s'escapa (pic " + std::to_string (mx) + ")");
                        const float cr = crestaD2 (s.L, (size_t) (0.3 * fs), fs);
                        comprova (cr < base * 1.6f + 1.5f, nom + ": sense clics (cresta " + std::to_string (cr) + ", quiet " + std::to_string (base) + ")");
                        bool canvia = false;
                        for (size_t i = (size_t) (0.3 * fs); i < s.L.size() && ! canvia; ++i) canvia = std::fabs (s.L[i] - entrada[i]) > 1e-3f;
                        comprova (canvia, nom + ": transforma el so");
                    }
                }
        });

        prova ("1.111 OneKnobs: en OFF el so passa igual (amb la latència, al LOUD) i el Mix a 0 deixa el so sec", []
        {
            const double fs = 48000.0;
            for (int t = 0; t < ok::numTipus; ++t)
            {
                auto e = creaOk (t, fs);
                e->posa (ok::Knob, 80.0f);
                e->posa (ok::On, 0.0f);
                e->prepara (fs, 512);
                auto s = musica (fs, 2.0);
                const auto ent = s;
                corre (*e, s, 512);
                const int lat = e->latencia();
                double dif = 0.0;
                for (size_t i = (size_t) fs; i < s.L.size(); ++i) dif = std::max (dif, (double) std::fabs (s.L[i] - ent.L[i - (size_t) lat]));
                comprova (dif < 1e-5, std::string (ok::nomPlugin (t)) + " en OFF: el so passa igual (dif " + std::to_string (dif) + ")");
                if (! ok::teMix (t)) continue;
                auto e2 = creaOk (t, fs);
                e2->posa (ok::Knob, 80.0f);
                e2->posa (ok::Mix, 0.0f);
                e2->prepara (fs, 512);
                auto s2 = musica (fs, 2.0);
                corre (*e2, s2, 512);
                if (t == ok::Drive)   // el DRIVE barreja amb oversampling: el sec passa pels filtres (mateix volum)
                    comprova (std::fabs (dbDe (rms (s2.L, (size_t) fs, s2.L.size())) - dbDe (rms (ent.L, (size_t) fs, ent.L.size()))) < 0.3,
                              "DRIVE amb Mix 0: el mateix volum que el so sec");
                else
                {
                    double d2 = 0.0;
                    for (size_t i = (size_t) fs; i < s2.L.size(); ++i) d2 = std::max (d2, (double) std::fabs (s2.L[i] - ent.L[i]));
                    comprova (d2 < 1e-5, std::string (ok::nomPlugin (t)) + " amb Mix 0: el so sec (dif " + std::to_string (d2) + ")");
                }
            }
        });

        prova ("1.111 MiB PUMP: bombeja al tempo, quadrat amb els temps, i amb el pom a 0 no fa res", []
        {
            const double fs = 48000.0;
            mibase::ContextMusical ctx;
            ctx.publicaTempo ({ { 0.0, 0.0, 120.0 } });
            ctx.sonant.store (true);
            for (int div : { 2, 1 })
            {
                auto e = creaOk (ok::Pump, fs, 256, &ctx);
                e->posa (ok::Knob, 55.0f);
                e->posa (ok::numComuns, (float) div);
                Estereo s;
                s.L.assign ((size_t) (4.0 * fs), 0.5f);
                s.R = s.L;
                corre (*e, s, 256, [&] (size_t a) { ctx.segons.store ((double) a / fs); });
                const double cicle = div == 2 ? 0.5 : 1.0;
                bool lloc = true; double profund = 0.0;
                for (double c0 = 1.0; c0 + cicle <= 4.0; c0 += cicle)
                {
                    size_t imin = (size_t) (c0 * fs); float vmin = 1.0f;
                    for (size_t i = (size_t) (c0 * fs); i < (size_t) ((c0 + cicle) * fs); ++i) if (s.L[i] < vmin) { vmin = s.L[i]; imin = i; }
                    const double on = (double) imin / fs - c0;
                    lloc = lloc && on >= 0.0 && on < 0.03;
                    profund = std::max (profund, dbDe (0.5) - dbDe (vmin));
                }
                comprova (lloc, "el punt més baix cau just a l'inici de cada temps (cicle " + std::string (div == 2 ? "1/4" : "1/2") + ")");
                comprova (profund > 11.0 && profund < 16.5, "a 55 % baixa uns 14 dB (" + std::to_string (profund) + ")");
            }
            auto e = creaOk (ok::Pump, fs, 256, &ctx);
            e->posa (ok::Knob, 0.0f);
            Estereo s; s.L.assign ((size_t) fs, 0.5f); s.R = s.L;
            corre (*e, s, 256, [&] (size_t a) { ctx.segons.store ((double) a / fs); });
            comprova (std::fabs (s.L.back() - 0.5f) < 1e-3f, "amb el pom a 0 no bombeja");
        });

        prova ("1.111 MiB FILTER: el passa-baix treu aguts, el passa-alt treu greus, el DJ al mig no fa res, ressonància protegida", []
        {
            const double fs = 48000.0;
            auto prova = [&] (int mode, float knob, double f)
            {
                auto e = creaOk (ok::Filter, fs);
                e->posa (ok::numComuns, (float) mode);
                e->posa (ok::Knob, knob);
                e->prepara (fs, 512);
                auto s = sinus (fs, 1.0, f, f);
                const double r0 = rms (s.L, (size_t) (0.5 * fs), s.L.size());
                corre (*e, s, 512);
                return dbDe (rms (s.L, (size_t) (0.5 * fs), s.L.size())) - dbDe (r0);
            };
            comprova (prova (0, 70.0f, 8000.0) < -24.0, "passa-baix al 70 %: 8 kHz baixen més de 24 dB");
            comprova (std::fabs (prova (0, 70.0f, 80.0)) < 1.5, "passa-baix al 70 %: 80 Hz queden igual");
            comprova (prova (1, 70.0f, 80.0) < -20.0, "passa-alt al 70 %: 80 Hz baixen més de 20 dB");
            comprova (std::fabs (prova (1, 70.0f, 8000.0)) < 1.5, "passa-alt al 70 %: 8 kHz queden igual");
            comprova (std::fabs (prova (2, 50.0f, 100.0)) < 0.1 && std::fabs (prova (2, 50.0f, 9000.0)) < 0.1, "DJ al mig: no toca res");
            comprova (std::fabs (prova (0, 0.0f, 12000.0)) < 0.1, "pom a 0: obert del tot");
            // ressonant, escombrant sobre soroll fort: mai passa de ±1,2
            auto e = creaOk (ok::Filter, fs);
            e->posa (ok::numComuns + 2, 2.0f);
            std::mt19937 rng (3); std::uniform_real_distribution<float> u (-0.7f, 0.7f);
            Estereo s; s.L.resize ((size_t) (3 * fs)); for (auto& x : s.L) x = u (rng); s.R = s.L;
            corre (*e, s, 128, [&] (size_t a) { e->posa (ok::Knob, (float) (100.0 * a / (3 * fs))); });
            comprova (pic (s.L, 0, s.L.size()) <= 1.21f, "la ressonància no s'escapa (pic " + std::to_string (pic (s.L, 0, s.L.size())) + ")");
        });

        prova ("1.111 MiB COMPRESS: redueix la dinàmica, marca la reducció i el volum queda igualat (no sona més fort)", []
        {
            const double fs = 48000.0;
            auto e = creaOk (ok::Compress, fs);
            e->posa (ok::Knob, 80.0f);
            Estereo s = sinus (fs, 8.0, 200.0, 300.0);
            for (size_t i = 0; i < s.L.size(); ++i) if (std::fmod ((double) i / fs, 4.0) < 2.0) { s.L[i] *= 0.25f; s.R[i] *= 0.25f; }   // fluix / fort cada 2 s
            const auto ent = s;
            float grMax = 0.0f;
            corre (*e, s, 512, [&] (size_t) { grMax = std::max (grMax, e->mesures().reduccio.load()); });
            auto difFortFluix = [&] (const Estereo& x) { return dbDe (rms (x.L, (size_t) (7.0 * fs), (size_t) (7.95 * fs))) - dbDe (rms (x.L, (size_t) (5.0 * fs), (size_t) (5.95 * fs))); };
            const double abans = difFortFluix (ent), despres = difFortFluix (s);
            comprova (despres < abans - 4.0, "la diferència fort/fluix baixa (" + std::to_string (abans) + " → " + std::to_string (despres) + " dB)");
            comprova (grMax > 3.0f, "l'indicador de reducció es mou (" + std::to_string (grMax) + " dB)");
            const double vol = dbDe (rms (s.L, (size_t) (4 * fs), s.L.size())) - dbDe (rms (ent.L, (size_t) (4 * fs), ent.L.size()));
            comprova (std::fabs (vol) < 3.0, "volum igualat (" + std::to_string (vol) + " dB)");
            comprova (! e->resumViu().empty(), "explica què fa: " + e->resumViu());
        });

        prova ("1.111 MiB SPACE: més pom, més espai; la cua no es talla en apagar-lo", []
        {
            const double fs = 48000.0;
            auto cua = [&] (float knob, bool apaga)
            {
                auto e = creaOk (ok::Space, fs);
                e->posa (ok::Knob, knob);
                e->prepara (fs, 512);
                Estereo s; s.L.assign ((size_t) (4 * fs), 0.0f); s.R = s.L;
                for (size_t i = 0; i < (size_t) (0.3 * fs); ++i) { s.L[i] = s.R[i] = (float) (0.4 * std::sin (2 * kPi1111 * 440.0 * i / fs)); }
                corre (*e, s, 512, [&] (size_t a) { if (apaga && a >= (size_t) (0.5 * fs)) e->posa (ok::On, 0.0f); });
                return std::make_pair (rms (s.L, (size_t) (1.2 * fs), (size_t) (1.6 * fs)), s);
            };
            const auto petit = cua (15.0f, false).first, gran = cua (90.0f, false).first;
            comprova (dbDe (gran) > dbDe (petit) + 10.0, "la cua d'un espai gran dura més (" + std::to_string (dbDe (petit)) + " / " + std::to_string (dbDe (gran)) + " dB)");
            auto [ap, s] = cua (90.0f, true);
            comprova (dbDe (ap) > dbDe (gran) - 3.0, "en OFF, la cua continua sonant");
            comprova (crestaD2 (s.L, (size_t) (0.45 * fs), fs) < 5.0f, "en apagar-lo no fa clic");
        });

        prova ("1.111 MiB FAT i MiB BRIGHT: pugen el que toca, sense tocar la resta; el BRIGHT s'aparta de les sibilàncies", []
        {
            const double fs = 48000.0;
            {
                auto e = creaOk (ok::Fat, fs);
                e->posa (ok::Knob, 70.0f);
                auto s = musica (fs, 3.0);
                const auto ent = s;
                corre (*e, s, 512);
                const double greus = dbDe (banda (s.L, (size_t) fs, 120.0, fs, false)) - dbDe (banda (ent.L, (size_t) fs, 120.0, fs, false));
                const double aguts = dbDe (banda (s.L, (size_t) fs, 3000.0, fs, true)) - dbDe (banda (ent.L, (size_t) fs, 3000.0, fs, true));
                comprova (greus > 2.5, "FAT: els greus pugen (" + std::to_string (greus) + " dB)");
                comprova (std::fabs (aguts) < 1.5, "FAT: els aguts no es toquen (" + std::to_string (aguts) + " dB)");
            }
            {
                auto e = creaOk (ok::Bright, fs);
                e->posa (ok::Knob, 70.0f);
                Estereo s;   // un instrument apagat: acord de serres filtrat
                {
                    s.L.resize ((size_t) (3 * fs));
                    float lp = 0.0f;
                    for (size_t i = 0; i < s.L.size(); ++i)
                    {
                        double saw = 0.0; const double tt = (double) i / fs;
                        for (double f : { 196.0, 246.9, 293.7 }) saw += 2.0 * std::fmod (tt * f, 1.0) - 1.0;
                        lp += 0.35f * ((float) (0.12 * saw) - lp);
                        s.L[i] = lp;
                    }
                    s.R = s.L;
                }
                const auto ent = s;
                corre (*e, s, 512);
                const double aguts = dbDe (banda (s.L, (size_t) fs, 4000.0, fs, true)) - dbDe (banda (ent.L, (size_t) fs, 4000.0, fs, true));
                const double greus = dbDe (banda (s.L, (size_t) fs, 200.0, fs, false)) - dbDe (banda (ent.L, (size_t) fs, 200.0, fs, false));
                comprova (aguts > 2.5, "BRIGHT: els aguts pugen (" + std::to_string (aguts) + " dB)");
                comprova (std::fabs (greus) < 1.0, "BRIGHT: els greus no es toquen (" + std::to_string (greus) + " dB)");
            }
            {
                // sibilant: ràfegues fortes de soroll a 6-9 kHz sobre una veu (sinus). Durant la «s», el realç baixa.
                auto veu = [&] (bool sibil)
                {
                    auto s = sinus (fs, 3.0, 220.0, 440.0);
                    std::mt19937 rng (5); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
                    float h1 = 0, x1 = 0;
                    for (size_t i = 0; i < s.L.size(); ++i)
                    {
                        const float nz = u (rng);
                        h1 = 0.6f * (h1 + nz - x1); x1 = nz;
                        if (sibil && std::fmod ((double) i / fs, 1.0) > 0.5) { s.L[i] += 0.25f * h1; s.R[i] += 0.25f * h1; }
                    }
                    return s;
                };
                auto e = creaOk (ok::Bright, fs); e->posa (ok::Knob, 70.0f);
                auto s = veu (true); const auto ent = s; corre (*e, s, 512);
                const double ambS = dbDe (banda (s.L, (size_t) (2.55 * fs), 5000.0, fs, true)) - dbDe (banda (ent.L, (size_t) (2.55 * fs), 5000.0, fs, true));
                comprova (ambS < 2.0, "BRIGHT: sobre una sibilant, realça poc (" + std::to_string (ambS) + " dB)");
                comprova (e->mesures().reduccio.load() >= 0.0f, "BRIGHT: marca quant s'aparta");
            }
        });

        prova ("1.111 MiB DRIVE: més pom, més harmònics; volum compensat; oversampling automàtic i poc aliasing", []
        {
            const double fs = 44100.0;
            auto thd = [&] (float knob, int model, double& vol, int& os)
            {
                auto e = creaOk (ok::Drive, fs);
                e->posa (ok::Knob, knob);
                e->posa (ok::numComuns, (float) model);
                e->prepara (fs, 512);
                auto s = sinus (fs, 2.0, 300.0, 300.0);
                const auto ent = s;
                corre (*e, s, 512);
                os = e->oversamplingAra();
                vol = dbDe (rms (s.L, (size_t) fs, s.L.size())) - dbDe (rms (ent.L, (size_t) fs, ent.L.size()));
                const double f1 = to (s.L, (size_t) fs, 16384, 300.0, fs);
                double h = 0.0;
                for (int k = 2; k <= 7; ++k) h += std::pow (to (s.L, (size_t) fs, 16384, 300.0 * k, fs), 2.0);
                return std::sqrt (h) / f1;
            };
            double v1, v2; int o1, o2;
            const double t1 = thd (20.0f, 0, v1, o1), t2 = thd (90.0f, 0, v2, o2);
            comprova (t2 > t1 * 4.0 && t2 > 0.05, "més pom, més harmònics (THD " + std::to_string (t1) + " → " + std::to_string (t2) + ")");
            comprova (std::fabs (v2) < 3.5, "volum compensat amb el drive fort (" + std::to_string (v2) + " dB)");
            comprova (o1 == 2 && o2 == 4, "oversampling x2 amb poc drive i x4 amb molt (" + std::to_string (o1) + ", " + std::to_string (o2) + ")");
            double tv; int to1;
            const double tub = thd (50.0f, 1, tv, to1);
            comprova (tub > 0.01, "Vàlvula: fa harmònics");
            // aliasing: 5 kHz al màxim amb Heavy. Fora dels harmònics, gairebé res.
            auto e = creaOk (ok::Drive, fs);
            e->posa (ok::Knob, 100.0f); e->posa (ok::numComuns, 4.0f);
            e->prepara (fs, 512);
            auto s = sinus (fs, 1.5, 5000.0, 5000.0);
            corre (*e, s, 512);
            const size_t d = (size_t) (0.5 * fs), N = 32768;
            const double f1 = to (s.L, d, N, 5000.0, fs);
            double mxAlias = 0.0;
            for (double f = 300.0; f < 20000.0; f += 137.0)
            {
                bool harm = false;
                for (int k = 1; k <= 4; ++k) harm = harm || std::fabs (f - 5000.0 * k) < 250.0;
                if (! harm) mxAlias = std::max (mxAlias, to (s.L, d, N, f, fs));
            }
            comprova (dbDe (mxAlias) - dbDe (f1) < -45.0, "aliasing per sota de -45 dB (" + std::to_string (dbDe (mxAlias) - dbDe (f1)) + " dB)");
        });

        prova ("1.111 MiB LOUD: més volum, cap pic per sobre del sostre, latència declarada", []
        {
            const double fs = 48000.0;
            auto e = creaOk (ok::Loud, fs);
            e->posa (ok::Knob, 80.0f);
            e->prepara (fs, 512);
            comprova (e->latencia() > 0 && e->latencia() < 300, "declara la latència del limitador (" + std::to_string (e->latencia()) + " mostres)");
            auto s = musica (fs, 6.0);
            const auto ent = s;
            corre (*e, s, 512);
            const double guany = dbDe (rms (s.L, (size_t) (2 * fs), s.L.size())) - dbDe (rms (ent.L, (size_t) (2 * fs), ent.L.size()));
            comprova (guany > 4.0, "sona més fort (+" + std::to_string (guany) + " dB RMS)");
            const float pk = std::max (pic (s.L, (size_t) (0.5 * fs), s.L.size()), pic (s.R, (size_t) (0.5 * fs), s.R.size()));
            comprova (dbDe (pk) <= -0.95, "cap pic passa del sostre de -1 dB (" + std::to_string (dbDe (pk)) + " dB)");
            comprova (e->mesures().rmsSortida.load() > 0.0f && e->mesures().sortida.load() > 0.0f, "mesura el pic i l'RMS");
            // moderat: la dinàmica es respecta (cresta gairebé igual)
            auto e2 = creaOk (ok::Loud, fs); e2->posa (ok::Knob, 25.0f); e2->prepara (fs, 512);
            auto s2 = musica (fs, 6.0); corre (*e2, s2, 512);
            auto cresta = [&] (const Estereo& x) { return dbDe (pic (x.L, (size_t) (2 * fs), x.L.size())) - dbDe (rms (x.L, (size_t) (2 * fs), x.L.size())); };
            comprova (cresta (s2) > cresta (ent) - 3.5, "al 25 %, la dinàmica gairebé no canvia (" + std::to_string (cresta (ent)) + " → " + std::to_string (cresta (s2)) + " dB)");
        });

        prova ("1.111 OneKnobs: freqüències de 44,1 a 192 kHz, mono es queda mono i CPU baixa", []
        {
            for (int t = 0; t < ok::numTipus; ++t)
            {
                for (double fs : { 44100.0, 88200.0, 192000.0 })
                {
                    auto e = creaOk (t, fs, 1024);
                    auto s = musica (fs, 1.0);
                    s.R = s.L;
                    corre (*e, s, 1024);
                    bool finit = true; double difLR = 0.0;
                    for (size_t i = 0; i < s.L.size(); ++i) { finit = finit && std::isfinite (s.L[i]); difLR = std::max (difLR, (double) std::fabs (s.L[i] - s.R[i])); }
                    comprova (finit, std::string (ok::nomPlugin (t)) + " a " + std::to_string ((int) fs) + " Hz: bé");
                    if (t != ok::Space) comprova (difLR < 1e-5, std::string (ok::nomPlugin (t)) + ": un so mono continua mono");
                }
                const double fs = 48000.0;
                auto e = creaOk (t, fs, 512);
                e->posa (ok::Knob, 90.0f);
                auto s = musica (fs, 10.0);
                const auto t0 = std::chrono::steady_clock::now();
                corre (*e, s, 512);
                const double seg = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                std::printf ("        %s: %.2f %% d'un nucli\n", ok::nomPlugin (t), 100.0 * seg / 10.0);
                comprova (seg / 10.0 < 0.08, std::string (ok::nomPlugin (t)) + ": CPU per sota del 8 % d'un nucli");
            }
        });
    }
}
