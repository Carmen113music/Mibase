// 1.34: la bateria a MIDI (sobre una bateria sintètica sola, com la que donaria el separador).
namespace
{
    namespace bateria134
    {
        struct Canco
        {
            std::vector<float> so;
            mibase::lector::Analisi a;
            std::vector<mibase::lector::Graella> veritat;
        };

        // pat: per carril, cadena de 16 («x» = cop) per a cada compàs
        using Compas = std::array<const char*, 4>;

        Canco fes (double fs, double bpm, const std::vector<std::pair<std::vector<Compas>, int>>& parts, double ini = 0.31)
        {
            using namespace mibase::lector;
            Canco c;
            const double temps = 60.0 / bpm;
            int total = 0;
            for (auto& p : parts) total += p.second;
            const size_t n = (size_t) ((ini + total * 4 * temps + 2.0) * fs);
            c.so.assign (n, 0.0f);
            unsigned s = 12345;
            auto soroll = [&s] { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) & 0xffff) / 32768.0f - 1.0f; };
            const double pi2 = 6.283185307179586;
            auto afegeix = [&] (double t0, double dur, int tipus, float g)
            {
                const size_t i0 = (size_t) (t0 * fs), i1 = std::min (n, (size_t) ((t0 + dur) * fs));
                float a1 = 0, a2 = 0, lp = 0;
                double fase = 0.0;
                for (size_t i = i0; i < i1; ++i)
                {
                    const double t = (double) (i - i0) / fs;
                    float v = 0.0f;
                    if (tipus == Bombo)
                    {
                        fase += pi2 * (50.0 + 70.0 * std::exp (-t * 25.0)) / fs;
                        v = (float) (0.9 * std::exp (-t * 12.0) * std::sin (fase));
                    }
                    else if (tipus == Caixa)
                    {
                        const float w = soroll();
                        const float hp = w - a1; a1 = w;          // treu greus
                        lp += 0.5f * (hp - lp);                   // treu els aguts de dalt
                        v = (float) (0.3 * std::exp (-t * 20.0) * std::sin (pi2 * 190.0 * t) + 0.6 * std::exp (-t * 18.0) * lp);
                    }
                    else
                    {
                        const float w = soroll();
                        const float d1 = w - a1; a1 = w;
                        const float d2 = d1 - a2; a2 = d1;        // dues diferències: només aguts
                        v = (float) ((tipus == Charles ? std::exp (-t * 60.0) : std::exp (-t * 1.5)) * 0.25 * d2);
                    }
                    c.so[i] += g * v;
                }
            };
            int bar = 0;
            for (auto& [compassos, num] : parts)
            {
                Seccio sc;
                sc.compasIni = bar;
                sc.compasFi = bar + num;
                sc.lletra = (char) ('A' + c.a.seccions.size());
                sc.nom = "Part";
                c.a.seccions.push_back (sc);
                for (int k = 0; k < num; ++k, ++bar)
                {
                    const auto& cp = compassos[(size_t) k % compassos.size()];
                    Graella g {};
                    for (int carril = 0; carril < 4; ++carril)
                        for (int pas = 0; pas < 16; ++pas)
                            if (cp[(size_t) carril][pas] == 'x')
                            {
                                g[(size_t) carril][(size_t) pas] = 100;
                                const double t0 = ini + (bar * 16 + pas) * temps / 4.0;
                                afegeix (t0, carril == Plat ? 1.6 : (carril == Charles ? 0.08 : 0.35), carril, 1.0f);
                            }
                    c.veritat.push_back (g);
                }
            }
            // L'anàlisi (com la que faria el Lector): els temps exactes
            c.a.correcte = true;
            c.a.bpm = bpm;
            c.a.iniciCompas = ini;
            for (int b = 0; b <= total * 4 + 1; ++b) c.a.temps.push_back (ini + b * temps);
            c.a.energiaCompas.assign ((size_t) total, 0.5f);
            return c;
        }
    }

    void proves134()
    {
        using namespace mibase;
        using namespace mibase::lector;
        using bateria134::Compas;
        //                        Bombo                 Caixa                 Charles               Plat
        const Compas estrofa { "x.........x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "................" };
        const Compas redoble { "x.........x.....", "....x.......xxxx", "x.x.x.x.x.x.....", "................" };
        const Compas tornada1 { "x...x...x...x...", "....x.......x...", "..x...x...x...x.", "x..............." };
        const Compas tornadaA { "x...x...x...x...", "....x.......x...", "x.x.x.x.x.x.x.x.", "................" };
        const Compas tornadaB { "x...x...x...x.x.", "....x.......x...", "x.x.x.x.x.x.x.x.", "................" };

        prova ("1.34 Bateria a MIDI: els cops de cada compàs", [=]
        {
            const auto c = bateria134::fes (22050.0, 118.0, { { { estrofa, estrofa, estrofa, redoble }, 4 },
                                                              { { tornada1, tornadaB, tornadaA, tornadaB, tornadaA, tornadaB }, 6 } });
            const auto g = transcriuBateria (c.so.data(), c.so.size(), 22050.0, c.a);
            comprova (g.size() == c.veritat.size(), "un compàs per compàs (" + std::to_string (g.size()) + ")");
            if (g.size() != c.veritat.size()) return;
            for (int carril = 0; carril < Plat; ++carril)   // 1.51: els plats de remat (crash) ja no s'apunten
            {
                int encerts = 0, falten = 0, sobren = 0;
                for (size_t k = 0; k < g.size(); ++k)
                    for (int s = 0; s < 16; ++s)
                    {
                        const bool hi = c.veritat[k][(size_t) carril][(size_t) s] > 0, trobat = g[k][(size_t) carril][(size_t) s] > 0;
                        if (hi && trobat) ++encerts; else if (hi) ++falten; else if (trobat) ++sobren;
                    }
                comprova (falten <= encerts / 10 && sobren <= std::max (1, encerts / 10),
                          std::string (nomCarril (carril)) + ": " + std::to_string (encerts) + " bé, " + std::to_string (falten) + " falten, " + std::to_string (sobren) + " sobren");
            }
            int plats = 0;
            for (auto& x : g) for (int st = 0; st < 16; ++st) if (x[Plat][(size_t) st] > 0) ++plats;
            comprova (plats == 0, "1.51: el crash de remat no s'apunta (ni es confon amb el charles)");
            comprova (g[4][Charles][0] == 0, "1.51: on hi ha el crash, no s'hi posa charles");
        });

        prova ("1.34 Bateria a MIDI: el patró i el redoble de cada part", [=]
        {
            const auto c = bateria134::fes (22050.0, 96.0, { { { estrofa, estrofa, estrofa, redoble }, 8 },
                                                             { { tornadaA, tornadaB }, 8 } });
            const auto g = transcriuBateria (c.so.data(), c.so.size(), 22050.0, c.a);
            // l'estrofa de 8: estrofa ×3, redoble, estrofa ×3, redoble → el patró d'un compàs i el redoble al final
            const auto pa = patroDeLaPart (g, 0, 8);
            comprova (pa.compassos.size() == 1, "estrofa: patró d'un compàs");
            comprova (! pa.buit() && pa.compassos[0][Bombo][0] > 0 && pa.compassos[0][Bombo][10] > 0 && pa.compassos[0][Caixa][4] > 0
                      && pa.compassos[0][Caixa][12] > 0 && pa.compassos[0][Caixa][14] == 0, "estrofa: bombo a 1 i 3-i, caixa a 2 i 4");
            comprova (pa.teRedoble && pa.redoble[Caixa][15] > 0, "el redoble de l'últim compàs");
            const auto pb = patroDeLaPart (g, 8, 16);
            comprova (pb.compassos.size() == 2 && (pb.compassos[0][Bombo][14] > 0) != (pb.compassos[1][Bombo][14] > 0),
                      "tornada: patró de dos compassos (el segon amb un bombo més)");
            std::printf ("      %s\n      %s\n", textPatro (pa).c_str(), textPatro (pb).c_str());
            comprova (pb.copsPerCompas > pa.copsPerCompas - 1.0f, "densitat");
        });

        prova ("1.34 Bateria a la fitxa: es desa, es llegeix i surt al resum i a l'estil", [=]
        {
            const auto c = bateria134::fes (22050.0, 96.0, { { { estrofa, estrofa, estrofa, redoble }, 8 }, { { tornadaA, tornadaB }, 8 } });
            cancons::Fitxa f;
            f.fitxer = "x.mp3";
            f.meta.titol = "Prova";
            f.analitzada = true;
            f.estils = { "Rock" };
            f.seccions = c.a.seccions;
            f.seccions[0].nom = "Estrofa";
            f.seccions[1].nom = "Tornada";
            f.energia = c.a.energiaCompas;
            cancons::aplicaBateria (f, transcriuBateria (c.so.data(), c.so.size(), 22050.0, c.a));
            cancons::Biblioteca b;
            b.estils = { "Rock" };
            b.cancons.push_back (f);
            const auto l = cancons::llegeix (cancons::desa (b));
            comprova (l && l->cancons.size() == 1 && l->cancons[0].bateria == f.bateria, "la bateria es desa i es llegeix igual");
            const auto r = cancons::resum (f);
            comprova (r.find ("Bateria: Bombo x.........x.....") != std::string::npos, "el resum porta la bateria de cada part");
            const auto e = cancons::estadistiques (b, "Rock");
            comprova (e.ambBateria == 1 && e.bateria.count ("Tornada") && e.bateria.at ("Tornada")[0].first.find ("|") != std::string::npos,
                      "l'estil sap el groove de la tornada (de dos compassos)");
        });

        prova ("1.34 Bateria a MIDI: silenci i dades buides no peten", []
        {
            Analisi a;
            comprova (transcriuBateria (nullptr, 0, 22050.0, a).empty(), "sense anàlisi: res");
            const auto c = bateria134::fes (22050.0, 120.0, { { { Compas { "................", "................", "................", "................" } }, 4 } });
            const auto g = transcriuBateria (c.so.data(), c.so.size(), 22050.0, c.a);
            int cops = 0;
            for (auto& x : g) for (auto& carril : x) for (auto v : carril) if (v) ++cops;
            comprova (g.size() == 4 && cops == 0, "silenci: compassos buits");
            comprova (patroDeLaPart (g, 5, 3).buit(), "part al revés: buida");
        });
    }
}
