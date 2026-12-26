// 1.142: presets del Guitar Rack a l'estil de guitarristes i cançons
namespace
{
    void proves1142()
    {
        using namespace mibase::guitarrack;
        prova ("Guitar Rack: presets de guitarristes i cançons (1.142)", []
        {
            const auto& ps = presetsFabrica();
            std::map<std::string, int> per;
            std::set<std::string> noms;
            for (const auto& p : ps) { ++per[p.categoria]; noms.insert (p.nom); }
            comprova (noms.size() == ps.size(), "noms únics");
            comprova (per.size() == categories().size(), "cap preset fora de les carpetes");
            comprova (per["U2"] == 11 && per["Radiohead"] == 15 && per["Led Zeppelin"] == 9 && per["Bon Jovi"] == 6 && per["Two Door Cinema Club"] == 6 && per["Guitarristes"] == 21, "68 de nous");
            const double fs = 48000.0;
            const auto in = guitarraGR (fs, 1.6);
            int dolents = 0, senseEco = 0;
            for (const auto& p : ps)
            {
                if (per[p.categoria] == 0 || std::find (categories().begin() + 7, categories().end(), p.categoria) == categories().end()) continue;
                GuitarRack r;
                r.posaEstat (p.estat);
                if (p.nom.rfind ("The Edge · Where", 0) == 0) senseEco += p.estat.find ("timeline") == std::string::npos;
                r.prepara (fs, 512);
                const auto s = passaGR (r, in, 512);
                const double db = 20.0 * std::log10 (rmsGR (s.L, 4800) + 1e-12);
                if (! finitsGR (s.L) || ! finitsGR (s.R) || pic (s.L, 0, s.L.size()) > 1.0f || db < -26.0 || db > -11.0) { ++dolents; std::printf ("      %s: %.1f dB\n", p.nom.c_str(), db); }
            }
            comprova (dolents == 0 && senseEco == 0, "tots sonen, igualats de volum i sense passar de 0 dB");
        });
    }
}
