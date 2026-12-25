#pragma once
#include "PatronsPreferits.h"
#include "FinestraFlotant.h"

/** 1.133 (1.138: també la de bateria): la finestra d'una biblioteca de patrons. Es queda oberta i a sobre de Mibase fins que es
    tanca amb la X. «Panell» ha de tenir keyPressed. */
template <class Panell>
class FinestraBiblioteca : public juce::DocumentWindow
{
public:
    FinestraBiblioteca (const juce::String& titol, std::unique_ptr<Panell> p, std::function<void()> enTancar)
        : juce::DocumentWindow (titol, juce::Colour (0xff121316), juce::DocumentWindow::closeButton), panell (p.get()), tancar (std::move (enTancar))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (p.release(), true);
        setResizable (false, false);
        const auto& d = preferits::dades();
        const auto lloc = juce::Rectangle<int> (d.x, d.y, getWidth(), getHeight());
        // on era l'última vegada, si encara es veu (podria ser d'una pantalla que ja no hi és)
        bool esVeu = false;
        for (auto& m : juce::Desktop::getInstance().getDisplays().displays)
            if (m.userArea.contains (lloc.getPosition()) && m.userArea.getIntersection (lloc).getWidth() > 200) esVeu = true;
        centreWithSize (getWidth(), getHeight());
        if (d.x >= 0 && esVeu) setTopLeftPosition (d.x, d.y);
        else if (auto* f = finestraMibase().getComponent())   // el primer cop, a dalt: que es vegi la línia de patrons de l'editor
            setTopLeftPosition (f->getScreenBounds().getCentreX() - getWidth() / 2, f->getScreenY() + 40);
        setVisible (true);
        panell->grabKeyboardFocus();
        quedaSobreMibase (*this);
        posat = true;
    }
    ~FinestraBiblioteca() override
    {
        auto& d = preferits::dades();
        if (posat && (d.x != getX() || d.y != getY())) { d.x = getX(); d.y = getY(); preferits::desa(); }
    }
    void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { if (t) t(); }); }
    bool keyPressed (const juce::KeyPress& k) override { return panell->keyPressed (k); }
    Panell* const panell;
private:
    std::function<void()> tancar;
    bool posat = false;
    juce::TooltipWindow tips { this, 600 };
};
