// 1.144: aprendre el ritme d'una guitarra separada d'una cançó (els compassos són els del Lector, no els d'un projecte)
namespace
{
    void proves1144()
    {
        namespace gt = mibase::guitarra;
        prova ("Aprendre de la guitarra separada d'una cançó (1.144)", []
        {
            const double fs = 44100.0, comenca = 63.2;   // el tros comença a mig disc
            {
                const auto g = gt::graellaDeCompassos ({ 10.0, 12.0, 14.5, 16.4 }, 4, 4);
                comprova (std::abs (g.compasDe (12.0) - 1.0) < 1e-9 && std::abs (g.compasDe (13.25) - 1.5) < 1e-9 && std::abs (g.segonsDe (2.5) - 15.45) < 1e-9, "la graella segueix cada compàs");
                comprova (std::abs (g.compasDe (9.0) + 0.5) < 1e-9 && std::abs (g.segonsDe (4.0) - 18.3) < 1e-9, "i continua abans i després");
            }
            // una banda que no va amb clic, amb restes de la bateria i un fons (com queda una guitarra separada)
            auto canco = [&] (const char* id, double tempo, int num, int compassos, double restes, unsigned llavor, std::vector<double>& inicis)
            {
                std::mt19937 at (llavor);
                std::normal_distribution<double> nd (0.0, 1.0);
                const auto pat = *gt::patro (id);
                const long long tc = (long long) num * 960;
                inicis = { comenca };
                for (int k = 0; k < compassos; ++k) inicis.push_back (inicis.back() + 60.0 * num / tempo * (1.0 + 0.012 * nd (at)));
                std::vector<float> x ((size_t) ((inicis.back() - comenca) * fs), 0.0f);
                const std::vector<std::string> acords { "Am", "F", "C", "G" };
                gt::Opcions o;
                o.tempo = tempo;
                for (int k = 0; k < compassos; ++k)
                {
                    const double durTic = (inicis[(size_t) k + 1] - inicis[(size_t) k]) / (double) tc, t0 = inicis[(size_t) k] - comenca;
                    std::map<long long, double> des;
                    for (auto& n : gt::rasgueja (gt::notes (mibase::harmonia::llegeixAcord (acords[(size_t) k % 4]), gt::Forma::Oberts), pat, tc, o))
                    {
                        if (! des.contains (n.ini / 120)) des[n.ini / 120] = 0.007 * nd (at);
                        const double t = std::max (0.0, t0 + n.ini * durTic + des[n.ini / 120]);
                        std::vector<float> l ((size_t) (fs / (440.0 * std::pow (2.0, (n.to - 69) / 12.0))));
                        for (size_t z = 0; z < l.size(); ++z)
                        {
                            const double u = (double) z / (double) l.size();
                            l[z] = (float) (((u < 0.18 ? u / 0.18 : (1.0 - u) / 0.82) - 0.5 + 0.08 * nd (at)) * 0.006 * n.vel);
                        }
                        for (size_t i = 0; i < l.size(); ++i) l[i] = 0.5f * (l[i] + l[(i + 1) % l.size()]);
                        size_t i = 0;
                        const double fi = t + (double) n.dur * durTic;
                        for (auto z = (size_t) (t * fs); z < x.size() && (double) z < fi * fs; ++z, i = (i + 1) % l.size())
                        {
                            x[z] += l[i];
                            l[i] = 0.4982f * (l[i] + l[(i + 1) % l.size()]);
                        }
                    }
                }
                float pic = 0.0f;
                for (float v : x) pic = std::max (pic, std::abs (v));
                // les restes: un charles a cada corxera i una caixa al 2 i al 4
                for (int k = 0; k < compassos; ++k)
                    for (int c = 0; c < num * 2; ++c)
                    {
                        const double t = inicis[(size_t) k] - comenca + (inicis[(size_t) k + 1] - inicis[(size_t) k]) * c / (num * 2);
                        const bool caixa = c % 4 == 2;
                        const double cau = caixa ? 0.05 : 0.015;
                        for (size_t z = 0; z < (size_t) (5.0 * cau * fs); ++z)
                            if (const size_t q = (size_t) (t * fs) + z; q < x.size()) x[q] += (float) (restes * pic * (caixa ? 1.0 : 0.5) * nd (at) * 0.4 * std::exp (-(double) z / (cau * fs)));
                    }
                for (auto& v : x) v += (float) (0.003 * pic * nd (at));
                return x;
            };
            auto text = [] (const gt::RitmeApres& r)
            {
                static const char* const d[] = { "D", "p", "P", "i", "m", "a", "L", "C", "T", "R" };
                std::string s;
                for (auto& q : r.patro.passos) s += q.cop == gt::Cop::Res ? "." : q.cop == gt::Cop::Silenci ? "_" : d[(int) q.dit];
                return s;
            };
            const bool mostra = std::getenv ("MIBASE_MOSTRA") != nullptr;
            for (double restes : { 0.0, 0.05, 0.1, 0.2 })
                {
                    if (! mostra && restes > 0.06) continue;
                    int be = 0, total = 0;
                    for (auto* id : { "f01", "f02", "f04", "f06", "f11", "f13", "f22" })
                        for (double tempo : { 80.0, 108.0 })
                        {
                            std::vector<double> ini;
                            const auto x = canco (id, tempo, 4, 8, restes, (unsigned) tempo, ini);
                            const auto g = gt::graellaDeCompassos (ini, 4, 4);
                            const auto r = gt::aprenRitme (x, fs, comenca, ini.front(), ini.back(), g);
                            gt::RitmeApres esp;
                            esp.patro = *gt::patro (id);
                            auto e = text (esp), h = text (r), e2 = std::string();
                            while (e2.size() < h.size()) e2 += e;
                            const bool ok = r.bo && r.arpegi && e2 == h;
                            be += ok; ++total;
                            if (mostra && ! ok) std::printf ("  %s %.0f: %s -> %s %s\n", id, tempo, e.c_str(), h.c_str(), r.perQue.c_str());
                        }
                    if (mostra) std::printf ("restes %.2f: %d de %d\n", restes, be, total);
                    else comprova (be >= total * 7 / 10, "arpegis amb restes " + std::to_string (restes) + ": " + std::to_string (be) + " de " + std::to_string (total));
                }
            {
                // amb els compassos d'una altra banda no quadra (no s'inventa res)
                std::vector<double> ini;
                const auto x = canco ("f01", 100.0, 4, 8, 0.05, 3, ini);
                const auto r = gt::aprenRitme (x, fs, comenca, ini.front(), ini.front() + 0.3, gt::graellaDeCompassos (ini, 4, 4));
                comprova (! r.bo && ! r.perQue.empty(), "massa curt: ho diu");
            }
        });
    }
}
