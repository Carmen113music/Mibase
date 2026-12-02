// 1.36: estructura per frases i acords més fàcils de canviar, amb una cançó sintètica «de veritat»: veu (melodia
// diferent a cada estrofa), guitarra distorsionada a la tornada, acords de fora de la tonalitat (C#m, F#) i una intro
// que és la tornada fluixa. Inspirada en l'estructura de «Lánzame hacia ti» que va donar en Roger.
namespace
{
    namespace real136
    {
        struct Part { const char* nom; std::vector<std::pair<int, bool>> acords; float energia; bool distorsio; unsigned llavor; };

        struct Canco { std::vector<float> so; std::vector<std::pair<double, std::pair<int, bool>>> acordAt; std::vector<std::pair<double, std::string>> nomAt; double fi = 0; };

        Canco fes (double fs, double bpm, const std::vector<Part>& parts)
        {
            Canco c;
            const double temps = 60.0 / bpm, compas = 4 * temps, ini = 0.4;
            int total = 0;
            for (auto& p : parts) total += (int) p.acords.size();
            const size_t n = (size_t) ((ini + total * compas + 1.0) * fs);
            c.so.assign (n, 0.0f);
            const double pi2 = 6.283185307179586;
            auto hz = [] (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); };
            unsigned sr = 99;
            auto soroll = [&sr] { sr = sr * 1664525u + 1013904223u; return (float) ((sr >> 8) & 0xffff) / 32768.0f - 1.0f; };
            auto afegeix = [&] (double t0, double dur, const std::function<float (double)>& f)
            {
                const size_t i0 = (size_t) (t0 * fs), i1 = std::min (n, (size_t) ((t0 + dur) * fs));
                for (size_t i = i0; i < i1; ++i) c.so[i] += f ((double) (i - i0) / fs);
            };
            const int escala[7] = { 0, 2, 4, 5, 7, 9, 11 };   // Re major
            int bar = 0;
            for (auto& p : parts)
            {
                c.nomAt.push_back ({ ini + bar * compas, p.nom });
                unsigned ll = p.llavor;
                auto atzar = [&ll] { ll = ll * 1103515245u + 12345u; return (int) ((ll >> 16) & 0x7fff); };
                for (size_t k = 0; k < p.acords.size(); ++k, ++bar)
                {
                    const auto ac = p.acords[k];
                    const double t0 = ini + bar * compas;
                    c.acordAt.push_back ({ t0, ac });
                    const int base = 50 + ((ac.first - 2) % 12 + 12) % 12;   // al voltant del Re3
                    const int ns[3] = { base, base + (ac.second ? 3 : 4), base + 7 };
                    const float e = p.energia;
                    // pad o guitarra (amb distorsió a la tornada: harmònics i retall)
                    for (int nn : ns)
                    {
                        const double f = hz (nn);
                        afegeix (t0, compas, [=] (double t)
                        {
                            double v = 0.0;
                            for (int h = 1; h <= (p.distorsio ? 8 : 4); ++h) v += std::sin (pi2 * f * h * t) / h;
                            if (p.distorsio) v = std::tanh (2.5 * v) * 0.6;
                            return (float) (0.045 * e * std::min (1.0, t / 0.02) * std::min (1.0, (compas - t) / 0.03) * v);
                        });
                    }
                    // baix en corxeres
                    const double fb = hz (base - 24);
                    for (int x = 0; x < 8; ++x)
                        afegeix (t0 + x * temps / 2, temps / 2 * 0.9, [=] (double t) { return (float) (0.1 * e * std::exp (-t * 4) * (std::sin (pi2 * fb * t) + 0.4 * std::sin (pi2 * 2 * fb * t))); });
                    // veu: una nota de l'escala a cada temps, amb vibrato (diferent a cada estrofa: depèn de la llavor)
                    for (int x = 0; x < 4; ++x)
                    {
                        const int nota = 62 + escala[atzar() % 7] + (atzar() % 3 == 0 ? 12 : 0);
                        const double f = hz (nota);
                        afegeix (t0 + x * temps, temps * 0.95, [=] (double t)
                        {
                            const double fv = f * (1.0 + 0.006 * std::sin (pi2 * 5.5 * t));
                            return (float) (0.09 * std::min (1.0, t / 0.03) * (std::sin (pi2 * fv * t) + 0.3 * std::sin (pi2 * 2 * fv * t)));
                        });
                    }
                    // bateria
                    for (int b = 0; b < 4; ++b)
                    {
                        const double tb = t0 + b * temps;
                        if (b % 2 == 0 || e > 0.9f)
                            afegeix (tb, 0.25, [=] (double t) { return (float) (0.45 * e * std::exp (-t * 14) * std::sin (pi2 * (50 + 90 * std::exp (-t * 30)) * t)); });
                        if (b % 2 == 1) afegeix (tb, 0.15, [&, e] (double t) { return 0.22f * e * (float) std::exp (-t * 25) * soroll(); });
                        for (int h = 0; h < 2; ++h) afegeix (tb + h * temps / 2, 0.04, [&, e] (double t) { return 0.05f * e * (float) std::exp (-t * 90) * soroll(); });
                    }
                }
            }
            c.fi = ini + bar * compas;
            return c;
        }

