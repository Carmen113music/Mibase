// 1.44: el baix diu la nota que ve d'abans i la fitxa d'estil (elements i preferències).
namespace
{
    void proves144()
    {
        using namespace mibase;

        prova ("1.44 Baix: la nota que s'allarga des del compàs d'abans es diu entre parèntesis", []
        {
            std::vector<lector::CompasBaix> b (2);
            for (int k = 0; k < 16; ++k) { b[0].nota[(size_t) k] = 33; b[1].nota[(size_t) k] = 33; }
            b[0].atac[0] = 1;   // el primer compàs comença tocant; el segon, no (la nota ve d'abans)
            b[1].atac[8] = 1;
            const std::vector<int> arrels (4, 9);   // A
            const auto p = lector::patroBaix (b, arrels, 1, 2);
            comprova (p.rfind ("(R)", 0) == 0, "comença amb (R): " + p);
            comprova (lector::patroBaix (b, arrels, 0, 1).rfind ("R -", 0) == 0, "si toca, R sense parèntesis");
        });

        prova ("1.44 Fitxa d'estil: elements, preferències i canvi de nom", []
        {
            cancons::Biblioteca b;
            b.estils = { "Indie" };
            for (int i = 0; i < 3; ++i)
            {
                cancons::Fitxa f;
                f.fitxer = "C:/M/G/D/0" + std::to_string (i) + ".mp3";
                f.estils = { "Indie" };
                f.analitzada = true;
                f.revisada = true;
                f.bpm = 120 + i;
                f.to = 9; f.menor = true;
                lector::Seccio e; e.nom = "Estrofa"; e.compasIni = 0; e.compasFi = 8; e.graus = { "i", "VI", "III", "VII" };
                lector::Seccio t; t.nom = "Tornada"; t.compasIni = 8; t.compasFi = 16; t.graus = { "VI", "VII", "i" };
                f.seccions = { e, t };
                b.cancons.push_back (f);
            }
            auto el = cancons::elementsEstil (b, "Indie");
            auto busca = [&] (const std::string& cat, const std::string& part) -> const cancons::ElementEstil*
            {
                for (auto& x : el) if (x.categoria == cat && x.part == part) return &x;
                return nullptr;
            };
            comprova (busca ("Tempo", "") && busca ("Tempo", "")->text == "120\xE2\x80\x93" "129" && std::abs (busca ("Tempo", "")->pes - 3.0) < 1e-9, "tempo: 120–129, pes 3");
            comprova (busca ("Tonalitat", "") && busca ("Tonalitat", "")->text == "A menor", "tonalitat: A menor");
            comprova (busca ("Estructura", "") && busca ("Estructura", "")->text.find ("Estrofa") != std::string::npos, "estructura");
            comprova (busca ("Llargada", "Tornada") && busca ("Llargada", "Tornada")->text == "8", "la tornada fa 8 compassos");
            const auto* pr = busca ("Progressi\xC3\xB3", "Tornada");
            comprova (pr && pr->text == "VI VII i" && pr->preferencia == 0 && pr->marcable, "progressió de la tornada, sense marca");
            if (! pr) return;
            const auto clau = pr->clau;
            cancons::marcaPreferencia (b, "Indie", clau, 1);
            el = cancons::elementsEstil (b, "Indie");
            comprova (busca ("Progressi\xC3\xB3", "Tornada")->preferencia == 1, "m'agrada");
            cancons::marcaPreferencia (b, "Indie", busca ("Tempo", "")->clau, -1);
            const auto l = cancons::llegeix (cancons::desa (b));
            comprova (l && l->preferencies.at ("Indie").at (clau) == 1 && l->preferencies.at ("Indie").size() == 2, "es desa i es llegeix");
            cancons::reanomenaEstil (b, "Indie", "Indie-rock");
            comprova (b.estils[0] == "Indie-rock" && b.cancons[0].estils[0] == "Indie-rock" && b.preferencies.count ("Indie-rock") && ! b.preferencies.count ("Indie"),
                      "canviar el nom de l'estil s'emporta les preferències");
            cancons::marcaPreferencia (b, "Indie-rock", clau, 0);
            cancons::marcaPreferencia (b, "Indie-rock", busca ("Tempo", "")->clau, 0);
            comprova (b.preferencies.empty(), "treure les marques");
        });
    }
}
