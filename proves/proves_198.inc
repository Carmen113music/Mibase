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
    }
}