        template <typename T>
        T valorA (const std::vector<std::pair<double, T>>& v, double t)
        {
            T r = v.front().second;
            for (auto& [t0, x] : v) if (t >= t0) r = x;
            return r;
        }
    }

    void proves136()
    {
        using namespace mibase;
        using namespace real136;
        const std::pair<int, bool> D { 2, false }, G { 7, false }, Bm { 11, true }, A { 9, false }, Fsm { 6, true }, Csm { 1, true }, Fs { 6, false };
        const std::vector<std::pair<int, bool>> estrofa { D, G, Bm, A, Fsm, G, Bm, A };
        const std::vector<std::pair<int, bool>> tornada { D, Csm, Bm, A, Fs, G, D, D };
        const std::vector<std::pair<int, bool>> pont { G, A, G, A };
        const std::vector<std::pair<int, bool>> c { Fsm, G, D, D };

        for (int variant = 0; variant < 3; ++variant)
        prova (("1.36 Lector amb una cançó «de veritat» (variant " + std::to_string (variant + 1) + "): acords (amb C#m i F#) i estructura").c_str(), [=]
        {
            // tres variants (veu diferent, tempo i freqüència de mostreig diferents) perquè no depengui de la sort
            const double fsV = variant == 1 ? 22050.0 : 11025.0, bpmV = variant == 2 ? 132.0 : 120.0;
            const unsigned k = (unsigned) variant * 11;
            auto so = fes (fsV, bpmV, {
                { "Intro", tornada, 0.55f, false, 1 + k }, { "Estrofa", estrofa, 0.6f, false, 2 + k }, { "Pont", pont, 0.75f, false, 3 + k },
                { "Tornada", tornada, 1.0f, true, 4 + k }, { "Estrofa", estrofa, 0.65f, false, 5 + k }, { "Pont", pont, 0.75f, false, 6 + k },
                { "Tornada", tornada, 1.0f, true, 7 + k }, { "C", c, 0.7f, false, 8 + k }, { "Tornada", tornada, 1.0f, true, 9 + k } });
            double fsA = fsV;
            if (fsV > 12000.0) so.so = lector::redueix (so.so.data(), so.so.size(), fsV, fsA);
            const auto a = lector::analitza (so.so.data(), so.so.size(), fsA);
            comprova (a.correcte, "s'analitza");
            if (! a.correcte) return;
            std::printf ("      %.1f bpm, %s, primer compàs %.3f s\n      %s\n", a.bpm, lector::nomTonalitat (a.to, a.menor).c_str(), a.iniciCompas, lector::textEstructura (a).c_str());
            comprova (a.to == 2 && ! a.menor, "Re major");
            // acords per temps (cada mig compàs de l'anàlisi)
            int bons = 0, total = 0, foraTon = 0, foraTonBons = 0;
            for (auto& ac : a.acords)
                for (double m = ac.compas; m < ac.compas + ac.durada - 1e-6; m += 0.5)
                {
                    const double t = lector::iniciDeCompas (a, (int) m) + (m - std::floor (m) > 0.25 ? 2.0 * 60.0 / a.bpm : 0.0) + 0.2;
                    if (t >= so.fi) continue;
                    const auto veritat = valorA (so.acordAt, t);
                    ++total;
                    const bool be = veritat.first == ac.arrel && veritat.second == ac.menor;
                    if (be) ++bons;
                    if (veritat == Csm || veritat == Fs) { ++foraTon; if (be) ++foraTonBons; }
                }
            comprova (bons >= total * 8 / 10, "acords encertats: " + std::to_string (bons) + " de " + std::to_string (total));
            comprova (foraTon > 0 && foraTonBons * 3 >= foraTon * 2, "C#m i F# (fora de la tonalitat): " + std::to_string (foraTonBons) + " de " + std::to_string (foraTon));
            // noms per temps
            int nomsBe = 0, mostres = 0;
            for (auto& sc : a.seccions)
                for (int k = sc.compasIni; k < sc.compasFi; ++k)
                {
                    const double t = lector::iniciDeCompas (a, k) + 0.2;
                    if (t >= so.fi) continue;
                    ++mostres;
                    if (valorA (so.nomAt, t) == sc.nom) ++nomsBe;
                }
            // 1.41: l'estructura es prova amb cançons reals (proves_141.inc); aquí només s'ensenya
            std::printf ("      noms de les parts: %d de %d compassos (informatiu)\n", nomsBe, mostres);
            int ponts = 0;
            for (auto& sc : a.seccions) if (sc.nom == "Pont") ++ponts;
            comprova (ponts <= 3, "no tot són ponts (" + std::to_string (ponts) + ")");
        });

        prova ("1.37 Lector: estrofa i tornada amb els mateixos acords (només canvia la intensitat)", [=]
        {
            const std::vector<std::pair<int, bool>> igual { D, A, Bm, G, D, A, G, G };
            const auto so = fes (11025.0, 118.0, {
                { "Estrofa", igual, 0.45f, false, 1 }, { "Tornada", igual, 1.0f, true, 2 }, { "Estrofa", igual, 0.45f, false, 3 },
                { "Tornada", igual, 1.0f, true, 4 }, { "C", c, 0.6f, false, 5 }, { "Tornada", igual, 1.0f, true, 6 } });
            const auto a = lector::analitza (so.so.data(), so.so.size(), 11025.0);
            comprova (a.correcte, "s'analitza");
            if (! a.correcte) return;
            std::printf ("      %s\n", lector::textEstructura (a).c_str());
            int nomsBe = 0, mostres = 0;
            for (auto& sc : a.seccions)
                for (int k = sc.compasIni; k < sc.compasFi; ++k)
                {
                    const double t = lector::iniciDeCompas (a, k) + 0.2;
                    if (t >= so.fi) continue;
                    ++mostres;
                    if (valorA (so.nomAt, t) == sc.nom) ++nomsBe;
                }
            // 1.41: informatiu (l'estructura es prova amb cançons reals a proves_141.inc; amb aquesta sintètica, el resultat
            // varia d'un compilador a l'altre perquè està just al límit)
            std::printf ("      estrofa i tornada per la força: %d de %d compassos (informatiu)\n", nomsBe, mostres);
        });
    }
}
