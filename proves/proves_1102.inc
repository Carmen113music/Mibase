// 1.102: «x2» i «/2» refan els temps (i els compassos), i els acords corregits es reubiquen pel temps.
namespace
{
    void proves1102()
    {
        using namespace mibase::lector;

        prova ("1.102 Tempo a la meitat i doblat: els temps es refan", []
        {
            // un 4/4 que el Lector ha comptat al doble: 8 temps per compàs (els acords canvien cada 8 temps de 0,25 s)
            auto d = canco199 (8, 16, 0.25, 0, false, false);
            d.escoltat.fase = 0;
            const auto T = d.escoltat.temps;
            auto m = d;
            canviaTempo (m, 0.5);
            comprova (m.escoltat.temps.size() == (T.size() + 1) / 2 && std::abs (m.escoltat.bpm - d.escoltat.bpm / 2.0) < 1e-9, "la meitat de temps i de tempo");
            bool cada2 = true;
            for (size_t k = 0; k + 1 < m.escoltat.temps.size(); ++k) cada2 = cada2 && std::abs (m.escoltat.temps[k] - T[2 * k]) < 1e-9;
            comprova (cada2, "un temps de cada dos, començant per l'u");
            const auto a = reagrupa (m.escoltat, 0);
            comprova (a.correcte && a.numCompassos() == 16 && std::abs (a.iniciCompas - T[0]) < 1e-9, "16 compassos de 2 s: " + std::to_string (a.numCompassos()));
            auto x2 = m;
            canviaTempo (x2, 2.0);
            bool igual = x2.escoltat.temps.size() == T.size();
            for (size_t k = 0; igual && k < T.size(); ++k) igual = std::abs (x2.escoltat.temps[k] - T[k]) < 1e-9;
            comprova (igual, "doblar-lo torna els temps d'abans");
            auto res = d;
            canviaTempo (res, 1.0);
            comprova (res.escoltat.temps == T, "amb 1, no canvia res");
        });

        prova ("1.102 Un 6/8 comptat al doble: a la meitat es reconeix", []
        {
            auto d = canco199 (2, 48, 60.0 / 85.5, 1, true, true);   // 6/8 a 85,5 (negra amb punt)
            canviaTempo (d, 2.0);                                   // com si el Lector l'hagués comptat a 171
            const auto abans = detectaMetrica (d);
            comprova (abans.nom != "6/8", "a 171 no és 6/8: " + abans.nom);
            canviaTempo (d, 0.5);
            const auto despres = detectaMetrica (d);
            comprova (despres.nom == "6/8" && std::abs (d.escoltat.bpm - 85.5) < 0.01, "a 85,5 és 6/8: " + despres.nom);
        });

        prova ("1.102 El mapa de qui toca segueix els temps nous", []
        {
            auto d = canco199 (4, 16, 0.5, 0, false, false);
            const size_t nT = d.escoltat.perTemps.size();
            d.fontValid.assign (nT, 1);
            d.font16[PVeu].assign (nT * 4, 0);
            for (size_t i = 0; i < nT * 4; ++i) if ((i / 4) % 2 == 0) d.font16[PVeu][i] = 200;   // la veu, als temps parells
            canviaTempo (d, 0.5);
            comprova (d.fontValid.size() + 1 == d.escoltat.temps.size() && d.font16[PVeu].size() == d.fontValid.size() * 4, "les mides");
            comprova (d.font16[PVeu].size() > 8 && d.font16[PVeu][0] == 200 && d.font16[PVeu][2] == 0, "la primera meitat del temps nou té veu, la segona no");
        });

        prova ("1.102 Els acords corregits es reubiquen pel temps", []
        {
            namespace cn = mibase::cancons;
            cn::Fitxa f;
            f.analitzada = true; f.acordsCorregits = true;
            for (int k = 0; k <= 20; ++k) f.compassos.push_back (2.0 * k);   // compassos de 2 s
            f.acords = { { 2.0, 1.0, 9, true, 1.0f, -1 } };                 // La menor al compàs 2 (4 s)
            lector::Analisi a; a.correcte = true; a.bpm = 60;
            for (int i = 0; i <= 80; ++i) a.temps.push_back (1.0 * i);      // ara compassos de 4 s
            a.energiaCompas.assign (20, 0.5f);
            cn::aplicaAnalisi (f, a);
            comprova (f.acords.size() == 1 && std::abs (f.acords[0].compas - 1.0) < 1e-9 && std::abs (f.acords[0].durada - 0.5) < 1e-9 && f.acords[0].arrel == 9,
                      "el La menor continua als 4 s (ara el compàs 1, mig compàs)");
        });
    }
}
