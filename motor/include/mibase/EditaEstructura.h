#pragma once

#include "mibase/DadesCanco.h"
#include "mibase/LectorCancons.h"

#include <string>
#include <vector>

/** 1.87: l'editor d'estructura del Lector. Les parts d'una cançó (en compassos) i on comença cada compàs, corregits a
    mà: esborrar una part (la del costat s'allarga), crear-ne una sobre uns compassos, moure un límit, canviar el nom, i
    les «banderetes» de l'u (on en Roger sent clar el primer temps): a partir d'aquí es refan els compassos de tota la cançó. */
namespace mibase::estructura
{
    using Parts = std::vector<lector::Seccio>;

    /** La lletra que toca a una part amb aquest nom (la mateixa que les altres parts amb el mateix nom; si no n'hi ha, una de nova). */
    char lletraPer (const Parts& s, const std::string& nom, int excepte = -1);
    /** Esborra la part «i»: la d'abans s'allarga fins on acabava (si és la primera, la de després comença abans). */
    void esborra (Parts& s, int i);
    /** Crea una part «nom» als compassos [ini, fi): les que s'hi solapen s'escurcen (o es parteixen en dues). Torna l'índex. */
    int crea (Parts& s, int ini, int fi, const std::string& nom);
    /** Mou el límit entre la part «i» i la «i + 1» al compàs «c» (cada part es queda com a mínim amb un compàs). */
    void mouLimit (Parts& s, int i, int c);
    /** Canvia el nom de la part «i» (i la lletra, la de les altres que es diuen igual). */
    void reanomena (Parts& s, int i, const std::string& nom);
    /** La part que conté el compàs «c» (-1 si cap). */
    int partDe (const Parts& s, int c);

    /** Els inicis dels compassos (n + 1) amb l'u mogut «desplacament» temps i els ajustos de l'u. */
    std::vector<double> compassosDe (const lector::DadesCanco& d, int desplacament, const std::vector<lector::AjustU>& ajustos);

    /** A partir de les banderetes (segons on cau un u), quin desplaçament i quins ajustos cal: la primera mou l'u de tota
        la cançó (cap endavant i cap enrere); cada una de les altres, si no hi cau ja un u, el mou a partir d'aquí. */
    void deBanderetes (const lector::DadesCanco& d, std::vector<double> banderetes, int& desplacament, std::vector<lector::AjustU>& ajustos);

    /** 1.89: tempo fix: els compassos, tots iguals a «bpm», a partir de l'u més proper a «ref» (cap endavant i cap
        enrere). Treu les àncores que hi havia i en posa una a cada compàs. */
    void ambTempoFix (const lector::DadesCanco& d, int desplacament, std::vector<lector::AjustU>& ajustos, double bpm, double ref);
    /** 1.89: el tempo exacte entre la primera i l'última bandereta (els compassos sencers que hi caben a «bpmAprox»). 0 si no es pot. */
    double bpmDeBanderetes (std::vector<double> banderetes, double bpmAprox, int tempsPerCompas = 4);
    /** 1.89: el tempo mitjà d'uns compassos. */
    double bpmDeCompassos (const std::vector<double>& c, int tempsPerCompas = 4);

    /** Les parts passades d'una graella de compassos a una altra (pel temps). */
    Parts reubica (const Parts& s, const std::vector<double>& de, const std::vector<double>& a);
}
