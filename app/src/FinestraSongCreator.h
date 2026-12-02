#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

/** 1.33: la finestra del Song Creator (menú «Song Creator» de la barra de dalt). Tres pestanyes:
      - Crear: on es crearan les cançons (encara no: primer cal omplir les fitxes).
      - Estils: el que se sap de cada estil a partir de les cançons llegides (tempos, progressions, estructures, etiquetes).
      - Lector: s'hi afegeixen els discs (carpeta Grup > Disc > mp3), s'analitzen en segon pla i es revisen cançó a cançó.
    No depèn de cap projecte: la biblioteca és a Documents\Mibase\Song Creator\biblioteca.json. */
class FinestraSongCreator : public juce::DocumentWindow
{
public:
    enum class Pestanya { Crear = 0, Estils = 1, Lector = 2 };

    FinestraSongCreator (Pestanya inicial, std::function<void()> enTancar);
    ~FinestraSongCreator() override;

    void mostraPestanya (Pestanya p);
    void closeButtonPressed() override;
    bool keyPressed (const juce::KeyPress& k) override;

    class Contingut;

private:
    Contingut* contingut = nullptr;
    std::function<void()> tancar;
};
