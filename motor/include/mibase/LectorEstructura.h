#pragma once
// Mibase 1.41: l'estructura d'una cançó pel timbre (vegeu LectorEstructura.cpp).

#include <array>
#include <string>
#include <vector>

namespace mibase::lector::estructura
{
    /** Trets per compàs: MFCC 1–8, log(flux + 1)·2, log(aguts / total), log(energia). */
    constexpr int numTrets = 11;

    struct Parametres
    {
        int nucli = 4;                 // unitats de 2 compassos a cada banda per a la novetat
        double llindarNovetat = 0.5;   // desviacions per sobre de la mitjana
        int distanciaMinima = 2;       // unitats entre límits
        int partirMinim = 4;           // unitats a cada banda per partir un tros
        double agrupar = 0.4;          // distància (per tret) per ser el mateix grup
    };

    struct Part
    {
        std::string nom;               // Intro, Estrofa, Pont, Tornada, C, Interludi, Final
        int compasIni = 0, compasFi = 0;
    };

    std::vector<Part> calcula (const std::vector<std::array<double, numTrets>>& trets, const Parametres& p = {});
}
