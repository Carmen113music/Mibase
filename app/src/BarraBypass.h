#pragma once

#include "Controls.h"
#include "Dibuix.h"
#include "Tema.h"
#include "Text.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

/** 1.90: una franja amb el botó BYPASS a dalt de la finestra de qualsevol efecte (intern o VST3), per comparar al moment
    amb i sense l'efecte mentre s'hi treballa. És el mateix que apagar l'insert: tots dos van sempre a la una.

    Embolcalla el contingut de la finestra (com AmbLateral) i segueix la seva mida. Fins que GestorPlugins no la connecta
    a un insert, la franja no es veu (per exemple, els mòduls oberts des de dins del Vocal Studio). */
class AmbBypass : public juce::Component, private juce::ComponentListener, private juce::Timer
{
public:
    static constexpr int altFranja = 32;
    explicit AmbBypass (juce::Component* principalPropi) : principal (principalPropi)
    {
        addAndMakeVisible (*principal);
        addChildComponent (bt);
        bt.setLlum (tema::error);
        bt.setTooltip ("Bypass: escolta sense l'efecte (el so hi passa de llarg). Torna-hi a clicar per sentir-lo. És el mateix que apagar-lo a l'insert."_ca);
        bt.onClick = [this] { if (commuta) commuta(); actualitza(); };
        principal->addComponentListener (this);
        ajusta();
    }
    ~AmbBypass() override { if (principal != nullptr) principal->removeComponentListener (this); }

    /** «actiu»: l'efecte sona (no està en bypass). «commutaFn»: encén / apaga l'insert. */
    void connecta (std::function<bool()> actiuFn, std::function<void()> commutaFn)
    {
        actiu = std::move (actiuFn);
        commuta = std::move (commutaFn);
        bt.setVisible (true);
        ajusta();
        actualitza();
        startTimerHz (5);
    }
    juce::Component* getPrincipal() const noexcept { return principal.get(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::fons);
        if (! bt.isVisible()) return;
        auto f = getLocalBounds().removeFromTop (altFranja);
        g.setColour (juce::Colour (0xff1b1b21));
        g.fillRect (f);
        g.setColour (tema::linia);
        g.drawHorizontalLine (f.getBottom() - 1, 0.0f, (float) getWidth());
        const bool by = bt.getToggleState();
        g.setColour (by ? tema::errorText : tema::suau);
        g.setFont (dibuix::lletra (12.0f, by));
        g.drawText (by ? "Efecte en bypass: ara sents el so sense l'efecte"_ca : "Compara: clica BYPASS per sentir-ho sense l'efecte"_ca,
                    f.withTrimmedLeft (bt.getRight() + 12).withTrimmedRight (10), juce::Justification::centredLeft);
    }
    void resized() override
    {
        const int a = franja();
        bt.setBounds (10, 4, 96, altFranja - 8);
        if (! dinsAjusta)
        {
            const juce::ScopedValueSetter<bool> s (dinsAjusta, true);
            principal->setBounds (0, a, juce::jmax (40, getWidth()), juce::jmax (40, getHeight() - a));
        }
    }

private:
    int franja() const { return bt.isVisible() ? altFranja : 0; }
    void actualitza()
    {
        const bool by = actiu ? ! actiu() : false;
        if (bt.getToggleState() != by) { bt.setToggleState (by, juce::dontSendNotification); repaint(); }
    }
    void timerCallback() override { actualitza(); }
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override { if (wasResized && ! dinsAjusta) ajusta(); }
    void ajusta()
    {
        const juce::ScopedValueSetter<bool> s (dinsAjusta, true);
        const int a = franja();
        principal->setTopLeftPosition (0, a);
        setSize (principal->getWidth(), principal->getHeight() + a);
        bt.setBounds (10, 4, 96, altFranja - 8);
    }

    std::unique_ptr<juce::Component> principal;
    Boto bt { "BYPASS", std::nullopt, Boto::Estil::Tecla };
    std::function<bool()> actiu;
    std::function<void()> commuta;
    bool dinsAjusta = false;
};

/** Per a les finestres: setContentOwned (ambBypass (new Panell…), true). */
inline juce::Component* ambBypass (juce::Component* c) { return new AmbBypass (c); }
