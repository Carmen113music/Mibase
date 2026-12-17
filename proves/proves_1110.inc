// 1.110: el Drumkit Extractor separa el hihat obert del tancat, el ride del crash i els toms per altura; so solt.
namespace
{
    void proves1110()
    {
        namespace ex = mibase::extractor;

        prova ("1.110 Drumkit Extractor: hihat obert i tancat, ride i crash, toms 1, 2 i 3", []
        {
            const double fs = 44100.0;
            const size_t n = (size_t) (7.0 * fs);
            std::vector<float> x (n, 0.0f);
            std::mt19937 rng (11);
            std::uniform_real_distribution<float> soroll (-1.0f, 1.0f);
            auto to = [&] (double t, double hz)
            {
                const size_t a = (size_t) (t * fs);
                for (size_t i = 0; i < (size_t) (0.45 * fs) && a + i < n; ++i)
                {
                    const double s = (double) i / fs;
                    x[a + i] += (float) (0.7 * std::sin (2.0 * 3.14159265 * hz * s) * std::exp (-s / 0.25));
                }
            };
            auto metall = [&] (double t, double amp, double decau, double durada, bool brillant)
            {
                const size_t a = (size_t) (t * fs);
                float ant = 0.0f;
                for (size_t i = 0; i < (size_t) (durada * fs) && a + i < n; ++i)
                {
                    const double s = (double) i / fs;
                    const float w = soroll (rng);
                    const float v = brillant ? (w - ant) : w;
                    ant = w;
                    x[a + i] += (float) (amp * v * std::exp (-s / decau));
                }
            };
            std::array<std::vector<double>, ex::numGrups> temps;
            to (0.5, 200.0); to (1.0, 140.0); to (1.5, 95.0); to (2.0, 200.0);
            for (double t : { 0.5, 1.0, 1.5, 2.0 }) temps[ex::GToms].push_back (t + 0.005);
            metall (2.5, 0.3, 0.3, 0.5, true);                       // hihat obert
            metall (3.0, 0.3, 0.02, 0.2, true); metall (3.25, 0.3, 0.02, 0.2, true);   // tancats
            for (double t : { 2.5, 3.0, 3.25 }) temps[ex::GHihat].push_back (t - 0.004);
            for (double t : { 3.5, 4.0, 4.5, 5.5 }) metall (t, 0.25, 0.8, t < 5.0 ? 0.5 : 1.0, false);   // ride seguit
            metall (5.0, 0.45, 1.2, 0.5, false);                    // crash a l'u, més fort
            for (double t : { 3.5, 4.0, 4.5, 5.0, 5.5 }) temps[ex::GPlats].push_back (t);

            const auto c = ex::candidats (x.data(), n, fs, temps);
            comprova (c[ex::Tom1].size() == 2 && c[ex::Tom2].size() == 1 && c[ex::Tom3].size() == 1,
                      "tres toms per altura: " + std::to_string (c[ex::Tom1].size()) + "/" + std::to_string (c[ex::Tom2].size()) + "/" + std::to_string (c[ex::Tom3].size()));
            comprova (! c[ex::Tom3].empty() && std::abs (c[ex::Tom3].front().to - 95.0f) < 6.0f, "el tom 3 sona a uns 95 Hz: " + (c[ex::Tom3].empty() ? std::string ("-") : std::to_string (c[ex::Tom3].front().to)));
            comprova (c[ex::HihatObert].size() == 1 && c[ex::HihatTancat].size() == 2, "un hihat obert i dos de tancats");
            comprova (c[ex::Ride].size() == 4 && c[ex::Crash].size() == 1, "quatre rides i un crash: " + std::to_string (c[ex::Ride].size()) + "/" + std::to_string (c[ex::Crash].size()));
            comprova (! c[ex::Crash].empty() && std::abs ((double) c[ex::Crash].front().inici / fs - 4.999) < 0.004, "el crash és el de l'u (5 s)");
            comprova (c[ex::Rimshot].empty() && c[ex::Palmes].empty() && c[ex::HihatPedal].empty(), "rimshot, palmes i pedal no es troben sols");

            std::vector<float> s ((size_t) (0.5 * fs), 0.0f);
            for (size_t i = 0; i < 2000; ++i) s[3000 + i] = 0.5f * std::sin ((float) i * 0.05f) * std::exp (-(float) i / 600.0f);
            const auto u = ex::soSolt (s.data(), s.size(), fs);
            comprova (u.inici > 2900 && u.inici <= 3000 && u.fi > 3500 && u.fi <= 5000 && u.netedat == 1.0f, "so solt: sense silenci al principi ni al final");
            comprova (ex::soSolt (std::vector<float> (100, 0.0f).data(), 100, fs).fi == 0, "so solt mut: buit");
        });
    }
}
