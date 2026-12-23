#pragma once

#include "Controls.h"
#include <mutex>
#include <juce_audio_basics/juce_audio_basics.h>

/** 1.130: una anàlisi llarga (Mix Assistant, Mastering Studio) amb una finestra que diu què s'està fent a cada moment.

    La feina pesada es fa en un fil a part, així Mibase es continua pintant i el Windows no el dona per penjat. Mentre dura
    és modal (no es pot canviar el projecte que s'està escoltant); «Atura» o Esc la talla. S'encadenen passos: `posa` (el que
    es prepara al fil de la interfície: obrir els plugins…) i `llanca` (el que es fa en segon pla i què ve després). */
class FeinaAnalisi : public juce::Component, private juce::Timer
{
public:
    FeinaAnalisi (const juce::String& titolFeina, juce::Component& principal)
        : titol (titolFeina), fil (*this)
    {
        // damunt de la finestra on s'ha clicat (si hi cap); si no, de la principal
        auto* arrel = principal.getTopLevelComponent();
        if (auto* activa = juce::TopLevelWindow::getActiveTopLevelWindow(); activa != nullptr && activa->isShowing()
            && activa->getWidth() >= 520 && activa->getHeight() >= 260)
            arrel = activa;
        abans = juce::Component::getCurrentlyFocusedComponent();
        addAndMakeVisible (btAtura);
        btAtura.onClick = [this] { atura(); };
        setWantsKeyboardFocus (true);
        arrel->addAndMakeVisible (this);
        setBounds (arrel->getLocalBounds());
        toFront (false);
        enterModalState (true);
        startTimerHz (30);
    }
    ~FeinaAnalisi() override
    {
        stopTimer();
        cancella = true;
        fil.stopThread (-1);   // la feina mira «cancella» a cada bloc: acaba de seguida
        if (abans != nullptr && abans->isShowing()) abans->grabKeyboardFocus();
    }

    /** Què es fa ara. Es pot cridar des de qualsevol fil. Torna false si s'ha demanat d'aturar-ho. */
    bool posa (const juce::String& que, const juce::String& mes, double fraccio)
    {
        const std::lock_guard<std::mutex> l (clau);
        pas = que;
        detall = mes;
        fet = juce::jmax (fet, juce::jlimit (0.0, 1.0, fraccio));   // la barra no va mai enrere
        return ! cancella.load();
    }
    bool aturada() const noexcept { return cancella.load(); }

    /** feina: en segon pla. despres: al fil de la interfície, quan s'ha acabat (pot esborrar aquesta finestra). */
    void llanca (std::function<void()> feina, std::function<void()> despres)
    {
        jassert (! fil.isThreadRunning());
        fil.waitForThreadToExit (-1);
        fil.feina = std::move (feina);
        seguent = std::move (despres);
        acabat = false;
        fil.startThread();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xa0060608));
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (panell.toFloat().translated (0, 10).expanded (6), 18.0f);
        g.setColour (tema::superficie);
        g.fillRoundedRectangle (panell.toFloat(), 14.0f);
        g.setColour (tema::linia2);
        g.drawRoundedRectangle (panell.toFloat().reduced (0.5f), 14.0f, 1.0f);
        auto r = panell.reduced (24, 20);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (12.5f, true));
        g.drawText (titol, r.removeFromTop (20), juce::Justification::centredLeft, true);
        r.removeFromTop (6);
        auto linia = r.removeFromTop (28);
        g.setColour (tema::text);
        g.setFont (dibuix::mono (13.0f));
        g.drawText (juce::String ((int) std::lround (vistFet * 100.0)) + " %", linia.removeFromRight (56), juce::Justification::centredRight);
        g.setFont (dibuix::lletra (18.0f, true));
        g.drawFittedText (vistPas, linia, juce::Justification::centredLeft, 1, 0.75f);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (13.0f));
        g.drawText (vistDetall, r.removeFromTop (22), juce::Justification::centredLeft, true);
        r.removeFromTop (10);
        const auto barra = r.removeFromTop (10).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (barra, 5.0f);
        g.setColour (tema::accent);
        g.fillRoundedRectangle (barra.withWidth (juce::jmax (10.0f, barra.getWidth() * (float) vistFet)), 5.0f);
        // una llum que passa per la barra: es veu que no està penjat encara que el percentatge no es mogui
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path p;
            p.addRoundedRectangle (barra, 5.0f);
            g.reduceClipRegion (p);
            const float w = 70.0f, x = barra.getX() - w + std::fmod ((float) (juce::Time::getMillisecondCounter() % 100000u) * 0.22f, barra.getWidth() + w);
            juce::ColourGradient d (juce::Colours::white.withAlpha (0.0f), x, 0.0f, juce::Colours::white.withAlpha (0.0f), x + w, 0.0f, false);
            d.addColour (0.5, juce::Colours::white.withAlpha (0.28f));
            g.setGradientFill (d);
            g.fillRect (juce::Rectangle<float> (x, barra.getY(), w, barra.getHeight()));
        }
    }
    void resized() override
    {
        panell = getLocalBounds().withSizeKeepingCentre (juce::jmin (500, getWidth() - 20), 206);
        auto peu = panell.reduced (24, 18).removeFromBottom (38);
        btAtura.setBounds (peu.removeFromRight (btAtura.ampladaIdeal()));
    }
    void parentSizeChanged() override { if (auto* p = getParentComponent()) setBounds (p->getLocalBounds()); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) atura();
        return true;
    }
    void inputAttemptWhenModal() override { if (auto* t = getTopLevelComponent()) t->toFront (true); }

private:
    struct Fil : public juce::Thread
    {
        explicit Fil (FeinaAnalisi& a) : juce::Thread ("Analisi", 8 * 1024 * 1024), amo (a) {}
        void run() override
        {
            const juce::ScopedNoDenormals sd;
            try { if (feina) feina(); }
            catch (...) {}   // sense memòria…: els resultats queden buits i qui l'ha demanat ho diu
            amo.acabat = true;
        }
        FeinaAnalisi& amo;
        std::function<void()> feina;
    };

    void atura()
    {
        cancella = true;
        btAtura.setEnabled (false);
        btAtura.setButtonText ("Aturant…"_ca);
        resized();
    }
    void timerCallback() override
    {
        {
            const std::lock_guard<std::mutex> l (clau);
            vistPas = pas; vistDetall = detall; vistFet = fet;
        }
        repaint (panell);
        if (acabat.exchange (false))
        {
            fil.waitForThreadToExit (-1);
            fil.feina = nullptr;
            auto f = std::move (seguent);
            seguent = nullptr;
            if (f) f();   // pot haver esborrat aquesta finestra: després d'això no es toca res
        }
    }

    juce::String titol, pas, detall, vistPas, vistDetall;
    double fet = 0.0, vistFet = 0.0;
    std::mutex clau;
    std::atomic<bool> cancella { false }, acabat { false };
    std::function<void()> seguent;
    juce::Component::SafePointer<juce::Component> abans;
    Boto btAtura { "Atura" };
    juce::Rectangle<int> panell;
    Fil fil;
};
