#include "FinestraExtractor.h"
#include "DeixaAlExtractor.h"
#include "FinestraFlotant.h"
#include "Controls.h"
#include "Dibuix.h"
#include "Kits.h"
#include "Tema.h"
#include "Text.h"
#include "BinaryData.h"
#include <mibase/Bateria.h>
#include <mibase/ExtractorKit.h>
#include <mibase/XarxaBateria.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <thread>

namespace
{
    namespace ex = mibase::extractor;
    namespace bt = mibase::bateria;

    const mibase::lector::XarxaBateria& xarxa()
    {
        static const mibase::lector::XarxaBateria x = []
        {
            mibase::lector::XarxaBateria n;
            n.carrega (BinaryData::adtof_bateria_bin, (size_t) BinaryData::adtof_bateria_binSize);
            return n;
        }();
        return x;
    }

    /** 1.110: les peces es dibuixen per famílies (una fila de marques i un color per família). */
    constexpr int numFamilies = 5;
    int familia (int p)
    {
        static const int f[ex::numPeces] = { 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4 };
        return p >= 0 && p < ex::numPeces ? f[p] : 0;
    }
    juce::Colour colorPeca (int p)
    {
        static const juce::Colour c[numFamilies] = { tema::accent, tema::guitarra, tema::veu, tema::bateria, tema::midi };
        return c[familia (p)];
    }

    bool esAudio (const juce::File& f)
    {
        return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg");
    }

    /** L'ona (mínim i màxim per columna) de les mostres [a, b) dins «r». */
    void dibuixaOna (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<float>& x, size_t a, size_t b, float escala = 1.0f)
    {
        b = std::min (b, x.size());
        if (b <= a || r.getWidth() < 2.0f) return;
        const int w = (int) r.getWidth();
        const double perCol = (double) (b - a) / (double) w;
        const float mig = r.getCentreY(), alt = r.getHeight() * 0.5f * escala;
        for (int c = 0; c < w; ++c)
        {
            const auto i0 = a + (size_t) (c * perCol), i1 = std::min (b, a + (size_t) ((c + 1) * perCol) + 1);
            float mn = 0.0f, mx = 0.0f;
            for (auto i = i0; i < i1; ++i) { mn = std::min (mn, x[i]); mx = std::max (mx, x[i]); }
            const float y0 = mig - juce::jlimit (-1.0f, 1.0f, mx) * alt, y1 = mig - juce::jlimit (-1.0f, 1.0f, mn) * alt;
            g.fillRect (r.getX() + (float) c, y0, 1.0f, std::max (1.0f, y1 - y0));
        }
    }
}

