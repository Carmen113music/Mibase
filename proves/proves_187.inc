// 1.87: l'editor d'estructura (parts i banderetes de l'u).
namespace
{
    void proves187()
    {
        using namespace mibase;
        prova ("1.87 Estructura: esborrar, crear, moure i canviar el nom de les parts", []
        {
            estructura::Parts s;
            auto part = [] (const char* n, char l, int a, int b) { lector::Seccio x; x.nom = n; x.lletra = l; x.compasIni = a; x.compasFi = b; return x; };
            s = { part ("Intro", 'A', 0, 4), part ("Estrofa", 'B', 4, 12), part ("Tornada", 'C', 12, 20), part ("Final", 'D', 20, 24) };
            estructura::esborra (s, 2);
            comprova (s.size() == 3 && s[1].nom == "Estrofa" && s[1].compasFi == 20, "esborrar: la d'abans s'allarga");
            estructura::esborra (s, 0);
            comprova (s.size() == 2 && s[0].nom == "Estrofa" && s[0].compasIni == 0, "esborrar la primera: la de després comença abans");
            const int i = estructura::crea (s, 8, 16, "Tornada");
            comprova (i == 1 && s.size() == 4 && s[0].compasFi == 8 && s[1].nom == "Tornada" && s[2].nom == "Estrofa" && s[2].compasIni == 16 && s[2].lletra == s[0].lletra,
                      "crear al mig: es parteix la de sota (amb la mateixa lletra)");
            estructura::mouLimit (s, 0, 6);
            comprova (s[0].compasFi == 6 && s[1].compasIni == 6, "moure un límit");
            estructura::mouLimit (s, 0, 30);
            comprova (s[0].compasFi == s[1].compasFi - 1, "un límit no es menja la part del costat");
            estructura::reanomena (s, 2, "Tornada");
            comprova (s[2].lletra == s[1].lletra, "reanomenar: la lletra de les que es diuen igual");
            comprova (estructura::partDe (s, 0) == 0 && estructura::partDe (s, 100) == -1, "la part d'un compàs");
        });

        prova ("1.87 Estructura: la bandereta de l'u refà els compassos de tota la cançó", []
        {
            lector::DadesCanco d;
            d.escoltat.bpm = 120.0;
            for (int k = 0; k <= 64; ++k) d.escoltat.temps.push_back (1.0 + 0.5 * k);   // un temps cada 0,5 s
            d.escoltat.perTemps.assign (64, {});
            d.escoltat.fase = 0;   // l'u trobat: als temps 0, 4, 8... (1,0 s, 3,0 s...)
            const auto c0 = estructura::compassosDe (d, 0, {});
            comprova (c0.size() >= 16 && std::abs (c0[0] - 1.0) < 1e-9 && std::abs (c0[1] - 3.0) < 1e-9, "sense banderetes: l'u d'abans");
            // en Roger sent l'u a 11,5 s (el temps 21): tota la cançó es mou un temps
            int des = 0;
            std::vector<lector::AjustU> aj;
            estructura::deBanderetes (d, { 11.5 }, des, aj);
            const auto c1 = estructura::compassosDe (d, des, aj);
            bool hiEs = false, abans = false;
            for (double x : c1) { hiEs = hiEs || std::abs (x - 11.5) < 1e-6; abans = abans || std::abs (x - 1.5) < 1e-6; }
            auto senseAncores = [] (const std::vector<lector::AjustU>& v) { int n = 0; for (auto& a : v) n += a.cap < 0.0; return n; };
            comprova (des == 1 && senseAncores (aj) == 0 && hiEs && abans, "una bandereta: l'u es mou cap endavant i cap enrere");
            // una segona bandereta que no cau en un u (a 21,0 s): a partir d'aquí es mou
            estructura::deBanderetes (d, { 11.5, 21.0 }, des, aj);
            const auto c2 = estructura::compassosDe (d, des, aj);
            bool primera = false, segona = false;
            for (double x : c2) { primera = primera || std::abs (x - 11.5) < 1e-6; segona = segona || std::abs (x - 21.0) < 1e-6; }
            comprova (senseAncores (aj) == 1 && primera && segona, "dues banderetes: totes dues cauen en un u");
            // reubicar les parts pel temps
            estructura::Parts s;
            lector::Seccio x; x.nom = "Estrofa"; x.compasIni = 0; x.compasFi = 5;
            s.push_back (x);
            const auto r = estructura::reubica (s, c0, c1);
            comprova (r.size() == 1 && r[0].compasFi - r[0].compasIni >= 4, "les parts segueixen pel temps");
        });
    }
}
