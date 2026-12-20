#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

class ServeiAudio;

/** 1.113: l'afinador (botó de la barra d'eines i tecla T). Escolta l'entrada de la targeta de la pista triada (o la que
    triïs), amb agulla, nota, corda més propera i estroboscopi; afinacions: Estàndard, Drop D, Mig to avall, Re obert,
    Baix de 4 cordes i Cromàtic. «entradaPista» diu l'entrada de la pista triada (-1 si no en té). */
std::unique_ptr<juce::DocumentWindow> creaFinestraAfinador (ServeiAudio& servei, std::function<int()> entradaPista,
                                                            std::function<juce::StringArray()> nomsEntrades,
                                                            std::function<void()> enTancar);
