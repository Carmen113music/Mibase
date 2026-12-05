#pragma once

#include "VistesEstudi.h"
#include "Inserts.h"

/** 1.19: columnes a l'estil de Pro Tools al costat dels noms de les pistes (petició de l'Alfredo): els inserts, els
    enviaments i la secció E/S (entrada, sortida, volum i panorama) de totes les pistes alhora, sense haver d'obrir la
    taula de mescles. Es mostren o s'amaguen amb el botó del costat de «Pistes». */
class ColumnesPista : public SeccioEstudi
{
public:
    explicit ColumnesPista (EstatEstudi& e) : SeccioEstudi (e) {}

    GestorPlugins* plugins = nullptr;
    int altTitol = 34;   // l'alçada de la regla: a dalt hi van els títols de les columnes

    /** 1.20: l'amplada d'una columna d'inserts (la dels enviaments és igual i la d'E/S, una mica més ampla). Es canvia
        arrossegant la vora dreta del panell. */
    int ampleBase = ampleBaseInicial;
    static constexpr int ampleBaseInicial = 84, ampleBaseMinim = 48, ampleBaseMaxim = 170, separacio = 3;
    int ampleInsertsAra() const { return ampleBase; }
    int ampleEnviaAra() const { return ampleBase; }
    int ampleESAra() const { return ampleBase + ampleBase / 8; }
    /** Quantes columnes «de base» fa el panell (per passar d'una amplada total a ampleBase). */
    double factorAmple() const { return (ambSegonaColumna() ? 2.0 : 1.0) + 1.0 + 1.125; }
    static constexpr int altSlot = 17, gapSlot = 2;

