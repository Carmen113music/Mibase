#pragma once
// 1.143: el menú de l'afinació, la celleta i com surten els acords (al Piano Roll i a la guitarra virtual).
#include "Controls.h"
#include "Text.h"
#include <mibase/Guitarra.h>
#include <mibase/Harmonia.h>

namespace menuAfinacio
{
    inline void omple (juce::PopupMenu& m, const mibase::guitarra::Afinat& af, const mibase::Projecte& p)
    {
        namespace gt = mibase::guitarra;
        m.addSectionHeader ("Afinació de la guitarra"_ca);
        for (int k = 0; k < gt::numAfinacions; ++k) m.addItem (100 + k, dibuix::utf8 (gt::nomAfinacio (k)), true, af.quina == k);
        juce::PopupMenu cel;
        const auto major = mibase::harmonia::relativaMajor (mibase::harmonia::tonalitatEfectiva (p));
        const int bona = af.quina == 1 ? gt::celletaProposada (major.to, false, af.quina) : -1;
        for (int k = 0; k <= 11; ++k)
            cel.addItem (200 + k, (k == 0 ? "Sense celleta"_ca : "Al trast "_ca + juce::String (k)) + (k == bona ? "   (la millor per a aquesta tonalitat)"_ca : juce::String()), true, af.celleta == k);
        m.addSubMenu (af.celleta > 0 ? "Celleta: trast "_ca + juce::String (af.celleta) : "Celleta"_ca, cel);
        if (af.quina != 0)
        {
            m.addItem (300, "Acords amb cordes a l'aire (Em com a Em7, C com a Cadd9…)"_ca, true, ! af.exacte);
            m.addItem (301, "Acords exactes"_ca, true, af.exacte);
        }
    }
    /** Què ha triat (la mateixa afinació si no era d'aquest menú). */
    inline mibase::guitarra::Afinat tria (int r, mibase::guitarra::Afinat af)
    {
        if (r >= 100 && r < 100 + mibase::guitarra::numAfinacions) af.quina = r - 100;
        else if (r >= 200 && r <= 211) af.celleta = r - 200;
        else if (r == 300 || r == 301) af.exacte = r == 301;
        return af;
    }
    inline juce::String text (const mibase::guitarra::Afinat& af)
    {
        return (af.quina == 1 ? "Re obert"_ca : "normal"_ca) + (af.celleta > 0 ? ", celleta al "_ca + juce::String (af.celleta) : juce::String());
    }
}
