// 1.101: ajuntar la biblioteca d'un altre ordinador d'en Roger.
namespace
{
    void proves1101()
    {
        prova ("1.101 Ajuntar la biblioteca del portàtil", []
        {
            namespace cn = mibase::cancons;
            auto fitxa = [] (const std::string& cami, const std::string& grup, const std::string& titol, double durada)
            {
                cn::Fitxa f;
                f.fitxer = cami; f.meta.grup = grup; f.meta.titol = titol; f.durada = durada; f.analitzada = true;
                for (int k = 0; k <= 20; ++k) f.compassos.push_back (2.0 * k);
                mibase::lector::Seccio s; s.nom = "Estrofa"; s.compasIni = 0; s.compasFi = 20;
                f.seccions = { s };
                f.bpm = 120; f.to = 0;
                return f;
            };
            cn::Biblioteca aqui, alla;
            auto a = fitxa ("D:\\Música\\Coldplay\\Parachutes\\Yellow.mp3", "Coldplay", "Yellow", 266.0);
            a.seccionsCorregides = true;
            mibase::lector::Seccio s1; s1.nom = "Intro meva"; s1.compasIni = 0; s1.compasFi = 4;
            mibase::lector::Seccio s2; s2.nom = "Tornada meva"; s2.compasIni = 4; s2.compasFi = 20;
            a.seccions = { s1, s2 };
            auto b = fitxa ("D:\\Música\\Adele\\25\\Hello.mp3", "Adele", "Hello", 295.0);
            b.analitzadaEl = 100;
            aqui.cancons = { a, b };

            auto a2 = fitxa ("C:\\Users\\Roger\\Music\\Coldplay\\Parachutes\\Yellow.mp3", "Coldplay", "Yellow", 266.2);
            a2.estils = { "Pop" }; a2.tonCorregida = true; a2.to = 4;
            auto b2 = fitxa ("C:\\Users\\Roger\\Music\\Adele\\25\\Hello.mp3", "ADELE", "Hello!", 295.0);
            b2.bpmCorregit = true; b2.bpm = 79.0;
            auto c2 = fitxa ("C:\\Users\\Roger\\Music\\Coldplay\\Parachutes\\Trouble.mp3", "Coldplay", "Trouble", 270.0);
            auto d2 = fitxa ("E:\\Altres\\Cosa.mp3", "Algú", "Cosa", 100.0);
            auto e2 = fitxa ("[Alfredo] C:\\x.mp3", "Alfredo", "X", 100.0); e2.origen = "Alfredo";
            auto f2 = fitxa ("C:\\Users\\Roger\\Music\\Adele\\25\\Sense analitzar.mp3", "Adele", "Sense", 100.0); f2.analitzada = false;
            alla.cancons = { a2, b2, c2, d2, e2, f2 };

            const auto r = cn::ajunta (aqui, alla, [] (const std::string& c) { return c == "D:\\Música\\Coldplay\\Parachutes\\Trouble.mp3"; });
            comprova (r.iguals == 1 && r.dAlla == 1 && r.afegides == 1 && r.noTrobades == 1,
                      "una igual, una d'allà, una d'afegida i una que no hi és: " + std::to_string (r.iguals) + " " + std::to_string (r.dAlla) + " "
                      + std::to_string (r.afegides) + " " + std::to_string (r.noTrobades));
            comprova (aqui.cancons.size() == 3, "cap repetida, ni les importades ni les que no s'han analitzat");
            const auto* ya = aqui.busca ("D:\\Música\\Coldplay\\Parachutes\\Yellow.mp3");
            comprova (ya && ya->seccions.size() == 2 && ya->seccions[1].nom == "Tornada meva", "Yellow: es queden les parts corregides d'aquí");
            comprova (ya && ya->tonCorregida && ya->to == 4 && ya->estils.size() == 1 && ya->estils[0] == "Pop", "i hi entren la tonalitat corregida i l'estil d'allà");
            const auto* he = aqui.busca ("D:\\Música\\Adele\\25\\Hello.mp3");
            comprova (he && he->bpmCorregit && he->bpm == 79.0 && he->meta.grup == "Adele", "Hello: la d'allà (té el tempo corregit), amb el camí i les dades d'aquí");
            const auto* tr = aqui.busca ("D:\\Música\\Coldplay\\Parachutes\\Trouble.mp3");
            comprova (tr != nullptr, "Trouble: afegida amb el camí d'aquest ordinador");
            bool copiaHello = false, copiaTrouble = false;
            for (auto& [de, a3] : r.dadesACopiar)
            {
                copiaHello = copiaHello || (de == b2.fitxer && a3 == b.fitxer);
                copiaTrouble = copiaTrouble || (de == c2.fitxer && a3 == "D:\\Música\\Coldplay\\Parachutes\\Trouble.mp3");
            }
            comprova (copiaHello && copiaTrouble && r.dadesACopiar.size() == 2, "les dades que s'han de copiar");
            const auto r2 = cn::ajunta (aqui, alla, [] (const std::string& c) { return c == "D:\\Música\\Coldplay\\Parachutes\\Trouble.mp3"; });
            comprova (r2.afegides == 0 && aqui.cancons.size() == 3 && r2.dAlla == 0, "ajuntar-la dues vegades no repeteix res");
        });
    }
}
