// 1.35: separar a trossos, el baix a MIDI i els acords millorats amb el baix.
namespace
{
    namespace baix135
    {
        mibase::lector::Analisi graella (double bpm, int compassos, double ini = 0.29)
        {
            mibase::lector::Analisi a;
            a.correcte = true;
            a.bpm = bpm;
            a.iniciCompas = ini;
            const double t = 60.0 / bpm;
            for (int b = 0; b <= compassos * 4 + 1; ++b) a.temps.push_back (ini + b * t);
            a.energiaCompas.assign ((size_t) compassos, 0.5f);
            return a;
        }
    }

    void proves135()
    {
        using namespace mibase;
        using namespace mibase::lector;

        prova ("1.35 Trossos: només la primera vegada de cada part", []
        {
            auto a = baix135::graella (120.0, 56);
            auto sec = [&] (char l, int i, int f) { Seccio s; s.lletra = l; s.nom = std::string (1, l); s.compasIni = i; s.compasFi = f; a.seccions.push_back (s); };
            sec ('A', 0, 4); sec ('B', 4, 12); sec ('C', 12, 28); sec ('B', 28, 36); sec ('C', 36, 52); sec ('D', 52, 56);
            const auto t = trossosASeparar (a, 12);
            comprova (t.size() == 3 && t[0].compasIni == 0 && t[0].compasFi == 24 && t[1].compasIni == 27 && t[1].compasFi == 28
                      && t[2].compasIni == 52 && t[2].compasFi == 56, "A+B+C (fins a 12) junts, l'últim de C a part, i D");
            int separats = 0;
            for (auto& x : t) separats += x.compasFi - x.compasIni;
            comprova (separats == 29, "29 de 56 compassos (" + std::to_string (separats) + ")");
            const auto o = origenDeCompassos (a, t);
            comprova (o[2] == 2 && o[30] == 6 && o[35] == 11, "la segona B fa servir la primera (i el seu últim compàs)");
            comprova (o[40] == 16 && o[51] == 27 && o[50] == 14, "la segona C: el mateix compàs, l'últim de l'últim, i la resta repetint el tros");
            comprova (o[25] == 13 && o[26] == 14, "dins la primera C, el que no s'ha separat també s'omple");
            std::vector<int> dades (56);
            for (int k = 0; k < 56; ++k) dades[(size_t) k] = k;
            ompleDesDelOrigen (dades, o, -1);
            comprova (dades[30] == 6 && dades[0] == 0, "omple les dades des de l'origen");
            Analisi buida = baix135::graella (100.0, 8);
            const auto tb = trossosASeparar (buida);
            comprova (tb.size() == 1 && tb[0].compasFi == 8, "sense parts: tota la cançó");
            comprova (std::abs (iniciDeCompas (a, 2) - (0.29 + 8 * 0.5)) < 1e-9, "inici d'un compàs");
        });

        prova ("1.35 Baix a MIDI: notes, atacs i patró respecte de l'acord", []
        {
            const double fs = 22050.0, bpm = 110.0;
            const int compassos = 8;
            auto a = baix135::graella (bpm, compassos);
            const double t8 = 60.0 / bpm / 2.0;
            const int arrels[4] = { 33, 29, 36, 31 };   // A1, F1, C2, G1
            const int patro[8] = { 0, 0, 7, 0, 12, 0, 7, 0 };   // R R 5 R 8 R 5 R
            std::vector<float> so ((size_t) ((0.29 + compassos * 8 * t8 + 1.0) * fs), 0.0f);
            std::vector<CompasBaix> veritat ((size_t) compassos);
            for (int c = 0; c < compassos; ++c)
                for (int e = 0; e < 8; ++e)
                {
                    const int nota = arrels[c % 4] + patro[e];
                    veritat[(size_t) c].nota[(size_t) e * 2] = (int8_t) nota;
                    const double f = 440.0 * std::pow (2.0, (nota - 69) / 12.0);
                    const size_t i0 = (size_t) ((0.29 + (c * 8 + e) * t8) * fs);
                    const size_t i1 = std::min (so.size(), i0 + (size_t) (t8 * 0.9 * fs));
                    for (size_t i = i0; i < i1; ++i)
                    {
                        const double t = (double) (i - i0) / fs;
                        double v = 0.0;
                        for (int h = 1; h <= 4; ++h) v += std::sin (6.283185307 * f * h * t) / h;
                        so[i] += (float) (0.3 * std::exp (-t * 3.0) * std::min (1.0, t / 0.004) * v);
                    }
                }
            const auto b = transcriuBaix (so.data(), so.size(), fs, a);
            comprova (b.size() == (size_t) compassos, "un compàs per compàs");
            int bones = 0, atacs = 0, total = 0;
            for (int c = 0; c < compassos; ++c)
                for (int e = 0; e < 8; ++e)
                {
                    ++total;
                    if (b[(size_t) c].nota[(size_t) e * 2] == veritat[(size_t) c].nota[(size_t) e * 2]) ++bones;
                    if (b[(size_t) c].atac[(size_t) e * 2]) ++atacs;
                }
            comprova (bones >= total * 9 / 10, "notes encertades: " + std::to_string (bones) + " de " + std::to_string (total));
            comprova (atacs >= total * 9 / 10, "cops trobats: " + std::to_string (atacs) + " de " + std::to_string (total));
            const auto mig = baixPerMig (b);
            comprova (mig.size() == (size_t) compassos * 2 && mig[0] == 9 && mig[2] == 5 && mig[4] == 0 && mig[6] == 7, "la nota de cada mig compàs (A, F, C, G)");
            std::vector<int> arrel ((size_t) compassos * 2);
            for (int m = 0; m < compassos * 2; ++m) arrel[(size_t) m] = arrels[(m / 2) % 4] % 12;
            const auto p = patroBaix (b, arrel, 0, compassos);
            comprova (p == "R R 5 R 8 R 5 R", "patró: «" + p + "»");
            comprova (patroBaix (std::vector<CompasBaix> (4), arrel, 0, 4).empty(), "sense notes: patró buit");
        });

        prova ("1.35 Baix a la fitxa: es desa, es llegeix, surt al resum i a l'estil", []
        {
            cancons::Fitxa f;
            f.fitxer = "y.mp3";
            f.meta.titol = "Baixos";
            f.analitzada = true;
            f.estils = { "Indie" };
            f.energia.assign (4, 0.5f);
            Seccio s; s.lletra = 'A'; s.nom = "Estrofa"; s.compasIni = 0; s.compasFi = 4;
            f.seccions.push_back (s);
            f.acords.push_back ({ 0.0, 4.0, 4, false, 0.9f, 8 });   // E/G# tota l'estona
            std::vector<CompasBaix> b (4);
            for (auto& c : b) for (int e = 0; e < 8; ++e) { c.nota[(size_t) e * 2] = (int8_t) (e == 2 ? 47 : 40); c.atac[(size_t) e * 2] = 1; }
            cancons::aplicaBaix (f, b);
            comprova (cancons::patroBaix (f, f.seccions[0]) == "R R 5 R R R R R", "patró del baix de la part: " + cancons::patroBaix (f, f.seccions[0]));
            comprova (cancons::nomAcord (f, f.acords[0]) == "E/G#", "el nom porta la inversió");
            cancons::Biblioteca bib;
            bib.estils = { "Indie" };
            bib.cancons.push_back (f);
            const auto l = cancons::llegeix (cancons::desa (bib));
            comprova (l && l->cancons[0].baix == f.baix && l->cancons[0].acords[0].baix == 8, "el baix i la inversió es desen i es llegeixen");
            comprova (cancons::resum (f).find ("Baix: R R 5 R") != std::string::npos, "el resum porta el baix");
            const auto e = cancons::estadistiques (bib, "Indie");
            comprova (e.baix.count ("Estrofa") && e.baix.at ("Estrofa")[0].first == "R R 5 R R R R R", "l'estil sap el patró del baix");
            // fitxes antigues (acords amb 5 camps): el baix de l'acord és -1
            const auto l2 = cancons::llegeix (R"({"versio":1,"estils":["Indie"],"cancons":[{"fitxer":"z.mp3","analitzada":true,"bpm":100,"to":0,
                                                 "menor":false,"acords":[[0,4,0,false,0.9]],"seccions":[]}]})");
            comprova (l2 && ! l2->cancons.empty() && l2->cancons[0].acords.size() == 1 && l2->cancons[0].acords[0].baix == -1, "els acords d'abans es llegeixen sense inversió");
        });

        prova ("1.35 Acords millorats amb el baix (i inversions)", []
        {
            // Mitjos compassos on Am i C empaten (notes A C E G): el baix decideix.
            auto fes = [] (int guanya, float dif)
            {
                Analisi a = baix135::graella (120.0, 4);
                a.to = 0;
                a.menor = false;
                a.puntsMig.assign (8, {});
                a.energiaMig.assign (8, 1.0f);
                for (auto& p : a.puntsMig)
                {
                    p.fill (0.4f);
                    p[0] = 0.8f;                       // C
                    p[12 + 9] = 0.8f;                  // Am
                    if (guanya >= 0) p[(size_t) guanya] += dif;
                }
                Seccio s;
                s.compasIni = 0; s.compasFi = 4; s.nom = "Estrofa";
                a.seccions.push_back (s);
                return a;
            };
            auto a = fes (-1, 0.0f);
            milloraAmbBaix (a, std::vector<int> (8, 0));   // baix en Do
            comprova (a.acords.size() == 1 && a.acords[0].arrel == 0 && ! a.acords[0].menor && a.acords[0].nom == "C", "baix en Do → C");
            a = fes (-1, 0.0f);
            milloraAmbBaix (a, std::vector<int> (8, 9));   // baix en La
            comprova (a.acords.size() == 1 && a.acords[0].arrel == 9 && a.acords[0].menor && a.acords[0].nom == "Am" && a.to == 9 && a.menor && a.seccions[0].graus == std::vector<std::string> { "i" },
                      "baix en La → Am (1.70: amb un sol acord, Am, la tonalitat és La menor i el grau i)");
            a = fes (0, 0.15f);                               // C clar
            milloraAmbBaix (a, std::vector<int> (8, 4));   // baix en Mi
            comprova (a.acords.size() == 1 && a.acords[0].nom == "C/E" && a.acords[0].baix == 4 && a.acords[0].grau == "I", "C amb el baix en Mi → C/E");
            a = fes (0, 0.15f);
            std::vector<int> mig (8, -1);
            mig[0] = 4;
            milloraAmbBaix (a, mig);
            comprova (a.acords.size() == 1 && a.acords[0].nom == "C", "un sol Mi no fa inversió");
        });
    }
}
