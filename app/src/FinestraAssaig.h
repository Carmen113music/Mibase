#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

class ServeiAudio;

/** 1.113: el Mode assaig (menú Eines i F6). Una finestra de tot el programa on es deixa una cançó (mp3, wav, flac…):
    l'ona amb els acords i les parts a sobre, el BPM, el compàs i la tonalitat; els instruments separats (bateria, baix,
    veu i la resta) per silenciar-los o deixar-los sols; bucles per compassos; la velocitat (50-100 %, sense canviar el to)
    i el transport (±6 semitons). Sona pel parell del màster, a part del transport de Mibase. Cada cançó es recorda a
    Documents\Mibase\Assaig (l'anàlisi i els instruments separats), així la segona vegada s'obre de seguida. */
std::unique_ptr<juce::DocumentWindow> creaFinestraAssaig (ServeiAudio& servei, std::function<void()> enTancar);
