// 1.139: l'informe de per què no s'aprenen els ritmes
namespace
{
    void proves1139()
    {
        namespace lt = mibase::lector;
        prova ("Informe dels ritmes (1.139)", []
        {
            const double fs = 22050.0;
            const int nC = 12;
            const size_t N = (size_t) (nC * 2 * fs);
            const lt::Seccions sc { { "Estrofa", { 0, nC } } };
            const std::vector<int> mi { 40, 47, 52, 56, 59, 64 };
            auto toca = [&] (std::vector<int> cops)
            {
                std::vector<CopProva> v;
                for (int k = 0; k < nC; ++k) for (int s : cops) v.push_back ({ k, s, 0.9 });
                std::vector<float> x (N, 0.0f);
                tocaAcords (x, fs, v, mi, 3.0, 3);
                return x;
            };
            auto etapa = [&] (const std::vector<float>& g, const std::vector<float>& p, const std::vector<float>& r, lt::InformeRitmes& inf)
            {
                const auto d = dadesDeProva (g, p, r, fs, nC);
                const auto rc = lt::reconstrueix (d, 0);
                std::vector<lt::MiradaPart> v;
                const auto n = lt::ritmesClars (d, rc, sc, {}, &v).size();
                comprova (v.size() == 1 && (n == 1) == (v[0].etapa == lt::EtapaRitme::Bo), "una mirada per part");
                inf.afegeix ("Prova", d, rc, sc);
                return v.empty() ? lt::EtapaRitme::Calla : v[0].etapa;
            };
            lt::InformeRitmes inf;
            const auto sinc = toca ({ 0, 6, 10, 14 });
            const std::vector<float> res (N, 0.0f);
            comprova (etapa ({}, {}, sinc, inf) == lt::EtapaRitme::Bo, "un ritme clar: s'apren");
            comprova (etapa ({}, {}, toca ({ 0, 2, 4, 6, 8, 10, 12, 14 }), inf) == lt::EtapaRitme::Ple, "corxeres seguides: graella plena");
            comprova (etapa (sinc, sinc, res, inf) == lt::EtapaRitme::MesDUn, "guitarra i piano alhora: mes d'un");
            comprova (etapa ({}, {}, res, inf) == lt::EtapaRitme::Calla, "silenci");
            inf.senseDades();
            const auto t = inf.text();
            if (std::getenv ("MIBASE_MOSTRA") != nullptr) std::printf ("%s", t.c_str());
            comprova (t.find ("Cancons: 5") != std::string::npos && t.find ("sense dades desades: 1") != std::string::npos
                      && t.find ("  ara: 1") != std::string::npos && t.find ("x.x. x.x. x.x. x.x.") != std::string::npos, "el text ho diu");
        });
    }
}