//==============================================================================
class FinestraExtractor::Contingut : public juce::Component,
                                     public juce::DragAndDropTarget,
                                     public juce::FileDragAndDropTarget
{
public:
    Contingut (FinestraExtractor& f, std::function<juce::File (int, int, const juce::File&)> tros)
        : finestra (f), trosDeClip (std::move (tros))
    {
        for (auto* b : { &btObre, &btEscolta, &btPara, &btBuida })
        {
            b->setMidaText (12.5f);
            addAndMakeVisible (*b);
        }
        btObre.setTooltip ("Afegeix un loop de bateria del disc (WAV, AIFF, FLAC, MP3, OGG)"_ca);
        btEscolta.setTooltip ("Escolta el loop que es veu a l'ona"_ca);
        btPara.setTooltip ("Para el que sona"_ca);
        btBuida.setTooltip ("Treu tots els loops i sons i torna a començar"_ca);
        btObre.onClick = [this] { obreDelDisc (-1); };
        btEscolta.onClick = [this] { if (auto* fo = font (vista)) finestra.escoltaSo (fo->m); };
        btPara.onClick = [this] { finestra.escoltaSo (nullptr); };
        btBuida.onClick = [this] { buidaTot(); };

        // 1.112: l'editor del so triat (inici i final)
        for (auto* b : { &btEdEscolta, &btEdRestaura, &btEdTanca })
        {
            b->setMidaText (12.0f);
            addChildComponent (*b);
        }
        btEdEscolta.setTooltip ("Escolta el so amb l'inici i el final d'ara"_ca);
        btEdRestaura.setTooltip ("Torna a l'inici i el final que hi havia en obrir l'editor"_ca);
        btEdTanca.setTooltip ("Tanca l'editor i torna a veure el loop"_ca);
        btEdEscolta.onClick = [this] { if (editant >= 0) escoltaPeca (editant); };
        btEdRestaura.onClick = [this] { restauraEditor(); };
        btEdTanca.onClick = [this] { tancaEditor(); };

        triaLoop.setTooltip ("Quin loop es veu a l'ona"_ca);
        triaLoop.onChange = [this] { vista = triaLoop.getSelectedId() - 1; repaint(); };
        addChildComponent (triaLoop);

        for (int p = 0; p < ex::numPeces; ++p)
        {
            auto& fu = files[(size_t) p];
            fu.escolta.setTooltip ("Escolta aquest so"_ca);
            fu.altre.setTooltip ("Un altre cop d'aquesta peça (també pots clicar les marques de l'ona)"_ca);
            // 1.112: clic a l'ona petita = editar l'inici i el final; arrossegar-la a una altra peça = canviar-li el so
            fu.inclou.setButtonText ("Al kit"_ca);
            fu.inclou.setTooltip ("Si està marcat, aquest so va al kit"_ca);
            fu.inclou.setColour (juce::ToggleButton::tickColourId, tema::accent);
            fu.inclou.setColour (juce::ToggleButton::textColourId, tema::text);
            fu.escolta.onClick = [this, p] { escoltaPeca (p); };
            fu.altre.onClick = [this, p] { unAltre (p); };
            addAndMakeVisible (fu.escolta);
            addAndMakeVisible (fu.altre);
            addAndMakeVisible (fu.inclou);
        }

        nom.setTextToShowWhenEmpty ("Nom del kit nou"_ca, tema::suau);
        nom.setColour (juce::TextEditor::backgroundColourId, tema::superficie);
        nom.setColour (juce::TextEditor::outlineColourId, tema::linia2);
        nom.setColour (juce::TextEditor::focusedOutlineColourId, tema::accent);
        nom.setColour (juce::TextEditor::textColourId, tema::text);
        nom.setFont (dibuix::lletra (13.5f));
        nom.setIndents (8, 7);
        nom.onReturnKey = [this] { desa(); };
        nom.onTextChange = [this] { nomPosatSol = false; };
        addAndMakeVisible (nom);
        btDesa.setMidaText (13.0f);
        btDesa.setTooltip ("Desa els sons marcats «Al kit» com un kit nou (Documents\\Mibase\\Kits)"_ca);
        btDesa.onClick = [this] { desa(); };
        addAndMakeVisible (btDesa);
        tria.fill (-1);
        actualitzaBotons();
    }

    ~Contingut() override { ++generacio; }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::fons);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (16.0f, true));
        g.drawText ("Drumkit Extractor", zTitol, juce::Justification::centredLeft);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (12.5f));
        g.drawText ("Treu els sons d'uns loops de bateria i en fa un kit. Clica l'ona d'una peça per ajustar-ne l'inici i el final; arrossega-la a una altra peça per canviar-li el so."_ca,
                    zSubtitol, juce::Justification::centredLeft);

        // L'ona del loop (o la zona on deixar-lo)
        auto z = zOna.toFloat();
        const bool sobreOna = sobre && filaSobre < 0;
        g.setColour (sobreOna ? tema::sobre : tema::superficie);
        g.fillRoundedRectangle (z, 6.0f);
        if (sobreOna || fonts.empty()) vora (g, z, sobreOna ? tema::accent : tema::linia2);
        else { g.setColour (tema::linia); g.drawRoundedRectangle (z, 6.0f, 1.0f); }

        if (editant >= 0 && triat (editant) != nullptr)
            pintaEditor (g);
        else if (auto* fo = font (vista))
        {
            auto zo = zonaOna();
            for (int p = 0; p < ex::numPeces; ++p)
                if (auto* o = triat (p); o != nullptr && o->font == vista)
                {
                    const float x0 = xDe (o->c.inici), x1 = xDe (o->c.fi);
                    g.setColour (colorPeca (p).withAlpha (0.12f));
                    g.fillRect (x0, zo.getY(), std::max (1.0f, x1 - x0), zo.getHeight());
                }
            g.setColour (tema::textMig.withAlpha (0.75f));
            dibuixaOna (g, zo, fo->mono, 0, fo->mono.size(), 0.95f);
            for (int p = 0; p < ex::numPeces; ++p)
                for (size_t i = 0; i < opcions[(size_t) p].size(); ++i)
                {
                    const auto& o = opcions[(size_t) p][i];
                    if (o.font != vista) continue;
                    const bool esTriat = (int) i == tria[(size_t) p];
                    const float x = xDe (o.c.inici), y = yMarca (p);
                    g.setColour (colorPeca (p).withAlpha (esTriat ? 1.0f : 0.55f));
                    if (esTriat) g.fillRect (x - 0.5f, zo.getY(), 1.5f, zo.getHeight());
                    g.fillEllipse (x - (esTriat ? 4.0f : 2.5f), y - (esTriat ? 4.0f : 2.5f), esTriat ? 8.0f : 5.0f, esTriat ? 8.0f : 5.0f);
                }
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.5f));
            g.drawText (fo->nom + "   ·   " + juce::String ((double) fo->mono.size() / fo->m->fs, 1) + " s",
                        zOna.reduced (10, 5).removeFromTop (18), juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (13.0f));
            g.drawText ("Arrossega aquí un loop de la Biblioteca, un clip del taulell o un fitxer del disc"_ca, zOna, juce::Justification::centred);
        }

        // Les peces
        for (int p = 0; p < ex::numPeces; ++p)
        {
            auto r = zFiles[(size_t) p];
            const bool sobreFila = (sobre && filaSobre == p) || (arrossegaPeca >= 0 && arrossegaMogut && filaSobre == p && p != arrossegaPeca);
            g.setColour (sobreFila ? tema::sobre : tema::superficie);
            g.fillRoundedRectangle (r.toFloat(), 5.0f);
            if (sobreFila) vora (g, r.toFloat(), tema::accent);
            g.setColour (colorPeca (p));
            g.fillRoundedRectangle (r.removeFromLeft (4).toFloat(), 2.0f);
            r.removeFromLeft (10);
            auto zNom = r.removeFromLeft (amplaNom);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText (juce::String::fromUTF8 (ex::nomPeca (p)), zNom.removeFromTop (zNom.getHeight() / 2 + 2), juce::Justification::bottomLeft);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawText (infoPeca (p), zNom, juce::Justification::topLeft);

            auto zMini = zMinis[(size_t) p].toFloat();
            g.setColour (tema::fons);
            g.fillRoundedRectangle (zMini, 4.0f);
            if (auto* o = triat (p))
            {
                if (auto* fo = font (o->font))
                {
                    g.setColour (colorPeca (p).withAlpha (0.9f));
                    dibuixaOna (g, zMini.reduced (4.0f, 3.0f), fo->mono, o->c.inici, o->c.fi, 0.95f);
                }
            }
            else
            {
                g.setColour (tema::suau.withAlpha (0.7f));
                g.setFont (dibuix::lletra (11.0f));
                g.drawText ("Arrossega-hi un so"_ca, zMini.toNearestInt(), juce::Justification::centred);
            }
        }

        // 1.112: el so que s'arrossega d'una peça a una altra
        if (arrossegaPeca >= 0 && arrossegaMogut)
        {
            auto r = juce::Rectangle<float> (180.0f, 26.0f).withPosition (posArrossega.toFloat() + juce::Point<float> (12.0f, 8.0f));
            g.setColour (tema::superficie2.withAlpha (0.95f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (colorPeca (arrossegaPeca));
            g.drawRoundedRectangle (r, 5.0f, 1.5f);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.0f, true));
            g.drawText ("So de "_ca + juce::String::fromUTF8 (ex::nomPeca (arrossegaPeca))
                        + (filaSobre >= 0 && filaSobre != arrossegaPeca ? " → "_ca + juce::String::fromUTF8 (ex::nomPeca (filaSobre)) : juce::String()),
                        r.reduced (8.0f, 0.0f), juce::Justification::centredLeft);
        }

        if (estat.isNotEmpty())
        {
            g.setColour (error ? tema::errorText : tema::suau);
            g.setFont (dibuix::lletra (12.5f));
            g.drawText (estat, zEstat, juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (20, 16);
        zTitol = r.removeFromTop (24);
        zSubtitol = r.removeFromTop (20);
        r.removeFromTop (10);
        auto botons = r.removeFromTop (32);
        btObre.setBounds (botons.removeFromLeft (btObre.ampladaIdeal()));
        botons.removeFromLeft (8);
        btEscolta.setBounds (botons.removeFromLeft (btEscolta.ampladaIdeal()));
        botons.removeFromLeft (8);
        btPara.setBounds (botons.removeFromLeft (btPara.ampladaIdeal()));
        btBuida.setBounds (botons.removeFromRight (btBuida.ampladaIdeal()));
        r.removeFromTop (10);
        zOna = r.removeFromTop (juce::jlimit (150, 230, r.getHeight() / 3));
        triaLoop.setBounds (zOna.reduced (8, 5).removeFromTop (22).removeFromRight (260));
        {
            auto b = zOna.reduced (8, 4).removeFromTop (26);
            btEdTanca.setBounds (b.removeFromRight (btEdTanca.ampladaIdeal()));
            b.removeFromRight (6);
            btEdRestaura.setBounds (b.removeFromRight (btEdRestaura.ampladaIdeal()));
            b.removeFromRight (6);
            btEdEscolta.setBounds (b.removeFromRight (btEdEscolta.ampladaIdeal()));
        }
        r.removeFromTop (12);

        zEstat = r.removeFromBottom (22);
        r.removeFromBottom (8);
        auto desa = r.removeFromBottom (34);
        btDesa.setBounds (desa.removeFromRight (btDesa.ampladaIdeal() + 10));
        desa.removeFromRight (10);
        nom.setBounds (desa.removeFromRight (std::min (320, desa.getWidth())));
        r.removeFromBottom (10);

        // dues columnes de sis peces
        const int espai = 6, mitad = (ex::numPeces + 1) / 2;
        const int alt = juce::jlimit (34, 50, (r.getHeight() - (mitad - 1) * espai) / mitad);
        auto esq = r.removeFromLeft ((r.getWidth() - 12) / 2);
        r.removeFromLeft (12);
        auto dre = r;
        for (int p = 0; p < ex::numPeces; ++p)
        {
            auto& col = p < mitad ? esq : dre;
            auto f = col.removeFromTop (alt);
            col.removeFromTop (espai);
            zFiles[(size_t) p] = f;
            auto& fu = files[(size_t) p];
            auto d = f.reduced (8, (alt - 28) / 2);
            fu.inclou.setBounds (d.removeFromRight (70));
            d.removeFromRight (4);
            fu.altre.setBounds (d.removeFromRight (30));
            d.removeFromRight (4);
            fu.escolta.setBounds (d.removeFromRight (30));
            d.removeFromRight (8);
            d.removeFromLeft (4 + 6 + amplaNom);
            zMinis[(size_t) p] = d.withSizeKeepingCentre (d.getWidth(), std::max (18, alt - 12));
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pos = e.getPosition();
        arrossegaPeca = -1;
        arrossegaMogut = false;
        nansa = 0;
        for (int p = 0; p < ex::numPeces; ++p)
            if (zFiles[(size_t) p].contains (pos))
            {
                if (e.mods.isPopupMenu()) menuPeca (p);
                else if (zMinis[(size_t) p].contains (pos) && triat (p) != nullptr) { arrossegaPeca = p; posArrossega = pos; }   // 1.112: clic (editor) o arrossegar (a una altra peça)
                return;
            }
        if (editant >= 0 && zonaEditor().contains (pos.toFloat()))   // 1.112: les nanses de l'inici i el final
        {
            const auto* o = triat (editant);
            if (o == nullptr) return;
            const float xi = xEd (o->c.inici), xf = xEd (o->c.fi), x = (float) e.x;
            nansa = std::abs (x - xi) <= std::abs (x - xf) ? 1 : 2;
            mouSobreNansa (x, e.mods.isShiftDown());
            return;
        }
        if (editant >= 0) return;
        if (font (vista) == nullptr || ! zOna.contains (pos)) return;
        // la marca més propera (de qualsevol peça del loop que es veu) a menys de 7 px
        float millor = 7.0f;
        int pm = -1, im = -1;
        for (int p = 0; p < ex::numPeces; ++p)
            for (size_t i = 0; i < opcions[(size_t) p].size(); ++i)
            {
                const auto& o = opcions[(size_t) p][i];
                if (o.font != vista) continue;
                const float dx = std::abs (xDe (o.c.inici) - (float) e.x);
                const float dy = e.y > zonaOna().getBottom() ? std::abs ((float) e.y - yMarca (p)) : 0.0f;
                if (const float dist = dx + dy; dist < millor) { millor = dist; pm = p; im = (int) i; }
            }
        if (pm < 0) return;
        tria[(size_t) pm] = im;
        files[(size_t) pm].inclou.setToggleState (true, juce::dontSendNotification);
        actualitzaBotons();
        repaint();
        escoltaPeca (pm);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (nansa > 0) { mouSobreNansa ((float) e.x, e.mods.isShiftDown()); return; }
        if (arrossegaPeca < 0) return;
        if (! arrossegaMogut && e.getDistanceFromDragStart() < 6) return;
        arrossegaMogut = true;
        posArrossega = e.getPosition();
        filaSobre = filaA (posArrossega);
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (nansa > 0)
        {
            nansa = 0;
            if (editant >= 0) escoltaPeca (editant);   // en deixar anar, se sent com queda
            return;
        }
        const int p = arrossegaPeca;
        arrossegaPeca = -1;
        if (p < 0) return;
        if (! arrossegaMogut) { obreEditor (p); escoltaPeca (p); return; }   // un clic: s'obre l'ona del so
        arrossegaMogut = false;
        const int a = filaA (e.getPosition());
        filaSobre = -1;
        if (a >= 0 && a != p) intercanvia (p, a);
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (editant < 0 || ! zonaEditor().contains (e.position)) return;
        // la roda fa zoom al voltant del ratolí
        const double centre = mostraEd ((float) e.x);
        const double factor = w.deltaY > 0 ? 0.8 : 1.25;
        const auto* o = triat (editant);
        const auto* fo = o != nullptr ? font (o->font) : nullptr;
        if (fo == nullptr) return;
        const double minim = fo->m->fs * 0.01, maxim = (double) fo->mono.size();
        const double llarg = juce::jlimit (minim, maxim, (double) (ed1 - ed0) * factor);
        double a = centre - (centre - (double) ed0) * llarg / (double) (ed1 - ed0);
        a = juce::jlimit (0.0, maxim - llarg, a);
        ed0 = (size_t) a;
        ed1 = (size_t) std::min (maxim, a + llarg);
        repaint();
    }

    // ---- arrossegar: a l'ona, un loop més; damunt d'una peça, un so solt per a aquella peça ----
    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        const auto t = d.description.toString();
        return t.startsWith ("mibase-sample:") || t.startsWith ("mibase-clip:");
    }
    void itemDragEnter (const SourceDetails& d) override { sobre = true; mouSobre (d.localPosition); }
    void itemDragMove (const SourceDetails& d) override { mouSobre (d.localPosition); }
    void itemDragExit (const SourceDetails&) override { sobre = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        sobre = false;
        const int p = filaA (d.localPosition);
        repaint();
        const auto t = d.description.toString();
        if (t.startsWith ("mibase-clip:"))
        {
            const auto r = t.fromFirstOccurrenceOf ("mibase-clip:", false, false);
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase Extractor");
            dir.deleteRecursively();
            const auto f = trosDeClip ? trosDeClip (r.upToFirstOccurrenceOf (":", false, false).getIntValue(),
                                                    r.fromFirstOccurrenceOf (":", false, false).getIntValue(), dir)
                                      : juce::File();
            if (f.existsAsFile()) afegeix (f, p, "Clip del taulell"_ca);
            else posaEstat ("No s'ha pogut llegir el clip (ha de ser un clip d'àudio)"_ca, true);
            return;
        }
        afegeix (juce::File (t.fromFirstOccurrenceOf ("mibase-sample:", false, false)), p);
    }
    bool isInterestedInFileDrag (const juce::StringArray& fs) override
    {
        for (auto& s : fs) if (esAudio (juce::File (s))) return true;
        return false;
    }
    void fileDragEnter (const juce::StringArray&, int x, int y) override { sobre = true; mouSobre ({ x, y }); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { mouSobre ({ x, y }); }
    void fileDragExit (const juce::StringArray&) override { sobre = false; repaint(); }
    void filesDropped (const juce::StringArray& fs, int x, int y) override
    {
        sobre = false;
        const int p = filaA ({ x, y });
        repaint();
        for (auto& s : fs) if (esAudio (juce::File (s))) { afegeix (juce::File (s), p); return; }
    }

private:
    struct FilaUI
    {
        Boto escolta { {}, dibuix::Icona::Play, Boto::Estil::Secundari };
        Boto altre { {}, dibuix::Icona::Canvia, Boto::Estil::Secundari };
        juce::ToggleButton inclou;
    };
    /** Un loop (o un so solt) que s'ha afegit. */
    struct Font
    {
        std::shared_ptr<bt::Mostra> m;
        std::vector<float> mono;
        juce::String nom;
        bool solt = false;
    };
    /** Un so possible per a una peça: un tros d'una font. */
    struct Opcio
    {
        int font = -1;
        ex::Candidat c;
    };

    static constexpr int amplaNom = 104;

    // ---- 1.112: editor de l'inici i el final del so triat d'una peça ----
    int editant = -1;            // la peça que s'edita (-1: es veu el loop)
    int editantOpcio = -1;       // quina opció era (si canvia, la vista es torna a centrar)
    ex::Candidat original;       // per a «Restaura»
    size_t ed0 = 0, ed1 = 0;     // les mostres que es veuen
    int nansa = 0;               // 1 = inici, 2 = final (mentre s'arrossega)
    int arrossegaPeca = -1;      // el so d'una peça que s'arrossega a una altra
    bool arrossegaMogut = false;
    juce::Point<int> posArrossega;
    Boto btEdEscolta { "Escolta"_ca, dibuix::Icona::Play, Boto::Estil::Secundari };
    Boto btEdRestaura { "Restaura"_ca, dibuix::Icona::Desfes, Boto::Estil::Secundari };
    Boto btEdTanca { "Fet"_ca, dibuix::Icona::Tanca, Boto::Estil::Secundari };

    juce::Rectangle<float> zonaEditor() const { return zOna.toFloat().reduced (10.0f, 0.0f).withTrimmedTop (36.0f).withTrimmedBottom (22.0f); }
    float xEd (size_t m) const
    {
        const auto z = zonaEditor();
        return z.getX() + z.getWidth() * (float) (((double) m - (double) ed0) / (double) std::max<size_t> (1, ed1 - ed0));
    }
    double mostraEd (float x) const
    {
        const auto z = zonaEditor();
        return (double) ed0 + (double) (x - z.getX()) / (double) z.getWidth() * (double) (ed1 - ed0);
    }
    Opcio* triatMut (int p)
    {
        auto& v = opcions[(size_t) p];
        const int i = tria[(size_t) p];
        return i >= 0 && i < (int) v.size() ? &v[(size_t) i] : nullptr;
    }
    /** La vista: una mica abans de l'inici i una mica després del final. */
    void centraEditor()
    {
        const auto* o = triat (editant);
        const auto* fo = o != nullptr ? font (o->font) : nullptr;
        if (fo == nullptr) return;
        const double fs = fo->m->fs;
        const size_t llarg = o->c.fi - o->c.inici;
        const size_t abans = (size_t) std::max (0.08 * fs, 0.15 * (double) llarg), despres = (size_t) std::max (0.2 * fs, 0.35 * (double) llarg);
        ed0 = o->c.inici > abans ? o->c.inici - abans : 0;
        ed1 = std::min (fo->mono.size(), o->c.fi + despres);
        if (ed1 <= ed0 + 16) ed1 = std::min (fo->mono.size(), ed0 + (size_t) (0.1 * fs));
        editantOpcio = tria[(size_t) editant];
    }
    void obreEditor (int p)
    {
        const auto* o = triat (p);
        if (o == nullptr) return;
        editant = p;
        original = o->c;
        centraEditor();
        for (auto* b : { &btEdEscolta, &btEdRestaura, &btEdTanca }) b->setVisible (true);
        triaLoop.setVisible (false);
        posaEstat ("Arrossega les ratlles d'inici i final (Maj: més fi; la roda fa zoom). En deixar-les, se sent com queda."_ca);
        repaint();
    }
    void tancaEditor()
    {
        editant = -1;
        nansa = 0;
        for (auto* b : { &btEdEscolta, &btEdRestaura, &btEdTanca }) b->setVisible (false);
        actualitzaBotons();
        posaEstat ({});
        repaint();
    }
    void restauraEditor()
    {
        if (auto* o = triatMut (editant)) { o->c.inici = original.inici; o->c.fi = original.fi; o->c.tallat = original.tallat; }
        centraEditor();
        repaint();
        escoltaPeca (editant);
    }
    /** Mou la nansa (1 inici, 2 final) a la x de la pantalla. Amb Maj, l'inici s'enganxa al pas per zero més proper. */
    void mouSobreNansa (float x, bool fi)
    {
        auto* o = triatMut (editant);
        const auto* fo = o != nullptr ? font (o->font) : nullptr;
        if (fo == nullptr) return;
        const double fs = fo->m->fs;
        const size_t n = fo->mono.size();
        const size_t minLlarg = (size_t) (0.01 * fs);
        auto m = (size_t) juce::jlimit (0.0, (double) n, mostraEd (x));
        if (nansa == 1)
        {
            if (fi)   // el pas per zero més proper (a ±2 ms), perquè l'atac no faci clic
            {
                const size_t r = (size_t) (0.002 * fs);
                size_t millor = m;
                for (size_t i = m > r ? m - r : 1; i < std::min (n, m + r); ++i)
                    if ((fo->mono[i - 1] <= 0.0f) != (fo->mono[i] <= 0.0f)) { if (millor == m || (i > m ? i - m : m - i) < (millor > m ? millor - m : m - millor)) millor = i; }
                m = millor;
            }
            o->c.inici = std::min (m, o->c.fi > minLlarg ? o->c.fi - minLlarg : 0);
        }
        else o->c.fi = std::max (m, o->c.inici + minLlarg);
        o->c.fi = std::min (o->c.fi, n);
        o->c.tallat = false;
        repaint();
    }
    void pintaEditor (juce::Graphics& g)
    {
        const auto* o = triat (editant);
        const auto* fo = o != nullptr ? font (o->font) : nullptr;
        if (fo == nullptr) return;
        if (tria[(size_t) editant] != editantOpcio) { original = o->c; centraEditor(); }
        const double fs = fo->m->fs;
        const auto col = colorPeca (editant);
        auto cap = zOna.reduced (12, 6).removeFromTop (26);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (13.5f, true));
        g.drawText (juce::String::fromUTF8 (ex::nomPeca (editant)) + ": inici i final del so"_ca, cap, juce::Justification::centredLeft);
        const auto z = zonaEditor();
        g.setColour (tema::fons);
        g.fillRect (z);
        const float xi = xEd (o->c.inici), xf = xEd (o->c.fi);
        g.setColour (col.withAlpha (0.13f));
        g.fillRect (juce::Rectangle<float> (xi, z.getY(), std::max (1.0f, xf - xi), z.getHeight()).getIntersection (z));
        // l'ona: dins el tros, amb el color de la peça; fora, apagada
        g.saveState();
        g.reduceClipRegion (z.toNearestInt());
        g.setColour (tema::suau.withAlpha (0.45f));
        dibuixaOna (g, z, fo->mono, ed0, ed1, 0.95f);
        g.reduceClipRegion (juce::Rectangle<float> (xi, z.getY(), std::max (1.0f, xf - xi), z.getHeight()).toNearestInt());
        g.setColour (col.withAlpha (0.95f));
        dibuixaOna (g, z, fo->mono, ed0, ed1, 0.95f);
        g.restoreState();
        g.setColour (tema::linia);
        g.drawHorizontalLine ((int) z.getCentreY(), z.getX(), z.getRight());
        // les nanses
        auto nansaDe = [&] (float x, const juce::String& txt, bool esq)
        {
            if (x < z.getX() - 1.0f || x > z.getRight() + 1.0f) return;
            g.setColour (tema::text);
            g.fillRect (x - 1.0f, z.getY(), 2.0f, z.getHeight());
            auto et = juce::Rectangle<float> (48.0f, 16.0f).withPosition (esq ? x - 48.0f : x, z.getY());
            g.setColour (col);
            g.fillRoundedRectangle (et, 3.0f);
            g.setColour (tema::fons);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawText (txt, et, juce::Justification::centred);
        };
        nansaDe (xi, "INICI", false);
        nansaDe (xf, "FINAL", true);
        // temps i llargada
        auto peu = zOna.toFloat().reduced (12.0f, 0.0f).removeFromBottom (20.0f);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.5f));
        g.drawText ("Llarg "_ca + juce::String (juce::roundToInt ((double) (o->c.fi - o->c.inici) / fs * 1000.0)) + " ms   ·   inici a "
                    + juce::String ((double) o->c.inici / fs, 3).replaceCharacter ('.', ',') + " s del loop   ·   es veuen "
                    + juce::String (juce::roundToInt ((double) (ed1 - ed0) / fs * 1000.0)) + " ms"
                    + "   ·   Maj: l'inici s'enganxa al pas per zero"_ca,
                    peu, juce::Justification::centredLeft);
    }
    /** Arrossegar el so d'una peça a una altra: si l'altra ja en tenia un, s'intercanvien (per exemple, Tom 1 i Tom 2). */
    void intercanvia (int p, int a)
    {
        auto& vp = opcions[(size_t) p];
        auto& va = opcions[(size_t) a];
        const int ip = tria[(size_t) p], ia = tria[(size_t) a];
        if (ip < 0 || ip >= (int) vp.size()) return;
        const auto op = vp[(size_t) ip];
        const bool teAltre = ia >= 0 && ia < (int) va.size();
        const bool incP = files[(size_t) p].inclou.getToggleState();
        if (teAltre)
        {
            const auto oa = va[(size_t) ia];
            vp[(size_t) ip] = oa;
            va[(size_t) ia] = op;
            posaEstat ("S'han intercanviat els sons de "_ca + juce::String::fromUTF8 (ex::nomPeca (p)) + " i " + juce::String::fromUTF8 (ex::nomPeca (a)) + ".");
        }
        else
        {
            vp.erase (vp.begin() + ip);
            tria[(size_t) p] = vp.empty() ? -1 : std::min (ip, (int) vp.size() - 1);
            va.push_back (op);
            tria[(size_t) a] = (int) va.size() - 1;
            posaEstat ("El so ha passat de "_ca + juce::String::fromUTF8 (ex::nomPeca (p)) + " a " + juce::String::fromUTF8 (ex::nomPeca (a)) + ".");
        }
        files[(size_t) a].inclou.setToggleState (true, juce::dontSendNotification);
        if (teAltre) files[(size_t) p].inclou.setToggleState (incP, juce::dontSendNotification);
        if (editant == p || editant == a) { const int e = editant; editant = -1; obreEditor (e == p ? a : p); }   // l'editor segueix el so
        actualitzaBotons();
        repaint();
        escoltaPeca (a);
    }

    FinestraExtractor& finestra;
    std::function<juce::File (int, int, const juce::File&)> trosDeClip;
    Boto btObre { "Afegeix un loop..."_ca, dibuix::Icona::Importa, Boto::Estil::Secundari };
    Boto btEscolta { "Escolta el loop"_ca, dibuix::Icona::Play, Boto::Estil::Secundari };
    Boto btPara { "Para"_ca, dibuix::Icona::Atura, Boto::Estil::Secundari };
    Boto btBuida { "Torna a començar"_ca, dibuix::Icona::Goma, Boto::Estil::Secundari };
    juce::ComboBox triaLoop;
    std::array<FilaUI, ex::numPeces> files;
    juce::TextEditor nom;
    Boto btDesa { "Desa el kit"_ca, dibuix::Icona::Bateria, Boto::Estil::Primari };
    std::unique_ptr<juce::FileChooser> selector;

    juce::Rectangle<int> zTitol, zSubtitol, zOna, zEstat;
    std::array<juce::Rectangle<int>, ex::numPeces> zFiles, zMinis;

    std::vector<Font> fonts;
    int vista = -1;   // la font que es veu a l'ona
    std::array<std::vector<Opcio>, ex::numPeces> opcions;
    std::array<int, ex::numPeces> tria {};
    bool analitzant = false, sobre = false, error = false, nomPosatSol = false;
    int filaSobre = -1;
    juce::String estat;
    int generacio = 0;

    // ---- geometria ----
    juce::Rectangle<float> zonaOna() const
    {
        // a sota hi ha les files de marques (7 px per família)
        return zOna.toFloat().reduced (10.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (8.0f + 7.0f * (float) numFamilies);
    }
    float yMarca (int p) const { return zonaOna().getBottom() + 6.0f + 7.0f * (float) familia (p); }
    float xDe (size_t mostra) const
    {
        const auto z = zonaOna();
        const auto* fo = font (vista);
        return fo == nullptr || fo->mono.empty() ? z.getX() : z.getX() + z.getWidth() * (float) ((double) mostra / (double) fo->mono.size());
    }
    int filaA (juce::Point<int> p) const
    {
        for (int i = 0; i < ex::numPeces; ++i) if (zFiles[(size_t) i].contains (p)) return i;
        return -1;
    }
    void mouSobre (juce::Point<int> p)
    {
        const int f = filaA (p);
        if (f != filaSobre) filaSobre = f;
        repaint();
    }
    static void vora (juce::Graphics& g, juce::Rectangle<float> z, juce::Colour c)
    {
        g.setColour (c);
        juce::Path v;
        v.addRoundedRectangle (z.reduced (1.0f), 6.0f);
        juce::Path ratlles;
        const float patro[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (ratlles, v, patro, 2);
        g.fillPath (ratlles);
    }

    // ---- dades ----
    const Font* font (int i) const { return i >= 0 && i < (int) fonts.size() ? &fonts[(size_t) i] : nullptr; }
    const Opcio* triat (int p) const
    {
        const auto& v = opcions[(size_t) p];
        const int i = tria[(size_t) p];
        return i >= 0 && i < (int) v.size() ? &v[(size_t) i] : nullptr;
    }
    juce::String infoPeca (int p) const
    {
        const auto& v = opcions[(size_t) p];
        const auto* o = triat (p);
        if (o == nullptr) return analitzant ? "Buscant..."_ca : "Buit"_ca;
        const auto* fo = font (o->font);
        juce::String s = juce::String (tria[(size_t) p] + 1) + " de " + juce::String ((int) v.size());
        if (fo != nullptr && fo->solt) return s + " · so solt";
        return s + " · net " + juce::String (juce::roundToInt (o->c.netedat * 100.0f)) + " %";
    }

    void posaEstat (const juce::String& s, bool esError = false) { estat = s; error = esError; repaint(); }

    void actualitzaBotons()
    {
        btEscolta.setEnabled (font (vista) != nullptr);
        btBuida.setEnabled (! fonts.empty() && ! analitzant);
        bool algun = false;
        for (int p = 0; p < ex::numPeces; ++p)
        {
            auto& fu = files[(size_t) p];
            const bool hiHa = triat (p) != nullptr;
            fu.escolta.setEnabled (hiHa);
            fu.altre.setEnabled (opcions[(size_t) p].size() > 1);
            fu.inclou.setEnabled (hiHa);
            if (! hiHa) fu.inclou.setToggleState (false, juce::dontSendNotification);
            algun = algun || (hiHa && fu.inclou.getToggleState());
        }
        btDesa.setEnabled (algun && ! analitzant);
        triaLoop.clear (juce::dontSendNotification);
        int comptador = 0;
        for (size_t i = 0; i < fonts.size(); ++i)
            if (! fonts[i].solt) triaLoop.addItem ("Loop "_ca + juce::String (++comptador) + ": " + fonts[i].nom, (int) i + 1);
        triaLoop.setSelectedId (vista + 1, juce::dontSendNotification);
        triaLoop.setVisible (comptador > 1 && editant < 0);
    }

    void obreDelDisc (int peca)
    {
        selector = std::make_unique<juce::FileChooser> (peca < 0 ? "Afegeix un loop de bateria"_ca : "Tria un so per a la peça"_ca,
                                                        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                        "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [sp = juce::Component::SafePointer<Contingut> (this), peca] (const juce::FileChooser& fc)
        {
            if (sp != nullptr && fc.getResult().existsAsFile()) sp->afegeix (fc.getResult(), peca);
        });
    }

    /** Un fitxer nou: si «peca» >= 0, és un so solt per a aquella peça; si no, un loop per analitzar. */
    void afegeix (const juce::File& f, int peca, const juce::String& nomMostrat = {})
    {
        if (peca < 0 && analitzant) { posaEstat ("Espera que acabi d'analitzar el loop d'abans"_ca, true); return; }
        auto m = kits::llegeix (f, 60.0);
        if (m == nullptr || m->L.size() < (size_t) (0.02 * m->fs))
        {
            posaEstat ("No s'ha pogut llegir «"_ca + f.getFileName() + "»", true);
            return;
        }
        Font fo;
        fo.m = m;
        fo.mono.assign (m->L.size(), 0.0f);
        for (size_t i = 0; i < fo.mono.size(); ++i) fo.mono[i] = m->R.empty() ? m->L[i] : 0.5f * (m->L[i] + m->R[i]);
        fo.nom = nomMostrat.isNotEmpty() ? nomMostrat : f.getFileName();
        fo.solt = peca >= 0;

        if (fo.solt)
        {
            const auto c = ex::soSolt (fo.mono.data(), fo.mono.size(), m->fs);
            if (c.fi <= c.inici) { posaEstat ("«"_ca + f.getFileName() + "» no sona (és silenci)", true); return; }
            fonts.push_back (std::move (fo));
            opcions[(size_t) peca].push_back ({ (int) fonts.size() - 1, c });
            tria[(size_t) peca] = (int) opcions[(size_t) peca].size() - 1;
            files[(size_t) peca].inclou.setToggleState (true, juce::dontSendNotification);
            posaEstat ("«"_ca + f.getFileName() + "» és ara el so de " + juce::String::fromUTF8 (ex::nomPeca (peca)) + ".");
            actualitzaBotons();
            repaint();
            escoltaPeca (peca);
            return;
        }

        finestra.escoltaSo (nullptr);
        bool primerLoop = true;   // el nom del kit, el del primer loop (si no n'has escrit cap)
        for (auto& x : fonts) primerLoop = primerLoop && x.solt;
        if (nom.isEmpty() || (nomPosatSol && primerLoop)) { nom.setText (f.getFileNameWithoutExtension(), false); nomPosatSol = true; }
        fonts.push_back (std::move (fo));
        vista = (int) fonts.size() - 1;
        analitza (vista);
    }

    void analitza (int quina)
    {
        analitzant = true;
        posaEstat ("Buscant els cops de cada peça..."_ca);
        actualitzaBotons();
        repaint();
        const int gen = ++generacio;
        const auto& fo = fonts[(size_t) quina];
        std::thread ([sp = juce::Component::SafePointer<Contingut> (this), x = fo.mono, fs = fo.m->fs, gen, quina]
        {
            // un segon de silenci a cada banda: la xarxa veu bé el primer i l'últim cop
            const size_t marge = (size_t) fs;
            std::vector<float> amb (x.size() + 2 * marge, 0.0f);
            std::copy (x.begin(), x.end(), amb.begin() + (long) marge);
            const auto act = xarxa().activacions (amb.data(), amb.size(), fs);
            auto temps = ex::tempsDeXarxa (mibase::lector::copsXarxa (act));
            const double dur = (double) x.size() / fs;
            for (auto& v : temps)
            {
                std::vector<double> d;
                for (double t : v) if (t - 1.0 >= -0.02 && t - 1.0 < dur) d.push_back (std::max (0.0, t - 1.0));
                v = d;
            }
            auto c = ex::candidats (x.data(), x.size(), fs, temps);
            juce::MessageManager::callAsync ([sp, c = std::move (c), gen, quina]
            {
                if (sp != nullptr && sp->generacio == gen) sp->rebut (quina, c);
            });
        }).detach();
    }

    void rebut (int quina, const std::array<std::vector<ex::Candidat>, ex::numPeces>& c)
    {
        analitzant = false;
        int noves = 0, omplertes = 0;
        for (int p = 0; p < ex::numPeces; ++p)
        {
            auto& v = opcions[(size_t) p];
            const int abans = (int) v.size();
            for (auto& k : c[(size_t) p]) v.push_back ({ quina, k });
            if (! c[(size_t) p].empty())
            {
                ++noves;
                if (triat (p) == nullptr)   // les peces buides s'omplen amb el millor cop nou; les altres no canvien
                {
                    tria[(size_t) p] = abans;
                    files[(size_t) p].inclou.setToggleState (true, juce::dontSendNotification);
                    ++omplertes;
                }
            }
        }
        if (noves == 0) posaEstat ("No he trobat cap cop de bateria en aquest loop. És un loop de bateria sola?"_ca, true);
        else
        {
            int buides = 0;
            for (int p = 0; p < ex::numPeces; ++p) if (triat (p) == nullptr) ++buides;
            posaEstat ("He trobat "_ca + juce::String (noves) + (noves == 1 ? " peça" : " peces") + " (" + juce::String (omplertes)
                       + (omplertes == 1 ? " de nova). " : " de noves). ")
                       + (buides > 0 ? "Per omplir les buides, afegeix un altre loop o deixa-hi un so."_ca : "El kit és complet."_ca));
        }
        actualitzaBotons();
        repaint();
    }

    std::shared_ptr<bt::Mostra> so (int p) const
    {
        const auto* o = triat (p);
        const auto* fo = o != nullptr ? font (o->font) : nullptr;
        if (fo == nullptr) return nullptr;
        auto m = std::make_shared<bt::Mostra>();
        m->fs = fo->m->fs;
        ex::talla (fo->m->L, fo->m->R, o->c, fo->m->fs, m->L, m->R);
        return m->L.empty() ? nullptr : m;
    }

    void escoltaPeca (int p)
    {
        if (auto m = so (p)) finestra.escoltaSo (m);
    }

    void unAltre (int p)
    {
        const int n = (int) opcions[(size_t) p].size();
        if (n < 2) return;
        tria[(size_t) p] = (tria[(size_t) p] + 1) % n;
        if (const auto* o = triat (p); o != nullptr && ! fonts[(size_t) o->font].solt) vista = o->font;   // es veu on és
        files[(size_t) p].inclou.setToggleState (true, juce::dontSendNotification);
        actualitzaBotons();
        repaint();
        escoltaPeca (p);
    }

    /** Botó dret sobre una peça: escoltar, triar un so del disc, moure el so a una altra peça o treure'l. */
    void menuPeca (int p)
    {
        juce::PopupMenu m, mou;
        const bool hiHa = triat (p) != nullptr;
        m.addItem (1, "Escolta"_ca, hiHa);
        m.addItem (2, "Tria un so del disc per a aquesta peça..."_ca);
        for (int q = 0; q < ex::numPeces; ++q)
            if (q != p) mou.addItem (100 + q, juce::String::fromUTF8 (ex::nomPeca (q)));
        m.addSubMenu ("Mou aquest so a"_ca, mou, hiHa);
        m.addSeparator();
        m.addItem (3, "Treu aquest so"_ca, hiHa);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (zFiles[(size_t) p])),
                         [sp = juce::Component::SafePointer<Contingut> (this), p] (int r)
        {
            if (sp == nullptr) return;
            if (r == 1) sp->escoltaPeca (p);
            else if (r == 2) sp->obreDelDisc (p);
            else if (r == 3) sp->treu (p, -1);
            else if (r >= 100) sp->treu (p, r - 100);
        });
    }

    /** Treu el so triat d'una peça; si «a» >= 0, el passa a aquella peça (i hi queda triat). */
    void treu (int p, int a)
    {
        auto& v = opcions[(size_t) p];
        const int i = tria[(size_t) p];
        if (i < 0 || i >= (int) v.size()) return;
        const auto o = v[(size_t) i];
        if (editant == p) tancaEditor();
        v.erase (v.begin() + i);
        tria[(size_t) p] = v.empty() ? -1 : std::min (i, (int) v.size() - 1);
        if (a >= 0 && a < ex::numPeces)
        {
            opcions[(size_t) a].push_back (o);
            tria[(size_t) a] = (int) opcions[(size_t) a].size() - 1;
            files[(size_t) a].inclou.setToggleState (true, juce::dontSendNotification);
            posaEstat ("El so ha passat de "_ca + juce::String::fromUTF8 (ex::nomPeca (p)) + " a " + juce::String::fromUTF8 (ex::nomPeca (a)) + ".");
        }
        actualitzaBotons();
        repaint();
    }

    void buidaTot()
    {
        if (editant >= 0) tancaEditor();
        ++generacio;
        analitzant = false;
        finestra.escoltaSo (nullptr);
        fonts.clear();
        vista = -1;
        for (auto& v : opcions) v.clear();
        tria.fill (-1);
        posaEstat ({});
        actualitzaBotons();
        repaint();
    }

    void desa()
    {
        if (analitzant) return;
        const auto nomKit = juce::File::createLegalFileName (nom.getText().trim());
        if (nomKit.isEmpty() || nomKit == juce::String (bt::kitIntern)) { posaEstat ("Posa un nom al kit"_ca, true); nom.grabKeyboardFocus(); return; }

        // Tots els sons amb el mateix guany: el pic més fort, a −1 dB (així es manté l'equilibri del loop)
        float pic = 0.0f;
        std::array<std::shared_ptr<bt::Mostra>, ex::numPeces> sons;
        for (int p = 0; p < ex::numPeces; ++p)
        {
            if (! files[(size_t) p].inclou.getToggleState()) continue;
            sons[(size_t) p] = so (p);
            if (auto& m = sons[(size_t) p])
            {
                for (float v : m->L) pic = std::max (pic, std::abs (v));
                for (float v : m->R) pic = std::max (pic, std::abs (v));
            }
        }
        if (pic <= 0.0f) { posaEstat ("No hi ha cap so marcat «Al kit»"_ca, true); return; }
        const float guany = 0.891f / pic;

        auto dir = kits::carpeta().getChildFile (nomKit);
        for (int i = 2; dir.exists(); ++i) dir = kits::carpeta().getChildFile (nomKit + " " + juce::String (i));
        if (! dir.createDirectory()) { posaEstat ("No s'ha pogut crear la carpeta del kit"_ca, true); return; }

        bt::Kit kit;
        kit.nom = dir.getFileName().toStdString();
        kit.carpeta = dir.getFullPathName().toStdString();
        for (int p = 0; p < ex::numPeces; ++p)
        {
            auto& m = sons[(size_t) p];
            if (m == nullptr) continue;
            const bool estereo = ! m->R.empty();
            juce::AudioBuffer<float> b (estereo ? 2 : 1, (int) m->L.size());
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                b.setSample (0, i, m->L[(size_t) i] * guany);
                if (estereo) b.setSample (1, i, m->R[(size_t) i] * guany);
            }
            const juce::String fitxer = juce::String::fromUTF8 (ex::nomPeca (p)) + ".wav";
            std::unique_ptr<juce::OutputStream> os = dir.getChildFile (fitxer).createOutputStream();
            juce::WavAudioFormat wav;
            auto w = os != nullptr ? wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (m->fs)
                                                                 .withNumChannels (b.getNumChannels()).withBitsPerSample (24))
                                   : nullptr;
            if (w == nullptr || ! w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples())) continue;
            w.reset();
            const auto* o = triat (p);
            const auto* fo = o != nullptr ? font (o->font) : nullptr;
            kit.sons.push_back ({ fitxer.toStdString(), ex::nomPeca (p), ex::tipusPeca (p), fo != nullptr ? fo->nom.toStdString() : std::string() });
        }
        if (kit.sons.empty() || ! bt::desaKit (kit))
        {
            dir.deleteRecursively();
            posaEstat ("No s'ha pogut desar el kit"_ca, true);
            return;
        }
        posaEstat ("Kit «"_ca + dir.getFileName() + "» desat amb " + juce::String ((int) kit.sons.size())
                   + " sons. El trobaràs a la llista de kits del Drumpad."_ca);
    }
};

