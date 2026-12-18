#include "FinestraOneKnob.h"

#include "Controls.h"
#include "DialegText.h"
#include "Dibuix.h"
#include "EscGlobal.h"
#include "NavegadorPresets.h"
#include "Pom.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"
#include <array>
#include <map>

using namespace mibase::oneknob;

namespace
{
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String coma (double x, int d) { return juce::String (x, d).replaceCharacter ('.', ','); }

    /** El color de cada OneKnob (la mateixa finestra, un color propi). */
    juce::Colour colorDe (int t)
    {
        static const juce::uint32 c[] = { 0xffff8a2a, 0xff6fa8ff, 0xff59d0d6, 0xffb18cff, 0xfff5c445, 0xffffe07a, 0xffff5a4e, 0xff7fd67a };
        return juce::Colour (c[juce::jlimit (0, numTipus - 1, t)]);
    }

    // Presets propis i favorits: Documents\Mibase\OneKnobs\<NOM>\presets.json
    juce::File fitxerBiblioteca (int t)
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mibase").getChildFile ("OneKnobs")
            .getChildFile (nomCurt (t)).getChildFile ("presets.json");
    }
    BibliotecaPresets& biblioteca (int t)
    {
        static std::array<BibliotecaPresets, numTipus> b { BibliotecaPresets (0), BibliotecaPresets (1), BibliotecaPresets (2), BibliotecaPresets (3),
                                                           BibliotecaPresets (4), BibliotecaPresets (5), BibliotecaPresets (6), BibliotecaPresets (7) };
        static std::array<bool, numTipus> carregada {};
        t = juce::jlimit (0, numTipus - 1, t);
        if (! carregada[(size_t) t]) { carregada[(size_t) t] = true; b[(size_t) t].carrega (dibuix::cami (fitxerBiblioteca (t))); }
        return b[(size_t) t];
    }
    void desaBiblioteca (int t) { biblioteca (t).desa (dibuix::cami (fitxerBiblioteca (t))); }
    std::map<const void*, juce::String>& nomsPreset() { static std::map<const void*, juce::String> m; return m; }

    //==================================================================================================================
    /** El pom gran: arrossega amunt/avall (Maj = fi), roda, doble clic = el valor del preset. */
    class PomGran : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PomGran (std::shared_ptr<OneKnob> e) : ok (std::move (e)), col (colorDe (ok->tipus()))
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            setTooltip (u8 (params (ok->tipus())[Knob].ajuda) + "\n"_ca
                        + "Arrossega amunt o avall (Maj = fi), fes servir la roda, o doble clic per tornar al valor del preset."_ca);
        }
        std::function<void()> onCanvi, onReinicia;
        float fase = 0.0f;

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 22.0f;
            const auto c = b.getCentre();
            const float v = ok->valor (Knob);
            const bool on = ok->mesures().on.load() > 0.5f;
            const float act = juce::jlimit (0.0f, 1.0f, ok->mesures().activitat.load());
            const float a0 = juce::MathConstants<float>::pi * -0.75f, a1 = juce::MathConstants<float>::pi * 0.75f;
            auto angle = [&] (float pc) { return a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, pc / 100.0f); };
            const auto colA = on ? col : tema::suau;

            // halo: segons el que fa l'efecte ara
            if (on && v > 0.5f)
            {
                const float resp = 0.8f + 0.2f * std::sin (fase);
                const float al = (0.08f + 0.32f * act) * resp;
                g.setGradientFill (juce::ColourGradient (col.withAlpha (al), c.x, c.y, col.withAlpha (0.0f), c.x + R * 1.2f, c.y, true));
                g.fillEllipse (juce::Rectangle<float> (R * 2.4f, R * 2.4f).withCentre (c));
            }
            // l'escala: marques cada 5 % i números cada 10 %
            for (int k = 0; k <= 20; ++k)
            {
                const float a = angle ((float) k * 5.0f);
                const bool gran = k % 2 == 0;
                const auto p1 = c.getPointOnCircumference (R + 4.0f, a), p2 = c.getPointOnCircumference (R + (gran ? 11.0f : 7.0f), a);
                g.setColour ((float) k * 5.0f <= v + 0.01f && on ? colA.withAlpha (0.9f) : tema::linia2);
                g.drawLine ({ p1, p2 }, gran ? 1.6f : 1.0f);
                if (gran && (k % 4 == 0 || k == 10))
                {
                    const auto pt = c.getPointOnCircumference (R + 20.0f, a);
                    g.setColour (tema::suau);
                    g.setFont (dibuix::lletra (10.0f, true));
                    g.drawText (juce::String (k * 5), juce::Rectangle<float> (28.0f, 12.0f).withCentre (pt), juce::Justification::centred);
                }
            }
            // la pista i l'arc de valor
            const float gruix = R * 0.10f, rA = R - gruix * 0.5f;
            juce::Path pista;
            pista.addCentredArc (c.x, c.y, rA, rA, 0.0f, a0, a1, true);
            g.setColour (juce::Colour (0xff101014));
            g.strokePath (pista, juce::PathStrokeType (gruix, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const bool dj = ok->tipus() == Filter && (int) ok->valor (numComuns) == 2;
            const float inici = dj ? 50.0f : 0.0f;
            if (std::abs (v - inici) > 0.3f)
            {
                juce::Path arc;
                arc.addCentredArc (c.x, c.y, rA, rA, 0.0f, angle (juce::jmin (inici, v)), angle (juce::jmax (inici, v)), true);
                g.setColour (colA.withAlpha (on ? 0.95f : 0.5f));
                g.strokePath (arc, juce::PathStrokeType (gruix * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
            }
            // PUMP: on és el cicle (un punt que gira per dins de l'anell)
            if (ok->tipus() == Pump && on)
            {
                const float ang = ok->mesures().fase.load() * juce::MathConstants<float>::twoPi;
                const auto p = c.getPointOnCircumference (R * 0.86f, ang);
                g.setColour (col.withAlpha (0.35f + 0.65f * act));
                g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (p));
            }
            // el cos del pom
            const float rc = R * 0.72f;
            const auto cos = juce::Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (cos.translated (0.0f, rc * 0.06f).expanded (2.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3c46), c.x - rc * 0.5f, c.y - rc * 0.7f, juce::Colour (0xff131317), c.x + rc * 0.4f, c.y + rc, true));
            g.fillEllipse (cos);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            for (int k = 0; k < 60; ++k)
            {
                const float a = (float) k / 60.0f * juce::MathConstants<float>::twoPi;
                g.drawLine ({ c.getPointOnCircumference (rc * 0.9f, a), c.getPointOnCircumference (rc * 0.99f, a) }, 1.0f);
            }
            g.setColour (colA.withAlpha (0.25f + 0.5f * (v / 100.0f)));
            g.drawEllipse (cos.reduced (1.0f), 1.5f);
            {
                const float a = angle (v);
                g.setColour (tema::text);
                g.drawLine ({ c.getPointOnCircumference (rc * 0.6f, a), c.getPointOnCircumference (rc * 0.9f, a) }, 3.0f);
            }
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (rc * 0.40f, true));
            g.drawText (juce::String (juce::roundToInt (v)) + "%", cos.withSizeKeepingCentre (rc * 1.6f, rc * 0.5f).translated (0.0f, -rc * 0.02f),
                        juce::Justification::centred);
            g.setColour (on ? colA : tema::suau);
            g.setFont (dibuix::lletra (juce::jmax (10.0f, rc * 0.13f), true));
            g.drawText (on ? u8 (etiquetaPom (ok->tipus())) : juce::String ("OFF"), cos.withSizeKeepingCentre (rc * 1.6f, rc * 0.2f).translated (0.0f, -rc * 0.42f),
                        juce::Justification::centred);
        }
        void mouseDown (const juce::MouseEvent&) override { inici = ok->valor (Knob); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const float sens = e.mods.isShiftDown() ? 0.08f : 0.4f;
            posa (inici - (float) e.getDistanceFromDragStartY() * sens);
        }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (onReinicia) onReinicia(); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            posa (ok->valor (Knob) + (w.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.2f : 2.0f));
        }
    private:
        void posa (float v)
        {
            ok->posa (Knob, juce::jlimit (0.0f, 100.0f, v));
            if (onCanvi) onCanvi();
            repaint();
        }
        std::shared_ptr<OneKnob> ok;
        juce::Colour col;
        float inici = 0.0f;
    };

    //==================================================================================================================
    /** Un selector de paràmetre: totes les opcions a la vista, clic per triar. */
    class Selector : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Selector (std::shared_ptr<OneKnob> e, int p) : ok (std::move (e)), par (p), col (colorDe (ok->tipus()))
        {
            setTooltip (u8 (params (ok->tipus())[(size_t) p].ajuda));
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        std::function<void()> onCanvi;
        void paint (juce::Graphics& g) override
        {
            const auto& inf = params (ok->tipus())[(size_t) par];
            auto r = getLocalBounds().toFloat();
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawText (dibuix::majuscules (u8 (inf.nom)), r.removeFromLeft (96.0f), juce::Justification::centredLeft);
            const int n = (int) inf.opcions.size(), tria = (int) std::lround (ok->valor (par));
            const float w = r.getWidth() / (float) juce::jmax (1, n);
            for (int i = 0; i < n; ++i)
            {
                auto c = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f, 3.0f);
                const bool sel = i == tria;
                g.setColour (sel ? col.withAlpha (0.22f) : tema::superficie);
                g.fillRoundedRectangle (c, 4.0f);
                g.setColour (sel ? col : tema::linia);
                g.drawRoundedRectangle (c, 4.0f, sel ? 1.5f : 1.0f);
                g.setColour (sel ? tema::text : tema::textMig);
                g.setFont (dibuix::lletra (11.5f, sel));
                g.drawFittedText (u8 (inf.opcions[(size_t) i]), c.toNearestInt().reduced (3, 0), juce::Justification::centred, 1);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto& inf = params (ok->tipus())[(size_t) par];
            auto r = getLocalBounds().toFloat();
            r.removeFromLeft (96.0f);
            if (! r.contains (e.position)) return;
            const int n = (int) inf.opcions.size();
            const int i = juce::jlimit (0, n - 1, (int) ((e.position.x - r.getX()) / (r.getWidth() / (float) n)));
            ok->posa (par, (float) i);
            if (onCanvi) onCanvi();
            repaint();
        }
    private:
        std::shared_ptr<OneKnob> ok;
        int par;
        juce::Colour col;
    };

    //==================================================================================================================
    /** Vúmetre vertical (pic i, si n'hi ha, RMS), amb l'escala en dB. */
    class Vumetre : public juce::Component
    {
    public:
        Vumetre (juce::String nom, juce::Colour c) : etiqueta (std::move (nom)), col (c) {}
        float pic = 0.0f, rms = -1.0f;   // lineals (rms < 0: no en mostra)
        float picRetingut = 0.0f;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.0f, true));
            g.drawText (etiqueta, r.removeFromTop (14.0f), juce::Justification::centred);
            auto txt = r.removeFromBottom (16.0f);
            auto barra = r.withSizeKeepingCentre (14.0f, r.getHeight()).reduced (0.0f, 2.0f);
            g.setColour (juce::Colour (0xff0d0d10));
            g.fillRoundedRectangle (barra, 3.0f);
            auto y = [&] (float lin)
            {
                const float d = juce::jlimit (-48.0f, 3.0f, 20.0f * std::log10 (juce::jmax (lin, 1e-6f)));
                return barra.getBottom() - (d + 48.0f) / 51.0f * barra.getHeight();
            };
            const float yp = y (pic);
            const float y0 = y (1.0f), y6 = y (0.5f);
            g.setColour (col.withAlpha (0.85f));
            g.fillRect (barra.withTop (juce::jmax (yp, y6)).reduced (2.0f, 0.0f));
            if (yp < y6) { g.setColour (tema::guitarra); g.fillRect (juce::Rectangle<float> (barra.getX() + 2.0f, juce::jmax (yp, y0), barra.getWidth() - 4.0f, y6 - juce::jmax (yp, y0))); }
            if (yp < y0) { g.setColour (tema::error); g.fillRect (juce::Rectangle<float> (barra.getX() + 2.0f, yp, barra.getWidth() - 4.0f, y0 - yp)); }
            if (rms >= 0.0f) { g.setColour (tema::text); g.fillRect (juce::Rectangle<float> (barra.getX() - 3.0f, y (rms) - 1.0f, barra.getWidth() + 6.0f, 2.0f)); }
            g.setColour (tema::linia2);
            g.setFont (dibuix::lletra (9.0f));
            for (int d : { 0, -6, -12, -24, -36 })
            {
                const float yy = y (std::pow (10.0f, (float) d / 20.0f));
                g.drawHorizontalLine ((int) yy, barra.getRight() + 2.0f, barra.getRight() + 6.0f);
                g.drawText (juce::String (d), juce::Rectangle<float> (barra.getRight() + 7.0f, yy - 6.0f, 24.0f, 12.0f), juce::Justification::centredLeft);
            }
            g.setColour (tema::textMig);
            g.setFont (dibuix::lletra (10.0f, true));
            const float d = 20.0f * std::log10 (juce::jmax (picRetingut, 1e-6f));
            g.drawText (d < -90.0f ? juce::String ("-inf") : coma (d, 1), txt, juce::Justification::centred);
        }
    private:
        juce::String etiqueta;
        juce::Colour col;
    };

    /** La reducció de guany (dB), de dalt a baix. */
    class BarraReduccio : public juce::Component
    {
    public:
        explicit BarraReduccio (juce::String nom) : etiqueta (std::move (nom)) {}
        float db = 0.0f, retingut = 0.0f;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (10.0f, true));
            g.drawText (etiqueta, r.removeFromTop (14.0f), juce::Justification::centred);
            auto txt = r.removeFromBottom (16.0f);
            auto barra = r.withSizeKeepingCentre (14.0f, r.getHeight()).reduced (0.0f, 2.0f);
            g.setColour (juce::Colour (0xff0d0d10));
            g.fillRoundedRectangle (barra, 3.0f);
            const float h = juce::jlimit (0.0f, 1.0f, db / 24.0f) * barra.getHeight();
            g.setColour (tema::guitarra.withAlpha (0.9f));
            g.fillRect (barra.withHeight (h).reduced (2.0f, 0.0f));
            g.setColour (tema::linia2);
            g.setFont (dibuix::lletra (9.0f));
            for (int d : { 3, 6, 12, 18, 24 })
            {
                const float yy = barra.getY() + (float) d / 24.0f * barra.getHeight();
                g.drawHorizontalLine ((int) yy, barra.getRight() + 2.0f, barra.getRight() + 6.0f);
                g.drawText ("-" + juce::String (d), juce::Rectangle<float> (barra.getRight() + 7.0f, yy - 6.0f, 26.0f, 12.0f), juce::Justification::centredLeft);
            }
            g.setColour (tema::textMig);
            g.setFont (dibuix::lletra (10.0f, true));
            g.drawText ("-" + coma (retingut, 1), txt, juce::Justification::centred);
        }
    private:
        juce::String etiqueta;
    };

    //==================================================================================================================
    class PanellOneKnob : public juce::Component, private juce::Timer, public OrigenPresets
    {
    public:
        explicit PanellOneKnob (std::shared_ptr<OneKnob> e)
            : ok (std::move (e)), t (ok->tipus()), col (colorDe (t)), dial (ok),
              vIn ("IN", tema::suau), vOut ("OUT", colorDe (t)), gr (t == Filter ? "PROT." : (t == Bright ? "DE-S" : "GR"))
        {
            for (auto* x : { &btAnt, &btSeg, &btPreset, &btDesa, &btOn }) addAndMakeVisible (x);
            addAndMakeVisible (btFav);
            btAnt.setTooltip ("Preset anterior"_ca);
            btSeg.setTooltip ("Preset següent"_ca);
            btPreset.setTooltip ("Clica per veure tots els presets"_ca);
            btFav.setTooltip ("Preferit"_ca);
            btDesa.setTooltip ("Desa els ajustos com un preset teu"_ca);
            btOn.setTooltip ("ON/OFF: apaga l'efecte per comparar, sense clics (a l'SPACE, la cua continua sonant). Es pot automatitzar."_ca);
            btOn.setLlum (col);
            btAnt.onClick = [this] { pas (-1); };
            btSeg.onClick = [this] { pas (1); };
            btPreset.onClick = [this] { obreNavegador(); };
            btFav.onClick = [this] { commutaFavoritActual(); };
            btDesa.onClick = [this] { desaPreset(); };
            btOn.onClick = [this] { ok->posa (On, ok->valor (On) > 0.5f ? 0.0f : 1.0f); refresca(); };
            addAndMakeVisible (dial);
            dial.onCanvi = [this] { repaint(); };
            dial.onReinicia = [this]
            {
                float v = params (t)[Knob].def;
                if (const auto* p = presetPerNom (nomsPreset()[ok.get()].toStdString()))
                {
                    OneKnob x (t);
                    x.posaEstat (p->estat);
                    v = x.valor (Knob);
                }
                ok->posa (Knob, v);
                refresca();
            };
            addAndMakeVisible (vIn);
            addAndMakeVisible (vOut);
            ambReduccio = t == Compress || t == Loud || t == Fat || t == Bright || t == Filter;
            if (ambReduccio) addAndMakeVisible (gr);
            const auto& ps = params (t);
            for (int p = numComuns; p < (int) ps.size(); ++p)
            {
                if (! ps[(size_t) p].opcions.empty())
                {
                    auto s = std::make_unique<Selector> (ok, p);
                    s->onCanvi = [this] { refresca(); };
                    addAndMakeVisible (*s);
                    selectors.push_back (std::move (s));
                }
                else afegeixPom (p);
            }
            if (teMix (t)) afegeixPom (Mix);
            if (teSortida (t)) afegeixPom (Sortida);
            setSize (860, 600);
            refresca();
            startTimerHz (30);
        }
        ~PanellOneKnob() override { stopTimer(); }

        void refresca()
        {
            const auto nom = nomsPreset()[ok.get()];
            btPreset.setButtonText (nom.isEmpty() ? "(sense preset)"_ca : nom);
            btFav.setToggleState (esFavorit (nom), juce::dontSendNotification);
            const bool on = ok->valor (On) > 0.5f;
            btOn.setButtonText (on ? "ON" : "OFF");
            btOn.setToggleState (on, juce::dontSendNotification);
            for (auto& [p, pom] : poms) pom->setValor (ok->parametre (p), true);
            for (auto& s : selectors) s->repaint();
            dial.repaint();
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (tema::fons);
            auto cap = getLocalBounds().removeFromTop (60).toFloat();
            vintage::panell (g, cap);
            g.setColour (col);
            g.fillRect (cap.removeFromBottom (2.0f));
            auto tx = getLocalBounds().removeFromTop (60).reduced (16, 8).removeFromLeft (260).toFloat();
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText ("MiB  ·  ONEKNOBS"_ca, tx.removeFromTop (14.0f), juce::Justification::centredLeft);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (22.0f, true));
            g.drawText (u8 (nomCurt (t)), tx.removeFromTop (24.0f), juce::Justification::centredLeft);
            g.setColour (col);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText (dibuix::majuscules (u8 (subtitol (t))), tx, juce::Justification::centredLeft);
            // el que fa ara el pom
            g.setColour (tema::textMig);
            g.setFont (dibuix::lletra (12.5f));
            g.drawFittedText (u8 (resum), zonaResum, juce::Justification::centred, 2);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawFittedText (u8 (descripcio (t)), zonaDesc, juce::Justification::centred, 1);
            g.setColour (tema::linia);
            g.drawHorizontalLine (zonaBaix.getY() - 6, 16.0f, (float) getWidth() - 16.0f);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto cap = r.removeFromTop (60).reduced (12, 14);
            btOn.setBounds (cap.removeFromRight (76));
            cap.removeFromRight (16);
            btDesa.setBounds (cap.removeFromRight (78));
            cap.removeFromRight (6);
            btFav.setBounds (cap.removeFromRight (26));
            cap.removeFromRight (4);
            btSeg.setBounds (cap.removeFromRight (30));
            btPreset.setBounds (cap.removeFromRight (juce::jlimit (120, 220, cap.getWidth() - 300)));
            btAnt.setBounds (cap.removeFromRight (30));

            const int files = (int) selectors.size();
            const int altBaix = juce::jmax (110, files * 34 + 16);
            zonaBaix = r.removeFromBottom (altBaix).reduced (16, 8);
            auto pomsZ = zonaBaix.removeFromRight (juce::jmax (80, (int) poms.size() * 84));
            for (auto& [p, pom] : poms) pom->setBounds (pomsZ.removeFromLeft (84).withSizeKeepingCentre (80, juce::jmin (100, pomsZ.getHeight())));
            auto sz = zonaBaix.reduced (0, juce::jmax (0, (zonaBaix.getHeight() - files * 34) / 2));
            for (auto& s : selectors) s->setBounds (sz.removeFromTop (34).withTrimmedRight (16));

            auto cos = r.reduced (16, 6);
            zonaDesc = cos.removeFromBottom (18);
            zonaResum = cos.removeFromBottom (36);
            vIn.setBounds (cos.removeFromLeft (58));
            auto dreta = cos.removeFromRight (ambReduccio ? 124 : 62);
            vOut.setBounds (dreta.removeFromLeft (58));
            if (ambReduccio) gr.setBounds (dreta.withTrimmedLeft (4));
            dial.setBounds (cos);
        }

    private:
        void afegeixPom (int p)
        {
            auto pom = std::make_unique<Pom> (u8 (params (t)[(size_t) p].nom), 0.0, 1.0, (double) ok->normal (p, params (t)[(size_t) p].def),
                                              p == Sortida || std::string (params (t)[(size_t) p].clau) == "color",
                                              [this, p] (double v) { return u8 (ok->textParametre (p, (float) v)); });
            pom->setTooltip (u8 (params (t)[(size_t) p].ajuda));
            pom->onCanvi = [this, p] (double v) { ok->posaParametre (p, (float) v); };
            pom->onReinicia = [this, p] { ok->posa (p, params (t)[(size_t) p].def); refresca(); };
            addAndMakeVisible (*pom);
            poms.push_back ({ p, std::move (pom) });
        }

        void timerCallback() override
        {
            auto& m = ok->mesures();
            dial.fase += 0.12f;
            vIn.pic = m.entrada.load();
            vOut.pic = m.sortida.load();
            vOut.rms = t == Loud ? m.rmsSortida.load() : -1.0f;
            // els números: el pic retingut ~1,5 s
            if (++comptador % 45 == 0) { vIn.picRetingut = vOut.picRetingut = 0.0f; gr.retingut = 0.0f; }
            vIn.picRetingut = juce::jmax (vIn.picRetingut, vIn.pic);
            vOut.picRetingut = juce::jmax (vOut.picRetingut, vOut.pic);
            gr.db = m.reduccio.load();
            gr.retingut = juce::jmax (gr.retingut, gr.db);
            vIn.repaint(); vOut.repaint(); gr.repaint();
            dial.repaint();
            // si l'automatització o un preset mou els valors, la finestra els segueix
            std::string vist;
            for (int p = 0; p < ok->numParametres(); ++p) vist += std::to_string (ok->valor (p)) + ";";
            if (vist != vistAnt) { vistAnt = vist; refresca(); }
            const auto rs = ok->resumViu();
            if (rs != resum) { resum = rs; repaint (zonaResum); }
        }

        // ---- presets (OrigenPresets), com al BUMP ----
        const Preset* presetPerNom (const std::string& nom)
        {
            if (nom.empty()) return nullptr;
            if (const auto* p = biblioteca (t).busca (nom)) return p;
            for (const auto& p : presetsFabrica (t)) if (p.nom == nom) return &p;
            return nullptr;
        }
        std::vector<const Preset*> totsPresets()
        {
            std::vector<const Preset*> v;
            for (auto& p : biblioteca (t).usuari) v.push_back (&p);
            for (auto& p : presetsFabrica (t)) v.push_back (&p);
            return v;
        }
        bool esFavorit (const juce::String& nom)
        {
            const auto n = nom.toStdString();
            return biblioteca (t).esFavorit (biblioteca (t).busca (n) != nullptr ? BibliotecaPresets::clauUsuari (n) : BibliotecaPresets::clauFabrica (n));
        }
        void commutaFavoritActual()
        {
            const auto nom = nomsPreset()[ok.get()].toStdString();
            if (nom.empty()) { btFav.setToggleState (false, juce::dontSendNotification); return; }
            biblioteca (t).commutaFavorit (biblioteca (t).busca (nom) != nullptr ? BibliotecaPresets::clauUsuari (nom) : BibliotecaPresets::clauFabrica (nom));
            desaBiblioteca (t);
            refresca();
        }
        void aplicaPreset (const Preset& p)
        {
            const float on = ok->valor (On);
            ok->posaEstat (p.estat);
            ok->posa (On, on);   // el preset no encén ni apaga l'efecte
            nomsPreset()[ok.get()] = u8 (p.nom);
            refresca();
        }
        void pas (int d)
        {
            const auto v = totsPresets();
            if (v.empty()) return;
            const auto nom = nomsPreset()[ok.get()].toStdString();
            int i = -1;
            for (int k = 0; k < (int) v.size(); ++k) if (v[(size_t) k]->nom == nom) i = k;
            i = i < 0 ? (d > 0 ? 0 : (int) v.size() - 1) : (i + d + (int) v.size()) % (int) v.size();
            aplicaPreset (*v[(size_t) i]);
        }
        void desaPreset()
        {
            const auto actual = nomsPreset()[ok.get()];
            const bool meu = biblioteca (t).busca (actual.toStdString()) != nullptr;
            const auto proposta = meu ? actual : u8 (biblioteca (t).nomLliure ((actual.isEmpty() ? u8 (nomCurt (t)) : actual + " (meu)"_ca).toStdString()));
            dialeg = std::make_unique<DialegText> ("Desa el preset"_ca, "Nom del preset (si ja en tens un amb aquest nom, se substitueix)."_ca, "Desa"_ca,
                [] (const juce::String& x) { return x.trim().isEmpty() ? "Escriu un nom."_ca : juce::String(); },
                [this] (const juce::String& x)
                {
                    const auto nom = x.trim().toStdString();
                    const auto* ja = biblioteca (t).busca (nom);
                    biblioteca (t).desaPreset ({ nom, ja != nullptr ? ja->categoria : std::string ("Meus"), "", ok->estat() });
                    desaBiblioteca (t);
                    nomsPreset()[ok.get()] = u8 (nom);
                    refresca();
                }, proposta);
            DialegText::mostra (*this, dialeg);
        }
        void obreNavegador()
        {
            navegador = std::make_unique<NavegadorPresetsComu> (*this);
            addAndMakeVisible (*navegador);
            navegador->setBounds (getLocalBounds());
            navegador->grabKeyboardFocus();
        }
        juce::StringArray categoriesFabrica() override
        {
            juce::StringArray a;
            for (auto& p : presetsFabrica (t)) a.addIfNotAlreadyThere (u8 (p.categoria));
            return a;
        }
        juce::StringArray carpetesUsuari() override { juce::StringArray a; for (auto& c : biblioteca (t).carpetes()) a.add (u8 (c)); return a; }
        std::vector<EntradaPreset> entrades() override
        {
            std::vector<EntradaPreset> v;
            const auto tots = totsPresets();
            const int nu = (int) biblioteca (t).usuari.size();
            for (int i = 0; i < (int) tots.size(); ++i)
            {
                const auto& p = *tots[(size_t) i];
                OneKnob x (t);
                x.posaEstat (p.estat);
                const bool usuari = i < nu;
                v.push_back ({ u8 (p.nom), u8 (p.categoria), u8 (p.descripcio), juce::String (juce::roundToInt (x.valor (Knob))) + " %", usuari,
                               biblioteca (t).esFavorit (usuari ? BibliotecaPresets::clauUsuari (p.nom) : BibliotecaPresets::clauFabrica (p.nom)), i });
            }
            return v;
        }
        juce::String presetActual() override { return nomsPreset()[ok.get()]; }
        void aplica (const EntradaPreset& e) override
        {
            const auto tots = totsPresets();
            if (e.index >= 0 && e.index < (int) tots.size()) aplicaPreset (*tots[(size_t) e.index]);
        }
        void commutaFavorit (const EntradaPreset& e) override
        {
            const auto n = e.nom.toStdString();
            biblioteca (t).commutaFavorit (e.usuari ? BibliotecaPresets::clauUsuari (n) : BibliotecaPresets::clauFabrica (n));
            desaBiblioteca (t);
            refresca();
        }
        bool existeixMeu (const juce::String& nom) override { return biblioteca (t).busca (nom.toStdString()) != nullptr; }
        void reanomena (const juce::String& vell, const juce::String& nou) override
        {
            if (biblioteca (t).reanomena (vell.toStdString(), nou.toStdString()))
            {
                desaBiblioteca (t);
                if (nomsPreset()[ok.get()] == vell) nomsPreset()[ok.get()] = nou;
            }
            refresca();
        }
        void mou (const juce::String& nom, const juce::String& carpeta) override { biblioteca (t).mou (nom.toStdString(), carpeta.toStdString()); desaBiblioteca (t); }
        void esborra (const juce::String& nom) override { biblioteca (t).esborra (nom.toStdString()); desaBiblioteca (t); refresca(); }
        void tancaNavegador() override
        {
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellOneKnob> (this)] { if (sp != nullptr) { sp->navegador.reset(); sp->grabKeyboardFocus(); } });
        }

        std::shared_ptr<OneKnob> ok;
        const int t;
        const juce::Colour col;
        PomGran dial;
        Vumetre vIn, vOut;
        BarraReduccio gr;
        bool ambReduccio = false;
        std::vector<std::unique_ptr<Selector>> selectors;
        std::vector<std::pair<int, std::unique_ptr<Pom>>> poms;
        std::unique_ptr<NavegadorPresetsComu> navegador;
        std::unique_ptr<DialegText> dialeg;
        Boto btAnt { {}, dibuix::Icona::Rebobina, Boto::Estil::Subtil }, btSeg { {}, dibuix::Icona::Endavant, Boto::Estil::Subtil };
        Boto btPreset { "(sense preset)"_ca, std::nullopt, Boto::Estil::Secundari };
        BotoEstrella btFav;
        Boto btDesa { "Desa", dibuix::Icona::Disc, Boto::Estil::Secundari };
        Boto btOn { "ON", std::nullopt, Boto::Estil::Tecla };
        juce::Rectangle<int> zonaResum, zonaDesc, zonaBaix;
        std::string resum, vistAnt;
        int comptador = 0;
        juce::TooltipWindow tips { this, 500 };
    };

    class FinestraOneKnob : public juce::DocumentWindow
    {
    public:
        FinestraOneKnob (std::shared_ptr<OneKnob> e, const juce::String& titol, std::function<void()> enTancar)
            : juce::DocumentWindow (titol, tema::fons, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
              tancar (std::move (enTancar))
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new PanellOneKnob (std::move (e)), true);
            setResizable (true, true);
            setResizeLimits (720, 540, 1600, 1100);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { t(); }); }
        bool keyPressed (const juce::KeyPress& k) override { return cridaTeclaGlobal (k); }
    private:
        std::function<void()> tancar;
    };
}

std::unique_ptr<juce::DocumentWindow> creaFinestraOneKnob (std::shared_ptr<OneKnob> e, const juce::String& titol, std::function<void()> enTancar)
{
    return std::make_unique<FinestraOneKnob> (std::move (e), titol, std::move (enTancar));
}
