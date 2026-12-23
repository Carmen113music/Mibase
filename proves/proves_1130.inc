// 1.130: les anàlisis diuen què fan (i es poden aturar)
namespace
{
    void proves1130()
    {
        prova ("Anàlisi: diu cada pas, no canvia el resultat i es pot aturar (1.130)", []
        {
            const double fs = 48000.0;
            std::vector<float> L ((size_t) (12 * fs)), R (L.size());
            for (size_t i = 0; i < L.size(); ++i)
            {
                const double t = (double) i / fs;
                L[i] = (float) (0.2 * std::sin (2 * 3.14159265 * 220.0 * t) * (std::fmod (t, 0.5) < 0.3 ? 1.0 : 0.05) + 0.1 * std::sin (2 * 3.14159265 * 2500.0 * t));
                R[i] = 0.8f * L[i];
            }
            std::vector<std::string> passos;
            double darrer = -1.0;
            bool puja = true;
            auto avisa = [&] (const char* p, double f)
            {
                if (passos.empty() || passos.back() != p) passos.push_back (p);
                if (f < darrer || f < 0.0 || f > 1.0) puja = false;
                darrer = f;
                return true;
            };
            const auto a = mibase::mix::analitzaPista (L.data(), R.data(), L.size(), fs, 0.0);
            const auto b = mibase::mix::analitzaPista (L.data(), R.data(), L.size(), fs, 0.0, avisa);
            comprova (passos.size() == 7 && puja, "tots els passos, en ordre i sense tornar enrere");
            comprova (a.valid && b.valid && a.espectreDb == b.espectreDb && a.rangDinamicDb == b.rangDinamicDb
                      && a.ressonancies.size() == b.ressonancies.size() && a.global.mid == b.global.mid, "el resultat és el mateix");
            for (const auto& on : passos)
                comprova (! mibase::mix::analitzaPista (L.data(), R.data(), L.size(), fs, 0.0, [&] (const char* p, double) { return on != p; }).valid,
                          "aturada a «" + on + "»: no val");
            comprova (! mibase::diagnosi::analitza (L.data(), R.data(), L.size(), fs, [] (const char*, double) { return false; }).valid, "la del màster, també");

            Projecte p;
            p.clic = false;
            mibase::edicio::afegeixPista (p, "Veu", "audio");
            mibase::edicio::afegeixGravacio (p, 0, "Àudios/a.wav", "a", 4.0, 0.0, 0.0, 0.0);
            auto au = std::make_shared<AudioPresa>();
            au->fs = fs; au->canals = 1; au->longitud = (long long) (4 * fs);
            au->dades[0].assign ((size_t) au->longitud, 0.25f);
            auto pla = construeixPla (p, MapaAudios { { p.pistes[0].clips[0].presa, au } });
            std::vector<float> l, r;
            double fi = 0.0;
            renderitzaPla (*pla, fs, 0.0, 2.0, l, r, [&] (double x) { fi = x; return true; });
            comprova (l.size() == (size_t) (2 * fs) && std::abs (fi - 1.0) < 1e-9, "escoltar: arriba al 100 %");
            int cops = 0;
            renderitzaPla (*pla, fs, 0.0, 2.0, l, r, [&] (double) { return ++cops < 3; });
            comprova (cops == 3 && l.empty() && r.empty(), "escoltar: aturat, s'acaba de seguida i no deixa res");
        });
    }
}
