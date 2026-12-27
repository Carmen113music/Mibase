#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <mibase/BibliotecaCancons.h>

#include <functional>
#include <memory>

namespace mibase::bateria { struct Mostra; }
namespace mibase::guitarra { struct RitmeApres; }

/** 1.144: l'editor del rasgueig amb un ritme acabat d'aprendre (o l'avís de per què no s'ha pogut). És a PantallaEstudi.cpp. */
void obreRitmeApres (const mibase::guitarra::RitmeApres& r, double tempo, juce::Rectangle<int> area,
                     std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta,
                     std::function<void (const juce::String&)> avisa);

/** 1.144: «Guitarra sola» (Lector del Song Creator). Separa la guitarra d'una part o de tota la cançó amb el model de 6
    instruments (al processador), la fa sentir, n'aprèn el ritme o l'arpegi i la porta a una pista del projecte. */
class FinestraGuitarraSola : public juce::DocumentWindow
{
public:
    struct Connexions
    {
        std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta;   // nullptr atura
        std::function<juce::String (const juce::File&)> aPista;                         // torna què ha passat
        std::function<void()> enTancar;
    };
    /** «part»: la que surt triada (-1: tota la cançó). */
    FinestraGuitarraSola (const mibase::cancons::Fitxa& f, int part, Connexions c);
    ~FinestraGuitarraSola() override;
    void closeButtonPressed() override;
    bool keyPressed (const juce::KeyPress& k) override;
    /** Una altra cosa sona al Lector: el botó d'escoltar torna al seu lloc. */
    void jaNoSona();

private:
    class Contingut;
    Contingut* contingut = nullptr;
    std::function<void()> tancar;
    juce::TooltipWindow tips { this, 600 };
};
