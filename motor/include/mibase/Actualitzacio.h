#pragma once

#include <optional>
#include <string>

/** 1.98: l'actualització automàtica. Mibase mira a GitHub si hi ha una versió nova (la «Release» més recent) i, si
    en Roger diu que sí, en baixa l'instal·lador i l'obre. Aquí només hi ha el que no necessita xarxa (per poder-ho
    provar): comparar versions, llegir la resposta de GitHub i la contrasenya de les baixades. La xarxa la fa l'aplicació. */
namespace mibase::actualitzacio
{
    /** L'adreça de l'API de GitHub amb la Release més recent de Mibase. */
    std::string urlUltimaVersio();
    /** La pàgina web de les versions (per obrir-la al navegador). */
    std::string paginaVersions();

    /** «v1.98.0» o «1.98.0» → 1, 98, 0. false si no ho és. */
    bool llegeixVersio (const std::string& text, int& a, int& b, int& c);
    /** La versió «nova» és més recent que l'«actual» (si alguna no s'entén, no). */
    bool esMesNova (const std::string& nova, const std::string& actual);

    struct Versio
    {
        std::string versio;          // «1.98.0»
        std::string urlInstalador;   // l'instal·lador de Windows (.exe)
        std::string notes;           // el que hi ha de nou (sense marques de format)
    };
    /** La resposta de GitHub (JSON de releases/latest). std::nullopt si no s'entén o no té instal·lador. */
    std::optional<Versio> llegeixVersioGitHub (const std::string& json);

    /** La contrasenya de les baixades (els instal·ladors hi van xifrats). */
    bool contrasenyaCorrecta (const std::string& c);
    /** Treu les marques de format (**negreta**, `codi`) d'un text de Markdown. */
    std::string senseMarques (const std::string& t);
}
