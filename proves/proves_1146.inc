// 1.146: mig compàs de més o un temps mort: «aquí torna a començar l'u»
namespace
{
    void proves1146()
    {
        using namespace mibase;
        auto compassos = [] (const lector::DadesCanco& base, double bpm, double ref, std::vector<double> talls)
        {
            auto d = base;
            tap::posaTemps (d, { { ref, 0.0 }, { ref + 6000.0 / bpm, 100.0 } });
            int des = 0;
            std::vector<lector::AjustU> aj;
            estructura::deBanderetes (d, { ref }, des, aj);
            estructura::ambTempoFix (d, des, aj, bpm, ref);
            for (double t : talls) { lector::AjustU a; a.segons = t; a.tall = t; aj.push_back (a); }
            return std::make_tuple (estructura::compassosDe (d, des, aj), d, des, aj);
        };
        const auto base = canco199 (4, 40, 0.5, 0, false, false);   // uns 80 s a 120
        const double p = 0.5, C = 4 * p, ref = 2.0;
        auto on = [] (const std::vector<double>& c, double t) { for (size_t k = 0; k < c.size(); ++k) if (std::abs (c[k] - t) < 1e-4) return (int) k; return -1; };
        prova ("1.146 Mig compàs de més", [&]
        {
            const double u = ref + 8 * C + 2 * p;   // després de 8 compassos, dos temps
            const auto [c, d, des, aj] = compassos (base, 120.0, ref, { u });
            const int k = on (c, u);
            comprova (k > 1 && std::abs (c[(size_t) k] - c[(size_t) k - 1] - 2 * p) < 1e-4, "el que sobra queda en un compàs a part, de 2 temps");
            bool be = true;
            for (int j = 0; j + 2 < (int) c.size(); ++j) if (j != k - 1) be = be && std::abs (c[(size_t) j + 1] - c[(size_t) j] - C) < 1e-4;
            comprova (be, "els altres, tots sencers i al seu tempo");
            comprova (on (c, ref) >= 0 && on (c, u + 10 * C) == k + 10, "abans no es mou res i després compta des de la marca");
            comprova (c.back() > base.escoltat.temps.back() - 1.01 * C, "arriba al final");
            const auto rc = lector::reconstrueix (d, des, aj);
            comprova (rc.analisi.correcte && cancons::iniciCompassos (rc.analisi).size() + 1 >= c.size(), "es reconstrueix");
        });
        prova ("1.146 Un temps mort", [&]
        {
            const double u = ref + 8 * C + 1.3;   // 2,6 temps
            const auto c = std::get<0> (compassos (base, 120.0, ref, { u }));
            const int k = on (c, u);
            comprova (k > 1 && std::abs (c[(size_t) k] - c[(size_t) k - 1] - 1.3) < 1e-4 && on (c, u + 5 * C) == k + 5, "el silenci, en un compàs a part");
            const double v = ref + 8 * C + 0.3;   // mig temps: s'afegeix al compàs d'abans
            const auto c2 = std::get<0> (compassos (base, 120.0, ref, { v }));
            const int k2 = on (c2, v);
            comprova (k2 > 1 && std::abs (c2[(size_t) k2] - c2[(size_t) k2 - 1] - C - 0.3) < 1e-4 && on (c2, v + 5 * C) == k2 + 5, "si és molt curt, allarga el compàs d'abans");
            const double w = u + 6 * C + p;
            const auto c3 = std::get<0> (compassos (base, 120.0, ref, { w, u }));
            comprova (on (c3, u) > 0 && on (c3, w) == on (c3, u) + 7 && on (c3, w + 3 * C) == on (c3, w) + 3, "dues marques");
        });
        prova ("1.146 Una cançó que segueix els cops", [&]
        {
            // sense tempo fix: els temps del Lector ja cauen on toca, i la marca només diu on és l'u
            auto d = base;
            auto& T = d.escoltat.temps;
            for (size_t i = 0; i < T.size(); ++i) T[i] += 0.03 * std::sin ((double) i / 11.0);
            const auto c0 = estructura::compassosDe (d, 0, {});
            const size_t i0 = (size_t) (std::find_if (T.begin(), T.end(), [&] (double t) { return std::abs (t - c0[10]) < 1e-9; }) - T.begin());
            lector::AjustU a; a.segons = a.tall = T[i0 + 2] + 0.02;
            const auto c = estructura::compassosDe (d, 0, { a });
            const int k = on (c, a.tall);
            comprova (k == 11 && on (c, T[i0 + 2 + 20]) == k + 5, "després torna a seguir els cops");
        });
        prova ("1.146 El TAP, amb un temps mort pel mig", []
        {
            const double fs = 22050.0;
            for (double bpm : { 103.0, 87.4 })
            {
                const double q = 60.0 / bpm;
                std::vector<double> B;
                for (int k = 0; k < 300; ++k) B.push_back (0.4 + k * q + (k >= 64 ? 0.9 : 0.0) + (k >= 200 ? 2.3 * q : 0.0));
                std::mt19937 at (5);
                std::normal_distribution<float> nd (0.0f, 1.0f);
                std::vector<float> x ((size_t) ((B.back() + 1.0) * fs));
                for (auto& v : x) v = 0.01f * nd (at);
                for (size_t k = 0; k < B.size(); ++k)
                    for (size_t i = 0; i < 3000; ++i)
                        x[(size_t) (B[k] * fs) + i] += (float) (std::exp (-(double) i / 900.0) * (k % 2 ? 0.5 * nd (at) : std::sin (0.017 * (double) i)));
                std::vector<double> t;
                for (int k = 4; k < 20; ++k) t.push_back (B[(size_t) k] + 0.03 + 0.015 * nd (at));
                const auto a = tap::atacs (x.data(), x.size(), fs);
                const auto r = tap::tempo (t, a, B[64]);
                std::vector<double> ini { r.u, B[64] + 0.02, B[200] - 0.02 };
                const double b = tap::afinaTrams (a, r.bpm + 0.25, ini, B.back() + 1.0);
                comprova (std::abs (b - bpm) < 0.02 && std::abs (ini[0] - B[4]) < 0.012 && std::abs (ini[1] - B[64]) < 0.012 && std::abs (ini[2] - B[200]) < 0.012,
                          "tempo i inicis de cada tram: " + std::to_string (b));
            }
        });
        prova ("1.146 La fitxa", []
        {
            cancons::Biblioteca b;
            cancons::Fitxa f; f.fitxer = "C:/m/a.mp3"; f.tallsU = { 12.5, 40.25 };
            b.cancons = { f };
            const auto l = cancons::llegeix (cancons::desa (b));
            comprova (l && l->cancons.size() == 1 && l->cancons[0].tallsU == f.tallsU, "es desa i es llegeix");
        });
    }
}
