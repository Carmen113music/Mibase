#pragma once
// 0.50: la biblioteca de patrons de bateria (150 ritmes de 4 compassos). Una finestra a sobre de l'estudi, com els altres
// editors de patrons: a l'esquerra la llista (clic = tria, doble clic = escolta); a la dreta, la variació (estrofa, tornada…),
// les capes que es posaran (bombo, caixa, hihat, plats, toms), el dibuix del patró i els botons d'escoltar i de posar-lo.
// 1.138: com la dels instruments: es queda oberta, cada fila ensenya el ritme en petit, hi ha preferits, recents, els ritmes propis
// i els de les cançons del Lector, s'arrossega a un compàs o a una part de l'editor i «Posa'l per parts».
#include "Controls.h"
#include "Dibuix.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"
#include "FinestraBiblioteca.h"
#include "EscGlobal.h"
#include "LlistaPerParts.h"
#include "RitmesPropis.h"
#include <mibase/PatronsBateria.h>
#include <map>

class FinestraPatronsBateria : public juce::Component, public juce::DragAndDropContainer, private juce::ListBoxModel, private juce::Timer
{
public:
    using Variacio = mibase::bateria::Variacio;
    static constexpr int ampleLlista = 380, ampleDreta = 490, ampleNoms = 52, ampleCasella = 6, altFilaGraella = 15;

    /** Les notes a escoltar (a partir del tick 0). */
    std::function<void (const std::vector<mibase::Nota>&)> onEscolta;
    std::function<void()> onAtura;
    /** Posa'l a la pista. «on»: 0 tot el clip, 1 quatre compassos des del capçal, 2 vuit. Torna el text per mostrar. */
    std::function<juce::String (const mibase::bateria::PatroBat&, Variacio, unsigned capes, int on)> onPosa;
    /** Les files de la pista (per saber quina nota toca cada so). */
    std::function<std::vector<mibase::FilaBateria>()> files;
    std::function<double()> msPerTick;
    std::function<long long()> ticksCompas;
    // 1.138
    std::function<std::string()> compasCanco;   // «4/4»
    std::function<std::vector<mibase::guitarra::TrosPart>()> parts;
    std::function<juce::String (int num, unsigned capes, const std::vector<mibase::guitarra::TrosPart>&)> onPosaParts;
    std::function<void (bool refer)> onDesfes;
    /** El que s'arrossega cap al Drumpad: «mibase-ritme:<variació>:<capes>:<número>». */
    static constexpr const char* prefixArrossega = "mibase-ritme:";

