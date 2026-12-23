#pragma once
// 1.133: «Posa'l per parts»: les parts de la cançó i la variació del patró que anirà a cadascuna. Es pot canviar o saltar
// qualsevol part abans de posar res.
#include "Controls.h"
#include "Dibuix.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"
#include <mibase/Edicio.h>
#include <mibase/PatronsPerParts.h>

class LlistaPerParts : public juce::Component
{
public:
    std::function<void (const std::vector<mibase::guitarra::TrosPart>&)> onPosa;
    std::function<void()> onTanca;

    LlistaPerParts()
    {
        addAndMakeVisible (vista);
        vista.setViewedComponent (&files, false);
        vista.setScrollBarsShown (true, false);
        addAndMakeVisible (btPosa);
        addAndMakeVisible (btTanca);
        btPosa.onClick = [this]
        {
            std::vector<mibase::guitarra::TrosPart> v;
            for (auto* f : fila) v.push_back (f->tros);
            if (onPosa) onPosa (v);
        };
        btTanca.onClick = [this] { if (onTanca) onTanca(); };
    }

    void obre (const juce::String& nomPatro, std::vector<mibase::guitarra::TrosPart> v)
    {
        nom = nomPatro;
        fila.clear();
        for (auto& t : v)
        {
            auto* f = fila.add (new Fila (t));
            files.addAndMakeVisible (f);
            f->onCanvi = [this] { quants(); };
        }
        quants();
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::superficie);
        auto r = getLocalBounds();
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (16.0f, true));
        g.drawFittedText ("Posa'l per parts: "_ca + nom, r.removeFromTop (24), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (tema::textMig);
        g.setFont (dibuix::lletra (12.0f));
        g.drawFittedText ("Cada part de la cançó, amb la seva variació. Canvia la que vulguis o destria-la. Els patrons amb cadenat no es toquen, i amb un sol Ctrl+Z es desfà tot."_ca,
                          r.removeFromTop (34), juce::Justification::topLeft, 2, 0.9f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromTop (62);
        auto baix = r.removeFromBottom (30);
        btPosa.setBounds (baix.removeFromRight (150));
        baix.removeFromRight (6);
        btTanca.setBounds (baix.removeFromRight (100));
        r.removeFromBottom (8);
        vista.setBounds (r);
        const int h = 32, w = r.getWidth() - (fila.size() * h > r.getHeight() ? vista.getScrollBarThickness() : 0);
        files.setSize (w, fila.size() * h);
        for (int i = 0; i < fila.size(); ++i) fila[i]->setBounds (0, i * h, w, h - 4);
    }

private:
    struct Fila : public juce::Component
    {
        explicit Fila (const mibase::guitarra::TrosPart& t) : tros (t)
        {
            addAndMakeVisible (sel);
            sel.setLlum (vintage::ledGroc);
            sel.setTriat ((int) t.variacio);
            sel.setEnabled (t.posa);
            sel.onCanvi = [this] (int v) { tros.variacio = (mibase::PartCanco) v; };
        }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds();
            auto c = r.removeFromLeft (28).toFloat().withSizeKeepingCentre (16.0f, 16.0f);
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.fillRoundedRectangle (c, 3.0f);
            g.setColour (tros.posa ? tema::accent : tema::linia2);
            g.drawRoundedRectangle (c, 3.0f, 1.2f);
            if (tros.posa)
            {
                juce::Path p;
                p.startNewSubPath (c.getX() + 4.0f, c.getCentreY());
                p.lineTo (c.getX() + 7.0f, c.getBottom() - 4.5f);
                p.lineTo (c.getRight() - 3.5f, c.getY() + 4.5f);
                g.strokePath (p, juce::PathStrokeType (2.0f));
            }
            auto t = r.withRight (sel.getX() - 6);
            g.setColour (tros.posa ? tema::text : tema::suau);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText (juce::String::fromUTF8 (tros.nom.c_str()), t.removeFromTop (15), juce::Justification::centredLeft, true);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.5f));
            const int a = mibase::edicio::numCompas ((int) std::floor (tros.compasIni + 1.0e-6)), b = mibase::edicio::numCompas ((int) std::ceil (tros.compasFi - 1.0e-6)) - 1;
            g.drawText (b > a ? "compassos "_ca + juce::String (a) + " a " + juce::String (b) : "compàs "_ca + juce::String (a), t, juce::Justification::centredLeft, true);
        }
        void resized() override { sel.setBounds (getLocalBounds().removeFromRight (330).reduced (0, 1)); }
        void mouseDown (const juce::MouseEvent&) override
        {
            tros.posa = ! tros.posa;
            sel.setEnabled (tros.posa);
            repaint();
            if (onCanvi) onCanvi();
        }
        mibase::guitarra::TrosPart tros;
        std::function<void()> onCanvi;
        Segmentat sel { { "Original", "Estrofa", "Pont", "Tornada", "C" } };
    };

    void quants()
    {
        int n = 0;
        for (auto* f : fila) if (f->tros.posa) ++n;
        btPosa.setEnabled (n > 0);
        btPosa.setButtonText (n == 1 ? "Posa'l a 1 part"_ca : "Posa'l a "_ca + juce::String (n) + " parts");
    }

    juce::String nom;
    juce::OwnedArray<Fila> fila;
    juce::Component files;
    juce::Viewport vista;
    Boto btPosa { "Posa'l", std::nullopt, Boto::Estil::Primari };
    Boto btTanca { juce::String::fromUTF8 ("Cancel·la"), std::nullopt, Boto::Estil::Secundari };
};
