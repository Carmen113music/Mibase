#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** 1.110.3: quan es deixa anar alguna cosa (un sample de la Biblioteca o un clip del taulell) a sobre del Drumkit
    Extractor, de vegades Windows envia el clic a la finestra de Mibase (que és a sota) i JUCE ho deixa a l'estudi. Els
    llocs de l'estudi on es poden deixar coses miren primer això: si el ratolí és damunt de l'extractor (obert i visible),
    s'hi deixa allà i tornen true (i no fan res més). */
namespace extractor
{
    bool deixaSiEsSobre (const juce::DragAndDropTarget::SourceDetails& d, juce::Component& on);

    /** 1.112: si al punt de la pantalla es veu de debò aquesta finestra (a Windows ho pregunta al sistema: la finestra que hi ha
        a sobre de tot en aquell punt). Fora de Windows, sempre true. */
    bool finestraVisibleA (juce::Component& finestra, juce::Point<int> pantalla);

    /** 1.113: una altra finestra que rep el que s'hi deixa (com l'extractor): el Mode assaig. Es treu sola en tancar-se. */
    void registraDesti (juce::DocumentWindow& w);
}
