#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace mibase::bateria { struct Mostra; }
namespace mibase::creador { struct Proposta; }

/** 1.33: la finestra del Song Creator (menú «Song Creator» de la barra de dalt). Tres pestanyes:
      - Crear: on es crearan les cançons (encara no: primer cal omplir les fitxes).
      - Estils: el que se sap de cada estil a partir de les cançons llegides (tempos, progressions, estructures, etiquetes).
      - Lector: s'hi afegeixen els discs (carpeta Grup > Disc > mp3), s'analitzen en segon pla i es revisen cançó a cançó.
    No depèn de cap projecte: la biblioteca és a Documents\Mibase\Song Creator\biblioteca.json. */
class FinestraSongCreator : public juce::DocumentWindow
{
public:
    enum class Pestanya { Crear = 0, Estils = 1, Lector = 2 };

    /** «escolta»: fa sonar un so pel servei d'àudio (1.49: l'«Escolta» de cada part; nullptr atura). */
    FinestraSongCreator (Pestanya inicial, std::function<void()> enTancar,
                         std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta,
                         std::function<juce::String (const mibase::creador::Proposta&)> passaAPistes = {},   // 1.79
                         std::function<juce::String (const juce::File&)> guitarraAPista = {});   // 1.144
    ~FinestraSongCreator() override;

    void mostraPestanya (Pestanya p);
    /** 1.117: la sessió del Creador (frase, petició i proposta), per desar-la amb el projecte. */
    std::string sessio() const;
    void posaSessio (const std::string& text);
    void posaOnSessio (std::function<void (const std::string&)> f);
    void closeButtonPressed() override;
    bool keyPressed (const juce::KeyPress& k) override;

    class Contingut;

private:
    Contingut* contingut = nullptr;
    std::function<void()> tancar;
    juce::TooltipWindow tips { this, 600 };   // 1.132: els textos d'ajuda també surten en aquesta finestra
};

/** 1.119: llegeix la biblioteca de cançons (en un fil) i posa els patrons apresos als menús. */
void carregaPatronsApresos();
