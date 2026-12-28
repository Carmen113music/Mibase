// 1.145: el tempo picat amb el dit (TAP) a l'editor d'estructura
namespace
{
    void proves1145()
    {
        using namespace mibase;
        const bool mostra = std::getenv ("MIBASE_MOSTRA") != nullptr;
        const double fs = 22050.0;
        // una banda: bombo, caixa, charles a contratemps, un baix sincopat i soroll; «tempsDe»: on cau cada temps
        auto banda = [fs] (const std::vector<double>& B, unsigned llavor, bool introSenseBateria)
        {
            std::mt19937 at (llavor);
            std::normal_distribution<float> nd (0.0f, 1.0f);
            std::vector<float> x ((size_t) ((B.back() + 1.0) * fs), 0.0f);
            auto cop = [&] (double t, double fr, double cau, float g, float soroll)
            {
                for (size_t i = 0; i < (size_t) (5.0 * cau * fs); ++i)
                    if (const auto q = (size_t) (std::max (0.0, t) * fs) + i; q < x.size())
                        x[q] += g * (float) std::exp (-(double) i / (cau * fs)) * ((1.0f - soroll) * (float) std::sin (6.283185 * fr * (double) i / fs) + soroll * nd (at) * 0.5f);
            };
            for (size_t k = 0; k + 1 < B.size(); ++k)
            {
                const double p = B[k + 1] - B[k], h = 0.006 * nd (at);
                if (! introSenseBateria || k >= 32)
                {
                    if (k % 4 == 0 || k % 4 == 2) cop (B[k] + h, 60, 0.08, 0.8f, 0.05f); else cop (B[k] + h, 190, 0.06, 0.6f, 0.7f);
                    if (k % 4 == 1) cop (B[k] + 0.75 * p, 60, 0.08, 0.5f, 0.05f);
                    cop (B[k] + 0.5 * p + h, 5000, 0.02, 0.3f, 0.9f);
                }
                cop (B[k] + h, 330.0 * std::pow (2.0, (double) ((k / 4 * 5) % 7) / 12.0), 0.3, 0.2f, 0.0f);
                if (k % 2) cop (B[k] + 0.5 * p + h, 392, 0.3, 0.2f, 0.0f);
            }
            for (auto& v : x) v += 0.01f * nd (at);
            return x;
        };
        auto pica = [] (const std::vector<double>& B, size_t de, size_t n, double retard, double tremolor, unsigned llavor)
        {
            std::mt19937 at (llavor);
            std::normal_distribution<double> nd (0.0, 1.0);
            std::vector<double> t;
            for (size_t k = de; k < de + n; ++k) t.push_back (B[k] + retard + tremolor * nd (at));
            return t;
        };
        auto error = [] (const tap::Resultat& r, const std::vector<double>& B, size_t de)   // el pitjor temps de tota la cançó
        {
            double m = 0.0;
            for (size_t k = 0; k < B.size(); ++k) m = std::max (m, std::abs (tap::tempsA (r.nodes, (double) k - (double) de) - B[k]));
            return m;
        };

        prova ("1.145 TAP: els tocs", []
        {
            std::vector<double> t;
            for (int k = 0; k < 12; ++k) t.push_back (3.0 + 0.5 * k);
            comprova (std::abs (tap::bpmDeTocs (t) - 120.0) < 1e-6, "120");
            auto u = t;
            u.erase (u.begin() + 5);
            u.push_back (t[8] + 0.07);
            comprova (std::abs (tap::bpmDeTocs (u) - 120.0) < 0.5, "amb un toc que falta i un de doble");
            comprova (tap::bpmDeTocs ({ 1.0, 1.5 }) == 0.0 && ! tap::tempo ({ 1.0, 1.5, 2.0 }, {}, 100.0).bo, "amb massa pocs, res");
            const auto r = tap::tempo (t, {}, 100.0);
            comprova (r.bo && ! r.enganxat && std::abs (r.bpm - 120.0) < 0.01 && std::abs (r.u - 3.0) < 1e-6, "sense so, els tocs tal com són");
        });
        prova ("1.145 TAP: tempo fix, clavat fins al final de la cançó", [&]
        {
            int be = 0, total = 0;
            for (double bpm : { 74.0, 93.4, 117.3, 128.0, 142.65, 171.0 })
                if (mostra || bpm == 93.4 || bpm == 128.0)
                for (size_t de : { (size_t) 8, (size_t) 160 })
                    for (size_t n : { (size_t) 8, (size_t) 16 })
                        for (double retard : { -0.03, 0.05 })
                        {
                            std::vector<double> B;
                            for (int k = 0; k < 400; ++k) B.push_back (0.7 + 60.0 / bpm * k);
                            const auto x = banda (B, (unsigned) bpm, de == 160);
                            const auto a = tap::atacs (x.data(), x.size(), fs);
                            const auto r = tap::tempo (pica (B, de, n, retard, 0.018, (unsigned) (bpm * 7 + (double) n)), a, B.back() + 1.0);
                            const double e = error (r, B, de);
                            const bool ok = r.enganxat && r.fix && std::abs (r.bpm - bpm) < 0.02 && e < 0.025;
                            be += ok; ++total;
                            if (mostra && ! ok) std::printf ("  %.2f de=%zu n=%zu ret=%.2f: enganxat=%d fix=%d %.2f error %.3f\n", bpm, de, n, retard, r.enganxat, r.fix, r.bpm, e);
                        }
            if (mostra) std::printf ("tempo fix: %d de %d\n", be, total);
            comprova (be == total, "tempo fix: " + std::to_string (be) + " de " + std::to_string (total));
        });
        prova ("1.145 TAP: una cançó que no va amb clic", [&]
        {
            int be = 0, total = 0;
            for (double bpm : { 88.0, 121.0, 150.0 })
                if (mostra || bpm == 121.0)
                for (unsigned llavor : { 1u, 2u, 3u })
                {
                    std::vector<double> B { 0.5 };
                    for (int k = 0; k < 360; ++k) B.push_back (B.back() + 60.0 / bpm / (1.0 + 0.025 * std::sin (k / 45.0 + llavor)));
                    const auto x = banda (B, llavor, false);
                    const auto r = tap::tempo (pica (B, 40, 12, 0.03, 0.018, llavor), tap::atacs (x.data(), x.size(), fs), B.back() + 1.0);
                    double mal = 0.0;
                    for (size_t k = 0; k < B.size(); ++k) mal += std::abs (tap::tempsA (r.nodes, (double) k - 40.0) - B[k]) > 0.05;
                    const bool ok = r.enganxat && ! r.fix && mal < 0.05 * (double) B.size();
                    be += ok; ++total;
                    if (mostra && ! ok) std::printf ("  %.0f/%u: enganxat=%d fix=%d %.2f fora de lloc %.0f\n", bpm, llavor, r.enganxat, r.fix, r.bpm, mal);
                }
            if (mostra) std::printf ("balla: %d de %d\n", be, total);
            comprova (be >= total - 1, "tempo que balla: " + std::to_string (be) + " de " + std::to_string (total));
        });
        prova ("1.145 TAP: els compassos i la fitxa", []
        {
            // el Lector havia sentit 100 i la cançó va a 118: han de sortir els compassos de 118, fins al final
            auto d = canco199 (4, 40, 0.6, 0, false, false);
            const double fi = d.escoltat.temps.back(), ini = d.escoltat.temps.front(), p = 60.0 / 118.0;
            const tap::Nodes n { { 2.0, 0.0 }, { 2.0 + 16 * p, 16.0 } };
            tap::posaTemps (d, n);
            const auto& T = d.escoltat.temps;
            comprova (std::abs (d.escoltat.bpm - 118.0) < 1e-6 && T.size() == d.escoltat.perTemps.size() + 1, "el tempo nou");
            comprova (std::abs (T.back() - fi) <= 0.51 * p && T.front() < std::min (2.0, ini) + 0.51 * p, "de punta a punta: " + std::to_string (T.front()) + "-" + std::to_string (T.back()) + " (" + std::to_string (ini) + "-" + std::to_string (fi) + ")");
            int des = 0;
            std::vector<lector::AjustU> aj;
            estructura::deBanderetes (d, { 2.0 }, des, aj);
            estructura::ambTempoFix (d, des, aj, 118.0, 2.0);
            const auto c = estructura::compassosDe (d, des, aj);
            double m = 1e9;
            for (double t : c) m = std::min (m, std::abs (t - 2.0));
            comprova (m < 1e-6 && std::abs ((double) c.size() - fi / (4 * p)) < 2.5, "l'u, al primer toc, i el nombre de compassos: " + std::to_string (c.size()));
            const auto rc = lector::reconstrueix (d, des, aj);
            comprova (rc.analisi.correcte && std::abs (rc.analisi.bpm - 118.0) < 1.0, "es reconstrueix");
            namespace cn = cancons;
            cn::Biblioteca b;
            cn::Fitxa f; f.fitxer = "C:/m/a.mp3"; f.tempsTap = n;
            cn::Fitxa g; g.fitxer = "C:/m/b.mp3";
            b.cancons = { f, g };
            const auto l = cn::llegeix (cn::desa (b));
            comprova (l && l->cancons.size() == 2 && l->cancons[0].tempsTap.size() == 2 && std::abs (l->cancons[0].tempsTap[1].first - n[1].first) < 1e-6
                      && l->cancons[1].tempsTap.empty(), "es desa i es llegeix");
        });
    }
}
