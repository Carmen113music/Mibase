#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <mibase/OneKnobs.h>

/** 1.111: la finestra comuna de la família MiB OneKnobs: el pom gran (0-100 %), l'escala, el valor, l'indicador de
    funcionament de cada efecte, els vúmetres d'entrada i sortida, la reducció de guany, els selectors de caràcter,
    Mix i Sortida, l'ON/OFF (bypass sense clics) i els presets (de fàbrica i propis). La mateixa per als vuit. */
std::unique_ptr<juce::DocumentWindow> creaFinestraOneKnob (std::shared_ptr<mibase::oneknob::OneKnob> e, const juce::String& titol,
                                                           std::function<void()> enTancar);
