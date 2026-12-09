#include "FinestraBump.h"

#include "BarraBypass.h"
#include "Controls.h"
#include "DialegText.h"
#include "NavegadorPresets.h"
#include <map>
#include "Dibuix.h"
#include "EscGlobal.h"
#include "Pom.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"

using namespace mibase::bump;

namespace
{
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String coma (double x, int d) { return juce::String (x, d).replaceCharacter ('.', ','); }

    // Presets propis i favorits (Documents\Mibase\BUMP\presets.json)
    juce::File fitxerBiblioteca()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mibase").getChildFile ("BUMP").getChildFile ("presets.json");
    }
    BibliotecaPresets& biblioteca()
    {
        static BibliotecaPresets b;
        static bool carregada = false;
        if (! carregada) { carregada = true; b.carrega (dibuix::cami (fitxerBiblioteca())); }
        return b;
    }
    void desaBiblioteca() { biblioteca().desa (dibuix::cami (fitxerBiblioteca())); }
    std::map<const void*, juce::String>& nomsPreset() { static std::map<const void*, juce::String> m; return m; }

    juce::String textDb (float g)
    {
        if (g < 1e-4f) return "-inf";
        const float d = 20.0f * std::log10 (g);
        return (d > 0.05f ? "+" : "") + coma (d, std::abs (d) < 10.0f ? 1 : 0);
    }

    //==================================================================================================================
    /** L'editor de la corba: l'eix horitzontal és un cicle; el vertical, del volum mínim (a baix) al màxim (a dalt). */
    class EditorCorba : public juce::Component
    {
    public:
        explicit EditorCorba (Bump& b) : bp (b) { corba = bp.corba(); }
        std::function<void()> onAbansEdita;   // just abans d'un canvi (per desfer)

        void recarrega()
        {
            if (que != Res) return;
            corba = bp.corba();
            if (triat >= (int) corba.punts.size()) triat = -1;
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            auto tot = getLocalBounds().toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRoundedRectangle (tot, 6.0f);
            const auto r = zona();
            const float mxDb = bp.valor (Maxim), mnDb = bp.valor (Minim);

            // l'ona de l'entrada dins del cicle (darrere de tot)
            auto& m = bp.mesures();
            {
                const float w = r.getWidth() / (float) Mesures::numOna;
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                for (int i = 0; i < Mesures::numOna; ++i)
                {
                    const float a = juce::jlimit (0.0f, 1.0f, m.ona[(size_t) i].load());
                    if (a <= 0.001f) continue;
                    const float h = r.getHeight() * std::sqrt (a) * 0.95f;
                    g.fillRect (r.getX() + i * w, r.getBottom() - h, juce::jmax (1.0f, w - 0.5f), h);
                }
            }

            // graella: columnes del temps
            const auto gr = graella();
            g.setFont (dibuix::lletra (9.5f));
            for (int k = 0; k <= gr.menors; ++k)
            {
                const float x = r.getX() + r.getWidth() * (float) k / (float) gr.menors;
                const bool major = gr.cadaMajor > 0 && k % gr.cadaMajor == 0;
                g.setColour (juce::Colours::white.withAlpha (major ? 0.16f : 0.06f));
                g.drawVerticalLine ((int) std::round (x), r.getY(), r.getBottom());
                if (major && k < gr.menors && gr.etiquetes)
                {
                    g.setColour (tema::suau);
                    g.drawText (juce::String (k / gr.cadaMajor + 1), juce::Rectangle<float> (x + 3.0f, r.getBottom() + 3.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
                }
            }
            // files del volum: màxim, mínim i tres de mig (amb els dB)
            for (int k = 0; k <= 4; ++k)
            {
                const float v = (float) k / 4.0f, y = yDe (v);
                const bool vora = k == 0 || k == 4;
                g.setColour (vora ? tema::accent.withAlpha (0.35f) : juce::Colours::white.withAlpha (0.06f));
                g.drawHorizontalLine ((int) std::round (y), r.getX(), r.getRight());
                g.setColour (vora ? tema::textMig : tema::suau);
                g.setFont (dibuix::lletra (9.5f, vora));
                const auto t = k == 4 ? "MÀX "_ca : k == 0 ? "MÍN "_ca : juce::String();
                g.drawText (t + textDb (Bump::guanyDe (v, mxDb, mnDb)), juce::Rectangle<float> (2.0f, y - 7.0f, r.getX() - 6.0f, 14.0f), juce::Justification::centredRight);
            }

            // la corba
            juce::Path linia, ple;
            const int x0 = (int) r.getX(), x1 = (int) r.getRight();
            for (int x = x0; x <= x1; ++x)
            {
                const double f = (x - r.getX()) / r.getWidth();
                const float y = yDe ((float) corba.valor (juce::jmin (0.999999, f)));
                if (x == x0) { linia.startNewSubPath ((float) x, y); ple.startNewSubPath ((float) x, r.getBottom()); }
                else linia.lineTo ((float) x, y);
                ple.lineTo ((float) x, y);
            }
            ple.lineTo ((float) x1, r.getBottom());
            ple.closeSubPath();
            g.setGradientFill (juce::ColourGradient (tema::accent.withAlpha (0.32f), 0.0f, r.getY(), tema::accent.withAlpha (0.04f), 0.0f, r.getBottom(), false));
            g.fillPath (ple);
            g.setColour (tema::accent);
            g.strokePath (linia, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // l'indicador (on és el cicle ara)
            {
                const float f = m.fase.load(), fr = m.faseR.load();
                const bool lr = bp.valor (DesfaseLR) > 0.5f;
                auto capcal = [&] (float fa, juce::Colour c, const juce::String& et)
                {
                    const float x = r.getX() + r.getWidth() * fa;
                    g.setColour (c.withAlpha (0.8f));
                    g.fillRect (x - 0.75f, r.getY(), 1.5f, r.getHeight());
                    const float y = yDe ((float) corba.valor (fa));
                    g.setColour (c);
                    g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
                    if (et.isNotEmpty())
                    {
                        g.setFont (dibuix::lletra (9.5f, true));
                        g.drawText (et, juce::Rectangle<float> (x + 3.0f, r.getY() + 2.0f, 14.0f, 11.0f), juce::Justification::centredLeft);
                    }
                };
                if (lr) capcal (fr, tema::veu, "R");
                capcal (f, tema::text, lr ? "L" : juce::String());
            }

            // nanses del punt triat
            if (triat >= 0 && triat < (int) corba.punts.size())
            {
                const auto& p = corba.punts[(size_t) triat];
                const auto pc = puntPantalla (p.x, p.y);
                for (bool sortida : { false, true })
                {
                    const bool fantasma = esFantasma (triat, sortida);
                    const auto h = posNansa (triat, sortida);
                    g.setColour (tema::veu.withAlpha (fantasma ? 0.35f : 0.8f));
                    if (fantasma)
                    {
                        const float guions[] = { 3.0f, 3.0f };
                        g.drawDashedLine (juce::Line<float> (pc, h), guions, 2, 1.2f);
                    }
                    else g.drawLine (juce::Line<float> (pc, h), 1.4f);
                    auto q = juce::Rectangle<float> (9.0f, 9.0f).withCentre (h);
                    g.setColour (fantasma ? juce::Colour (0xff1b1b21) : tema::veu);
                    g.fillRect (q);
                    g.setColour (tema::veu);
                    g.drawRect (q, 1.2f);
                }
            }
            // punts
            for (int i = 0; i < (int) corba.punts.size(); ++i)
            {
                const auto& p = corba.punts[(size_t) i];
                const auto c = puntPantalla (p.x, p.y);
                const bool sel = i == triat;
                auto e = juce::Rectangle<float> (sel ? 13.0f : 11.0f, sel ? 13.0f : 11.0f).withCentre (c);
                g.setColour (sel ? tema::accent : juce::Colour (0xff1b1b21));
                g.fillEllipse (e);
                g.setColour (sel ? tema::text : tema::accent);
                g.drawEllipse (e, 1.6f);
            }
            // el valor del punt mentre s'arrossega
            if (que == Punt && triat >= 0 && triat < (int) corba.punts.size())
            {
                const auto& p = corba.punts[(size_t) triat];
                const auto c = puntPantalla (p.x, p.y);
                const auto t = textDb (Bump::guanyDe ((float) p.y, mxDb, mnDb)) + " dB  \xc2\xb7  "_ca + coma (p.x * 100.0, 0) + " %";
                auto q = juce::Rectangle<float> (110.0f, 18.0f).withCentre ({ c.x, c.y - 18.0f });
                q = q.constrainedWithin (r);
                g.setColour (juce::Colours::black.withAlpha (0.75f));
                g.fillRoundedRectangle (q, 4.0f);
                g.setColour (tema::text);
                g.setFont (dibuix::lletra (10.5f, true));
                g.drawText (t, q, juce::Justification::centred);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            que = Res;
            const auto pos = e.position;
            int qui = -1;
            Que tipus = Res;
            if (triat >= 0 && triat < (int) corba.punts.size())
                for (bool sortida : { true, false })
                    if (posNansa (triat, sortida).getDistanceFrom (pos) < 8.0f) { qui = triat; tipus = sortida ? NansaOut : NansaIn; break; }
            if (tipus == Res)
            {
                float millor = 10.0f;
                for (int i = 0; i < (int) corba.punts.size(); ++i)
                {
                    const float d = puntPantalla (corba.punts[(size_t) i].x, corba.punts[(size_t) i].y).getDistanceFrom (pos);
                    if (d < millor) { millor = d; qui = i; tipus = Punt; }
                }
            }
            if (e.mods.isPopupMenu())
            {
                if (tipus == Punt) { triat = qui; repaint(); menuPunt (qui); }
                else menuBuit (pos);
                return;
            }
            if (tipus == Res) { triat = -1; repaint(); return; }
            if (tipus == Punt) triat = qui;
            if (onAbansEdita) onAbansEdita();
            que = tipus;
            repaint();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (que == Res || triat < 0 || triat >= (int) corba.punts.size()) return;
            auto& v = corba.punts;
            const int n = (int) v.size();
            auto& p = v[(size_t) triat];
            const bool lliure = e.mods.isShiftDown();
            if (que == Punt)
            {
                double x = xValor (e.position.x), y = yValor (e.position.y);
                if (! lliure) x = enganxa (x);
                const double mn = triat > 0 ? v[(size_t) triat - 1].x : 0.0, mx = triat + 1 < n ? v[(size_t) triat + 1].x : 1.0;
                p.x = juce::jlimit (mn, mx, x);
                p.y = juce::jlimit (0.0, 1.0, y);
            }
            else
            {
                const bool sortida = que == NansaOut;
                const double dx = xValor (e.position.x) - p.x, dy = yValor (e.position.y) - p.y;
                if (sortida) { p.outX = juce::jmax (0.0, dx); p.outY = dy; }
                else { p.inX = juce::jmin (0.0, dx); p.inY = dy; }
                if (e.mods.isCommandDown())   // Ctrl: l'altra nansa fa de mirall (punt suau)
                {
                    if (sortida) { p.inX = -p.outX; p.inY = -p.outY; }
                    else { p.outX = -p.inX; p.outY = -p.inY; }
                }
            }
            aplica();
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            que = Res;
            repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < (int) corba.punts.size(); ++i)
                if (puntPantalla (corba.punts[(size_t) i].x, corba.punts[(size_t) i].y).getDistanceFrom (e.position) < 10.0f)
                {
                    esborra (i);
                    return;
                }
            afegeix (e.position, ! e.mods.isShiftDown());
        }

    private:
        enum Que { Res, Punt, NansaIn, NansaOut };
        struct Graella { int menors = 16, cadaMajor = 4; bool etiquetes = true; };

        juce::Rectangle<float> zona() const { return getLocalBounds().toFloat().withTrimmedLeft (64.0f).withTrimmedRight (12.0f).withTrimmedTop (12.0f).withTrimmedBottom (20.0f); }
        float yDe (float v) const { const auto r = zona(); return r.getBottom() - v * r.getHeight(); }
        juce::Point<float> puntPantalla (double x, double y) const { const auto r = zona(); return { r.getX() + (float) x * r.getWidth(), yDe ((float) y) }; }
        double xValor (float px) const { const auto r = zona(); return juce::jlimit (0.0, 1.0, (double) ((px - r.getX()) / r.getWidth())); }
        double yValor (float py) const { const auto r = zona(); return juce::jlimit (0.0, 1.0, (double) ((r.getBottom() - py) / r.getHeight())); }

        Graella graella() const
        {
            const double len = divisioEnNegres ((int) bp.valor (Div));
            Graella gr;
            if (len >= 4.0 - 1e-9) { gr.menors = (int) std::lround (len); gr.cadaMajor = 4; }                 // negres; cada compàs
            else if (len >= 1.0 - 1e-9 && std::abs (len * 4.0 - std::round (len * 4.0)) < 1e-6)
                { gr.menors = (int) std::lround (len * 4.0); gr.cadaMajor = 4; }                                // semicorxeres; cada negra
            else if (std::abs (len * 3.0 - std::round (len * 3.0)) < 1e-6 && len >= 1.0 / 3.0 - 1e-9)
                { gr.menors = (int) std::lround (len * 6.0); gr.cadaMajor = juce::jmax (1, gr.menors / 2); gr.etiquetes = false; }   // tresets
            else { gr.menors = 8; gr.cadaMajor = 4; gr.etiquetes = false; }                                     // cicles curts
            gr.menors = juce::jlimit (2, 64, gr.menors);
            return gr;
        }
        double enganxa (double x) const
        {
            const double pas = 1.0 / (graella().menors * 2);
            return juce::jlimit (0.0, 1.0, std::round (x / pas) * pas);
        }

        /** Un tram sense nansa es dibuixa amb una nansa «fantasma» (puntejada): si s'arrossega, es fa de veritat. */
        bool esFantasma (int i, bool sortida) const
        {
            const auto& p = corba.punts[(size_t) i];
            return sortida ? (std::abs (p.outX) < 1e-9 && std::abs (p.outY) < 1e-9) : (std::abs (p.inX) < 1e-9 && std::abs (p.inY) < 1e-9);
        }
        juce::Point<float> posNansa (int i, bool sortida) const
        {
            const auto& v = corba.punts;
            const int n = (int) v.size();
            const auto& p = v[(size_t) i];
            if (! esFantasma (i, sortida))
                return puntPantalla (p.x + (sortida ? p.outX : p.inX), p.y + (sortida ? p.outY : p.inY));
            const double vei = sortida ? (i + 1 < n ? v[(size_t) i + 1].x : v[0].x + 1.0) : (i > 0 ? v[(size_t) i - 1].x : v[(size_t) n - 1].x - 1.0);
            const double tram = std::abs (vei - p.x);
            const double d = juce::jlimit (0.02, 0.12, tram / 3.0);
            return puntPantalla (p.x + (sortida ? d : -d), p.y);
        }

        void aplica()
        {
            const int abans = triat;
            corba.normalitza();
            triat = juce::jlimit (-1, (int) corba.punts.size() - 1, abans);
            bp.posaCorba (corba);
            repaint();
        }
        void esborra (int i)
        {
            if ((int) corba.punts.size() <= 2 || i < 0 || i >= (int) corba.punts.size()) return;
            if (onAbansEdita) onAbansEdita();
            corba.punts.erase (corba.punts.begin() + i);
            triat = -1;
            aplica();
        }
        void afegeix (juce::Point<float> pos, bool ambGraella)
        {
            if (corba.punts.size() >= 64) return;
            if (onAbansEdita) onAbansEdita();
            double x = xValor (pos.x);
            if (ambGraella) x = enganxa (x);
            mibase::bump::Punt p;
            p.x = x;
            p.y = yValor (pos.y);
            int i = 0;
            while (i < (int) corba.punts.size() && corba.punts[(size_t) i].x <= x) ++i;
            corba.punts.insert (corba.punts.begin() + i, p);
            triat = i;
            aplica();
        }
        void menuPunt (int i)
        {
            juce::PopupMenu m;
            m.addItem (1, "Corba suau (nanses planes)"_ca);
            m.addItem (2, "Recte (treu les nanses)"_ca);
            m.addSeparator();
            m.addItem (3, "Esborra el punt"_ca, corba.punts.size() > 2);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                [sp = juce::Component::SafePointer<EditorCorba> (this), i] (int r)
                {
                    if (sp == nullptr || r == 0 || i >= (int) sp->corba.punts.size()) return;
                    if (r == 3) { sp->esborra (i); return; }
                    if (sp->onAbansEdita) sp->onAbansEdita();
                    auto& p = sp->corba.punts[(size_t) i];
                    if (r == 2) { p.inX = p.inY = p.outX = p.outY = 0.0; }
                    else
                    {
                        sp->triat = i;
                        const auto a = sp->posNansa (i, false), b = sp->posNansa (i, true);
                        const double d = juce::jmin (std::abs (sp->xValor (a.x) - p.x), std::abs (sp->xValor (b.x) - p.x));
                        p.inX = -d; p.outX = d; p.inY = p.outY = 0.0;
                    }
                    sp->triat = i;
                    sp->aplica();
                });
        }
        void menuBuit (juce::Point<float> pos)
        {
            juce::PopupMenu m;
            m.addItem (1, "Afegeix un punt aquí"_ca, corba.punts.size() < 64);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                [sp = juce::Component::SafePointer<EditorCorba> (this), pos] (int r) { if (sp != nullptr && r == 1) sp->afegeix (pos, true); });
        }

        Bump& bp;
        Corba corba;
        int triat = -1;
        Que que = Res;
    };

    //==================================================================================================================
    class PanellBump : public juce::Component, private juce::Timer, public OrigenPresets
    {
    public:
        explicit PanellBump (std::shared_ptr<Bump> b) : bp (std::move (b)), editor (*bp)
        {
            for (auto* x : { &btAnt, &btSeg, &btPreset, &btDesa, &btDiv, &btReinicia, &btDesfes }) addAndMakeVisible (x);
            addAndMakeVisible (btFav);
            btAnt.setTooltip ("Preset anterior"_ca);
            btSeg.setTooltip ("Preset següent"_ca);
            btPreset.setTooltip ("Clica per veure tots els presets (bombeig, trèmolo, gate, moviment)"_ca);
            btFav.setTooltip ("Preferit"_ca);
            btDesa.setTooltip ("Desa la corba i els ajustos com un preset teu"_ca);
            btDiv.setTooltip (u8 (info (Div).ajuda));
            btReinicia.setTooltip ("Torna a la corba del preset (o a la inicial, si no n'has triat cap). Els poms no canvien."_ca);
            btDesfes.setTooltip ("Desfà l'últim canvi de la corba (Ctrl+Z)"_ca);
            btAnt.onClick = [this] { pas (-1); };
            btSeg.onClick = [this] { pas (1); };
            btPreset.onClick = [this] { obreNavegador(); };
            btFav.onClick = [this] { commutaFavoritActual(); };
            btDesa.onClick = [this] { desaPreset(); };
            btDiv.onClick = [this] { menuDivisio(); };
            btReinicia.onClick = [this] { guardaDesfer(); bp->posaCorba (corbaOriginal); refresca(); };
            btDesfes.onClick = [this] { desfes(); };
            addAndMakeVisible (editor);
            editor.onAbansEdita = [this] { guardaDesfer(); };
            for (int p : { (int) Maxim, (int) Minim, (int) Quantitat, (int) Suavitat, (int) DesfaseLR })
            {
                auto pom = std::make_unique<Pom> (u8 (info (p).nom), 0.0, 1.0, (double) Bump::normal (p, info (p).def), false,
                                                  [this, p] (double v) { return u8 (bp->textParametre (p, (float) v)); });
                pom->setTooltip (u8 (info (p).ajuda));
                pom->onCanvi = [this, p] (double v) { bp->posaParametre (p, (float) v); editor.repaint(); };
                pom->onReinicia = [this, p] { bp->posa (p, info (p).def); refresca(); };
                addAndMakeVisible (*pom);
                poms.push_back ({ p, std::move (pom) });
            }
            // la corba «original» (per a Reinicia): la del preset triat, si n'hi ha
            corbaOriginal = Corba::perDefecte();
            if (const auto* pr = presetPerNom (nomsPreset()[bp.get()].toStdString()))
            {
                Bump b2;
                b2.posaEstat (pr->estat);
                corbaOriginal = b2.corba();
            }
            setSize (940, 600);
            refresca();
            startTimerHz (30);
        }
        ~PanellBump() override { stopTimer(); }

        void refresca()
        {
            const auto nom = nomsPreset()[bp.get()];
            btPreset.setButtonText (nom.isEmpty() ? "(sense preset)"_ca : nom);
            btFav.setToggleState (esFavorit (nom), juce::dontSendNotification);
            btDiv.setButtonText ("Cicle: "_ca + u8 (nomDivisio ((int) bp->valor (Div))));
            btDesfes.setEnabled (! desfer.empty());
            for (auto& [p, pom] : poms) pom->setValor (bp->parametre (p), true);
            editor.recarrega();
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (tema::fons);
            vintage::panell (g, getLocalBounds().removeFromTop (56).toFloat());
            auto t = getLocalBounds().removeFromTop (56).reduced (14, 9).removeFromLeft (120).toFloat();
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (17.0f, true));
            g.drawText ("BUMP", t.removeFromTop (22.0f), juce::Justification::centredLeft);
            g.setColour (tema::accent);
            g.setFont (dibuix::lletra (10.0f, true));
            g.drawText ("MIBASE", t, juce::Justification::centredLeft);
            // què dura un cicle
            const double len = divisioEnNegres ((int) bp->valor (Div));
            juce::String dura;
            if (len >= 4.0 - 1e-9) dura = juce::String ((int) std::lround (len / 4.0)) + (len > 4.5 ? " compassos"_ca : " compàs"_ca);
            else if (std::abs (len - 1.0) < 1e-9) dura = "1 negra"_ca;
            else dura = coma (len, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (",") + " negres"_ca;
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawText ("Un cicle = "_ca + dura + (bp->mesures().sonant.load() ? juce::String() : "  \xc2\xb7  aturat: el cicle va lliure"_ca),
                        zonaDura, juce::Justification::centredLeft);
            g.setFont (dibuix::lletra (11.0f));
            g.drawFittedText ("Doble clic: punt nou o esborrar-lo \xc2\xb7 arrossega els punts (amunt i avall: el volum) i les nanses (la forma) \xc2\xb7 "
                              "Ctrl a la nansa: l'altra fa de mirall \xc2\xb7 Maj: sense graella \xc2\xb7 botó dret: més opcions"_ca,
                              zonaAjuda, juce::Justification::centredLeft, 2, 0.85f);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto dalt = r.removeFromTop (56).reduced (14, 12);
            dalt.removeFromLeft (120);
            btDesfes.setBounds (dalt.removeFromRight (90));
            dalt.removeFromRight (8);
            btReinicia.setBounds (dalt.removeFromRight (150));
            dalt.removeFromRight (8);
            btDiv.setBounds (dalt.removeFromLeft (120));
            dalt.removeFromLeft (10);
            zonaDura = dalt;
            {
                auto pr = r.removeFromTop (34).reduced (14, 3);
                btAnt.setBounds (pr.removeFromLeft (28));
                btPreset.setBounds (pr.removeFromLeft (juce::jmin (300, pr.getWidth() - 160)));
                btSeg.setBounds (pr.removeFromLeft (28));
                pr.removeFromLeft (6);
                btFav.setBounds (pr.removeFromLeft (26));
                pr.removeFromLeft (6);
                btDesa.setBounds (pr.removeFromLeft (80));
            }
            if (navegador != nullptr) navegador->setBounds (getLocalBounds());
            r.reduce (14, 8);
            zonaAjuda = r.removeFromBottom (30);
            auto zp = r.removeFromBottom (112);
            r.removeFromBottom (8);
            editor.setBounds (r);
            const int a = zp.getWidth() / (int) poms.size();
            for (size_t i = 0; i < poms.size(); ++i) poms[i].second->setBounds (zp.getX() + (int) i * a, zp.getY(), a, zp.getHeight());
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { desfes(); return true; }
            return cridaTeclaGlobal (k);
        }

    private:
        void timerCallback() override
        {
            editor.repaint();
            const auto ara = bp->estat();
            if (ara != vist) { vist = ara; refresca(); }
        }

        void guardaDesfer()
        {
            desfer.push_back (bp->corba());
            if (desfer.size() > 60) desfer.erase (desfer.begin());
            btDesfes.setEnabled (true);
        }
        void desfes()
        {
            if (desfer.empty()) return;
            bp->posaCorba (desfer.back());
            desfer.pop_back();
            refresca();
        }

        void menuDivisio()
        {
            juce::PopupMenu m, punts, tresets;
            for (int i = 0; i < numDivisions(); ++i)
            {
                const juce::String n = u8 (nomDivisio (i));
                const bool ara = (int) bp->valor (Div) == i;
                if (n.endsWithChar ('T')) tresets.addItem (i + 1, n, true, ara);
                else if (n.endsWithChar ('.')) punts.addItem (i + 1, n, true, ara);
                else m.addItem (i + 1, n, true, ara);
            }
            m.addSeparator();
            m.addSubMenu ("Amb punt"_ca, punts);
            m.addSubMenu ("Tresets"_ca, tresets);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btDiv),
                [sp = juce::Component::SafePointer<PanellBump> (this)] (int r)
                {
                    if (sp == nullptr || r <= 0) return;
                    sp->bp->posa (Div, (float) (r - 1));
                    sp->refresca();
                });
        }

        // ---- presets (OrigenPresets), com al Limitador ----
        const Preset* presetPerNom (const std::string& nom)
        {
            if (nom.empty()) return nullptr;
            if (const auto* p = biblioteca().busca (nom)) return p;
            for (const auto& p : presetsFabrica()) if (p.nom == nom) return &p;
            return nullptr;
        }
        std::vector<const Preset*> totsPresets()
        {
            std::vector<const Preset*> v;
            for (auto& p : biblioteca().usuari) v.push_back (&p);
            for (auto& p : presetsFabrica()) v.push_back (&p);
            return v;
        }
        bool esFavorit (const juce::String& nom)
        {
            const auto n = nom.toStdString();
            return biblioteca().esFavorit (biblioteca().busca (n) != nullptr ? BibliotecaPresets::clauUsuari (n) : BibliotecaPresets::clauFabrica (n));
        }
        void commutaFavoritActual()
        {
            const auto nom = nomsPreset()[bp.get()].toStdString();
            if (nom.empty()) { btFav.setToggleState (false, juce::dontSendNotification); return; }
            biblioteca().commutaFavorit (biblioteca().busca (nom) != nullptr ? BibliotecaPresets::clauUsuari (nom) : BibliotecaPresets::clauFabrica (nom));
            desaBiblioteca();
            refresca();
        }
        void aplicaPreset (const Preset& p)
        {
            guardaDesfer();
            bp->posaEstat (p.estat);   // només la corba i els ajustos del BUMP
            corbaOriginal = bp->corba();
            nomsPreset()[bp.get()] = u8 (p.nom);
            refresca();
        }
        void pas (int d)
        {
            const auto v = totsPresets();
            if (v.empty()) return;
            const auto nom = nomsPreset()[bp.get()].toStdString();
            int i = -1;
            for (int k = 0; k < (int) v.size(); ++k) if (v[(size_t) k]->nom == nom) i = k;
            i = i < 0 ? (d > 0 ? 0 : (int) v.size() - 1) : (i + d + (int) v.size()) % (int) v.size();
            aplicaPreset (*v[(size_t) i]);
        }
        void desaPreset()
        {
            const auto actual = nomsPreset()[bp.get()];
            const bool meu = biblioteca().busca (actual.toStdString()) != nullptr;
            const auto proposta = meu ? actual : u8 (biblioteca().nomLliure ((actual.isEmpty() ? juce::String ("BUMP") : actual + " (meu)"_ca).toStdString()));
            dialeg = std::make_unique<DialegText> ("Desa el preset"_ca, "Nom del preset (si ja en tens un amb aquest nom, se substitueix)."_ca, "Desa"_ca,
                [] (const juce::String& t) { return t.trim().isEmpty() ? "Escriu un nom."_ca : juce::String(); },
                [this] (const juce::String& t)
                {
                    const auto nom = t.trim().toStdString();
                    const auto* ja = biblioteca().busca (nom);
                    biblioteca().desaPreset ({ nom, ja != nullptr ? ja->categoria : std::string ("Meus"), "", bp->estat() });
                    desaBiblioteca();
                    nomsPreset()[bp.get()] = u8 (nom);
                    corbaOriginal = bp->corba();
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
        juce::StringArray categoriesFabrica() override { juce::StringArray a; for (auto& c : categories()) a.add (u8 (c)); return a; }
        juce::StringArray carpetesUsuari() override { juce::StringArray a; for (auto& c : biblioteca().carpetes()) a.add (u8 (c)); return a; }
        std::vector<EntradaPreset> entrades() override
        {
            std::vector<EntradaPreset> v;
            const auto tots = totsPresets();
            const int nu = (int) biblioteca().usuari.size();
            for (int i = 0; i < (int) tots.size(); ++i)
            {
                const auto& p = *tots[(size_t) i];
                Bump d;
                d.posaEstat (p.estat);
                const bool usuari = i < nu;
                v.push_back ({ u8 (p.nom), u8 (p.categoria), u8 (p.descripcio), u8 (nomDivisio ((int) d.valor (Div))), usuari,
                               biblioteca().esFavorit (usuari ? BibliotecaPresets::clauUsuari (p.nom) : BibliotecaPresets::clauFabrica (p.nom)), i });
            }
            return v;
        }
        juce::String presetActual() override { return nomsPreset()[bp.get()]; }
        void aplica (const EntradaPreset& e) override
        {
            const auto tots = totsPresets();
            if (e.index >= 0 && e.index < (int) tots.size()) aplicaPreset (*tots[(size_t) e.index]);
        }
        void commutaFavorit (const EntradaPreset& e) override
        {
            const auto n = e.nom.toStdString();
            biblioteca().commutaFavorit (e.usuari ? BibliotecaPresets::clauUsuari (n) : BibliotecaPresets::clauFabrica (n));
            desaBiblioteca();
            refresca();
        }
        bool existeixMeu (const juce::String& nom) override { return biblioteca().busca (nom.toStdString()) != nullptr; }
        void reanomena (const juce::String& vell, const juce::String& nou) override
        {
            if (biblioteca().reanomena (vell.toStdString(), nou.toStdString()))
            {
                desaBiblioteca();
                if (nomsPreset()[bp.get()] == vell) nomsPreset()[bp.get()] = nou;
            }
            refresca();
        }
        void mou (const juce::String& nom, const juce::String& carpeta) override { biblioteca().mou (nom.toStdString(), carpeta.toStdString()); desaBiblioteca(); }
        void esborra (const juce::String& nom) override { biblioteca().esborra (nom.toStdString()); desaBiblioteca(); refresca(); }
        void tancaNavegador() override
        {
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellBump> (this)] { if (sp != nullptr) { sp->navegador.reset(); sp->grabKeyboardFocus(); } });
        }

        std::unique_ptr<NavegadorPresetsComu> navegador;
        std::unique_ptr<DialegText> dialeg;
        std::shared_ptr<Bump> bp;
        EditorCorba editor;
        Boto btAnt { {}, dibuix::Icona::Rebobina, Boto::Estil::Subtil }, btSeg { {}, dibuix::Icona::Endavant, Boto::Estil::Subtil };
        Boto btPreset { "(sense preset)"_ca, std::nullopt, Boto::Estil::Secundari };
        BotoEstrella btFav;
        Boto btDesa { "Desa", dibuix::Icona::Disc, Boto::Estil::Secundari };
        Boto btDiv { "Cicle: 1/4"_ca, std::nullopt, Boto::Estil::Secundari };
        Boto btReinicia { "Reinicia la corba"_ca, std::nullopt, Boto::Estil::Secundari };
        Boto btDesfes { "Desfés"_ca, std::nullopt, Boto::Estil::Secundari };
        std::vector<std::pair<int, std::unique_ptr<Pom>>> poms;
        std::vector<Corba> desfer;
        Corba corbaOriginal;
        juce::Rectangle<int> zonaDura, zonaAjuda;
        std::string vist;
        juce::TooltipWindow tips { this, 500 };
    };

    class FinestraBump : public juce::DocumentWindow
    {
    public:
        FinestraBump (std::shared_ptr<Bump> b, const juce::String& titol, std::function<void()> enTancar)
            : juce::DocumentWindow (titol, tema::fons, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
              tancar (std::move (enTancar))
        {
            setUsingNativeTitleBar (true);
            setContentOwned (ambBypass (new PanellBump (std::move (b))), true);
            setResizable (true, true);
            setResizeLimits (760, 520, 1800, 1200);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { t(); }); }
        bool keyPressed (const juce::KeyPress& k) override { return cridaTeclaGlobal (k); }
    private:
        std::function<void()> tancar;
    };
}

std::unique_ptr<juce::DocumentWindow> creaFinestraBump (std::shared_ptr<Bump> b, const juce::String& titol, std::function<void()> enTancar)
{
    return std::make_unique<FinestraBump> (std::move (b), titol, std::move (enTancar));
}
