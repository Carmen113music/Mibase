// 1.140: el ritme d'una guitarra gravada
namespace
{
    void proves1140()
    {
        namespace gt = mibase::guitarra;
        namespace ed = mibase::edicio;
        prova ("Aprendre el ritme d'una guitarra gravada (1.140)", []
        {
            const double fs = 44100.0;
            struct C { int pas; bool amunt; double forca; };
            // una guitarra: sis cordes pinçades una darrere l'altra, amb els cops una mica fora de lloc
            struct Guitarra
            {
                double tempo = 120.0; int num = 4, den = 4; double desv = 0.010, retard = 0.0, distorsio = 0.0, tallar = 0.0; unsigned llavor = 1;
            };
            auto grava = [&] (const std::vector<std::vector<C>>& compassos, const Guitarra& g)
            {
                const double st = 60.0 / g.tempo / 4.0;
                const int pc = g.num * 16 / g.den;
                mibase::AudioPresa a;
                a.fs = fs;
                a.dades[0].assign ((size_t) (((double) compassos.size() * pc * st + 0.2) * fs), 0.0f);
                a.longitud = (long long) a.dades[0].size();
                std::mt19937 at (g.llavor);
                std::normal_distribution<double> nd (0.0, 1.0);
                std::vector<std::vector<float>> linia (6);
                std::vector<std::pair<double, C>> tots;
                for (size_t k = 0; k < compassos.size(); ++k)
                    for (auto& c : compassos[k]) tots.push_back ({ std::max (0.0, ((double) k * pc + c.pas) * st + g.retard + g.desv * nd (at)), c });
                static const int acords[4][6] = { { 40, 47, 52, 56, 59, 64 }, { 45, 52, 57, 61, 64, 69 }, { 43, 47, 50, 55, 59, 67 }, { 38, 45, 50, 57, 62, 66 } };
                for (int s = 0; s < 6; ++s)
                    for (size_t q = 0; q < tots.size(); ++q)
                    {
                        const auto& [t, c] = tots[q];
                        if (c.amunt && s < 2) continue;
                        const double ti = t + 0.005 * (c.amunt ? 5 - s : s);
                        double tf = 1.0e9;
                        for (size_t z = q + 1; z < tots.size(); ++z) if (! (tots[z].second.amunt && s < 2)) { tf = tots[z].first + 0.005 * s; break; }
                        if (g.tallar > 0.0) tf = std::min (tf, ti + g.tallar);
                        const double f = 440.0 * std::pow (2.0, (acords[(size_t) (t / (pc * st)) % 4][s] - 69) / 12.0);
                        std::vector<float> l ((size_t) (fs / f));
                        for (auto& v : l) v = (float) (nd (at) * 0.3 * c.forca * (0.85 + 0.15 * nd (at)));
                        size_t i = 0;
                        for (auto n = (size_t) (ti * fs); n < a.dades[0].size() && (double) n < tf * fs; ++n, i = (i + 1) % l.size())
                        {
                            a.dades[0][n] += l[i];
                            l[i] = 0.4985f * (l[i] + l[(i + 1) % l.size()]);
                        }
                    }
                for (auto& v : a.dades[0])
                {
                    if (g.distorsio > 0.0) v = (float) (0.3 * std::tanh (g.distorsio * v));
                    v += (float) (0.0005 * nd (at));
                }
                return a;
            };
            auto apren = [&] (const mibase::AudioPresa& a, const Guitarra& g)
            {
                mibase::Projecte p;
                p.tempo = g.tempo; p.compasNum = g.num; p.compasDen = g.den;
                mibase::Clip c;
                c.pos = ed::segonsDeCompas (p, 3); c.fi = a.durada();
                return gt::aprenRitme (p, c, a, 0.0, 1.0e6);
            };
            auto text = [] (const gt::RitmeApres& r)
            {
                std::string s;
                for (auto& q : r.patro.passos) s += q.cop == gt::Cop::Avall ? 'D' : q.cop == gt::Cop::Amunt ? 'U' : q.cop == gt::Cop::Silenci ? '_' : '.';
                return s;
            };
            const std::vector<C> folk { { 0, false, 1.0 }, { 4, false, 0.8 }, { 6, true, 0.6 }, { 10, true, 0.6 }, { 12, false, 0.8 }, { 14, true, 0.6 } };
            const std::vector<C> funk { { 0, false, 1.0 }, { 3, true, 0.7 }, { 6, false, 0.8 }, { 7, true, 0.7 }, { 10, false, 0.8 }, { 12, false, 0.9 }, { 15, true, 0.6 } };
            int be = 0, total = 0;
            for (unsigned ll = 1; ll <= 5; ++ll)
                for (double tempo : { 82.0, 120.0, 156.0 })
                    for (double dist : { 0.0, 12.0 })
                        for (double ret : { 0.0, 0.02 })
                        {
                            Guitarra g;
                            g.tempo = tempo; g.distorsio = dist; g.retard = ret; g.llavor = ll;
                            const auto a = apren (grava ({ 8, folk }, g), g), b = apren (grava ({ 8, funk }, g), g);
                            const bool ba = a.bo && a.patro.pasTicks == 480 && text (a) == "D.DU.UDU";
                            const bool bb = b.bo && b.patro.pasTicks == 240 && text (b) == "D..U..DU..D.D..U";
                            be += ba + bb; total += 2;
                            if (std::getenv ("MIBASE_MOSTRA") != nullptr && ! (ba && bb))
                                std::printf ("  %.0f bpm dist %.0f ret %.2f: %s | %s  (%s%s)\n", tempo, dist, ret, text (a).c_str(), text (b).c_str(), a.perQue.c_str(), b.perQue.c_str());
                        }
            comprova (be >= total * 95 / 100, "corxeres i setzenes, neta i distorsionada: " + std::to_string (be) + " de " + std::to_string (total));
            Guitarra g;
            {
                // un compàs diferent al final i un cop de menys en un altre
                std::vector<std::vector<C>> v (8, folk);
                v[7] = funk; v[3].pop_back();
                const auto r = apren (grava (v, g), g);
                comprova (r.bo && text (r) == "D.DU.UDU" && r.iguals >= 7, "mana el que es repeteix: " + text (r) + " " + std::to_string (r.iguals));
            }
            {
                std::vector<std::vector<C>> v;
                for (int k = 0; k < 8; ++k) v.push_back (k % 2 ? std::vector<C> { { 0, false, 1.0 }, { 8, false, 0.9 } } : folk);
                const auto r = apren (grava (v, g), g);
                comprova (r.bo && text (r) == "D.DU.UDUD...D...", "un ritme de dos compassos: " + text (r));
            }
            {
                Guitarra t; t.num = 3; t.tempo = 100.0;
                const auto r = apren (grava ({ 6, { { 0, false, 1.0 }, { 4, false, 0.7 }, { 6, true, 0.6 }, { 8, false, 0.7 } } }, t), t);
                comprova (r.bo && text (r) == "D.DUD." && r.patro.compas == "3/4", "un 3/4: " + text (r));
            }
            {
                Guitarra t; t.tallar = 0.12;
                const auto r = apren (grava ({ 6, { { 0, false, 1.0 }, { 6, true, 0.8 }, { 8, false, 0.9 } } }, t), t);
                comprova (r.bo && text (r) == "D_.UD_..", "els talls surten: " + text (r));
            }
            {
                // tocat a un altre tempo que el del projecte
                Guitarra t = g; t.tempo = 131.0;
                const auto a = grava ({ 8, folk }, t);
                const auto r = apren (a, g);
                comprova (! r.bo && ! r.perQue.empty(), "sense el clic: ho diu, no s'ho inventa (" + text (r) + ")");
            }
            {
                std::vector<std::vector<C>> v;
                std::mt19937 at (5);
                for (int k = 0; k < 8; ++k) { std::vector<C> c; for (int s = 0; s < 16; ++s) if (at() % 5 < 2) c.push_back ({ s, s % 2 != 0, 0.9 }); v.push_back (c); }
                const auto r = apren (grava (v, g), g);
                comprova (! r.bo, "cada compàs diferent: no n'aprèn cap (" + text (r) + ")");
            }
            mibase::AudioPresa res;
            res.fs = fs; res.longitud = 200000; res.dades[0].assign (200000, 0.0f);
            comprova (! apren (res, g).bo, "silenci");
        });
    }
}
