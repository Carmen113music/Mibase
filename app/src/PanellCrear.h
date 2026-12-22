// 1.47: la pestanya Crear del Song Creator (primera versió). Només s'inclou des de FinestraSongCreator.cpp (fa servir
// els seus ajudants: S, U, preparaEditor, tema, Boto...).
//
//  - Una frase («una cançó rollo indie español, força canyera, que soni a himne d'estadi, amb una intro íntima de piano
//    i veus») → estil(s), etiquetes (cadascuna amb un control de «gens» a «molt») i el que es demana per part.
//  - Tempo amb un control de «més lenta» a «més ràpida» (dins del que fan les cançons que encaixen).
//  - La proposta: tonalitat, tempo, estructura (blocs: clic per canviar el nom, allargar, escurçar, moure, afegir o
//    treure) i els acords de cada part; cada element té un dau (un altre) i un cadenat (no el toquis).

#include <mibase/Creador.h>
#include <mibase/Guitarra.h>
#include "Instruments.h"   // 1.77: els sons triats sonen amb els instruments de debò
#include "CreadorPistes.h"   // 1.79

class PanellCrear : public juce::Component, private juce::Timer
{
public:
    std::function<void (const juce::String&)> onMissatge;
    // 1.57: fa sonar un so pel servei d'àudio (nullptr atura)
    std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> onEscolta;
    // 1.79: «Passa a pistes» (ho fa l'estudi, si hi ha un projecte obert); retorna el que s'ha fet
    std::function<juce::String (const mibase::creador::Proposta&)> onPassaAPistes;
    // 1.117: la sessió (frase, petició i proposta) ha canviat: l'estudi la desa amb el projecte
    std::function<void (const std::string&)> onSessio;
    ~PanellCrear() override { atura(); }

    explicit PanellCrear (Biblioteca& b) : bib (b), atzar (std::random_device {}())
    {
        preparaEditor (frase, 14.0f);
        frase.setMultiLine (true, true);
        frase.setReturnKeyStartsNewLine (false);
        frase.setTextToShowWhenEmpty ("Descriu la cançó: «una cançó rollo indie español, força canyera, que soni a himne d'estadi, però amb una intro íntima de piano i veus»"_ca, tema::suau);
        frase.onReturnKey = [this] { interpreta(); };
        addAndMakeVisible (frase);
        for (auto* bt : { &btInterpreta, &btEstil, &btAfegeixEtiqueta, &btProposa, &btDauTon, &btCadTon, &btCadTempo, &btDauEstructura, &btCadEstructura, &btEscolta, &btDauGroove, &btCadGroove, &btSons, &btPistes })
        {
            bt->setMidaText (12.5f);
            addAndMakeVisible (bt);
        }
        btInterpreta.onClick = [this] { interpreta(); };
        btEstil.onClick = [this] { menuEstils(); };
        btAfegeixEtiqueta.onClick = [this] { menuEtiquetes(); };
        btProposa.onClick = [this] { proposaTot(); };
        btDauTon.setTooltip ("Una altra tonalitat"_ca);
        btDauTon.onClick = [this]
        {
            if (proposta.cadenatTon) return;
            const int s0 = sonant;
            if (s0 != -2) atura();
            mibase::creador::dauTonalitat (proposta, bib, peticio, atzar);   // 1.91.1: si canvia el mode, també els acords
            resized();
            repaint();
            if (s0 != -2) escolta (s0);
        };
        btCadTon.onClick = [this] { proposta.cadenatTon = ! proposta.cadenatTon; actualitzaCadenats(); };
        btCadTempo.onClick = [this] { proposta.cadenatTempo = ! proposta.cadenatTempo; actualitzaCadenats(); };
        btDauEstructura.setTooltip ("Una altra estructura (les parts amb cadenat mantenen els acords)"_ca);
        btDauEstructura.onClick = [this]
        {
            if (proposta.cadenatEstructura) return;
            mibase::creador::dauEstructura (proposta, bib, peticio, atzar);
            omplAcordsBuits();
            mibase::creador::allargaMinim (proposta);   // 1.80
            mibase::creador::aplicaPerParts (proposta, peticio);
            mibase::creador::dauArranjament (proposta, bib, peticio, atzar);   // 1.96: com ho fan les teves cançons
            posaSonsRecordats();
            refesFiles();
        };
        btCadEstructura.onClick = [this] { proposta.cadenatEstructura = ! proposta.cadenatEstructura; actualitzaCadenats(); };
        btEscolta.setTooltip ("Escolta la proposta: bateria, baix i acords"_ca);
        btEscolta.onClick = [this] { escolta (-1); };
        btPistes.setTooltip ("Buida el projecte obert (les pistes i els acords d'abans) i hi crea les pistes de la proposta des del compàs 1, amb els sons triats. Es pot desfer amb Ctrl+Z."_ca);
        btPistes.onClick = [this]   // 1.79
        {
            if (proposta.parts.empty()) return;
            atura();
            const auto t = onPassaAPistes ? onPassaAPistes (proposta) : juce::String ("Obre un projecte per passar-hi la proposta"_ca);
            if (onMissatge) onMissatge (t);
        };
        btDauGroove.setTooltip ("Un altre groove (d'entre les cançons que encaixen amb el que has demanat)"_ca);
        btDauGroove.onClick = [this]
        {
            if (proposta.groove.cadenat) return;
            if (! proposta.banda.empty()) mibase::creador::dauBanda (proposta, peticio, atzar);   // 1.75: una altra banda
            else mibase::creador::dauGroove (proposta, bib, peticio, atzar);
            if (sonant != -2) { const int s0 = sonant; atura(); escolta (s0); }
            repaint();
        };
        btCadGroove.setTooltip ("Cadenat del groove (o dels músics): el dau no el toca"_ca);
        btSons.onClick = [this] { menuSons(); };   // 1.77
        carregaSons();
        btCadGroove.onClick = [this] { proposta.groove.cadenat = ! proposta.groove.cadenat; actualitzaCadenats(); };

        tempo.setSliderStyle (juce::Slider::LinearHorizontal);
        tempo.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        tempo.setRange (0.0, 1.0, 0.0);
        tempo.setValue (0.5, juce::dontSendNotification);
        tempo.setColour (juce::Slider::thumbColourId, tema::accent);
        tempo.setColour (juce::Slider::trackColourId, tema::accent.withAlpha (0.5f));
        tempo.onValueChange = [this]
        {
            peticio.tempo = tempo.getValue();
            if (! proposta.cadenatTempo && ! proposta.parts.empty()) { mibase::creador::tornaTempo (proposta, bib, peticio); repaint(); }
        };
        addAndMakeVisible (tempo);
        // 1.128: com de fidel a les cançons o grups esmentats («semblant a Clicks»)
        fidelitat.setSliderStyle (juce::Slider::LinearHorizontal);
        fidelitat.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        fidelitat.setRange (0.0, 1.0, 0.05);
        fidelitat.setValue (peticio.fidelitat, juce::dontSendNotification);
        fidelitat.setColour (juce::Slider::thumbColourId, tema::accent);
        fidelitat.setColour (juce::Slider::trackColourId, tema::accent.withAlpha (0.5f));
        fidelitat.onValueChange = [this] { peticio.fidelitat = fidelitat.getValue(); repaint (zTitolFid.getUnion (zFidText)); };
        fidelitat.onDragEnd = [this] { if (! peticio.referencies.empty() && ! proposta.parts.empty()) proposaTot(); };
        addChildComponent (fidelitat);
        actualitzaCadenats();
        carregaMusics();   // 1.75
        vigilaSessio.startTimer (1500);   // 1.117
    }

    void actualitza() { refesEtiquetes(); refesFiles(); repaint(); }

