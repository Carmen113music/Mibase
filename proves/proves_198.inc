// 1.98: l'actualització automàtica (sense xarxa: versions, la resposta de GitHub i la contrasenya).
namespace
{
    void proves198()
    {
        using namespace mibase::actualitzacio;

        prova ("1.98 Actualització: versions", []
        {
            int a, b, c;
            comprova (llegeixVersio ("v1.98.0", a, b, c) && a == 1 && b == 98 && c == 0, "«v1.98.0»");
            comprova (llegeixVersio ("1.97.1", a, b, c) && c == 1 && llegeixVersio ("2.0", a, b, c) && a == 2 && c == 0, "sense «v» i amb dos números");
            comprova (! llegeixVersio ("hola", a, b, c) && ! llegeixVersio ("", a, b, c), "el que no és una versió");
            comprova (esMesNova ("v1.98.0", "1.97.1") && esMesNova ("1.97.2", "1.97.1") && esMesNova ("2.0.0", "1.99.9"), "més nova");
            comprova (! esMesNova ("1.97.1", "1.97.1") && ! esMesNova ("1.9.0", "1.10.0") && ! esMesNova ("x", "1.0.0"), "igual, més vella (1.9 < 1.10) o que no s'entén");
        });

        prova ("1.98 Actualització: la resposta de GitHub i la contrasenya", []
        {
            const std::string json = R"({"tag_name":"v1.98.0","body":"- **1.98.0** — **Actualització automàtica**. `Mibase` s'actualitza sol.",
                "assets":[{"name":"Mibase-1.98.0-mac.dmg","browser_download_url":"https://x/mac.dmg"},
                          {"name":"Mibase-instalador-1.98.0.exe","browser_download_url":"https://x/inst.exe"}]})";
            const auto v = llegeixVersioGitHub (json);
            comprova (v && v->versio == "1.98.0" && v->urlInstalador == "https://x/inst.exe", "la versió i l'instal·lador de Windows");
            comprova (v && v->notes.find ("**") == std::string::npos && v->notes.find ("Actualització automàtica") != std::string::npos, "les notes, sense marques");
            comprova (! llegeixVersioGitHub (R"({"tag_name":"v1.98.0","assets":[]})") && ! llegeixVersioGitHub ("no és json")
                      && ! llegeixVersioGitHub (R"({"message":"Not Found"})"), "sense instal·lador o sense resposta, res");
            comprova (contrasenyaCorrecta ("113") && ! contrasenyaCorrecta ("114") && ! contrasenyaCorrecta (""), "la contrasenya");
        });
    
        prova ("1.98.1 Les parts corregides no es perden si es tanca a mig tornar a analitzar", []
        {
            namespace cn = mibase::cancons;
            cn::Biblioteca b;
            cn::Fitxa f; f.fitxer = "C:/m/a.mp3"; f.analitzada = true; f.seccionsCorregides = true; f.durada = 40; f.bpm = 120; f.bpmCorregit = true;
            for (int k = 0; k <= 20; ++k) f.compassos.push_back (2.0 * k);
            mibase::lector::Seccio s1; s1.nom = "Intro meva"; s1.compasIni = 0; s1.compasFi = 4;
            mibase::lector::Seccio s2; s2.nom = "Tornada meva"; s2.compasIni = 4; s2.compasFi = 20;
            f.seccions = { s1, s2 };
            f.analitzada = false;   // a la cua per tornar-la a analitzar
            b.cancons.push_back (f);
            auto l = cn::llegeix (cn::desa (b));
            comprova (l && l->cancons.size() == 1 && l->cancons[0].seccions.size() == 2 && l->cancons[0].seccionsCorregides
                      && l->cancons[0].bpmCorregit && l->cancons[0].compassos.size() == 21, "es desen encara que estigui a la cua");
            if (! l || l->cancons.empty()) return;
            mibase::lector::Analisi a; a.correcte = true; a.bpm = 60;
            for (int i = 0; i <= 80; ++i) a.temps.push_back (0.5 * i);
            a.energiaCompas.assign (20, 0.5f);
            cn::aplicaAnalisi (l->cancons[0], a);
            comprova (l->cancons[0].seccions.size() == 2 && l->cancons[0].seccions[1].nom == "Tornada meva" && l->cancons[0].bpm == 120,
                      "i en tornar a analitzar es mantenen");
        });

        prova ("1.98.1 Recuperar les parts corregides d'una còpia", []
        {
            namespace cn = mibase::cancons;
            cn::Biblioteca copia, ara;
            cn::Fitxa f; f.fitxer = "C:/m/a.mp3"; f.analitzada = true; f.seccionsCorregides = true; f.durada = 42;
            for (int k = 0; k <= 20; ++k) f.compassos.push_back (2.0 * k);
            mibase::lector::Seccio s1; s1.nom = "Intro meva"; s1.compasIni = 0; s1.compasFi = 4;
            mibase::lector::Seccio s2; s2.nom = "Tornada meva"; s2.compasIni = 4; s2.compasFi = 20;
            f.seccions = { s1, s2 };
            copia.cancons.push_back (f);
            cn::Fitxa g = f; g.seccionsCorregides = false; g.compassos.clear();
            for (int k = 0; k <= 20; ++k) g.compassos.push_back (2.0 + 2.0 * k);   // graella nova, 2 s més tard
            mibase::lector::Seccio aut; aut.nom = "Estrofa"; aut.compasIni = 0; aut.compasFi = 20;
            g.seccions = { aut };
            cn::Fitxa h = g; h.fitxer = "C:/m/b.mp3";   // una que no és a la còpia
            ara.cancons = { g, h };
            comprova (cn::recuperaCorreccions (ara, copia, true) == 1 && ara.cancons[0].seccions.size() == 1, "compta sense tocar");
            comprova (cn::recuperaCorreccions (ara, copia) == 1, "una cançó recuperada");
            comprova (ara.cancons[0].seccions.size() == 2 && ara.cancons[0].seccionsCorregides && ara.cancons[0].seccions[1].nom == "Tornada meva",
                      "les parts corregides tornen");
            comprova (ara.cancons[0].seccions.size() == 2 && ara.cancons[0].seccions[1].compasIni == 3, "reubicades pel temps (8 s = compàs 3 ara)");
            comprova (ara.cancons[1].seccions.size() == 1 && ! ara.cancons[1].seccionsCorregides, "la resta no es toca");
            comprova (cn::recuperaCorreccions (ara, copia) == 0, "si ja hi són, no es repeteix");
        });
}
}
