// 1.54: la graella de compassos a partir de la bateria.
namespace
{
    void proves154()
    {
        using namespace mibase;
        using namespace mibase::lector;

        prova ("1.54 Graella des de la bateria: un ritme que accelera i comença a mig compàs", []
        {
            // activacions sintètiques: 100 trames/s; tempo de 100 a 120 bpm; bombo a l'1 i al 3, caixa al 2 i al 4, charles a corxeres;
            // la cançó comença al tercer temps d'un compàs
            std::vector<Activacio> a (16000, Activacio {});
            std::vector<double> veritat;
            double t = 1.0;
            int k = 2;   // el primer temps és el 3r del compàs
            while (t < 158.0)
            {
                veritat.push_back (t);
                const double bpm = 100.0 + 20.0 * t / 160.0;
                const int f = (int) std::lround (t * 100.0);
                auto cop = [&] (int c, int fr, float v) { for (int d = -1; d <= 1; ++d) if (fr + d >= 0 && fr + d < 16000) a[(size_t) (fr + d)][(size_t) c] = std::max (a[(size_t) (fr + d)][(size_t) c], v * (d == 0 ? 1.0f : 0.4f)); };
                if (k % 2 == 0) cop (XBombo, f, 0.9f); else cop (XCaixa, f, 0.9f);
                cop (XCharles, f, 0.6f);
                cop (XCharles, (int) std::lround ((t + 30.0 / bpm) * 100.0), 0.5f);
                t += 60.0 / bpm;
                k = (k + 1) % 4;
            }
            const auto g = graellaDeLaBateria (a);
            comprova (g.has_value(), "hi ha graella");
            if (! g) return;
            // cada temps de la veritat té un temps de la graella a menys de 30 ms
            int be = 0;
            for (double v : veritat)
            {
                double d = 1e9;
                for (double x : g->temps) d = std::min (d, std::abs (x - v));
                be += d < 0.03;
            }
            comprova (be >= (int) veritat.size() * 95 / 100, "els temps segueixen l'acceleració: " + std::to_string (be) + "/" + std::to_string (veritat.size()));
            // els compassos comencen al bombo de l'1 (el temps 3 de la veritat és l'índex 2)
            const double primer = g->temps[(size_t) g->fase];
            comprova (std::abs (primer - veritat[2]) < 0.03 || std::abs (primer - veritat[6]) < 0.03 || primer < veritat[2],
                      "el compàs comença a l'1");
            int bons = 0, total = 0;
            for (size_t i = (size_t) g->fase; i + 1 < g->temps.size(); i += 4, ++total)
            {
                const int fr = (int) std::lround (g->temps[i] * 100.0), fr2 = (int) std::lround (g->temps[i + 1] * 100.0);
                if (fr < 16000 && fr2 < 16000) bons += a[(size_t) fr][XBombo] > 0.5f && a[(size_t) fr2][XCaixa] > 0.5f;
            }
            comprova (bons >= total * 9 / 10, "bombo a l'1 i caixa al 2: " + std::to_string (bons) + "/" + std::to_string (total));
            std::vector<Activacio> poca (5000, Activacio {});
            comprova (! graellaDeLaBateria (poca).has_value(), "sense bateria, cap graella (es fa servir la del Lector)");
        });

        prova ("1.54 Les parts corregides a mà es reubiquen pel temps", []
        {
            cancons::Fitxa f;
            f.analitzada = true; f.seccionsCorregides = true;
            for (int k = 0; k <= 20; ++k) f.compassos.push_back (1.0 + 2.0 * k);   // compassos de 2 s
            lector::Seccio s1; s1.nom = "Estrofa"; s1.compasIni = 0; s1.compasFi = 10;
            lector::Seccio s2; s2.nom = "Tornada"; s2.compasIni = 10; s2.compasFi = 20;
            f.seccions = { s1, s2 };
            lector::Analisi a; a.correcte = true; a.bpm = 96; a.iniciCompas = 0.0;
            for (int i = 0; i <= 84; ++i) a.temps.push_back (0.5 * i);   // ara compassos de 2 s que comencen a 0
            a.energiaCompas.assign (20, 0.5f);
            cancons::aplicaAnalisi (f, a);
            comprova (f.seccions.size() == 2 && f.seccions[1].nom == "Tornada", "les parts hi són");
            if (f.seccions.size() == 2)
                comprova (std::abs (cancons::segonsCompas (f, f.seccions[1].compasIni) - 21.0) <= 1.0, "la tornada continua a prop dels 21 s");
        });
    }
}