    // 1.117: la sessió, per desar-la amb el projecte (buit = no hi ha res fet)
    std::string sessio() const
    {
        if (proposta.parts.empty() && frase.isEmpty() && peticio.etiquetes.empty() && peticio.estils.empty()) return {};
        return mibase::creador::sessioAText (frase.getText().toStdString(), peticio, proposta);
    }
    /** Posa la sessió d'un projecte (buit = el Creador queda en blanc). */
    void posaSessio (const std::string& text)
    {
        atura();
        std::string f;
        mibase::creador::Peticio p;
        mibase::creador::Proposta r;
        if (text.empty() || ! mibase::creador::sessioDeText (text, f, p, r)) { f.clear(); p = {}; r = {}; }
        frase.setText (juce::String::fromUTF8 (f.c_str()), juce::dontSendNotification);
        peticio = std::move (p);
        proposta = std::move (r);
        tempo.setValue (peticio.tempo, juce::dontSendNotification);
        fidelitat.setValue (peticio.fidelitat, juce::dontSendNotification);   // 1.128
        ultimaSessio = sessio();
        refesEtiquetes();
        actualitzaBotoEstil();
        actualitzaCadenats();
        refesFiles();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto titol = [&] (const juce::String& t, juce::Rectangle<int> r)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText (t.toUpperCase(), r, juce::Justification::centredLeft, true);
        };
        // columna de l'esquerra: la petició
        g.setColour (tema::lateral);
        g.fillRoundedRectangle (zonaEsq.toFloat(), 10.0f);
        titol ("Què vols?"_ca, zTitolFrase);
        titol ("Estil"_ca, zTitolEstil);
        titol ("Etiquetes (de gens a molt)"_ca, zTitolEtiquetes);
        if (files.empty())
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.0f));
            g.drawFittedText ("Escriu la frase i prem Interpreta, o afegeix etiquetes a mà."_ca, zEtiquetes.withHeight (36), juce::Justification::topLeft, 2);
        }
        for (auto& f : files)
        {
            g.setColour (f.valor < -0.05 ? tema::suau : tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText ("#" + S (f.nom), f.zNom, juce::Justification::centredLeft, true);
            g.setColour (f.cancons < 3 ? tema::errorText : tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawText (juce::String (f.cancons) + (f.cancons == 1 ? " cançó"_ca : " cançons"_ca), f.zCompte, juce::Justification::centredLeft, true);
            g.setColour (tema::suau);
            g.drawText (textValor (f.valor), f.zValor, juce::Justification::centredRight, true);
        }
        if (fidelitat.isVisible())   // 1.128
        {
            juce::String noms;
            for (auto& n : peticio.nomsReferencia) noms += (noms.isEmpty() ? "" : ", ") + S (n);
            titol ("Semblant a: "_ca + noms, zTitolFid);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.5f));
            g.drawText ("més a l'atzar"_ca, zFidText, juce::Justification::centredLeft);
            g.drawText ("més fidel"_ca, zFidText, juce::Justification::centredRight);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.5f, true));
            g.drawText (juce::String (juce::roundToInt (peticio.fidelitat * 100.0)) + " %", zFidText, juce::Justification::centred);
        }
        titol ("Tempo"_ca, zTitolTempo);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.5f));
        g.drawText ("més lenta"_ca, zTempoText, juce::Justification::centredLeft);
        g.drawText ("més ràpida"_ca, zTempoText, juce::Justification::centredRight);
        if (! proposta.parts.empty())
        {
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.5f, true));
            g.drawText (juce::String (juce::roundToInt (proposta.bpm)) + " bpm", zTempoText, juce::Justification::centred);
        }
        if (! proposta.parts.empty() && ! zonesXip.empty())
        {
            // 1.83: «He entès» per tocar: clica un instrument per posar-lo o treure'l d'aquella part
            titol ("HE ENTÈS (CLICA PER POSAR O TREURE)"_ca, zTitolParts);
            g.saveState();
            g.reduceClipRegion (zParts);
            g.setFont (dibuix::lletra (12.0f, true));
            g.setColour (tema::text);
            for (auto& [z, t] : etiquetesEntes) g.drawText (t, z, juce::Justification::centredLeft, false);
            g.setFont (dibuix::lletra (11.5f));
            for (size_t k = 0; k < zonesXip.size(); ++k)
            {
                const auto& x = zonesXip[k];
                const auto zf = x.z.toFloat().reduced (0.5f);
                const bool sobre = (int) k == sobreXip && x.clicable;
                if (x.actiu)
                {
                    g.setColour (tema::accent.withAlpha (sobre ? 0.38f : 0.24f));
                    g.fillRoundedRectangle (zf, 9.0f);
                    g.setColour (tema::accent);
                    g.drawRoundedRectangle (zf, 9.0f, 1.0f);
                    g.setColour (x.clicable ? tema::text : tema::textMig);
                }
                else
                {
                    if (sobre) { g.setColour (tema::sobre); g.fillRoundedRectangle (zf, 9.0f); }
                    g.setColour (tema::linia);
                    g.drawRoundedRectangle (zf, 9.0f, 1.0f);
                    g.setColour (tema::suau);
                }
                g.drawText (x.nom, x.z, juce::Justification::centred, false);
            }
            g.restoreState();
        }
        else if (const auto linies = liniesEntes(); ! linies.isEmpty())
        {
            // 1.81: el que ha entès (amb la proposta, qui toca a cada part de debò)
            titol ("HE ENTÈS"_ca, zTitolParts);
            auto r = zParts;
            const int alt = juce::jmax (16, r.getHeight() / juce::jmax (1, (int) linies.size()));
            for (auto& l : linies)
            {
                auto z = r.removeFromTop (alt);
                const int dosPunts = l.indexOfChar (':');
                g.setFont (dibuix::lletra (12.0f, true));
                g.setColour (tema::text);
                const auto nom = dosPunts > 0 ? l.substring (0, dosPunts + 1) : juce::String();
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), nom)) + 6;
                g.drawText (nom, z.removeFromLeft (w).withHeight (16), juce::Justification::topLeft, false);
                g.setFont (dibuix::lletra (12.0f));
                g.setColour (l.contains ("aviat") || l.contains ("no en t") ? tema::textMig : tema::textMig);
                g.drawFittedText (l.substring (dosPunts + 1).trim(), z, juce::Justification::topLeft, 2, 1.0f);
            }
        }

        // a la dreta: la proposta
        g.setColour (tema::lateral);
        g.fillRoundedRectangle (zonaDreta.toFloat(), 10.0f);
        if (proposta.parts.empty())
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (13.5f));
            g.drawFittedText ("Aquí sortirà la proposta: tonalitat, tempo, estructura i acords de cada part.\n\n"
                              "Cada cosa té un dau (proposa'n una altra) i un cadenat (aquesta no la toquis)."_ca,
                              zonaDreta.reduced (30), juce::Justification::centred, 6);
            return;
        }
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (17.0f, true));
        g.drawText (S (mibase::lector::nomTonalitat (proposta.to, proposta.menor)), zTon, juce::Justification::centredLeft);
        g.drawText (juce::String (juce::roundToInt (proposta.bpm)) + " bpm", zTempoProp, juce::Justification::centredLeft);
        {
            // 1.60: la durada i el groove de la cançó
            const int seg = juce::roundToInt (mibase::creador::duradaSegons (proposta));
            g.setFont (dibuix::lletra (17.0f, true));
            g.drawText (juce::String (seg / 60) + ":" + juce::String (seg % 60).paddedLeft ('0', 2), zDurada, juce::Justification::centredLeft);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawText ("DURADA"_ca, zDurada.withY (zDurada.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        }
        pintaMusics (g);   // 1.80
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText ("TONALITAT"_ca, zTon.withY (zTon.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("TEMPO ("_ca + juce::String (juce::roundToInt (proposta.bpmMin)) + "\xe2\x80\x93"_ca + juce::String (juce::roundToInt (proposta.bpmMax)) + ")",
                    zTempoProp.withY (zTempoProp.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("ESTRUCTURA (" + juce::String (compassosTotals()) + " COMPASSOS) \xc2\xb7 CLIC A UNA PART PER CANVIAR-LA \xc2\xb7 ARROSSEGA ELS L\xc3\x8dMITS"_ca, zTitolEstructura, juce::Justification::centredLeft, true);
        // els blocs de l'estructura
        for (size_t i = 0; i < blocs.size() && i < proposta.parts.size(); ++i)
        {
            const auto& p = proposta.parts[i];
            const auto r = blocs[i].toFloat().reduced (1.0f, 0.0f);
            g.setColour (colorPart (p.nom).withAlpha (i == (size_t) blocSobre ? 0.6f : 0.4f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (colorPart (p.nom));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (11.5f, true));
            if (r.getWidth() > 22) g.drawText (S (p.nom), r.reduced (4, 2).toNearestInt(), juce::Justification::topLeft, true);
            g.setFont (dibuix::lletra (10.5f));
            g.setColour (tema::textMig);
            if (r.getWidth() > 14) g.drawText (juce::String (p.compassos), r.reduced (4, 3).toNearestInt(), juce::Justification::bottomLeft, true);
        }
        titol ((int) filesAcords.size() > filesQueHiCaben ? "Acords i intensitat de cada part (roda: més parts)"_ca
                                                           : "Acords i intensitat de cada part (clica un acord per canviar-lo)"_ca, zTitolAcords);
        zonesAcord.clear();
        zonesIntensitat.clear();
        for (auto& fa : filesAcords)
        {
            if (fa.part >= proposta.parts.size()) continue;
            if (fa.z.getBottom() > zAcords.getBottom() || fa.z.getY() < zAcords.getY()) continue;   // 1.80: no hi cap
            const auto& p = proposta.parts[fa.part];
            const bool compacta = fa.z.getHeight() < 48;            // 1.80: tot en una línia (la intensitat, a la dreta)
            g.setColour (colorPart (p.nom));
            g.fillRoundedRectangle (fa.z.withWidth (4).toFloat().reduced (0.0f, 5.0f), 1.5f);
            const auto l1 = compacta ? fa.z : fa.z.withHeight (30);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText (S (p.nom), l1.withTrimmedLeft (42).withWidth (90), juce::Justification::centredLeft, true);
            juce::String gr;
            for (auto& x : p.graus) gr += (gr.isEmpty() ? "" : " ") + S (x);
            // 1.57: cada acord es pot clicar per canviar-lo
            g.setFont (dibuix::lletra (14.0f, true));
            auto za = l1.withTrimmedLeft (138).withWidth (juce::jmin (compacta ? 240 : 300, fa.z.getWidth() - 220));
            for (size_t j = 0; j < p.acords.size(); ++j)
            {
                const auto t = S (p.acords[j]);
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t)) + 4;
                if (w > za.getWidth()) break;
                const auto z = za.removeFromLeft (w);
                za.removeFromLeft (8);
                const bool sobre = z.contains (getMouseXYRelative());
                g.setColour (sobre ? tema::accent : tema::text);
                g.drawText (t, z, juce::Justification::centredLeft, false);
                zonesAcord.push_back ({ z, fa.part, j });
            }
            g.setColour (tema::accent);
            g.setFont (dibuix::lletra (12.0f));
            if (! compacta) g.drawText (gr, l1.withTrimmedLeft (450).withTrimmedRight (80), juce::Justification::centredLeft, true);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.5f));
            {
                // 1.60: la intensitat de la part (bateria i baix): suau, base, intensa, màxima
                auto zi = compacta ? juce::Rectangle<int> (fa.z.getRight() - 72 - 260, fa.z.getCentreY() - 10, 260, 20)
                                   : fa.z.withTrimmedTop (30).withTrimmedLeft (42).withHeight (20);
                if (! compacta) g.drawText ("Intensitat:"_ca, zi.removeFromLeft (70), juce::Justification::centredLeft, false);
                static const char* noms[4] = { "Suau", "Base", "Intensa", "Màxima" };
                for (int k = 0; k < 4; ++k)
                {
                    const auto t = juce::String::fromUTF8 (noms[k]);
                    g.setFont (dibuix::lletra (11.5f));
                    const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t)) + 16;
                    const auto z = zi.removeFromLeft (w).withSizeKeepingCentre (w, 18);
                    zi.removeFromLeft (5);
                    const bool on = p.intensitat == k;
                    g.setColour (on ? tema::accent.withAlpha (0.3f) : juce::Colour (0xff121216));
                    g.fillRoundedRectangle (z.toFloat(), 9.0f);
                    g.setColour (on ? tema::accent : tema::linia);
                    g.drawRoundedRectangle (z.toFloat().reduced (0.5f), 9.0f, 1.0f);
                    g.setColour (on ? tema::text : tema::suau);
                    g.drawText (t, z, juce::Justification::centred, false);
                    zonesIntensitat.push_back ({ z, fa.part, (size_t) k });
                }
            }
        }
        if (! proposta.avis.empty())
        {
            g.setColour (tema::errorText);
            g.setFont (dibuix::lletra (12.0f));
            g.drawText (S (proposta.avis), zAvis, juce::Justification::centredLeft, true);
        }
        else
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.0f));
            g.drawText ("Feta amb "_ca + juce::String (proposta.cancons) + " cançons de la biblioteca"_ca, zAvis, juce::Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        zonaEsq = r.removeFromLeft (juce::jlimit (320, 420, r.getWidth() * 34 / 100));
        r.removeFromLeft (14);
        zonaDreta = r;

        auto e = zonaEsq.reduced (16, 14);
        zTitolFrase = e.removeFromTop (18);
        frase.setBounds (e.removeFromTop (78));
        e.removeFromTop (6);
        btInterpreta.setBounds (e.removeFromTop (30).removeFromRight (btInterpreta.ampladaIdeal()));
        e.removeFromTop (10);
        zTitolEstil = e.removeFromTop (18);
        btEstil.setBounds (e.removeFromTop (30).withWidth (juce::jmin (e.getWidth(), juce::jmax (180, btEstil.ampladaIdeal()))));
        e.removeFromTop (10);
        zTitolEtiquetes = e.removeFromTop (18);
        auto peu = e.removeFromBottom (38);
        btProposa.setBounds (peu.withTrimmedTop (4));
        e.removeFromBottom (8);
        // per parts (si n'hi ha), tempo i el botó d'afegir etiqueta, de baix a dalt
        zonesXip.clear();
        etiquetesEntes.clear();
        if (! proposta.parts.empty())   // 1.83: «He entès» per tocar
        {
            const int cal = disposaEntes ({ e.getX(), 0, e.getWidth(), 100000 }, false);
            zParts = e.removeFromBottom (juce::jmin (cal, (int) (e.getHeight() * 0.62)));
            altEntes = cal;
            despEntes = juce::jlimit (0, juce::jmax (0, cal - zParts.getHeight()), despEntes);
            disposaEntes (zParts.withY (zParts.getY() - despEntes).withHeight (cal), true);
            zTitolParts = e.removeFromBottom (18);
            e.removeFromBottom (8);
        }
        else if (const int nl = (int) liniesEntes().size(); nl > 0)   // 1.81: «He entès»
        {
            zParts = e.removeFromBottom (juce::jmin (nl * 34, e.getHeight() / 2));
            zTitolParts = e.removeFromBottom (18);
            e.removeFromBottom (8);
        }
        zTempoText = e.removeFromBottom (18);
        tempo.setBounds (e.removeFromBottom (24));
        zTitolTempo = e.removeFromBottom (18);
        e.removeFromBottom (10);
        fidelitat.setVisible (! peticio.referencies.empty());   // 1.128
        zTitolFid = zFidText = {};
        if (fidelitat.isVisible())
        {
            zFidText = e.removeFromBottom (18);
            fidelitat.setBounds (e.removeFromBottom (24));
            zTitolFid = e.removeFromBottom (18);
            e.removeFromBottom (10);
        }
        btAfegeixEtiqueta.setBounds (e.removeFromBottom (28).withWidth (btAfegeixEtiqueta.ampladaIdeal()));
        e.removeFromBottom (6);
        zEtiquetes = e;
        for (auto& f : files)
        {
            if (e.getHeight() < 40) { f.slider->setVisible (false); f.treu->setVisible (false); f.zNom = f.zCompte = f.zValor = {}; continue; }
            auto fila = e.removeFromTop (44);
            auto dalt = fila.removeFromTop (18);
            f.treu->setBounds (dalt.removeFromRight (20));
            f.zValor = dalt.removeFromRight (70);
            f.zNom = dalt.removeFromLeft (juce::jmin (dalt.getWidth() - 70, 160));
            f.zCompte = dalt;
            f.slider->setBounds (fila.withTrimmedBottom (4));
            f.slider->setVisible (true);
            f.treu->setVisible (true);
        }

        auto d = zonaDreta.reduced (20, 16);
        auto capDalt = d.removeFromTop (60).withTrimmedTop (16);
        zTon = capDalt.removeFromLeft (200).withHeight (28);
        btDauTon.setBounds (zTon.getX() + 150, zTon.getY(), 30, 28);
        btCadTon.setBounds (zTon.getX() + 182, zTon.getY(), 30, 28);
        capDalt.removeFromLeft (40);
        zTempoProp = capDalt.removeFromLeft (150).withHeight (28);
        btCadTempo.setBounds (zTempoProp.getX() + 110, zTempoProp.getY(), 30, 28);
        capDalt.removeFromLeft (20);
        zDurada = capDalt.removeFromLeft (80).withHeight (28);
        // 1.80: «Músics i sons», un bloc a part: la banda (i el groove) a dalt; una targeta per instrument (qui toca i amb quin so)
        d.removeFromTop (10);
        const int nM = proposta.parts.empty() ? 4 : mibase::creador::numMusics (proposta);   // 1.81: tants músics com hi hagi
        // 1.83: l'«Acords 2» només surt si toca (ara cada instrument té el seu músic amb nom)
        auto amaga = [this] (int i) { return ! proposta.parts.empty() && i == mibase::creador::PaperAcords2 && mibase::creador::fontDe (proposta, i).empty(); };
        int nV = 0;
        for (int i = 0; i < nM; ++i) nV += amaga (i) ? 0 : 1;
        const int filesM = (nV + 3) / 4;
        zMusics = d.removeFromTop (44 + 62 * filesM);
        zCarta.assign ((size_t) nM, {}); zFont.assign ((size_t) nM, {}); zSo.assign ((size_t) nM, {});
        {
            auto m = zMusics.reduced (12, 8);
            auto cap = m.removeFromTop (24);
            btCadGroove.setBounds (cap.removeFromRight (30));
            cap.removeFromRight (2);
            btDauGroove.setBounds (cap.removeFromRight (30));
            cap.removeFromRight (8);
            cap.removeFromLeft (118);
            zBandaCap = cap.reduced (0, 1);
            zGroove = zBandaCap;
            m.removeFromTop (6);
            const int gap = 8, ample = (m.getWidth() - 3 * gap) / 4;
            juce::Rectangle<int> fila;
            int pos = 0;
            for (int i = 0; i < nM; ++i)
            {
                if (amaga (i)) continue;
                if (pos++ % 4 == 0) { fila = m.removeFromTop (56); m.removeFromTop (6); }
                zCarta[(size_t) i] = fila.removeFromLeft (ample);
                fila.removeFromLeft (gap);
                auto c = zCarta[(size_t) i].reduced (10, 5).withTrimmedLeft (4);
                c.removeFromTop (18);
                zFont[(size_t) i] = c.removeFromTop (20);
                zSo[(size_t) i] = c.removeFromTop (20);
            }
        }
        btCadGroove.setVisible (! proposta.parts.empty());
        btDauGroove.setVisible (! proposta.parts.empty());
        btSons.setVisible (false);   // 1.80: el so es tria a cada targeta
        d.removeFromTop (12);
        auto tEstr = d.removeFromTop (22);
        btCadEstructura.setBounds (tEstr.removeFromRight (30));
        tEstr.removeFromRight (4);
        btDauEstructura.setBounds (tEstr.removeFromRight (30));
        tEstr.removeFromRight (10);
        btEscolta.setBounds (tEstr.removeFromRight (btEscolta.ampladaIdeal()).withSizeKeepingCentre (btEscolta.ampladaIdeal(), 24));
        btEscolta.setVisible (! proposta.parts.empty());
        zTitolEstructura = tEstr;
        d.removeFromTop (6);
        zEstructura = d.removeFromTop (56);
        d.removeFromTop (12);
        {
            // 1.80: «Passa a pistes», gran, a baix a la dreta
            auto baix = d.removeFromBottom (44);
            btPistes.setBounds (baix.removeFromRight (220).withSizeKeepingCentre (220, 38));
            btPistes.setVisible (! proposta.parts.empty());
            zAvis = baix.withTrimmedRight (12);
        }
        zTitolAcords = d.removeFromTop (18);
        zAcords = d;
        refesBlocs();
        // 1.80: si no hi caben, les files s'estrenyen una mica; 1.81: i si encara no, es mouen amb la roda
        const int altFila = juce::jlimit (34, 56, zAcords.getHeight() / juce::jmax (1, (int) filesAcords.size()));
        filesQueHiCaben = juce::jmax (1, zAcords.getHeight() / altFila);
        despAcords = juce::jlimit (0, juce::jmax (0, (int) filesAcords.size() - filesQueHiCaben), despAcords);
        int y = zAcords.getY() - despAcords * altFila;
        for (auto& fa : filesAcords)
        {
            fa.z = { zAcords.getX(), y, zAcords.getWidth(), altFila - 4 };
            const bool visible = y >= zAcords.getY() && y + altFila - 4 <= zAcords.getBottom();
            const int yb = altFila - 4 < 48 ? fa.z.getCentreY() - 14 : y + 1;   // 1.80: a la línia compacta, centrats
            fa.play->setBounds (fa.z.getX() + 10, yb + 1, 28, 26);
            fa.dau->setBounds (fa.z.getRight() - 64, yb, 30, 28);
            fa.cadenat->setBounds (fa.z.getRight() - 32, yb, 30, 28);
            for (auto* b : { fa.play.get(), fa.dau.get(), fa.cadenat.get() }) b->setVisible (visible);
            y += altFila;
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        arrossegat = false;
        voraArr = e.mods.isPopupMenu() ? -1 : voraA (e.getPosition());
        if (voraArr >= 0)
        {
            xArr = e.x;
            cEsq0 = proposta.parts[(size_t) voraArr].compassos;
            cDre0 = proposta.parts[(size_t) voraArr + 1].compassos;
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (voraArr < 0 || (size_t) voraArr + 1 >= proposta.parts.size() || zEstructura.getWidth() <= 0) return;
        const double perCompas = (double) zEstructura.getWidth() / (double) std::max (1, compassosTotals());
        const int d = (int) std::lround ((e.x - xArr) / perCompas);
        const int esq = juce::jlimit (1, cEsq0 + cDre0 - 1, cEsq0 + d);
        if (esq == proposta.parts[(size_t) voraArr].compassos) return;
        if (! arrossegat) atura();
        arrossegat = true;
        proposta.parts[(size_t) voraArr].compassos = esq;
        proposta.parts[(size_t) voraArr + 1].compassos = cEsq0 + cDre0 - esq;
        refesBlocs();
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (voraA (e.getPosition()) >= 0) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); return; }
        int s = -1;
        for (size_t i = 0; i < blocs.size(); ++i) if (blocs[i].contains (e.getPosition())) s = (int) i;
        if (s != blocSobre) { blocSobre = s; repaint (zEstructura); }
        bool acord = false;
        for (auto& za : zonesAcord) acord = acord || za.z.contains (e.getPosition());
        for (auto& zi : zonesIntensitat) acord = acord || zi.z.contains (e.getPosition());
        if (acord || sobreAcord) repaint (zAcords);
        sobreAcord = acord;
        int xs = -1;   // 1.83
        if (zParts.contains (e.getPosition()))
            for (size_t k = 0; k < zonesXip.size(); ++k) if (zonesXip[k].clicable && zonesXip[k].z.contains (e.getPosition())) xs = (int) k;
        if (xs != sobreXip) { sobreXip = xs; repaint (zParts); }
        acord = acord || xs >= 0;
        const int zona = zonaMusics (e.getPosition());   // 1.80
        const bool groove = zona >= 0;
        if (zona != sobreMusics) { sobreMusics = zona; repaint (zMusics); }
        setMouseCursor (acord || s >= 0 || groove ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override   // 1.81: més parts de les que hi caben
    {
        if (zParts.contains (e.getPosition()) && altEntes > zParts.getHeight())   // 1.83
        {
            despEntes += w.deltaY < 0 ? 24 : -24;
            resized();
            repaint();
            return;
        }
        if (! zAcords.contains (e.getPosition()) || (int) filesAcords.size() <= filesQueHiCaben) return;
        despAcords += w.deltaY < 0 ? 1 : -1;
        resized();
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override { if (blocSobre >= 0) { blocSobre = -1; repaint (zEstructura); } if (sobreMusics >= 0) { sobreMusics = -1; repaint (zMusics); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (voraArr >= 0)   // 1.72: s'ha acabat d'arrossegar un límit
        {
            const bool fet = arrossegat;
            voraArr = -1;
            arrossegat = false;
            if (fet) { refesFiles(); repaint(); return; }
        }
        for (auto& x : zonesXip)   // 1.83: posa o treu un instrument d'una part
            if (x.clicable && zParts.contains (e.getPosition()) && x.z.contains (e.getPosition()))
            {
                mibase::creador::commutaEntes (peticio, proposta, x.part, x.clau, ! x.actiu);
                mibase::creador::aplicaInstruments (proposta, peticio);
                posaSonsRecordats();
                const int s0 = sonant;
                if (s0 != -2) atura();
                resized();
                repaint();
                if (s0 != -2) escolta (s0);
                return;
            }
        if (const int zona = zonaMusics (e.getPosition()); zona >= 0)   // 1.80
        {
            if (zona == 0) menuBanda (-1, zBandaCap);
            else if (zona < 1000 && zona - 1 == mibase::creador::musicVeu (proposta)) menuVeu (zona - 1, zFont[(size_t) zona - 1]);   // 1.91
            else if (zona < 1000 && mibase::creador::esGuitarraMibase (proposta, zona - 1)) menuGuitarra (zona - 1, zFont[(size_t) zona - 1]);   // 1.92
            else if (zona < 1000) menuBanda (zona - 1, zFont[(size_t) zona - 1]);
            else menuSons (zona - 1000, zSo[(size_t) zona - 1000]);
            return;
        }
        for (auto& za : zonesAcord)
            if (za.z.contains (e.getPosition())) { menuAcord (za.part, za.j); return; }
        for (auto& zi : zonesIntensitat)
            if (zi.z.contains (e.getPosition()) && zi.part < proposta.parts.size())
            {
                const auto nom = proposta.parts[zi.part].nom;
                for (auto& q : proposta.parts) if (q.nom == nom) { q.intensitat = (int) zi.j; q.intensitatTriada = true; }
                if (sonant != -2) { const int s0 = sonant; atura(); escolta (s0); }
                repaint();
                return;
            }
        for (size_t i = 0; i < blocs.size(); ++i)
            if (blocs[i].contains (e.getPosition())) { menuPart (i); return; }
    }

private:
    // ---- Petició ----
    void interpreta()
    {
        if (frase.getText().trim().isEmpty()) return;
        const double fid = peticio.fidelitat;   // 1.128: el lliscador es queda com estava
        peticio = mibase::creador::interpreta (U (frase.getText()), bib);
        peticio.fidelitat = fid;
        tempo.setValue (peticio.tempo, juce::dontSendNotification);
        refesEtiquetes();
        actualitzaBotoEstil();
        resized();
        if (onMissatge)
        {
            juce::String t = "Entès: "_ca;
            t += peticio.estils.empty() ? "cap estil" : S (peticio.estils[0]) + (peticio.estils.size() > 1 ? " i més" : "");
            t += " \xc2\xb7 "_ca + juce::String ((int) peticio.etiquetes.size()) + (peticio.etiquetes.size() == 1 ? " etiqueta"_ca : " etiquetes"_ca);
            for (auto& n : peticio.nomsReferencia) t += " \xc2\xb7 semblant a "_ca + S (n);   // 1.128
            for (auto& n : peticio.noTrobades) t += " \xc2\xb7 no tinc a la biblioteca: "_ca + S (n);
            if (! peticio.parts.empty()) t += " \xc2\xb7 peticions per a "_ca + juce::String ((int) peticio.parts.size()) + (peticio.parts.size() == 1 ? " part" : " parts");
            onMissatge (t);
        }
        proposaTot();
    }

    void menuEstils()
    {
        juce::PopupMenu m;
        for (size_t i = 0; i < bib.estils.size(); ++i)
            m.addItem ((int) i + 1, S (bib.estils[i]), true, std::find (peticio.estils.begin(), peticio.estils.end(), bib.estils[i]) != peticio.estils.end());
        if (bib.estils.empty()) m.addItem (-1, "Encara no hi ha estils (es creen al Lector)"_ca, false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btEstil), [this, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || r > (int) bib.estils.size()) return;
            const auto& e = bib.estils[(size_t) r - 1];
            auto it = std::find (peticio.estils.begin(), peticio.estils.end(), e);
            if (it != peticio.estils.end()) peticio.estils.erase (it); else peticio.estils.push_back (e);
            actualitzaBotoEstil();
            refesEtiquetes();
        });
    }

    // ---- 1.77: els sons de cada instrument ----
    static juce::File fitxerSons() { return carpetaSongCreator().getChildFile ("sons-creador.json"); }
    static std::vector<mibase::creador::SoPaper> totsElsSons (const mibase::creador::Proposta& r)   // 1.81
    {
        std::vector<mibase::creador::SoPaper> v;
        for (int i = 0; i < mibase::creador::numMusics (r); ++i) v.push_back (mibase::creador::soDe (r, i));
        return v;
    }

    /** L'instrument de debò per a un so triat (el mateix que tindria una pista), creat fora del fil d'àudio. */
    static mibase::creador::CreaInstrument creaInstrument (std::vector<mibase::creador::SoPaper> sons)
    {
        return [sons] (int paper) -> mibase::creador::InstrumentPaper
        {
            if (paper < 0 || paper >= (int) sons.size() || sons[(size_t) paper].buit()) return {};
            const auto t = creadorpistes::plantilla (sons[(size_t) paper], paper, false);   // 1.79: la mateixa que tindrà la pista
            std::vector<int> notes;
            for (auto& f : t.files) notes.push_back (f.nota);
            auto ins = Instruments::perExportar (44100.0, 256, juce::File()) (t);
            return { ins, notes };
        };
    }

    void desaSons()
    {
        juce::Array<juce::var> v;
        for (auto& so : proposta.sons)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("instrument", S (so.instrument));
            o->setProperty ("estat", S (so.estat));
            o->setProperty ("kit", S (so.kit));
            o->setProperty ("nom", S (so.nom));
            v.add (juce::var (o));
        }
        carpetaSongCreator().createDirectory();
        fitxerSons().replaceWithText (juce::JSON::toString (juce::var (v)));
    }

    // 1.84: el so de cada músic amb nom (Piano, Cordes, Guitarra arpegiada...) es recorda d'una cançó a l'altra
    std::map<std::string, mibase::creador::SoPaper> sonsMusics;
    static juce::File fitxerSonsMusics() { return carpetaSongCreator().getChildFile ("sons-musics.json"); }
    void desaSonsMusics()
    {
        auto* arrel = new juce::DynamicObject();
        for (auto& [nom, so] : sonsMusics)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("instrument", S (so.instrument));
            o->setProperty ("estat", S (so.estat));
            o->setProperty ("kit", S (so.kit));
            o->setProperty ("nom", S (so.nom));
            arrel->setProperty (S (nom), juce::var (o));
        }
        carpetaSongCreator().createDirectory();
        fitxerSonsMusics().replaceWithText (juce::JSON::toString (juce::var (arrel)));
    }
    void carregaSonsMusics()
    {
        const auto v = juce::JSON::parse (fitxerSonsMusics());
        if (auto* o = v.getDynamicObject())
            for (auto& pr : o->getProperties())
            {
                mibase::creador::SoPaper so;
                so.instrument = pr.value["instrument"].toString().toStdString();
                so.estat = pr.value["estat"].toString().toStdString();
                so.kit = pr.value["kit"].toString().toStdString();
                so.nom = pr.value["nom"].toString().toStdString();
                sonsMusics[pr.name.toString().toStdString()] = so;
            }
    }
    void posaSonsRecordats()
    {
        for (auto& e : proposta.extres)
            if (const auto it = sonsMusics.find (e.nom); it != sonsMusics.end()) e.so = it->second;
    }

    void carregaSons()
    {
        carregaSonsMusics();
        const auto v = juce::JSON::parse (fitxerSons());
        if (! v.isArray()) return;
        for (int i = 0; i < mibase::creador::numPapers && i < v.size(); ++i)
        {
            auto& so = proposta.sons[(size_t) i];
            so.instrument = v[i]["instrument"].toString().toStdString();
            so.estat = v[i]["estat"].toString().toStdString();
            so.kit = v[i]["kit"].toString().toStdString();
            so.nom = v[i]["nom"].toString().toStdString();
        }
        actualitzaBotoSons();
    }

    void actualitzaBotoSons()
    {
        
        juce::String t;
        for (int p = 0; p < mibase::creador::numPapers; ++p)
            t += S (mibase::creador::nomMusic (proposta, p)) + ": " + (proposta.sons[(size_t) p].buit() ? "so de prova"_ca : S (proposta.sons[(size_t) p].nom)) + (p < 3 ? "\n" : "");
        btSons.setTooltip ("Amb quins sons sona la proposta (i, en passar-la a pistes, quins instruments tindran)\n"_ca + t);
        btSons.setColorIcona (std::any_of (proposta.sons.begin(), proposta.sons.end(), [] (auto& x) { return ! x.buit(); }) ? tema::accent : juce::Colour());
    }

    void menuSons (int nomesPaper = -1, std::optional<juce::Rectangle<int>> on = std::nullopt)   // 1.80: d'un sol instrument
    {
        struct Accio { int paper; mibase::creador::SoPaper so; };
        auto accions = std::make_shared<std::vector<Accio>>();
        auto item = [&] (juce::PopupMenu& m, const juce::String& text, int paper, mibase::creador::SoPaper so)
        {
            const auto& ara = mibase::creador::soDe (proposta, paper);
            const bool marcat = ara.instrument == so.instrument && ara.estat == so.estat && ara.kit == so.kit;
            accions->push_back ({ paper, so });
            m.addItem ((int) accions->size(), text, true, marcat);
        };
        // els sintes de Mibase, amb els seus presets per categories
        auto sinte = [&] (juce::PopupMenu& m, int paper, const char* titol, const char* id, const auto& presets)
        {
            juce::PopupMenu sub;
            std::map<std::string, juce::PopupMenu> perCat;
            std::vector<std::string> ordre;
            for (auto& pr : presets)
            {
                if (! perCat.count (pr.categoria)) ordre.push_back (pr.categoria);
                mibase::creador::SoPaper so { id, pr.estat + ";pnom=" + pr.nom, {}, std::string (titol) + " \xc2\xb7 " + pr.nom };
                item (perCat[pr.categoria], S (pr.nom), paper, so);
            }
            for (auto& c : ordre) sub.addSubMenu (S (c), perCat[c]);
            m.addSubMenu (juce::String ("Mibase ") + titol, sub, true, juce::Image(), mibase::creador::soDe (proposta, paper).instrument == id);
        };
        
        juce::PopupMenu m;
        // 1.84: lloc per a tants músics com calgui (abans només 4: el piano, les cordes... no podien triar GM ni SoundFont)
        const int baseGM = 1000000, baseSf2 = 10000000;
        const auto gmActual = [&] (int paper) { return mibase::gm::programa (mibase::creador::soDe (proposta, paper).instrument); };
        for (int p = 0; p < mibase::creador::numMusics (proposta); ++p)
        {
            if (nomesPaper >= 0 && p != nomesPaper) continue;
            juce::PopupMenu sub;
            if (nomesPaper >= 0) sub.addSectionHeader ("So de: "_ca + S (mibase::creador::nomMusic (proposta, p)));
            item (sub, "So de prova (el senzill del Creador)"_ca, p, {});
            sub.addSeparator();
            if (p == mibase::creador::PaperBateria)
            {
                for (auto& k : kits::llista())
                    item (sub, k.nom == mibase::bateria::kitIntern ? "Kit intern de Mibase"_ca : "Kit: "_ca + S (k.nom), p,
                          { mibase::instrumentKit, {}, k.nom, k.nom == mibase::bateria::kitIntern ? std::string ("Kit intern") : "Kit " + k.nom });
            }
            else
            {
                sinte (sub, p, "SUB & BASS", mibase::subbass::idInstrument, mibase::subbass::presetsFabrica());
                sinte (sub, p, "VINTAGE", mibase::analogic::idInstrument, mibase::analogic::presetsFabrica());
                sinte (sub, p, "ATMOS", mibase::atmos::idInstrument, mibase::atmos::presetsFabrica());
                sinte (sub, p, "LEAD", mibase::lead::idInstrument, mibase::lead::presetsFabrica());
                sinte (sub, p, "NEO", mibase::neo::idInstrument, mibase::neo::presetsFabrica());
                sinte (sub, p, "Vocal Melody", mibase::vocal::idInstrument, mibase::vocal::presetsFabrica());   // 1.91: la veu que taral·leja
                sub.addSeparator();
                if (bancgm::hiEs()) sub.addSubMenu ("General MIDI (128 sons)"_ca, bancgm::menu (baseGM + p * 1000, gmActual (p)), true, juce::Image(), gmActual (p) >= 0);
                else sub.addItem (-1, "General MIDI: encara no tens el banc (es baixa des d'una pista MIDI)"_ca, false);
                sub.addSubMenu ("Guitarres i baixos (SoundFonts)"_ca, guitarres::menu (baseSf2 + p * 10000, mibase::creador::soDe (proposta, p).instrument), true, juce::Image(),
                                mibase::creador::soDe (proposta, p).instrument.rfind ("sf2:", 0) == 0);
            }
            const auto& ara = mibase::creador::soDe (proposta, p);
            if (nomesPaper >= 0) m = sub;
            else m.addSubMenu (S (mibase::creador::nomMusic (proposta, p)) + ": " + (ara.buit() ? "so de prova"_ca : S (ara.nom)), sub);
        }
        m.addSeparator();
        m.addItem (-1, "Els VST3 es poden posar a les pistes després de «Passa a pistes»"_ca, false);
        m.showMenuAsync (on ? juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (*on)) : juce::PopupMenu::Options().withTargetComponent (&btSons),
                         [this, accions, baseGM, baseSf2, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r == 0) return;
            int paper = -1;
            mibase::creador::SoPaper so;
            if (r > 0 && r <= (int) accions->size()) { paper = (*accions)[(size_t) r - 1].paper; so = (*accions)[(size_t) r - 1].so; }
            else if (r >= baseGM && r < baseSf2)
            {
                paper = (r - baseGM) / 1000;
                const int prog = (r - baseGM) % 1000;
                if (prog > 127) return;
                so.instrument = mibase::gm::instrument (prog);
                so.nom = std::string ("GM \xc2\xb7 ") + mibase::gm::nomPrograma (prog);
            }
            else if (r >= baseSf2)
            {
                paper = (r - baseSf2) / 10000;
                so.instrument = guitarres::tria ((r - baseSf2) % 10000);
                if (so.instrument.empty()) return;
                mibase::gm::RefSf2 ref;
                so.nom = mibase::gm::llegeixRef (so.instrument, ref) && ! ref.nom.empty() ? ref.nom : std::string ("SoundFont");
            }
            if (paper < 0 || paper >= mibase::creador::numMusics (proposta)) return;
            mibase::creador::soDe (proposta, paper) = so;
            if (paper >= mibase::creador::numPapers)   // 1.84: es recorda per a la propera cançó
            {
                sonsMusics[proposta.extres[(size_t) (paper - mibase::creador::numPapers)].nom] = so;
                desaSonsMusics();
            }
            desaSons();
            actualitzaBotoSons();
            if (onMissatge) onMissatge (S (mibase::creador::nomMusic (proposta, paper)) + ": " + (so.buit() ? "so de prova"_ca : S (so.nom)) + (so.instrument.rfind ("sf2:", 0) == 0 || mibase::gm::programa (so.instrument) >= 0 ? " (el primer cop pot trigar uns segons a carregar)"_ca : juce::String()));
            if (sonant != -2) { const int s0 = sonant; atura(); escolta (s0); }
        });
    }

    // ---- 1.75: els músics (estils de Jammer importats) ----
    static juce::File fitxerMusics() { return carpetaSongCreator().getChildFile ("musics.txt"); }

    void carregaMusics()
    {
        if (mibase::musics::actual() != nullptr) return;
        juce::Thread::launch ([]
        {
            const auto f = fitxerMusics();
            if (! f.existsAsFile()) return;
            auto b = std::make_shared<mibase::musics::Biblioteca>();
            if (mibase::musics::llegeix (f.loadFileAsString().toStdString(), *b) && ! b->musics.empty()) mibase::musics::posaActual (b);
        });
    }

    // 1.91: qui fa la melodia de la veu: la que ha après de les teves cançons, un Melody Player de Jammer o ningú
    void menuVeu (int paper, juce::Rectangle<int> on)
    {
        namespace cr = mibase::creador;
        if (paper < cr::numPapers || paper >= cr::numMusics (proposta)) return;
        const auto& ex = proposta.extres[(size_t) (paper - cr::numPapers)];
        auto claus = std::make_shared<std::vector<std::string>>();
        juce::PopupMenu m;
        m.addSectionHeader ("Qui fa la melodia de la veu"_ca);
        auto item = [&] (juce::PopupMenu& menu, const juce::String& text, const std::string& clau)
        {
            claus->push_back (clau);
            menu.addItem ((int) claus->size(), text, true, ex.font == clau || (clau == "-" && (ex.font.empty() || ex.font == "=")));
        };
        const int n = proposta.veu.cancons;
        item (m, "Apresa de les teves cançons ("_ca + juce::String (n) + (n == 1 ? " cançó amb veu)"_ca : " cançons amb veu)"_ca), "-");
        const auto mp = cr::melodyPlayers();
        if (! mp.empty())
        {
            std::map<std::string, juce::PopupMenu> perEstil;
            for (auto& [id, nom] : mp)
            {
                const auto estil = id.substr (0, id.find ('|'));
                claus->push_back ("m:" + id);
                perEstil[estil].addItem ((int) claus->size(), S (nom), true, ex.font == "m:" + id);
            }
            juce::PopupMenu sub;
            for (auto& [e, menu] : perEstil) sub.addSubMenu (S (e), menu);
            m.addSubMenu ("Un Melody Player de Jammer"_ca, sub, true, juce::Image(), ex.font.rfind ("m:", 0) == 0);
        }
        else
            m.addItem (-1, "Melody Players de Jammer: importa'ls des de «Banda» (no n'hi ha cap)"_ca, false);
        item (m, "Cap (la veu no canta)"_ca, "x");
        m.addSeparator();
        m.addItem (5000, "Una altra melodia a tota la cançó"_ca, ex.font != "x");
        if (n < cr::minimCanconsVeu)
            m.addItem (-1, "Poques cançons amb la veu analitzada: es completa amb regles generals"_ca, false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (on)),
                         [this, paper, claus, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || paper >= cr::numMusics (proposta)) return;
            const int s0 = sonant;
            if (s0 != -2) atura();
            if (r == 5000) cr::unAltrePatro (proposta, -1, paper);
            else if (r <= (int) claus->size()) proposta.extres[(size_t) (paper - cr::numPapers)].font = (*claus)[(size_t) r - 1];   // continua sent de la frase
            resized();
            repaint();
            if (s0 != -2) escolta (s0);
        });
    }

    // 1.92: el patró de guitarra (de Mibase) d'aquest músic: un per a tota la cançó; cada part en toca la seva variació
    void menuGuitarra (int paper, juce::Rectangle<int> on)
    {
        namespace cr = mibase::creador;
        namespace gt = mibase::guitarra;
        const auto ara = cr::patroGuitarra (proposta, paper);
        const auto llista = cr::patronsGuitarra (proposta, paper);
        auto ids = std::make_shared<std::vector<std::string>>();
        juce::PopupMenu m;
        m.addSectionHeader ("Patró de guitarra (tota la cançó; cada part en fa la variació)"_ca);
        if (proposta.canconsAcomp > 0)
            m.addItem (-1, "Triat també pel ritme de l'acompanyament de "_ca + juce::String (proposta.canconsAcomp) + " cançons teves"_ca, false);
        auto item = [&] (juce::PopupMenu& menu, const gt::Patro& p)
        {
            ids->push_back (p.id);
            menu.addItem ((int) ids->size(), S (p.nom) + (p.dibuix.empty() ? juce::String() : "   " + S (p.dibuix)), true, p.id == ara);
        };
        for (size_t i = 0; i < llista.size() && i < 10; ++i) if (const auto* p = gt::patro (llista[i].first)) item (m, *p);
        // tots, per grups (només els de 4/4)
        std::map<std::string, juce::PopupMenu> grups;
        std::vector<std::string> ordre;
        auto afegeixGrup = [&] (const gt::Patro& p)
        {
            if (p.piano || p.compas != "4/4" || p.passos.empty() || ! p.de.empty()) return;
            if (! grups.count (p.grup)) ordre.push_back (p.grup);
            item (grups[p.grup], p);
        };
        for (auto& p : gt::patrons()) afegeixGrup (p);
        for (auto& p : gt::propis()) afegeixGrup (p);
        juce::PopupMenu tots;
        for (auto& g : ordre) tots.addSubMenu (S (g), grups[g]);
        m.addSubMenu ("Tots els patrons"_ca, tots);
        m.addSeparator();
        m.addItem (50001, "Un altre patró"_ca);
        m.addItem (50002, "No toca"_ca);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (on)),
                         [this, paper, ids, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || paper >= cr::numMusics (proposta)) return;
            const int s0 = sonant;
            if (s0 != -2) atura();
            if (r == 50001) cr::unAltrePatroGuitarra (proposta, paper);
            else if (r == 50002)
            {
                if (paper >= cr::numPapers) proposta.extres[(size_t) (paper - cr::numPapers)].font = "x";
                else proposta.fonts[(size_t) paper] = "x";
            }
            else if (r <= (int) ids->size()) cr::posaPatroGuitarra (proposta, paper, (*ids)[(size_t) r - 1]);
            if (onMissatge) onMissatge (S (cr::nomMusic (proposta, paper)) + ": "_ca + textFont (paper));
            resized();
            repaint();
            if (s0 != -2) escolta (s0);
        });
    }

    void menuBanda (int nomesPaper = -1, std::optional<juce::Rectangle<int>> on = std::nullopt)   // 1.80: d'un sol instrument
    {
        // 1.75: una banda per a tot; 1.76: o cada instrument d'un lloc (la biblioteca o una banda);
        // 1.78: el músic d'acords de cada banda (guitarra, piano...) i un segon instrument d'acords
        struct Accio { int paper; std::string clau, music; };   // paper: -2 sense músics, -1 tota la banda, 10+ un altre groove
        auto accions = std::make_shared<std::vector<Accio>>();
        juce::PopupMenu m;
        const auto bibM = mibase::musics::actual();
        auto afegeix = [&] (juce::PopupMenu& menu, const juce::String& text, int paper, const std::string& clau, const std::string& music, bool marcat)
        {
            accions->push_back ({ paper, clau, music });
            menu.addItem ((int) accions->size() + 100, text, true, marcat);
        };
        const auto acords = [] (int paper) { return paper >= mibase::creador::PaperAcords; };   // 1.81: i els músics de més
        // una banda al menú: per als acords, un submenú amb els seus músics
        auto itemBanda = [&] (juce::PopupMenu& menu, const juce::String& text, int paper, const std::string& clau, bool marcada,
                              const std::string& clauLlista = {})
        {
            if (! acords (paper)) { afegeix (menu, text, paper, clau, {}, marcada); return; }
            juce::PopupMenu sub;
            const auto triat = marcada ? mibase::creador::musicDe (proposta, paper) : std::string();
            for (auto& mu : mibase::creador::musicsAcords (clauLlista.empty() ? clau : clauLlista)) afegeix (sub, S (mu), paper, clau, mu, mu == triat);
            menu.addSubMenu (text, sub, true, juce::Image(), marcada);
        };
        auto llistaBandes = [&] (juce::PopupMenu& menu, int paper, const std::string& actual)
        {
            if (bibM == nullptr) return;
            menu.addSectionHeader ("Les que encaixen amb el que has demanat"_ca);
            const auto adients = mibase::creador::bandesPer (peticio, proposta.bpm, acords (paper) ? mibase::creador::PaperAcords : paper);
            for (size_t k = 0; k < adients.size() && k < 8; ++k)
                itemBanda (menu, S (adients[k].first.nom()), paper, adients[k].first.clau(), adients[k].first.clau() == actual);
            juce::PopupMenu totes;
            std::map<std::string, juce::PopupMenu> perEstil;
            for (auto& b : mibase::musics::bandes (*bibM))
            {
                if (b.tempsPerCompas != 4) continue;   // de moment el Creador fa cançons de 4/4
                if (paper == mibase::creador::PaperBateria && ! b.te (*bibM, mibase::musics::Rol::Bateria) && ! b.te (*bibM, mibase::musics::Rol::Peca)) continue;
                if (paper == mibase::creador::PaperBaix && ! b.te (*bibM, mibase::musics::Rol::Baix)) continue;
                if (acords (paper) && ! b.te (*bibM, mibase::musics::Rol::Ritme)) continue;
                itemBanda (perEstil[b.estil], S (b.variant.empty() ? b.estil : b.variant), paper, b.clau(), b.clau() == actual);
            }
            for (auto& [e, sub] : perEstil) totes.addSubMenu (S (e), sub);
            menu.addSubMenu ("Totes"_ca, totes);
        };

        const bool cap = proposta.banda.empty() && std::all_of (proposta.fonts.begin(), proposta.fonts.end(), [] (auto& f) { return f.empty() || f == "-"; });
        afegeix (m, "Sense músics: tot de la biblioteca (el que ha après de les teves cançons)"_ca, -2, "", "", cap);
        if (bibM != nullptr)
        {
            juce::PopupMenu tota;
            llistaBandes (tota, -1, proposta.banda);
            m.addSubMenu ("Tota la banda"_ca, tota, true, nullptr, ! proposta.banda.empty());
            m.addSeparator();
            m.addSectionHeader ("Cada instrument d'un lloc"_ca);
            
            for (int paper = 0; paper < mibase::creador::numPapers; ++paper)
            {
                if (nomesPaper >= 0 && paper != nomesPaper) continue;
                juce::PopupMenu sub;
                if (nomesPaper >= 0) sub.addSectionHeader ("Qui toca: "_ca + S (mibase::creador::nomMusic (proposta, paper)));
                const auto& f = proposta.fonts[(size_t) paper];
                const bool segon = paper == mibase::creador::PaperAcords2;
                if (segon) afegeix (sub, "Cap (un sol instrument d'acords)"_ca, paper, "", "", f.empty() || f == "-");
                else afegeix (sub, paper == mibase::creador::PaperAcords ? "Acords suaus (sense músic)"_ca
                                   : paper == mibase::creador::PaperBaix ? "De la biblioteca: seguint el bombo"_ca : "De la biblioteca (el groove de les teves cançons)"_ca,
                              paper, "-", "", (f == "-" && ! mibase::creador::baixApres (proposta)) || (f.empty() && proposta.banda.empty()));
                if (paper == mibase::creador::PaperBaix)   // 1.86
                    afegeix (sub, "De la biblioteca: les línies de baix apreses de les teves cançons"_ca, paper, "-", "apres", mibase::creador::baixApres (proposta));
                if (! segon) afegeix (sub, "Cap (aquest instrument no toca)"_ca, paper, "x", "", f == "x");   // 1.79
                if (! proposta.banda.empty())
                    itemBanda (sub, "Com la banda de dalt ("_ca + nomBanda (proposta.banda) + ")", paper, segon ? "=" : "", (segon ? f == "=" : (f.empty() || f == "=")), proposta.banda);
                if (! acords (paper) && proposta.groove.hiHa)
                    afegeix (sub, "Un altre groove de la biblioteca"_ca, paper + 100000, "-", "", false);
                sub.addSeparator();
                llistaBandes (sub, paper, f.empty() || f == "-" || f == "=" ? std::string() : f);
                const auto font = mibase::creador::fontDe (proposta, paper);
                juce::String txt = mibase::creador::calla (proposta, paper) ? "cap"_ca : font.empty() ? (segon ? "cap"_ca : paper == mibase::creador::PaperAcords ? "suaus"_ca
                                   : paper == mibase::creador::PaperBaix && mibase::creador::baixApres (proposta) ? "línies apreses"_ca : "biblioteca"_ca) : nomBanda (font);
                if (const auto mu = mibase::creador::musicDe (proposta, paper); ! mu.empty() && ! font.empty()) txt += " (" + S (mu) + ")";
                if (nomesPaper >= 0) m = sub;
                else m.addSubMenu (S (mibase::creador::nomMusic (proposta, paper)) + ": " + txt, sub);
            }
            // 1.81: un músic de més (el que ha posat la frase)
            if (nomesPaper >= mibase::creador::numPapers && nomesPaper < mibase::creador::numMusics (proposta))
            {
                const auto& ex = proposta.extres[(size_t) (nomesPaper - mibase::creador::numPapers)];
                juce::PopupMenu sub;
                sub.addSectionHeader ("Qui toca: "_ca + S (ex.nom));
                afegeix (sub, "Treu aquest músic"_ca, nomesPaper, "x", "", false);
                if (ex.rol == 0)
                {
                    if (! proposta.banda.empty())
                        itemBanda (sub, "Com la banda de dalt ("_ca + nomBanda (proposta.banda) + ")", nomesPaper, "=", ex.font.empty() || ex.font == "=", proposta.banda);
                    sub.addSeparator();
                    llistaBandes (sub, nomesPaper, ex.font.empty() || ex.font == "=" ? std::string() : ex.font);
                }
                m = sub;
            }
        }
        m.addSeparator();
        m.addItem (2, bibM == nullptr ? "Importa músics de Jammer..."_ca : "Torna a importar músics de Jammer..."_ca);
        if (nomesPaper >= 0 && bibM == nullptr)
        {
            // sense músics importats: només la biblioteca (o cap)
            m = {};
            const bool acordsP = nomesPaper >= mibase::creador::PaperAcords;
            afegeix (m, acordsP ? "Acords suaus (sense músic)"_ca : "De la biblioteca (el groove de les teves cançons)"_ca, nomesPaper, "-", "", ! mibase::creador::calla (proposta, nomesPaper));
            if (nomesPaper == mibase::creador::PaperBaix)   // 1.86
                afegeix (m, "De la biblioteca: les línies de baix apreses de les teves cançons"_ca, nomesPaper, "-", "apres", mibase::creador::baixApres (proposta));
            afegeix (m, "Cap (aquest instrument no toca)"_ca, nomesPaper, "x", "", mibase::creador::calla (proposta, nomesPaper));
            m.addSeparator();
            m.addItem (2, "Importa músics de Jammer..."_ca);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (on ? *on : zGroove)),
                         [this, accions, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            if (r == 2) { importaMusics(); return; }
            if (r <= 100 || r - 101 >= (int) accions->size()) return;
            const auto a = (*accions)[(size_t) r - 101];
            if (a.paper == -2) { proposta.banda.clear(); proposta.senseBanda = true; proposta.fonts = {}; proposta.musicsBanda = {}; }
            else if (a.paper == -1) { proposta.banda = a.clau; proposta.senseBanda = false; }
            else if (a.paper >= 100000)
            {
                // un altre groove de la biblioteca (el comparteixen la bateria i el baix de la biblioteca)
                proposta.fonts[(size_t) a.paper - 100000] = "-";
                if (! proposta.groove.cadenat) mibase::creador::dauGroove (proposta, bib, peticio, atzar);
            }
            else if (a.paper >= mibase::creador::numPapers)   // 1.81: un músic de més
            {
                const auto k = (size_t) (a.paper - mibase::creador::numPapers);
                if (k < proposta.extres.size())
                {
                    if (a.clau == "x") proposta.extres.erase (proposta.extres.begin() + (std::ptrdiff_t) k);
                    else
                    {
                        auto& ex = proposta.extres[k];
                        ex.font = a.clau.empty() ? "=" : a.clau;
                        ex.music = a.music;
                        ex.perFrase = false;
                    }
                }
                resized();
            }
            else
            {
                proposta.fonts[(size_t) a.paper] = a.clau;
                proposta.musicsBanda[(size_t) a.paper] = a.music;
                proposta.callaPerFrase[(size_t) a.paper] = false;   // 1.79: ho ha triat en Roger
            }
            if (sonant != -2) { const int s0 = sonant; atura(); escolta (s0); }
            repaint();
        });
    }

    static juce::String nomBanda (const std::string& clau)
    {
        if (auto b = mibase::musics::actual())
            for (auto& x : mibase::musics::bandes (*b)) if (x.clau() == clau) return S (x.nom());
        return S (clau);
    }

    void importaMusics()
    {
        triaCarpeta = std::make_unique<juce::FileChooser> ("Tria la carpeta dels músics de Jammer (la que té Drum Beats, Bass Players, Rhythm Players...)"_ca,
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
        triaCarpeta->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [this, sp = juce::Component::SafePointer<PanellCrear> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto carpeta = fc.getResult();
            if (! carpeta.isDirectory()) return;
            if (onMissatge) onMissatge ("Important els músics..."_ca);
            juce::Thread::launch ([sp, carpeta]
            {
                auto b = std::make_shared<mibase::musics::Biblioteca>();
                int fitxers = 0, fallats = 0;
                for (const auto& e : juce::RangedDirectoryIterator (carpeta, true, "*.msty;*.vt;*.jsty", juce::File::findFiles))
                {
                    const auto f = e.getFile();
                    const bool jsty = f.hasFileExtension ("jsty");
                    if (! jsty) ++fitxers;
                    juce::MemoryBlock dades;
                    // 1.76: també les formes d'acord (.vt) i les transicions del baix (.jsty); els altres .jsty, de moment no
                    if (! f.loadFileAsData (dades)
                        || ! mibase::musics::importa (f.getFileName().toStdString(), f.getParentDirectory().getFileName().toStdString(),
                                                      (const uint8_t*) dades.getData(), dades.getSize(), *b))
                        fallats += jsty ? 0 : 1;
                }
                bool desat = false;
                if (! b->musics.empty())
                {
                    fitxerMusics().getParentDirectory().createDirectory();
                    desat = fitxerMusics().replaceWithText (mibase::musics::desa (*b));
                    mibase::musics::posaActual (b);
                }
                const auto bandes = mibase::musics::bandes (*b);
                juce::MessageManager::callAsync ([sp, fitxers, fallats, desat, n = b->musics.size(), nb = bandes.size()]
                {
                    if (sp == nullptr) return;
                    juce::String t;
                    if (n == 0) t = fitxers == 0 ? "No hi ha cap fitxer .msty en aquesta carpeta"_ca : "No s'ha pogut llegir cap músic"_ca;
                    else
                    {
                        t = "Importats "_ca + juce::String ((int) n) + " músics de "_ca + juce::String ((int) nb) + " bandes"_ca;
                        if (fallats > 0) t += " (" + juce::String (fallats) + " fitxers no s'han fet servir)"_ca;
                        if (! desat) t += ". No s'han pogut desar!"_ca;
                        if (! sp->proposta.parts.empty() && sp->proposta.banda.empty() && ! sp->proposta.groove.cadenat)
                        {
                            sp->proposta.senseBanda = false;
                            mibase::creador::dauBanda (sp->proposta, sp->peticio, sp->atzar);
                        }
                    }
                    if (sp->onMissatge) sp->onMissatge (t);
                    sp->repaint();
                });
            });
        });
    }

    void actualitzaBotoEstil()
    {
        juce::String t;
        for (auto& e : peticio.estils) t += (t.isEmpty() ? "" : ", ") + S (e);
        btEstil.setButtonText (t.isEmpty() ? "Tots els estils"_ca : t);
        resized();
    }

    void menuEtiquetes()
    {
        std::map<std::string, int> totes;
        for (auto& f : bib.cancons) if (f.analitzada) for (auto& t : f.etiquetes) ++totes[t];
        juce::PopupMenu m;
        std::vector<std::string> llista;
        for (auto& [t, n] : totes)
        {
            bool ja = false;
            for (auto& [x, v] : peticio.etiquetes) ja = ja || x == t;
            llista.push_back (t);
            m.addItem ((int) llista.size(), "#" + S (t) + "   (" + juce::String (n) + ")", ! ja);
        }
        if (llista.empty()) m.addItem (-1, "Encara no hi ha cap cançó analitzada amb etiquetes"_ca, false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btAfegeixEtiqueta), [this, llista, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || r > (int) llista.size()) return;
            peticio.etiquetes.push_back ({ llista[(size_t) r - 1], 0.7 });
            refesEtiquetes();
        });
    }

    struct FilaEtiqueta
    {
        std::string nom;
        double valor = 0.0;
        int cancons = 0;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<Boto> treu;
        juce::Rectangle<int> zNom, zCompte, zValor;
    };

    static juce::String textValor (double v)
    {
        if (v <= -0.6) return "gens";
        if (v < -0.05) return "poc";
        if (v < 0.35) return "una mica";
        if (v < 0.75) return "força"_ca;
        return "molt";
    }

    void refesEtiquetes()
    {
        files.clear();
        for (auto& [t, v] : peticio.etiquetes)
        {
            FilaEtiqueta f;
            f.nom = t;
            f.valor = v;
            f.cancons = mibase::creador::quantesAmb (bib, t);
            f.slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
            f.slider->setRange (-1.0, 1.0, 0.0);
            f.slider->setValue (v, juce::dontSendNotification);
            f.slider->setColour (juce::Slider::thumbColourId, tema::accent);
            f.slider->setColour (juce::Slider::trackColourId, tema::accent.withAlpha (0.5f));
            const auto nom = t;
            f.slider->onValueChange = [this, nom]
            {
                for (auto& fe : files)
                    if (fe.nom == nom)
                    {
                        fe.valor = fe.slider->getValue();
                        for (auto& [x, y] : peticio.etiquetes) if (x == nom) y = fe.valor;
                        repaint (fe.zValor.getUnion (fe.zNom));
                    }
            };
            f.treu = std::make_unique<Boto> ("", dibuix::Icona::Tanca, Boto::Estil::Subtil);
            f.treu->setTooltip ("Treu l'etiqueta"_ca);
            f.treu->onClick = [this, nom]
            {
                peticio.etiquetes.erase (std::remove_if (peticio.etiquetes.begin(), peticio.etiquetes.end(), [&] (auto& x) { return x.first == nom; }), peticio.etiquetes.end());
                juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellCrear> (this)] { if (sp != nullptr) sp->refesEtiquetes(); });
            };
            addAndMakeVisible (*f.slider);
            addAndMakeVisible (*f.treu);
            files.push_back (std::move (f));
        }
        resized();
        repaint();
    }

    // ---- Proposta ----
    void proposaTot()
    {
        atura();
        proposta = mibase::creador::proposa (bib, peticio, atzar, proposta.parts.empty() ? nullptr : &proposta);
        posaSonsRecordats();
        refesFiles();
        actualitzaCadenats();
    }

    void omplAcordsBuits()
    {
        std::map<std::string, std::vector<std::string>> fetes;
        for (auto& p : proposta.parts) if (! p.graus.empty()) fetes.emplace (p.nom, p.graus);
        for (size_t i = 0; i < proposta.parts.size(); ++i)
        {
            auto& p = proposta.parts[i];
            if (! p.graus.empty()) continue;
            if (auto it = fetes.find (p.nom); it != fetes.end()) p.graus = it->second;
            else { mibase::creador::dauAcords (proposta, i, bib, peticio, atzar); fetes[p.nom] = proposta.parts[i].graus; }
        }
        mibase::creador::reescriuAcords (proposta);
        // 1.60: les parts noves o reanomenades: la intensitat d'una altra amb el mateix nom (o la de partida)
        for (auto& pt : proposta.parts)
            if (! pt.intensitatTriada && ! pt.intensitatApresa)   // 1.96: l'apresa es queda
            {
                bool feta = false;
                for (auto& q : proposta.parts) if (&q != &pt && q.nom == pt.nom && q.intensitatTriada) { pt.intensitat = q.intensitat; feta = true; break; }
                if (! feta) pt.intensitat = mibase::creador::intensitatPerDefecte (pt.nom, peticio, false);
            }
        mibase::creador::regularitza (proposta);
    }

    // ---- 1.57: escoltar la proposta ----
    void escolta (int part)
    {
        if (sonant != -2 && sonant == part) { atura(); return; }
        atura();
        if (proposta.parts.empty() || ! onEscolta) return;
        // el so es prepara en segon pla (una cançó sencera pot trigar un segon)
        sonant = part;
        fins = 0;
        const int gen = ++generacio;
        actualitzaPlay();
        if (onMissatge) onMissatge ("Preparant el so..."_ca);
        // 1.91.2: comença a sonar quan hi ha un segon i mig preparat; la resta es fa mentre sona (els instruments, alhora)
        auto cancela = std::make_shared<std::atomic<bool>> (false);
        cancelaSo = cancela;
        juce::Thread::launch ([sp = juce::Component::SafePointer<PanellCrear> (this), copia = proposta, part, gen, cancela]
        {
            const auto nom = part >= 0 && part < (int) copia.parts.size() ? copia.parts[(size_t) part].nom : std::string();
            mibase::creador::sonaPropostaViva (copia, part, 44100.0, creaInstrument (totsElsSons (copia)),
                [sp, part, gen, nom] (std::shared_ptr<mibase::bateria::Mostra> m)
            {
                juce::MessageManager::callAsync ([sp, m, part, gen, nom]
                {
                    if (sp == nullptr || sp->generacio != gen || sp->sonant != part) return;
                    if (m == nullptr || ! sp->onEscolta) { sp->atura(); return; }
                    sp->onEscolta (m);
                    sp->soActual = m;
                    // si en algun moment el so no ha arribat a temps, s'espera: per això, una mica de marge al final
                    sp->fins = juce::Time::getMillisecondCounter() + (juce::uint32) (1000.0 * (double) m->L.size() / m->fs) + 1500;
                    sp->startTimer (200);
                    if (sp->onMissatge) sp->onMissatge (part < 0 ? "Escoltant la proposta (torna a clicar per aturar-la)"_ca : "Escoltant: "_ca + S (nom));
                });
            }, cancela.get());
        });
    }
    std::shared_ptr<std::atomic<bool>> cancelaSo;   // 1.91.2: per aturar el so que s'està fent
    void atura()
    {
        if (cancelaSo) cancelaSo->store (true);
        ++generacio;
        if (sonant != -2 && onEscolta) onEscolta (nullptr);
        sonant = -2;
        stopTimer();
        actualitzaPlay();
    }
    std::weak_ptr<mibase::bateria::Mostra> soActual;   // 1.91.2
    void timerCallback() override
    {
        // mentre el so encara es fa, el final no pot arribar abans que el tros que falta (el reproductor l'espera)
        if (auto m = soActual.lock(); m != nullptr && m->preparat != nullptr)
            if (const size_t fet = m->preparat->load(); fet < m->L.size())
                fins = juce::jmax (fins, juce::Time::getMillisecondCounter() + 1500 + (juce::uint32) (1000.0 * (double) (m->L.size() - fet) / m->fs));
        if (fins != 0 && juce::Time::getMillisecondCounter() > fins) atura();
    }
    void actualitzaPlay()
    {
        btEscolta.setIcona (sonant == -1 ? dibuix::Icona::Atura : dibuix::Icona::Play);
        btEscolta.setButtonText (sonant == -1 ? "Atura"_ca : "Escolta"_ca);
        for (auto& fa : filesAcords)
            if (fa.play) fa.play->setIcona (sonant == (int) fa.part ? dibuix::Icona::Atura : dibuix::Icona::Play);
        resized();
        repaint();
    }

    // canviar un acord concret (a totes les parts amb aquest nom)
    void menuAcord (size_t part, size_t j)
    {
        if (part >= proposta.parts.size() || j >= proposta.parts[part].graus.size()) return;
        const auto nom = proposta.parts[part].nom;
        juce::PopupMenu m, altres;
        m.addSectionHeader (S (proposta.parts[part].acords[j]) + " a " + S (nom) + ": canvia'l per..."_ca);
        const auto g = mibase::creador::grausPerTriar (proposta.menor);
        for (size_t k = 0; k < g.size(); ++k)
        {
            const auto t = S (mibase::creador::acordDeGrau (g[k], proposta.to, proposta.menor)) + "   (" + S (g[k]) + ")";
            (k < 7 ? m : altres).addItem (1 + (int) k, t, true, g[k] == proposta.parts[part].graus[j]);
        }
        m.addSubMenu ("Fora de la tonalitat"_ca, altres);
        m.addSeparator();
        m.addItem (100, "Treu aquest acord"_ca, proposta.parts[part].graus.size() > 1);
        m.addItem (101, "Afegeix-ne un al darrere (el mateix)"_ca);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, part, j, nom, g, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || part >= proposta.parts.size() || j >= proposta.parts[part].graus.size()) return;
            auto graus = proposta.parts[part].graus;
            if (r == 100) graus.erase (graus.begin() + (long) j);
            else if (r == 101) graus.insert (graus.begin() + (long) j + 1, graus[j]);
            else if (r - 1 < (int) g.size()) graus[j] = g[(size_t) r - 1];
            for (auto& q : proposta.parts) if (q.nom == nom) { q.graus = graus; q.cadenat = true; }   // tocat a mà: amb cadenat
            mibase::creador::reescriuAcords (proposta);
            refesFiles();
        });
    }

    int compassosTotals() const { int n = 0; for (auto& p : proposta.parts) n += p.compassos; return n; }

    void refesBlocs()
    {
        blocs.clear();
        const int total = compassosTotals();
        if (total <= 0 || zEstructura.isEmpty()) return;
        float x = (float) zEstructura.getX();
        for (auto& p : proposta.parts)
        {
            const float w = (float) zEstructura.getWidth() * (float) p.compassos / (float) total;
            blocs.push_back (juce::Rectangle<float> (x, (float) zEstructura.getY(), w, (float) zEstructura.getHeight()).toNearestInt());
            x += w;
        }
    }

    struct FilaAcords
    {
        size_t part = 0;
        std::unique_ptr<Boto> dau, cadenat;
        std::unique_ptr<Boto> play;   // 1.57
        juce::Rectangle<int> z;
    };
    struct ZonaAcord { juce::Rectangle<int> z; size_t part, j; };
    std::vector<ZonaAcord> zonesAcord;   // 1.57
    std::vector<ZonaAcord> zonesIntensitat;   // 1.60: (zona, part, nivell)

    // una fila per nom de part (les parts amb el mateix nom fan els mateixos acords)
    void refesFiles()
    {
        filesAcords.clear();
        std::set<std::string> vistes;
        for (size_t i = 0; i < proposta.parts.size(); ++i)
        {
            if (! vistes.insert (proposta.parts[i].nom).second) continue;
            FilaAcords f;
            f.part = i;
            f.dau = std::make_unique<Boto> ("", dibuix::Icona::Dau, Boto::Estil::Subtil);
            f.dau->setTooltip ("Uns altres acords per a aquesta part"_ca);
            f.cadenat = std::make_unique<Boto> ("", proposta.parts[i].cadenat ? dibuix::Icona::Cadenat : dibuix::Icona::CadenatObert, Boto::Estil::Subtil);
            f.cadenat->setTooltip ("Cadenat: el dau no la toca"_ca);
            if (proposta.parts[i].cadenat) f.cadenat->setColorIcona (tema::accent);
            const auto nom = proposta.parts[i].nom;
            f.dau->onClick = [this, nom]
            {
                for (size_t k = 0; k < proposta.parts.size(); ++k)
                    if (proposta.parts[k].nom == nom)
                    {
                        if (proposta.parts[k].cadenat) return;
                        mibase::creador::dauAcords (proposta, k, bib, peticio, atzar);
                        for (auto& p : proposta.parts) if (p.nom == nom) p.graus = proposta.parts[k].graus;
                        mibase::creador::reescriuAcords (proposta);
                        repaint();
                        return;
                    }
            };
            f.cadenat->onClick = [this, nom]
            {
                bool nou = true;
                for (auto& p : proposta.parts) if (p.nom == nom) nou = ! p.cadenat;
                for (auto& p : proposta.parts) if (p.nom == nom) p.cadenat = nou;
                juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellCrear> (this)] { if (sp != nullptr) sp->refesFiles(); });
            };
            // 1.57: escoltar la part; el ritme amb dau i cadenat
            const int idx = (int) i;
            f.play = std::make_unique<Boto> ("", sonant == idx ? dibuix::Icona::Atura : dibuix::Icona::Play, Boto::Estil::Subtil);
            f.play->setTooltip ("Escolta aquesta part"_ca);
            f.play->onClick = [this, idx] { escolta (idx); };
            for (auto* b : { f.dau.get(), f.cadenat.get(), f.play.get() }) addAndMakeVisible (*b);
            filesAcords.push_back (std::move (f));
        }
        resized();
        repaint();
    }

    void actualitzaCadenats()
    {
        auto posa = [] (Boto& b, bool tancat)
        {
            b.setIcona (tancat ? dibuix::Icona::Cadenat : dibuix::Icona::CadenatObert);
            b.setColorIcona (tancat ? tema::accent : juce::Colour());
        };
        posa (btCadTon, proposta.cadenatTon);
        posa (btCadTempo, proposta.cadenatTempo);
        posa (btCadEstructura, proposta.cadenatEstructura);
        posa (btCadGroove, proposta.groove.cadenat);
        const bool hi = ! proposta.parts.empty();
        for (auto* b : { &btDauTon, &btCadTon, &btCadTempo, &btDauEstructura, &btCadEstructura }) b->setVisible (hi);
        btProposa.setButtonText (hi ? "Una altra proposta (el que té cadenat es queda)"_ca : "Proposa una cançó"_ca);
        repaint();
    }

    void menuPart (size_t i)
    {
        if (i >= proposta.parts.size()) return;
        juce::PopupMenu m, noms, afegeix;
        const auto& noms0 = mibase::creador::nomsDeParts();
        for (size_t k = 0; k < noms0.size(); ++k)
        {
            noms.addItem (100 + (int) k, S (noms0[k]), true, noms0[k] == proposta.parts[i].nom);
            afegeix.addItem (200 + (int) k, S (noms0[k]));
        }
        m.addSectionHeader (S (proposta.parts[i].nom) + " \xc2\xb7 "_ca + juce::String (proposta.parts[i].compassos) + " compassos");
        m.addItem (7, sonant == (int) i ? "Atura"_ca : "Escolta aquesta part"_ca);   // 1.57
        m.addSeparator();
        m.addSubMenu ("Canvia-li el nom"_ca, noms);
        m.addItem (1, "Allarga 4 compassos (totes les "_ca + S (proposta.parts[i].nom) + ")");
        m.addItem (2, "Escurça 4 compassos (totes les "_ca + S (proposta.parts[i].nom) + ")", proposta.parts[i].compassos > 4);
        m.addItem (3, "Mou a l'esquerra"_ca, i > 0);
        m.addItem (4, "Mou a la dreta"_ca, i + 1 < proposta.parts.size());
        m.addSubMenu ("Afegeix una part al darrere"_ca, afegeix);
        m.addItem (5, "Duplica-la"_ca);
        m.addSeparator();
        m.addItem (6, "Treu-la"_ca, proposta.parts.size() > 1);
        // 1.85: retocs dels músics que toquen en aquesta part
        {
            namespace cr = mibase::creador;
            bool cap = true;
            const auto nomPart = S (proposta.parts[i].nom);
            for (int paper = 0; paper < cr::numMusics (proposta); ++paper)
            {
                if (cr::calla (proposta, paper) || ! cr::tocaALaPart (proposta, paper, proposta.parts[i])) continue;
                if (paper == cr::PaperAcords2 && cr::fontDe (proposta, paper).empty()) continue;   // l'Acords 2 que no toca
                if (paper >= cr::numPapers && proposta.extres[(size_t) (paper - cr::numPapers)].rol == 1) continue;   // el pad no té patrons
                if (cap) { m.addSeparator(); m.addSectionHeader ("Els músics d'aquesta part"_ca); cap = false; }
                juce::PopupMenu sub;
                const bool banda = ! cr::fontDe (proposta, paper).empty();
                const bool apres = (paper == cr::PaperBaix && cr::baixApres (proposta)) || paper == cr::musicVeu (proposta);   // 1.86 (1.91: i la melodia)
                if (cr::esGuitarraMibase (proposta, paper))   // 1.92: un sol patró per a tota la cançó
                {
                    sub.addItem (1001 + paper * 10, "Un altre patró de guitarra (a tota la cançó)"_ca);
                    m.addSubMenu (S (cr::nomMusic (proposta, paper)), sub);
                    continue;
                }
                const auto music = banda ? S (cr::musicALaPart (proposta, paper, proposta.parts[i])) : juce::String();
                if (banda)
                {
                    sub.addItem (1000 + paper * 10, "Un altre patró (totes les "_ca + nomPart + ")");
                    sub.addItem (1001 + paper * 10, "Un altre patró a tota la cançó"_ca);
                    sub.addSeparator();
                    sub.addItem (1002 + paper * 10, "Un altre músic (totes les "_ca + nomPart + ")");
                    sub.addItem (1003 + paper * 10, "Un altre músic a tota la cançó"_ca);
                }
                else if (apres)
                {
                    const bool veu = paper == cr::musicVeu (proposta);
                    sub.addItem (1000 + paper * 10, (veu ? "Una altra melodia (totes les "_ca : "Una altra línia apresa (totes les "_ca) + nomPart + ")");
                    sub.addItem (1001 + paper * 10, veu ? "Una altra melodia a tota la cançó"_ca : "Una altra línia apresa a tota la cançó"_ca);
                }
                else
                    sub.addItem (1004 + paper * 10, "Un altre groove de la biblioteca (tota la cançó)"_ca, ! proposta.groove.cadenat);
                m.addSubMenu (S (cr::nomMusic (proposta, paper)) + (music.isNotEmpty() ? " (" + music + ")" : juce::String()), sub);
            }
        }
        m.showMenuAsync (juce::PopupMenu::Options(), [this, i, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r == 0 || i >= proposta.parts.size()) return;
            if (r == 7) { escolta ((int) i); return; }
            if (r >= 1000)   // 1.85: un altre patró o un altre músic
            {
                namespace cr = mibase::creador;
                const int paper = (r - 1000) / 10, accio = (r - 1000) % 10;
                if (paper >= cr::numMusics (proposta)) return;
                const int s0 = sonant;
                atura();
                const auto nom = S (cr::nomMusic (proposta, paper));
                juce::String msg;
                if (accio == 0 || accio == 1)
                {
                    cr::unAltrePatro (proposta, accio == 0 ? (int) i : -1, paper);
                    msg = nom + (paper == cr::musicVeu (proposta) ? ": una altra melodia"_ca : ": un altre patró"_ca) + (accio == 0 ? " a les "_ca + S (proposta.parts[i].nom) : " a tota la cançó"_ca);
                }
                else if (accio == 2 || accio == 3)
                {
                    const auto nou = cr::unAltreMusic (proposta, accio == 2 ? (int) i : -1, paper);
                    msg = nou.empty() ? nom + ": la banda no té cap altre músic per a aquest instrument"_ca
                                      : nom + ": ara toca "_ca + S (nou) + (accio == 2 ? " a les "_ca + S (proposta.parts[i].nom) : " a tota la cançó"_ca);
                }
                else if (accio == 4)
                {
                    cr::dauGroove (proposta, bib, peticio, atzar);
                    msg = "Un altre groove de la biblioteca"_ca;
                }
                if (onMissatge) onMissatge (msg);
                resized();
                repaint();
                if (s0 != -2) escolta (s0);
                return;
            }
            atura();
            auto& ps = proposta.parts;
            const auto& nn = mibase::creador::nomsDeParts();
            if (r == 1 || r == 2)
            {
                // 1.60: les parts amb el mateix nom són iguals (les que en són la meitat, també canvien a la meitat)
                const int L = ps[i].compassos, nou = r == 1 ? L + 4 : std::max (4, L - 4);
                const auto nom = ps[i].nom;
                for (auto& q : ps) if (q.nom == nom) q.compassos = q.compassos == L ? nou : std::max (4, nou / 2);
            }
            else if (r == 3) std::swap (ps[i], ps[i - 1]);
            else if (r == 4) std::swap (ps[i], ps[i + 1]);
            else if (r == 5) ps.insert (ps.begin() + (long) i + 1, ps[i]);
            else if (r == 6) ps.erase (ps.begin() + (long) i);
            else if (r >= 100 && r < 100 + (int) nn.size()) { ps[i].nom = nn[(size_t) r - 100]; ps[i].graus.clear(); ps[i].cadenat = false; ps[i].arr = {}; ps[i].intensitatApresa = false; }
            else if (r >= 200 && r < 200 + (int) nn.size())
            {
                mibase::creador::Part p;
                p.nom = nn[(size_t) r - 200];
                p.compassos = p.nom == "Intro" || p.nom == "Final" ? 4 : 8;
                ps.insert (ps.begin() + (long) i + 1, p);
            }
            omplAcordsBuits();
            refesFiles();
        });
    }

    static juce::Colour colorPart (const std::string& n)
    {
        if (n == "Intro") return tema::midi;
        if (n == "Estrofa") return tema::accent;
        if (n == "Pont") return tema::veu;
        if (n == "Tornada") return tema::guitarra;
        if (n == "C") return tema::bateria;
        if (n == "Final") return tema::sinte;
        if (n == "Solo") return tema::errorText;
        return tema::audio;
    }

    Biblioteca& bib;
    std::mt19937 atzar;
    mibase::creador::Peticio peticio;
    mibase::creador::Proposta proposta;
    juce::TextEditor frase;
    // 1.117: cada segon i mig mira si la sessió ha canviat i, si és així, l'envia a l'estudi
    std::string ultimaSessio;
    juce::TimedCallback vigilaSessio { [this] { if (! isMouseButtonDownAnywhere()) enviaSessio(); } };
