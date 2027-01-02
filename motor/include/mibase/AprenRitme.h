#pragma once

#include "Bateria.h"
#include "EscoltaCops.h"
#include "Guitarra.h"
#include "MotorEstudi.h"
#include "Projecte.h"

#include <functional>
#include <string>

/** 1.140: treure el rasgueig d'una guitarra gravada (un sol instrument, tocada amb el clic del projecte).

    Es busquen els cops, es posen a la graella de la cançó (descomptant l'avançament o el retard de tota la presa), es
    comparen els compassos entre ells i es queda el que més es repeteix (d'un o de dos compassos). El sentit (avall o amunt)
    no se sent: es posa segons el lloc del compàs, com es toca normalment, i es corregeix a l'editor.

    1.141: també arpegis. De cada cop es miren les notes que comencen a sonar; si gairebé sempre és una de sola, es busca la
    posició d'acord de cada compàs (o mig compàs) que les explica i de la corda en surt el dit (P, P2, I, M, A). */
namespace mibase::guitarra
{
    struct RitmeApres
    {
        bool bo = false;
        std::string perQue;      // si no és bo: què ha passat i què s'hi pot fer
        Patro patro;             // sense nom definitiu
        int compassos = 0;       // compassos sencers amb cops
        int iguals = 0;          // quants fan aquest ritme
        bool arpegi = false;     // 1.141: nota a nota (els passos porten el dit) i no pas rasguejat
        double solts = 0.0, lliga = 0.0;   // 1.141: 0..1, cops d'una o dues notes i notes que són d'un acord
        double precisio = 0.0;   // 0..1: com van de clavats els cops a la graella
    };
    /** «a»: el so del clip (sense Elastic Audio: si n'hi ha, el so estirat i el clip sense punts). «de» i «fins» en segons
        de la línia de temps. «progres» pot tornar false per parar. */
    RitmeApres aprenRitme (const Projecte& p, const Clip& c, const AudioPresa& a, double de, double fins,
                           const std::function<bool (double)>& progres = {});
    /** 1.144: el mateix amb els compassos que es diguin (els d'una cançó del Lector: cada compàs dura el que dura). */
    struct GraellaRitme
    {
        int num = 4, den = 4;
        std::function<double (double)> compasDe;    // segons → compàs, amb decimals
        std::function<double (double)> segonsDe;    // el contrari
    };
    /** «x»: el so en mono; «t0»: a quin segon comença. */
    RitmeApres aprenRitme (const std::vector<float>& x, double fs, double t0, double de, double fins, const GraellaRitme& g,
                           const std::function<bool (double)>& progres = {});
    /** 1.148: el mateix en dos passos: escoltar (el que triga) i aprendre'n un tros (ràpid, tantes vegades com calgui). */
    EscoltaCops escoltaGuitarra (const std::vector<float>& x, double fs, double inici, const std::function<bool (double)>& progres = {});
    RitmeApres aprenRitme (const EscoltaCops& e, double de, double fins, const GraellaRitme& g);
    /** Una cançó sencera (comença al segon 0): es mira a trossos, perquè una estrofa fluixa no quedi tapada per una tornada forta. */
    EscoltaCops escoltaCanco (const float* x, size_t n, double fs, const std::function<bool (double)>& progres = {});
    /** La graella d'una cançó a partir d'on comença cada compàs (segons; com a mínim, dos). */
    GraellaRitme graellaDeCompassos (std::vector<double> inicis, int num, int den);

    /** Un so de guitarra senzill per escoltar el patró a l'editor quan no hi ha cap pista que el pugui tocar. */
    std::shared_ptr<bateria::Mostra> sonaCordes (const std::vector<Nota>& notes, double tempo, double fs);
}
