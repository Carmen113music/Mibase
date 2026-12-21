#include "FinestraAfinador.h"

#include "Controls.h"
#include "Dibuix.h"
#include "EscGlobal.h"
#include "FinestraFlotant.h"
#include "ServeiAudio.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"
#include <array>
#include <cctype>
#include <deque>

namespace af = mibase::afinador;

namespace
{
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }
    const juce::Colour verd (0xff59d68a), groc (0xfff5c445), vermell (0xffff6a55);

    class PanellAfinador : public juce::Component, private juce::Timer
    {
    public:
        PanellAfinador (ServeiAudio& s, std::function<int()> ep, std::function<juce::StringArray()> ne)
            : servei (s), entradaPista (std::move (ep)), nomsEntrades (std::move (ne))
        {
            auto& aj = servei.getAjustos();
            afinacio = juce::jlimit (0, (int) af::afinacions().size() - 1, aj.getIntValue ("afinador.afinacio", 0));
            entradaManual = aj.getIntValue ("afinador.entrada", -1);
            estrobo = aj.getBoolValue ("afinador.estrobo", false);
            servei.afinador().la.store (juce::jlimit (430.0, 450.0, aj.getDoubleValue ("afinador.la", 440.0)));
            for (auto* b : { &btAfinacio, &btEntrada, &btLaMenys, &btLaMes, &btEstrobo }) addAndMakeVisible (b);
            btAfinacio.setTooltip ("L'afinació: les cordes que surten a baix"_ca);
            btEntrada.setTooltip ("D'on escolta: l'entrada de la pista triada (Automàtic) o una entrada concreta de la targeta"_ca);
            btLaMenys.setTooltip ("La de referència més baix (1 Hz)"_ca);
            btLaMes.setTooltip ("La de referència més alt (1 Hz)"_ca);
            btEstrobo.setTooltip ("Estroboscopi: les ratlles es queden quietes quan la corda està afinada (per afinar molt fi)"_ca);
            btEstrobo.setLlum (tema::accent);   // 1.115: llumeta taronja
            btAfinacio.onClick = [this] { menuAfinacio(); };
            btEntrada.onClick = [this] { menuEntrada(); };
            btLaMenys.onClick = [this] { canviaLa (-1.0); };
            btLaMes.onClick = [this] { canviaLa (1.0); };
            btEstrobo.onClick = [this] { estrobo = ! estrobo; servei.getAjustos().setValue ("afinador.estrobo", estrobo); resized(); refresca(); };
            servei.afinador().actiu.store (true);
            setSize (560, 400);
            refresca();
            startTimerHz (30);
        }
        ~PanellAfinador() override
        {
            stopTimer();
            servei.afinador().actiu.store (false);
        }

        void refresca()
        {
            btAfinacio.setButtonText (u8 (af::afinacions()[(size_t) afinacio].nom));
            const auto noms = nomsEntrades();
            const int e = entradaAra();
            const juce::String nomE = e >= 0 && e < noms.size() ? noms[e] : "Entrada "_ca + juce::String (e + 1);
            btEntrada.setButtonText ((entradaManual < 0 ? "Automàtic: "_ca : juce::String()) + nomE);
            btEstrobo.setToggleState (estrobo, juce::dontSendNotification);
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (tema::fons);
            auto cap = getLocalBounds().removeFromTop (44).toFloat();
            vintage::panell (g, cap);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (16.0f, true));
            g.drawText ("AFINADOR"_ca, cap.reduced (14.0f, 0.0f), juce::Justification::centredLeft);

            const auto& a = af::afinacions()[(size_t) afinacio];
            const bool hiHa = teNota;
            const auto p = af::mesProper (a, nota);
            const double cents = juce::jlimit (-50.0, 50.0, p.cents);
            const bool afinat = hiHa && std::abs (p.cents) <= 3.0;
            const auto col = ! hiHa ? tema::suau : (afinat ? verd : (std::abs (p.cents) <= 12.0 ? groc : vermell));

            // la nota
            auto zNota = zonaNota.toFloat();
            const auto nom = af::nomNota (p.nota);
            auto lletra = nom;
            while (! lletra.empty() && (std::isdigit ((unsigned char) lletra.back()) || lletra.back() == '-')) lletra.pop_back();
            g.setColour (hiHa ? col : tema::linia2);
            g.setFont (dibuix::lletra (74.0f, true));
            g.drawText (hiHa ? u8 (lletra) : juce::String ("-"), zNota.removeFromTop (84.0f), juce::Justification::centred);
            g.setFont (dibuix::lletra (13.0f));
            g.setColour (tema::textMig);
            juce::String sota;
            if (hiHa)
            {
                sota = u8 (nom);
                if (p.corda >= 0) sota << "  ·  "_ca << juce::String ((int) a.notes.size() - p.corda) << "a corda"_ca;
                sota << "  ·  "_ca << juce::String (hz, 1).replaceCharacter ('.', ',') << " Hz";
            }
            else sota = "Toca una corda"_ca;
            g.drawText (sota, zNota.removeFromTop (20.0f), juce::Justification::centred);

            // 1.115: l'agulla, dins una pantalleta com la d'un vúmetre antic (cara il·luminada, escala impresa i vidre al davant)
            {
                const auto marc = zonaAgulla.toFloat().reduced (4.0f, 2.0f);
                // el marc de metall fosc
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.fillRoundedRectangle (marc.translated (0.0f, 2.0f), 9.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a40), marc.getX(), marc.getY(), juce::Colour (0xff17171b), marc.getX(), marc.getBottom(), false));
                g.fillRoundedRectangle (marc, 9.0f);
                g.setColour (juce::Colours::white.withAlpha (0.10f));
                g.drawRoundedRectangle (marc.reduced (0.5f), 9.0f, 1.0f);
                auto cara = marc.reduced (9.0f);
                // la cara: crema, il·luminada per darrere (més fosca si no sona res)
                const float llum = hiHa ? 1.0f : 0.55f;
                const auto crema = juce::Colour (0xfff2e2b8).withMultipliedBrightness (llum), vora = juce::Colour (0xffc9a96a).withMultipliedBrightness (llum);
                g.setGradientFill (juce::ColourGradient (crema, cara.getCentreX(), cara.getBottom() - cara.getHeight() * 0.25f, vora, cara.getX(), cara.getY(), true));
                g.fillRoundedRectangle (cara, 4.0f);
                g.saveState();
                g.reduceClipRegion (cara.toNearestInt());
                const auto tinta = juce::Colour (0xff3a2a18);
                const auto c = juce::Point<float> (cara.getCentreX(), cara.getBottom() + cara.getHeight() * 0.42f);   // el pivot, amagat sota la cara
                const float R = cara.getHeight() * 1.18f;
                const float a0 = juce::MathConstants<float>::pi * -0.20f, a1 = juce::MathConstants<float>::pi * 0.20f;
                auto ang = [&] (double ct) { return a0 + (a1 - a0) * (float) ((juce::jlimit (-55.0, 55.0, ct) + 50.0) / 100.0); };
                // l'arc de l'escala i la zona verda (±3 cèntims), impresos
                juce::Path arc;
                arc.addCentredArc (c.x, c.y, R * 0.80f, R * 0.80f, 0.0f, ang (-50.0), ang (50.0), true);
                g.setColour (tinta.withAlpha (0.85f));
                g.strokePath (arc, juce::PathStrokeType (1.3f));
                juce::Path verda;
                verda.addCentredArc (c.x, c.y, R * 0.80f + 5.0f, R * 0.80f + 5.0f, 0.0f, ang (-3.0), ang (3.0), true);
                g.setColour (juce::Colour (0xff2f7d43).withMultipliedBrightness (llum));
                g.strokePath (verda, juce::PathStrokeType (7.0f));
                juce::Path vermells;
                vermells.addCentredArc (c.x, c.y, R * 0.80f + 4.0f, R * 0.80f + 4.0f, 0.0f, ang (25.0), ang (50.0), true);
                vermells.addCentredArc (c.x, c.y, R * 0.80f + 4.0f, R * 0.80f + 4.0f, 0.0f, ang (-50.0), ang (-25.0), true);
                g.setColour (juce::Colour (0xffa8321e).withMultipliedBrightness (llum));
                g.strokePath (vermells, juce::PathStrokeType (3.5f));
                for (int k = -50; k <= 50; k += 5)
                {
                    const bool gran = k % 10 == 0;
                    g.setColour (tinta);
                    g.drawLine ({ c.getPointOnCircumference (R * 0.80f, ang (k)), c.getPointOnCircumference (R * 0.80f + (gran ? 11.0f : 6.0f), ang (k)) }, gran ? 1.6f : 1.0f);
                    if (k % 25 == 0)
                    {
                        g.setFont (dibuix::lletra (11.0f, true));
                        g.drawText ((k > 0 ? "+" : "") + juce::String (k), juce::Rectangle<float> (36.0f, 14.0f).withCentre (c.getPointOnCircumference (R * 0.80f + 22.0f, ang (k))),
                                    juce::Justification::centred);
                    }
                }
                g.setColour (tinta.withAlpha (0.8f));
                g.setFont (dibuix::lletra (11.0f, true));
                g.drawText ("CENTS", juce::Rectangle<float> (80.0f, 14.0f).withCentre ({ cara.getCentreX(), cara.getBottom() - cara.getHeight() * 0.30f }), juce::Justification::centred);
                // l'agulla: negra i fina, amb ombra (si no sona res, cau a l'esquerra com un vúmetre)
                const double ctAgulla = hiHa ? agulla : -55.0;
                const auto punta = c.getPointOnCircumference (R * 0.93f, ang (ctAgulla));
                g.setColour (juce::Colours::black.withAlpha (0.18f));
                g.drawLine ({ c.translated (4.0f, 3.0f), punta.translated (4.0f, 3.0f) }, 2.2f);
                g.setColour (juce::Colour (0xff141414));
                g.drawLine ({ c, punta }, 1.8f);
                g.setColour (juce::Colour (0xffb3261e));
                g.drawLine ({ c.getPointOnCircumference (R * 0.82f, ang (ctAgulla)), punta }, 2.0f);
                // la tapa del pivot (una franja fosca a baix)
                auto tapa = cara.withTop (cara.getBottom() - cara.getHeight() * 0.16f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2a30), tapa.getX(), tapa.getY(), juce::Colour (0xff141418), tapa.getX(), tapa.getBottom(), false));
                g.fillRect (tapa);
                g.setColour (hiHa ? col : tema::suau);
                g.setFont (dibuix::lletra (13.0f, true));
                g.drawText (hiHa ? (afinat ? "AFINADA"_ca : (cents > 0 ? "+" : "") + juce::String (juce::roundToInt (p.cents)) + " c") : juce::String(),
                            tapa, juce::Justification::centred);
                // el vidre: un reflex en diagonal i una ombra a dalt
                juce::Path reflex;
                reflex.startNewSubPath (cara.getX(), cara.getY());
                reflex.lineTo (cara.getX() + cara.getWidth() * 0.62f, cara.getY());
                reflex.lineTo (cara.getX() + cara.getWidth() * 0.30f, cara.getBottom());
                reflex.lineTo (cara.getX(), cara.getBottom());
                reflex.closeSubPath();
                g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), cara.getX(), cara.getY(), juce::Colours::white.withAlpha (0.0f),
                                                         cara.getX() + cara.getWidth() * 0.45f, cara.getY() + cara.getHeight() * 0.6f, false));
                g.fillPath (reflex);
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), cara.getX(), cara.getY(), juce::Colours::transparentBlack, cara.getX(), cara.getY() + 14.0f, false));
                g.fillRect (cara.withHeight (14.0f));
                g.restoreState();
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.drawRoundedRectangle (cara, 4.0f, 1.2f);
                // la bombeta d'«afinada» (verda) al marc
                const auto bomb = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ marc.getRight() - 14.0f, marc.getY() + 14.0f });
                if (afinat)
                {
                    g.setColour (verd.withAlpha (0.35f));
                    g.fillEllipse (bomb.expanded (4.0f));
                }
                g.setColour (afinat ? verd : verd.withMultipliedBrightness (0.3f).withMultipliedSaturation (0.5f));
                g.fillEllipse (bomb);
            }

            // l'estroboscopi: ratlles que es mouen a la velocitat de la desafinació
            if (estrobo)
            {
                const auto zs = zonaEstrobo.toFloat();
                g.setColour (juce::Colour (0xff0d0d10));
                g.fillRoundedRectangle (zs, 4.0f);
                g.saveState();
                g.reduceClipRegion (zs.toNearestInt());
                const float pas = 18.0f;
                g.setColour ((hiHa ? col : tema::suau).withAlpha (hiHa ? 0.85f : 0.25f));
                for (float x = zs.getX() - pas + (float) std::fmod (fase, (double) pas); x < zs.getRight(); x += pas)
                    g.fillRect (juce::Rectangle<float> (x, zs.getY(), pas * 0.5f, zs.getHeight()));
                g.restoreState();
            }

            // les cordes de l'afinació (clic: fixa la corda; un altre clic: automàtic)
            const int nc = (int) a.notes.size();
            for (int i = 0; i < nc; ++i)
            {
                auto r = zonaCorda (i).toFloat();
                const bool ara = hiHa && p.corda == i;
                const bool fixa = cordaFixa == i;
                g.setColour (ara ? col.withAlpha (0.25f) : tema::superficie);
                g.fillRoundedRectangle (r, 5.0f);
                g.setColour (fixa ? tema::accent : (ara ? col : tema::linia));
                g.drawRoundedRectangle (r, 5.0f, fixa || ara ? 2.0f : 1.0f);
                g.setColour (ara ? tema::text : tema::textMig);
                g.setFont (dibuix::lletra (14.0f, true));
                g.drawText (u8 (af::nomNota (a.notes[(size_t) i])), r.withTrimmedBottom (r.getHeight() * 0.35f), juce::Justification::centred);
                g.setFont (dibuix::lletra (9.5f));
                g.setColour (tema::suau);
                g.drawText (juce::String (nc - i), r.withTrimmedTop (r.getHeight() * 0.6f), juce::Justification::centred);
            }
            if (nc == 0)
            {
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (12.0f));
                g.drawText ("Cromàtic: diu la nota més propera, sigui quina sigui"_ca, zonaCordes, juce::Justification::centred);
            }
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.5f));
            g.drawText ("La = "_ca + juce::String (servei.afinador().la.load(), 0) + " Hz", zonaLa, juce::Justification::centred);
            if (! senyal)
            {
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (11.0f));
                g.drawText ("No arriba so per aquesta entrada (mira el cable, el guany de la targeta o tria una altra entrada)"_ca,
                            getLocalBounds().removeFromBottom (18).reduced (10, 0), juce::Justification::centred);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto cap = r.removeFromTop (44).reduced (10, 8);
            btEstrobo.setBounds (cap.removeFromRight (100));
            cap.removeFromRight (8);
            btEntrada.setBounds (cap.removeFromRight (180));
            cap.removeFromRight (8);
            cap.removeFromLeft (100);
            btAfinacio.setBounds (cap);
            r.removeFromBottom (18);
            auto baix = r.removeFromBottom (56).reduced (14, 6);
            auto la = baix.removeFromRight (150);
            btLaMes.setBounds (la.removeFromRight (30).withSizeKeepingCentre (30, 28));
            btLaMenys.setBounds (la.removeFromLeft (30).withSizeKeepingCentre (30, 28));
            zonaLa = la;
            baix.removeFromRight (10);
            zonaCordes = baix;
            if (estrobo) zonaEstrobo = r.removeFromBottom (26).reduced (14, 2); else zonaEstrobo = {};
            auto cos = r.reduced (14, 6);
            zonaNota = cos.removeFromLeft (190);
            zonaAgulla = cos;
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int nc = (int) af::afinacions()[(size_t) afinacio].notes.size();
            for (int i = 0; i < nc; ++i)
                if (zonaCorda (i).contains (e.getPosition())) { cordaFixa = cordaFixa == i ? -1 : i; repaint(); return; }
        }

    private:
        juce::Rectangle<int> zonaCorda (int i) const
        {
            const int nc = juce::jmax (1, (int) af::afinacions()[(size_t) afinacio].notes.size());
            const int w = juce::jmin (64, zonaCordes.getWidth() / nc);
            const int x0 = zonaCordes.getCentreX() - w * nc / 2;
            return { x0 + i * w + 3, zonaCordes.getY(), w - 6, zonaCordes.getHeight() };
        }
        int entradaAra() const
        {
            if (entradaManual >= 0) return entradaManual;
            const int e = entradaPista ? entradaPista() : -1;
            return e >= 0 ? e : 0;
        }
        void timerCallback() override
        {
            const int e = entradaAra();
            if (servei.canalAfinador.load() != e) { servei.canalAfinador.store (e); refresca(); }
            const auto l = servei.afinador().analitza();
            senyal = servei.numEntradesAra() > e && l.nivell > 0.0005f;
            if (l.to && l.claredat > 0.7f)
            {
                // mediana de les últimes lectures (sense salts) i retinguda mig segon quan s'apaga la corda
                ultimes.push_back (l.nota);
                if (ultimes.size() > 5) ultimes.pop_front();
                std::vector<double> v (ultimes.begin(), ultimes.end());
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                const double n = v[v.size() / 2];
                // si s'ha fixat una corda, l'agulla compta respecte d'aquella
                nota = n;
                hz = servei.afinador().la.load() * std::pow (2.0, (n - 69.0) / 12.0);
                teNota = true;
                silenci = 0;
            }
            else if (++silenci > 15) { teNota = false; ultimes.clear(); }
            const auto& a = af::afinacions()[(size_t) afinacio];
            double ct = 0.0;
            if (teNota)
            {
                if (cordaFixa >= 0 && cordaFixa < (int) a.notes.size()) ct = (nota - a.notes[(size_t) cordaFixa]) * 100.0;
                else ct = af::mesProper (a, nota).cents;
            }
            agulla += 0.35 * (juce::jlimit (-50.0, 50.0, ct) - agulla);
            fase += teNota ? juce::jlimit (-12.0, 12.0, ct * 0.6) : 0.0;
            repaint();
        }
        void menuAfinacio()
        {
            juce::PopupMenu m;
            for (int i = 0; i < (int) af::afinacions().size(); ++i) m.addItem (i + 1, u8 (af::afinacions()[(size_t) i].nom), true, i == afinacio);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btAfinacio), [sp = juce::Component::SafePointer<PanellAfinador> (this)] (int r)
            {
                if (sp == nullptr || r <= 0) return;
                sp->afinacio = r - 1;
                sp->cordaFixa = -1;
                sp->servei.getAjustos().setValue ("afinador.afinacio", sp->afinacio);
                sp->refresca();
            });
        }
        void menuEntrada()
        {
            juce::PopupMenu m;
            m.addItem (1, "Automàtic (l'entrada de la pista triada)"_ca, true, entradaManual < 0);
            const auto noms = nomsEntrades();
            const int n = juce::jmax (noms.size(), servei.numEntradesAra());
            for (int i = 0; i < n; ++i) m.addItem (100 + i, i < noms.size() ? noms[i] : "Entrada "_ca + juce::String (i + 1), true, entradaManual == i);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btEntrada), [sp = juce::Component::SafePointer<PanellAfinador> (this)] (int r)
            {
                if (sp == nullptr || r <= 0) return;
                sp->entradaManual = r == 1 ? -1 : r - 100;
                sp->servei.getAjustos().setValue ("afinador.entrada", sp->entradaManual);
                sp->refresca();
            });
        }
        void canviaLa (double d)
        {
            const double la = juce::jlimit (430.0, 450.0, servei.afinador().la.load() + d);
            servei.afinador().la.store (la);
            servei.getAjustos().setValue ("afinador.la", la);
            repaint();
        }

        ServeiAudio& servei;
        std::function<int()> entradaPista;
        std::function<juce::StringArray()> nomsEntrades;
        int afinacio = 0, entradaManual = -1, cordaFixa = -1, silenci = 0;
        bool estrobo = false, teNota = false, senyal = true;
        double nota = 0.0, hz = 0.0, agulla = 0.0, fase = 0.0;
        std::deque<double> ultimes;
        juce::Rectangle<int> zonaNota, zonaAgulla, zonaEstrobo, zonaCordes, zonaLa;
        Boto btAfinacio { "Estàndard"_ca, std::nullopt, Boto::Estil::Secundari };
        Boto btEntrada { "Entrada", std::nullopt, Boto::Estil::Secundari };
        Boto btLaMenys { "-", std::nullopt, Boto::Estil::Subtil }, btLaMes { "+", std::nullopt, Boto::Estil::Subtil };
        Boto btEstrobo { "Estrobo", std::nullopt, Boto::Estil::Tecla };
        juce::TooltipWindow tips { this, 600 };
    };

    class FinestraAfinador : public juce::DocumentWindow
    {
    public:
        FinestraAfinador (ServeiAudio& s, std::function<int()> ep, std::function<juce::StringArray()> ne, std::function<void()> enTancar)
            : juce::DocumentWindow ("Afinador", tema::fons, juce::DocumentWindow::closeButton), tancar (std::move (enTancar))
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new PanellAfinador (s, std::move (ep), std::move (ne)), true);
            setResizable (true, true);
            setResizeLimits (480, 340, 1000, 700);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            quedaSobreMibase (*this);
        }
        void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { t(); }); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            // la T també el tanca des d'aquí
            if (! k.getModifiers().isAnyModifierKeyDown() && (k.getKeyCode() == 'T' || k.getKeyCode() == 't')) { closeButtonPressed(); return true; }
            return cridaTeclaGlobal (k);
        }
    private:
        std::function<void()> tancar;
    };
}

std::unique_ptr<juce::DocumentWindow> creaFinestraAfinador (ServeiAudio& servei, std::function<int()> entradaPista,
                                                            std::function<juce::StringArray()> nomsEntrades, std::function<void()> enTancar)
{
    return std::make_unique<FinestraAfinador> (servei, std::move (entradaPista), std::move (nomsEntrades), std::move (enTancar));
}