//==============================================================================
// ---- 1.110.3: deixar al lloc bo encara que el clic arribi a l'estudi ------------------------------------------------
namespace
{
    juce::Component::SafePointer<FinestraExtractor>& extractorObert() { static juce::Component::SafePointer<FinestraExtractor> f; return f; }
}

namespace extractor
{
    std::vector<juce::Component::SafePointer<juce::DocumentWindow>>& altresDestins() { static std::vector<juce::Component::SafePointer<juce::DocumentWindow>> v; return v; }
    void registraDesti (juce::DocumentWindow& w) { altresDestins().push_back (&w); }

    namespace
    {
        /** Si el punt és damunt de la finestra «f» (oberta i visible de debò), s'hi deixa allà i torna true. */
        bool provaFinestra (juce::DocumentWindow* f, const juce::DragAndDropTarget::SourceDetails& d, juce::Point<int> pantalla)
        {
            if (f == nullptr || ! f->isShowing() || f->isMinimised()) return false;
            if (! f->getScreenBounds().contains (pantalla)) return false;
            // 1.112: només si de debò es veu la finestra en aquell punt (si està tapada per Mibase, el que es deixa va a l'estudi)
            if (! finestraVisibleA (*f, pantalla)) return false;
            auto* contingut = f->getContentComponent();
            auto* c = dynamic_cast<juce::DragAndDropTarget*> (contingut);
            if (c == nullptr) return true;   // és damunt de la finestra: a l'estudi no s'hi deixa res
            auto d2 = d;
            d2.localPosition = contingut->getLocalPoint (nullptr, pantalla);
            if (c->isInterestedInDragSource (d2)) c->itemDropped (d2);
            f->toFront (false);
            return true;
        }
    }

