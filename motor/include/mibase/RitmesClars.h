#pragma once
#include "mibase/DadesCanco.h"
#include <map>
#include <string>
#include <utility>
#include <vector>

/** 1.135: el ritme d'una part només quan es veu clar que el fa un sol instrument (idea d'en Roger). No es fa cap mitjana de
    compassos diferents: s'agafa el ritme que es repeteix igual. Si no és clar, no n'hi ha.
    Amb el separador de 6 instruments se sap quin sona (la guitarra, el piano o la resta). Amb el de 4 (la targeta gràfica)
    tot és a «altres»: s'hi busca que els cops siguin nets, que es repeteixin i que tots tinguin el mateix registre. */
namespace mibase::lector
{
    constexpr int versioRitmesClars = 1;   // si canvia la manera de mirar-ho, les cançons es tornen a revisar
    struct RitmeClar
    {
        EstadistiquesAcomp e;    // només dels compassos que fan aquest ritme, i només els seus cops
        char instrument = '?';   // 'g' guitarra · 'p' piano · '?' un de sol, però no se sap quin (separador de 4)
    };
    std::map<std::string, RitmeClar> ritmesClars (const DadesCanco& d, const Reconstruccio& r,
                                                  const std::vector<std::pair<std::string, std::pair<int, int>>>& seccions);
}
