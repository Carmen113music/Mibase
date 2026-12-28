#pragma once

// 1.87: l'editor d'estructura del Lector. Ocupa tota la finestra del Song Creator: l'ona de la cançó amb zoom, els
// compassos, les parts a sobre i un capçal per escoltar-la on vulguis (amb un clic de claqueta si es vol). Les parts
// s'esborren (Supr), es creen seleccionant compassos i posant-hi el nom, i els límits s'arrosseguen. Amb les
// «banderetes de l'u» es corregeixen els compassos de tota la cançó.

#include "Controls.h"
#include "Text.h"
#include "Dibuix.h"
#include "Tema.h"

#include <mibase/Bateria.h>
#include <mibase/EditaEstructura.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <functional>
#include <mibase/LectorMetrica.h>
#include <mibase/TempoTap.h>
#include <memory>
#include <optional>

class EditorEstructura : public juce::Component, private juce::Timer
{
public:
    struct Dades
    {
        juce::String titol;
        juce::File fitxer;
        mibase::estructura::Parts parts;
        std::vector<double> compassos;                       // on comença cada compàs (n + 1)
        std::optional<mibase::lector::DadesCanco> sentit;   // el que es va sentir (per a les banderetes); pot no haver-n'hi
        int desplacament = 0;
        std::vector<mibase::lector::AjustU> ajustos;
        std::vector<double> banderetes;   // 1.89
        double bpmGraella = 0.0;          // 1.89: 0 = els compassos segueixen els cops de la cançó
        int tempsPerCompas = 4;           // 1.99: per dibuixar els temps i fer el clic
        std::optional<mibase::lector::DadesCanco> cru;   // 1.145: com «sentit», però amb els temps tal com els va trobar el Lector
        double factorTemps = 1.0;
        mibase::tap::Nodes tempsTap;
        std::string compas;
        std::vector<double> talls;   // 1.146: on torna a començar l'u
    };
    struct Resultat
    {
        mibase::estructura::Parts parts;
        std::vector<double> compassos;
        bool graellaCanviada = false;
        int desplacament = 0;
        std::vector<mibase::lector::AjustU> ajustos;
        std::vector<double> banderetes;
        double bpmGraella = 0.0;
        double factorTemps = 1.0;   // 1.106.3: si el tempo fix és el doble, la meitat, ×3/2 o ×2/3 dels temps, s'han refet els temps
        mibase::tap::Nodes tempsTap;   // 1.145: els temps picats (buit: els del Lector)
        double bpm = 0.0;
        std::vector<double> talls;   // 1.146
    };

    std::function<void (std::shared_ptr<mibase::bateria::Mostra>)> escolta;   // nullptr: atura
    std::function<void (const Resultat&)> onDesa;
    std::function<void()> onTanca;
    std::function<juce::Colour (const mibase::lector::Seccio&)> colorPart;
    std::vector<juce::String> noms { "Intro", "Estrofa", "Pont", "Tornada", "C", "Solo", "Interludi", "Final", "D", "E", "F" };   // 1.133: D, E, F