    /** Alguna pista (o el màster) té la primera columna plena (3 inserts)? Llavors surt la segona, a totes alhora. */
    bool ambSegonaColumna() const
    {
        if (estat.projecte.insertsMaster.size() >= 3) return true;
        for (const auto& t : estat.projecte.pistes) if (t.inserts.size() >= 3) return true;
        return false;
    }
    int ampladaIdeal() const
    {
        return ampleInsertsAra() * (ambSegonaColumna() ? 2 : 1) + ampleEnviaAra() + ampleESAra() + separacio * 5;
    }
    std::function<void()> onAmpladaCanviada;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::lateral);
        const auto& p = estat.projecte;
        const auto c = columnes();

        // Títols (a l'altura de la regla).
        {
            auto r = getLocalBounds().removeFromTop (altTitol);
            vintage::panell (g, r.toFloat());
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.0f, true));
            const bool curt = ampleBase < 100;
            g.drawFittedText (curt ? "INSERTS A-C" : "INSERTS A-C", c.insA.withY (0).withHeight (altTitol), juce::Justification::centred, 1, 0.7f);
            if (! c.insB.isEmpty()) g.drawFittedText ("INSERTS D-F", c.insB.withY (0).withHeight (altTitol), juce::Justification::centred, 1, 0.7f);
            g.drawFittedText (curt ? "ENVIAMENTS" : "ENVIAMENTS A-C", c.envia.withY (0).withHeight (altTitol), juce::Justification::centred, 1, 0.7f);
            g.drawText ("E/S", c.es.withY (0).withHeight (altTitol), juce::Justification::centred);
        }

        g.saveState();
        g.reduceClipRegion (0, altTitol, getWidth(), getHeight() - altTitol);
        // El màster: els seus inserts i el volum.
        {
            const int y = altTitol + estat.yMaster();
            auto r = juce::Rectangle<int> (0, y, getWidth(), estat.altPista);
            g.setColour (juce::Colour (0x40f5b445));
            g.fillRect (r);
            g.setColour (tema::guitarra.withAlpha (0.55f));
            g.fillRect (0, r.getBottom() - 2, getWidth(), 2);
            pintaInserts (g, -1, y);
            const int nf = numFiles();
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.0f));
            if (nf >= 2) g.drawText ("Màster"_ca, slot (c.envia, y, 0), juce::Justification::centred);
            pintaVolPan (g, slot (c.es, y, nf - 1), p.masterDb, 0.0, true);
        }
        for (int i = 0; i < estat.numPistes(); ++i)
        {
            const auto& t = p.pistes[(size_t) i];
            const int y = altTitol + estat.yPista (i);
            if (estat.altDe (i) == 0 || y > getHeight() || y + estat.altDe (i) < altTitol) continue;
            auto r = juce::Rectangle<int> (0, y, getWidth(), estat.altDe (i));
            g.setColour (estat.pistaEsTriada (i) ? tema::triat.withAlpha (0.55f) : EstatEstudi::colorPista (t).withAlpha (0.10f));
            g.fillRect (r);
            g.setColour (tema::linia);
            g.fillRect (0, r.getBottom() - 1, getWidth(), 1);
            if (estat.filaCarpeta (i) || mibase::esAcords (t)) continue;
            pintaInserts (g, i, y);
            pintaEnvia (g, t, y);
            pintaES (g, t, y);
        }
        g.restoreState();
        // Separadors verticals entre columnes
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (auto x : { c.insA.getRight() + 2, c.insB.isEmpty() ? -10 : c.insB.getRight() + 2, c.envia.getRight() + 2 })
            if (x > 0) g.fillRect (x, 0, 1, getHeight());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        arrossegaEnvia = -1;
        const auto lloc = troba (e.getPosition());
        if (lloc.fila == -2) return;
        const int i = lloc.fila;   // -1 = màster
        const auto pos = e.getPosition();
        const bool menu = e.mods.isPopupMenu();
        auto& p = estat.projecte;

        if (lloc.col == Col::Inserts)
        {
            // 1.29: un efecte que hi és: el clic es fa en deixar anar, per poder-lo arrossegar fora i treure'l (com a la columna esquerra)
            const auto* v = inserts::llista (estat, i);
            if (! menu && v != nullptr && lloc.k >= 0 && lloc.k < (int) v->size())
            {
                insFila = i; insK = lloc.k; insRect = lloc.r; insFora = false;
                return;
            }
            inserts::clic (estat, plugins, i, lloc.k, lloc.r, pos, menu, this);
            estat.info = inserts::ajuda();
            estat.avisa();
            return;
        }
        if (lloc.col == Col::VolPan)
        {
            // 1.20: clica i, sense deixar anar, surt el fader (o el pan) i ja el mous; en deixar anar, desapareix
            const bool pan = i >= 0 && pos.x >= lloc.r.getCentreX();
            comencaPopup (i, pan, lloc.r, e.position);
            return;
        }
        if (i < 0) return;
        auto& t = p.pistes[(size_t) i];
        if (lloc.col == Col::Envia)
        {
            if (lloc.k >= (int) t.enviaments.size() || menu) { menuEnviaments (i); return; }
            if (pos.x < lloc.r.getX() + 15)
            {
                comencaCanvi();
                auto& x = estat.projecte.pistes[(size_t) i].enviaments[(size_t) lloc.k];
                x.actiu = ! (x.actiu && ! x.mut);
                x.mut = false;
                canviFet = true;
                acabaCanvi();
                return;
            }
            // 1.59: surt un fader amb la quantitat que s'envia (es mou sense deixar anar, com el volum)
            comencaPopup (i, false, lloc.r, e.position, lloc.k);
            return;
        }
        if (lloc.col == Col::Entrada)
        {
            if (t.tipus != "audio")
            {
                estat.info = mibase::esMidi (t) ? "El teclat MIDI de la pista es tria al botó E/S de la capçalera"_ca
                                                : "Aquesta pista no grava de cap entrada"_ca;
                estat.avisa();
                return;
            }
            juce::Component::SafePointer<ColumnesPista> jo (this);
            EstatEstudi::menuEntrades (estat.nomsEntrades, t, 1000).showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [jo, i] (int r)
            {
                if (jo == nullptr || r <= 0 || i >= jo->estat.numPistes()) return;
                jo->comencaCanvi();
                if (! EstatEstudi::aplicaEntrada (jo->estat.projecte.pistes[(size_t) i], r, 1000)) return;
                jo->canviFet = true;
                jo->acabaCanvi ("Pista «"_ca + dibuix::utf8 (jo->estat.projecte.pistes[(size_t) i].nom) + "»: entrada "_ca
                                + EstatEstudi::textEntrada (jo->estat.projecte.pistes[(size_t) i]));
            });
            return;
        }
        if (lloc.col == Col::Sortida)
        {
            juce::PopupMenu m;
            EstatEstudi::afegeixMenuSortida (m, p, t, estat.nomsSortides);
            juce::Component::SafePointer<ColumnesPista> jo (this);
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [jo, i] (int r)
            {
                if (jo == nullptr || r <= 0 || i >= jo->estat.numPistes()) return;
                jo->comencaCanvi();
                const auto text = EstatEstudi::aplicaSortida (jo->estat.projecte, i, r);
                if (text.isEmpty()) return;
                jo->canviFet = true;
                jo->acabaCanvi ("Pista «"_ca + dibuix::utf8 (jo->estat.projecte.pistes[(size_t) i].nom) + "»: "_ca + text);
            });
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (popup != nullptr) { mouPopup (e); return; }
        if (insFila != -2)   // 1.29: arrossegant un efecte: fora del seu lloc, es treu en deixar-lo anar
        {
            const bool ara = ! insRect.expanded (4).contains (e.getPosition()) && e.getDistanceFromDragStart() > 12;
            // 1.59: a sobre d'un altre lloc d'efecte: canviar-los de lloc (o, amb Ctrl, copiar-lo)
            const auto l2 = troba (e.getPosition());
            const bool sobreAltre = ara && l2.col == Col::Inserts && l2.fila != -2;
            const bool ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown();
            const juce::String text = ! ara ? inserts::ajuda()
                                    : ! sobreAltre ? "Deixa'l anar per treure l'efecte"_ca
                                    : ctrl ? "Deixa'l anar per copiar-lo aquí (amb els mateixos ajustos)"_ca
                                    : l2.fila == insFila ? "Deixa'l anar per canviar-los de lloc"_ca
                                    : "Deixa'l anar per moure'l a aquesta pista (Ctrl: copiar-lo)"_ca;
            if (ara != insFora || text != estat.info)
            {
                insFora = ara;
                setMouseCursor (insFora ? (ctrl && sobreAltre ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor) : juce::MouseCursor::NormalCursor);
                estat.info = text;
                estat.avisa();
                repaint();
            }
            return;
        }
        if (arrossegaEnvia < 0 || filaEnvia < 0 || filaEnvia >= estat.numPistes()) return;
        auto& t = estat.projecte.pistes[(size_t) filaEnvia];
        if (arrossegaEnvia >= (int) t.enviaments.size()) return;
        const float dy = e.position.y - ultimaY;
        ultimaY = e.position.y;
        valor0 = juce::jlimit (0.0f, 1.0f, valor0 - dy / (e.mods.isShiftDown() ? 1500.0f : 150.0f));
        auto& x = t.enviaments[(size_t) arrossegaEnvia];
        x.nivellDb = EstatEstudi::dbFader (valor0);
        canviFet = true;
        const int d = mibase::edicio::pistaPerId (estat.projecte, x.desti);
        estat.info = "Enviament de «"_ca + dibuix::utf8 (t.nom) + "» a «"_ca + (d >= 0 ? dibuix::utf8 (estat.projecte.pistes[(size_t) d].nom) : juce::String ("?"))
                     + "»: "_ca + EstatEstudi::textDb (x.nivellDb);
        estat.avisa();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popup != nullptr) { tancaPopup(); return; }
        if (insFila != -2)   // 1.29
        {
            const int fila = insFila, k = insK;
            const auto r = insRect;
            const bool fora = insFora;
            insFila = -2;
            insFora = false;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
            const auto l2 = troba (e.getPosition());
            const bool ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown();
            if (fora && l2.col == Col::Inserts && l2.fila != -2)
            {
                // 1.59: deixat sobre un altre lloc d'efecte
                const auto* v2 = inserts::llista (estat, l2.fila);
                const int n2 = v2 != nullptr ? (int) v2->size() : 0;
                if (ctrl)
                {
                    inserts::copia (estat, plugins, fila, k);
                    inserts::enganxa (estat, plugins, l2.fila, juce::jmin (l2.k, n2));
                }
                else if (l2.fila == fila)
                {
                    const int k2 = juce::jmin (l2.k, n2 - 1);
                    if (k2 != k)
                        inserts::canvia (estat, plugins, fila, [k, k2] (std::vector<mibase::Insert>& l)
                        {
                            if (k < (int) l.size() && k2 < (int) l.size()) std::swap (l[(size_t) k], l[(size_t) k2]);
                        }, "Canvia l'ordre dels efectes"_ca);
                }
                else
                {
                    inserts::copia (estat, plugins, fila, k);
                    inserts::enganxa (estat, plugins, l2.fila, juce::jmin (l2.k, n2));
                    inserts::treu (estat, plugins, fila, k);
                }
            }
            else if (fora) inserts::treu (estat, plugins, fila, k);
            else if (r.contains (e.getPosition()))
            {
                inserts::clic (estat, plugins, fila, k, r, e.getPosition(), false, this);
                estat.info = inserts::ajuda();
            }
            estat.avisa();
            return;
        }
        if (arrossegaEnvia >= 0) acabaCanvi();
        arrossegaEnvia = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto lloc = troba (e.getPosition());
        if (lloc.col == Col::VolPan)   // 1.20: doble clic: 0 dB (o el pan al mig)
        {
            tancaPopup();
            const bool pan = lloc.fila >= 0 && e.x >= lloc.r.getCentreX();
            comencaCanvi();
            if (lloc.fila < 0) estat.projecte.masterDb = 0.0;
            else if (pan) estat.projecte.pistes[(size_t) lloc.fila].pan = 0.0;
            else estat.projecte.pistes[(size_t) lloc.fila].faderDb = 0.0;
            canviFet = true;
            acabaCanvi();
            return;
        }
        if (lloc.col != Col::Envia || lloc.fila < 0) return;
        const auto& t = estat.projecte.pistes[(size_t) lloc.fila];
        if (lloc.k >= (int) t.enviaments.size()) return;
        comencaCanvi();
        estat.projecte.pistes[(size_t) lloc.fila].enviaments[(size_t) lloc.k].nivellDb = 0.0;
        canviFet = true;
        acabaCanvi();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto lloc = troba (e.getPosition());
        setMouseCursor (lloc.col == Col::Cap ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
    }

