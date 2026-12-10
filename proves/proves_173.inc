// 1.73: menys soroll als acords del Lector (illes, parts repetides, preferència per la tonalitat).
namespace
{
    void proves173()
    {
        using namespace mibase;
        using namespace mibase::lector;
        auto fes = [] (int compassos)
        {
            Analisi a = baix135::graella (120.0, compassos, 0.0);
            a.to = 0; a.menor = false;
            a.puntsMig.assign ((size_t) compassos * 2, {});
            for (auto& p : a.puntsMig) p.fill (0.3f);
            a.energiaMig.assign (a.puntsMig.size(), 1.0f);
            return a;
        };
        auto noms = [] (const Analisi& a) { std::string t; for (auto& x : a.acords) t += x.nom + " "; return t; };
        prova ("1.73 Un mig compàs estrany entre dos d'iguals no fa un acord nou", [&]
        {
            Analisi a = fes (4);
            for (size_t m = 0; m < 8; ++m) a.puntsMig[m][0] = 0.8f;    // C
            a.puntsMig[2][7] = 0.97f;                                    // un G al tercer mig compàs (una nota de pas)
            Seccio s; s.compasIni = 0; s.compasFi = 4; s.nom = "Estrofa"; s.lletra = 'A';
            a.seccions.push_back (s);
            milloraAmbBaix (a, {});
            comprova (a.acords.size() == 1 && a.acords[0].nom == "C", "només C: " + noms (a));
        });

        prova ("1.73 Les parts repetides es corregeixen entre elles", [&]
        {
            Analisi a = fes (12);
            const int prog[4] = { 0, 5, 7, 0 };   // C F G C, un per compàs
            for (int rep = 0; rep < 3; ++rep)
            {
                Seccio s; s.compasIni = rep * 4; s.compasFi = rep * 4 + 4; s.nom = "Estrofa"; s.lletra = 'A';
                a.seccions.push_back (s);
                for (int k = 0; k < 4; ++k) for (int h = 0; h < 2; ++h) a.puntsMig[(size_t) ((rep * 4 + k) * 2 + h)][(size_t) prog[k]] = 0.8f;
            }
            // a la segona vegada, el compàs del F sona com un Dm (soroll)
            for (int h = 0; h < 2; ++h) { a.puntsMig[(size_t) (5 * 2 + h)][5] = 0.55f; a.puntsMig[(size_t) (5 * 2 + h)][12 + 2] = 0.85f; }
            std::vector<std::array<float, 13>> res ((size_t) 12 * 4 + 1);
            milloraAmbHarmonia (a, res, std::vector<uint8_t> (res.size(), 0));
            int dm = 0;
            for (auto& x : a.acords) dm += x.nom == "Dm";
            comprova (dm == 0, "sense Dm (la segona estrofa fa el mateix que les altres): " + noms (a));
            comprova (a.seccions[0].graus == std::vector<std::string> { "I", "IV", "V", "I" } || a.seccions[0].graus == std::vector<std::string> { "I", "IV", "V" }, "la progressió de l'estrofa");
        });
    }
}