public:
    void enviaSessio()
    {
        if (! onSessio) return;
        auto s = sessio();
        if (s == ultimaSessio) return;
        ultimaSessio = std::move (s);
        onSessio (ultimaSessio);
    }
private:
    juce::Slider tempo, fidelitat;
    juce::Rectangle<int> zTitolFid, zFidText;   // 1.128
    std::vector<FilaEtiqueta> files;
    std::vector<FilaAcords> filesAcords;
    std::vector<juce::Rectangle<int>> blocs;
    int blocSobre = -1;
    // 1.72: arrossegar el límit entre dues parts (la de l'esquerra creix i la de la dreta s'escurça, o al revés)
    int voraArr = -1, xArr = 0, cEsq0 = 0, cDre0 = 0;
    bool arrossegat = false;
    int voraA (juce::Point<int> pt) const
    {
        if (! zEstructura.contains (pt)) return -1;
        for (size_t i = 0; i + 1 < blocs.size(); ++i) if (std::abs (pt.x - blocs[i].getRight()) <= 4) return (int) i;
        return -1;
    }
    bool sobreAcord = false;
    int sonant = -2;                      // 1.57: -2 = res; -1 = tota la proposta; si no, la part
    juce::uint32 fins = 0;
    int generacio = 0;
    Boto btEscolta { "Escolta"_ca, dibuix::Icona::Play, Boto::Estil::Secundari };
    Boto btSons { "Sons", dibuix::Icona::Piano, Boto::Estil::Subtil };          // 1.77
    Boto btPistes { "Passa a pistes", dibuix::Icona::Pistes, Boto::Estil::Primari };   // 1.79 (1.80: gran, a baix)
    Boto btDauGroove { "", dibuix::Icona::Dau, Boto::Estil::Subtil };          // 1.60
    Boto btCadGroove { "", dibuix::Icona::CadenatObert, Boto::Estil::Subtil };
    Boto btInterpreta { "Interpreta", std::nullopt, Boto::Estil::Secundari };
    Boto btEstil { "Tots els estils"_ca, dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };
    Boto btAfegeixEtiqueta { "Afegeix una etiqueta"_ca, dibuix::Icona::Mes, Boto::Estil::Discontinu };
    Boto btProposa { "Proposa una cançó"_ca, dibuix::Icona::Dau, Boto::Estil::Primari };
    Boto btDauTon { "", dibuix::Icona::Dau, Boto::Estil::Subtil };
    Boto btCadTon { "", dibuix::Icona::CadenatObert, Boto::Estil::Subtil };
    Boto btCadTempo { "", dibuix::Icona::CadenatObert, Boto::Estil::Subtil };
    Boto btDauEstructura { "", dibuix::Icona::Dau, Boto::Estil::Subtil };
    Boto btCadEstructura { "", dibuix::Icona::CadenatObert, Boto::Estil::Subtil };
    juce::Rectangle<int> zonaEsq, zonaDreta, zTitolFrase, zTitolEstil, zTitolEtiquetes, zEtiquetes, zTitolTempo, zTempoText, zTitolParts, zParts;
    juce::Rectangle<int> zDurada, zGroove;   // 1.60
    std::unique_ptr<juce::FileChooser> triaCarpeta;   // 1.75
    bool sobreGroove = false;                          // 1.75
    // 1.80: el bloc «Músics i sons»
    juce::Rectangle<int> zMusics, zBandaCap;
    std::vector<juce::Rectangle<int>> zCarta, zFont, zSo;   // 1.81: tants com músics
    int sobreMusics = -1;
    int despAcords = 0, filesQueHiCaben = 99;   // 1.81: les files d'acords que no hi caben, amb la roda   // 0 la banda; 1 + i qui toca; 1000 + i el so

    int zonaMusics (juce::Point<int> p) const
    {
        if (proposta.parts.empty()) return -1;
        if (zBandaCap.contains (p)) return 0;
        for (int i = 0; i < (int) zFont.size(); ++i)
        {
            if (zFont[(size_t) i].contains (p)) return 1 + i;
            if (zSo[(size_t) i].contains (p)) return 1000 + i;
        }
        return -1;
    }

    // 1.83: «He entès» per tocar
    struct ZonaXip { juce::Rectangle<int> z; std::string part, clau; bool actiu = false, clicable = true; juce::String nom; };
    std::vector<ZonaXip> zonesXip;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> etiquetesEntes;
    int despEntes = 0, altEntes = 0, sobreXip = -1;

    /** Posa els xips de cada part a «area» (si desa) i torna l'alçada que cal. */
    int disposaEntes (juce::Rectangle<int> area, bool desa)
    {
        const int altXip = 20, gap = 4, ampleNom = 66;
        const auto lletraXip = dibuix::lletra (11.5f);
        int y = area.getY();
        for (auto& f : mibase::creador::filesEntes (proposta, peticio))
        {
            if (desa) etiquetesEntes.push_back ({ { area.getX(), y, ampleNom, altXip }, S (f.part) + ":" });
            int x = area.getX() + ampleNom;
            for (auto& xi : f.xips)
            {
                const auto nom = S (xi.nom);
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (lletraXip, nom)) + 16;
                if (x + w > area.getRight() && x > area.getX() + ampleNom) { x = area.getX() + ampleNom; y += altXip + gap; }
                if (desa) zonesXip.push_back ({ { x, y, w, altXip }, f.part, xi.clau, xi.actiu, xi.clicable, nom });
                x += w + gap;
            }
            y += altXip + 8;
        }
        return y - area.getY();
    }

    juce::StringArray liniesEntes() const
    {
        juce::StringArray v;
        if (! proposta.parts.empty())
            for (auto& l : mibase::creador::entes (proposta, peticio)) v.add (S (l));
        else
            for (auto& [nom, pp] : peticio.parts)
            {
                juce::String t = S (nom) + ": ";
                if (pp.intensitat < -0.05) t += "íntima"_ca;
                else if (pp.intensitat > 0.05) t += "canyera";
                for (auto& i : pp.instruments) t += (t.endsWith (": ") ? "" : ", ") + S (i);
                for (auto& i : pp.sense) t += (t.endsWith (": ") ? "sense " : ", sense ") + S (i);
                v.add (t);
            }
        return v;
    }

    juce::String textFont (int paper) const
    {
        if (mibase::creador::calla (proposta, paper)) return "no toca"_ca;
        if (mibase::creador::esGuitarraMibase (proposta, paper))   // 1.92: un patró de Mibase
            if (const auto* g = mibase::guitarra::patro (mibase::creador::patroGuitarra (proposta, paper)))
                return "patró: "_ca + S (g->nom);
        if (paper >= mibase::creador::numPapers)   // 1.81: un músic de més
        {
            const auto& ex = proposta.extres[(size_t) (paper - mibase::creador::numPapers)];
            juce::String on;
            for (auto& x : ex.parts) on += (on.isEmpty() ? "" : ", ") + S (x);
            if (ex.rol == 1) return (ex.greu ? "pad greu"_ca : "pad"_ca) + (on.isEmpty() ? juce::String() : " (" + on + ")");
            if (ex.rol == 2)   // 1.91: la veu
            {
                if (ex.font == "x") return "no canta"_ca;
                if (ex.font.rfind ("m:", 0) == 0) return "Melody Player"_ca;
                const int n = proposta.veu.cancons;
                return n < mibase::creador::minimCanconsVeu ? "regles + "_ca + juce::String (n) + " cançons"_ca : "apresa ("_ca + juce::String (n) + " cançons)"_ca;
            }
        }
        const auto font = mibase::creador::fontDe (proposta, paper);
        if (font.empty())
        {
            if (paper == mibase::creador::PaperAcords2) return "cap"_ca;
            if (paper == mibase::creador::PaperAcords) return "acords suaus"_ca;
            if (paper == mibase::creador::PaperBaix && mibase::creador::baixApres (proposta)) return "línies apreses"_ca;   // 1.86
            return proposta.groove.hiHa ? "les teves cançons ("_ca + S (proposta.groove.origen) + ")" : "les teves cançons"_ca;
        }
        const auto m = mibase::creador::musicDe (proposta, paper);
        if (font == proposta.banda) return m.empty() ? "la banda"_ca : S (m);   // 1.80: curt (la banda ja es veu a dalt)
        juce::String t = nomBanda (font);
        if (! m.empty()) t += juce::String::fromUTF8 (" \xc2\xb7 ") + S (m);
        return t;
    }

    void pintaMusics (juce::Graphics& g)
    {
        if (proposta.parts.empty() || zMusics.isEmpty()) return;
        const auto fletxa = juce::String::fromUTF8 ("  \xe2\x96\xbe");
        g.setColour (tema::superficie);
        g.fillRoundedRectangle (zMusics.toFloat(), 10.0f);
        g.setColour (tema::accent.withAlpha (0.55f));
        g.drawRoundedRectangle (zMusics.toFloat().reduced (0.5f), 10.0f, 1.2f);
        auto cap = zMusics.reduced (12, 8).removeFromTop (24);
        g.setColour (tema::accent);
        g.setFont (dibuix::lletra (12.5f, true));
        g.drawText ("MÚSICS I SONS"_ca, cap.removeFromLeft (118), juce::Justification::centredLeft);
        // la banda: un clic per triar-la (o tot de la biblioteca)
        const auto banda = proposta.banda.empty() ? "cap (tot de les teves cançons)"_ca : nomBanda (proposta.banda);
        g.setColour (sobreMusics == 0 ? tema::sobre : tema::superficie2);
        g.fillRoundedRectangle (zBandaCap.toFloat(), 6.0f);
        g.setColour (sobreMusics == 0 ? tema::accent : tema::text);
        g.setFont (dibuix::lletra (13.0f, true));
        g.drawText ("Banda: "_ca + banda + fletxa, zBandaCap.reduced (8, 0), juce::Justification::centredLeft, true);
        const juce::Colour colors[4] = { tema::bateria, tema::midi, tema::guitarra, tema::sinte };
        for (int i = 0; i < (int) zCarta.size() && i < mibase::creador::numMusics (proposta); ++i)
        {
            const auto c = zCarta[(size_t) i];
            if (c.isEmpty()) continue;   // 1.83: l'Acords 2 que no toca
            const bool calla = mibase::creador::calla (proposta, i) || (i == mibase::creador::PaperAcords2 && mibase::creador::fontDe (proposta, i).empty());
            g.setColour (tema::fons);
            g.fillRoundedRectangle (c.toFloat(), 8.0f);
            g.setColour ((i < 4 ? colors[i] : tema::veu).withAlpha (calla ? 0.35f : 1.0f));
            g.fillRoundedRectangle (c.toFloat().withWidth (4.0f), 2.0f);
            auto t = c.reduced (10, 5).withTrimmedLeft (4);
            g.setColour (calla ? tema::suau : tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText (S (mibase::creador::nomMusic (proposta, i)), t.removeFromTop (18), juce::Justification::centredLeft, true);
            auto linia = [&] (juce::Rectangle<int> z, const juce::String& etiqueta, const juce::String& valor, bool sobre)
            {
                if (sobre) { g.setColour (tema::sobre); g.fillRoundedRectangle (z.toFloat().expanded (4.0f, 0.0f), 4.0f); }
                g.setFont (dibuix::lletra (11.0f));
                g.setColour (tema::suau);
                g.drawText (etiqueta, z.removeFromLeft (34), juce::Justification::centredLeft);
                g.setFont (dibuix::lletra (12.0f, true));
                g.setColour (sobre ? tema::accent : tema::textMig);
                g.drawText (valor + fletxa, z, juce::Justification::centredLeft, true);
            };
            linia (zFont[(size_t) i], "Toca"_ca, textFont (i), sobreMusics == 1 + i);
            const auto& so = mibase::creador::soDe (proposta, i);
            linia (zSo[(size_t) i], "So"_ca, so.buit() ? "so de prova"_ca : S (so.nom), sobreMusics == 1000 + i);
        }
    }

    juce::Rectangle<int> zTon, zTempoProp, zTitolEstructura, zEstructura, zTitolAcords, zAcords, zAvis;
};
