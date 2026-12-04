#pragma once

#include "mibase/BibliotecaCancons.h"

#include <string>
#include <utility>
#include <vector>

/** 1.61: suggeriments d'internet per al Lector. Aquí només hi ha el que no necessita xarxa (per poder-ho provar): les
    adreces que s'han de demanar, llegir les respostes de MusicBrainz (gèneres d'un disc) i de Last.fm (etiquetes d'una
    cançó) i traduir aquestes etiquetes a les d'en Roger. La xarxa la fa l'aplicació. */
namespace mibase::internet
{
    /** «Mibase/1.61 ( https://github.com/Carmen113music/Mibase )»: MusicBrainz demana que el programa s'identifiqui. */
    std::string agentUsuari (const std::string& versio);

    std::string codificaUrl (const std::string& text);
    /** Cerca d'un disc (release group) a MusicBrainz. */
    std::string urlCercaDisc (const std::string& grup, const std::string& disc);
    /** Els gèneres i les etiquetes d'un disc concret. */
    std::string urlGeneresDisc (const std::string& id);
    /** Cerca d'un grup (si el disc no hi és). */
    std::string urlCercaGrup (const std::string& grup);
    /** Cerca d'una cançó (recording) a MusicBrainz, i les seves etiquetes. */
    std::string urlCercaCanco (const std::string& grup, const std::string& titol);
    std::string urlEtiquetesCanco (const std::string& id);
    /** Les etiquetes d'una cançó a Last.fm. */
    std::string urlEtiquetesLastfm (const std::string& grup, const std::string& titol, const std::string& clau);

    /** De la resposta de la cerca: l'identificador del disc més semblant (buit si no n'hi ha cap de prou bo). */
    std::string idDelDisc (const std::string& json);
    /** Els gèneres (o, si no n'hi ha, les etiquetes) d'una resposta de MusicBrainz, els més votats primer. */
    std::vector<std::string> generes (const std::string& json);
    /** De la cerca de cançons: l'identificador de la més semblant (buit si cap). */
    std::string idDeLaCanco (const std::string& json);
    /** Les etiquetes i gèneres d'una cançó a MusicBrainz (en minúscules) amb els seus vots. */
    std::vector<std::pair<std::string, int>> etiquetesMusicBrainz (const std::string& json);
    /** Les etiquetes d'una cançó a Last.fm amb el seu pes (0..100), les més posades primer. */
    std::vector<std::pair<std::string, int>> etiquetesLastfm (const std::string& json);

    /** La taula d'equivalències (text: una línia per etiqueta, «energetic = canyera»). */
    std::vector<std::pair<std::string, std::string>> taula (const std::string& text);
    /** La taula de partida (en anglès, que és com hi ha les etiquetes a Last.fm). */
    std::string taulaPerDefecte();
    /** Les etiquetes d'en Roger que corresponen a les de Last.fm (les que tenen prou pes), sense repetir. */
    std::vector<std::string> tradueix (const std::vector<std::pair<std::string, int>>& lastfm,
                                       const std::vector<std::pair<std::string, std::string>>& taula, int pesMinim = 15);
    /** L'estil de la biblioteca que es diu igual que un gènere (el més votat primer); si no, el primer gènere amb majúscula. */
    std::string estilSuggerit (const std::vector<std::string>& generes, const std::vector<std::string>& estils);
}
