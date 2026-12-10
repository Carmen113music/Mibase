#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <mibase/Bump.h>

/** 1.90: la finestra de «BUMP (Mibase)»: l'editor de la corba (punts, nanses Bézier, graella i indicador en temps real),
    la divisió, els poms (màxim, mínim, quantitat, suavitat, desfase L/R) i els presets. */
std::unique_ptr<juce::DocumentWindow> creaFinestraBump (std::shared_ptr<mibase::bump::Bump> b, const juce::String& titol,
                                                        std::function<void()> enTancar);
