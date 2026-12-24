#pragma once
// 0.51: la biblioteca de patrons de guitarra o de piano, com la de bateria: una finestra a sobre de l'estudi.
// A l'esquerra la llista (clic = tria, doble clic = escolta); a la dreta, la variació per a la part de la cançó,
// com es toquen els acords (guitarra) o quines mans (piano), un dibuix del que sonarà amb els acords de prova,
// Escolta / Bucle / Para i «Posa'l a la pista».
// 1.133: és una finestra que es queda oberta (la crea FinestraPatronsFlotant, al final), cada fila ensenya el ritme en petit,
// hi ha preferits i recents, un patró es pot arrossegar a un compàs de l'editor i «Posa'l per parts».
#include "Controls.h"
#include "Dibuix.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"
#include <mibase/Guitarra.h>
#include <mibase/PartCanco.h>
#include "PatronsAmagats.h"
#include "PatronsPreferits.h"
#include "LlistaPerParts.h"
#include "FinestraFlotant.h"
#include "EscGlobal.h"
#include <mibase/Baix.h>
#include <mibase/Piano.h>

class FinestraPatronsInstrument : public juce::Component, public juce::DragAndDropContainer, private juce::ListBoxModel, private juce::Timer
{
public:
    /** El que sonarà en escoltar: les notes (ticks des de 0), els acords de prova i quants ticks dura. */
    struct Prova { std::vector<mibase::Nota> notes; std::vector<mibase::guitarra::Tram> acords; long long durada = 0; };

    std::function<Prova (const std::string& id, unsigned mans)> prova;
    std::function<void (const std::vector<mibase::Nota>&)> onEscolta;
    std::function<void()> onAtura;
    /** S'ha triat un patró (id sense variació): el Piano Roll el fa seu (i la forma dels de rock). */
    std::function<void (const std::string& id)> onTria;
    /** Posa'l. on: 0 tot el clip, 1 un compàs al capçal, 2 quatre, 3 vuit. Torna el text per mostrar. */
    std::function<juce::String (const std::string& id, unsigned mans, int on)> onPosa;
    std::function<int()> forma;               // guitarra: la forma dels acords (mibase::guitarra::Forma)
    std::function<void (int)> onForma;
    std::function<double()> msPerTick;
    std::function<std::string()> compasCanco;   // «4/4»
    /** 1.133: les parts de la cançó que toquen el clip, i posar-hi el patró (id sense variació). Torna el text per mostrar. */
    std::function<std::vector<mibase::guitarra::TrosPart>()> parts;
    std::function<juce::String (const std::string& id, unsigned mans, const std::vector<mibase::guitarra::TrosPart>&)> onPosaParts;

    static constexpr int ampleLlista = 380, ampleDreta = 490, altDibuix = 160;
    /** El que s'arrossega cap a l'editor: «mibase-patro:<tipus>:<mans>:<id amb la variació>». */
    static constexpr const char* prefixArrossega = "mibase-patro:";

