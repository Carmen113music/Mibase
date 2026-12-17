// 1.105: la fitxa recorda d'on s'han tret els cops de la bateria (per comparar la cançó sencera amb la bateria separada).
namespace
{
    void proves1105()
    {
        prova ("1.105 La fitxa recorda si la bateria és de la bateria separada", []
        {
            namespace cn = mibase::cancons;
            cn::Biblioteca b;
            cn::Fitxa f; f.fitxer = "C:/m/a.mp3"; f.bateriaDeSeparada = true;
            cn::Fitxa g; g.fitxer = "C:/m/b.mp3";
            b.cancons = { f, g };
            const auto l = cn::llegeix (cn::desa (b));
            comprova (l && l->cancons.size() == 2 && l->cancons[0].bateriaDeSeparada && ! l->cancons[1].bateriaDeSeparada, "es desa i es llegeix");
        });
    }
}
namespace
{
    void proves11062()
    {
        using namespace mibase::lector;
        prova ("1.106.2 Un temps i mig: ×3/2 i ×2/3", []
        {
            // la cançó va a 144 (temps de 0,4167 s), amb l'u i els acords cada 4 temps; el Lector ha comptat un temps i mig
            auto bona = canco199 (4, 24, 60.0 / 144.0, 0, false, false);
            const auto Tb = bona.escoltat.temps;
            // els temps que hauria trobat: cada 1,5 temps de debò (96 bpm)
            std::vector<double> U;
            for (double x = 0.0; x <= (double) Tb.size() - 1.0 + 1e-9; x += 1.5)
            {
                const size_t k = (size_t) std::min (std::floor (x), (double) Tb.size() - 2.0);
                U.push_back (Tb[k] + (x - (double) k) * (Tb[k + 1] - Tb[k]));
            }
            auto dolenta = ambTempsNous (bona, Tb, U);
            dolenta.escoltat.bpm = 96.0;
            canviaTempo (dolenta, 1.5);
            comprova (std::abs (dolenta.escoltat.bpm - 144.0) < 1e-6, "144 bpm");
            int bons = 0, total = 0;
            for (size_t k = 0; k < Tb.size() && k < dolenta.escoltat.temps.size(); ++k, ++total)
                if (std::abs (dolenta.escoltat.temps[k] - Tb[k]) < 0.01) ++bons;
            comprova (total > 60 && bons >= total - 2, "els temps tornen a caure on toca: " + std::to_string (bons) + "/" + std::to_string (total));
            auto tornada = dolenta;
            canviaTempo (tornada, 2.0 / 3.0);
            comprova (std::abs (tornada.escoltat.bpm - 96.0) < 1e-6 && tornada.escoltat.temps.size() + 2 >= U.size(), "×2/3 torna a 96");
        });
    }
}
namespace
{
    void proves1107()
    {
        prova ("1.107 El cicle d'acords d'una part té tots els acords importants", []
        {
            using mibase::lector::periodeProgressio;
            // Am que dura molt i G que surt de tant en tant (cada 4 compassos, 2 mitjos): abans sortia només «i»
            std::vector<int> v;
            for (int k = 0; k < 6; ++k) { for (int i = 0; i < 6; ++i) v.push_back (21); v.push_back (7); v.push_back (7); }
            comprova (periodeProgressio (v) == 8, "el cicle fa 4 compassos (Am i G): " + std::to_string (periodeProgressio (v)));
            std::vector<int> w = { 21, 21, 5, 5, 21, 21, 5, 5, 21, 21, 5, 5 };
            comprova (periodeProgressio (w) == 4, "Am F, cada compàs");
            std::vector<int> z (16, 21);
            comprova (periodeProgressio (z) == 2, "un sol acord");
        });
    }
}