    FinestraPatronsBateria()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &cerca, &selGrup, &llista, &selVariacio, &btTot, &selOn, &btEscolta, &btBucle, &btAtura, &btPosa, &selQuins, &btCompas, &btTriar, &btParts })
            addAndMakeVisible (c);
        ritmesPropis::carrega();
        cerca.setFont (dibuix::lletra (13.5f));
        cerca.setTextToShowWhenEmpty ("Cerca pel nom o per la cançó…"_ca, tema::suau);
        cerca.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.4f));
        cerca.setColour (juce::TextEditor::textColourId, tema::text);
        cerca.setColour (juce::TextEditor::outlineColourId, tema::linia2);
        cerca.onTextChange = [this] { filtra(); };
        selGrup.setLlum (vintage::ledTaronja);
        selGrup.setTriat (memoria().grup);
        selGrup.onCanvi = [this] (int g) { memoria().grup = g; filtra(); };

        llista.setModel (this);
        llista.setRowHeight (24);
        llista.setColour (juce::ListBox::backgroundColourId, juce::Colours::black.withAlpha (0.28f));
        llista.setColour (juce::ListBox::outlineColourId, tema::linia);
        llista.setOutlineThickness (1);

        selVariacio.setLlum (vintage::ledGroc);
        selVariacio.setTriat (memoria().variacio);
        selVariacio.onCanvi = [this] (int v) { memoria().variacio = v; canviat(); };
        for (int k = 0; k < mibase::bateria::numCapes; ++k)
        {
            auto* b = capes.add (new Boto (juce::String::fromUTF8 (mibase::bateria::nomCapa (k)), std::nullopt, Boto::Estil::Tecla));
            b->setLlum (colorCapa (1u << k));
            b->setTooltip ("Encès: aquesta capa es posa a la pista (i és la que se sent en escoltar). El que la pista ja tenia de les capes apagades no es toca"_ca);
            b->onClick = [this, k] { memoria().capes ^= (1u << k); canviat(); };
            addAndMakeVisible (b);
        }
        btTot.setTooltip ("Totes les capes"_ca);
        btTot.onClick = [this] { memoria().capes = mibase::bateria::CapaTot; canviat(); };
        selOn.setLlum (vintage::ledTaronja);
        selOn.setTriat (memoria().on);
        selOn.setTooltip ("On es posa: a tot el clip (repetit cada 4 compassos), 4 o 8 compassos a partir del compàs on hi ha el capçal, o el bloc triat a la línia Patrons (per canviar-li el ritme)"_ca);
        selOn.onCanvi = [this] (int o) { memoria().on = o; };

        btEscolta.setTooltip ("Escolta'l una vegada (també amb doble clic a la llista)"_ca);
        btBucle.setTooltip ("Escolta'l en bucle: si canvies de patró, de variació o de capes, se sent a la volta següent"_ca);
        btAtura.setTooltip ("Para l'escolta"_ca);
        btBucle.setLlum (tema::accent);
        btEscolta.onClick = [this] { posaBucle (false); sona(); };
        btBucle.onClick = [this] { posaBucle (! bucle); if (bucle) sona(); else if (onAtura) onAtura(); };
        btAtura.onClick = [this] { posaBucle (false); if (onAtura) onAtura(); };
        btPosa.setTooltip ("Posa al clip les capes enceses d'aquest patró, amb la variació triada"_ca);
        btPosa.onClick = [this]
        {
            if (auto* p = patro(); p != nullptr && onPosa)
            {
                if ((capesActives() & mibase::bateria::CapaTot) == 0) { avis = "Encén alguna capa que aquest patró tingui"_ca; repaint(); return; }
                preferits::usat (idDe (p->num));
                avis = onPosa (*p, variacio(), memoria().capes, selOn.getTriat());
                repaint();
            }
        };
        selQuins.setLlum (vintage::ledGroc);
        selQuins.setTriat (memoria().quins);
        selQuins.setTooltip ("Preferits: els que tenen l'estrella encesa. Recents: els últims que has fet servir. Meus: els que has desat tu. Apresos: els de les cançons del Lector, amb les teves correccions"_ca);
        selQuins.onCanvi = [this] (int q) { memoria().quins = q; filtra(); };
        btCompas.setLlum (vintage::ledGroc);
        btCompas.setTooltip ("Encès: només els ritmes que van bé amb el compàs de la cançó. Apagat: tots"_ca);
        btCompas.onClick = [this] { auto& d = preferits::dades(); d.totsCompassos = ! d.totsCompassos; preferits::desa(); filtra(); };
        btTriar.setLlum (vintage::ledVerd);
        btTriar.setTooltip ("Encès: amb un sol clic a la llista ja sona. Apagat: un clic només el mira i el doble clic l'escolta"_ca);
        btTriar.setToggleState (preferits::dades().escoltaEnTriar, juce::dontSendNotification);
        btTriar.onClick = [this]
        {
            auto& d = preferits::dades();
            d.escoltaEnTriar = ! d.escoltaEnTriar;
            preferits::desa();
            btTriar.setToggleState (d.escoltaEnTriar, juce::dontSendNotification);
        };
        btParts.setTooltip ("Posa aquest ritme a tota la cançó, amb la variació de cada part de la regla (estrofa, pont, tornada…). Abans et deixa triar"_ca);
        btParts.onClick = [this] { obreParts(); };
        addChildComponent (perParts);
        perParts.onTanca = [this] { perParts.setVisible (false); };
        perParts.onPosa = [this] (const std::vector<mibase::guitarra::TrosPart>& v)
        {
            perParts.setVisible (false);
            if (! onPosaParts) return;
            preferits::usat (idDe (memoria().num));
            avis = onPosaParts (memoria().num, memoria().capes, v);
            repaint();
        };
        setWantsKeyboardFocus (true);
        setMouseClickGrabsKeyboardFocus (true);
        for (auto* b : std::initializer_list<juce::Button*> { &btEscolta, &btBucle, &btAtura, &btPosa, &btParts }) b->onStateChange = [this, b] { if (b->isDown() && ! hasKeyboardFocus (false)) grabKeyboardFocus(); };
        setSize (10 + ampleLlista + 12 + ampleDreta + 10, 580);
        filtra();
        canviat();
    }

    ~FinestraPatronsBateria() override { stopTimer(); if (onAtura) onAtura(); }

    /** Cal cridar-la un cop posats els ganxos. */
    void comenca() { filtra(); canviat(); }
    void refresca() { const auto a = avis; perParts.setVisible (false); filtra(); canviat(); avis = a; }
    /** El ritme d'un bloc de l'editor passa a ser el d'aquí, i «Posa'l» el canviarà a aquell bloc. */
    void mostra (int num, int var)
    {
        if (mibase::bateria::patroBat (num) == nullptr) return;
        memoria().num = num;
        memoria().variacio = var;
        memoria().on = 3;
        selVariacio.setTriat (var);
        selOn.setTriat (3);
        filtra();
        canviat();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey)
        {
            if (perParts.isVisible()) perParts.setVisible (false);
            else if (auto* f = findParentComponentOfClass<juce::DocumentWindow>()) f->closeButtonPressed();
            return true;
        }
        const auto m = k.getModifiers();
        const auto codi = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) k.getKeyCode());
        if (m.isCommandDown() && ! m.isAltDown() && (codi == 'Z' || codi == 'Y'))
        {
            avis = juce::String();
            repaint();
            if (onDesfes) onDesfes (codi == 'Y' || m.isShiftDown());
            return true;
        }
        return cridaTeclaGlobal (k);
    }
    static std::string idDe (int num) { return "bat:" + std::to_string (num); }

    void resized() override
    {
        auto tot = getLocalBounds().reduced (10);
        auto esq = tot.removeFromLeft (ampleLlista);
        tot.removeFromLeft (12);
        esq.removeFromTop (22);
        cerca.setBounds (esq.removeFromTop (28)); esq.removeFromTop (6);
        selQuins.setBounds (esq.removeFromTop (28)); esq.removeFromTop (6);
        {
            auto f = esq.removeFromTop (28);
            btCompas.setBounds (f.removeFromRight (104)); f.removeFromRight (6);
            selGrup.setBounds (f);
        }
        esq.removeFromTop (6);
        btTriar.setBounds (esq.removeFromBottom (28).removeFromLeft (150)); esq.removeFromBottom (6);
        llista.setBounds (esq);
        perParts.setBounds (tot);

        auto d = tot;
        d.removeFromTop (22 + 62 + 6);          // nom, referència i anotació (pintats)
        d.removeFromTop (18);                   // títol «Variació»
        selVariacio.setBounds (d.removeFromTop (28));
        d.removeFromTop (20 + 4);               // què fa la variació
        d.removeFromTop (18);                   // títol «Capes»
        {
            auto f = d.removeFromTop (30);
            btTot.setBounds (f.removeFromRight (52)); f.removeFromRight (6);
            const int w = (f.getWidth() - 4 * 5) / mibase::bateria::numCapes;
            for (int k = 0; k < capes.size(); ++k) { capes[k]->setBounds (f.removeFromLeft (w)); f.removeFromLeft (5); }
        }
        d.removeFromTop (10);
        zonaGraella = d.removeFromTop (16 + mibase::bateria::numPistesPatro * altFilaGraella + 4);
        auto baix = d.removeFromBottom (30);
        btEscolta.setBounds (baix.removeFromLeft (72)); baix.removeFromLeft (4);
        btBucle.setBounds (baix.removeFromLeft (64)); baix.removeFromLeft (4);
        btAtura.setBounds (baix.removeFromLeft (54));
        btPosa.setBounds (baix.removeFromRight (142)); baix.removeFromRight (6);
        btParts.setBounds (baix.removeFromRight (132));
        d.removeFromBottom (8);
        selOn.setBounds (d.removeFromBottom (28));
        d.removeFromBottom (18);                // títol «On es posa»
        zonaAvis = d;
    }

    void paint (juce::Graphics& g) override
    {
        namespace bt = mibase::bateria;
        g.fillAll (tema::superficie);
        auto titol = [&] (juce::Rectangle<int> r, const juce::String& t)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawText (t, r, juce::Justification::centredLeft);
        };
        titol ({ 10, 10, ampleLlista, 16 }, "PATRONS DE BATERIA · "_ca + juce::String ((int) visibles.size()) + " de " + juce::String ((int) mibase::bateria::patronsBatTots().size()));
        const int x = 10 + ampleLlista + 12, w = ampleDreta;
        const auto* p = patro();
        if (p == nullptr)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (13.0f));
            g.drawText ("Tria un patró de la llista"_ca, x, 10, w, 22, juce::Justification::centredLeft);
            return;
        }
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (16.0f, true));
        g.drawText ((p->num < bt::primerPropi ? juce::String (p->num).paddedLeft ('0', 3) + "  " : juce::String()) + juce::String::fromUTF8 (p->nom), x, 8, w, 22, juce::Justification::centredLeft);
        g.setColour (tema::accent);
        g.setFont (dibuix::lletra (12.5f));
        g.drawText (juce::String::fromUTF8 (p->ref), x, 32, w, 18, juce::Justification::centredLeft);
        g.setColour (tema::textMig);
        g.drawFittedText (juce::String::fromUTF8 (p->ajuda), x, 50, w, 40, juce::Justification::topLeft, 3, 0.9f);

        titol ({ x, selVariacio.getY() - 18, w, 16 }, "VARIACIÓ (PER A QUINA PART DE LA CANÇÓ)"_ca);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.5f));
        g.drawFittedText (juce::String::fromUTF8 (bt::ajudaVariacio (variacio())), x, selVariacio.getBottom() + 3, w, 18, juce::Justification::centredLeft, 1, 0.8f);
        titol ({ x, btTot.getY() - 18, w, 16 }, "CAPES QUE ES POSEN"_ca);
        titol ({ x, selOn.getY() - 18, w, 16 }, "ON ES POSA"_ca);

        // El dibuix del patró: quatre compassos; com més fort el cop, més viu el color. Les capes apagades, grises.
        static const char* const noms[bt::numPistesPatro] = { "Hihat", "Ride", "Crash", "Caixa", "Bombo", "Tom 1", "Tom 2", "Goliat" };
        const auto gr = bt::graella (*p, variacio());
        const unsigned actives = capesActives();
        const int gx = zonaGraella.getX() + ampleNoms, gy = zonaGraella.getY() + 16;
        // 1.108: els patrons ternaris tenen menys caselles per compàs (12 o 6): cada casella, més ampla
        const int C = p->caselles, L = p->llarg(), ample = bt::llargPatro * ampleCasella / juce::jmax (1, L), perTemps = p->perTemps();
        g.setFont (dibuix::lletra (10.0f));
        for (int b = 0; b < bt::compassosPatro; ++b)
        {
            g.setColour (tema::suau);
            g.drawText (juce::String (b + 1) + (b == 0 && L != bt::llargPatro ? "   (" + juce::String (p->compas()) + ")" : juce::String()),
                        gx + b * C * ample + 2, zonaGraella.getY(), 80, 14, juce::Justification::centredLeft);
        }
        for (int i = 0; i < bt::numPistesPatro; ++i)
        {
            const int y = gy + i * altFilaGraella;
            const bool activa = (bt::capaDePista (i) & actives) != 0;
            const bool teCops = gr.p[(size_t) i].find_first_not_of ('-') != std::string::npos;
            g.setColour (i % 2 == 0 ? juce::Colours::black.withAlpha (0.30f) : juce::Colours::black.withAlpha (0.20f));
            g.fillRect (gx, y, L * ample, altFilaGraella - 1);
            g.setColour (teCops ? (activa ? tema::textMig : tema::suau.withAlpha (0.6f)) : tema::linia2);
            g.setFont (dibuix::lletra (11.0f));
            g.drawText (noms[i], zonaGraella.getX(), y, ampleNoms - 4, altFilaGraella - 1, juce::Justification::centredLeft);
            const auto col = activa ? colorCapa (bt::capaDePista (i)) : tema::linia2;
            for (int k = 0; k < L; ++k)
            {
                const char ch = gr.p[(size_t) i][(size_t) k];
                if (ch == '-') continue;
                const float vel = (float) bt::velocitatPatro (*p, gr, variacio(), i, k) / 127.0f;
                const float alt = ch == 'g' ? 5.0f : 4.0f + 9.0f * vel;
                juce::Rectangle<float> c ((float) (gx + k * ample), (float) y + ((float) altFilaGraella - 1.0f - alt) * 0.5f, (float) ample - 1.0f, alt);
                g.setColour (col.withAlpha (activa ? 0.35f + 0.65f * vel : 0.8f));
                if (ch == 'o') g.drawRect (c, 1.2f);      // hihat obert: buit per dins
                else g.fillRect (c);
            }
        }
        for (int k = 0; k <= L; k += perTemps)
        {
            g.setColour (k % C == 0 ? tema::linia2 : tema::linia.withAlpha (0.5f));
            g.fillRect (gx + k * ample - (k % C == 0 ? 1 : 0), gy, 1, bt::numPistesPatro * altFilaGraella - 1);
        }
        if (avis.isNotEmpty())
        {
            g.setColour (tema::guitarra);
            g.setFont (dibuix::lletra (12.0f));
            g.drawFittedText (avis, zonaAvis.reduced (0, 4), juce::Justification::centredLeft, 3, 0.9f);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto z = llista.getBounds();
        if (visibles.empty())
        {
            const char* t = "No n'hi ha cap amb aquest nom";
            if (cerca.getText().trim().isEmpty())
                switch (memoria().quins)
                {
                    case 1: t = "Encara no tens preferits.\nClica l'estrella d'un ritme i el trobaràs aquí."; break;
                    case 2: t = "Encara no n'has fet servir cap."; break;
                    case 3: t = "Encara no tens ritmes teus.\nFes-lo al Drumpad i, a la línia Patrons, botó dret: «Desa aquests compassos com a ritme meu»."; break;
                    case 4: t = "Aquí surten els ritmes de les cançons analitzades al Lector del Song Creator."; break;
                    default: t = "Cap ritme amb aquest compàs."; break;
                }
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.5f));
            g.drawFittedText (juce::String::fromUTF8 (t), z.reduced (20), juce::Justification::centred, 4, 1.0f);
        }
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawFittedText ("Arrossega'l a un compàs del Drumpad o, a dalt, a una part de color per omplir-la"_ca, z.getX() + 158, btTriar.getY(), z.getWidth() - 158, btTriar.getHeight(), juce::Justification::centredRight, 2, 0.85f);
    }