    explicit EditorEstructura (Dades d) : dades (std::move (d))
    {
        parts = dades.parts;
        compassos = dades.compassos;
        desplacament = dades.desplacament;
        ajustos = dades.ajustos;
        banderetes = dades.banderetes;   // 1.89 (abans, les àncores)
        if (banderetes.empty() && dades.bpmGraella <= 0.0)
            for (auto& a : dades.ajustos) if (a.cap >= 0.0) banderetes.push_back (a.cap);   // 1.88: les banderetes desades
        bpmGraella = dades.bpmGraella;
        tempsTap = dades.tempsTap;
        talls = dades.talls;
        factorCanvi = dades.factorTemps;
        // 1.89: el tempo (amb decimals)
        edBpm.setJustification (juce::Justification::centred);
        edBpm.setFont (dibuix::lletra (13.0f, true));
        edBpm.setInputRestrictions (7, "0123456789.,");
        edBpm.setColour (juce::TextEditor::backgroundColourId, tema::superficie2);
        edBpm.setColour (juce::TextEditor::textColourId, tema::text);
        edBpm.setColour (juce::TextEditor::outlineColourId, tema::linia2);
        edBpm.onReturnKey = [this] { posaBpm (edBpm.getText().replaceCharacter (',', '.').getDoubleValue()); grabKeyboardFocus(); };
        edBpm.onFocusLost = [this] { mostraBpm(); };
        edBpm.setTooltip ("Tempo amb decimals: els compassos passen a ser tots iguals, a partir de la (primera) bandereta. Prem Retorn"_ca);
        addAndMakeVisible (edBpm);
        for (auto* b : { &btTap, &btBpmMenys, &btBpmMes, &btBpmBanderetes, &btBpmLliure })
        {
            b->setMidaText (12.0f);
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }
        btBpmMenys.onClick = [this] { posaBpm (bpmAra() - (juce::ModifierKeys::currentModifiers.isShiftDown() ? 0.1 : 0.01)); };
        btBpmMes.onClick = [this] { posaBpm (bpmAra() + (juce::ModifierKeys::currentModifiers.isShiftDown() ? 0.1 : 0.01)); };
        btBpmBanderetes.onClick = [this]
        {
            const double b = mibase::estructura::bpmDeBanderetes (banderetes, bpmAra(), dades.tempsPerCompas);
            if (b > 0.0) posaBpm (b);
        };
        btBpmLliure.onClick = [this]
        {
            desaPerDesfer();
            bpmGraella = 0.0;
            if (! tempsTap.empty()) { tempsTap.clear(); factorCanvi = 1.0; refaSentit(); }   // 1.145
            refaGraella();
            mostraBpm();
        };
        btTap.setTriggeredOnMouseDown (true);   // 1.145: compta quan es prem, no quan es deixa anar
        btTap.onClick = [this] { toc(); grabKeyboardFocus(); };
        btTap.setTooltip ("Mentre sona la cançó, pica cada temps (aquí o amb la tecla T) començant per l'u d'un compàs. Mibase ho ajusta als cops de la gravació"_ca);
        btBpmMenys.setTooltip ("-0,01 bpm (amb Maj, -0,1)"_ca);
        btBpmMes.setTooltip ("+0,01 bpm (amb Maj, +0,1)"_ca);
        btBpmBanderetes.setTooltip ("El tempo exacte entre la primera i l'última bandereta (posa'n dues, ben separades)"_ca);
        btBpmLliure.setTooltip ("Els compassos tornen a seguir els cops que va trobar el Lector (sense tempo fix ni TAP)"_ca);
        setWantsKeyboardFocus (true);
        // 1.88: el volum de la cançó i el de la claqueta (si la cançó és molt forta, la claqueta no se sent)
        for (auto* sl : { &volCanco, &volClaqueta })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            sl->setRange (0.0, 1.0, 0.01);
            sl->setWantsKeyboardFocus (false);
            sl->setColour (juce::Slider::trackColourId, tema::accent);
            sl->setColour (juce::Slider::thumbColourId, tema::text);
            sl->setColour (juce::Slider::backgroundColourId, tema::linia);
            sl->onDragEnd = [this] { if (sonant) playDes (posicio()); grabKeyboardFocus(); };
            addAndMakeVisible (sl);
        }
        volCanco.setValue (0.7, juce::dontSendNotification);
        volClaqueta.setValue (0.6, juce::dontSendNotification);
        volCanco.setTooltip ("Volum de la cançó"_ca);
        volClaqueta.setTooltip ("Volum de la claqueta"_ca);
        for (auto* b : { &btPlay, &btClic, &btMenys, &btMes, &btTot, &btDesfes, &btCancela, &btDesa })
        {
            b->setMidaText (12.5f);
            b->setWantsKeyboardFocus (false);   // l'espai és per escoltar, no per prémer el botó
            addAndMakeVisible (b);
        }
        btClic.setClickingTogglesState (true);
        btClic.setLlum (tema::accent);
        btPlay.onClick = [this] { commutaPlay(); };
        btClic.onClick = [this] { if (sonant) playDes (posicio()); grabKeyboardFocus(); };
        btMenys.onClick = [this] { zoom (0.5, getWidth() / 2); };
        btMes.onClick = [this] { zoom (2.0, getWidth() / 2); };
        btTot.onClick = [this] { veuTot(); };
        btDesfes.onClick = [this] { desfes(); };
        btCancela.onClick = [this] { tanca (false); };
        btDesa.onClick = [this] { tanca (true); };
        btClic.setTooltip ("Claqueta: un clic a cada temps (més fort a l'u) mentre escoltes"_ca);
        btTot.setTooltip ("Tota la cançó a la pantalla"_ca);
        mostraBpm();
        carregaAudio();
        startTimerHz (30);
    }

    ~EditorEstructura() override
    {
        *viu = false;
        aturaSo();
    }

    // ---- dibuix ------------------------------------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::fons);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (15.0f, true));
        g.drawText ("Estructura: "_ca + dades.titol, zTitol, juce::Justification::centredLeft, true);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (12.0f));
        g.drawText (textInfo(), zInfo, juce::Justification::centredLeft, true);
        g.setColour (tema::suau);
        g.drawText ("Tempo"_ca, edBpm.getBounds().translated (-52, 0).withWidth (48), juce::Justification::centredRight, false);
        g.drawText (bpmGraella > 0.0 ? "(ara: tempo fix)"_ca : "(ara: segueix els cops)"_ca, btBpmLliure.getBounds().translated (btBpmLliure.getWidth() + 8, 0).withWidth (120),
                    juce::Justification::centredLeft, false);
        g.drawText ("Cançó"_ca, volCanco.getBounds().translated (-56, 0).withWidth (52), juce::Justification::centredRight, false);
        g.drawText ("Claqueta"_ca, volClaqueta.getBounds().translated (-66, 0).withWidth (62), juce::Justification::centredRight, false);

        // regla
        g.setColour (tema::superficie);
        g.fillRect (zRegla);
        g.setFont (dibuix::lletra (10.5f));
        const int n = numCompassos();
        int pas = 1;
        while (pas < 64 && pxCompas() * pas < 34.0) pas *= 2;
        for (int k = 0; k < n; k += pas)
        {
            const int x = xDe (compassos[(size_t) k]);
            if (x < zOna.getX() - 40 || x > zOna.getRight()) continue;
            g.setColour (tema::suau);
            g.drawText (juce::String (k + 1), x + 3, zRegla.getY(), 40, zRegla.getHeight(), juce::Justification::centredLeft, false);
            g.setColour (tema::linia2);
            g.drawVerticalLine (x, (float) zRegla.getY(), (float) zRegla.getBottom());
        }

        // parts
        g.setColour (juce::Colour (0xff121216));
        g.fillRect (zParts);
        g.saveState();
        g.reduceClipRegion (zParts);
        for (int i = 0; i < (int) parts.size(); ++i)
        {
            const auto z = zonaPart (i);
            if (z.getRight() < zParts.getX() || z.getX() > zParts.getRight()) continue;
            const auto& s = parts[(size_t) i];
            const auto c = colorPart ? colorPart (s) : tema::accent;
            g.setColour (c.withAlpha (i == triada ? 0.7f : 0.38f));
            g.fillRoundedRectangle (z.toFloat().reduced (1.0f), 4.0f);
            if (i == triada) { g.setColour (tema::text); g.drawRoundedRectangle (z.toFloat().reduced (1.0f), 4.0f, 1.5f); }
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.5f, true));
            g.drawFittedText (S (s.nom), z.reduced (6, 4).removeFromTop (18), juce::Justification::topLeft, 1, 0.7f);
            g.setFont (dibuix::lletra (10.5f));
            g.setColour (tema::textMig);
            g.drawText (juce::String (s.compasFi - s.compasIni), z.reduced (6, 4), juce::Justification::bottomLeft, false);
        }
        if (const int l = limitArrossegat >= 0 ? limitArrossegat : limitSobre; l >= 0 && l + 1 < (int) parts.size())
        {
            g.setColour (tema::accent);
            const int x = zonaPart (l + 1).getX();
            g.fillRect (x - 1, zParts.getY(), 3, zParts.getHeight());
        }
        g.restoreState();

        // ona
        g.setColour (juce::Colour (0xff101014));
        g.fillRect (zOna);
        g.saveState();
        g.reduceClipRegion (zOna);
        // la selecció
        if (selA >= 0 && selB > selA)
        {
            g.setColour (tema::accent.withAlpha (0.18f));
            const int xa = xDe (compassos[(size_t) selA]), xb = xDe (compassos[(size_t) juce::jmin (selB, n)]);
            g.fillRect (xa, zOna.getY(), xb - xa, zOna.getHeight());
        }
        // els temps i els compassos
        for (int k = 0; k < n; ++k)
        {
            const double a = compassos[(size_t) k], b = compassos[(size_t) k + 1];
            const int x = xDe (a);
            if (xDe (b) < zOna.getX() || x > zOna.getRight()) continue;
            if (partit (k)) { g.setColour (tema::guitarra.withAlpha (0.16f)); g.fillRect (x, zOna.getY(), xDe (b) - x, zOna.getHeight()); }   // 1.146
            g.setColour (tema::linia2);
            g.drawVerticalLine (x, (float) zOna.getY(), (float) zOna.getBottom());
            if (pxCompas() > 40.0)
            {
                g.setColour (tema::linia.withAlpha (0.7f));
                const auto te = tempsDe (k);
                for (size_t j = 1; j < te.size(); ++j) g.drawVerticalLine (xDe (te[j]), (float) zOna.getY(), (float) zOna.getBottom());
            }
        }
        pintaOna (g);
        // 1.146: on torna a començar l'u, i què queda al compàs partit
        for (double t : talls)
        {
            const int x = xDe (t);
            g.setColour (tema::guitarra);
            g.fillRect (x, zOna.getY(), 2, zOna.getHeight());
            juce::Path p;
            p.addTriangle ((float) x + 2.0f, (float) zOna.getY() + 16.0f, (float) x + 14.0f, (float) zOna.getY() + 22.0f, (float) x + 2.0f, (float) zOna.getY() + 28.0f);
            g.fillPath (p);
        }
        g.setFont (dibuix::lletra (11.5f, true));
        for (int k = 0; k < n; ++k)
            if (partit (k))
            {
                g.setColour (tema::guitarra);
                g.drawText (nomPartit (k), xDe (compassos[(size_t) k + 1]) - 104, zOna.getBottom() - 20, 100, 16, juce::Justification::centredRight, false);
            }
        // les banderetes de l'u
        for (double t : banderetes)
        {
            const int x = xDe (t);
            g.setColour (tema::veu);
            g.fillRect (x, zOna.getY(), 2, zOna.getHeight());
            juce::Path p;
            p.addTriangle ((float) x + 2.0f, (float) zOna.getY(), (float) x + 14.0f, (float) zOna.getY() + 6.0f, (float) x + 2.0f, (float) zOna.getY() + 12.0f);
            g.fillPath (p);
        }
        // el capçal
        {
            const int x = xDe (posicio());
            g.setColour (tema::text);
            g.fillRect (x, zOna.getY(), 2, zOna.getHeight());
        }
        if (! carregat)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (13.0f));
            g.drawText (errorAudio.isNotEmpty() ? errorAudio : "Llegint la cançó..."_ca, zOna, juce::Justification::centred, false);
        }
        g.restoreState();
        {
            // el capçal també a la regla i a les parts
            const int x = xDe (posicio());
            g.setColour (tema::text.withAlpha (0.6f));
            g.fillRect (x, zRegla.getY(), 1, zParts.getBottom() - zRegla.getY());
        }

        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.5f));
        g.drawFittedText ("Espai: escolta / atura \xc2\xb7 clic a l'ona: mou el capçal \xc2\xb7 arrossega a l'ona: tria compassos i posa-hi el nom "_ca
                          "\xc2\xb7 clic a una part: tria-la (Supr l'esborra; I, E, P, T, C, S, N, F li canvien el nom) \xc2\xb7 arrossega els límits "_ca
                          "\xc2\xb7 T (mentre sona): TAP a cada temps, començant per l'u \xc2\xb7 U: bandereta de l'u \xc2\xb7 M: aquí torna a començar l'u, després de mig compàs o d'un temps mort (o botó dret a l'ona) \xc2\xb7 \xe2\x86\x90 \xe2\x86\x92: un compàs \xc2\xb7 roda: desplaça; Ctrl+roda: zoom \xc2\xb7 Ctrl+Z: desfés"_ca,
                          zAjuda, juce::Justification::centredLeft, 2, 0.9f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        auto dalt = r.removeFromTop (34);
        btDesa.setBounds (dalt.removeFromRight (110));
        dalt.removeFromRight (6);
        btCancela.setBounds (dalt.removeFromRight (btCancela.ampladaIdeal()));
        dalt.removeFromRight (16);
        btDesfes.setBounds (dalt.removeFromRight (btDesfes.ampladaIdeal()));
        dalt.removeFromRight (16);
        btTot.setBounds (dalt.removeFromRight (btTot.ampladaIdeal()));
        dalt.removeFromRight (4);
        btMes.setBounds (dalt.removeFromRight (34));
        dalt.removeFromRight (4);
        btMenys.setBounds (dalt.removeFromRight (34));
        dalt.removeFromRight (16);
        btClic.setBounds (dalt.removeFromRight (btClic.ampladaIdeal()));
        dalt.removeFromRight (6);
        btPlay.setBounds (dalt.removeFromRight (110));
        dalt.removeFromRight (12);
        zTitol = dalt;
        r.removeFromTop (4);
        zInfo = r.removeFromTop (20);
        r.removeFromTop (4);
        {
            auto v = r.removeFromTop (26);   // 1.89: el tempo i els volums
            auto t = v;
            t.removeFromLeft (56);
            edBpm.setBounds (t.removeFromLeft (80));
            t.removeFromLeft (6);
            btTap.setBounds (t.removeFromLeft (58));   // 1.145
            t.removeFromLeft (6);
            btBpmMenys.setBounds (t.removeFromLeft (btBpmMenys.ampladaIdeal()));
            t.removeFromLeft (4);
            btBpmMes.setBounds (t.removeFromLeft (btBpmMes.ampladaIdeal()));
            t.removeFromLeft (10);
            btBpmBanderetes.setBounds (t.removeFromLeft (btBpmBanderetes.ampladaIdeal()));
            t.removeFromLeft (6);
            btBpmLliure.setBounds (t.removeFromLeft (btBpmLliure.ampladaIdeal()));
            volClaqueta.setBounds (v.removeFromRight (130));
            v.removeFromRight (76);
            volCanco.setBounds (v.removeFromRight (130));
        }
        r.removeFromTop (6);
        zAjuda = r.removeFromBottom (36);
        r.removeFromBottom (6);
        zRegla = r.removeFromTop (20);
        zParts = r.removeFromTop (54);
        r.removeFromTop (4);
        zOna = r;
        if (pxSeg <= 0.0) veuTot();
    }

    // ---- ratolí ------------------------------------------------------------------------------------------------------
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const auto p = e.getPosition();
        arrossegaSel = false;
        if (zParts.contains (p))
        {
            if (const int l = limitA (p); l >= 0) { desaPerDesfer(); limitArrossegat = l; return; }
            triada = partA (p.x);
            selA = selB = -1;
            if (e.mods.isPopupMenu() && triada >= 0) menuNom (triada, -1, -1);
            else if (e.getNumberOfClicks() > 1 && triada >= 0) menuNom (triada, -1, -1);
            repaint();
            return;
        }
        if (const int i = tallA (p); i >= 0 && ! e.mods.isPopupMenu()) { tallArrossegat = i; tallMogut = false; return; }   // 1.146
        if (zOna.contains (p) || zRegla.contains (p))
        {
            if (e.mods.isPopupMenu()) { menuOna (tDe (p.x)); return; }
            iniciArrossega = p.x;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (limitArrossegat >= 0)
        {
            mibase::estructura::mouLimit (parts, limitArrossegat, compasA (e.x, true));
            repaint();
            return;
        }
        if (tallArrossegat >= 0)   // 1.146
        {
            if (! tallMogut && std::abs (e.getDistanceFromDragStartX()) < 3) return;
            if (! tallMogut) desaPerDesfer();
            tallMogut = true;
            talls[(size_t) tallArrossegat] = juce::jlimit (compassos.front() + 0.05, durada(), tDe (e.x));
            repaint();
            return;
        }
        if (iniciArrossega >= 0 && std::abs (e.x - iniciArrossega) > 4)
        {
            arrossegaSel = true;
            const int a = compasA (juce::jmin (iniciArrossega, e.x), false), b = compasA (juce::jmax (iniciArrossega, e.x), false) + 1;
            selA = juce::jlimit (0, numCompassos() - 1, a);
            selB = juce::jlimit (selA + 1, numCompassos(), b);
            triada = -1;
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (limitArrossegat >= 0) { limitArrossegat = -1; repaint(); return; }
        if (tallArrossegat >= 0) { tallArrossegat = -1; if (tallMogut) refaGraella(); return; }   // 1.146
        if (iniciArrossega >= 0)
        {
            iniciArrossega = -1;
            if (arrossegaSel && selA >= 0) { menuNom (-1, selA, selB); return; }
            // un clic: el capçal hi va (i, si sonava, continua sonant des d'allà)
            selA = selB = -1;
            const double t = juce::jlimit (0.0, durada(), tDe (e.x));
            if (sonant) playDes (t); else posAturat = t;
            repaint();
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int l = zParts.contains (e.getPosition()) ? limitA (e.getPosition()) : -1;
        if (l != limitSobre) { limitSobre = l; repaint (zParts); }
        setMouseCursor (l >= 0 || tallA (e.getPosition()) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isCtrlDown() || e.mods.isCommandDown()) { zoom (w.deltaY > 0 ? 1.25 : 0.8, e.x); return; }
        const double d = (std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : -w.deltaY) * 220.0 / pxSeg;
        iniciVista = juce::jlimit (0.0, juce::jmax (0.0, durada() - zOna.getWidth() / pxSeg), iniciVista + d);
        repaint();
    }

    // ---- teclat ------------------------------------------------------------------------------------------------------
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::spaceKey) { commutaPlay(); return true; }
        if ((k.getKeyCode() == 'Z' || k.getKeyCode() == 'z') && k.getModifiers().isCommandDown()) { desfes(); return true; }
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
        {
            if (triada >= 0 && parts.size() > 1)
            {
                desaPerDesfer();
                mibase::estructura::esborra (parts, triada);
                triada = -1;
                repaint();
            }
            return true;
        }
        if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey)
        {
            const int c = compasDeTemps (posicio() + 1e-3) + (k == juce::KeyPress::rightKey ? 1 : (std::abs (posicio() - compassos[(size_t) compasDeTemps (posicio() + 1e-3)]) < 0.05 ? -1 : 0));
            const double t = compassos[(size_t) juce::jlimit (0, numCompassos(), c)];
            if (sonant) playDes (t); else posAturat = t;
            assegura (t);
            repaint();
            return true;
        }
        if (k == juce::KeyPress::homeKey) { if (sonant) playDes (0.0); else posAturat = 0.0; iniciVista = 0.0; repaint(); return true; }
        if (k == juce::KeyPress::escapeKey) { selA = selB = -1; triada = -1; repaint(); return true; }
        const auto c = (juce::juce_wchar) juce::CharacterFunctions::toUpperCase (k.getTextCharacter());
        if (c == 'M') { const double t = posicio(); posaTall (sonant ? copProper (t, 0.18, 0.04) : copProper (t, 0.06, 0.06)); return true; }   // 1.146
        if (c == 'U') { afegeixBandereta (posicio()); return true; }
        if (c == 'T' && (sonant ? ! (selB > selA && selA >= 0) : selA < 0 && triada < 0))   // 1.145: TAP (amb compassos triats, Tornada)
        {
            if (! teclaTap) toc();   // mantenir-la premuda només és un toc
            teclaTap = true;
            return true;
        }
        const char* lletres = "IEPTCSNF";
        for (int i = 0; i < 8; ++i)
            if (c == (juce::juce_wchar) lletres[i]) { posaNom (noms[(size_t) i]); return true; }
        return false;
    }

    bool keyStateChanged (bool) override
    {
        if (teclaTap && ! juce::KeyPress::isKeyCurrentlyDown ('T') && ! juce::KeyPress::isKeyCurrentlyDown ('t')) teclaTap = false;
        return false;
    }

