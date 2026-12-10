// 1.74: l'últim acord d'una part i el primer de la següent.
namespace
{
    void proves174()
    {
        using namespace mibase;
        using namespace mibase::lector;
        prova ("1.74 Creador: les parts no s'enganxen pel mateix acord", []
        {
            cancons::Biblioteca b;
            int iguals = 0, vores = 0;
            for (int seed = 0; seed < 40; ++seed)
            {
                creador::Peticio p;
                std::mt19937 atzar ((unsigned) seed);
                const auto r = creador::proposa (b, p, atzar);
                for (size_t k = 1; k < r.parts.size(); ++k)
                {
                    if (r.parts[k].nom == r.parts[k - 1].nom || r.parts[k].graus.empty() || r.parts[k - 1].graus.empty()) continue;
                    ++vores;
                    iguals += r.parts[k - 1].graus.back() == r.parts[k].graus.front();
                }
            }
            comprova (vores > 0 && iguals * 100 <= vores * 15, "poques vegades (" + std::to_string (iguals) + " de " + std::to_string (vores) + ")");
        });

        prova ("1.74 Lector: l'acord que ve de la part d'abans no és el primer de la següent", []
        {
            Analisi a = baix135::graella (120.0, 8, 0.0);
            a.to = 0; a.menor = false; a.correcte = true;
            auto acord = [] (int arrel, double compas, double durada) { Acord x; x.arrel = arrel; x.compas = compas; x.durada = durada; return x; };
            a.acords = { acord (0, 0, 2), acord (7, 2, 2.5), acord (5, 4.5, 1.5), acord (9, 6, 2) };   // el G s'allarga mig compàs dins la tornada
            a.acords[3].menor = true;
            Seccio e; e.nom = "Estrofa"; e.compasIni = 0; e.compasFi = 4; e.lletra = 'A';
            Seccio t; t.nom = "Tornada"; t.compasIni = 4; t.compasFi = 8; t.lletra = 'B';
            a.seccions = { e, t };
            calculaGrausSeccions (a);
            comprova (! a.seccions[1].graus.empty() && a.seccions[1].graus.front() == "IV", "la tornada comença amb IV (no amb el V que ve de l'estrofa)");
            comprova (a.seccions[0].graus.back() == "V", "el V és de l'estrofa");
            // si l'acord de la part d'abans s'hi queda més d'un compàs, sí que hi compta
            a.acords = { acord (0, 0, 2), acord (7, 2, 4), acord (5, 6, 2) };
            calculaGrausSeccions (a);
            comprova (a.seccions[1].graus.front() == "V", "aguantat dos compassos dins la tornada: V és el primer");
        });
    }
}
