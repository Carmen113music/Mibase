// 1.71: power chords (sense tercera) i finals que s'esvaeixen, a la tonalitat i als acords.
namespace
{
    void proves171()
    {
        using namespace mibase;
        using namespace mibase::lector;
        prova ("1.71 Un power chord (E5) en una cançó en Mi major surt E, no Em", []
        {
            const int compassos = 8;
            Analisi a = baix135::graella (120.0, compassos, 0.0);
            a.puntsMig.assign ((size_t) compassos * 2, {});
            for (auto& p : a.puntsMig) p.fill (0.3f);
            a.energiaMig.assign (a.puntsMig.size(), 1.0f);
            Seccio s; s.compasIni = 0; s.compasFi = compassos; s.nom = "Estrofa";
            a.seccions.push_back (s);
            // la guitarra: E5 · A · B · E5 (dues vegades); a l'E5, un pèl de Sol (soroll) i gens de Sol#
            auto acord = [] (std::initializer_list<std::pair<int, float>> notes)
            {
                std::array<float, 13> c {};
                for (auto [n, v] : notes) c[(size_t) n] = v;
                c[12] = 1.0f;
                return c;
            };
            const auto e5 = acord ({ { 4, 1.0f }, { 11, 1.0f }, { 7, 0.12f } });
            const auto la = acord ({ { 9, 1.0f }, { 1, 0.9f }, { 4, 0.9f } });
            const auto si = acord ({ { 11, 1.0f }, { 3, 0.9f }, { 6, 0.9f } });
            std::vector<std::array<float, 13>> perTemps;
            for (int k = 0; k < compassos; ++k)
                for (int t = 0; t < 4; ++t) perTemps.push_back (k % 4 == 1 ? la : k % 4 == 2 ? si : e5);
            perTemps.push_back (e5);
            milloraAmbHarmonia (a, perTemps, std::vector<uint8_t> (perTemps.size(), 1));
            bool hiHaEm = false, hiHaE = false;
            for (auto& x : a.acords) { if (x.arrel == 4 && x.menor) hiHaEm = true; if (x.arrel == 4 && ! x.menor) hiHaE = true; }
            comprova (hiHaE && ! hiHaEm, "E (no Em): " + [&] { std::string t; for (auto& x : a.acords) t += x.nom + " "; return t; }());
            comprova (a.to == 4 && ! a.menor, "tonalitat Mi major (ha dit " + nomTonalitat (a.to, a.menor) + ")");
            comprova (! a.senseTercera.empty() && (a.senseTercera[0] >> 4 & 1u), "l'E5 es marca com a sense tercera");
        });

        prova ("1.71 Un final que s'esvaeix a mitja roda no decideix la tonalitat", []
        {
            const int G = 7, C = 0, D = 2;
            std::vector<int> cami;
            std::vector<float> en;
            for (int r = 0; r < 6; ++r) for (int q : { G, C, D, G }) { cami.insert (cami.end(), { q, q }); en.insert (en.end(), { 1.0f, 1.0f }); }
            float v = 1.0f;
            for (int q : { C, D, G, C, D, C }) { v *= 0.6f; cami.insert (cami.end(), { q, q }); en.insert (en.end(), { v, v }); }
            Analisi a;
            a.energiaMig = en;
            triaTonalitat (a, cami);
            comprova (a.to == G && ! a.menor, "Sol major (ha dit " + nomTonalitat (a.to, a.menor) + ")");
        });
    }
}