    /** tipus: 0 guitarra, 1 piano, 2 baix (1.121). */
    FinestraPatronsInstrument (int tipus, const std::string& triat) : piano (tipus == 1), baix (tipus == 2)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &cerca, &btGrup, &llista, &selVariacio, &selForma, &btDreta, &btEsquerra,
                                                                 &selOn, &btEscolta, &btBucle, &btAtura, &btPosa, &selQuins, &btCompas, &btTriar, &btParts })
            addAndMakeVisible (c);
        auto& m = memoria();
        // el patró que l'editor ja tenia triat (sense la variació)
        if (! triat.empty() && mibase::guitarra::patro (triat) != nullptr)
        {
            m.id = mibase::guitarra::arrelDe (triat);   // 0.53
            // 0.66: i la variació (Estrofa, Tornada…), si és de les de fàbrica
            if (m.id == triat.substr (0, triat.find ('~'))) m.part = (int) mibase::guitarra::partDe (triat);
        }
        if (const auto* q = mibase::guitarra::patro (m.id); q == nullptr || q->piano != piano || q->baix != baix) m.id = totsElsPatrons().front()->id;

        cerca.setFont (dibuix::lletra (13.5f));
        cerca.setTextToShowWhenEmpty ("Cerca pel nom…"_ca, tema::suau);
        cerca.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.4f));
        cerca.setColour (juce::TextEditor::textColourId, tema::text);
        cerca.setColour (juce::TextEditor::outlineColourId, tema::linia2);
        cerca.onTextChange = [this] { filtra(); };
        btGrup.onClick = [this] { menuGrups(); };

        llista.setModel (this);
        llista.setRowHeight (24);
        llista.setColour (juce::ListBox::backgroundColourId, juce::Colours::black.withAlpha (0.28f));
        llista.setColour (juce::ListBox::outlineColourId, tema::linia);
        llista.setOutlineThickness (1);

        selVariacio.setLlum (vintage::ledGroc);
        selVariacio.setTriat (m.part);
        selVariacio.onCanvi = [this] (int v) { memoria().part = v; canviat(); };

        selForma.setLlum (vintage::ledTaronja);
        selForma.setVisible (! piano && ! baix);
        selForma.setTooltip ("Com es toquen els acords: oberts, powerchords (fonamental i quinta) o octaves"_ca);
        selForma.onCanvi = [this] (int f) { if (onForma) onForma (f); canviat(); };
        for (auto* b : { &btDreta, &btEsquerra })
        {
            b->setVisible (piano);
            b->setLlum (b == &btDreta ? tema::midi : tema::accent);
            b->setTooltip ("Encesa: aquesta mà es posa a la pista (i és la que se sent en escoltar)"_ca);
        }
        btDreta.onClick = [this] { memoria().mans ^= 1u; if (memoria().mans == 0) memoria().mans = 2u; canviat(); };
        btEsquerra.onClick = [this] { memoria().mans ^= 2u; if (memoria().mans == 0) memoria().mans = 1u; canviat(); };

        selOn.setLlum (vintage::ledTaronja);
        selOn.setTriat (m.on);
        selOn.setTooltip ("On es posa: a tot el clip, o 1, 4 o 8 compassos a partir del compàs on hi ha el capçal. Els acords són els del clip"_ca);
        selOn.onCanvi = [this] (int o) { memoria().on = o; };

        btEscolta.setTooltip ("Escolta'l una vegada amb els acords de prova (també amb doble clic a la llista)"_ca);
        btBucle.setTooltip ("Escolta'l en bucle: si canvies de patró, de variació o d'acords, se sent a la volta següent"_ca);
        btAtura.setTooltip ("Para l'escolta"_ca);
        btBucle.setLlum (tema::accent);
        btEscolta.onClick = [this] { posaBucle (false); sona(); };
        btBucle.onClick = [this] { posaBucle (! bucle); if (bucle) sona(); else if (onAtura) onAtura(); };
        btAtura.onClick = [this] { posaBucle (false); if (onAtura) onAtura(); };
        btPosa.setTooltip ("Posa al clip aquest patró amb la variació triada. Les notes segueixen els acords del clip"_ca);
        btPosa.onClick = [this]
        {
            if (! onPosa) return;
            preferits::usat (memoria().id);
            avis = onPosa (idVariacio(), mans(), selOn.getTriat());
            repaint();
        };
        // 1.133: quins es veuen, el compàs, escoltar en triar i per parts
        selQuins.setLlum (vintage::ledGroc);
        selQuins.setTriat (m.quins);
        selQuins.setTooltip ("Preferits: els que tenen l'estrella encesa. Recents: els últims que has fet servir. Meus: els que has fet tu. Apresos: els que Mibase ha après de les teves cançons"_ca);
        selQuins.onCanvi = [this] (int q) { memoria().quins = q; if (q != 0) memoria().grup.clear(); filtra(); };
        btCompas.setLlum (vintage::ledGroc);
        btCompas.setTooltip ("Encès: només els patrons que van bé amb el compàs de la cançó. Apagat: tots"_ca);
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
        btParts.setTooltip ("Posa aquest patró a tota la cançó, amb la variació de cada part de la regla (estrofa, pont, tornada…). Abans et deixa triar"_ca);
        btParts.onClick = [this] { obreParts(); };
        addChildComponent (perParts);
        perParts.onTanca = [this] { perParts.setVisible (false); };
        perParts.onPosa = [this] (const std::vector<mibase::guitarra::TrosPart>& v)
        {
            perParts.setVisible (false);
            if (! onPosaParts) return;
            preferits::usat (memoria().id);
            avis = onPosaParts (memoria().id, mans(), v);
            repaint();
        };
        setWantsKeyboardFocus (true);   // que l'Espai no vagi a parar a la cerca
        setMouseClickGrabsKeyboardFocus (true);
        for (auto* b : std::initializer_list<juce::Button*> { &btEscolta, &btBucle, &btAtura, &btPosa, &btParts }) b->onStateChange = [this, b] { if (b->isDown() && ! hasKeyboardFocus (false)) grabKeyboardFocus(); };
        setSize (10 + ampleLlista + 12 + ampleDreta + 10, 580);
        filtra();
    }

    ~FinestraPatronsInstrument() override { stopTimer(); if (onAtura) onAtura(); }

    /** Cal cridar-la un cop posats els ganxos (dibuix i forma). */
    void comenca() { filtra(); canviat(); }
    int tipus() const { return baix ? 2 : piano ? 1 : 0; }
    /** 1.133: ha canviat el clip, els acords o el patró triat a l'editor: es torna a mirar tot sense tocar el que hi ha triat. */
    void refresca()
    {
        const auto a = avis;
        perParts.setVisible (false);   // les parts són les del clip d'abans
        filtra();
        canviat();
        avis = a;
    }
    /** El patró triat a l'editor passa a ser el d'aquí. */
    void mostra (const std::string& triat)
    {
        if (mibase::guitarra::patro (triat) == nullptr) return;
        auto& m = memoria();
        m.id = mibase::guitarra::arrelDe (triat);
        if (m.id == triat.substr (0, triat.find ('~'))) m.part = (int) mibase::guitarra::partDe (triat);
        selVariacio.setTriat (m.part);
        filtra();
        canviat();
    }
    std::function<void (bool refer)> onDesfes;
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey)   // Esc: només aquesta finestra (o la llista de parts)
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
        return cridaTeclaGlobal (k);   // l'Espai i companyia, com a l'estudi
    }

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
            btGrup.setBounds (f);
        }
        esq.removeFromTop (6);
        btTriar.setBounds (esq.removeFromBottom (28).removeFromLeft (150)); esq.removeFromBottom (6);
        llista.setBounds (esq);
        perParts.setBounds (tot);

        auto d = tot;
        d.removeFromTop (22 + 40 + 4);          // nom, grup i dibuix (pintats)
        d.removeFromTop (18);                   // títol «Variació»
        selVariacio.setBounds (d.removeFromTop (28));
        d.removeFromTop (20 + 4);               // què fa la variació
        d.removeFromTop (18);                   // títol «Acords» / «Mans»
        {
            auto f = d.removeFromTop (28);
            selForma.setBounds (f);
            btDreta.setBounds (f.removeFromLeft (120)); f.removeFromLeft (6);
            btEsquerra.setBounds (f.removeFromLeft (120));
        }
        d.removeFromTop (10);
        zonaDibuix = d.removeFromTop (altDibuix);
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
        g.fillAll (tema::superficie);
        auto titol = [&] (juce::Rectangle<int> r, const juce::String& t)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawText (t, r, juce::Justification::centredLeft);
        };
        titol ({ 10, 10, ampleLlista, 16 }, (baix ? "PATRONS DE BAIX · "_ca : piano ? "PATRONS DE PIANO · "_ca : "PATRONS DE GUITARRA · "_ca)
                                              + juce::String ((int) visibles.size()) + " de " + juce::String ((int) totsElsPatrons().size()));
        const int x = 10 + ampleLlista + 12, w = ampleDreta;
        const auto* p = mibase::guitarra::patro (idVariacio());
        if (p == nullptr) return;
        const auto* base = mibase::guitarra::patro (memoria().id);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (16.0f, true));
        g.drawFittedText (juce::String::fromUTF8 (base != nullptr ? base->nom.c_str() : p->nom.c_str()), x, 8, w, 22, juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (tema::accent);
        g.setFont (dibuix::lletra (12.5f));
        g.drawText (juce::String::fromUTF8 (p->grup.c_str()) + (p->compas.empty() ? juce::String() : " · "_ca + juce::String (p->compas)), x, 32, w, 16, juce::Justification::centredLeft);
        g.setColour (tema::textMig);
        g.setFont (dibuix::lletra (12.0f));
        g.drawFittedText (juce::String::fromUTF8 (p->dibuix.c_str()), x, 48, w, 18, juce::Justification::centredLeft, 1, 0.7f);

        titol ({ x, selVariacio.getY() - 18, w, 16 }, "VARIACIÓ (PER A QUINA PART DE LA CANÇÓ)"_ca);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.5f));
        g.drawFittedText (baix ? ajudaBaix (part()) : juce::String::fromUTF8 (mibase::ajudaPart (part(), piano)), x, selVariacio.getBottom() + 3, w, 18, juce::Justification::centredLeft, 1, 0.8f);
        if (! baix) titol ({ x, selForma.getY() - 18, w, 16 }, piano ? "MANS QUE ES POSEN"_ca : "ACORDS"_ca);
        titol ({ x, selOn.getY() - 18, w, 16 }, "ON ES POSA"_ca);

        pintaDibuix (g);
        if (avis.isNotEmpty())
        {
            g.setColour (tema::guitarra);
            g.setFont (dibuix::lletra (12.0f));
            g.drawFittedText (avis, zonaAvis.reduced (0, 4), juce::Justification::centredLeft, 3, 0.9f);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        auto z = llista.getBounds();
        if (visibles.empty())
        {
            const char* t = "No n'hi ha cap amb aquest nom";
            if (cerca.getText().trim().isEmpty())
                switch (memoria().quins)
                {
                    case 1: t = "Encara no tens preferits.\nClica l'estrella d'un patró i el trobaràs aquí."; break;
                    case 2: t = "Encara no n'has fet servir cap."; break;
                    case 3: t = piano ? "Encara no tens patrons teus de piano." : "Encara no tens patrons teus.\nFes-los amb el botó «Edita» de l'editor."; break;
                    case 4: t = "Aquí surten els ritmes que Mibase aprèn de les teves cançons, només quan és clar que els toca un sol instrument.\nObre el Song Creator i els revisa sol."; break;
                    default: t = "Cap patró amb aquest compàs."; break;
                }
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.5f));
            g.drawFittedText (juce::String::fromUTF8 (t), z.reduced (20), juce::Justification::centred, 4, 1.0f);
        }
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawFittedText ("Arrossega'l a un compàs de l'editor o, a dalt, a una part de color per omplir-la"_ca, z.getX() + 158, btTriar.getY(), z.getWidth() - 158, btTriar.getHeight(), juce::Justification::centredRight, 2, 0.85f);
    }