protected:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const bool b = ambSegonaColumna();
        if (b != segona) { segona = b; if (onAmpladaCanviada) onAmpladaCanviada(); }
        repaint();
    }

private:
    enum class Col { Cap, Inserts, Envia, Entrada, Sortida, VolPan };
    struct Columnes { juce::Rectangle<int> insA, insB, envia, es; };
    struct Lloc { int fila = -2; Col col = Col::Cap; int k = 0; juce::Rectangle<int> r; };

    bool segona = false;
    int arrossegaEnvia = -1, filaEnvia = -1;
    int insFila = -2, insK = -1;   // 1.29: l'efecte que s'arrossega (−2: cap; −1: màster)
    juce::Rectangle<int> insRect;
    bool insFora = false;
    float valor0 = 0.0f, ultimaY = 0.0f;

    Columnes columnes() const
    {
        Columnes c;
        int x = separacio;
        const int ai = ampleInsertsAra(), ae = ampleEnviaAra();
        c.insA = { x, 0, ai, getHeight() }; x += ai + separacio;
        if (ambSegonaColumna()) { c.insB = { x, 0, ai, getHeight() }; x += ai + separacio; }
        c.envia = { x, 0, ae, getHeight() }; x += ae + separacio;
        c.es = { x, 0, juce::jmax (20, getWidth() - x - separacio), getHeight() };
        return c;
    }
    /** Quantes files hi caben (1 a 3) amb l'alçada de les pistes d'ara. */
    int numFiles() const { return juce::jlimit (1, 3, (estat.altPista - 6) / (altSlot + gapSlot)); }
    juce::Rectangle<int> slot (juce::Rectangle<int> col, int y, int k) const
    {
        return { col.getX() + 2, y + 4 + k * (altSlot + gapSlot), col.getWidth() - 4, altSlot };
    }

    Lloc troba (juce::Point<int> pt) const
    {
        Lloc l;
        if (pt.y < altTitol) return l;
        const auto c = columnes();
        const int nf = numFiles();
        auto provaFila = [&] (int fila, int y) -> bool
        {
            for (int k = 0; k < nf; ++k)
            {
                auto mira = [&] (juce::Rectangle<int> col, Col quina, int index)
                {
                    const auto r = slot (col, y, k);
                    if (! col.isEmpty() && r.contains (pt)) { l = { fila, quina, index, r }; return true; }
                    return false;
                };
                if (mira (c.insA, Col::Inserts, k)) return true;
                if (! c.insB.isEmpty() && mira (c.insB, Col::Inserts, 3 + k)) return true;
                if (fila >= 0 && mira (c.envia, Col::Envia, k)) return true;
                // E/S: amb 3 files entrada, sortida i vol/pan; amb menys, el que hi càpiga des de baix
                const int que = k + (3 - nf);   // 0 entrada, 1 sortida, 2 vol/pan
                if (que == 2 && mira (c.es, Col::VolPan, 0)) return true;
                if (fila >= 0 && que == 1 && mira (c.es, Col::Sortida, 0)) return true;
                if (fila >= 0 && que == 0 && mira (c.es, Col::Entrada, 0)) return true;
            }
            return false;
        };
        {
            const int y = altTitol + estat.yMaster();
            if (pt.y >= y && pt.y < y + estat.altPista) { provaFila (-1, y); return l; }
        }
        for (int i = 0; i < estat.numPistes(); ++i)
        {
            const int y = altTitol + estat.yPista (i);
            if (estat.altDe (i) == 0 || pt.y < y || pt.y >= y + estat.altDe (i)) continue;
            const auto& t = estat.projecte.pistes[(size_t) i];
            if (estat.filaCarpeta (i) || mibase::esAcords (t)) return l;
            provaFila (i, y);
            return l;
        }
        return l;
    }

    void pintaInserts (juce::Graphics& g, int pista, int y)
    {
        const auto c = columnes();
        const auto* v = inserts::llista (estat, pista);
        if (v == nullptr) return;
        const int nf = numFiles();
        for (int k = 0; k < nf; ++k)
        {
            inserts::pinta (g, slot (c.insA, y, k), k < (int) v->size() ? &(*v)[(size_t) k] : nullptr, k == (int) v->size(), true);
            if (! c.insB.isEmpty())
            {
                const int kb = 3 + k;
                inserts::pinta (g, slot (c.insB, y, k), kb < (int) v->size() ? &(*v)[(size_t) kb] : nullptr, kb == (int) v->size(), true);
            }
        }
        if (insFora && insFila == pista)   // 1.29: s'està arrossegant fora
        {
            g.setColour (juce::Colour (0xffb8433c));
            g.fillRoundedRectangle (insRect.toFloat(), 3.0f);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (10.0f, true));
            g.drawFittedText ("Treu-lo"_ca, insRect, juce::Justification::centred, 1);
        }
    }

    void pintaEnvia (juce::Graphics& g, const mibase::Pista& t, int y)
    {
        const auto& p = estat.projecte;
        const auto c = columnes();
        for (int k = 0; k < numFiles(); ++k)
        {
            const auto z = slot (c.envia, y, k);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (z.toFloat(), 3.0f);
            if (k >= (int) t.enviaments.size())
            {
                g.setColour (k == (int) t.enviaments.size() ? tema::suau : tema::linia2);
                g.setFont (dibuix::lletra (10.0f));
                g.drawText (k == (int) t.enviaments.size() ? (ampleBase < 90 ? juce::String ("+") : "+ Enviament"_ca) : juce::String::fromUTF8 ("—"), z, juce::Justification::centred);
                continue;
            }
            const auto& e = t.enviaments[(size_t) k];
            const int d = mibase::edicio::pistaPerId (p, e.desti);
            const bool encesa = e.actiu && ! e.mut;
            const auto led = e.mode == 0 ? vintage::ledGroc : (e.mode == 2 ? vintage::ledBlau : vintage::ledVerd);
            g.setColour (encesa ? led : tema::linia2);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) z.getX() + 8.0f, (float) z.getCentreY() }));
            g.setColour (encesa ? tema::text : tema::suau);
            g.setFont (dibuix::lletra (10.0f));
            g.drawFittedText (d >= 0 ? dibuix::utf8 (p.pistes[(size_t) d].nom) : juce::String ("?"), z.withTrimmedLeft (15).withTrimmedRight (26),
                              juce::Justification::centredLeft, 1, 0.8f);
            g.setColour (encesa ? tema::textMig : tema::suau);
            g.setFont (dibuix::mono (9.5f));
            g.drawText (e.nivellDb <= -59.9 ? juce::String ("-oo") : juce::String (e.nivellDb, 1), z.withTrimmedRight (3), juce::Justification::centredRight);
        }
    }

    void caixa (juce::Graphics& g, juce::Rectangle<int> z, const juce::String& text, juce::Colour color)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (z.toFloat(), 3.0f);
        g.setColour (color);
        g.setFont (dibuix::lletra (10.0f));
        g.drawFittedText (text, z.reduced (5, 0), juce::Justification::centredLeft, 1, 0.75f);
    }

    void pintaES (juce::Graphics& g, const mibase::Pista& t, int y)
    {
        const auto c = columnes();
        const int nf = numFiles();
        for (int k = 0; k < nf; ++k)
        {
            const int que = k + (3 - nf);
            const auto z = slot (c.es, y, k);
            if (que == 0)
            {
                const juce::String txt = t.tipus == "audio" ? "IN  "_ca + EstatEstudi::textEntrada (t)
                                       : mibase::esMidi (t) ? "IN  "_ca + (t.entradaMidi.empty() ? juce::String ("teclat") : dibuix::utf8 (t.entradaMidiNom))
                                                            : juce::String ("IN  -");
                caixa (g, z, txt, t.grava ? vintage::ledVermell : tema::text);
            }
            else if (que == 1)
            {
                const bool alMaster = t.sortida.empty() && t.sortidaTargeta < 0;
                caixa (g, z, "OUT  "_ca + (alMaster ? juce::String ("Master") : EstatEstudi::textDesti (estat.projecte, t)), alMaster ? tema::textMig : tema::text);
            }
            else
            {
                // 1.22: el que sona ara (si l'automatització llegeix, el seu valor, en groc)
                const bool autoVol = std::abs (estat.faderMostrat (t) - t.faderDb) > 1.0e-6 || estat.volumLlegit (t);
                const bool autoPan = std::abs (estat.panMostrat (t) - t.pan) > 1.0e-6 || estat.panLlegit (t);
                pintaVolPan (g, z, estat.faderMostrat (t), estat.panMostrat (t), false, autoVol, autoPan);
            }
        }
    }

    void pintaVolPan (juce::Graphics& g, juce::Rectangle<int> z, double db, double pan, bool master, bool autoVol = false, bool autoPan = false)
    {
        g.setColour (juce::Colour (0xff101014));
        g.fillRoundedRectangle (z.toFloat(), 3.0f);
        g.setColour (tema::linia2);
        g.drawRoundedRectangle (z.toFloat().reduced (0.5f), 3.0f, 1.0f);
        g.setFont (dibuix::mono (9.5f));
        auto esq = master ? z : z.withWidth (z.getWidth() / 2);
        g.setColour (autoVol ? vintage::ledGroc : vintage::ledVerd);   // 1.22: groc = l'automatització mana
        const bool curt = z.getWidth() < 110;
        g.drawFittedText ((curt ? "" : "vol ") + (db <= -59.9 ? juce::String ("-oo") : juce::String (db, 1)), esq.reduced (3, 0), juce::Justification::centredLeft, 1, 0.8f);
        if (master) return;
        auto dre = z.withTrimmedLeft (z.getWidth() / 2);
        g.setColour (tema::linia2);
        g.fillRect (dre.getX(), z.getY() + 3, 1, z.getHeight() - 6);
        g.setColour (autoPan ? vintage::ledGroc : vintage::ledVerd);
        g.drawFittedText ((curt ? "" : "pan ") + textPanCurt (pan), dre.reduced (3, 0), juce::Justification::centredLeft, 1, 0.8f);
    }

    static juce::String textPanCurt (double pan)
    {
        const int v = juce::roundToInt (pan * 100.0);
        if (v == 0) return "C";
        return v < 0 ? "<" + juce::String (-v) : juce::String (v) + ">";
    }

    void menuEnviaments (int i)
    {
        juce::Component::SafePointer<ColumnesPista> jo (this);
        EstatEstudi::menuEnviaments (estat.projecte, estat.projecte.pistes[(size_t) i])
            .showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [jo, i] (int r)
        {
            if (jo == nullptr || r <= 0 || i >= jo->estat.numPistes()) return;
            jo->comencaCanvi();
            const auto text = EstatEstudi::aplicaEnviament (jo->estat.projecte, i, r);
            if (text.isEmpty()) return;
            jo->canviFet = true;
            jo->acabaCanvi (text);
        });
    }

    //==========================================================================
    /** 1.20: el fader (o el panorama) que surt mentre es manté el clic a «vol» (o «pan»). Només es dibuixa: el ratolí el
        porta la columna (que és qui ha rebut el clic). */
    class Popup : public juce::Component
    {
    public:
        Popup (ColumnesPista& c, int fila, bool pan, int env = -1) : col (c), i (fila), esPan (pan), envia (env)
        {
            setInterceptsMouseClicks (false, false);
            setSize (pan ? 220 : (envia >= 0 ? 84 : 70), pan ? 52 : (envia >= 0 ? 250 : 230));
        }
        // 1.59: l'enviament (si el fader és d'un enviament)
        mibase::Enviament* env() const
        {
            auto& p = col.estat.projecte;
            if (envia < 0 || i < 0 || i >= (int) p.pistes.size() || envia >= (int) p.pistes[(size_t) i].enviaments.size()) return nullptr;
            return &p.pistes[(size_t) i].enviaments[(size_t) envia];
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (tema::fons);
            g.setColour (tema::linia2);
            g.drawRect (getLocalBounds());
            if (esPan)
            {
                const auto car = carril();
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.fillRoundedRectangle (car, 3.0f);
                g.setColour (tema::linia2);
                g.fillRect (car.getCentreX() - 0.5f, car.getY() - 4.0f, 1.0f, car.getHeight() + 8.0f);
                const float x = car.getX() + (float) (valor() + 1.0) * 0.5f * car.getWidth();
                g.setColour (tema::accent);
                g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 20.0f).withCentre ({ x, car.getCentreY() }), 3.0f);
                g.setColour (tema::text);
                g.setFont (dibuix::mono (10.0f));
                g.drawText ("pan " + textPanCurt (valor()), getLocalBounds().removeFromBottom (14), juce::Justification::centred);
                return;
            }
            const double db = valor();
            auto zf = getLocalBounds().toFloat().reduced (6.0f, 6.0f).withTrimmedBottom (14.0f);
            if (auto* x = env())
            {
                const int d = mibase::edicio::pistaPerId (col.estat.projecte, x->desti);
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (10.0f, true));
                g.drawFittedText (d >= 0 ? dibuix::utf8 (col.estat.projecte.pistes[(size_t) d].nom) : juce::String ("?"), zf.removeFromTop (22.0f).toNearestInt(), juce::Justification::centred, 2);
            }
            carrilFader = dibuixEstudi::faderVertical (g, zf, db, envia >= 0 ? tema::veu : tema::accent, true);
            g.setColour (tema::text);
            g.setFont (dibuix::mono (10.0f));
            g.drawText (EstatEstudi::textDb (db), getLocalBounds().removeFromBottom (16), juce::Justification::centred);
        }
        double valor() const
        {
            const auto& p = col.estat.projecte;
            if (i < 0) return esPan ? 0.0 : p.masterDb;
            if (i >= (int) p.pistes.size()) return 0.0;
            if (envia >= 0) { auto* x = env(); return x != nullptr ? x->nivellDb : 0.0; }
            return esPan ? p.pistes[(size_t) i].pan : p.pistes[(size_t) i].faderDb;
        }
        void posa (double v)
        {
            auto& p = col.estat.projecte;
            if (i < 0) { p.masterDb = v; col.estat.info = "Volum del màster: "_ca + EstatEstudi::textDb (v); }
            else if (auto* x = env())
            {
                x->nivellDb = v;
                const int d = mibase::edicio::pistaPerId (p, x->desti);
                col.estat.info = "Enviament de «"_ca + dibuix::utf8 (p.pistes[(size_t) i].nom) + "» a «"_ca
                               + (d >= 0 ? dibuix::utf8 (p.pistes[(size_t) d].nom) : juce::String ("?")) + "»: "_ca + EstatEstudi::textDb (v)
                               + "  (Maj: més fi; doble clic: 0 dB)"_ca;
            }
            else if (i < (int) p.pistes.size())
            {
                auto& t = p.pistes[(size_t) i];
                if (esPan) t.pan = std::abs (v) < 0.01 ? 0.0 : v;
                else t.faderDb = v;
                col.estat.info = (esPan ? "Panorama de «"_ca : "Volum de «"_ca) + dibuix::utf8 (t.nom) + "»: "_ca
                               + (esPan ? EstatEstudi::textPan (t.pan) : EstatEstudi::textDb (t.faderDb)) + "  (Maj: més fi; doble clic: "_ca
                               + (esPan ? "al mig)"_ca : "0 dB)"_ca);
            }
            col.canviFet = true;
            col.estat.avisa();
            repaint();
        }
        float llargCarril() const { return esPan ? carril().getWidth() : juce::jmax (60.0f, carrilFader.getHeight()); }

        ColumnesPista& col;
        int i;
        bool esPan;
        int envia = -1;
        juce::Rectangle<float> carrilFader { 0.0f, 0.0f, 10.0f, 180.0f };
        juce::Rectangle<float> carril() const { return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withY (12.0f).withHeight (14.0f); }
    };
    friend class Popup;
    std::unique_ptr<Popup> popup;
    juce::Point<float> inicPopup;
    double valorInicPopup = 0.0;

    void comencaPopup (int fila, bool pan, juce::Rectangle<int> r, juce::Point<float> on, int envia = -1)
    {
        tancaPopup();
        auto* pare = getParentComponent();
        if (pare == nullptr) return;
        comencaCanvi();
        popup = std::make_unique<Popup> (*this, fila, pan, envia);
        const auto zona = pare->getLocalArea (this, r);
        auto lloc = pan ? popup->getBounds().withCentre ({ zona.getCentreX(), zona.getY() - 30 })
                        : popup->getBounds().withPosition (zona.getRight() + 6, zona.getCentreY() - popup->getHeight() / 2);
        lloc = lloc.constrainedWithin (pare->getLocalBounds());
        popup->setBounds (lloc);
        pare->addAndMakeVisible (*popup);
        popup->toFront (false);
        inicPopup = on;
        valorInicPopup = pan ? popup->valor() : (double) EstatEstudi::posFader (popup->valor());
        estat.info = pan ? "Panorama: arrossega a esquerra i dreta (Maj: més fi)"_ca
                   : envia >= 0 ? "Enviament: arrossega amunt i avall (Maj: més fi; doble clic: 0 dB)"_ca
                                : "Volum: arrossega amunt i avall (Maj: més fi)"_ca;
        estat.avisa();
    }

    void mouPopup (const juce::MouseEvent& e)
    {
        if (popup == nullptr) return;
        const float fi = e.mods.isShiftDown() ? 0.1f : 1.0f;
        const float llarg = popup->llargCarril();
        if (popup->esPan)
        {
            const double v = valorInicPopup + (double) ((e.position.x - inicPopup.x) / llarg * 2.0f * fi);
            popup->posa (juce::jlimit (-1.0, 1.0, v));
        }
        else
        {
            const float v = juce::jlimit (0.0f, 1.0f, (float) valorInicPopup - (e.position.y - inicPopup.y) / llarg * fi);
            popup->posa (EstatEstudi::dbFader (v));
        }
        // Maj a mig gest: continua des d'on és, sense saltar
        if (e.mods.isShiftDown() != ambMaj)
        {
            ambMaj = e.mods.isShiftDown();
            inicPopup = e.position;
            valorInicPopup = popup->esPan ? popup->valor() : (double) EstatEstudi::posFader (popup->valor());
        }
    }
    bool ambMaj = false;

    void tancaPopup()
    {
        if (popup == nullptr) return;
        if (auto* pare = popup->getParentComponent()) pare->removeChildComponent (popup.get());
        popup.reset();
        ambMaj = false;
        acabaCanvi();
    }
};