    bool deixaSiEsSobre (const juce::DragAndDropTarget::SourceDetails& d, juce::Component& on)
    {
        const auto pantalla = on.localPointToGlobal (d.localPosition);
        if (provaFinestra (extractorObert().getComponent(), d, pantalla)) return true;
        auto& v = altresDestins();   // 1.113: també el Mode assaig
        v.erase (std::remove_if (v.begin(), v.end(), [] (const auto& x) { return x == nullptr; }), v.end());
        for (auto& w : v) if (provaFinestra (w.getComponent(), d, pantalla)) return true;
        return false;
    }
}

FinestraExtractor::FinestraExtractor (std::function<void()> enTancar,
                                      std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta,
                                      std::function<juce::File (int, int, const juce::File&)> trosDeClip)
    : juce::DocumentWindow ("Drumkit Extractor", tema::fons, juce::DocumentWindow::closeButton),
      tancar (std::move (enTancar)), escoltaSo (std::move (escolta))
{
    setUsingNativeTitleBar (true);
    setContentOwned (new Contingut (*this, std::move (trosDeClip)), true);
    setResizable (true, false);
    setResizeLimits (900, 640, 2000, 1300);
    centreWithSize (1040, 740);
    setVisible (true);
    quedaSobreMibase (*this);   // 1.110.1: no se'n va darrere en clicar el taulell (com els efectes i els kits)
    extractorObert() = this;    // 1.110.3
    principal = finestraMibase().getComponent();
    if (principal != nullptr && principal != this) principal->addComponentListener (this);
}

void FinestraExtractor::componentBroughtToFront (juce::Component& c)
{
    if (&c != principal.getComponent()) return;
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<FinestraExtractor> (this)]
    {
        if (sp != nullptr && sp->isShowing()) sp->toFront (false);   // false: no li pren el teclat a l'estudi
    });
}

FinestraExtractor::~FinestraExtractor()
{
    if (principal != nullptr) principal->removeComponentListener (this);
    if (escoltaSo) escoltaSo (nullptr);
}

void FinestraExtractor::closeButtonPressed()
{
    juce::MessageManager::callAsync ([t = tancar] { t(); });
}