private:
    void obreParts()
    {
        const auto v = parts ? parts() : std::vector<mibase::guitarra::TrosPart>();
        if (v.empty())
        {
            avis = "Aquest clip no té cap part de la cançó a sobre. Marca-les a la regla: selecciona uns compassos i, amb el botó dret, crea la part (Intro, Estrofa, Pont, Tornada…)"_ca;
            repaint();
            return;
        }
        const auto* p = mibase::guitarra::patro (memoria().id);
        if (p == nullptr) return;
        perParts.obre (juce::String::fromUTF8 (p->nom.c_str()), v);
        perParts.setVisible (true);
        perParts.toFront (false);
    }

    /** El que es recorda mentre el programa és obert (una per a la guitarra i una per al piano). */
    struct Memoria { std::string id, grup; int part = 0, on = 0, quins = 0; unsigned mans = 3u; };
    Memoria& memoria() const { static Memoria g, p, b; return baix ? b : piano ? p : g; }
    static juce::String ajudaBaix (mibase::PartCanco v)   // 1.121
    {
        switch (v)
        {
            case mibase::PartCanco::Estrofa: return "Més buit: només les notes que cauen a temps, deixant sonar"_ca;
            case mibase::PartCanco::PreTornada: return "Corxeres d'arrel que empenyen"_ca;
            case mibase::PartCanco::Tornada: return "Ple: l'octava als contratemps i l'u marcat"_ca;
            case mibase::PartCanco::Pont: return "Notes llargues: l'arrel i la quinta"_ca;
            default: return "Tal com és el patró. Les notes surten dels acords (arrel, tercera, quinta…)"_ca;
        }
    }

    mibase::PartCanco part() const { return (mibase::PartCanco) juce::jlimit (0, mibase::numPartsCanco - 1, memoria().part); }
    std::string idVariacio() const
    {
        const std::string suf = mibase::sufixPart (part());
        return suf.empty() ? memoria().id : memoria().id + "~" + suf;
    }
    unsigned mans() const { return piano ? memoria().mans : 3u; }

    std::vector<const mibase::guitarra::Patro*> totsElsPatrons() const
    {
        std::vector<const mibase::guitarra::Patro*> v;
        if (piano) { for (auto& p : mibase::guitarra::patronsPiano()) v.push_back (&p); return v; }
        if (baix) { for (auto& p : mibase::guitarra::patronsBaix()) v.push_back (&p); return v; }   // 1.121
        for (auto& p : mibase::guitarra::propis()) if (p.de.empty()) v.push_back (&p);   // 0.53: les variacions pròpies, a la columna
        for (auto& p : mibase::guitarra::patrons()) v.push_back (&p);
        return v;
    }
    std::vector<std::string> grups() const
    {
        std::vector<std::string> g;
        for (auto* p : totsElsPatrons()) if (std::find (g.begin(), g.end(), p->grup) == g.end()) g.push_back (p->grup);
        return g;
    }
    static juce::String nomGrup (const std::string& g)
    {
        auto s = juce::String::fromUTF8 (g.c_str());
        for (auto* pre : { "Piano: ", "Guitarra: " }) if (s.startsWith (pre)) s = s.substring ((int) std::strlen (pre));
        return s.isEmpty() ? s : s.substring (0, 1).toUpperCase() + s.substring (1);
    }

    void menuGrups()
    {
        juce::PopupMenu m;
        m.addItem (1, "Tots els grups"_ca, true, memoria().grup.empty());
        const auto g = grups();
        for (size_t k = 0; k < g.size(); ++k) m.addItem (10 + (int) k, nomGrup (g[k]), true, memoria().grup == g[k]);
        juce::Component::SafePointer<FinestraPatronsInstrument> jo (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btGrup), [jo, g] (int r)
        {
            if (jo == nullptr || r <= 0) return;
            jo->memoria().grup = r == 1 ? std::string() : g[(size_t) (r - 10)];
            jo->filtra();
        });
    }

    void filtra()
    {
        const auto& m = memoria();
        const auto cc = compasCanco ? compasCanco() : std::string();
        const bool nomes = ! preferits::dades().totsCompassos && ! cc.empty();
        btCompas.setButtonText (cc.empty() ? "Compàs"_ca : "Només "_ca + juce::String (cc));
        btCompas.setToggleState (nomes, juce::dontSendNotification);
        compasAra = cc;
        const auto tots = totsElsPatrons();
        // si no n'hi ha cap del compàs de la cançó (5/4…), es veuen tots
        const bool nHiHa = std::any_of (tots.begin(), tots.end(), [&] (auto* p) { return p->compas == cc; });
        btGrup.setButtonText (m.grup.empty() ? "Grup: tots"_ca : "Grup: "_ca + nomGrup (m.grup));
        const auto text = cerca.getText().trim();
        visibles.clear();
        for (auto* p : tots)
        {
            if (text.isEmpty() && ! hiVa (*p)) continue;
            if (text.isEmpty() && m.quins == 0 && nomes && nHiHa && ! p->compas.empty() && p->compas != cc) continue;
            if (! m.grup.empty() && text.isEmpty() && p->grup != m.grup) continue;   // 1.128: cercant, a totes les carpetes
            if (amagats::es (p->id) && p->id != m.id && ! preferits::es (p->id)) continue;   // 1.127: els amagats no surten (el triat sí)
            if (text.isNotEmpty() && ! (juce::String::fromUTF8 (p->nom.c_str()) + " " + juce::String::fromUTF8 (p->grup.c_str())).containsIgnoreCase (text)) continue;   // 1.128: també la carpeta
            visibles.push_back (p);
        }
        if (m.quins == 2 && text.isEmpty())   // els recents, per ordre
        {
            const auto& r = preferits::dades().recents;
            auto lloc = [&r] (const mibase::guitarra::Patro* p) { return std::find (r.begin(), r.end(), p->id) - r.begin(); };
            std::stable_sort (visibles.begin(), visibles.end(), [&] (auto* a, auto* b) { return lloc (a) < lloc (b); });
        }
        btGrup.setEnabled (m.quins == 0 && text.isEmpty());
        llista.updateContent();
        const auto it = std::find_if (visibles.begin(), visibles.end(), [&] (auto* p) { return p->id == m.id; });
        if (it != visibles.end()) { llista.selectRow ((int) (it - visibles.begin()), true); llista.scrollToEnsureRowIsOnscreen ((int) (it - visibles.begin())); }
        else llista.deselectAllRows();
        llista.repaint();
        repaint();
    }

    static bool esMeu (const std::string& id) { return id.rfind ("propi:", 0) == 0 || id.rfind ("baix:propi:", 0) == 0; }
    bool hiVa (const mibase::guitarra::Patro& p) const
    {
        switch (memoria().quins)
        {
            case 1: return preferits::es (p.id);
            case 2: { const auto& r = preferits::dades().recents; return std::find (r.begin(), r.end(), p.id) != r.end(); }
            case 3: return esMeu (p.id);
            case 4: return p.grup.rfind ("Après per Mibase", 0) == 0;
            default: return true;
        }
    }

    /** Ha canviat el patró, la variació, la forma o les mans: es refà el dibuix. */
    void canviat()
    {
        if (forma) selForma.setTriat (forma());
        btDreta.setToggleState ((memoria().mans & 1u) != 0, juce::dontSendNotification);
        btEsquerra.setToggleState ((memoria().mans & 2u) != 0, juce::dontSendNotification);
        dibuixProva = prova ? prova (idVariacio(), mans()) : Prova();
        avis = juce::String();
        repaint();
    }

    /** 0.52: a la guitarra, el rasgueig pas a pas (fletxes, accents, apagats, palm mute…), com a l'editor. */
    void pintaRasgueig (juce::Graphics& g)
    {
        namespace gt = mibase::guitarra;
        const auto z = zonaDibuix;
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRect (z);
        const auto* p = gt::patro (idVariacio());
        if (p == nullptr) return;
        const int n = (int) p->passos.size();
        if (n == 0 || p->pasTicks <= 0)
        {
            g.setColour (tema::textMig);
            g.setFont (dibuix::lletra (13.0f));
            g.drawText ("Un sol cop, i deixa sonar"_ca, z, juce::Justification::centred);
            return;
        }
        const auto zc = z.reduced (6, 4);
        const float w = (float) zc.getWidth() / (float) n;
        const float yNum = (float) zc.getY(), yCel = yNum + 16.0f, hCel = (float) zc.getHeight() - 16.0f - 18.0f, yPeu = yCel + hCel + 2.0f;
        const auto col = tema::guitarra;
        for (int i = 0; i < n; ++i)
        {
            const auto& x = p->passos[(size_t) i];
            const long long t = (long long) i * p->pasTicks;
            const float x0 = (float) zc.getX() + (float) i * w;
            const juce::Rectangle<float> cel (x0 + 1.0f, yCel, w - 2.0f, hCel);
            // fons: els temps, una mica més clars
            g.setColour (t % 960 == 0 ? juce::Colours::white.withAlpha (0.07f) : juce::Colours::white.withAlpha (0.03f));
            g.fillRoundedRectangle (cel, 3.0f);
            if (t % 3840 == 0 && i > 0) { g.setColour (tema::linia2); g.fillRect (x0 - 0.5f, yNum, 1.5f, hCel + 16.0f); }
            // número del temps (1, 2, 3, 4) o «i» a les corxeres
            g.setFont (dibuix::lletra (10.5f, t % 960 == 0));
            g.setColour (t % 960 == 0 ? tema::textMig : tema::suau);
            const juce::String num = t % 960 == 0 ? juce::String ((int) ((t % 3840) / 960) + 1) : t % 480 == 0 ? juce::String ("i") : juce::String();
            g.drawText (num, juce::Rectangle<float> (x0, yNum, w, 14.0f), juce::Justification::centred);

            const bool avall = x.cop == gt::Cop::Avall || x.cop == gt::Cop::MutAvall;
            const bool amunt = x.cop == gt::Cop::Amunt || x.cop == gt::Cop::MutAmunt;
            const bool mut = x.cop == gt::Cop::MutAvall || x.cop == gt::Cop::MutAmunt;
            const float cx = cel.getCentreX();
            if (x.dit != gt::Dit::Cap)
            {
                // arpegis: la lletra del dit (P polze, I índex, M mitjà, A anular…)
                static const char* const dits[] = { "", "P", "P2", "I", "M", "A", "Pk", "PA", "Tap", "Rg" };
                g.setColour (col.withAlpha (x.suau ? 0.55f : 1.0f));
                g.setFont (dibuix::lletra (x.accent ? 15.0f : 13.0f, x.accent));
                g.drawText (dits[std::clamp ((int) x.dit, 0, 9)], cel, juce::Justification::centred);
            }
            else if (avall || amunt)
            {
                // la fletxa: llarga i gruixuda amb accent, curta i fluixa si és suau; més curta si només toca greus o aguts
                float llarg = cel.getHeight() * (x.accent ? 0.78f : x.suau ? 0.42f : 0.62f);
                if (x.abast != gt::Abast::Totes) llarg *= 0.6f;
                const float gruix = x.accent ? 3.2f : x.suau ? 1.4f : 2.2f;
                float y1 = cel.getCentreY() - llarg * 0.5f, y2 = cel.getCentreY() + llarg * 0.5f;
                if (x.abast == gt::Abast::Baix) { y1 = cel.getY() + 6.0f; y2 = y1 + llarg; }
                if (x.abast == gt::Abast::Aguts) { y2 = cel.getBottom() - 6.0f; y1 = y2 - llarg; }
                const auto c = mut ? tema::textMig : col;
                g.setColour (c.withAlpha (x.suau ? 0.55f : 1.0f));
                const float cap = std::min (w * 0.36f, 9.0f) + gruix;
                juce::Line<float> l (cx, avall ? y1 : y2, cx, avall ? y2 : y1);
                g.drawArrow (l, gruix, cap, cap * 0.9f);
                if (mut)   // cop apagat: una creu a sobre
                {
                    g.setColour (tema::text);
                    const float r = std::min (w * 0.25f, 6.0f), yc = cel.getCentreY();
                    g.drawLine (cx - r, yc - r, cx + r, yc + r, 1.6f);
                    g.drawLine (cx - r, yc + r, cx + r, yc - r, 1.6f);
                }
            }
            else if (x.cop == gt::Cop::Silenci)
            {
                g.setColour (tema::textMig);
                g.fillRect (cx - w * 0.25f, cel.getCentreY() - 1.5f, w * 0.5f, 3.0f);   // silenci: para el so
            }
            else
            {
                g.setColour (tema::suau.withAlpha (0.6f));
                g.fillEllipse (cx - 1.5f, cel.getCentreY() - 1.5f, 3.0f, 3.0f);         // deixa sonar
            }
            // a sota: accent, palm mute, slap, curt, dit lliure
            juce::String peu;
            if (x.accent) peu << ">";
            if (x.tec == gt::Tecnica::Palm) peu << "PM";
            if (x.tec == gt::Tecnica::Slap) peu << "S";
            if (x.curt) peu << "'";
            if (x.lliure > 0) peu << juce::String (x.lliure);
            if (peu.isNotEmpty())
            {
                g.setColour (x.tec == gt::Tecnica::Palm ? tema::accent : tema::textMig);
                g.setFont (dibuix::lletra (10.0f, true));
                g.drawFittedText (peu, juce::Rectangle<int> ((int) x0, (int) yPeu, (int) w, 14), juce::Justification::centred, 1, 0.6f);
            }
        }
        if (p->crescendo > 0)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.0f));
            g.drawText ("crescendo", z.reduced (6, 2), juce::Justification::topRight);
        }
    }

    void pintaDibuix (juce::Graphics& g)
    {
        if (! piano && ! baix) { pintaRasgueig (g); return; }
        // Un petit piano roll amb el que sonarà: quatre compassos amb els acords de prova (els del clip, o els de la tonalitat).
        const auto z = zonaDibuix;
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRect (z);
        const auto& pr = dibuixProva;
        if (pr.durada <= 0) return;
        const auto zn = z.withTrimmedTop (16).reduced (2, 3);
        int lo = 127, hi = 0;
        for (auto& n : pr.notes) { lo = std::min (lo, n.to); hi = std::max (hi, n.to); }
        if (lo > hi) { lo = 48; hi = 72; }
        lo -= 2; hi += 2;
        const float hNota = juce::jlimit (2.0f, 7.0f, (float) zn.getHeight() / (float) (hi - lo + 1));
        const float alt = hNota * (float) (hi - lo + 1), y0 = (float) zn.getY() + ((float) zn.getHeight() - alt) * 0.5f;
        auto xDe = [&] (long long t) { return (float) zn.getX() + (float) zn.getWidth() * (float) t / (float) pr.durada; };
        // els acords (a dalt) i les seves línies
        g.setFont (dibuix::lletra (11.0f, true));
        for (auto& a : pr.acords)
        {
            const float xa = xDe (a.ini);
            g.setColour (tema::linia2);
            g.fillRect (xa, (float) z.getY(), 1.0f, (float) z.getHeight());
            g.setColour (tema::bateria);
            g.drawText (juce::String::fromUTF8 (a.acord.c_str()), juce::Rectangle<float> (xa + 4.0f, (float) z.getY() + 1.0f, xDe (a.fi) - xa - 6.0f, 14.0f), juce::Justification::centredLeft, true);
        }
        const auto col = baix ? tema::accent : piano ? tema::midi : tema::guitarra;
        for (auto& n : pr.notes)
        {
            const float vel = (float) n.vel / 127.0f;
            const float x1 = xDe (n.ini), x2 = std::max (x1 + 2.0f, xDe (n.ini + n.dur) - 1.0f);
            const float y = y0 + (float) (hi - n.to) * hNota;
            g.setColour (col.withAlpha (0.30f + 0.70f * vel));
            g.fillRect (x1, y, x2 - x1, std::max (1.5f, hNota - 1.0f));
        }
    }

    // ---- la llista ----
    int getNumRows() override { return (int) visibles.size(); }
    void paintListBoxItem (int fila, juce::Graphics& g, int w, int h, bool triada) override
    {
        if (fila < 0 || fila >= (int) visibles.size()) return;
        const auto* p = visibles[(size_t) fila];
        if (triada) { g.setColour (tema::triat); g.fillRect (0, 0, w, h); g.setColour (tema::accent); g.fillRect (0, 0, 3, h); }
        g.setColour (triada ? tema::text : tema::textMig);
        g.setFont (dibuix::lletra (13.0f));
        const bool altre = ! p->compas.empty() && ! compasAra.empty() && p->compas != compasAra;
        const int xr = w - ampleRitme - 8;
        g.drawText (juce::String::fromUTF8 (p->nom.c_str()), ampleEstrella, 0, xr - ampleEstrella - (altre ? 38 : 8), h, juce::Justification::centredLeft, true);
        if (altre)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.5f));
            g.drawText (juce::String (p->compas), xr - 34, 0, 30, h, juce::Justification::centred);
        }
        // l'estrella
        juce::Path e;
        e.addStar ({ (float) ampleEstrella * 0.5f + 1.0f, (float) h * 0.5f }, 5, 2.8f, 6.4f);
        const bool pref = preferits::es (p->id);
        g.setColour (pref ? vintage::ledGroc : tema::suau.withAlpha (0.55f));
        if (pref) g.fillPath (e); else g.strokePath (e, juce::PathStrokeType (1.0f));
        pintaRitme (g, *p, juce::Rectangle<float> ((float) xr, 3.0f, (float) ampleRitme, (float) h - 6.0f), triada);
    }

    /** 1.133: el ritme del primer compàs, en petit. Guitarra: avall penja de dalt i amunt puja de baix; gris, apagat. */
    void pintaRitme (juce::Graphics& g, const mibase::guitarra::Patro& p, juce::Rectangle<float> r, bool triada) const
    {
        namespace gt = mibase::guitarra;
        const long long compas = std::max (960LL, mibase::piano::ticksCompas (p.compas.empty() ? std::string ("4/4") : p.compas));
        const int temps = (int) (compas / 960);
        for (int k = 0; k < temps; ++k)
        {
            g.setColour (juce::Colours::white.withAlpha (k == 0 ? 0.16f : 0.08f));
            g.fillRect (r.getX() + r.getWidth() * (float) k / (float) temps, r.getY(), 1.0f, r.getHeight());
        }
        const auto col = baix ? tema::accent : piano ? tema::midi : tema::guitarra;
        auto cop = [&] (long long t, long long pas, float forca, int sentit, bool apagat)   // sentit: 1 avall, -1 amunt, 0 des de baix
        {
            if (t >= compas) return;
            const float x = r.getX() + r.getWidth() * (float) t / (float) compas + 1.5f;
            const float w = juce::jlimit (2.0f, 4.0f, r.getWidth() * (float) pas / (float) compas - 2.0f), h = r.getHeight() * forca;
            g.setColour ((apagat ? tema::textMig : col).withAlpha (triada ? 1.0f : 0.8f));
            g.fillRect (x, sentit > 0 ? r.getY() : r.getBottom() - h, w, h);
        };
        if (baix)
        {
            const auto* q = mibase::baix::patro (p.id);
            if (q == nullptr) return;
            using G = mibase::baix::Grau;
            for (size_t i = 0; i < q->passos.size(); ++i)
            {
                const auto& x = q->passos[i];
                if (x.grau == G::Res || x.grau == G::Silenci) continue;
                cop ((long long) i * q->pasTicks, q->pasTicks, x.accent ? 1.0f : x.fluix ? 0.4f : 0.7f, 0, x.grau == G::Morta);
            }
            return;
        }
        if (piano)
        {
            const auto* q = mibase::piano::patro (p.id);
            if (q == nullptr) return;
            auto ma = [&] (const std::string& text, long long pas, float forca, int sentit)
            {
                long long t = 0;
                for (auto& s : juce::StringArray::fromTokens (juce::String::fromUTF8 (text.c_str()), true))
                {
                    if (s != "." && s != "_" && s != "-") cop (t, pas, forca, sentit, false);
                    t += pas;
                }
            };
            ma (q->dreta, q->pasDreta, 0.52f, 1);       // a dalt la mà dreta, a baix l'esquerra
            ma (q->esquerra, q->pasEsquerra, 0.36f, 0);
            return;
        }
        if (p.pasTicks <= 0 || p.passos.empty()) { cop (0, 960, 1.0f, 1, false); return; }
        for (size_t i = 0; i < p.passos.size(); ++i)
        {
            const auto& x = p.passos[i];
            const float f = x.accent ? 1.0f : x.suau ? 0.4f : 0.68f;
            const long long t = (long long) i * p.pasTicks;
            if (x.dit != gt::Dit::Cap) cop (t, p.pasTicks, f, 0, false);
            else if (x.cop == gt::Cop::Avall || x.cop == gt::Cop::MutAvall) cop (t, p.pasTicks, f, 1, x.cop == gt::Cop::MutAvall);
            else if (x.cop == gt::Cop::Amunt || x.cop == gt::Cop::MutAmunt) cop (t, p.pasTicks, f, -1, x.cop == gt::Cop::MutAmunt);
        }
    }
    juce::var getDragSourceDescription (const juce::SparseSet<int>& files) override
    {
        if (files.isEmpty() || files[0] < 0 || files[0] >= (int) visibles.size()) return {};
        const auto& id = visibles[(size_t) files[0]]->id;
        const std::string suf = mibase::sufixPart (part());
        return juce::String (prefixArrossega) + juce::String (tipus()) + ":" + juce::String (mans()) + ":" + juce::String::fromUTF8 ((suf.empty() ? id : id + "~" + suf).c_str());
    }
    void selectedRowsChanged (int fila) override
    {
        if (fila < 0 || fila >= (int) visibles.size() || visibles[(size_t) fila]->id == memoria().id) return;
        tria (fila, false);   // 1.125: un clic només el mira aquí (l'editor no canvia)
        if (preferits::dades().escoltaEnTriar) sona();   // 1.133
    }
    // 1.127: botó dret: amagar-lo de la llista (o esborrar-lo, si és teu)
    void listBoxItemClicked (int fila, const juce::MouseEvent& e) override
    {
        if (fila < 0 || fila >= (int) visibles.size()) return;
        if (! e.mods.isPopupMenu())
        {
            if (e.x < ampleEstrella)   // 1.133: l'estrella
            {
                preferits::commuta (visibles[(size_t) fila]->id);
                if (memoria().quins == 1) filtra(); else llista.repaintRow (fila);
            }
            return;
        }
        const auto id = visibles[(size_t) fila]->id;
        const auto nom = juce::String::fromUTF8 (visibles[(size_t) fila]->nom.c_str());
        const bool meu = esMeu (id);
        juce::PopupMenu m;
        m.addSectionHeader (nom);
        m.addItem (1, "Amaga'l de la llista"_ca);
        if (meu) m.addItem (2, "Esborra'l (és teu: no es pot recuperar)"_ca);
        if (amagats::quants() > 0) { m.addSeparator(); m.addItem (3, "Torna a mostrar els amagats ("_ca + juce::String (amagats::quants()) + ")"); }
        juce::Component::SafePointer<FinestraPatronsInstrument> jo (this);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [jo, id] (int r)
        {
            if (jo == nullptr || r <= 0) return;
            if (r == 1) amagats::amaga (id);
            else if (r == 3) amagats::mostraTots();
            else if (r == 2)
            {
                if (id.rfind ("baix:propi:", 0) == 0)
                {
                    auto v = mibase::baix::propis();
                    std::erase_if (v, [&] (const mibase::baix::Patro& x) { return x.id == id || x.de == id; });
                    mibase::baix::posaPropis (v);
                    baixos::desa();
                }
                else
                {
                    auto v = mibase::guitarra::propis();
                    std::erase_if (v, [&] (const mibase::guitarra::Patro& x) { return x.id == id || x.de == id; });
                    mibase::guitarra::posaPropis (v);
                    rasgueigs::desa();
                }
            }
            if (jo->memoria().id == id && r != 3) jo->memoria().id.clear();
            if (jo->memoria().id.empty() || mibase::guitarra::patro (jo->memoria().id) == nullptr)
            {
                const auto tots = jo->totsElsPatrons();
                for (auto* p : tots) if (! amagats::es (p->id)) { jo->memoria().id = p->id; break; }
            }
            jo->filtra();
            jo->canviat();
        });
    }
    void listBoxItemDoubleClicked (int fila, const juce::MouseEvent& e) override
    {
        if (fila < 0 || fila >= (int) visibles.size() || e.x < ampleEstrella) return;
        preferits::usat (visibles[(size_t) fila]->id);
        tria (fila, true);    // 1.125: doble clic: passa a ser el patró triat de l'editor (i se sent)
        sona();
    }
    juce::String getTooltipForRow (int fila) override
    {
        if (fila < 0 || fila >= (int) visibles.size()) return {};
        return nomGrup (visibles[(size_t) fila]->grup) + " · "_ca + juce::String::fromUTF8 (visibles[(size_t) fila]->dibuix.c_str());
    }
    void tria (int fila, bool aplica)
    {
        memoria().id = visibles[(size_t) fila]->id;
        perParts.setVisible (false);
        if (aplica && onTria) onTria (memoria().id);   // pot canviar la forma (els de rock porten powerchords)
        canviat();
    }

    // ---- escoltar ----
    void sona()
    {
        if (! onEscolta) return;
        if (prova) dibuixProva = prova (idVariacio(), mans());   // 1.133: la finestra es queda oberta: els acords poden haver canviat
        if (dibuixProva.notes.empty()) { avis = "Aquest patró no fa cap nota amb aquests acords"_ca; repaint(); return; }
        onEscolta (dibuixProva.notes);
        if (bucle) startTimer (juce::jmax (200, juce::roundToInt ((double) dibuixProva.durada * (msPerTick ? msPerTick() : 0.52))));
    }
    void posaBucle (bool b)
    {
        bucle = b;
        btBucle.setToggleState (b, juce::dontSendNotification);
        if (! b) stopTimer();
    }
    void timerCallback() override { if (bucle) sona(); else stopTimer(); }

    const bool piano, baix;
    juce::TextEditor cerca;
    Boto btGrup { "Grup: tots", std::nullopt, Boto::Estil::Secundari };
    juce::ListBox llista;
    Segmentat selVariacio { { "Original", "Estrofa", "Pont", "Tornada", "C" } };
    Segmentat selForma { { "Oberts", "Powerchords", "Oct. greus", "Oct. agudes" } };
    Boto btDreta { juce::String::fromUTF8 ("Mà dreta"), std::nullopt, Boto::Estil::Tecla };
    Boto btEsquerra { juce::String::fromUTF8 ("Mà esquerra"), std::nullopt, Boto::Estil::Tecla };
    Segmentat selOn { { "Tot el clip", juce::String::fromUTF8 ("1 compàs"), "4 compassos", "8 compassos" } };
    Boto btEscolta { "Escolta", std::nullopt, Boto::Estil::Secundari };
    Boto btBucle { "Bucle", std::nullopt, Boto::Estil::Tecla };
    Boto btAtura { "Para", std::nullopt, Boto::Estil::Secundari };
    Boto btPosa { "Posa'l a la pista", std::nullopt, Boto::Estil::Primari };
    // 1.133
    static constexpr int ampleEstrella = 26, ampleRitme = 116;
    Segmentat selQuins { { "Tots", "Preferits", "Recents", "Meus", "Apresos" } };
    Boto btCompas { juce::String::fromUTF8 ("Compàs"), std::nullopt, Boto::Estil::Tecla };
    Boto btTriar { "Escolta en triar", std::nullopt, Boto::Estil::Tecla };
    Boto btParts { juce::String::fromUTF8 ("Posa'l per parts…"), std::nullopt, Boto::Estil::Secundari };
    LlistaPerParts perParts;
    std::string compasAra;
    std::vector<const mibase::guitarra::Patro*> visibles;
    Prova dibuixProva;
    juce::Rectangle<int> zonaDibuix, zonaAvis;
    juce::String avis;
    bool bucle = false;
};

/** 1.133: la finestra de la biblioteca de patrons. Es queda oberta i a sobre de Mibase fins que es tanca amb la X. */
class FinestraPatronsFlotant : public juce::DocumentWindow
{
public:
    FinestraPatronsFlotant (std::unique_ptr<FinestraPatronsInstrument> p, std::function<void()> enTancar)
        : juce::DocumentWindow ("Biblioteca de patrons", juce::Colour (0xff121316), juce::DocumentWindow::closeButton), panell (p.get()), tancar (std::move (enTancar))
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
    ~FinestraPatronsFlotant() override
    {
        auto& d = preferits::dades();
        if (posat && (d.x != getX() || d.y != getY())) { d.x = getX(); d.y = getY(); preferits::desa(); }
    }
    void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { if (t) t(); }); }
    bool keyPressed (const juce::KeyPress& k) override { return panell->keyPressed (k); }
    FinestraPatronsInstrument* const panell;
private:
    std::function<void()> tancar;
    bool posat = false;
    juce::TooltipWindow tips { this, 600 };
};