private:
    Dades dades;
    mibase::estructura::Parts parts;
    std::vector<double> compassos;
    int desplacament = 0;
    std::vector<mibase::lector::AjustU> ajustos;
    std::vector<double> banderetes;
    bool graellaCanviada = false;
    struct Pas { mibase::estructura::Parts parts; std::vector<double> compassos, banderetes; int desplacament; std::vector<mibase::lector::AjustU> ajustos; bool graella; double bpm; double factor = 1.0; mibase::tap::Nodes tap; std::vector<double> talls; };
    double factorCanvi = 1.0;           // 1.106.3: el canvi de tempo (×2, /2...) respecte dels temps del Lector o del TAP
    mibase::tap::Nodes tempsTap;        // 1.145
    std::vector<double> talls;          // 1.146
    void refaSentit()
    {
        if (! dades.cru.has_value()) return;
        auto d = *dades.cru;
        mibase::tap::posaTemps (d, tempsTap);
        if (std::abs (factorCanvi - 1.0) > 1e-9) mibase::lector::canviaTempo (d, factorCanvi);
        mibase::lector::posaMetrica (d, dades.compas);
        dades.sentit = std::move (d);
    }
    std::vector<Pas> historial;

    juce::AudioBuffer<float> audio;
    double fs = 44100.0;
    std::vector<std::pair<float, float>> pics;   // mínim i màxim cada 1/200 s
    static constexpr double picsPerSeg = 200.0;
    bool carregat = false;
    juce::String errorAudio;
    std::shared_ptr<std::atomic<bool>> viu = std::make_shared<std::atomic<bool>> (true);

    double pxSeg = 0.0, iniciVista = 0.0;
    bool sonant = false;
    double posAturat = 0.0, t0Play = 0.0, fiPlay = 0.0;
    juce::uint32 msPlay = 0;

    int triada = -1, selA = -1, selB = -1, limitSobre = -1, limitArrossegat = -1, iniciArrossega = -1;
    bool arrossegaSel = false;

    Boto btPlay { "Escolta", dibuix::Icona::Play, Boto::Estil::Primari };
    Boto btClic { "Claqueta", dibuix::Icona::Metronom, Boto::Estil::Tecla };
    Boto btMenys { "-", std::nullopt, Boto::Estil::Secundari };
    Boto btMes { "+", std::nullopt, Boto::Estil::Secundari };
    Boto btTot { "Tota", std::nullopt, Boto::Estil::Secundari };
    Boto btDesfes { "Desfés"_ca, dibuix::Icona::Desfes, Boto::Estil::Secundari };
    Boto btCancela { "Cancel·la"_ca, std::nullopt, Boto::Estil::Secundari };
    Boto btDesa { "Desa", std::nullopt, Boto::Estil::Primari };
    juce::Slider volCanco, volClaqueta;
    juce::TextEditor edBpm;   // 1.89
    Boto btTap { "TAP", std::nullopt, Boto::Estil::Primari };   // 1.145
    Boto btBpmMenys { "-0,01", std::nullopt, Boto::Estil::Secundari };
    Boto btBpmMes { "+0,01", std::nullopt, Boto::Estil::Secundari };
    Boto btBpmBanderetes { "Tempo de les banderetes", std::nullopt, Boto::Estil::Secundari };
    Boto btBpmLliure { "Segueix la cançó"_ca, std::nullopt, Boto::Estil::Secundari };
    double bpmGraella = 0.0;

    double bpmAra() const { return bpmGraella > 0.0 ? bpmGraella : bpmDelsCompassos(); }
    double bpmDelsCompassos() const   // 1.146: sense comptar els compassos partits
    {
        double s = 0.0;
        int m = 0;
        for (int k = 0; k < numCompassos(); ++k) if (! partit (k)) { s += compassos[(size_t) k + 1] - compassos[(size_t) k]; ++m; }
        return s > 0.0 ? 60.0 * dades.tempsPerCompas * m / s : 0.0;
    }
    void mostraBpm()
    {
        edBpm.setText (juce::String (bpmAra(), 2).replaceCharacter ('.', ','), false);
        btBpmBanderetes.setEnabled (banderetes.size() >= 2 && dades.sentit.has_value());
        btBpmLliure.setEnabled (bpmGraella > 0.0 || ! tempsTap.empty());
        repaint();
    }
    void posaBpm (double b)
    {
        if (! dades.sentit.has_value() || b < 20.0 || b > 400.0) { mostraBpm(); return; }
        desaPerDesfer();
        // 1.106.3: si el tempo nou és el doble, la meitat, 3/2 o 2/3 del que fan els compassos, els temps del Lector no
        // eren bons: es refan (com «x2» i «/2» de la fitxa) i així el nombre de compassos és el bo
        const double ara = bpmDelsCompassos();
        bool refets = false;
        if (ara > 0.0 && dades.cru.has_value())
            for (double x : { 2.0, 0.5, 1.5, 2.0 / 3.0 })
                if (std::abs (b / ara / x - 1.0) < 0.035)
                {
                    factorCanvi *= x;
                    refaSentit();
                    refets = true;
                    break;
                }
        // 1.145: si amb aquest tempo la cançó té més o menys compassos dels que hi ha, es refan des de zero (si no, no arribarien al final)
        if (! refets && ara > 0.0 && dades.cru.has_value() && std::abs (b / ara - 1.0) * numCompassos() > 0.75)
        {
            const double ref = ! banderetes.empty() ? *std::min_element (banderetes.begin(), banderetes.end()) : compassos.front();
            if (banderetes.empty()) banderetes.push_back (ref);
            tempsTap = { { ref, 0.0 }, { ref + 6000.0 / b, 100.0 } };
            factorCanvi = 1.0;
            refaSentit();
        }
        bpmGraella = std::round (b * 100.0) / 100.0;
        refaGraella();
        mostraBpm();
    }

    // ---- 1.145: TAP ----
    mibase::tap::Atacs atacs;       // els cops de la gravació
    std::vector<double> tocs;
    bool teclaTap = false;
    double msToc = 0.0, msAvis = 0.0;
    juce::String avisTap;
    static double ms() { return juce::Time::getMillisecondCounterHiRes(); }
    void avisa (const juce::String& t) { avisTap = t; msAvis = ms(); repaint(); }

    void toc()
    {
        if (! dades.cru.has_value()) { avisa ("Per fer servir el TAP, torna a analitzar la cançó amb aquesta versió"_ca); return; }
        if (! sonant) { avisa ("TAP: prem Espai perquè soni la cançó i pica la tecla T a cada temps, començant per l'u"_ca); return; }
        const double t = posicio();
        if (! tocs.empty() && (t < tocs.back() || t - tocs.back() > 2.5)) tocs.clear();
        const bool primer = tocs.empty();
        tocs.push_back (t);
        msToc = ms();
        avisTap = {};
        if (primer && btClic.getToggleState())   // la claqueta d'ara confondria
        {
            btClic.setToggleState (false, juce::dontSendNotification);
            playDes (t);
        }
        repaint();
    }
    /** S'ha deixat de picar: el tempo i l'u, a tota la cançó. */
    void acabaTap()
    {
        const auto t = std::move (tocs);
        tocs.clear();
        if (t.size() < 2) { repaint(); return; }   // un toc sol: res
        // 1.146: si hi ha marques, només el tros on s'ha picat
        int seg = -1;
        for (int i = 0; i < (int) talls.size(); ++i) if (talls[(size_t) i] < t.front() + 0.2) seg = i;
        const double de = seg >= 0 ? talls[(size_t) seg] - 0.1 : 0.0, fins = seg + 1 < (int) talls.size() ? talls[(size_t) seg + 1] : durada();
        auto r = mibase::tap::tempo (t, atacs, fins, de);
        if (r.bo && ! r.fix && ! talls.empty()) r = mibase::tap::tempo (t, atacs, durada());
        if (t.size() < 8 || ! r.bo) { avisa ("TAP: calen com a mínim 8 tocs seguits (millor 16), començant per l'u d'un compàs"_ca); return; }
        desaPerDesfer();
        if (seg >= 0 && r.fix)   // l'u d'aquest tros, on diuen els tocs
        {
            const double c = 60.0 * dades.tempsPerCompas / r.bpm;
            talls[(size_t) seg] = r.u + c * std::round ((talls[(size_t) seg] - r.u) / c);
            if (bpmGraella > 0.0 && std::abs (r.bpm / bpmGraella - 1.0) < 0.015)   // el mateix tempo: la resta de la cançó no es toca
            {
                btClic.setToggleState (true, juce::dontSendNotification);
                refaGraella();
                avisa ("TAP: la part de després de la marca, quadrada. Escolta-ho amb la claqueta; si està bé, Desa"_ca);
                return;
            }
        }
        tempsTap = r.nodes;
        factorCanvi = 1.0;
        refaSentit();
        banderetes = { r.u };
        bpmGraella = r.fix ? r.bpm : 0.0;
        btClic.setToggleState (true, juce::dontSendNotification);   // per sentir si ha quedat clavat
        refaGraella();
        const auto b = juce::String (r.bpm, 2).replaceCharacter ('.', ',') + " bpm"_ca;
        avisa (! r.enganxat ? "TAP: "_ca + b + ". No he pogut quadrar-ho amb els cops de la gravació: comprova-ho amb la claqueta"_ca
               : r.fix ? "TAP: "_ca + b + ", a tota la cançó. Escolta-ho amb la claqueta; si està bé, Desa"_ca
                       : "TAP: uns "_ca + b + ". El tempo d'aquesta cançó es mou una mica i els compassos el segueixen. Escolta-ho amb la claqueta"_ca);
    }

    juce::Rectangle<int> zTitol, zInfo, zRegla, zParts, zOna, zAjuda;

    static juce::String S (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

    // ---- 1.146: on torna a començar l'u ----
    /** El compàs «k» és el que queda partit abans d'una marca? */
    bool partit (int k) const
    {
        if (k < 0 || k >= numCompassos()) return false;
        for (double t : talls) if (std::abs (compassos[(size_t) k + 1] - t) < 0.003) return true;
        return false;
    }
    double duradaTemps (int k) const   // d'un compàs sencer de la vora
    {
        for (int d = 0; d < numCompassos(); ++d)
            for (int j : { k + d, k - d })
                if (j >= 0 && j < numCompassos() && ! partit (j)) return (compassos[(size_t) j + 1] - compassos[(size_t) j]) / dades.tempsPerCompas;
        return 0.5;
    }
    /** On cauen els temps del compàs «k» (en un de partit, els que hi caben de debò). */
    std::vector<double> tempsDe (int k) const
    {
        const double a = compassos[(size_t) k], b = compassos[(size_t) k + 1];
        std::vector<double> r { a };
        if (! partit (k)) { for (int j = 1; j < dades.tempsPerCompas; ++j) r.push_back (a + (b - a) * j / (double) dades.tempsPerCompas); return r; }
        const double p = duradaTemps (k);
        for (int j = 1; a + j * p < b - 0.75 * p; ++j) r.push_back (a + j * p);
        return r;
    }
    juce::String nomPartit (int k) const
    {
        const double x = (compassos[(size_t) k + 1] - compassos[(size_t) k]) / duradaTemps (k);
        const bool enter = std::abs (x - std::round (x)) < 0.06;
        if (enter && dades.tempsPerCompas == 4 && std::lround (x) == 2) return "mig compàs"_ca;
        const auto t = enter ? juce::String ((int) std::lround (x)) : juce::String (x, 1).replaceCharacter ('.', ',');
        return t + (t == "1" ? " temps sol"_ca : " temps"_ca);
    }
    /** El cop de la gravació més clar a prop de «t». */
    double copProper (double t, double abans, double despres) const
    {
        double millor = 0.25, r = t;
        for (double d = -abans; d <= despres; d += atacs.salt)
            if (const auto i = (long long) std::llround ((t + d) / atacs.salt); i >= 0 && i < (long long) atacs.v.size())
                if (const double v = atacs.v[(size_t) i] * (1.0 - 0.5 * std::abs (d) / std::max (abans, despres)); v > millor) { millor = v; r = (double) i * atacs.salt; }
        return r;
    }
    void posaTall (double t)
    {
        if (! dades.sentit.has_value() || numCompassos() < 2) return;
        if (t <= compassos.front() + 0.05 || t >= compassos[(size_t) numCompassos() - 1]) { avisa ("Aquí no hi puc posar la marca: ha de ser entre el primer compàs i l'últim"_ca); return; }
        desaPerDesfer();
        talls.erase (std::remove_if (talls.begin(), talls.end(), [t] (double x) { return std::abs (x - t) < 0.12; }), talls.end());
        talls.push_back (t);
        std::sort (talls.begin(), talls.end());
        // si el tempo ve del TAP, ara que se sap on hi ha el tall es torna a afinar, tram per tram
        if (! tempsTap.empty() && bpmGraella > 0.0 && banderetes.size() == 1 && banderetes[0] < talls.front())
        {
            std::vector<double> inicis { banderetes[0] };
            inicis.insert (inicis.end(), talls.begin(), talls.end());
            if (const double b = mibase::tap::afinaTrams (atacs, bpmGraella, inicis, durada()); b > 0.0)
            {
                bpmGraella = b;
                banderetes[0] = inicis[0];
                talls.assign (inicis.begin() + 1, inicis.end());
                tempsTap = { { inicis[0], 0.0 }, { inicis[0] + 6000.0 / b, 100.0 } };
                refaSentit();
                t = *std::min_element (talls.begin(), talls.end(), [t] (double x, double y) { return std::abs (x - t) < std::abs (y - t); });
            }
        }
        refaGraella();
        for (int k = 0; k < numCompassos(); ++k)
            if (partit (k) && std::abs (compassos[(size_t) k + 1] - t) < 0.003)
                avisa ("L'u torna a començar al compàs "_ca + juce::String (k + 2) + ". El compàs "_ca + juce::String (k + 1) + " queda partit: "_ca + nomPartit (k) + ". Escolta-ho amb la claqueta"_ca);
    }
    int tallA (juce::Point<int> p) const
    {
        if (zOna.contains (p)) for (int i = 0; i < (int) talls.size(); ++i) if (std::abs (xDe (talls[(size_t) i]) - p.x) <= 5) return i;
        return -1;
    }
    int tallArrossegat = -1;
    bool tallMogut = false;

    int numCompassos() const { return juce::jmax (0, (int) compassos.size() - 1); }
    double durada() const
    {
        const double a = audio.getNumSamples() > 0 ? audio.getNumSamples() / fs : 0.0;
        return juce::jmax (a, compassos.empty() ? 1.0 : compassos.back());
    }
    double pxCompas() const { return numCompassos() > 0 ? (compassos.back() - compassos.front()) / numCompassos() * pxSeg : 0.0; }
    int xDe (double t) const { return zOna.getX() + (int) std::lround ((t - iniciVista) * pxSeg); }
    double tDe (int x) const { return iniciVista + (x - zOna.getX()) / juce::jmax (1e-6, pxSeg); }
    int compasDeTemps (double t) const
    {
        const int n = numCompassos();
        for (int k = 0; k < n; ++k) if (t < compassos[(size_t) k + 1]) return k;
        return juce::jmax (0, n - 1);
    }
    /** El compàs sota «x»: «limit» = el límit de compàs més a prop (per a un límit entre parts). */
    int compasA (int x, bool limit) const
    {
        const double t = tDe (x);
        if (! limit) return compasDeTemps (t);
        int m = 0;
        for (int k = 1; k < (int) compassos.size(); ++k) if (std::abs (compassos[(size_t) k] - t) < std::abs (compassos[(size_t) m] - t)) m = k;
        return m;
    }
    juce::Rectangle<int> zonaPart (int i) const
    {
        const auto& s = parts[(size_t) i];
        const int n = numCompassos();
        const double a = compassos[(size_t) juce::jlimit (0, n, s.compasIni)], b = compassos[(size_t) juce::jlimit (0, n, s.compasFi)];
        return { xDe (a), zParts.getY(), juce::jmax (2, xDe (b) - xDe (a)), zParts.getHeight() };
    }
    int partA (int x) const
    {
        for (int i = 0; i < (int) parts.size(); ++i) if (zonaPart (i).getX() <= x && x < zonaPart (i).getRight()) return i;
        return -1;
    }
    int limitA (juce::Point<int> p) const
    {
        for (int i = 0; i + 1 < (int) parts.size(); ++i)
            if (parts[(size_t) i].compasFi == parts[(size_t) i + 1].compasIni && std::abs (zonaPart (i + 1).getX() - p.x) <= 5) return i;
        return -1;
    }

    juce::String textInfo() const
    {
        juce::String t = juce::String (numCompassos()) + " compassos \xc2\xb7 "_ca + juce::String ((int) parts.size()) + " parts"_ca;
        if (! tocs.empty())   // 1.145
        {
            const double b = mibase::tap::bpmDeTocs (tocs);
            return "TAP: "_ca + juce::String ((int) tocs.size()) + (tocs.size() == 1 ? " toc"_ca : " tocs"_ca)
                 + (b > 0.0 ? " \xc2\xb7 "_ca + juce::String (b, 1).replaceCharacter ('.', ',') + " bpm"_ca : juce::String())
                 + (tocs.size() < 8 ? " \xc2\xb7 continua picant..."_ca : " \xc2\xb7 quan deixis de picar, es posa a tota la cançó"_ca);
        }
        if (avisTap.isNotEmpty() && ms() - msAvis < 15000.0) return avisTap;
        const double ara = posicio();
        t << " \xc2\xb7 capçal: compàs "_ca << (compasDeTemps (ara) + 1) << " (" << juce::String (ara, 1).replaceCharacter ('.', ',') << " s)";
        if (! banderetes.empty()) t << " \xc2\xb7 " << (int) banderetes.size() << (banderetes.size() == 1 ? " bandereta de l'u"_ca : " banderetes de l'u"_ca);
        if (graellaCanviada) t << (bpmGraella > 0.0 ? " \xc2\xb7 compassos refets a tempo fix"_ca : " \xc2\xb7 compassos refets a partir de les banderetes"_ca);
        if (selA >= 0 && selB > selA) t << " \xc2\xb7 triats els compassos "_ca << (selA + 1) << "-" << selB << ": tria'n el nom (o prem la lletra)"_ca;
        return t;
    }

    void pintaOna (juce::Graphics& g)
    {
        if (pics.empty()) return;
        const float mig = (float) zOna.getCentreY(), alt = zOna.getHeight() * 0.45f;
        // 1.90: l'ona real. Amb poc zoom, els pics guardats (cada 1/200 s); quan cada píxel és més curt que un pic,
        // es llegeix el so de debò (mínim i màxim de les mostres de cada píxel) i, si hi ha menys d'una mostra per
        // píxel, es dibuixa la línia de les mostres. Es pinta com una forma contínua, no amb barres soltes.
        const int nMostres = audio.getNumSamples();
        const bool deLesMostres = nMostres > 1 && audio.getNumChannels() >= 2 && pxSeg > picsPerSeg * 0.5;
        auto mostra = [this] (int i) { return 0.5f * (audio.getSample (0, i) + audio.getSample (1, i)); };
        if (deLesMostres && fs / pxSeg < 1.5)
        {
            // molt de zoom: la línia que passa per les mostres
            juce::Path p;
            bool comencat = false;
            const int i0 = juce::jmax (0, (int) std::floor (tDe (zOna.getX()) * fs) - 1);
            const int i1 = juce::jmin (nMostres - 1, (int) std::ceil (tDe (zOna.getRight()) * fs) + 1);
            for (int i = i0; i <= i1; ++i)
            {
                const float x = (float) (zOna.getX() + (i / fs - iniciVista) * pxSeg), y = mig - mostra (i) * alt;
                if (! comencat) { p.startNewSubPath (x, y); comencat = true; }
                else p.lineTo (x, y);
            }
            g.setColour (tema::audio.withAlpha (0.9f));
            g.strokePath (p, juce::PathStrokeType (1.5f));
            return;
        }
        std::vector<float> dalt, baix;
        dalt.reserve ((size_t) zOna.getWidth());
        baix.reserve ((size_t) zOna.getWidth());
        int xIni = -1;
        for (int x = zOna.getX(); x < zOna.getRight(); ++x)
        {
            const double ta = tDe (x), tb = tDe (x + 1);
            float mn = 0.0f, mx = 0.0f;
            bool hi = false;
            if (deLesMostres)
            {
                int a = (int) std::floor (ta * fs), b = juce::jmax (a + 1, (int) std::ceil (tb * fs));
                if (b > 0 && a < nMostres)
                {
                    a = juce::jmax (0, a);
                    b = juce::jmin (nMostres, b);
                    mn = mx = mostra (a);
                    for (int i = a + 1; i < b; ++i) { const float v = mostra (i); mn = juce::jmin (mn, v); mx = juce::jmax (mx, v); }
                    hi = true;
                }
            }
            else
            {
                int a = (int) (ta * picsPerSeg), b = juce::jmax (a + 1, (int) (tb * picsPerSeg));
                if (b > 0 && a < (int) pics.size())
                {
                    a = juce::jmax (0, a);
                    b = juce::jmin ((int) pics.size(), b);
                    for (int i = a; i < b; ++i) { mn = juce::jmin (mn, pics[(size_t) i].first); mx = juce::jmax (mx, pics[(size_t) i].second); }
                    hi = true;
                }
            }
            if (! hi) { if (xIni >= 0) break; continue; }
            if (xIni < 0) xIni = x;
            dalt.push_back (mig - mx * alt);
            baix.push_back (mig - mn * alt + 1.0f);
        }
        if (xIni < 0 || dalt.empty()) return;
        juce::Path p;
        p.startNewSubPath ((float) xIni, dalt[0]);
        for (size_t i = 1; i < dalt.size(); ++i) p.lineTo ((float) xIni + (float) i, dalt[i]);
        for (size_t i = baix.size(); i-- > 0;) p.lineTo ((float) xIni + (float) i, baix[i]);
        p.closeSubPath();
        g.setColour (tema::audio.withAlpha (0.75f));
        g.fillPath (p);
    }

    // ---- vista -------------------------------------------------------------------------------------------------------
    void veuTot()
    {
        if (zOna.getWidth() <= 0) return;
        pxSeg = zOna.getWidth() / juce::jmax (1.0, durada());
        iniciVista = 0.0;
        repaint();
    }
    void zoom (double f, int x)
    {
        const double t = tDe (x);
        const double minim = zOna.getWidth() / juce::jmax (1.0, durada());
        pxSeg = juce::jlimit (minim, 40000.0, pxSeg * f);   // 1.90: fins a veure les mostres (abans, 2000)
        iniciVista = juce::jlimit (0.0, juce::jmax (0.0, durada() - zOna.getWidth() / pxSeg), t - (x - zOna.getX()) / pxSeg);
        repaint();
    }
    void assegura (double t)
    {
        const double ample = zOna.getWidth() / pxSeg;
        if (t < iniciVista || t > iniciVista + ample * 0.92)
            iniciVista = juce::jlimit (0.0, juce::jmax (0.0, durada() - ample), t - ample * 0.3);
    }

    // ---- so ----------------------------------------------------------------------------------------------------------
    void carregaAudio()
    {
        auto viu2 = viu;
        juce::Component::SafePointer<EditorEstructura> sp (this);
        const auto fitxer = dades.fitxer;
        juce::Thread::launch ([sp, viu2, fitxer]
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (fitxer));
            auto buf = std::make_shared<juce::AudioBuffer<float>>();
            auto pics = std::make_shared<std::vector<std::pair<float, float>>>();
            auto cops = std::make_shared<mibase::tap::Atacs>();   // 1.145
            double fsL = 44100.0;
            juce::String error;
            if (r == nullptr) error = "No es pot llegir el fitxer de la cançó"_ca;
            else
            {
                fsL = r->sampleRate;
                const int n = (int) r->lengthInSamples;
                buf->setSize (2, juce::jmax (1, n));
                buf->clear();
                r->read (buf.get(), 0, n, 0, true, true);
                const int pas = juce::jmax (1, (int) (fsL / picsPerSeg));
                for (int i = 0; i < n && *viu2; i += pas)
                {
                    float mn = 0.0f, mx = 0.0f;
                    for (int j = i; j < juce::jmin (n, i + pas); ++j)
                    {
                        const float v = 0.5f * (buf->getSample (0, j) + buf->getSample (1, j));
                        mn = juce::jmin (mn, v);
                        mx = juce::jmax (mx, v);
                    }
                    pics->push_back ({ mn, mx });
                }
                if (*viu2)
                {
                    std::vector<float> mono ((size_t) juce::jmax (1, n));
                    for (int i = 0; i < n; ++i) mono[(size_t) i] = 0.5f * (buf->getSample (0, i) + buf->getSample (1, i));
                    *cops = mibase::tap::atacs (mono.data(), mono.size(), fsL);
                }
            }
            if (! *viu2) return;
            juce::MessageManager::callAsync ([sp, buf, pics, cops, fsL, error]
            {
                if (sp == nullptr) return;
                sp->audio = std::move (*buf);
                sp->pics = std::move (*pics);
                sp->atacs = std::move (*cops);
                sp->fs = fsL;
                sp->errorAudio = error;
                sp->carregat = error.isEmpty();
                sp->veuTot();
            });
        });
    }

    double posicio() const
    {
        if (! sonant) return posAturat;
        return juce::jmin (fiPlay, t0Play + (juce::Time::getMillisecondCounter() - msPlay) / 1000.0);
    }

    void commutaPlay()
    {
        if (sonant) { posAturat = posicio(); aturaSo(); if (! tocs.empty()) acabaTap(); }
        else playDes (posAturat >= durada() - 0.05 ? 0.0 : posAturat);
        grabKeyboardFocus();
    }

    void aturaSo()
    {
        if (sonant && escolta) escolta (nullptr);
        sonant = false;
        btPlay.setButtonText ("Escolta");
        btPlay.setIcona (dibuix::Icona::Play);
    }

    void playDes (double t)
    {
        if (! carregat || ! escolta) return;
        if (sonant) escolta (nullptr);
        t = juce::jlimit (0.0, durada(), t);
        const int i0 = (int) std::lround (t * fs), n = juce::jmax (0, audio.getNumSamples() - i0);
        if (n <= 0) { aturaSo(); posAturat = t; return; }
        auto m = std::make_shared<mibase::bateria::Mostra>();
        m->fs = fs;
        m->L.assign (audio.getReadPointer (0) + i0, audio.getReadPointer (0) + i0 + n);
        m->R.assign (audio.getReadPointer (1) + i0, audio.getReadPointer (1) + i0 + n);
        if (const float gc = (float) std::pow (volCanco.getValue(), 1.6); gc < 0.999f)   // 1.88: el volum de la cançó
            for (size_t k = 0; k < m->L.size(); ++k) { m->L[k] *= gc; m->R[k] *= gc; }
        if (btClic.getToggleState()) posaClaqueta (*m, t);
        escolta (m);
        sonant = true;
        t0Play = t;
        fiPlay = t + n / fs;
        msPlay = juce::Time::getMillisecondCounter();
        btPlay.setButtonText ("Atura");
        btPlay.setIcona (dibuix::Icona::Atura);
    }

    /** Un clic curt a cada temps (l'u, més agut i més fort). */
    void posaClaqueta (mibase::bateria::Mostra& m, double t)
    {
        const int n = numCompassos();
        auto clic = [&] (double tt, bool u)
        {
            const auto i0 = (long long) std::llround ((tt - t) * fs);
            const double fr = u ? 1760.0 : 1175.0;
            const float g = (u ? 0.55f : 0.35f) * (float) (2.2 * std::pow (volClaqueta.getValue(), 1.6));   // 1.88: el volum de la claqueta
            const int llarg = (int) (0.035 * fs);
            for (int j = 0; j < llarg; ++j)
            {
                const long long i = i0 + j;
                if (i < 0 || i >= (long long) m.L.size()) continue;
                const float v = g * (float) (std::sin (2.0 * juce::MathConstants<double>::pi * fr * j / fs) * std::exp (-j / (0.006 * fs)));
                m.L[(size_t) i] += v;
                m.R[(size_t) i] += v;
            }
        };
        for (int k = 0; k < n; ++k)
        {
            if (compassos[(size_t) k + 1] < t) continue;
            const auto te = tempsDe (k);   // 1.146
            for (size_t j = 0; j < te.size(); ++j) clic (te[j], j == 0);
        }
    }

    void timerCallback() override
    {
        if (! tocs.empty() && ms() - msToc > 1800.0) acabaTap();   // 1.145
        if (avisTap.isNotEmpty() && ms() - msAvis > 15000.0) { avisTap = {}; repaint(); }
        if (sonant)
        {
            if (posicio() >= fiPlay - 1e-3) { posAturat = fiPlay; aturaSo(); }
            else assegura (posicio());
            repaint();
        }
    }

    // ---- canvis ------------------------------------------------------------------------------------------------------
    void desaPerDesfer()
    {
        historial.push_back ({ parts, compassos, banderetes, desplacament, ajustos, graellaCanviada, bpmGraella, factorCanvi, tempsTap, talls });
        if (historial.size() > 100) historial.erase (historial.begin());
    }
    void desfes()
    {
        if (historial.empty()) return;
        const auto p = historial.back();
        historial.pop_back();
        parts = p.parts; compassos = p.compassos; banderetes = p.banderetes; desplacament = p.desplacament; ajustos = p.ajustos; graellaCanviada = p.graella; bpmGraella = p.bpm; talls = p.talls;
        if (std::abs (p.factor - factorCanvi) > 1e-9 || p.tap != tempsTap) { factorCanvi = p.factor; tempsTap = p.tap; refaSentit(); }   // 1.106.3
        avisTap = {};
        mostraBpm();
        triada = selA = selB = -1;
        repaint();
        grabKeyboardFocus();
    }

    /** Posa el nom: a la selecció de compassos (una part nova) o a la part triada. */
    void posaNom (const juce::String& nom)
    {
        if (selA >= 0 && selB > selA)
        {
            desaPerDesfer();
            triada = mibase::estructura::crea (parts, selA, selB, nom.toStdString());
            selA = selB = -1;
        }
        else if (triada >= 0)
        {
            desaPerDesfer();
            mibase::estructura::reanomena (parts, triada, nom.toStdString());
        }
        repaint();
    }

    void menuNom (int part, int a, int b)
    {
        juce::PopupMenu m;
        m.addSectionHeader (part >= 0 ? "Nom de la part"_ca : "Part nova: compassos "_ca + juce::String (a + 1) + "-" + juce::String (b));
        const char* lletres = "IEPTCSNF";
        for (int i = 0; i < (int) noms.size(); ++i)
            m.addItem (1 + i, noms[(size_t) i] + (i < 8 ? "   (" + juce::String::charToString ((juce::juce_wchar) lletres[i]) + ")" : juce::String()), true,
                       part >= 0 && S (parts[(size_t) part].nom) == noms[(size_t) i]);
        m.addItem (50, "Un altre nom..."_ca);
        if (part >= 0) { m.addSeparator(); m.addItem (60, "Esborra aquesta part   (Supr)"_ca, parts.size() > 1); }
        m.showMenuAsync (juce::PopupMenu::Options(), [this, sp = juce::Component::SafePointer<EditorEstructura> (this)] (int r)
        {
            if (sp == nullptr) return;
            grabKeyboardFocus();
            if (r >= 1 && r <= (int) noms.size()) posaNom (noms[(size_t) r - 1]);
            else if (r == 50)
            {
                auto* w = new juce::AlertWindow ("Nom de la part"_ca, {}, juce::MessageBoxIconType::NoIcon);
                w->addTextEditor ("nom", {});
                w->addButton ("D'acord"_ca, 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Cancel·la"_ca, 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([sp, w] (int ok)
                {
                    if (sp == nullptr || ok != 1) return;
                    const auto t = w->getTextEditorContents ("nom").trim();
                    if (t.isNotEmpty()) sp->posaNom (t);
                }), true);
            }
            else if (r == 60 && triada >= 0 && parts.size() > 1)
            {
                desaPerDesfer();
                mibase::estructura::esborra (parts, triada);
                triada = -1;
            }
            else if (r == 0) selA = selB = -1;
            repaint();
        });
    }

    void menuOna (double t)
    {
        int propera = -1;
        for (int i = 0; i < (int) banderetes.size(); ++i)
            if (std::abs (xDe (banderetes[(size_t) i]) - xDe (t)) <= 6) propera = i;
        juce::PopupMenu m;
        m.addItem (1, "Posa aquí la bandereta de l'u (el primer temps del compàs)"_ca, dades.sentit.has_value());
        if (! dades.sentit.has_value()) m.addItem (9, "(per posar banderetes, torna a analitzar la cançó amb aquesta versió)"_ca, false);
        if (propera >= 0) m.addItem (2, "Treu aquesta bandereta"_ca);
        if (! banderetes.empty()) m.addItem (3, "Treu totes les banderetes (els compassos tornen a ser els d'abans)"_ca);
        // 1.146
        const int k = compasDeTemps (t), N = dades.tempsPerCompas;
        int marca = -1;
        for (int i = 0; i < (int) talls.size(); ++i)
            if (std::abs (xDe (talls[(size_t) i]) - xDe (t)) <= 6 || (partit (k) && std::abs (talls[(size_t) i] - compassos[(size_t) k + 1]) < 0.003)) marca = i;
        m.addSeparator();
        if (dades.sentit.has_value() && k + 1 < numCompassos() && ! partit (k))
        {
            juce::PopupMenu mes;
            for (int j = 1; j < N; ++j) mes.addItem (100 + j, juce::String (j) + " temps"_ca + (N == 4 && j == 2 ? " (mig compàs)"_ca : juce::String()));
            m.addSubMenu ("Després del compàs "_ca + juce::String (k + 1) + " hi ha de més"_ca, mes);
        }
        m.addItem (5, "Aquí torna a començar l'u, després d'un temps mort   (M)"_ca, dades.sentit.has_value());
        if (marca >= 0) m.addItem (6, "Treu la marca: el compàs partit torna a ser sencer"_ca);
        m.addSeparator();
        m.addItem (4, "Escolta des d'aquí"_ca);
        m.showMenuAsync (juce::PopupMenu::Options(), [this, t, propera, k, marca, sp = juce::Component::SafePointer<EditorEstructura> (this)] (int r)
        {
            if (sp == nullptr) return;
            grabKeyboardFocus();
            if (r == 1) afegeixBandereta (t);
            else if (r == 2 && propera >= 0) { desaPerDesfer(); banderetes.erase (banderetes.begin() + propera); refaGraella(); }
            else if (r == 3) { desaPerDesfer(); banderetes.clear(); refaGraella(); }
            else if (r == 4) playDes (t);
            else if (r == 5) posaTall (copProper (t, 0.06, 0.06));
            else if (r == 6 && marca < (int) talls.size()) { desaPerDesfer(); talls.erase (talls.begin() + marca); refaGraella(); }
            else if (r > 100 && k + 1 < (int) compassos.size()) posaTall (compassos[(size_t) k + 1] + (r - 100) * duradaTemps (k));
        });
    }

    void afegeixBandereta (double t)
    {
        if (! dades.sentit.has_value()) return;
        // 1.146: amb tempo fix, una altra bandereta lluny de l'u vol dir que l'u torna a començar aquí (abans no feia res)
        if (bpmGraella > 0.0 && ! banderetes.empty() && t > *std::min_element (banderetes.begin(), banderetes.end()))
        {
            double m = 1e9;
            for (double c : compassos) m = std::min (m, std::abs (c - t));
            if (m > 0.35 * 60.0 / bpmGraella) { posaTall (t); return; }
        }
        desaPerDesfer();
        banderetes.push_back (t);
        refaGraella();
    }

    /** Els compassos nous a partir de les banderetes (les parts es queden on són, pel temps). */
    void refaGraella()
    {
        if (! dades.sentit.has_value()) return;
        int des = dades.desplacament;
        std::vector<mibase::lector::AjustU> aj;
        for (auto& a : dades.ajustos) if (a.cap < 0.0 && a.tall < 0.0) aj.push_back (a);   // sense les banderetes d'abans
        if (! banderetes.empty()) mibase::estructura::deBanderetes (*dades.sentit, banderetes, des, aj);
        if (bpmGraella > 0.0)   // 1.89: tempo fix, a partir de la primera bandereta (o de l'u d'ara)
        {
            std::vector<mibase::lector::AjustU> base;
            for (auto& a : aj) if (a.cap < 0.0) base.push_back (a);
            const auto c = mibase::estructura::compassosDe (*dades.sentit, des, base);
            double ref = banderetes.empty() ? (compassos.empty() ? (c.empty() ? 0.0 : c.front()) : compassos.front()) : *std::min_element (banderetes.begin(), banderetes.end());
            mibase::estructura::ambTempoFix (*dades.sentit, des, aj, bpmGraella, ref);
        }
        std::sort (talls.begin(), talls.end());
        for (double t : talls) { mibase::lector::AjustU a; a.segons = a.tall = t; aj.push_back (a); }   // 1.146
        const auto nous = mibase::estructura::compassosDe (*dades.sentit, des, aj);
        if (nous.size() >= 2)
        {
            parts = mibase::estructura::reubica (parts, compassos, nous);
            compassos = nous;
        }
        desplacament = des;
        ajustos = aj;
        graellaCanviada = true;
        selA = selB = -1;
        if (sonant && btClic.getToggleState()) playDes (posicio());   // la claqueta, amb els compassos nous
        mostraBpm();
        repaint();
    }

    void tanca (bool desar)
    {
        aturaSo();
        if (desar && onDesa) onDesa ({ parts, compassos, graellaCanviada, desplacament, ajustos, banderetes, bpmGraella, factorCanvi, tempsTap, bpmAra(), talls });
        if (onTanca) onTanca();
    }
};
