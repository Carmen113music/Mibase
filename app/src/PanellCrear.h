// 1.47: la pestanya Crear del Song Creator (primera versió). Només s'inclou des de FinestraSongCreator.cpp (fa servir
// els seus ajudants: S, U, preparaEditor, tema, Boto...).
//
//  - Una frase («una cançó rollo indie español, força canyera, que soni a himne d'estadi, amb una intro íntima de piano
//    i veus») → estil(s), etiquetes (cadascuna amb un control de «gens» a «molt») i el que es demana per part.
//  - Tempo amb un control de «més lenta» a «més ràpida» (dins del que fan les cançons que encaixen).
//  - La proposta: tonalitat, tempo, estructura (blocs: clic per canviar el nom, allargar, escurçar, moure, afegir o
//    treure) i els acords de cada part; cada element té un dau (un altre) i un cadenat (no el toquis).

#include <mibase/Creador.h>

class PanellCrear : public juce::Component
{
public:
    std::function<void (const juce::String&)> onMissatge;

    explicit PanellCrear (Biblioteca& b) : bib (b), atzar (std::random_device {}())
    {
        preparaEditor (frase, 14.0f);
        frase.setMultiLine (true, true);
        frase.setReturnKeyStartsNewLine (false);
        frase.setTextToShowWhenEmpty ("Descriu la cançó: «una cançó rollo indie español, força canyera, que soni a himne d'estadi, però amb una intro íntima de piano i veus»"_ca, tema::suau);
        frase.onReturnKey = [this] { interpreta(); };
        addAndMakeVisible (frase);
        for (auto* bt : { &btInterpreta, &btEstil, &btAfegeixEtiqueta, &btProposa, &btDauTon, &btCadTon, &btCadTempo, &btDauEstructura, &btCadEstructura })
        {
            bt->setMidaText (12.5f);
            addAndMakeVisible (bt);
        }
        btInterpreta.onClick = [this] { interpreta(); };
        btEstil.onClick = [this] { menuEstils(); };
        btAfegeixEtiqueta.onClick = [this] { menuEtiquetes(); };
        btProposa.onClick = [this] { proposaTot(); };
        btDauTon.setTooltip ("Una altra tonalitat"_ca);
        btDauTon.onClick = [this] { if (! proposta.cadenatTon) { mibase::creador::dauTonalitat (proposta, bib, peticio, atzar); repaint(); } };
        btCadTon.onClick = [this] { proposta.cadenatTon = ! proposta.cadenatTon; actualitzaCadenats(); };
        btCadTempo.onClick = [this] { proposta.cadenatTempo = ! proposta.cadenatTempo; actualitzaCadenats(); };
        btDauEstructura.setTooltip ("Una altra estructura (les parts amb cadenat mantenen els acords)"_ca);
        btDauEstructura.onClick = [this]
        {
            if (proposta.cadenatEstructura) return;
            mibase::creador::dauEstructura (proposta, bib, peticio, atzar);
            omplAcordsBuits();
            refesFiles();
        };
        btCadEstructura.onClick = [this] { proposta.cadenatEstructura = ! proposta.cadenatEstructura; actualitzaCadenats(); };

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
        actualitzaCadenats();
    }

