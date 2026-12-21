#pragma once
// 1.117: les notes escrites (baix, piano, pads, veu...) segueixen la pista d'Acords.

#include "mibase/Projecte.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mibase::segueix
{
    /** On va una nota escrita sobre l'acord «abans» si ara hi ha l'acord «ara»: l'arrel a l'arrel, la tercera a la
        tercera (major o menor), la quinta a la quinta, la setena a la setena (o a l'arrel, si l'acord nou no en té);
        les altres notes guarden la distància amb l'arrel (i, amb «ton», si eren de la tonalitat i deixen de ser-ho,
        van a la nota de l'escala més propera). Va a la nota més propera (el registre no salta). Si algun dels dos
        acords no s'entén, la nota no es mou. */
    int mouNota (int nota, const std::string& abans, const std::string& ara, const Tonalitat* ton = nullptr);

    /** Les notes «original» (escrites sobre «acordsAbans») amb els acords d'ara. L'acord de cada nota és el que sona
        quan comença (o el que comença just després, si la nota s'avança menys d'una setzena). */
    std::vector<Nota> mou (const std::vector<Nota>& original, const std::vector<AcordClip>& acordsAbans,
                           const std::vector<AcordClip>& acordsAra, const Tonalitat* ton = nullptr);

    std::uint64_t empremta (const std::vector<Nota>& notes);

    /** Els acords que valen ara per a un clip (ticks del clip). */
    std::vector<AcordClip> acordsAra (const Projecte& p, const Pista& t, const Clip& c);

    /** Comença a seguir els acords d'ara (les notes no es mouen). */
    void activa (const Projecte& p, const Pista& t, Clip& c);

    /** A tot el projecte: les pistes MIDI que segueixen la pista d'Acords (que no són de bateria) i els clips amb notes
        escrites (sense blocs de patró) mouen les notes als acords d'ara. Un clip retocat a mà agafa el retoc com a
        original. Torna si ha canviat alguna nota. */
    bool actualitza (Projecte& p);
}
