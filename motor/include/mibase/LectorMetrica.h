#pragma once

#include "mibase/DadesCanco.h"

#include <string>

/** 1.99: el compàs de la cançó (4/4, 3/4, 6/8 o 12/8), a partir del que el Lector ha sentit a cada temps (on canvien els
    acords, on pica el baix) i, si n'hi ha, dels cops de la bateria (on cau el bombo i la caixa, i si els temps es
    divideixen en 2 o en 3). En Roger el pot canviar a la fitxa si s'equivoca. */
namespace mibase::lector
{
    struct Metrica
    {
        std::string nom = "4/4";
        bool ternari = false;      // els temps es divideixen en 3 (corxeres de tresets, 6/8, 12/8)
        float seguretat = 0.0f;    // 0..1
        int fase = -1;             // el primer u amb aquest compàs (si no és de 4)
        int fase2 = 0, fase3 = 0;  // el primer u si el compàs fos de 2 o de 3 temps
        // per al diagnòstic: com de bé hi encaixen 3 i 4 temps per compàs, i la proporció de cops ternaris
        double punts3 = 0.0, punts4 = 0.0, punts2 = 0.0, proporcioTernaria = 0.0;
    };

    Metrica detectaMetrica (const DadesCanco& d);

    /** El compàs a les dades: el detectat, si «forcat» és buit; si no, el que ha triat en Roger («4/4», «3/4», «6/8»...). */
    Metrica posaMetrica (DadesCanco& d, const std::string& forcat = {});
}