    void actualitza() { refesEtiquetes(); refesFiles(); repaint(); }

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
        if (! peticio.parts.empty())
        {
            titol ("Per parts"_ca, zTitolParts);
            g.setFont (dibuix::lletra (12.5f));
            auto r = zParts;
            for (auto& [nom, pp] : peticio.parts)
            {
                juce::String t = S (nom) + ": ";
                if (pp.intensitat < -0.05) t += "íntima"_ca;
                else if (pp.intensitat > 0.05) t += "canyera";
                for (auto& i : pp.instruments) t += (t.endsWith (": ") ? "" : ", ") + S (i);
                for (auto& i : pp.sense) t += (t.endsWith (": ") ? "sense " : ", sense ") + S (i);
                g.setColour (tema::textMig);
                g.drawText (t, r.removeFromTop (20), juce::Justification::centredLeft, true);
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
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText ("TONALITAT"_ca, zTon.withY (zTon.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("TEMPO ("_ca + juce::String (juce::roundToInt (proposta.bpmMin)) + "\xe2\x80\x93"_ca + juce::String (juce::roundToInt (proposta.bpmMax)) + ")",
                    zTempoProp.withY (zTempoProp.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("ESTRUCTURA (" + juce::String (compassosTotals()) + " COMPASSOS) \xc2\xb7 CLIC A UNA PART PER CANVIAR-LA"_ca, zTitolEstructura, juce::Justification::centredLeft, true);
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
        titol ("Acords de cada part"_ca, zTitolAcords);
        for (auto& fa : filesAcords)
        {
            if (fa.part >= proposta.parts.size()) continue;
            const auto& p = proposta.parts[fa.part];
            g.setColour (colorPart (p.nom));
            g.fillRoundedRectangle (fa.z.withWidth (4).toFloat().reduced (0.0f, 5.0f), 1.5f);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText (S (p.nom), fa.z.withTrimmedLeft (12).withWidth (90), juce::Justification::centredLeft, true);
            juce::String a, gr;
            for (auto& x : p.acords) a += (a.isEmpty() ? "" : "  ") + S (x);
            for (auto& x : p.graus) gr += (gr.isEmpty() ? "" : " ") + S (x);
            g.setFont (dibuix::lletra (14.0f, true));
            g.drawText (a, fa.z.withTrimmedLeft (108).withTrimmedRight (80).withWidth (juce::jmin (300, fa.z.getWidth() - 190)), juce::Justification::centredLeft, true);
            g.setColour (tema::accent);
            g.setFont (dibuix::lletra (12.0f));
            g.drawText (gr, fa.z.withTrimmedLeft (420).withTrimmedRight (80), juce::Justification::centredLeft, true);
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
        if (! peticio.parts.empty())
        {
            zParts = e.removeFromBottom ((int) peticio.parts.size() * 20);
            zTitolParts = e.removeFromBottom (18);
            e.removeFromBottom (8);
        }
        zTempoText = e.removeFromBottom (18);
        tempo.setBounds (e.removeFromBottom (24));
        zTitolTempo = e.removeFromBottom (18);
        e.removeFromBottom (10);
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
        d.removeFromTop (14);
        auto tEstr = d.removeFromTop (22);
        btCadEstructura.setBounds (tEstr.removeFromRight (30));
        tEstr.removeFromRight (4);
        btDauEstructura.setBounds (tEstr.removeFromRight (30));
        zTitolEstructura = tEstr;
        d.removeFromTop (6);
        zEstructura = d.removeFromTop (56);
        d.removeFromTop (16);
        zAvis = d.removeFromBottom (20);
        zTitolAcords = d.removeFromTop (18);
        zAcords = d;
        refesBlocs();
        int y = zAcords.getY();
        for (auto& fa : filesAcords)
        {
            fa.z = { zAcords.getX(), y, zAcords.getWidth(), 34 };
            const bool visible = y + 34 <= zAcords.getBottom();
            fa.dau->setBounds (fa.z.getRight() - 64, y + 3, 30, 28);
            fa.cadenat->setBounds (fa.z.getRight() - 32, y + 3, 30, 28);
            fa.dau->setVisible (visible);
            fa.cadenat->setVisible (visible);
            y += 36;
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int s = -1;
        for (size_t i = 0; i < blocs.size(); ++i) if (blocs[i].contains (e.getPosition())) s = (int) i;
        if (s != blocSobre) { blocSobre = s; repaint (zEstructura); }
    }
    void mouseExit (const juce::MouseEvent&) override { if (blocSobre >= 0) { blocSobre = -1; repaint (zEstructura); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (size_t i = 0; i < blocs.size(); ++i)
            if (blocs[i].contains (e.getPosition())) { menuPart (i); return; }
    }

private:
    // ---- Petició ----
    void interpreta()
    {
        if (frase.getText().trim().isEmpty()) return;
        peticio = mibase::creador::interpreta (U (frase.getText()), bib);
        tempo.setValue (peticio.tempo, juce::dontSendNotification);
        refesEtiquetes();
        actualitzaBotoEstil();
        resized();
        if (onMissatge)
        {
            juce::String t = "Entès: "_ca;
            t += peticio.estils.empty() ? "cap estil" : S (peticio.estils[0]) + (peticio.estils.size() > 1 ? " i més" : "");
            t += " \xc2\xb7 "_ca + juce::String ((int) peticio.etiquetes.size()) + (peticio.etiquetes.size() == 1 ? " etiqueta"_ca : " etiquetes"_ca);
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
        proposta = mibase::creador::proposa (bib, peticio, atzar, proposta.parts.empty() ? nullptr : &proposta);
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
        juce::Rectangle<int> z;
    };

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
            addAndMakeVisible (*f.dau);
            addAndMakeVisible (*f.cadenat);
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
        m.addSubMenu ("Canvia-li el nom"_ca, noms);
        m.addItem (1, "Allarga 2 compassos"_ca);
        m.addItem (2, "Escurça 2 compassos"_ca, proposta.parts[i].compassos > 2);
        m.addItem (3, "Mou a l'esquerra"_ca, i > 0);
        m.addItem (4, "Mou a la dreta"_ca, i + 1 < proposta.parts.size());
        m.addSubMenu ("Afegeix una part al darrere"_ca, afegeix);
        m.addItem (5, "Duplica-la"_ca);
        m.addSeparator();
        m.addItem (6, "Treu-la"_ca, proposta.parts.size() > 1);
        m.showMenuAsync (juce::PopupMenu::Options(), [this, i, sp = juce::Component::SafePointer<PanellCrear> (this)] (int r)
        {
            if (sp == nullptr || r == 0 || i >= proposta.parts.size()) return;
            auto& ps = proposta.parts;
            const auto& nn = mibase::creador::nomsDeParts();
            if (r == 1) ps[i].compassos += 2;
            else if (r == 2) ps[i].compassos = std::max (2, ps[i].compassos - 2);
            else if (r == 3) std::swap (ps[i], ps[i - 1]);
            else if (r == 4) std::swap (ps[i], ps[i + 1]);
            else if (r == 5) ps.insert (ps.begin() + (long) i + 1, ps[i]);
            else if (r == 6) ps.erase (ps.begin() + (long) i);
            else if (r >= 100 && r < 100 + (int) nn.size()) { ps[i].nom = nn[(size_t) r - 100]; ps[i].graus.clear(); ps[i].cadenat = false; }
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
    juce::Slider tempo;
    std::vector<FilaEtiqueta> files;
    std::vector<FilaAcords> filesAcords;
    std::vector<juce::Rectangle<int>> blocs;
    int blocSobre = -1;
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
    juce::Rectangle<int> zTon, zTempoProp, zTitolEstructura, zEstructura, zTitolAcords, zAcords, zAvis;
};
