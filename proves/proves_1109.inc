// 1.109: el Drumkit Extractor (tria i talla dels millors cops de cada peça d'un loop).
#include <mibase/ExtractorKit.h>
#include <random>

namespace
{
    void proves1109()
    {
        namespace ex = mibase::extractor;

        prova ("1.109 Drumkit Extractor: tria el cop que sona sol i el talla bé", []
        {
            const double fs = 44100.0;
            const size_t n = (size_t) (4.2 * fs);
            std::vector<float> L (n, 0.0f), R (n, 0.0f);
            std::mt19937 rng (7);
            std::uniform_real_distribution<float> soroll (-1.0f, 1.0f);
            auto posa = [&] (double t, int peca)
            {
                const size_t a = (size_t) (t * fs);
                float ant = 0.0f;
                for (size_t i = 0; i < (size_t) (0.6 * fs) && a + i < n; ++i)
                {
                    const double s = (double) i / fs;
                    float v = 0.0f;
                    if (peca == ex::GBombo) v = (float) (0.9 * std::sin (2.0 * 3.14159265 * 60.0 * s) * std::exp (-s / 0.12));
                    else if (peca == ex::GCaixa) v = (float) ((0.4 * soroll (rng) + 0.3 * std::sin (2.0 * 3.14159265 * 180.0 * s)) * std::exp (-s / 0.08));
                    else { const float w = soroll (rng); v = (float) (0.3 * (w - ant) * std::exp (-s / 0.02)); ant = w; }
                    L[a + i] += v;
                    R[a + i] += 0.9f * v;
                }
            };
            std::array<std::vector<double>, ex::numGrups> temps;
            for (double t : { 0.0, 1.0, 2.0, 3.0 }) { posa (t, ex::GBombo); temps[ex::GBombo].push_back (t + 0.008); }
            for (double t : { 0.5, 1.5, 2.5, 3.5 }) { posa (t, ex::GCaixa); temps[ex::GCaixa].push_back (t + 0.008); }
            for (int k = 0; k < 16; ++k)
            {
                const double t = 0.25 * k;
                if (t == 1.0 || t == 3.5) continue;   // el bombo de l'1,0 i la caixa del 3,5 sonen sols
                posa (t, ex::GHihat);
                temps[ex::GHihat].push_back (t - 0.006);
            }
            std::vector<float> mono (n);
            for (size_t i = 0; i < n; ++i) mono[i] = 0.5f * (L[i] + R[i]);

            const auto c = ex::candidats (mono.data(), n, fs, temps);
            comprova (c[ex::Bombo].size() == 4 && c[ex::Caixa].size() == 4, "un candidat per cop de bombo i de caixa");
            comprova (c[ex::Tom1].empty() && c[ex::Tom2].empty() && c[ex::Tom3].empty() && c[ex::Ride].empty() && c[ex::Crash].empty() && c[ex::HihatObert].empty(),
                      "sense toms ni plats ni hihat obert, cap candidat");

            auto aprop = [&] (size_t mostra, double t) { return std::abs ((double) mostra / fs - (t - 0.001)) < 0.003; };
            const auto& b = c[ex::Bombo].front();
            comprova (aprop (b.inici, 1.0), "el millor bombo és el que sona sol (1,0 s): " + std::to_string ((double) b.inici / fs));
            comprova (b.tallat && std::abs ((double) b.fi / fs - 1.249) < 0.004, "es talla just abans del hihat següent: " + std::to_string ((double) b.fi / fs));
            comprova (b.netedat > 0.8f && c[ex::Bombo].back().netedat < 0.5f, "el bombo sol és net i el que té hihat a sobre, no");
            const auto& s = c[ex::Caixa].front();
            comprova (aprop (s.inici, 3.5), "la millor caixa és la del 3,5 s: " + std::to_string ((double) s.inici / fs));
            const auto& h = c[ex::HihatTancat].front();
            const double th = (double) h.inici / fs + 0.001;
            comprova (std::abs (th / 0.5 - std::round (th / 0.5)) > 0.2, "el millor hihat és un de contratemps (sense bombo ni caixa): " + std::to_string (th));

            std::vector<float> oL, oR;
            ex::talla (L, R, b, fs, oL, oR);
            comprova (oL.size() == b.fi - b.inici && oR.size() == oL.size(), "el so tallat té la llargada del candidat, en estèreo");
            comprova (std::abs (oL.front()) < 1e-4f && std::abs (oL.back()) < 1e-3f, "comença i acaba amb fosa (sense espetec)");
            float pic = 0.0f;
            for (float v : oL) pic = std::max (pic, std::abs (v));
            comprova (pic > 0.8f, "el cop hi és sencer");
            comprova (std::string (ex::tipusPeca (ex::Crash)) == "crash" && std::string (ex::nomPeca (ex::HihatTancat)) == "Hihat tancat", "noms i tipus de les peces");
        });
    }
}