private:
    void obreParts()
    {
        const auto v = parts ? parts() : std::vector<mibase::guitarra::TrosPart>();
        const auto* p = patro();
        if (v.empty() || p == nullptr)
        {
            avis = "Aquest clip no té cap part de la cançó a sobre. Marca-les a la regla: selecciona uns compassos i, amb el botó dret, crea la part (Intro, Estrofa, Pont, Tornada…)"_ca;
            repaint();
            return;
        }
        perParts.obre (juce::String::fromUTF8 (p->nom), v);
        perParts.setVisible (true);
        perParts.toFront (false);
    }

    /** El que es recorda mentre el programa és obert (tornar a obrir la finestra la deixa on era). */
    struct Memoria { int num = 1, grup = 0, variacio = 0, on = 0, quins = 0; unsigned capes = mibase::bateria::CapaTot; };
    static Memoria& memoria() { static Memoria m; return m; }

    static juce::Colour colorCapa (unsigned capa)
    {
        namespace bt = mibase::bateria;
        return capa == bt::CapaBombo ? tema::accent : capa == bt::CapaCaixa ? tema::guitarra : capa == bt::CapaHihat ? tema::veu
             : capa == bt::CapaPlats ? tema::midi : tema::bateria;
    }

    const mibase::bateria::PatroBat* patro() const { return mibase::bateria::patroBat (memoria().num); }
    Variacio variacio() const { return (Variacio) juce::jlimit (0, mibase::bateria::numVariacions - 1, memoria().variacio); }
    /** Les capes enceses que el patró (amb la variació) té. */
    unsigned capesActives() const
    {
        const auto* p = patro();
        return p != nullptr ? (memoria().capes & mibase::bateria::capesDe (mibase::bateria::graella (*p, variacio()))) : 0u;
    }

    void filtra()
    {
        static const char* const grups[] = { "", "Rock", "Indie", "Pop", "toms" };
        const juce::String g = grups[juce::jlimit (0, 4, selGrup.getTriat())];
        const auto text = cerca.getText().trim();
        visibles.clear();
        ritmes.clear();
        const auto cc = compasCanco ? compasCanco() : std::string();
        const bool nomes = ! preferits::dades().totsCompassos && ! cc.empty();
        btCompas.setButtonText (cc.empty() ? "Compàs"_ca : "Només "_ca + juce::String (cc));
        btCompas.setToggleState (nomes, juce::dontSendNotification);
        // el 12/8 (tresets) també va amb una cançó de 4 temps
        auto encaixa = [&cc] (const mibase::bateria::PatroBat& p) { return cc == p.compas() || (cc == "4/4" && p.temps == 4) || (cc == "12/8" && p.temps == 4); };
        const auto tots = mibase::bateria::patronsBatTots();
        const bool nHiHa = std::any_of (tots.begin(), tots.end(), [&] (auto* p) { return encaixa (*p); });
        const auto& rec = preferits::dades().recents;
        const int quins = memoria().quins;
        for (auto* pp : tots)
        {
            const auto& p = *pp;
            if (text.isEmpty())
            {
                if (quins == 0 && nomes && nHiHa && ! encaixa (p)) continue;
                if (quins == 1 && ! preferits::es (idDe (p.num))) continue;
                if (quins == 2 && std::find (rec.begin(), rec.end(), idDe (p.num)) == rec.end()) continue;
                if (quins == 3 && (p.num < mibase::bateria::primerPropi || p.num >= mibase::bateria::primerApres)) continue;
                if (quins == 4 && p.num < mibase::bateria::primerApres) continue;
            }
            if (quins == 0 && g.isNotEmpty() && text.isEmpty() && ! juce::String::fromUTF8 (p.grup).contains (g)) continue;   // 1.128: cercant, a tots els grups
            if (text.isNotEmpty() && ! (juce::String::fromUTF8 (p.nom) + " " + juce::String::fromUTF8 (p.ref) + " " + juce::String (p.num).paddedLeft ('0', 3)).containsIgnoreCase (text)) continue;
            visibles.push_back (p.num);
        }
        if (quins == 2 && text.isEmpty())   // els recents, per ordre
            std::stable_sort (visibles.begin(), visibles.end(), [&] (int a, int b) { return std::find (rec.begin(), rec.end(), idDe (a)) < std::find (rec.begin(), rec.end(), idDe (b)); });
        selGrup.setEnabled (quins == 0 && text.isEmpty());
        llista.updateContent();
        const auto it = std::find (visibles.begin(), visibles.end(), memoria().num);
        if (it != visibles.end()) { llista.selectRow ((int) (it - visibles.begin()), true); }
        else llista.deselectAllRows();
        llista.repaint();
        repaint();
    }

    /** Ha canviat el patró, la variació o les capes. */
    void canviat()
    {
        const auto* p = patro();
        const unsigned te = p != nullptr ? mibase::bateria::capesDe (mibase::bateria::graella (*p, variacio())) : 0u;
        for (int k = 0; k < capes.size(); ++k)
        {
            capes[k]->setToggleState ((memoria().capes & (1u << k)) != 0, juce::dontSendNotification);
            capes[k]->setEnabled ((te & (1u << k)) != 0);
        }
        avis = juce::String();
        repaint();
    }

    // ---- la llista ----
    int getNumRows() override { return (int) visibles.size(); }
    void paintListBoxItem (int fila, juce::Graphics& g, int w, int h, bool triada) override
    {
        if (fila < 0 || fila >= (int) visibles.size()) return;
        const auto* p = mibase::bateria::patroBat (visibles[(size_t) fila]);
        if (p == nullptr) return;
        if (triada) { g.setColour (tema::triat); g.fillRect (0, 0, w, h); g.setColour (tema::accent); g.fillRect (0, 0, 3, h); }
        const int xr = w - ampleRitme - 8;
        g.setColour (triada ? tema::text : tema::textMig);
        g.setFont (dibuix::lletra (13.0f));
        g.drawText (juce::String::fromUTF8 (p->nom), ampleEstrella, 0, xr - ampleEstrella - 8, h, juce::Justification::centredLeft, true);
        juce::Path e;
        e.addStar ({ (float) ampleEstrella * 0.5f + 1.0f, (float) h * 0.5f }, 5, 2.8f, 6.4f);
        const bool pref = preferits::es (idDe (p->num));
        g.setColour (pref ? vintage::ledGroc : tema::suau.withAlpha (0.55f));
        if (pref) g.fillPath (e); else g.strokePath (e, juce::PathStrokeType (1.0f));
        // el ritme del primer compàs: a dalt els plats, al mig la caixa i els toms, a baix el bombo
        namespace bt = mibase::bateria;
        auto it = ritmes.find (p->num);
        if (it == ritmes.end()) it = ritmes.emplace (p->num, bt::graella (*p)).first;
        const auto& gr = it->second;
        const int C = p->caselles;
        const float px = (float) ampleRitme / (float) C;
        for (int k = 0; k < C; k += p->perTemps())
        {
            g.setColour (juce::Colours::white.withAlpha (k == 0 ? 0.16f : 0.08f));
            g.fillRect ((float) xr + px * (float) k, 3.0f, 1.0f, (float) h - 6.0f);
        }
        for (int i = 0; i < bt::numPistesPatro; ++i)
        {
            const int carril = i == bt::PHH || i == bt::PRD || i == bt::PCR ? 0 : i == bt::PKK ? 2 : 1;
            const float hc = ((float) h - 6.0f) / 3.0f, y = 3.0f + hc * (float) carril;
            for (int k = 0; k < C; ++k)
            {
                const char ch = gr.p[(size_t) i][(size_t) k];
                if (ch == '-') continue;
                g.setColour (colorCapa (bt::capaDePista (i)).withAlpha (ch == 'g' ? 0.4f : triada ? 1.0f : 0.8f));
                g.fillRect ((float) xr + px * (float) k + 1.0f, y + 0.5f, juce::jmin (px - 1.0f, 5.0f), hc - 1.0f);
            }
        }
    }
    juce::var getDragSourceDescription (const juce::SparseSet<int>& files) override
    {
        if (files.isEmpty() || files[0] < 0 || files[0] >= (int) visibles.size()) return {};
        return juce::String (prefixArrossega) + juce::String (memoria().variacio) + ":" + juce::String (memoria().capes) + ":" + juce::String (visibles[(size_t) files[0]]);
    }
    void listBoxItemClicked (int fila, const juce::MouseEvent& e) override
    {
        if (fila < 0 || fila >= (int) visibles.size()) return;
        const int num = visibles[(size_t) fila];
        if (! e.mods.isPopupMenu())
        {
            if (e.x >= ampleEstrella) return;
            preferits::commuta (idDe (num));
            if (memoria().quins == 1) filtra(); else llista.repaintRow (fila);
            return;
        }
        if (num < mibase::bateria::primerPropi || num >= mibase::bateria::primerApres) return;
        juce::PopupMenu m;
        m.addItem (1, "Esborra aquest ritme meu"_ca);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [jo = juce::Component::SafePointer<FinestraPatronsBateria> (this), num] (int r)
        {
            if (jo == nullptr || r != 1) return;
            ritmesPropis::esborra (num);
            if (memoria().num == num) memoria().num = 1;
            jo->filtra();
            jo->canviat();
            jo->avis = "Esborrat. El que ja és a les cançons no es toca"_ca;
        });
    }
    void selectedRowsChanged (int fila) override
    {
        if (fila < 0 || fila >= (int) visibles.size() || visibles[(size_t) fila] == memoria().num) return;
        memoria().num = visibles[(size_t) fila];
        perParts.setVisible (false);
        canviat();
        if (preferits::dades().escoltaEnTriar) sona();
    }
    void listBoxItemDoubleClicked (int fila, const juce::MouseEvent& e) override
    {
        if (fila < 0 || fila >= (int) visibles.size() || e.x < ampleEstrella) return;
        memoria().num = visibles[(size_t) fila];
        canviat();
        sona();
    }
    juce::String getTooltipForRow (int fila) override
    {
        if (fila < 0 || fila >= (int) visibles.size()) return {};
        const auto* p = mibase::bateria::patroBat (visibles[(size_t) fila]);
        return p != nullptr ? juce::String::fromUTF8 (p->ref) + juce::String::fromUTF8 (" · ") + juce::String::fromUTF8 (p->ajuda) : juce::String();
    }

    // ---- escoltar ----
    void sona()
    {
        const auto* p = patro();
        if (p == nullptr || ! onEscolta) return;
        const unsigned c = capesActives();
        if (c == 0) { avis = "Encén alguna capa que aquest patró tingui"_ca; repaint(); return; }
        const long long tc = ticksCompas ? ticksCompas() : 4LL * mibase::ticksPerNegra;
        onEscolta (mibase::bateria::notesDePatro (*p, variacio(), c, mibase::bateria::compassosPatro, tc, files ? files() : std::vector<mibase::FilaBateria>(), 0));
        if (bucle) startTimer (juce::jmax (200, juce::roundToInt ((double) (mibase::bateria::compassosPatro * tc) * (msPerTick ? msPerTick() : 0.52))));
    }
    void posaBucle (bool b)
    {
        bucle = b;
        btBucle.setToggleState (b, juce::dontSendNotification);
        if (! b) stopTimer();
    }
    void timerCallback() override { if (bucle) sona(); else stopTimer(); }

    juce::TextEditor cerca;
    Segmentat selGrup { { "Tots", "Rock", "Indie", "Pop", "Toms" } };
    juce::ListBox llista;
    Segmentat selVariacio { { "Original", "Estrofa", "Pont", "Tornada", "C", "Sense tall" } };
    juce::OwnedArray<Boto> capes;
    Boto btTot { "Tot", std::nullopt, Boto::Estil::Secundari };
    Segmentat selOn { { "Tot el clip", "4 compassos", "8 compassos", "Bloc triat" } };
    Boto btEscolta { "Escolta", std::nullopt, Boto::Estil::Secundari };
    Boto btBucle { "Bucle", std::nullopt, Boto::Estil::Tecla };
    Boto btAtura { "Para", std::nullopt, Boto::Estil::Secundari };
    Boto btPosa { "Posa'l a la pista", std::nullopt, Boto::Estil::Primari };
    // 1.138
    static constexpr int ampleEstrella = 26, ampleRitme = 116;
    Segmentat selQuins { { "Tots", "Preferits", "Recents", "Meus", "Apresos" } };
    Boto btCompas { juce::String::fromUTF8 ("Compàs"), std::nullopt, Boto::Estil::Tecla };
    Boto btTriar { "Escolta en triar", std::nullopt, Boto::Estil::Tecla };
    Boto btParts { juce::String::fromUTF8 ("Posa'l per parts…"), std::nullopt, Boto::Estil::Secundari };
    LlistaPerParts perParts;
    std::map<int, mibase::bateria::GraellaPatro> ritmes;   // per pintar la llista
    std::vector<int> visibles;
    juce::Rectangle<int> zonaGraella, zonaAvis;
    juce::String avis;
    bool bucle = false;
};

/** 1.138: la finestra de la biblioteca de ritmes. */
class FinestraRitmesFlotant : public FinestraBiblioteca<FinestraPatronsBateria>
{
public:
    FinestraRitmesFlotant (std::unique_ptr<FinestraPatronsBateria> p, std::function<void()> enTancar)
        : FinestraBiblioteca<FinestraPatronsBateria> ("Biblioteca de ritmes de bateria", std::move (p), std::move (enTancar)) {}
};
