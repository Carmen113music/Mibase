// 1.141: aprendre arpegis d'una guitarra gravada
namespace
{
    void proves1141()
    {
        namespace gt = mibase::guitarra;
        namespace ed = mibase::edicio;
        prova ("Aprendre un arpegi d'una guitarra gravada (1.141)", []
        {
            const double fs = 44100.0;
            struct G { double tempo = 100.0; int num = 4, den = 4; double desv = 0.008, caiguda = 0.4982; unsigned llavor = 1; int brillant = 1; };
            // es grava el que tocaria Mibase amb un patró de la llista, amb cada corda sonant fins que es torna a tocar
            auto grava = [&] (const std::vector<gt::Patro>& pats, const std::vector<std::string>& acords, int compassos, const G& g)
            {
                const double st = 60.0 / g.tempo / 960.0;
                const long long tc = (long long) g.num * 3840 / g.den;
                mibase::AudioPresa a;
                a.fs = fs;
                a.dades[0].assign ((size_t) (((double) compassos * (double) tc * st + 0.2) * fs), 0.0f);
                a.longitud = (long long) a.dades[0].size();
                std::mt19937 at (g.llavor);
                std::normal_distribution<double> nd (0.0, 1.0);
                gt::Opcions o;
                o.tempo = g.tempo;
                for (int k = 0; k < compassos; ++k)
                {
                    const auto cordes = gt::notes (mibase::harmonia::llegeixAcord (acords[(size_t) k % acords.size()]), gt::Forma::Oberts);
                    std::map<long long, double> des;
                    for (auto& n : gt::rasgueja (cordes, pats[(size_t) k % pats.size()], tc, o))
                    {
                        const long long pas = n.ini / 120;
                        if (! des.contains (pas)) des[pas] = g.desv * nd (at);
                        const double t = std::max (0.0, ((double) (k * tc + n.ini)) * st + des[pas]);
                        std::vector<float> l ((size_t) (fs / (440.0 * std::pow (2.0, (n.to - 69) / 12.0))));
                        // una corda pinçada a prop del pont (el lloc canvia una mica cada cop) i una mica de soroll de l'ungla
                        const double lloc = std::clamp (0.18 + 0.03 * nd (at), 0.08, 0.3);
                        for (size_t z = 0; z < l.size(); ++z)
                        {
                            const double u = (double) z / (double) l.size();
                            l[z] = (float) (((u < lloc ? u / lloc : (1.0 - u) / (1.0 - lloc)) - 0.5 + 0.08 * nd (at)) * 0.006 * n.vel);
                        }
                        for (int q = 0; q < g.brillant; ++q) for (size_t i = 0; i < l.size(); ++i) l[i] = 0.5f * (l[i] + l[(i + 1) % l.size()]);
                        size_t i = 0;
                        const double fi = t + (double) n.dur * st;
                        for (auto z = (size_t) (t * fs); z < a.dades[0].size() && (double) z < fi * fs; ++z, i = (i + 1) % l.size())
                        {
                            a.dades[0][z] += l[i];
                            l[i] = (float) g.caiguda * (l[i] + l[(i + 1) % l.size()]);
                        }
                    }
                }
                for (auto& v : a.dades[0]) v += (float) (0.0005 * nd (at));
                return a;
            };
            auto apren = [&] (const mibase::AudioPresa& a, const G& g)
            {
                mibase::Projecte p;
                p.tempo = g.tempo; p.compasNum = g.num; p.compasDen = g.den;
                mibase::Clip c;
                c.pos = ed::segonsDeCompas (p, 3); c.fi = a.durada();
                return gt::aprenRitme (p, c, a, 0.0, 1.0e6);
            };
            auto text = [] (const std::vector<gt::Pas>& v)
            {
                static const char* const d[] = { "D", "p", "P", "i", "m", "a", "L", "C", "T", "R" };
                std::string s;
                for (auto& q : v) s += q.cop == gt::Cop::Res ? "." : q.cop == gt::Cop::Silenci ? "_" : d[(int) q.dit];
                return s;
            };
            auto de = [] (const char* id) { return *gt::patro (id); };
            const bool mostra = std::getenv ("MIBASE_MOSTRA") != nullptr;
            const std::vector<std::vector<std::string>> roda { { "Am", "F", "C", "G" }, { "Em", "C", "G", "D" }, { "E", "A", "Bm", "F#m" } };
            int be = 0, total = 0, passosBe = 0, passos = 0;
            for (auto* id : { "f01", "f02", "f03", "f04", "f06", "f08", "f11", "f13", "f15", "f19", "f21", "f22", "f25" })
                for (size_t q = 0; q < roda.size(); ++q)
                    for (double tempo : { 70.0, 100.0, 130.0 })
                    {
                        const auto pat = de (id);
                        if (pat.pasTicks == 240 && tempo > 110.0) continue;
                        G g;
                        g.tempo = tempo; g.llavor = (unsigned) (q + 1); g.brillant = 1 + (int) q;
                        const auto r = apren (grava ({ pat }, roda[q], 8, g), g);
                        const auto esp = text (pat.passos), hi = text (r.patro.passos);
                        std::string e2;   // el patró pot durar menys d'un compàs
                        while (e2.size() < hi.size()) e2 += esp;
                        const bool ok = r.bo && r.arpegi && e2 == hi;
                        be += ok; ++total;
                        for (size_t i = 0; i < e2.size(); ++i) { ++passos; passosBe += r.bo && i < hi.size() && e2[i] == hi[i]; }
                        if (mostra && ! ok) std::printf ("  %s roda %d %.0f bpm: %s -> %s  solts %.2f lliga %.2f %s\n", id, (int) q, tempo, esp.c_str(), hi.c_str(), r.solts, r.lliga, r.perQue.c_str());
                    }
            comprova (be >= total * 80 / 100, "arpegis sencers: " + std::to_string (be) + " de " + std::to_string (total) + "; dits: " + std::to_string (passosBe) + " de " + std::to_string (passos));
            G g;
            {
                const auto r = apren (grava ({ de ("f01"), de ("f02") }, { "Am", "F", "C", "G" }, 8, g), g);
                comprova (r.bo && r.arpegi && text (r.patro.passos) == "pimapimapamipami", "un arpegi de dos compassos: " + text (r.patro.passos));
            }
            {
                G t; t.num = 3;
                const auto r = apren (grava ({ de ("f36") }, { "Am", "F", "C", "G" }, 8, t), t);
                comprova (r.bo && r.arpegi && text (r.patro.passos) == "pimami" && r.patro.compas == "3/4", "un vals: " + text (r.patro.passos));
            }
            {
                const auto r = apren (grava ({ de ("f07") }, { "Am", "F", "C", "G" }, 8, g), g);
                comprova (r.bo && r.arpegi && text (r.patro.passos).size() == 8, "amb pessics: " + text (r.patro.passos));
            }
            {
                std::string fl;
                for (auto& q : gt::llegeixPassos ("[p] [i] [m] [a] [p2] [pl] [pc] . D U")) fl += gt::sentit (q) == gt::Cop::Avall ? 'D' : gt::sentit (q) == gt::Cop::Amunt ? 'U' : '.';
                comprova (fl == "DUUUDUD.DU", "el polze avall i els dits amunt: " + fl);
            }
            for (auto* id : { "folk", "r01", "r05", "v01", "k01", "k09", "k20", "m01" })
            {
                if (gt::patro (id) == nullptr) continue;
                const auto r = apren (grava ({ de (id) }, { "Am", "F", "C", "G" }, 8, g), g);
                if (mostra) std::printf ("  rasgueig %s: solts %.2f lliga %.2f %s\n", id, r.solts, r.lliga, r.perQue.c_str());
                if (r.bo) comprova (! r.arpegi, "un rasgueig no es pren per un arpegi (solts " + std::to_string (r.solts) + ")");
            }
        });
    }
}
