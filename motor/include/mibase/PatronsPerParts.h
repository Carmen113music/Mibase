#pragma once
// 1.133: posar un patró a tota la cançó, amb la variació de cada part (l'estrofa a l'estrofa, la tornada a la tornada…).
#include <functional>
#include <string>
#include <vector>
#include "PartCanco.h"
#include "Projecte.h"

namespace mibase::guitarra
{
    /** La variació que li toca a una part pel seu nom: «Estrofa 2», «Pre-tornada», «C»… Pont = la d'abans de la tornada;
        C, D, E, F… = la part diferent. Intro i interludi: la de l'estrofa. Solo: la de la tornada. La resta, l'original. */
    PartCanco variacioPerPart (const std::string& nomPart);

    /** El tros d'un clip que ocupa una part de la regla. En ticks des de Clip::pos. */
    struct TrosPart
    {
        std::string nom;
        double compasIni = 0.0, compasFi = 0.0;   // compassos interns (edicio::numCompas per ensenyar-los)
        long long ini = 0, dur = 0;
        PartCanco variacio = PartCanco::Original;
        bool posa = true;
    };
    /** Les parts que cauen dins del clip, per ordre. Un clip MIDI pot créixer: arriba fins on comença el clip següent de la
        pista (o fins al final de l'última part). Si dues parts se solapen, la segona comença on acaba la primera. */
    // 1.137: el Pont només porta la variació que empeny si després ve una tornada; si no, l'original.
    std::vector<TrosPart> trossosPerParts (const Projecte& p, const Pista& t, const Clip& c);
    /** Posa un bloc a cada tros triat («fes» el fa: variació, inici i durada) i allarga el clip si cal. Els patrons amb cadenat
        no es toquen (el bloc els envolta). Torna quantes parts ha posat. */
    int posaPerParts (const Projecte& p, Clip& c, const std::vector<TrosPart>& trossos,
                      const std::function<BlocPatro (PartCanco, long long ini, long long dur)>& fes);
    /** 1.138: el mateix per a la bateria: «posa» escriu a [ini, fi) i torna quantes notes hi ha posat. */
    int posaPerParts (const Projecte& p, Clip& c, const std::vector<TrosPart>& trossos,
                      const std::function<int (Clip&, PartCanco, long long ini, long long fi)>& posa);
}
