#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace mibase::bateria { struct Mostra; }

/** 1.109: el Drumkit Extractor (menú Eines). S'hi deixa un loop de bateria net (de la Biblioteca, del taulell de
    treball o del disc) i en treu un so de bombo, caixa, hihat, plats i toms: la xarxa ADTOF troba els cops i el motor
    (mibase::extractor) tria els més nets i els talla. Cada so es pot escoltar i canviar per un altre cop del loop, i
    el conjunt es desa com un kit nou a Documents\Mibase\Kits (surt a la llista de kits del Drumpad).
    No depèn de cap projecte (només per arrossegar un clip del taulell). */
class FinestraExtractor : public juce::DocumentWindow
{
public:
    /** «escolta»: fa sonar un so pel servei d'àudio (nullptr atura).
        «trosDeClip»: el clip (pista, clip) del taulell escrit a un WAV a la carpeta donada (buit si no n'hi ha). */
    FinestraExtractor (std::function<void()> enTancar,
                       std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta,
                       std::function<juce::File (int pista, int clip, const juce::File& carpeta)> trosDeClip);
    ~FinestraExtractor() override;

    void closeButtonPressed() override;

    class Contingut;

private:
    std::function<void()> tancar;
    std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escoltaSo;
};
