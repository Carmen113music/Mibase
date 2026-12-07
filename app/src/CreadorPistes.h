#pragma once
// 1.79: el so triat al Creador (SoPaper) com a pista de Mibase: el fan servir l'escolta del Creador (per crear
// l'instrument) i «Passa a pistes» (per crear la pista de debò).

#include <mibase/Creador.h>
#include <mibase/SubBass.h>
#include <mibase/Vintage.h>
#include "Kits.h"

namespace creadorpistes
{
    /** La pista per al so d'un instrument del Creador. Amb «perDefecte», un so buit es converteix en un de raonable
        (bateria: el kit intern; baix: SUB & BASS; acords: VINTAGE); si no, el so buit dona una pista sense instrument. */
    inline mibase::Pista plantilla (const mibase::creador::SoPaper& so, int paper, bool perDefecte)
    {
        mibase::Pista t;
        t.tipus = "midi";
        t.instrument = so.instrument;
        t.estatInstrument = so.estat;
        if (so.buit() && perDefecte)
            t.instrument = paper == mibase::creador::PaperBateria ? mibase::instrumentKit
                         : paper == mibase::creador::PaperBaix ? mibase::subbass::idInstrument : mibase::analogic::idInstrument;
        if (t.instrument == mibase::instrumentKit)
        {
            t.canals = 2;
            const auto k = kits::kit (so.kit);
            t.files = k && k->nom != mibase::bateria::kitIntern ? mibase::bateria::filesDeKit (*k, {}) : mibase::bateria::filesInternes();
            t.kit = k ? k->nom : std::string (mibase::bateria::kitIntern);
        }
        return t;
    }
}
