// 1.50: corregir acords, completar etiquetes, importar i exportar biblioteques i estils.
namespace
{
    void proves150()
    {
        using namespace mibase;
        auto fitxa = [] (const std::string& cami, std::vector<std::string> etiq, std::string estil)
        {
            cancons::Fitxa f;
            f.fitxer = cami; f.analitzada = true; f.bpm = 120; f.to = 0; f.menor = false;
            f.etiquetes = std::move (etiq); f.estils = { estil };
            lector::Seccio a; a.nom = "Estrofa"; a.compasIni = 0; a.compasFi = 4;
            lector::Seccio b; b.nom = "Tornada"; b.compasIni = 4; b.compasFi = 8;
            lector::Seccio c = a; c.compasIni = 8; c.compasFi = 12;
            f.seccions = { a, b, c };
            for (int k = 0; k < 12; ++k) f.acords.push_back ({ (double) k, 1.0, k % 2 == 0 ? 0 : 7, false, 0.5f, -1 });   // C G C G...
            cancons::recalculaProgressions (f);
            return f;
        };

        prova ("1.50 Corregir un acord a mà (a totes les vegades de la part)", [&]
        {
            auto f = fitxa ("C:/a.mp3", {}, "Pop");
            const auto vell = cancons::nomAcord (f, f.acords[1]);
            const int n = cancons::corregeixAcord (f, "Estrofa", vell, 9, true);   // G → Am
            comprova (n == 4, "les dues estrofes (2 + 2 acords G): " + std::to_string (n));
            comprova (f.acords[1].arrel == 9 && f.acords[1].menor && f.acords[9].arrel == 9, "a les dues vegades");
            comprova (f.acords[5].arrel == 7, "la tornada no es toca");
            comprova (f.acordsCorregits, "queda marcada");
            lector::Analisi a; a.correcte = true; a.bpm = 120; a.energiaCompas.assign (12, 0.5f);
            a.acords.push_back ({});
            cancons::aplicaAnalisi (f, a);
            comprova (f.acords.size() == 12 && f.acords[1].arrel == 9, "tornar a analitzar no la desfà");
            cancons::Biblioteca b; b.cancons.push_back (f);
            auto r = cancons::llegeix (cancons::desa (b));
            comprova (r && r->cancons[0].acordsCorregits, "es desa");
        });

        prova ("1.50 Completar etiquetes (sense accents ni majúscules, les més fetes servir primer)", [&]
        {
            cancons::Biblioteca b;
            b.cancons.push_back (fitxa ("1", { "canyera", "\xC3\xADntima" }, "Pop"));
            b.cancons.push_back (fitxa ("2", { "canyera", "cantable" }, "Pop"));
            b.cancons.push_back (fitxa ("3", { "canyera", "cantable", "corejable" }, "Pop"));
            auto r = cancons::completaEtiqueta (b, "#Ca");
            comprova (r.size() == 2 && r[0] == "canyera" && r[1] == "cantable", "#Ca → canyera, cantable");
            comprova (cancons::completaEtiqueta (b, "inti").size() == 1, "inti → íntima");
            comprova (cancons::completaEtiqueta (b, "ca", { "#canyera" }).size() == 1, "no proposa les que ja hi són");
        });

        prova ("1.50 Importar la biblioteca d'un altre i exportar un estil", [&]
        {
            cancons::Biblioteca meva, alfredo;
            meva.estils = { "Pop" };
            meva.cancons.push_back (fitxa ("C:/M/a.mp3", {}, "Pop"));
            alfredo.estils = { "Pop", "Punk" };
            alfredo.cancons.push_back (fitxa ("C:/M/a.mp3", {}, "Punk"));   // el mateix camí que una meva!
            alfredo.cancons.push_back (fitxa ("C:/M/b.mp3", {}, "Punk"));
            auto noAnalitzada = fitxa ("C:/M/c.mp3", {}, "Punk"); noAnalitzada.analitzada = false;
            alfredo.cancons.push_back (noAnalitzada);
            auto deJaume = fitxa ("[Jaume] D:/x.mp3", {}, "Punk"); deJaume.origen = "Jaume";
            alfredo.cancons.push_back (deJaume);
            comprova (cancons::importa (meva, alfredo, "Alfredo") == 3, "3 analitzades");
            comprova (meva.cancons.size() == 4 && meva.busca ("C:/M/a.mp3")->estils[0] == "Pop", "la meva no es trepitja");
            comprova (meva.busca ("[Alfredo] C:/M/a.mp3") != nullptr && meva.busca ("[Jaume] D:/x.mp3")->origen == "Jaume", "claus amb l'origen");
            comprova (std::find (meva.estils.begin(), meva.estils.end(), "Punk") != meva.estils.end(), "l'estil nou");
            comprova (cancons::importa (meva, alfredo, "Alfredo") == 3 && meva.cancons.size() == 4, "tornar-la a importar l'actualitza");
            comprova (cancons::origens (meva).at ("Alfredo") == 2, "orígens");
            comprova (cancons::estadistiques (meva, "Punk").analitzades == 3, "compten a l'estil");
            auto r = cancons::llegeix (cancons::desa (meva));
            comprova (r && r->busca ("[Alfredo] C:/M/b.mp3") && r->busca ("[Alfredo] C:/M/b.mp3")->origen == "Alfredo", "l'origen es desa");
            auto punk = cancons::nomesEstil (meva, "Punk");
            comprova (punk.cancons.size() == 3 && punk.estils.size() == 1, "exportar l'estil Punk");
            comprova (cancons::treuOrigen (meva, "Alfredo") == 2 && meva.cancons.size() == 2, "treure les de l'Alfredo");
        });
    }
}
