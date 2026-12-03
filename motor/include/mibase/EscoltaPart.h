#pragma once

#include "mibase/Bateria.h"
#include "mibase/BibliotecaCancons.h"

#include <memory>

/** 1.49: «Escolta» al Song Creator. Fa sonar una part d'una cançó analitzada amb el que n'ha tret el Lector:
    la bateria (amb els sons del kit intern) i el baix (un so de baix senzill), al lloc de cada compàs de l'original,
    perquè es puguin sumar a l'àudio original i comprovar d'orella si el Lector ho ha entès bé. */
namespace mibase::cancons
{
    /** On comença el compàs «k» (segons). Amb els temps desats (Fitxa::compassos) o, si no n'hi ha, pel tempo. */
    double segonsCompas (const Fitxa& f, int k);

    /** Els compassos [ini, fi) sintetitzats (estèreo, «fs» Hz). El segon 0 de la mostra és l'inici del compàs «ini».
        nullptr si no hi ha res a fer sonar. */
    std::shared_ptr<bateria::Mostra> sonaPart (const Fitxa& f, int ini, int fi, double fs, bool ambBateria, bool ambBaix);
}
