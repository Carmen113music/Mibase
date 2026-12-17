#pragma once

#include "mibase/LectorCancons.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

/** 1.34: la bateria a MIDI. A partir de la pista de bateria separada (Demucs) i dels temps que ha trobat el Lector,
    diu quins cops hi ha a cada setzena de cada compàs: bombo, caixa, charles i plats (crash i ride junts).
    Després en treu el patró de cada part (1 o 2 compassos, el que més es repeteix) i, si l'últim compàs és diferent,
    el redoble. No són les notes exactes (ni les notes fantasma, ni els toms): és l'esquelet del groove. */
namespace mibase::lector
{
    enum Carril { Bombo = 0, Caixa, Charles, Plat, Toms, numCarrils };   // 1.52: toms (al final: les fitxes d'abans en tenen 4)
    /** Les notes General MIDI de cada carril (bombo 36, caixa 38, charles tancat 42, crash 49). */
    constexpr int notaGM[numCarrils] = { 36, 38, 42, 49, 47 };
    const char* nomCarril (int c);

    using Graella = std::array<std::array<uint8_t, 16>, numCarrils>;   // velocitat (0 = res) per carril i setzena

    /** Un compàs per cada compàs de l'anàlisi. «bat» és la bateria sola, en mono, a «fs» Hz (22 050 va bé). */
    std::vector<Graella> transcriuBateria (const float* bat, size_t n, double fs, const Analisi& a);

    struct PatroBateria
    {
        std::vector<Graella> compassos;   // 1 o 2
        bool teRedoble = false;
        Graella redoble {};               // l'últim compàs de la part, si és diferent
        float copsPerCompas = 0.0f;       // densitat
        int caselles = 16;                // 1.108: caselles de cada compàs (16 setzenes de 4/4; 12 tresets de 12/8; 6 de 6/8...)
        bool buit() const { return compassos.empty(); }
    };
    /** El patró d'una part [ini, fi) en compassos. */
    PatroBateria patroDeLaPart (const std::vector<Graella>& g, int ini, int fi, int caselles = 16);
    /** «Bombo  x...x...  Caixa  ....x...» (per al resum de text). */
    std::string textPatro (const PatroBateria& p);
}
