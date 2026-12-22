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
    enum Carril { Bombo = 0, Caixa, Charles, Plat, Toms, Tom2, Tom3, numCarrils };   // 1.52: toms (al final: les fitxes d'abans en tenen 4)
    // 1.124: tres toms (Toms és el tom 1, l'agut; Tom2 el greu; Tom3 el de terra). La xarxa i les dades de l'àudio en
    // fan servir només cinc (un sol tom): els altres dos els posa en Roger a mà.
    inline constexpr int numCarrilsXarxa = 5;
    /** Les notes General MIDI de cada carril (bombo 36, caixa 38, charles tancat 42, crash 49). */
    constexpr int notaGM[numCarrils] = { 36, 38, 42, 49, 47, 45, 43 };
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
    /** 1.122: el que s'ha corregit a mà al patró d'una part (abans → despres: cops canviats de carril, esborrats o
        afegits, sense moure'ls de temps), aplicat als compassos de la cançó [ini, fi). A cada setzena: si s'han tret cops
        d'uns carrils i se n'han posat en uns altres, és un canvi de carril (només als compassos on hi havia el cop); si
        només se n'han tret, s'esborren; si només se n'han posat, s'afegeixen. Els compassos parells i senars segueixen
        el compàs del patró que els toca (si en té dos). El redoble (si «ambRedoble» i la part en té) passa a ser el nou.
        Torna els compassos que han canviat. */
    std::vector<int> corregeixPart (std::vector<Graella>& g, int ini, int fi, const PatroBateria& abans, const PatroBateria& despres,
                                    bool ambRedoble = true);
    /** 1.124: un canvi fet a mà al patró d'una part, per aplicar-lo a cada compàs de la cançó on toca.
        Mou: cada cop {c, s, c2, s2} (carril i casella d'on surt i on va; la força es queda) · Esborra: {c, s} ·
        Afegeix: {c, s, força}. «quadre» és el compàs del patró (0, 1) o el redoble (= compassos.size()). */
    struct CanviBateria
    {
        enum class Tipus { Mou, Esborra, Afegeix };
        Tipus tipus = Tipus::Mou;
        int quadre = 0;
        std::vector<std::array<int, 4>> cops;
    };
    /** Aplica els canvis als compassos [ini, fi) d'una part que té aquest patró: a cada compàs, els del quadre que li
        toca (compàs parell o senar, o el redoble a l'últim). Un cop que es mou només es mou on hi és (amb la seva
        força: no es quantitza res més del que ja és). Torna els compassos que han canviat. */
    std::vector<int> aplicaCanvis (std::vector<Graella>& g, int ini, int fi, const PatroBateria& patro, const std::vector<CanviBateria>& canvis,
                                   bool ambRedoble = true, int periode = 0);
    /** Els canvis aplicats a un patró (el que es veu a l'editor). */
    void aplicaCanvis (PatroBateria& p, const std::vector<CanviBateria>& canvis);
    /** «Bombo  x...x...  Caixa  ....x...» (per al resum de text). */
    std::string textPatro (const PatroBateria& p);
}
