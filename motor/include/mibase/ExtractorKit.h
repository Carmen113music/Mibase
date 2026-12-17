#pragma once

#include "mibase/XarxaBateria.h"

#include <array>
#include <cstddef>
#include <utility>
#include <vector>

/** 1.109: el Drumkit Extractor (menú Eines). D'un loop de bateria net en treu un so de cada peça per fer-ne un kit. La
    xarxa ADTOF diu on sona cada grup (bombo, caixa, hihat, plats, toms); aquí es busca l'atac exacte de cada cop, fins on
    es pot tallar (abans del cop següent) i com de net és (si sona sol o amb una altra peça a sobre, i si hi arriba la cua
    del cop d'abans). De cada peça en surten els millors cops, el més net primer.
    1.110: dotze peces (les del Drumpad). El hihat es parteix en tancat i obert (per com s'apaga), els plats en ride i
    crash (el ride es toca seguit; el crash, sol i llarg) i els toms en Tom 1, 2 i 3 (per l'altura). Rimshot, palmes i
    hihat de pedal no es troben sols: s'omplen a mà. «soSolt» fa servir un so sencer (un sol cop) com a candidat.
    No depèn de la interfície: es prova sol. */
namespace mibase::extractor
{
    /** Els grups que troba la xarxa. */
    enum Grup { GBombo = 0, GCaixa, GHihat, GPlats, GToms, numGrups };

    /** Les peces del kit (l'ordre de la finestra). */
    enum Peca { Bombo = 0, Caixa, Rimshot, Palmes, HihatTancat, HihatObert, HihatPedal, Tom1, Tom2, Tom3, Ride, Crash, numPeces };

    /** «Bombo», «Caixa», «Rimshot», «Palmes», «Hihat tancat»… */
    const char* nomPeca (int p);
    /** El tipus de so del Drumpad: «kick», «snare», «rim», «clap», «hihat», «hihat-obert», «hihat-pedal», «tom-agut»,
        «tom-mig», «tom-greu», «ride», «crash». */
    const char* tipusPeca (int p);

    /** Un cop que es pot fer servir com a so del kit. Mostres del loop: [inici, fi). */
    struct Candidat
    {
        size_t inici = 0, fi = 0;
        float forca = 0.0f;     // pic (0..1)
        float netedat = 0.0f;   // 0..1: 1 = sona sol, sense res a sobre ni cua del cop d'abans, i prou llarg
        float nota = 0.0f;      // la puntuació per ordenar (netedat i força)
        bool tallat = false;    // s'ha hagut de tallar abans del cop següent
        float decau = 0.0f;     // 1.110: segons que triga a baixar 20 dB (si es talla abans, estimat)
        float to = 0.0f;        // 1.110: altura (Hz) dels toms; 0 = no se sap
    };

    /** Els temps de cada grup (segons), a partir dels cops de la xarxa (que té un altre ordre de classes). */
    std::array<std::vector<double>, numGrups> tempsDeXarxa (const std::array<std::vector<std::pair<double, float>>, lector::numClassesXarxa>& cops);

    /** Els candidats de cada peça, el millor primer (com a molt «maxim» per peça). «mono»: el loop barrejat a mono. */
    std::array<std::vector<Candidat>, numPeces> candidats (const float* mono, size_t n, double fs,
                                                           const std::array<std::vector<double>, numGrups>& temps, int maxim = 8);

    /** 1.110: un so sencer (un sol cop) com a candidat: sense el silenci del principi i del final. fi == inici si és mut. */
    Candidat soSolt (const float* mono, size_t n, double fs);

    /** El so d'un candidat (mono o estèreo: si R és buit, oR queda buit), amb una fosa curta al principi i al final. */
    void talla (const std::vector<float>& L, const std::vector<float>& R, const Candidat& c, double fs,
                std::vector<float>& oL, std::vector<float>& oR);
}
