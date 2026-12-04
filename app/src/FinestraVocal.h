#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <mibase/VocalMelody.h>

class EstatEstudi;
class GestorPlugins;

/** 1.55: la finestra de «Mibase Vocal Melody»: Veu, Síl·labes (amb la seqüència escrita i la síl·laba que canta), Interpretació, Cor i
    Sortida; presets, desfer, MIDI learn i teclat de pantalla. */

std::unique_ptr<juce::DocumentWindow> creaFinestraVocal (std::shared_ptr<mibase::vocal::VocalMelody> sinte, EstatEstudi& estat,
                                                           GestorPlugins* plugins, const std::string& idPista, const juce::String& titol,
                                                           std::function<void (std::uint8_t, std::uint8_t, std::uint8_t)> directe,
                                                           std::function<void()> enTancar);
