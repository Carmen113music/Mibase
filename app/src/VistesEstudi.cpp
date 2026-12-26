#include "ColorsParts.h"
#include "VistesEstudi.h"
#include <mibase/SubBass.h>
#include <mibase/Lead.h>
#include <mibase/Atmos.h>
#include <mibase/Neo.h>
#include <mibase/Vintage.h>
#include <mibase/VocalMelody.h>
#include "BancGM.h"
#include "Guitarres.h"
#include "FinestraAcords.h"
#include "PianoRoll.h"
#include "TempoPart.h"

#include <mibase/Midi.h>
#include <mibase/MotorEstudi.h>   // 1.18: limitsCanco
#include <mibase/Elastic.h>

using namespace mibase;
namespace ed = mibase::edicio;

namespace
{
    constexpr float mida = 7.0f;   // mida de les manetes

    juce::String ms (double segons) { return juce::String (juce::roundToInt (segons * 1000.0)) + " ms"; }

    juce::String posicio (const Projecte& p, double t, bool ambMs = false)
    {
        return dibuix::utf8 (ed::textPosicio (p, t, ambMs));
    }

    bool sona (const Projecte& p, const Pista& t)
    {
        // 0.33: amb busos, una pista en solo manté oberts els seus busos i retorns (i al revés).
        const auto e = ed::estatSolo (p);
        const auto i = (size_t) (&t - p.pistes.data());
        return i < e.size() ? e[i] == 2 : ! t.mut;
    }

    /** 0.91: la «M» encesa també quan la pista queda callada perquè una altra és en solo (sense tocar el seu mute:
        en treure el solo torna a com estava). */
    bool mutAra (const Projecte& p, const Pista& t)
    {
        if (t.mut) return true;
        if (std::none_of (p.pistes.begin(), p.pistes.end(), [] (const Pista& x) { return x.solo; })) return false;
        const int i = ed::pistaPerId (p, t.id);
        const auto e = ed::estatSolo (p);
        return i >= 0 && (size_t) i < e.size() && e[(size_t) i] == 0;
    }

    /** 1.24: la tecla M. Si la pista només calla pel solo d'una altra (la M encesa sense mute propi), clicar-la la fa
        sonar afegint-la al solo (abans canviava el mute de sota i no passava res). Torna el text per al panell d'info. */
    juce::String commutaMut (Projecte& p, int i)
    {
        auto& t = p.pistes[(size_t) i];
        if (! t.mut && mutAra (p, t))
        {
            t.solo = true;
            return "Hi ha un solo encès: «"_ca + dibuix::utf8 (t.nom) + "» s'hi afegeix perquè soni"_ca;
        }
        t.mut = ! t.mut;
        return {};
    }

    void pintaCapcal (juce::Graphics& g, float x, float alt, int transport = 0)
    {
        g.setColour (transport >= 2 ? vintage::ledVermell : (transport == 1 ? vintage::ledVerd : tema::text));
        g.fillRect (juce::Rectangle<float> (x - 0.75f, 0.0f, 1.5f, alt));
    }

    void pintaBucleSobre (juce::Graphics& g, const EstatEstudi& e, float alt)
    {
        const auto& b = e.projecte.bucle;
        if (! b.marcat) return;
        const float xa = e.x (ed::iniciBucle (e.projecte)), xb = e.x (ed::fiBucle (e.projecte));
        const auto color = b.actiu ? tema::guitarra : tema::suau;
        g.setColour (color.withAlpha (b.actiu ? 0.07f : 0.04f));
        g.fillRect (juce::Rectangle<float> (xa, 0.0f, xb - xa, alt));
        g.setColour (color.withAlpha (b.actiu ? 0.6f : 0.3f));
        g.fillRect (juce::Rectangle<float> (xa - 0.75f, 0.0f, 1.5f, alt));
        g.fillRect (juce::Rectangle<float> (xb - 0.75f, 0.0f, 1.5f, alt));
    }

    juce::String textCanals (const Pista& t)
    {
        if (mibase::esKit (t)) return "Bateria";
        if (t.tipus == "midi") return "MIDI";
        return t.canals == 2 ? juce::String::fromUTF8 ("estèreo") : juce::String ("mono");
    }

    /** «sortida 1/2» (0.17). */
    juce::String textSortidaMaster (const Projecte& p)
    {
        return "sortida " + juce::String (2 * p.sortidaMaster + 1) + "/" + juce::String (2 * p.sortidaMaster + 2);
    }

    /** «MIDI · Piano» o «mono · E1». */
    [[maybe_unused]] juce::String textPistaCurt (const Pista& t)
    {
        if (mibase::esKit (t)) return juce::String::fromUTF8 (("Bateria · " + (t.kit.empty() ? std::string ("Intern") : t.kit)).c_str());
        if (t.tipus == "midi") return juce::String::fromUTF8 (("MIDI · " + midi::nomInstrument (t.instrument.empty() ? "sinte:lead" : t.instrument)).c_str());
        return textCanals (t) + juce::String::fromUTF8 (" · ") + EstatEstudi::textEntrada (t);
    }
}

//==============================================================================
// Dibuix compartit
//==============================================================================
void dibuixEstudi::teclaPetita (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, bool encesa, juce::Colour color, bool rodona)
{
    auto cara = vintage::tecla (g, r.toFloat(), encesa, false, juce::Colours::transparentBlack, true, false).expanded (3.0f, 2.0f);
    if (encesa)
    {
        g.setColour (color.withAlpha (0.9f));
        g.fillRoundedRectangle (cara.reduced (1.0f), 3.0f);
    }
    if (rodona)
    {
        g.setColour (encesa ? juce::Colour (0xff1a0d0b) : tema::error.withAlpha (0.85f));
        g.fillEllipse (cara.withSizeKeepingCentre (9.0f, 9.0f));
    }
    else
    {
        g.setColour (encesa ? juce::Colour (0xff15151a) : tema::textMig);
        g.setFont (dibuix::lletra (11.5f, true));
        g.drawText (text, cara, juce::Justification::centred);
    }
}

juce::Rectangle<float> dibuixEstudi::carrilVertical (juce::Rectangle<float> r)
{
    return { r.getX() + 41.0f, r.getY() + 16.0f, 6.0f, juce::jmax (20.0f, r.getHeight() - 32.0f) };
}

void dibuixEstudi::vumetres (juce::Graphics& g, juce::Rectangle<float> r, float l, float d)
{
    const auto pos = [] (double db) { return EstatEstudi::posFader (db); };
    const float ample = juce::jmax (3.0f, (r.getWidth() - 2.0f) / 2.0f);
    vintage::vumetre (g, r.withWidth (ample), l, pos);
    vintage::vumetre (g, r.withTrimmedLeft (r.getWidth() - ample), d, pos);
}

juce::Rectangle<float> dibuixEstudi::faderVertical (juce::Graphics& g, juce::Rectangle<float> r, double db, juce::Colour color, bool actiu,
                                                    float nivellL, float nivellR)
{
    const auto carril = carrilVertical (r);
    vintage::ranura (g, carril);
    vintage::escalaVertical (g, carril, carril.getX() - 34.0f, [] (double d) { return EstatEstudi::posFader (d); });
    if (nivellL >= 0.0f)
        vumetres (g, juce::Rectangle<float> (r.getRight() - 13.0f, carril.getY(), 12.0f, carril.getHeight()), nivellL, nivellR);
    const float pos = EstatEstudi::posFader (db);
    const float y = carril.getBottom() - carril.getHeight() * pos;
    vintage::capFader (g, juce::Rectangle<float> (carril.getCentreX() - 17.0f, y - 13.0f, 34.0f, 26.0f), color, true, actiu);
    return carril;
}

void dibuixEstudi::faderHoritzontal (juce::Graphics& g, juce::Rectangle<float> r, double db, juce::Colour color, bool actiu)
{
    auto carril = r.withSizeKeepingCentre (r.getWidth(), 6.0f);
    vintage::ranura (g, carril);
    // Marques.
    g.setColour (tema::linia2);
    for (double d : { -24.0, -12.0, -6.0, 0.0, 6.0 })
    {
        const float x = carril.getX() + carril.getWidth() * EstatEstudi::posFader (d);
        g.fillRect (juce::Rectangle<float> (x - 0.5f, r.getY() - 1.0f, 1.0f, std::abs (d) < 0.01 ? 4.0f : 3.0f));
    }
    const float x = carril.getX() + carril.getWidth() * EstatEstudi::posFader (db);
    vintage::capFader (g, juce::Rectangle<float> (x - 7.0f, r.getCentreY() - 12.0f, 14.0f, 24.0f), color, false, actiu);
}

//==============================================================================
// Regla
//==============================================================================
namespace
{
    // Colors de les parts de la cançó (0.13).
    using dibuix::coloresParts;
    using dibuix::colorPart;   // 1.137: compartits amb l'editor (ColorsParts.h)
}

double Regla::compas (double t) const { return ed::compasDeSegons (estat.projecte, t); }

namespace
{
    /** 0.28: arrodoneix cap avall (o amunt) a la graella, amb el mapa de tempo. */
    double graellaAvall (const mibase::Projecte& p, double t, bool amunt)
    {
        if (p.snap == Snap::Lliure) return t;
        if (p.snap == Snap::Compas)
        {
            const double c = ed::compasDeSegons (p, t);
            return ed::segonsDeCompas (p, amunt ? std::ceil (c - 1e-9) : std::floor (c + 1e-9));
        }
        const auto tr = ed::tramA (p, t);
        const double pas = tr.segonsPerTemps(), k = (t - tr.segons) / pas;
        return tr.segons + (amunt ? std::ceil (k - 1e-9) : std::floor (k + 1e-9)) * pas;
    }
}

/** Una selecció de la regla ajustada a la graella: a Compàs, compassos sencers; a Temps, temps; a Lliure, exacta. */
std::pair<double, double> Regla::seleccio (double ta, double tb) const
{
    const auto& p = estat.projecte;
    double a = juce::jmax (0.0, juce::jmin (ta, tb)), b = juce::jmax (0.0, juce::jmax (ta, tb));
    if (p.snap != Snap::Lliure)
    {
        a = graellaAvall (p, a, false);
        b = graellaAvall (p, b, true);
        if (b <= a + 1e-9) b = graellaAvall (p, a + 1e-6, true);
    }
    return { compas (a), compas (b) };
}

double Regla::vora (double t) const
{
    const auto& p = estat.projecte;
    if (p.snap == Snap::Lliure) return compas (juce::jmax (0.0, t));
    return compas (juce::jmax (0.0, ed::enganxa (p, t, p.snap)));
}

void Regla::paint (juce::Graphics& g)
{
    const auto& p = estat.projecte;
    const float w = (float) getWidth(), h = (float) getHeight();
    const float mig = h * 0.5f;
    const double spc = ed::segonsPerCompas (p);
    vintage::panell (g, getLocalBounds().toFloat());
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (0.0f, 0.0f, w, mig);

    // Meitat de dalt: parts de la cançó i, a sobre, el bucle.
    for (int i = 0; i < (int) p.parts.size(); ++i)
    {
        const auto& x = p.parts[(size_t) i];
        const float xa = estat.x (ed::segonsDeCompas (p, x.de)), xb = estat.x (ed::segonsDeCompas (p, x.a));
        if (xb < 0.0f || xa > w) continue;
        const auto col = colorPart (x, i);
        auto r = juce::Rectangle<float> (xa, 2.0f, xb - xa, mig - 4.0f);
        g.setColour (col.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (col);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.setFont (dibuix::lletra (11.5f, true));
        g.drawText (dibuix::utf8 (x.nom), r.reduced (5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }
    if (p.bucle.marcat)
    {
        const float xa = estat.x (ed::iniciBucle (p)), xb = estat.x (ed::fiBucle (p));
        const auto color = p.bucle.actiu ? tema::guitarra : tema::suau;
        g.setColour (color.withAlpha (p.bucle.actiu ? 0.30f : 0.14f));
        g.fillRect (juce::Rectangle<float> (xa, 0.0f, xb - xa, mig));
        g.setColour (color.withAlpha (0.9f));
        g.fillRect (juce::Rectangle<float> (xa, mig - 2.0f, xb - xa, 2.0f));
        // Tiradors a les vores.
        g.fillRect (juce::Rectangle<float> (xa, 0.0f, 3.0f, mig));
        g.fillRect (juce::Rectangle<float> (xb - 3.0f, 0.0f, 3.0f, mig));
    }
    // 1.18: banderoles d'inici i final de la cançó (el que exporta «Tota la cançó»). Pàl·lides: automàtiques.
    {
        const auto [ti, tf] = mibase::limitsCanco (p);
        if (tf > ti)
            for (int k = 0; k < 2; ++k)
            {
                const bool fixa = (k == 0 ? p.iniciCanco : p.fiCanco) >= 0.0;
                const float xm = estat.x (k == 0 ? ti : tf);
                if (xm < -60.0f || xm > w + 60.0f) continue;
                const auto col = (k == 0 ? vintage::ledVerd : vintage::ledVermell).withAlpha (fixa ? 1.0f : 0.45f);
                g.setColour (col);
                g.fillRect (xm - 1.0f, 0.0f, 2.0f, mig);
                const juce::String txt = k == 0 ? "INICI" : "FI";
                g.setFont (dibuix::lletra (10.0f, true));
                const float tw = (float) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 8.0f;
                auto r = k == 0 ? juce::Rectangle<float> (xm, 1.0f, tw, 13.0f) : juce::Rectangle<float> (xm - tw, 1.0f, tw, 13.0f);
                g.fillRect (r);
                g.setColour (juce::Colours::black);
                g.drawText (txt, r, juce::Justification::centred);
            }
    }

    // Meitat de baix: compassos, temps i el capçal (0.28: compàs a compàs, amb el mapa de tempo).
    const double pxCompas = spc * estat.pxPerSegon;
    int cada = 1;
    while (pxCompas * cada < 36.0) cada *= 2;
    const auto mapa = ed::mapaTempo (p);
    const int primer = juce::jmax (0, (int) std::floor (ed::compasDeSegons (p, juce::jmax (0.0, estat.t (0.0f)))));
    const int darrer = (int) std::ceil (ed::compasDeSegons (p, juce::jmax (0.0, estat.t (w))));
    for (int c = primer; c <= darrer && c - primer < 20000; ++c)
    {
        const double sc = ed::segonsDeCompas (p, (double) c);
        const float x = estat.x (sc);
        const auto tr = ed::tramA (p, sc + 1e-6);
        const bool numera = c % cada == 0;
        g.setColour (numera ? tema::suau.withAlpha (0.75f) : tema::linia);
        g.fillRect (juce::Rectangle<float> (x, numera ? mig : h * 0.72f, numera ? 1.5f : 1.0f, h));
        if (numera)
        {
            // 1.7: números de compàs grans i clars
            const int n = ed::numCompas (c);
            g.setColour (n == 0 ? tema::accent : tema::text);
            g.setFont (dibuix::lletra (juce::jlimit (12.0f, 15.0f, (h - mig) * 0.72f), true));
            g.drawText (juce::String (n), juce::Rectangle<float> (x + 4.0f, mig, 44.0f, h - mig - 1.0f), juce::Justification::centredLeft);
        }
        const double spt = tr.segonsPerTemps();
        if (spt * estat.pxPerSegon >= 7.0)
            for (int k = 1; k < tr.num; ++k)
            {
                g.setColour (tema::linia);
                g.fillRect (juce::Rectangle<float> (estat.x (sc + k * spt), h * 0.8f, 1.0f, h * 0.2f));
            }
    }
    // 0.28: on canvia el tempo o el compàs, ho diu
    if (mapa.size() > 1)
        for (size_t i = 0; i < mapa.size(); ++i)
        {
            const float x = estat.x (mapa[i].segons);
            if (x < -60.0f || x > w) continue;
            const auto txt = juce::String (mapa[i].tempo, 0) + " · " + juce::String (mapa[i].num) + "/" + juce::String (mapa[i].den);
            g.setFont (dibuix::mono (10.0f));
            const float tw = (float) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 6.0f;
            auto r = juce::Rectangle<float> (x + 22.0f, mig + 2.0f, tw, 12.0f);
            g.setColour (tema::guitarra.withAlpha (0.85f));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (juce::Colours::black);
            g.drawText (txt, r, juce::Justification::centred);
        }

    // 1.16: marcadors F1–F4 (Maj+F1…F4 els desa): una banderola amb el número a la meitat de baix
    for (int k = 0; k < (int) p.marcadors.size(); ++k)
    {
        if (p.marcadors[(size_t) k] < 0.0) continue;
        const float xm = estat.x (p.marcadors[(size_t) k]);
        if (xm < -20.0f || xm > w + 2.0f) continue;
        auto r = juce::Rectangle<float> (xm, mig + 2.0f, 16.0f, 12.0f);
        g.setColour (tema::accent.withAlpha (0.9f));
        g.fillRect (xm - 0.5f, mig + 1.0f, 1.5f, h - mig - 1.0f);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (juce::Colours::black);
        g.setFont (dibuix::mono (10.0f));
        g.drawText ("F" + juce::String (k + 1), r, juce::Justification::centred);
    }

    const float xc = estat.x (estat.capcal);
    juce::Path tri;
    tri.addTriangle (xc - 6.0f, h - 10.0f, xc + 6.0f, h - 10.0f, xc, h);
    g.setColour (tema::text);
    g.fillPath (tri);
    g.fillRect (xc - 0.5f, mig, 1.0f, h - mig - 9.0f);
}

void Regla::mouseMove (const juce::MouseEvent& e)
{
    const bool dalt = e.y < getHeight() / 2;
    const auto q = queHiHa (e.getPosition());
    setMouseCursor (q.vora != 0 || q.marca != 0 ? juce::MouseCursor::LeftRightResizeCursor
                    : ! dalt && std::abs ((float) e.x - estat.x (estat.capcal)) <= 7.0f ? juce::MouseCursor::DraggingHandCursor
                                                                                       : juce::MouseCursor::NormalCursor);
}

/** Què hi ha a la meitat de dalt en aquest punt: una vora del bucle o d'una part (per allargar) o una part. */
Regla::Lloc Regla::queHiHa (juce::Point<int> pt) const
{
    Lloc l;
    if (pt.y >= getHeight() / 2) return l;
    const auto& p = estat.projecte;
    const float x = (float) pt.x;
    auto prop = [x] (float v) { return std::abs (x - v) <= 5.0f; };
    {
        // 1.18: les banderoles d'inici i final de la cançó, primer (són a sobre)
        const auto [ti, tf] = mibase::limitsCanco (p);
        if (tf > ti)
        {
            if (prop (estat.x (tf))) { l.marca = 2; return l; }
            if (prop (estat.x (ti))) { l.marca = 1; return l; }
        }
    }
    if (p.bucle.marcat)
    {
        if (prop (estat.x (ed::iniciBucle (p)))) { l.vora = -1; l.part = -1; return l; }
        if (prop (estat.x (ed::fiBucle (p)))) { l.vora = 1; l.part = -1; return l; }
    }
    for (int i = (int) p.parts.size() - 1; i >= 0; --i)
    {
        const auto& q = p.parts[(size_t) i];
        if (prop (estat.x (ed::segonsDeCompas (p, q.de)))) { l.vora = -1; l.part = i; return l; }
        if (prop (estat.x (ed::segonsDeCompas (p, q.a)))) { l.vora = 1; l.part = i; return l; }
    }
    l.part = ed::partA (p, estat.t (x));
    return l;
}

void Regla::mouseDown (const juce::MouseEvent& e)
{
    inici = e.getPosition();
    accio = Accio::Res;
    const bool dalt = e.y < getHeight() / 2;
    const auto q = queHiHa (e.getPosition());

    if (e.mods.isPopupMenu()) { menu (e, q); return; }

    if (! dalt)
    {
        // Meitat de baix: el capçal. Arrossegant, lliure; un clic, al temps més proper.
        accio = Accio::Capcal;
        return;
    }
    comencaCanvi();
    if (q.marca != 0)   // 1.18
    {
        accio = Accio::Marca;
        llocVora = q;
        return;
    }
    if (q.vora != 0)
    {
        accio = Accio::Vora;
        llocVora = q;
        return;
    }
    accio = Accio::Seleccio;
    partClicada = q.part;
}

void Regla::mouseDrag (const juce::MouseEvent& e)
{
    const double t = estat.t ((float) e.x);
    switch (accio)
    {
        case Accio::Capcal:
            if (e.getDistanceFromDragStart() < 3) return;
            estat.mouCapcal (juce::jmax (0.0, t), true);
            estat.avisa();
            return;

        case Accio::Vora:
        {
            restaura();
            auto& p = estat.projecte;
            const double v = vora (t);
            double* de = llocVora.part < 0 ? &p.bucle.de : &p.parts[(size_t) llocVora.part].de;
            double* a = llocVora.part < 0 ? &p.bucle.a : &p.parts[(size_t) llocVora.part].a;
            const double minim = p.snap == Snap::Lliure ? 0.05 : p.snap == Snap::Temps ? ((double) juce::jmax (30LL, p.graella) / (double) mibase::ticksPerNegra) / juce::jmax (1, p.compasNum) : 1.0;
            if (llocVora.vora < 0) *de = juce::jlimit (0.0, *a - minim, v);
            else *a = juce::jmax (*de + minim, v);
            estat.info = llocVora.part < 0 ? "Bucle: "_ca + textRang (*de, *a)
                                           : dibuix::utf8 (p.parts[(size_t) llocVora.part].nom) + ": " + textRang (*de, *a);
            estat.avisa();
            return;
        }

        case Accio::Marca:   // 1.18: arrossegant la banderola d'inici o de final de la cançó
        {
            if (e.getDistanceFromDragStart() < 3) return;
            restaura();
            auto& p = estat.projecte;
            const auto [ti, tf] = mibase::limitsCanco (p);
            const double v = juce::jmax (0.0, ed::enganxa (p, t, p.snap));
            if (llocVora.marca == 1) { p.iniciCanco = juce::jmin (v, tf - 0.05); if (p.fiCanco < 0.0) p.fiCanco = tf; }
            else { p.fiCanco = juce::jmax (v, ti + 0.05); if (p.iniciCanco < 0.0) p.iniciCanco = ti; }
            estat.info = "Cançó: de "_ca + dibuix::utf8 (ed::textPosicio (p, p.iniciCanco)) + " a " + dibuix::utf8 (ed::textPosicio (p, p.fiCanco))
                       + " (doble clic a una banderola: torna a automàtic)"_ca;
            canviFet = true;
            estat.avisa();
            return;
        }

        case Accio::Seleccio:
        {
            if (std::abs (e.getDistanceFromDragStartX()) < 5) return;
            restaura();
            const auto [a, b] = seleccio (estat.t ((float) inici.x), t);
            auto& bu = estat.projecte.bucle;
            bu.marcat = bu.actiu = true;
            bu.de = a;
            bu.a = b;
            estat.info = "Bucle: "_ca + textRang (a, b) + " (botó dret: fes-ne una part de la cançó)"_ca;
            canviFet = true;
            accio = Accio::Seleccionant;
            estat.avisa();
            return;
        }

        case Accio::Seleccionant:
        {
            restaura();
            const auto [a, b] = seleccio (estat.t ((float) inici.x), t);
            auto& bu = estat.projecte.bucle;
            bu.marcat = bu.actiu = true;
            bu.de = a;
            bu.a = b;
            estat.info = "Bucle: "_ca + textRang (a, b) + " (botó dret: fes-ne una part de la cançó)"_ca;
            estat.avisa();
            return;
        }

        case Accio::Res: return;
    }
}

void Regla::mouseUp (const juce::MouseEvent& e)
{
    const auto acc = accio;
    accio = Accio::Res;
    if (acc == Accio::Capcal)
    {
        if (e.getDistanceFromDragStart() < 3)
            estat.mouCapcal (ed::enganxa (estat.projecte, estat.t ((float) e.x), Snap::Temps), true);
        estat.avisa();
        return;
    }
    if (acc == Accio::Seleccio && partClicada >= 0 && partClicada < (int) estat.projecte.parts.size())
    {
        // Un clic a una part: en fa el bucle.
        restaura();
        const auto& x = estat.projecte.parts[(size_t) partClicada];
        estat.projecte.bucle = { true, true, x.de, x.a };
        estat.info = "Bucle: "_ca + dibuix::utf8 (x.nom);
        canviFet = true;
    }
    if (acc == Accio::Vora || acc == Accio::Seleccionant) canviFet = true;
    if (acc != Accio::Res) acabaCanvi();
}

void Regla::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto& p = estat.projecte;
    const double t = estat.t ((float) e.x);
    if (const auto q = queHiHa (e.getPosition()); q.marca != 0)
    {
        // 1.18: doble clic a una banderola de la cançó: les dues tornen a automàtic (del primer clip al darrer)
        comencaCanvi();
        restaura();
        estat.projecte.iniciCanco = estat.projecte.fiCanco = -1.0;
        estat.info = "Inici i final de la cançó: automàtics (del primer clip al darrer)"_ca;
        canviFet = true;
        acabaCanvi();
        return;
    }
    if (e.y < getHeight() / 2 && p.bucle.marcat && t >= ed::iniciBucle (p) && t < ed::fiBucle (p))
    {
        comencaCanvi();
        restaura();
        estat.projecte.bucle.actiu = ! estat.projecte.bucle.actiu;
        acabaCanvi();
    }
}

juce::String Regla::textRang (double de, double a) const
{
    auto txt = [this] (double c)
    {
        const int sencer = (int) std::floor (c + 1e-9);
        const double resta = c - sencer;
        const int temps = (int) std::floor (resta * estat.projecte.compasNum + 1e-6) + 1;
        return juce::String (ed::numCompas (sencer)) + "." + juce::String (temps);
    };
    return txt (de) + " - " + txt (a);
}

void Regla::menu (const juce::MouseEvent& e, Lloc q)
{
    auto& p = estat.projecte;
    const double t = estat.t ((float) e.x);
    const bool dinsBucle = p.bucle.marcat && t >= ed::iniciBucle (p) && t < ed::fiBucle (p);
    const int part = q.part;
    juce::PopupMenu m;
    if (e.y < getHeight() / 2 && part >= 0)
    {
        m.addSectionHeader (dibuix::utf8 (p.parts[(size_t) part].nom));
        m.addItem (10, "Fes-ne el bucle");
        m.addItem (11, "Canvia el nom i el color…"_ca);
        juce::PopupMenu colors;
        for (int i = 0; i < 8; ++i) colors.addColouredItem (20 + i, "Color " + juce::String (i + 1), coloresParts[i]);
        m.addSubMenu ("Color", colors);
        m.addItem (12, "Esborra la part");
        m.addSeparator();
        tempoPart::afegeix (m, p, p.parts[(size_t) part]);   // 0.28
        m.addSeparator();
    }
    if (dinsBucle) m.addItem (4, "Fes-ne una part de la cançó (nom i color)…"_ca);
    m.addItem (1, p.bucle.actiu ? "Apaga el bucle" : "Encén el bucle"_ca, p.bucle.marcat);
    m.addItem (2, "Treu el bucle", p.bucle.marcat);
    m.addSeparator();
    m.addItem (3, "Capçal a l'inici"_ca);
    const std::string idPart = part >= 0 ? p.parts[(size_t) part].id : std::string();
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, idPart] (int r)
    {
        auto& pp = estat.projecte;
        if (tempoPart::tracta (r, *this, estat, idPart)) return;   // 0.28
        if (r == 3) { estat.mouCapcal (0.0, true); estat.avisa(); return; }
        // El diàleg s'obre un cop el menú s'ha tancat del tot (si no, el menú es queda el teclat).
        if (r == 4 || r == 11)
        {
            juce::Component::SafePointer<Regla> jo (this);
            const auto id = r == 4 ? std::string() : idPart;
            juce::MessageManager::callAsync ([jo, id] { if (jo != nullptr) jo->demanaNom (id); });
            return;
        }
        if (r == 0) return;
        comencaCanvi();
        restaura();
        auto* x = ed::part (pp, idPart);
        if (r == 1) pp.bucle.actiu = ! pp.bucle.actiu;
        else if (r == 2) pp.bucle = {};
        else if (r == 10 && x != nullptr) pp.bucle = { true, true, x->de, x->a };
        else if (r == 12) ed::esborraPart (pp, idPart);
        else if (r >= 20 && r < 28 && x != nullptr) x->rgb = coloresParts[r - 20].getARGB() & 0xffffffu;
        acabaCanvi();
    });
}

void Regla::demanaNom (const std::string& idPart)
{
    auto* x = ed::part (estat.projecte, idPart);
    // 1.133: Pont = la d'abans de la tornada; C (i D, E, F) = la part diferent
    static const char* suggeriments[] = { "Intro", "Estrofa", "Pont", "Tornada", "C", "Solo", "Interludi", "Final", "D", "E", "F" };
    const auto inicial = x != nullptr ? dibuix::utf8 (x->nom)
                                      : juce::String (suggeriments[juce::jmin (7, (int) estat.projecte.parts.size())]);
    auto* pare = getParentComponent();
    if (pare == nullptr) return;
    dialeg = std::make_unique<DialegText> (x != nullptr ? "Canvia el nom de la part"_ca : "Part de la cançó"_ca,
        x != nullptr ? juce::String() : "Tria'n un o escriu-lo. Es veurà a la regla i es desa amb el projecte."_ca,
        x != nullptr ? "Canvia"_ca : "Crea"_ca,
        [] (const juce::String& s) { return s.trim().isEmpty() ? "Escriu un nom"_ca : juce::String(); },
        [this, idPart] (const juce::String& s)
        {
            comencaCanvi();
            restaura();
            auto& p = estat.projecte;
            const auto rgb = coloresParts[juce::jlimit (0, 7, dialeg != nullptr ? dialeg->colorTriat : 0)].getARGB() & 0xffffffu;
            if (auto* y = ed::part (p, idPart)) { y->nom = s.trim().toStdString(); y->rgb = rgb; }
            else ed::creaPart (p, s.trim().toStdString(), p.bucle.de, p.bucle.a, rgb);
            canviFet = true;
            acabaCanvi();
        }, inicial);
    // 0.16: el color es tria a la mateixa finestra.
    int colorInicial = (int) estat.projecte.parts.size() % 8;
    if (x != nullptr)
        for (int i = 0; i < 8; ++i)
            if ((coloresParts[i].getARGB() & 0xffffffu) == x->rgb) colorInicial = i;
    dialeg->ambColors (std::vector<juce::Colour> (std::begin (coloresParts), std::end (coloresParts)), colorInicial);
    juce::StringArray noms;
    for (auto* s : suggeriments) noms.add (dibuix::utf8 (s));
    dialeg->ambSuggeriments (noms);
    DialegText::mostra (*pare, dialeg);
}

//==============================================================================
// VistaPistes
//==============================================================================
juce::MouseCursor VistaPistes::cursor (Eina e)
{
    if (e == Eina::Fletxa)
        return juce::MouseCursor::NormalCursor;

    static std::map<int, juce::MouseCursor> fets;
    if (auto it = fets.find ((int) e); it != fets.end())
        return it->second;

    const dibuix::Icona icones[] = { dibuix::Icona::Fletxa2, dibuix::Icona::Llapis, dibuix::Icona::Goma,
                                     dibuix::Icona::Tisores, dibuix::Icona::Cola, dibuix::Icona::Silenci, dibuix::Icona::Elastic };
    const juce::Point<int> punts[] = { { 6, 3 }, { 4, 25 }, { 8, 23 }, { 14, 14 }, { 14, 26 }, { 14, 14 }, { 14, 14 } };

    juce::Image img (juce::Image::ARGB, 28, 28, true);
    {
        juce::Graphics g (img);
        const auto r = juce::Rectangle<float> (1.0f, 1.0f, 26.0f, 26.0f);
        auto forma = dibuix::icona (icones[(int) e], r);
        g.setColour (juce::Colours::black);
        g.strokePath (forma, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white);
        g.strokePath (forma, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto p = punts[(int) e];
    return fets[(int) e] = juce::MouseCursor (img, p.x, p.y);
}

double VistaPistes::tEina (double t) const
{
    return juce::jmax (0.0, ed::enganxa (estat.projecte, t, estat.projecte.snap));
}

juce::Rectangle<float> VistaPistes::rectClip (int pista, const Clip& c) const
{
    const float y = (float) estat.yPista (pista);
    const float xa = estat.x (c.iniciVisible()), xb = estat.x (c.fiVisible());
    return { xa, y + 5.0f, juce::jmax (2.0f, xb - xa), (float) estat.altP (pista) - 10.0f };
}

float VistaPistes::yGuany (const Clip& c, juce::Rectangle<float> r) const
{
    return r.getY() + 3.0f + (float) (-c.guanyDb / -ed::guanyMinDb) * (r.getHeight() * 0.8f);
}

VistaPistes::Lloc VistaPistes::llocA (juce::Point<int> p) const
{
    Lloc l;
    const int fila = estat.pistaA (p.y);
    if (fila == estat.numPistes() && p.y >= estat.yPista (fila) && p.y < estat.yPista (fila) + 44)
    {
        l.pistaNova = true;
        return l;
    }
    if (fila < 0 || fila >= estat.numPistes())
        return l;

    if (estat.filaCarpeta (fila)) return l;   // fila d'una carpeta plegada: no s'hi edita (doble clic la desplega)

    l.pista = fila;
    const auto& t = estat.projecte.pistes[(size_t) fila];
    const auto pf = p.toFloat();

    if (estat.eina == Eina::Fletxa)
    {
        // 0.86: pista d'Acords: el final de la línia de durada d'un acord s'agafa on es veu (abans, només força per sota).
        if (mibase::esAcords (t))
            for (int i = (int) t.clips.size(); --i >= 0;)
            {
                const auto& c = t.clips[(size_t) i];
                if (! c.esAcord()) continue;
                const auto r = rectClip (fila, c);
                const juce::Rectangle<float> zona (r.getRight() - 10.0f, r.getY() + r.getHeight() * 0.45f, 15.0f, r.getHeight() * 0.55f + 3.0f);
                if (zona.contains (pf)) { l.clip = i; l.maneta = Maneta::RetallFi; return l; }
            }

        // Manetes del clip triat (només si n'hi ha un).
        if (estat.triats.size() == 1 && estat.triats[0].pista == fila)
        {
            const int ci = estat.triats[0].clip;
            if (ci >= 0 && ci < (int) t.clips.size())
            {
                const auto& c = t.clips[(size_t) ci];
                const auto r = rectClip (fila, c);
                const float xfi = estat.x (c.iniciVisible() + c.fadeIn), xfo = estat.x (c.fiVisible() - c.fadeOut);
                const float yg = yGuany (c, r);
                auto prova = [&] (juce::Rectangle<float> z, Maneta m) { if (z.expanded (4.0f).contains (pf)) { l.clip = ci; l.maneta = m; return true; } return false; };

                if (c.midi || c.esAcord())
                {
                    // Clips MIDI (i acords, 0.36): només retallar (ni fades ni volum: la dinàmica és la velocitat de les notes).
                    if (prova ({ r.getX(), r.getBottom() - mida * 2, mida * 1.4f, mida * 2 }, Maneta::RetallInici)) return l;
                    if (prova ({ r.getRight() - mida * 1.4f, r.getBottom() - mida * 2, mida * 1.4f, mida * 2 }, Maneta::RetallFi)) return l;
                }
                else
                {
                if (prova ({ (r.getX() + r.getRight()) / 2.0f - mida, yg - mida, mida * 2, mida * 2 }, Maneta::Guany)) return l;
                if (prova ({ r.getX(), r.getBottom() - mida * 2, mida * 1.4f, mida * 2 }, Maneta::RetallInici)) return l;
                if (prova ({ r.getRight() - mida * 1.4f, r.getBottom() - mida * 2, mida * 1.4f, mida * 2 }, Maneta::RetallFi)) return l;
                if (prova ({ xfi - mida * 0.7f, r.getY(), mida * 1.4f, mida * 1.4f }, Maneta::FadeIn)) return l;
                if (prova ({ xfo - mida * 0.7f, r.getY(), mida * 1.4f, mida * 1.4f }, Maneta::FadeOut)) return l;
                }
            }
        }

        for (int i = (int) t.clips.size(); --i >= 0;)
        {
            const auto& c = t.clips[(size_t) i];
            if (! ed::banderaVisible (estat.projecte, c)) continue;
            const auto r = rectClip (fila, c);
            const float xb = estat.x (ed::puntSnap (estat.projecte, c));   // 0.86: amb Elastic Audio, on cau de debò
            if (juce::Rectangle<float> (xb - 4.0f, r.getY(), 14.0f, 12.0f).contains (pf))
            {
                l.clip = i;
                l.maneta = Maneta::Bandera;
                return l;
            }
        }
    }

    for (int passada = 0; passada < 2; ++passada)
        for (int i = (int) t.clips.size(); --i >= 0;)
            if ((passada == 0) == estat.clipTriat (fila, i) && rectClip (fila, t.clips[(size_t) i]).contains (pf))
            {
                l.clip = i;
                return l;
            }

    return l;
}

void VistaPistes::pintaGraella (juce::Graphics& g)
{
    const auto& p = estat.projecte;
    const float h = (float) getHeight();
    // 0.28: compàs a compàs, amb el mapa de tempo
    const int primer = juce::jmax (0, (int) std::floor (ed::compasDeSegons (p, juce::jmax (0.0, estat.t (0.0f)))));
    const int darrer = (int) std::ceil (ed::compasDeSegons (p, juce::jmax (0.0, estat.t ((float) getWidth()))));
    if (darrer - primer > 5000) return;
    // 1.7: cada part de la cançó (Intro, Estrofa, Tornada…) tenyeix una mica el fons de les pistes
    for (int i = 0; i < (int) p.parts.size(); ++i)
    {
        const auto& x = p.parts[(size_t) i];
        const float xa = estat.x (ed::segonsDeCompas (p, x.de)), xb = estat.x (ed::segonsDeCompas (p, x.a));
        if (xb < 0.0f || xa > (float) getWidth()) continue;
        g.setColour (colorPart (x, i).withAlpha (0.055f));
        g.fillRect (juce::Rectangle<float> (xa, 0.0f, xb - xa, h));
        g.setColour (colorPart (x, i).withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (xa, 0.0f, 2.0f, h));
    }
    for (int c = primer; c <= darrer; ++c)
    {
        const double sc = ed::segonsDeCompas (p, (double) c);
        const auto tr = ed::tramA (p, sc + 1e-6);
        // 1.7: les línies de compàs, més marcades que les dels temps
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.fillRect (juce::Rectangle<float> (estat.x (sc), 0.0f, 1.5f, h));
        // 0.42: la subdivisió triada (1/8, 1/16, tresets…) si amb aquest zoom hi cap; si no, els temps; si no, només compassos
        const double spt = tr.segonsPerTemps(), pasG = spt * (double) juce::jmax (30LL, p.graella) / (double) mibase::ticksPerNegra;
        const double llarg = spt * tr.num;
        if (pasG * estat.pxPerSegon >= 9.0 && pasG < llarg - 1.0e-9)
        {
            const int n = (int) std::ceil (llarg / pasG - 1.0e-6);
            for (int k = 1; k < n; ++k)
            {
                const double off = k * pasG, temps = off / spt;
                const bool esTemps = std::abs (temps - std::round (temps)) < 1.0e-6;
                g.setColour (juce::Colours::white.withAlpha (esTemps ? 0.075f : 0.04f));
                g.fillRect (juce::Rectangle<float> (estat.x (sc + off), 0.0f, 1.0f, h));
            }
            continue;
        }
        if (spt * estat.pxPerSegon < 9.0) continue;
        g.setColour (juce::Colours::white.withAlpha (0.075f));
        for (int k = 1; k < tr.num; ++k) g.fillRect (juce::Rectangle<float> (estat.x (sc + k * spt), 0.0f, 1.0f, h));
    }
}

void VistaPistes::pintaOna (juce::Graphics& g, const Clip& c, const Presa& s, OnaPresa& ona, juce::Rectangle<float> r, juce::Colour color)
{
    const float mig = r.getCentreY();
    const float amp = (r.getHeight() - 14.0f) / 2.0f;
    const double guany = std::pow (10.0, c.guanyDb / 20.0);

    // Línia del zero (amb molt de zoom s'hi veu on creua l'ona).
    g.setColour (color.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (r.getX(), mig - 0.5f, r.getWidth(), 1.0f));

    // 0.86: Elastic Audio: la forma d'ona es dibuixa a través del mapa de temps (temps del clip -> temps del fitxer).
    // Sense punts, el mapa és la identitat i tot queda igual que abans.
    namespace el = mibase::elastic;
    auto envolupant = [&c] (double tf)
    {
        double env = 1.0;
        if (c.fadeIn > 0.0 && tf < c.inici + c.fadeIn) env = juce::jmax (0.0, (tf - c.inici) / c.fadeIn);
        if (c.fadeOut > 0.0 && tf > c.fi - c.fadeOut) env = juce::jmin (env, juce::jmax (0.0, (c.fi - tf) / c.fadeOut));
        return env;
    };

    // Part visible, en temps del clip.
    const double tIni = juce::jmax (c.inici, 0.0, estat.t (juce::jmax (r.getX(), 0.0f)) - c.pos);
    const double tFi = juce::jmin (c.fi, el::duradaClip (c, s.durada), estat.t (juce::jmin (r.getRight(), (float) getWidth())) - c.pos);
    if (tFi <= tIni || ona.longitud <= 0) return;
    const double fIni = el::aFont (c, tIni), fFi = el::aFont (c, tFi);   // el mateix, en temps del fitxer

    const double mostresPerPx = ona.sr / estat.pxPerSegon;
    const auto colorOna = color.withAlpha (0.9f);

    if (mostresPerPx < 1.0)
    {
        // Molt de zoom: es veu cada mostra, unides amb una línia (i un puntet a cada mostra si hi cap).
        const auto a = (juce::int64) std::floor (fIni * ona.sr), b = (juce::int64) std::ceil (fFi * ona.sr);
        const int n = (int) juce::jmin ((juce::int64) 200000, b - a + 1);
        const float* m = ona.mostres (a, n);
        if (m == nullptr) return;
        juce::Path linia;
        for (int i = 0; i < n; ++i)
        {
            const double tf = el::aClip (c, (double) (a + i) / ona.sr);
            const float x = estat.x (c.pos + tf);
            const float y = mig - (float) (m[i] * guany * envolupant (tf)) * amp;
            if (i == 0) linia.startNewSubPath (x, y); else linia.lineTo (x, y);
        }
        g.setColour (colorOna);
        g.strokePath (linia, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (1.0 / mostresPerPx >= 7.0)
            for (int i = 0; i < n; ++i)
            {
                const double tf = el::aClip (c, (double) (a + i) / ona.sr);
                g.fillEllipse (estat.x (c.pos + tf) - 2.0f, mig - (float) (m[i] * guany * envolupant (tf)) * amp - 2.0f, 4.0f, 4.0f);
            }
        return;
    }

    // Lluny o a mig zoom: forma plena (màxims a dalt, mínims a baix), com una ona analògica.
    const float x0 = estat.x (c.pos + tIni), x1 = estat.x (c.pos + tFi);
    const int px = juce::jmax (1, (int) std::ceil (x1 - x0));
    std::vector<float> dalt ((size_t) px + 1), baix ((size_t) px + 1);

    const float* cru = nullptr;
    juce::int64 cruIni = 0;
    if (mostresPerPx < OnaPresa::bloc)
    {
        cruIni = (juce::int64) std::floor (fIni * ona.sr);
        const int n = (int) juce::jmin ((juce::int64) 2000000, (juce::int64) std::ceil ((fFi - fIni) * ona.sr) + 2);
        cru = ona.mostres (cruIni, n);
    }

    for (int i = 0; i <= px; ++i)
    {
        const double ta = tIni + (double) i / estat.pxPerSegon;
        const double tb = juce::jmin (tFi, ta + 1.0 / estat.pxPerSegon);
        auto sa = (juce::int64) (el::aFont (c, ta) * ona.sr), sb = juce::jmax (sa + 1, (juce::int64) (el::aFont (c, tb) * ona.sr));
        float mn = 0.0f, mx = 0.0f;
        if (cru != nullptr)
        {
            for (auto k = sa; k < sb; ++k)
            {
                const auto idx = k - cruIni;
                if (idx < 0) continue;
                const float v = cru[idx];
                mn = juce::jmin (mn, v); mx = juce::jmax (mx, v);
            }
        }
        else
        {
            const auto ba = (size_t) (sa / OnaPresa::bloc), bb = juce::jmin (ona.mins.size(), (size_t) (sb / OnaPresa::bloc) + 1);
            for (auto k = ba; k < bb; ++k) { mn = juce::jmin (mn, ona.mins[k]); mx = juce::jmax (mx, ona.maxs[k]); }
        }
        const float e = (float) (guany * envolupant (ta));
        dalt[(size_t) i] = mig - juce::jmax (0.5f, mx * e * amp);
        baix[(size_t) i] = mig - juce::jmin (-0.5f, mn * e * amp);
    }

    juce::Path forma;
    forma.startNewSubPath (x0, dalt[0]);
    for (int i = 1; i <= px; ++i) forma.lineTo (x0 + (float) i, dalt[(size_t) i]);
    for (int i = px; i >= 0; --i) forma.lineTo (x0 + (float) i, baix[(size_t) i]);
    forma.closeSubPath();
    g.setColour (color.withAlpha (0.75f));
    g.fillPath (forma);
    g.setColour (colorOna);
    g.strokePath (forma, juce::PathStrokeType (0.8f));
}

void VistaPistes::pintaClip (juce::Graphics& g, int pista, int indexClip, const Clip& c)
{
    // 0.31.1: hi ha un clip d'àudio per sota (abans a la llista) en aquest moment?
    auto teSota = [&] (double t)
    {
        const auto& cl = estat.projecte.pistes[(size_t) pista].clips;
        for (int k = 0; k < indexClip && k < (int) cl.size(); ++k)
            if (! cl[(size_t) k].midi && ! cl[(size_t) k].mut && cl[(size_t) k].iniciVisible() <= t && cl[(size_t) k].fiVisible() > t) return true;
        return false;
    };
    const auto& p = estat.projecte;
    const auto& t = p.pistes[(size_t) pista];
    auto r = rectClip (pista, c);
    if (r.getRight() < -40.0f || r.getX() > (float) getWidth() + 40.0f) return;
    if (c.esAcord())
    {
        // 0.36: un bloc de la pista d'Acords: l'etiqueta amb el nom i una barra fins on dura (com la Chord Track de Cubase)
        const bool triatA = estat.clipTriat (pista, indexClip);
        const auto col = c.mut ? tema::suau : juce::Colour (0xffa98bff).withMultipliedAlpha (c.dubtos ? 0.5f : 1.0f);   // 0.87: dubtós, més apagat
        auto barra = r.withTrimmedTop (r.getHeight() * 0.62f).withTrimmedBottom (r.getHeight() * 0.2f);
        g.setColour (col.withAlpha (triatA ? 0.55f : 0.30f));
        g.fillRoundedRectangle (barra.withTrimmedRight (3.0f), 2.0f);
        g.setColour (col.withAlpha (0.8f));
        g.fillRect (r.getX(), r.getY() + 4.0f, 2.0f, r.getHeight() - 8.0f);
        g.setFont (dibuix::lletra (juce::jlimit (12.0f, 20.0f, r.getHeight() * 0.36f), true));
        const auto net = mibase::harmonia::nomPad (mibase::harmonia::llegeixAcord (c.acord));   // sense la «^n» de la inversió
        const auto nom = juce::String::fromUTF8 ((net.empty() ? c.acord : net).c_str()) + (c.dubtos ? "?" : "");
        const float w = juce::jmin (r.getWidth() - 6.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), nom) + 14.0f);
        auto etiqueta = juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 6.0f, juce::jmax (8.0f, w), r.getHeight() * 0.5f - 4.0f);
        g.setColour (triatA ? col : col.withAlpha (0.85f));
        g.fillRoundedRectangle (etiqueta, 4.0f);
        if (triatA) { g.setColour (tema::text); g.drawRoundedRectangle (etiqueta, 4.0f, 1.5f); }
        g.setColour (juce::Colours::black);
        g.drawText (nom, etiqueta.reduced (5.0f, 0.0f), juce::Justification::centredLeft, true);
        return;
    }

    const bool triat = estat.clipTriat (pista, indexClip);
    const bool manetes = triat && estat.triats.size() == 1 && estat.eina == Eina::Fletxa;
    const bool actiu = sona (p, t) && ! c.mut;
    const auto color = actiu ? estat.colorClip (pista, c) : tema::suau;
    const float rad = 6.0f;
    const auto* s = ed::presa (p, c.presa);

    g.setColour (tema::fons);
    g.fillRoundedRectangle (r, rad);
    g.setColour (color.withAlpha (triat ? 0.26f : 0.15f));
    g.fillRoundedRectangle (r, rad);

    {
        juce::Graphics::ScopedSaveState estatG (g);
        g.reduceClipRegion (r.toNearestInt());

        if (c.midi)
        {
            // Clip MIDI: les notes en petit (només les que cauen dins la finestra sonen; la resta, apagades).
            int toMin = 127, toMax = 0;
            for (auto& n : c.notes) { toMin = juce::jmin (toMin, n.to); toMax = juce::jmax (toMax, n.to); }
            if (! c.notes.empty())
            {
                const int rang = juce::jmax (12, toMax - toMin + 1);
                const int baix = juce::jmax (0, (toMin + toMax) / 2 - rang / 2);
                const float zonaY = r.getY() + 18.0f, zonaH = juce::jmax (8.0f, r.getHeight() - 22.0f);
                const float hNota = juce::jlimit (1.5f, 5.0f, zonaH / (float) rang);
                const double tick0 = midi::ticks (p, c.pos);   // 0.28: amb el mapa de tempo
                const bool mapa = ed::teCanvisTempo (p);
                const double spt = midi::segonsPerTick (p);
                for (auto& n : c.notes)
                {
                    const double a = mapa ? midi::segons (p, tick0 + (double) n.ini) : c.pos + spt * (double) n.ini;
                    const double b = mapa ? midi::segons (p, tick0 + (double) (n.ini + n.dur)) : c.pos + spt * (double) (n.ini + n.dur);
                    const bool dins = a >= c.iniciVisible() - 1e-9 && a < c.fiVisible();
                    const float xa = estat.x (a), xb = juce::jmax (xa + 1.5f, estat.x (juce::jmin (b, dins ? c.fiVisible() : b)));
                    if (xb < 0.0f || xa > (float) getWidth()) continue;
                    const float y = zonaY + zonaH - (float) (n.to - baix + 1) * zonaH / (float) rang;
                    g.setColour (dins ? color.withAlpha (0.55f + 0.45f * (float) n.vel / 127.0f) : color.withAlpha (0.18f));
                    g.fillRect (juce::Rectangle<float> (xa, y, xb - xa, hNota));
                }
            }
        }
        else if (s == nullptr)
        {
            // Finestra buida: ratlles en diagonal.
            g.setColour (color.withAlpha (0.12f));
            for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 10.0f)
                g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
        }
        else if (auto it = estat.ones.find (c.presa); it != estat.ones.end() && it->second != nullptr)
            pintaOna (g, c, *s, *it->second, r, color);

        const float yg = yGuany (c, r);
        if (c.fadeIn > 0.0 && ! c.midi)
        {
            const float xf = estat.x (c.iniciVisible() + c.fadeIn);
            juce::Path zona;
            zona.addTriangle (r.getX(), r.getBottom(), r.getX(), r.getY(), xf, r.getY());
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillPath (zona);
            g.setColour (tema::text);
            g.drawLine (r.getX(), r.getBottom(), xf, r.getY(), 1.5f);
            if (teSota (c.iniciVisible()))   // 0.31.1: el de sota fa el fade contrari (crossfade)
            {
                g.setColour (tema::text.withAlpha (0.55f));
                g.drawLine (r.getX(), r.getY(), xf, r.getBottom(), 1.2f);
            }
        }
        if (c.fadeOut > 0.0 && ! c.midi)
        {
            const float xf = estat.x (c.fiVisible() - c.fadeOut);
            juce::Path zona;
            zona.addTriangle (r.getRight(), r.getBottom(), r.getRight(), r.getY(), xf, r.getY());
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillPath (zona);
            g.setColour (tema::text);
            g.drawLine (xf, r.getY(), r.getRight(), r.getBottom(), 1.5f);
            if (teSota (c.fiVisible() - 1e-6))
            {
                g.setColour (tema::text.withAlpha (0.55f));
                g.drawLine (xf, r.getBottom(), r.getRight(), r.getY(), 1.2f);
            }
        }

        if ((c.guanyDb < -0.05 || manetes) && ! c.midi)
        {
            g.setColour (juce::Colours::white.withAlpha (manetes ? 0.8f : 0.45f));
            g.fillRect (juce::Rectangle<float> (r.getX(), yg - 0.5f, r.getWidth(), 1.0f));
        }

        if (ed::banderaVisible (p, c))
        {
            const float xb = estat.x (ed::puntSnap (p, c));
            g.setColour (tema::accent);
            g.fillRect (juce::Rectangle<float> (xb - 0.75f, r.getY(), 1.5f, r.getHeight()));
            juce::Path tri;
            tri.addTriangle (xb, r.getY(), xb + 10.0f, r.getY() + 4.5f, xb, r.getY() + 9.0f);
            g.fillPath (tri);
        }

        // 0.86: Elastic Audio: trossos més ràpids o més lents i els marcadors.
        if (! c.midi && s != nullptr && (mibase::elastic::actiu (c) || estat.eina == Eina::Elastic))
            pintaElastic (g, pista, indexClip, c, r);

        // Nom.
        g.setColour (actiu ? tema::text : tema::suau);
        g.setFont (dibuix::lletra (12.0f, true));
        const float xn = juce::jmax (r.getX(), 0.0f) + 8.0f;
        if (xn < r.getRight() - 24.0f)
        {
            juce::String nom = c.midi && mibase::esKit (t) ? "Bateria · "_ca + juce::String ((int) c.notes.size()) + (c.notes.size() == 1 ? " cop" : " cops")
                             : c.midi ? "MIDI · "_ca + juce::String ((int) c.notes.size()) + (c.notes.size() == 1 ? " nota" : " notes")
                             : (s != nullptr ? dibuix::utf8 (s->nom) : juce::String ("Finestra buida"));
            if (c.midi && estat.pianoRoll && estat.editorDe ({ pista, indexClip }) >= 0) nom += "  (Piano Roll)";
            if (c.mut) nom = "(silenciat) " + nom;
            if (mibase::elastic::actiu (c)) nom += "  · elàstic"_ca;   // 0.86
            const bool banderaAprop = ed::banderaVisible (p, c) && std::abs (estat.x (ed::puntSnap (p, c)) - xn) < 14.0f;
            g.drawText (nom, juce::Rectangle<float> (xn + (banderaAprop ? 12.0f : 0.0f), r.getY() + 3.0f, r.getRight() - xn - 6.0f, 16.0f),
                        juce::Justification::centredLeft, true);
        }

        // Silenciat: una X grossa i suau.
        if (c.mut)
        {
            g.setColour (tema::error.withAlpha (0.35f));
            g.drawLine (r.getX(), r.getY(), r.getRight(), r.getBottom(), 1.5f);
            g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY(), 1.5f);
        }
    }

    // Vora.
    g.setColour (triat ? tema::text : color.withAlpha (0.65f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, triat ? 2.0f : 1.0f);

    // Tisores: on tallarà.
    if (estat.eina == Eina::Tisores && tTisores > c.iniciVisible() && tTisores < c.fiVisible() && sobre.pista == pista && sobre.clip == indexClip)
    {
        const float x = estat.x (tTisores);
        g.setColour (tema::accent);
        const float guions[] = { 4.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (x, r.getY() - 3.0f, x, r.getBottom() + 3.0f), guions, 2, 2.0f);
    }

    if (manetes)
    {
        const float yg = yGuany (c, r);
        const float xfi = estat.x (c.iniciVisible() + c.fadeIn), xfo = estat.x (c.fiVisible() - c.fadeOut);
        const auto m = sobre.pista == pista && sobre.clip == indexClip ? sobre.maneta : Maneta::Cap;
        auto maneta = [&] (juce::Rectangle<float> z, bool destacada)
        {
            g.setColour (destacada ? tema::accent : tema::text);
            g.fillRect (z);
        };
        maneta ({ r.getX(), r.getBottom() - mida * 2, mida * 1.4f, mida * 2 }, m == Maneta::RetallInici);
        maneta ({ r.getRight() - mida * 1.4f, r.getBottom() - mida * 2, mida * 1.4f, mida * 2 }, m == Maneta::RetallFi);
        if (c.midi) return;
        maneta ({ xfi - mida * 0.7f, r.getY(), mida * 1.4f, mida * 1.4f }, m == Maneta::FadeIn);
        maneta ({ xfo - mida * 0.7f, r.getY(), mida * 1.4f, mida * 1.4f }, m == Maneta::FadeOut);
        const float xm = (r.getX() + r.getRight()) / 2.0f;
        g.setColour (m == Maneta::Guany ? tema::accent : tema::text);
        g.fillEllipse (xm - mida * 0.85f, yg - mida * 0.85f, mida * 1.7f, mida * 1.7f);
        g.setColour (tema::fons);
        g.fillEllipse (xm - mida * 0.35f, yg - mida * 0.35f, mida * 0.7f, mida * 0.7f);
    }
}

void VistaPistes::pintaFilaCarpeta (juce::Graphics& g, int fila)
{
    // Carpeta plegada (0.11): una sola fila amb els clips de totes les seves pistes, en franges fines.
    const auto& p = estat.projecte;
    const auto idCarpeta = p.pistes[(size_t) fila].carpeta;
    const auto membres = ed::pistesDeCarpeta (p, idCarpeta);
    if (membres.empty()) return;
    const float y0 = (float) estat.yPista (fila) + 5.0f, alt = (float) estat.altP (fila) - 10.0f;
    const float franja = alt / (float) membres.size();
    for (int m = 0; m < (int) membres.size(); ++m)
    {
        const auto& t = p.pistes[(size_t) membres[(size_t) m]];
        const auto col = EstatEstudi::colorPista (t);
        for (auto& c : t.clips)
        {
            auto r = juce::Rectangle<float> (estat.x (c.iniciVisible()), y0 + franja * (float) m,
                                             juce::jmax (2.0f, estat.x (c.fiVisible()) - estat.x (c.iniciVisible())), juce::jmax (2.0f, franja - 1.0f));
            if (r.getRight() < 0.0f || r.getX() > (float) getWidth()) continue;
            g.setColour (col.withAlpha (c.mut || t.mut ? 0.18f : 0.55f));
            g.fillRoundedRectangle (r, 2.0f);
        }
    }
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (11.0f));
    if (auto* c = ed::carpeta (const_cast<Projecte&> (p), idCarpeta))
        g.drawText (dibuix::utf8 (c->nom) + " · " + juce::String ((int) membres.size()) + " pistes (doble clic per desplegar)",
                    8, (int) y0, 400, 14, juce::Justification::centredLeft, true);
}

void VistaPistes::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    g.fillAll (tema::fons);

    // 0.17: fila del màster (no té clips).
    {
        // 0.27: diferenciat de les pistes: metall fosc amb ratlles daurades i el text «sortida general»
        const int y = estat.yMaster();
        const auto r = juce::Rectangle<int> (0, y, getWidth(), estat.altPista);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff24221c), 0.0f, (float) y, juce::Colour (0xff16150f), 0.0f, (float) r.getBottom(), false));
        g.fillRect (r);
        if (estat.masterTriat()) { g.setColour (tema::triat.withAlpha (0.5f)); g.fillRect (r); }
        g.setColour (tema::guitarra.withAlpha (0.05f));
        for (int x = -estat.altPista; x < getWidth(); x += 14)
            g.drawLine ((float) x, (float) r.getBottom(), (float) (x + estat.altPista), (float) y, 5.0f);
        g.setColour (tema::guitarra.withAlpha (0.55f));
        g.fillRect (0, y, getWidth(), 1);
        g.fillRect (0, y + estat.altPista - 2, getWidth(), 2);
        g.setColour (tema::guitarra.withAlpha (0.35f));
        g.setFont (dibuix::lletra (11.0f, true));
        g.drawText (dibuix::majuscules ("Sortida general"_ca), r.withTrimmedLeft (12), juce::Justification::centredLeft, false);
    }

    for (int i = 0; i < estat.numPistes(); ++i)
    {
        const int y = estat.yPista (i);
        if (estat.altDe (i) == 0 || y > getHeight() || y + estat.altP (i) < 0) continue;
        g.setColour (estat.pistaEsTriada (i) ? tema::triat : (i % 2 == 0 ? tema::fons : juce::Colour (0xff19191e)));
        if (estat.filaCarpeta (i)) g.setColour (juce::Colour (0xff1d1d23));
        g.fillRect (0, y, getWidth(), estat.altP (i));
        const auto& t = estat.projecte.pistes[(size_t) i];
        if (! estat.filaCarpeta (i) && ! mibase::esBus (t) && ! mibase::esAcords (t))
        {
            // 0.84: tota la fila, una mica tenyida del color de la pista (per distingir-les d'un cop d'ull)
            g.setColour (EstatEstudi::colorPista (t).withAlpha (0.075f));
            g.fillRect (0, y, getWidth(), estat.altP (i));
        }
        if (mibase::esAcords (t))
        {
            g.setColour (juce::Colour (0xffa98bff).withAlpha (0.05f));   // 0.36: la pista d'Acords
            g.fillRect (0, y, getWidth(), estat.altP (i));
            g.setColour (juce::Colour (0xffa98bff).withAlpha (0.5f));
            g.fillRect (0, y + estat.altP (i) - 2, getWidth(), 2);
        }
        if (mibase::esBus (t))
        {
            // 0.34: fila d'un grup o retorn: tenyida i ratllada (no hi van clips)
            const auto col = EstatEstudi::colorPista (t);
            g.setColour (col.withAlpha (0.07f));
            g.fillRect (0, y, getWidth(), estat.altP (i));
            g.setColour (col.withAlpha (0.05f));
            for (int x = -estat.altP (i); x < getWidth(); x += 14)
                g.drawLine ((float) x, (float) (y + estat.altP (i)), (float) (x + estat.altP (i)), (float) y, 4.0f);
            g.setColour (col.withAlpha (0.45f));
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText (dibuix::majuscules (t.tipus == "fx" ? "Retorn d'efectes"_ca : "Grup"_ca) + "  ·  " + dibuix::utf8 (t.nom),
                        juce::Rectangle<int> (12, y, getWidth() - 24, estat.altP (i)), juce::Justification::centredLeft, false);
            if (i == 0 || ! mibase::esBus (estat.projecte.pistes[(size_t) (i - 1)]))
            {
                g.setColour (tema::accent.withAlpha (0.7f));
                g.fillRect (0, y, getWidth(), 2);   // ratlla entre les pistes i els busos
            }
        }
        g.setColour (tema::linia.withAlpha (0.6f));
        g.fillRect (0, y + estat.altP (i) - 1, getWidth(), 1);
    }

    // Abans del començament (quan el zoom centrat hi arriba): més fosc.
    if (estat.iniciVista < 0.0)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, estat.x (0.0), h));
    }

    pintaGraella (g);
    if (dibuixaAcord && pistaAcord >= 0 && pistaAcord < estat.numPistes() && std::abs (acordT1 - acordT0) > 1.0e-6)
    {
        // 0.42: la finestra de l'acord que s'està dibuixant
        const float xa = estat.x (juce::jmin (acordT0, acordT1)), xb = estat.x (juce::jmax (acordT0, acordT1));
        const auto r = juce::Rectangle<float> (xa, (float) estat.yPista (pistaAcord) + 3.0f, xb - xa, (float) estat.altDe (pistaAcord) - 6.0f);
        g.setColour (juce::Colour (0xffb18cff).withAlpha (0.45f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (0xffb18cff));
        g.drawRoundedRectangle (r, 4.0f, 1.2f);
    }
    pintaBucleSobre (g, estat, h);

    for (int i = 0; i < estat.numPistes(); ++i)
    {
        const auto& t = estat.projecte.pistes[(size_t) i];
        if (estat.altDe (i) == 0) continue;
        if (estat.filaCarpeta (i)) { pintaFilaCarpeta (g, i); continue; }
        // En ordre: el de més amunt de la llista és el que sona i es dibuixa a sobre.
        for (int k = 0; k < (int) t.clips.size(); ++k) pintaClip (g, i, k, t.clips[(size_t) k]);

        // 0.46: un clip de patrons que no segueix la pista d'Acords (tot i que la pista sí): ratllat fi, de l'altra banda.
        if (t.segueixAcords)
            for (const auto& c : t.clips)
            {
                if (! c.midi || ! c.acordsPropis || c.blocs.empty()) continue;
                auto r = juce::Rectangle<float> (estat.x (c.iniciVisible()), (float) estat.yPista (i) + 5.0f, estat.x (c.fiVisible()) - estat.x (c.iniciVisible()), (float) estat.altP (i) - 10.0f);
                if (r.getRight() < 0.0f || r.getX() > w) continue;
                juce::Graphics::ScopedSaveState guarda (g);
                g.reduceClipRegion (r.toNearestInt());
                g.setColour (juce::Colours::black.withAlpha (0.38f));
                for (float x = r.getX() - r.getHeight(); x < r.getRight() + r.getHeight(); x += 9.0f)
                    g.drawLine (x, r.getY(), x + r.getHeight(), r.getBottom(), 1.6f);
            }

        // On dos clips es trepitgen: ratllat.
        for (int a = 0; a < (int) t.clips.size(); ++a)
            for (int b = a + 1; b < (int) t.clips.size(); ++b)
            {
                const double ta = juce::jmax (t.clips[(size_t) a].iniciVisible(), t.clips[(size_t) b].iniciVisible());
                const double tb = juce::jmin (t.clips[(size_t) a].fiVisible(), t.clips[(size_t) b].fiVisible());
                if (tb - ta <= 1.0e-6) continue;
                // 0.81: el crossfade curt entre dos trossos de preses del comp no és una trepitjada
                if (tb - ta <= ed::crossfadeComp + 1.0e-6 && ed::takeDe (t, t.clips[(size_t) a]) >= 0 && ed::takeDe (t, t.clips[(size_t) b]) >= 0) continue;
                auto r = juce::Rectangle<float> (estat.x (ta), (float) estat.yPista (i) + 5.0f, estat.x (tb) - estat.x (ta), (float) estat.altP (i) - 10.0f);
                if (r.getRight() < 0.0f || r.getX() > w) continue;
                juce::Graphics::ScopedSaveState guarda (g);
                g.reduceClipRegion (r.toNearestInt());
                g.setColour (juce::Colours::black.withAlpha (0.18f));
                g.fillRect (r);
                g.setColour (juce::Colours::white.withAlpha (0.28f));
                for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 7.0f)
                    g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.2f);
                g.setColour (juce::Colours::white.withAlpha (0.6f));
                g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
                g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
                // 0.34: els fades del clip de sota també es veuen (abans el de dalt els tapava)
                const auto& sota = t.clips[(size_t) a];
                if (! sota.midi)
                {
                    g.setColour (juce::Colour (0xffffd27a).withAlpha (0.9f));
                    if (sota.fadeOut > 0.0)
                        g.drawLine (estat.x (sota.fiVisible() - sota.fadeOut), r.getY(), estat.x (sota.fiVisible()), r.getBottom(), 1.6f);
                    if (sota.fadeIn > 0.0)
                        g.drawLine (estat.x (sota.iniciVisible()), r.getBottom(), estat.x (sota.iniciVisible() + sota.fadeIn), r.getY(), 1.6f);
                }
            }
    }

    for (int i = 0; i < estat.numPistes(); ++i)   // 0.81: les subpistes de les preses
        if (estat.numLanes (i) > 0) pintaTakes (g, i);

    // Tros triat (requadre en mode «només el que queda dins»).
    if (estat.rang.actiu)
    {
        const auto& rg = estat.rang;
        auto r = juce::Rectangle<float> (estat.x (rg.t0), (float) estat.yPista (rg.pistaDe), estat.x (rg.t1) - estat.x (rg.t0),
                                         (float) (estat.yPista (rg.pistaFins + 1) - estat.yPista (rg.pistaDe)));
        g.setColour (tema::accent.withAlpha (0.16f));
        g.fillRect (r);
        g.setColour (tema::accent);
        g.drawRect (r, 1.5f);
    }

    // Requadre mentre s'arrossega.
    if (mode == Mode::Requadre && puntRequadre != inici)
    {
        const auto r = juce::Rectangle<int> (inici, puntRequadre).toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRect (r);
        juce::Path p;
        p.addRectangle (r);
        juce::Path discontinu;
        const float guions[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (discontinu, p, guions, 2);
        g.setColour (tema::text.withAlpha (0.8f));
        g.fillPath (discontinu);
    }

    // Llapis: la finestra que es crearà.
    if (mode == Mode::Llapis && lloc0.pista >= 0)
    {
        const double a = juce::jmin (tLlapis, t0), b = juce::jmax (tLlapis, t0);
        const double fi = b - a < 1e-6 ? a + ed::segonsPerCompas (estat.projecte) : b;
        auto r = juce::Rectangle<float> (estat.x (a), (float) estat.yPista (lloc0.pista) + 5.0f, estat.x (fi) - estat.x (a), (float) estat.altP (lloc0.pista) - 10.0f);
        g.setColour (tema::accent.withAlpha (0.18f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (tema::accent);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.5f);
    }

    // Cola: línia del primer clip al ratolí.
    if (mode == Mode::Cola)
    {
        g.setColour (tema::accent);
        g.drawArrow (juce::Line<float> (inici.toFloat(), puntCola.toFloat()), 2.0f, 10.0f, 10.0f);
    }

    {
        const int y = estat.yPista (estat.numPistes());
        auto r = juce::Rectangle<float> (8.0f, (float) y + 6.0f, juce::jmin (w - 16.0f, 300.0f), 32.0f);
        const bool destacat = sobre.pistaNova || filaDeixar >= estat.numPistes();
        juce::Path p;
        p.addRoundedRectangle (r, 8.0f);
        juce::Path discontinu;
        const float guions[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (discontinu, p, guions, 2);
        g.setColour (destacat ? tema::accent : tema::linia2);
        g.fillPath (discontinu);
        g.setColour (destacat ? tema::text : tema::suau);
        g.setFont (dibuix::lletra (13.0f));
        g.drawText (estat.numPistes() == 0 ? "+ Pista nova  (o arrossega aquí un fitxer d'àudio)"_ca : "+ Pista nova"_ca,
                    r.reduced (12.0f, 0.0f), juce::Justification::centredLeft, true);
    }

    if (filaDeixar >= -1)
    {
        const int fila = juce::jlimit (0, estat.numPistes(), filaDeixar);
        g.setColour (tema::accent.withAlpha (0.12f));
        g.fillRect (0, estat.yPista (fila), getWidth(), fila < estat.numPistes() ? estat.altP (fila) : 44);
    }

    // Gravant: la zona que s'està gravant, a la pista amb el botó encès.
    // 0.81: gravant en bucle, després de tornar a l'inici, la zona va de l'inici del bucle al capçal
    double desDeGrav = estat.cursorGravacio;
    if (estat.transport == 3 && estat.capcal < desDeGrav && estat.projecte.bucle.marcat && estat.projecte.bucle.actiu)
        desDeGrav = ed::iniciBucle (estat.projecte);
    if (estat.transport == 3 && estat.capcal > desDeGrav)
    {
        for (int i = 0; i < estat.numPistes(); ++i)
        {
            if (! estat.projecte.pistes[(size_t) i].grava || estat.altDe (i) == 0) continue;
            auto r = juce::Rectangle<float> (estat.x (desDeGrav), (float) estat.yPista (i) + 5.0f,
                                             estat.x (estat.capcal) - estat.x (desDeGrav), (float) estat.altP (i) - 10.0f);
            g.setColour (vintage::ledVermell.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (vintage::ledVermell.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.5f);
            g.setFont (dibuix::lletra (12.0f, true));
            g.drawText ("Gravant", r.reduced (10.0f, 4.0f), juce::Justification::topLeft, false);
        }
    }

    // 0.72: pre-roll: una franja discreta fins on començarà la gravació, a la pista armada.
    if (estat.transport == 2 && estat.capcal < estat.cursorGravacio)
    {
        for (int i = 0; i < estat.numPistes(); ++i)
        {
            if (! estat.projecte.pistes[(size_t) i].grava || estat.altDe (i) == 0) continue;
            auto r = juce::Rectangle<float> (estat.x (estat.capcal), (float) estat.yPista (i) + 5.0f,
                                             estat.x (estat.cursorGravacio) - estat.x (estat.capcal), 16.0f);
            g.setColour (tema::accent.withAlpha (0.22f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (tema::accent);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText ("Pre-roll", r.reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
            g.fillRect (juce::Rectangle<float> (estat.x (estat.cursorGravacio) - 1.0f, (float) estat.yPista (i) + 3.0f, 2.0f, (float) estat.altP (i) - 6.0f));
        }
    }

    // 1.16: on anirà el Ctrl+V (el requadre fet després de copiar): una ratlla discontínua a la pista
    if (estat.destiEnganxa.actiu && ! estat.portaretalls.buit() && estat.altDe (estat.destiEnganxa.pista) > 0)
    {
        const float xd = estat.x (estat.destiEnganxa.t), yd = (float) estat.yPista (estat.destiEnganxa.pista);
        const float ad = (float) estat.altDe (estat.destiEnganxa.pista);
        g.setColour (tema::accent);
        const float guions[] = { 4.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (xd, yd + 2.0f, xd, yd + ad - 2.0f), guions, 2, 2.0f);   // 1.24: sense l'etiqueta «Ctrl+V»
    }

    pintaCapcal (g, estat.x (estat.capcal), h, estat.transport);
}

void VistaPistes::mouseMove (const juce::MouseEvent& e)
{
    if (const auto [pl, kl] = estat.laneA (e.y); pl >= 0 && estat.triantFantasma < 0)   // 0.81
    {
        std::pair<double, double> z;
        const int v = voraZona (pl, kl, (float) e.x, z);
        setMouseCursor (v == -1 || v == 1 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::IBeamCursor);
        if (sobre.pista >= 0 || sobre.clip >= 0) { sobre = {}; repaint(); }
        return;
    }
    if (estat.triantFantasma >= 0)
    {
        static const juce::MouseCursor cursorFantasma = []
        {
            juce::Image im (juce::Image::ARGB, 28, 28, true);
            juce::Graphics g (im);
            dibuix::pintaIcona (g, dibuix::Icona::Fantasma, { 2.0f, 2.0f, 24.0f, 24.0f }, vintage::ledBlau, 2.0f, juce::Colours::black.withAlpha (0.5f));
            return juce::MouseCursor (im, 14, 14);
        }();
        setMouseCursor (cursorFantasma);
        return;
    }
    const auto l = llocA (e.getPosition());
    const double tt = estat.eina == Eina::Tisores ? tEina (estat.t ((float) e.x)) : -1.0;
    if (l.pista != sobre.pista || l.clip != sobre.clip || l.maneta != sobre.maneta || l.pistaNova != sobre.pistaNova || std::abs (tt - tTisores) > 1e-9)
    {
        sobre = l;
        tTisores = tt;
        repaint();
    }

    if (estat.eina == Eina::Elastic)   // 0.86
    {
        const auto le = elasticA (e.getPosition());
        if (le.pista != sobreElastic.pista || le.clip != sobreElastic.clip || le.zona != sobreElastic.zona || le.marcador != sobreElastic.marcador)
        {
            sobreElastic = le;
            repaint();
        }
        setMouseCursor (l.pistaNova ? juce::MouseCursor::PointingHandCursor
                        : le.zona == -1 || le.zona == 1 || le.zona == 2 || le.zona == 3 ? juce::MouseCursor::LeftRightResizeCursor
                        : cursor (estat.eina));
        return;
    }
    if (estat.eina != Eina::Fletxa)
    {
        setMouseCursor (l.pistaNova ? juce::MouseCursor::PointingHandCursor : cursor (estat.eina));
        return;
    }
    if (e.mods.isShiftDown() && ! e.mods.isCommandDown() && l.pista >= 0)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);   // 0.32: amb Maj només se selecciona
        return;
    }

    switch (l.maneta)
    {
        case Maneta::RetallInici:
        case Maneta::RetallFi:
        case Maneta::Bandera:
        case Maneta::FadeIn:
        case Maneta::FadeOut:   setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case Maneta::Guany:     setMouseCursor (juce::MouseCursor::UpDownResizeCursor); break;
        case Maneta::Cap:       setMouseCursor (l.clip >= 0 && estat.clipTriat (l.pista, l.clip) ? juce::MouseCursor::DraggingHandCursor
                                                            : (l.pistaNova ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor)); break;
    }
}

void VistaPistes::menuAcords (int pista, int clip, double t)
{
    // 0.36: els acords de la tonalitat (tríades i setenes), escriure'n un, o esborrar-lo
    namespace hm = mibase::harmonia;
    const auto ton = hm::tonalitatEfectiva (estat.projecte);
    const auto triades = hm::acordsDeTonalitat (ton, false), setenes = hm::acordsDeTonalitat (ton, true);
    juce::PopupMenu m, m7;
    m.addSectionHeader ("Acords de "_ca + juce::String::fromUTF8 (hm::nomTonalitat (ton).c_str()));
    for (int k = 0; k < (int) triades.size(); ++k) m.addItem (1 + k, juce::String::fromUTF8 (triades[(size_t) k].nom.c_str()));
    for (int k = 0; k < (int) setenes.size(); ++k) m7.addItem (20 + k, juce::String::fromUTF8 (setenes[(size_t) k].nom.c_str()));
    m.addSubMenu ("Amb setena"_ca, m7);
    m.addSeparator();
    m.addItem (40, "Escriu un acord…"_ca);
    if (clip >= 0) { m.addSeparator(); m.addItem (41, "Esborra'l"_ca); }
    juce::Component::SafePointer<VistaPistes> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, pista, clip, t, triades, setenes] (int r)
    {
        if (jo == nullptr || r <= 0) return;
        auto aplica = [jo, pista, clip, t] (const std::string& nom)
        {
            if (jo == nullptr || pista >= jo->estat.numPistes()) return;
            jo->comencaCanvi();
            jo->restaura();
            auto& p = jo->estat.projecte;
            if (clip >= 0 && clip < (int) p.pistes[(size_t) pista].clips.size())
            {
                if (mibase::harmonia::llegeixAcord (nom).buit()) return;
                { p.pistes[(size_t) pista].clips[(size_t) clip].acord = nom; p.pistes[(size_t) pista].clips[(size_t) clip].dubtos = false; }   // 0.87: revisat
            }
            else
            {
                const auto tros = ed::trosAcordNou (p, t);   // 0.37: des del temps on cliques
                ed::posaAcord (p, tros.first, tros.second, nom);
            }
            jo->canviFet = true;
            jo->acabaCanvi ("Acord: "_ca + juce::String::fromUTF8 (mibase::harmonia::nomPad (mibase::harmonia::llegeixAcord (nom)).c_str()));
        };
        if (r >= 1 && r < 20) aplica (triades[(size_t) (r - 1)].nom);
        else if (r >= 20 && r < 40) aplica (setenes[(size_t) (r - 20)].nom);
        else if (r == 41)
        {
            jo->comencaCanvi();
            jo->restaura();
            auto& cl = jo->estat.projecte.pistes[(size_t) pista].clips;
            if (clip < (int) cl.size()) cl.erase (cl.begin() + clip);
            jo->estat.capTriat();
            jo->canviFet = true;
            jo->acabaCanvi ("Acord esborrat"_ca);
        }
        else if (r == 40)
        {
            jo->dialegAcord = std::make_unique<DialegText> ("Acord"_ca, "Escriu l'acord (Am, G7, C/E, Fmaj7, Dsus4…):"_ca, "D'acord"_ca,
                [] (const juce::String& x) { return mibase::harmonia::llegeixAcord (x.trim().toStdString()).buit() ? "No l'entenc: prova «Am», «G7» o «C/E»."_ca : juce::String(); },
                [aplica] (const juce::String& x) { aplica (x.trim().toStdString()); });
            DialegText::mostra (*jo, jo->dialegAcord);
        }
    });
}

void VistaPistes::obreFinestraAcords (int pista, int clip, double t, juce::Point<int> on, double fi)
{
    // 0.37: el llapis (o doble clic) a la pista d'Acords: mini Chord Pad + constructor d'acords
    const auto& cl = estat.projecte.pistes[(size_t) pista].clips;
    const std::string inicial = clip >= 0 && clip < (int) cl.size() ? cl[(size_t) clip].acord : ed::acordA (estat.projecte, t);
    juce::Component::SafePointer<VistaPistes> jo (this);
    auto f = std::make_unique<FinestraAcords> (estat, pista, inicial,
        [jo, pista, clip, t, fi] (const std::string& nom)
        {
            if (jo == nullptr || pista >= jo->estat.numPistes()) return;
            jo->comencaCanvi();
            jo->restaura();
            auto& p = jo->estat.projecte;
            auto& clips = p.pistes[(size_t) pista].clips;
            if (clip >= 0 && clip < (int) clips.size()) { clips[(size_t) clip].acord = nom; clips[(size_t) clip].dubtos = false; }   // 0.87: revisat
            else if (fi > t + 0.02) ed::posaAcord (p, t, fi, nom);   // 0.42: el tros que s'ha dibuixat
            else
            {
                const auto tros = ed::trosAcordNou (p, t);
                ed::posaAcord (p, tros.first, tros.second, nom);
            }
            jo->canviFet = true;
            jo->acabaCanvi ("Acord: "_ca + juce::String::fromUTF8 (mibase::harmonia::nomPad (mibase::harmonia::llegeixAcord (nom)).c_str()));
        },
        [jo] (const std::vector<int>& notes) { if (jo != nullptr && jo->onEscoltaNotes) jo->onEscoltaNotes (notes); });
    juce::CallOutBox::launchAsynchronously (std::move (f), localAreaToGlobal (juce::Rectangle<int> (on.x - 4, on.y - 4, 8, 8)), nullptr);
}

void VistaPistes::deixaAcord (juce::Point<int> on)
{
    // 0.36: un acord arrossegat del Chord Pad (o de la llista de la tonalitat): a la pista d'Acords, al compàs on es deixa
    filaDeixar = -2;
    const auto nom = estat.segell.nom.trim().toStdString();
    const long long durada = estat.segell.durada;
    estat.segell = {};
    const int fila = estat.pistaA (on.y);
    if (fila < 0 || fila >= estat.numPistes() || ! mibase::esAcords (estat.projecte.pistes[(size_t) fila]))
    {
        estat.info = "Els acords es deixen a la pista d'Acords (o al Piano Roll)"_ca;
        estat.avisa();
        repaint();
        return;
    }
    comencaCanvi();
    restaura();
    auto& p = estat.projecte;
    const double t = juce::jmax (0.0, estat.t ((float) on.x));
    const auto tros = ed::trosAcordNou (p, t);   // 0.37: comença al temps on es deixa i dura el que diu el Chord Pad
    const double a = tros.first;
    const double llarg = durada > 0 ? midi::segons (p, midi::ticks (p, a) + (double) durada) - a : tros.second - a;
    if (ed::posaAcord (p, a, a + juce::jmax (0.05, llarg), nom) < 0)
    {
        estat.info = "No entenc l'acord «"_ca + juce::String::fromUTF8 (nom.c_str()) + "»"_ca;
        estat.avisa();
        repaint();
        return;
    }
    canviFet = true;
    acabaCanvi ("Acord a la pista d'Acords: "_ca + juce::String::fromUTF8 (nom.c_str()));
}

void VistaPistes::menuPistaNova (juce::Component& on, std::function<void (const juce::String&, int)> tria)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Pista nova");
    m.addItem (1, "Àudio mono"_ca);
    m.addItem (2, "Àudio estèreo"_ca);
    m.addSeparator();
    // 0.39: tot són pistes d'instrument; només canvia amb quin instrument comencen (després es pot canviar).
    m.addItem (10, "Pista d'instrument (sinte, General MIDI, VST3…)"_ca);
    m.addItem (11, "Pista d'instrument amb kit de bateria"_ca);
    m.addItem (14, "Pista d'instrument amb samplejador"_ca);
    m.addSeparator();
    m.addItem (12, "Pista d'acords (la guia de la cançó)"_ca);   // 0.36 (només n'hi ha una: si ja hi és, la tria)
    m.addItem (15, "Grup"_ca);
    m.addItem (13, "Retorn d'efectes (FX)"_ca);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&on).withMousePosition(), [tria] (int r)
    {
        if (r == 12) tria ("acords", 0);
        else if (r == 15) tria ("bus", 2);
        else if (r == 13) tria ("fx", 2);
        if (r == 1) tria ("audio", 1);
        else if (r == 2) tria ("audio", 2);
        else if (r == 10) tria ("midi", 2);
        else if (r == 11) tria ("bateria", 2);
        else if (r == 14) tria ("sampler", 2);
    });
}

void VistaPistes::menuClip (int pista, int clip, double t)
{
    const auto& clip0 = estat.projecte.pistes[(size_t) pista].clips[(size_t) clip];
    const auto* s = ed::presa (estat.projecte, clip0.presa);
    const bool unic = estat.triats.size() == 1;
    const bool molts = estat.triats.size() > 1;

    juce::PopupMenu m;
    if (clip0.midi)
    {
        m.addItem (20, "Obre al Piano Roll   (doble clic)"_ca);
        m.addSeparator();
    }
    else if (s != nullptr)
    {
        m.addItem (21, "Obre al Vocal Editor"_ca + (mibase::teVeu (estat.projecte.pistes[(size_t) pista]) ? "   (doble clic)"_ca : juce::String()));
        // 0.28: el tros (el clip o, si n'hi ha, el que hi ha dins el requadre) com un sample nou
        const bool ambRang = estat.rang.actiu && pista >= estat.rang.pistaDe && pista <= estat.rang.pistaFins;
        m.addItem (22, ambRang ? "Envia el tros triat al samplejador (pista nova)"_ca : "Envia al samplejador (pista nova)"_ca);
        m.addItem (23, ambRang ? "Envia el tros triat a la biblioteca"_ca : "Envia a la biblioteca"_ca);
        m.addSeparator();
    }
    m.addItem (8, "Copia   (Ctrl+C)");
    m.addItem (1, molts ? "Duplica els clips   (Ctrl+D)" : "Duplica   (Ctrl+D)");
    m.addItem (2, molts ? "Treu els clips   (Supr)" : "Treu   (Supr)");
    m.addItem (6, clip0.mut ? "Torna a fer sonar   (M)" : "Silencia   (M)");
    m.addItem (7, "Talla aquí   (tisores)"_ca, unic && t > clip0.iniciVisible() && t < clip0.fiVisible());
    m.addSeparator();
    if (! clip0.midi)
    {
        m.addItem (3, "Posa la bandera del primer temps aquí"_ca, unic && s != nullptr);
        m.addItem (4, "Treu la bandera", unic && s != nullptr && s->primer >= 0.0);
        m.addSeparator();
        m.addItem (5, "Treu els fades i el volum del clip", unic);
        m.addItem (24, "Canvia el nom de l'àudio…"_ca, unic && s != nullptr);   // 1.7: al mateix lloc
    }
    m.addItem (9, "Treu el color propi", clip0.rgb != 0);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, pista, clip, t] (int r)
    {
        if (r == 0 || pista >= estat.numPistes() || clip >= (int) estat.projecte.pistes[(size_t) pista].clips.size()) return;
        if (r == 8) { estat.portaretalls = ed::copiaClips (estat.projecte, estat.triats); estat.info = "Copiat"; estat.avisa(); return; }
        if (r == 20) { if (onObreMidi) onObreMidi (pista, clip); return; }
        if (r == 21) { if (onObreVeu) onObreVeu (pista, clip); return; }
        if (r == 22 || r == 23) { if (onEnviaSampler) onEnviaSampler (pista, clip, r == 23); return; }
        if (r == 24)
        {
            const auto& c = estat.projecte.pistes[(size_t) pista].clips[(size_t) clip];
            const auto rc = rectClip (pista, c);
            const float xn = juce::jmax (rc.getX(), 0.0f) + 4.0f;
            const auto zona = juce::Rectangle<float> (xn, rc.getY() + 1.0f, juce::jmax (140.0f, juce::jmin (260.0f, rc.getRight() - xn)), 20.0f).toNearestInt();
            if (onCanviaNomPresa && ! c.presa.empty()) onCanviaNomPresa (c.presa, zona);
            return;
        }
        comencaCanvi();
        restaura();
        auto& c = estat.projecte.pistes[(size_t) pista].clips[(size_t) clip];
        switch (r)
        {
            case 1: estat.triats = ed::duplicaTriats (estat.projecte, estat.triats); break;
            case 2: ed::treuTriats (estat.projecte, estat.triats); estat.capTriat(); break;
            case 3: ed::posaBandera (estat.projecte, c, t); break;
            case 4: ed::posaBandera (estat.projecte, c, -1.0); break;
            case 5: c.fadeIn = c.fadeOut = 0.0; c.guanyDb = 0.0; break;
            case 6:
            {
                const bool nou = ! c.mut;
                for (auto& ref : estat.triats) if (auto* k = estat.clip (ref)) k->mut = nou;
                break;
            }
            case 7: ed::talla (estat.projecte, pista, clip, tEina (t)); estat.capTriat(); break;
            case 9: for (auto& ref : estat.triats) if (auto* k = estat.clip (ref)) k->rgb = 0; break;
            default: break;
        }
        acabaCanvi();
    });
}

// ---- 0.81: subpistes de preses (takes) i comping ----
void VistaPistes::pintaTakes (juce::Graphics& g, int pista)
{
    const auto& p = estat.projecte;
    const auto& t = p.pistes[(size_t) pista];
    const auto zones = ed::zonesTakes (p, pista);
    const auto col = EstatEstudi::colorPista (t);
    const int h = estat.altLane();
    const float w = (float) getWidth();
    for (int k = 0; k < estat.numLanes (pista) && k < (int) t.takes.size(); ++k)
    {
        const int y = estat.yLane (pista, k);
        if (y > getHeight() || y + h < 0) continue;
        g.setColour (juce::Colour (0xff131317));
        g.fillRect (0, y, getWidth(), h);
        g.setColour (col.withAlpha (0.05f));   // 0.84
        g.fillRect (0, y, getWidth(), h);
        g.setColour (col.withAlpha (0.25f));
        g.fillRect (0, y, 3, h);
        g.setColour (tema::linia.withAlpha (0.4f));
        g.fillRect (0, y + h - 1, getWidth(), 1);

        const auto& tk = t.takes[(size_t) k];
        auto r = juce::Rectangle<float> (estat.x (tk.iniciVisible()), (float) y + 3.0f,
                                         estat.x (tk.fiVisible()) - estat.x (tk.iniciVisible()), (float) h - 6.0f);
        const bool sona = k < (int) zones.size() && ! zones[(size_t) k].empty();
        if (r.getRight() >= 0.0f && r.getX() <= w)
        {
            g.setColour (col.withAlpha (0.08f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (col.withAlpha (0.35f));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            const auto* s = ed::presa (p, tk.presa);
            auto it = estat.ones.find (tk.presa);
            const bool ambOna = s != nullptr && it != estat.ones.end() && it->second != nullptr;
            if (ambOna)
            {
                juce::Graphics::ScopedSaveState guarda (g);
                g.reduceClipRegion (r.toNearestInt());
                pintaOna (g, tk, *s, *it->second, r, tema::suau.withAlpha (0.55f));
            }
            // on sona aquesta presa al comp: ressaltat amb el color de la pista
            if (k < (int) zones.size())
                for (auto z : zones[(size_t) k])
                {
                    auto rz = juce::Rectangle<float> (estat.x (z.first), r.getY(), estat.x (z.second) - estat.x (z.first), r.getHeight());
                    if (rz.getRight() < 0.0f || rz.getX() > w) continue;
                    g.setColour (col.withAlpha (0.30f));
                    g.fillRect (rz);
                    if (ambOna)
                    {
                        juce::Graphics::ScopedSaveState guarda (g);
                        g.reduceClipRegion (rz.toNearestInt());
                        pintaOna (g, tk, *s, *it->second, r, col.brighter (0.35f));
                    }
                    g.setColour (col);
                    g.drawRect (rz, 1.5f);
                }
        }
        // l'etiqueta, sempre a la vista
        auto et = juce::Rectangle<float> (juce::jlimit (6.0f, juce::jmax (6.0f, w - 80.0f), r.getX() + 6.0f), (float) y + 4.0f, 70.0f, 15.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (et, 3.0f);
        g.setColour (sona ? col.brighter (0.4f) : tema::suau);
        g.setFont (dibuix::lletra (10.5f, true));
        g.drawText ("Presa "_ca + juce::String (k + 1), et.reduced (5.0f, 0.0f), juce::Justification::centredLeft, false);
    }

    // el tros que s'està triant (o la vora que es mou)
    if ((mode == Mode::CompTria || mode == Mode::CompVora) && compPista == pista && compTakeIdx >= 0 && compTakeIdx < estat.numLanes (pista))
    {
        const double a = juce::jmin (compA, compB), b = juce::jmax (compA, compB);
        const int y = estat.yLane (pista, compTakeIdx);
        auto r = juce::Rectangle<float> (estat.x (a), (float) y + 2.0f, juce::jmax (1.0f, estat.x (b) - estat.x (a)), (float) h - 4.0f);
        g.setColour (tema::accent.withAlpha (0.22f));
        g.fillRect (r);
        g.setColour (tema::accent);
        g.drawRect (r, 1.5f);
        // i a la pista principal, on anirà
        auto rp = juce::Rectangle<float> (r.getX(), (float) estat.yPista (pista) + 5.0f, r.getWidth(), (float) estat.altP (pista) - 10.0f);
        g.setColour (tema::accent.withAlpha (0.12f));
        g.fillRect (rp);
    }
}

int VistaPistes::voraZona (int pista, int take, float x, std::pair<double, double>& zona) const
{
    const auto zones = ed::zonesTakes (estat.projecte, pista);
    if (take < 0 || take >= (int) zones.size()) return 2;
    for (auto z : zones[(size_t) take])
    {
        const float xa = estat.x (z.first), xb = estat.x (z.second);
        const float marge = juce::jmin (6.0f, (xb - xa) / 3.0f);
        if (std::abs (x - xa) <= marge) { zona = z; return -1; }
        if (std::abs (x - xb) <= marge) { zona = z; return 1; }
        if (x > xa && x < xb) { zona = z; return 0; }
    }
    return 2;
}

bool VistaPistes::mouseDownLane (const juce::MouseEvent& e)
{
    const auto [pista, k] = estat.laneA (e.y);
    if (pista < 0) return false;
    grabKeyboardFocus();
    const double t = estat.t ((float) e.x);
    if (e.mods.isPopupMenu()) { menuLane (pista, k, t); return true; }
    if (estat.pistaTriada != pista) { estat.pistaTriada = pista; estat.avisa(); }
    compPista = pista;
    compTakeIdx = k;
    inici = e.getPosition();
    std::pair<double, double> z;
    const int v = voraZona (pista, k, (float) e.x, z);
    if (v == -1 || v == 1)
    {
        mode = Mode::CompVora;
        compVoraEsq = v == -1;
        compZona0 = z;
        compA = z.first;
        compB = z.second;
    }
    else
    {
        mode = Mode::CompTria;
        compA = compB = tEina (t);
    }
    repaint();
    return true;
}

void VistaPistes::menuLane (int pista, int take, double t)
{
    std::pair<double, double> z { 0.0, 0.0 };
    const bool dins = voraZona (pista, take, estat.x (t), z) != 2;
    juce::PopupMenu m;
    m.addSectionHeader ("Presa "_ca + juce::String (take + 1));
    m.addItem (1, "Fes sonar tota la presa   (doble clic)"_ca);
    m.addItem (2, "Treu aquest tros del comp"_ca, dins);
    m.addSeparator();
    m.addItem (3, "Plega les preses"_ca);
    m.addItem (4, "Consolida el comp: un àudio nou amb els trossos triats"_ca);
    m.addItem (6, "Print: un àudio nou amb els efectes aplicats"_ca);
    m.addSeparator();
    m.addItem (5, "Esborra aquesta presa"_ca);
    juce::Component::SafePointer<VistaPistes> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, pista, take, z] (int r)
    {
        if (jo == nullptr || r <= 0) return;
        auto& estat = jo->estat;
        if (pista >= estat.numPistes()) return;
        auto& p = estat.projecte;
        const auto nom = "Presa "_ca + juce::String (take + 1);
        if (r == 1)
        {
            estat.desfes.abans (p);
            if (ed::compTakeSencera (p, pista, take)) estat.canviat ("Comp: "_ca + nom + " sencera");
        }
        else if (r == 2)
        {
            estat.desfes.abans (p);
            ed::treuDelComp (p, pista, z.first, z.second);
            estat.canviat ("Comp: tret un tros de la "_ca + nom);
        }
        else if (r == 3)
        {
            p.pistes[(size_t) pista].takesObertes = false;
            estat.canviat();
        }
        else if (r == 4)
        {
            if (jo->onConsolidaComp) jo->onConsolidaComp (pista);
        }
        else if (r == 6)
        {
            if (jo->onPrint) jo->onPrint (pista);
        }
        else if (r == 5)
        {
            estat.desfes.abans (p);
            ed::treuTake (p, pista, take);
            estat.canviat ("Esborrada la "_ca + nom + " (el fitxer es conserva)");
        }
    });
}

void VistaPistes::mouseDown (const juce::MouseEvent& e)
{
    if (estat.triantFantasma >= 0)
    {
        // 0.12: el clip clicat es veu (o es deixa de veure) en fantasma al Piano Roll.
        const auto l = llocA (e.getPosition());
        const int ei = estat.triantFantasma;
        estat.triantFantasma = -1;
        setMouseCursor (cursor (estat.eina));
        if (l.pista >= 0 && l.clip >= 0 && ei < (int) estat.editors.size())
        {
            auto& fs = estat.editors[(size_t) ei].fantasmes;
            const auto clau = estat.projecte.pistes[(size_t) l.pista].id + "#" + std::to_string (l.clip);
            if (auto it = std::find (fs.begin(), fs.end(), clau); it != fs.end()) { fs.erase (it); estat.info = "Fantasma tret"; }
            else { fs.push_back (clau); estat.info = "Clip en fantasma al Piano Roll"; }
        }
        estat.avisa();
        return;
    }
    if (mouseDownLane (e)) return;   // 0.81: subpista d'una presa
    grabKeyboardFocus();
    inici = e.getPosition();
    rang0 = estat.rang;   // 0.29: per si el clic és per arrossegar el tros triat al samplejador
    lloc0 = llocA (inici);
    t0 = estat.t ((float) e.x);
    mode = Mode::Res;

    if (lloc0.pistaNova)
    {
        menuPistaNova (*this, [this] (const juce::String& tipus, int canals) { if (onPistaNova) onPistaNova (tipus, canals); });
        return;
    }

    // 0.36: la pista d'Acords: botó dret o llapis = menú d'acords; la resta d'eines (fletxa, tisores, goma) com sempre
    if (lloc0.pista >= 0 && lloc0.pista < estat.numPistes() && mibase::esAcords (estat.projecte.pistes[(size_t) lloc0.pista])
        && ! e.mods.isPopupMenu() && estat.eina == Eina::Llapis)   // 0.46: el botó dret ja no obre el menú d'acords
    {
        if (lloc0.clip >= 0 && ! estat.clipTriat (lloc0.pista, lloc0.clip)) estat.triaClip (lloc0.pista, lloc0.clip);
        estat.pistaTriada = lloc0.pista;
        mode = Mode::Res;
        estat.avisa();
        if (e.mods.isPopupMenu()) menuAcords (lloc0.pista, lloc0.clip, juce::jmax (0.0, estat.t ((float) e.x)));
        else if (lloc0.clip >= 0) obreFinestraAcords (lloc0.pista, lloc0.clip, juce::jmax (0.0, estat.t ((float) e.x)), e.getPosition());   // 0.37
        else
        {
            // 0.42: en un lloc buit, primer es dibuixa la finestra (arrossegant) i en deixar anar es demana l'acord
            dibuixaAcord = true;
            pistaAcord = lloc0.pista;
            acordT0 = acordT1 = juce::jmax (0.0, ed::enganxa (estat.projecte, estat.t ((float) e.x), estat.projecte.snap));
        }
        return;
    }

    // 0.34: la fila d'un grup o retorn: només es tria (no s'hi fan clips, talls ni requadres)
    if (lloc0.pista >= 0 && lloc0.pista < estat.numPistes() && mibase::esBus (estat.projecte.pistes[(size_t) lloc0.pista]))
    {
        estat.capTriat();
        estat.pistesTriades.clear();
        estat.pistaTriada = lloc0.pista;
        mode = Mode::Res;
        estat.avisa();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        // 0.46: el botó dret torna sempre a la fletxa, també a sobre d'un clip (abans hi obria un menú).
        estat.eina = Eina::Fletxa;
        estat.info = "Fletxa";
        estat.avisa();
        return;
    }

    switch (estat.eina)
    {
        case Eina::Fletxa:
            mouseDownFletxa (e);
            return;

        case Eina::Llapis:
            if (lloc0.pista < 0) return;
            estat.pistaTriada = lloc0.pista;
            estat.capTriat();
            mode = Mode::Llapis;
            t0 = tLlapis = tEina (t0);
            estat.avisa();
            return;

        case Eina::Goma:
            comencaCanvi();
            mode = Mode::Goma;
            mouseDrag (e);
            return;

        case Eina::Tisores:
            if (lloc0.clip < 0) return;
            comencaCanvi();
            restaura();
            if (! ed::talla (estat.projecte, lloc0.pista, lloc0.clip, tEina (t0)))
                canviFet = false;
            estat.pistaTriada = lloc0.pista;
            estat.capTriat();
            acabaCanvi();
            return;

        case Eina::Cola:
            if (lloc0.clip < 0) return;
            estat.triaClip (lloc0.pista, lloc0.clip);
            mode = Mode::Cola;
            puntCola = inici;
            estat.info = "Arrossega fins al clip que vols enganxar-hi";
            estat.avisa();
            return;

        case Eina::Elastic:   // 0.86
            mouseDownElastic (e);
            return;

        case Eina::Silenci:
            if (lloc0.clip < 0) return;
            comencaCanvi();
            restaura();
            {
                auto& c = estat.projecte.pistes[(size_t) lloc0.pista].clips[(size_t) lloc0.clip];
                c.mut = ! c.mut;
                estat.info = c.mut ? "Clip silenciat" : "Clip sonant";
            }
            acabaCanvi();
            return;
    }
}

void VistaPistes::mouseDownFletxa (const juce::MouseEvent& e)
{
    // Lloc buit: es treu la selecció i, si s'arrossega, es fa un requadre (el capçal només es mou a la regla).
    if (lloc0.pista < 0 || (lloc0.clip < 0 && lloc0.maneta == Maneta::Cap))
    {
        // 0.72: Ctrl + arrossegar en un lloc buit d'una pista = clip buit (amb la graella), preparat per gravar-hi.
        if (e.mods.isCommandDown() && ! e.mods.isShiftDown() && lloc0.pista >= 0 && lloc0.pista < estat.numPistes()
            && ! estat.filaCarpeta (lloc0.pista) && ! mibase::esBus (estat.projecte.pistes[(size_t) lloc0.pista]))
        {
            estat.pistaTriada = lloc0.pista;
            estat.capTriat();
            mode = Mode::Llapis;
            llapisPerCtrl = true;
            t0 = tLlapis = tEina (t0);
            estat.avisa();
            return;
        }
        if (! e.mods.isCommandDown() && ! e.mods.isShiftDown())
            estat.capTriat();
        else
            estat.rang.actiu = false;
        if (lloc0.pista >= 0) estat.pistaTriada = lloc0.pista;
        triatsOriginals = estat.triats;
        mode = Mode::Requadre;
        puntRequadre = inici;
        comencaRequadre();   // 0.54
        estat.avisa();
        return;
    }

    auto& t = estat.projecte.pistes[(size_t) lloc0.pista];
    estat.rang.actiu = false;

    // 0.32: amb Maj, el ratolí només selecciona (requadre o tros): mai mou, retalla ni toca els fades, encara que el clip
    // ja estigui triat. Un clic sense arrossegar fa com abans (tria els clips de la pista fins a aquest).
    nomesSeleccio = e.mods.isShiftDown() && ! e.mods.isCommandDown();
    if (nomesSeleccio)
    {
        estat.pistaTriada = lloc0.pista;
        triatsOriginals = estat.triats;
        mode = Mode::Requadre;
        puntRequadre = inici;
        comencaRequadre();   // 0.54
        estat.avisa();
        return;
    }

    if (lloc0.maneta != Maneta::Cap)
    {
        auto& c = t.clips[(size_t) lloc0.clip];
        comencaCanvi();
        switch (lloc0.maneta)
        {
            case Maneta::RetallInici: mode = Mode::RetallInici; break;
            case Maneta::RetallFi:
                mode = Mode::RetallFi;
                if (c.esAcord() && ! estat.clipTriat (lloc0.pista, lloc0.clip)) estat.triaClip (lloc0.pista, lloc0.clip);   // 0.86
                break;
            case Maneta::FadeIn:      mode = Mode::FadeIn; break;
            case Maneta::FadeOut:     mode = Mode::FadeOut; break;
            case Maneta::Guany:       mode = Mode::Guany; guany0 = c.guanyDb; break;
            case Maneta::Bandera:
                mode = Mode::Bandera;
                if (! estat.clipTriat (lloc0.pista, lloc0.clip)) estat.triaClip (lloc0.pista, lloc0.clip);
                break;
            case Maneta::Cap: break;
        }
        return;
    }

    const ed::RefClip aquest { lloc0.pista, lloc0.clip };
    if (e.mods.isCommandDown())
    {
        auto& v = estat.triats;
        auto it = std::find (v.begin(), v.end(), aquest);
        if (it != v.end()) v.erase (it); else v.push_back (aquest);
        estat.pistaTriada = lloc0.pista;
    }
    else if (e.mods.isShiftDown() && ! estat.triats.empty() && estat.triats.back().pista == lloc0.pista)
    {
        // Maj: tots els de la pista entre l'últim triat i aquest.
        const double a = t.clips[(size_t) estat.triats.back().clip].iniciVisible();
        const double b = t.clips[(size_t) lloc0.clip].iniciVisible();
        for (int k = 0; k < (int) t.clips.size(); ++k)
        {
            const double x = t.clips[(size_t) k].iniciVisible();
            if (x >= juce::jmin (a, b) - 1e-9 && x <= juce::jmax (a, b) + 1e-9 && ! estat.clipTriat (lloc0.pista, k))
                estat.triats.push_back ({ lloc0.pista, k });
        }
    }
    else if (! estat.clipTriat (lloc0.pista, lloc0.clip))
    {
        // 0.12: un clip que no estava triat només es tria; si s'arrossega, és un requadre (per triar un tros a Temps o Lliure).
        // Per moure'l, primer s'ha de triar (llavors surt la mà).
        estat.triaClip (lloc0.pista, lloc0.clip);
        triatsOriginals = {};
        mode = Mode::Requadre;
        puntRequadre = inici;
        comencaRequadre();   // 0.54
        estat.avisa();
        return;
    }
    else
        estat.pistaTriada = lloc0.pista;

    if (! estat.clipTriat (lloc0.pista, lloc0.clip))
    {
        estat.avisa();
        return;
    }

    const auto& c = t.clips[(size_t) lloc0.clip];
    punt0 = ed::puntSnap (estat.projecte, c);
    bandera0 = ed::banderaVisible (estat.projecte, c) ? ed::puntSnap (estat.projecte, c) : -1.0;
    comencaCanvi();
    triatsOriginals = estat.triats;
    mode = Mode::Decidint;
    estat.avisa();
}

void VistaPistes::comencaRequadre()
{
    // 0.54: on comença el requadre, en temps i en alçada de contingut, perquè s'aguanti encara que la vista es desplaci
    ancoraT = estat.t ((float) inici.x);
    ancoraY = inici.y + estat.desplY;
    beginDragAutoRepeat (30);   // es continua desplaçant encara que el ratolí no es mogui
}

void VistaPistes::desplacaVoraRequadre (juce::Point<int> p)
{
    auto vel = [] (int fora) { return fora == 0 ? 0 : (fora > 0 ? 1 : -1) * juce::jmin (60, juce::roundToInt (std::abs (fora) * 0.35f) + 3); };
    const int marge = 20;
    const int fx = p.x > getWidth() - marge ? p.x - (getWidth() - marge) : p.x < marge ? p.x - marge : 0;
    const int fy = p.y > getHeight() - marge ? p.y - (getHeight() - marge) : p.y < marge ? p.y - marge : 0;
    bool mou = false;
    if (fx != 0)
    {
        const double abans = estat.iniciVista;
        estat.iniciVista = juce::jmax (0.0, estat.iniciVista + vel (fx) / estat.pxPerSegon);
        mou = estat.iniciVista != abans;
    }
    if (fy != 0)
    {
        const int abans = estat.desplY;
        estat.desplY = juce::jlimit (0, juce::jmax (0, estat.altTotal() - getHeight()), estat.desplY + vel (fy));
        mou = mou || estat.desplY != abans;
    }
    if (mou && onVistaMoguda) onVistaMoguda();
}

void VistaPistes::actualitzaRequadre (juce::Point<int> fins, bool afegeix)
{
    puntRequadre = fins;
    const auto r = juce::Rectangle<int> (inici, fins);
    const double ta = estat.t ((float) r.getX()), tb = estat.t ((float) r.getRight());
    const int pa = juce::jmax (0, estat.pistaA (r.getY())), pb = juce::jmin (estat.numPistes() - 1, estat.pistaA (r.getBottom()));

    estat.triats = afegeix ? triatsOriginals : std::vector<ed::RefClip>();
    estat.rang.actiu = false;
    estat.destiEnganxa.actiu = false;
    if (pb < pa || tb <= ta) return;
    // 1.16: el requadre també diu on anirà el Ctrl+V (inici del requadre, pista de dalt), com a Pro Tools
    estat.destiEnganxa = { true, juce::jmax (0.0, tEina (ta)), pa };

    if (estat.modeRang)
    {
        // Només el que queda dins (enganxat a la graella, si n'hi ha).
        auto& g = estat.rang;
        g.actiu = true;
        g.t0 = juce::jmax (0.0, tEina (ta));
        g.t1 = tEina (tb);
        if (g.t1 <= g.t0) g.t1 = g.t0 + ed::segonsPerTemps (estat.projecte);
        g.pistaDe = pa;
        g.pistaFins = pb;
        estat.info = "Tros: "_ca + posicio (estat.projecte, g.t0) + " a " + posicio (estat.projecte, g.t1)
                   + " · " + juce::String (pb - pa + 1) + (pb == pa ? " pista" : " pistes");
        return;
    }

    for (int i = pa; i <= pb; ++i)
    {
        if (estat.altDe (i) == 0 || estat.filaCarpeta (i)) continue;
        const auto& clips = estat.projecte.pistes[(size_t) i].clips;
        for (int k = 0; k < (int) clips.size(); ++k)
            if (clips[(size_t) k].fiVisible() > ta && clips[(size_t) k].iniciVisible() < tb && ! estat.clipTriat (i, k))
                estat.triats.push_back ({ i, k });
    }
    estat.info = juce::String (estat.triats.size()) + (estat.triats.size() == 1 ? " clip triat" : " clips triats");
}

void VistaPistes::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (mode == Mode::CompTria || mode == Mode::CompVora)   // 0.81
    {
        const double t = juce::jmax (0.0, tEina (estat.t ((float) e.x)));
        if (mode == Mode::CompTria || ! compVoraEsq) compB = t; else compA = t;
        repaint();
        return;
    }
    if (dibuixaAcord)
    {
        acordT1 = juce::jmax (0.0, ed::enganxa (estat.projecte, estat.t ((float) e.x), estat.projecte.snap));
        repaint();
        return;
    }
    auto& p = estat.projecte;
    const double t = estat.t ((float) e.x);

    // 0.29: un clip d'àudio arrossegat fora de les pistes es pot deixar al samplejador
    const auto clipFora = [&]
    {
        if (! (mode == Mode::Decidint || mode == Mode::MouTemps || mode == Mode::MouPista || (mode == Mode::Requadre && lloc0.clip >= 0 && ! nomesSeleccio))) return false;
        // movent, el projecte bo és la còpia d'abans de moure; fent un requadre, no s'ha mogut res
        const auto& pr = mode == Mode::Requadre ? estat.projecte : copiaInici;
        // 0.92.1: un acord de la pista d'Acords surt de la taula cap a qualsevol lloc (Piano Roll, Chord Pad, patrons)
        const bool esAcordFora = lloc0.pista >= 0 && lloc0.pista < (int) pr.pistes.size() && lloc0.clip >= 0
                                 && lloc0.clip < (int) pr.pistes[(size_t) lloc0.pista].clips.size()
                                 && pr.pistes[(size_t) lloc0.pista].clips[(size_t) lloc0.clip].esAcord()
                                 && ! getScreenBounds().contains (e.getScreenPosition());
        if (! esAcordFora && (! arrossegaFora || ! arrossegaFora (e.getScreenPosition()))) return false;
        return lloc0.pista >= 0 && lloc0.pista < (int) pr.pistes.size() && lloc0.clip >= 0
               && lloc0.clip < (int) pr.pistes[(size_t) lloc0.pista].clips.size() && ! mibase::esMidi (pr.pistes[(size_t) lloc0.pista]);
    };
    if (clipFora())
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            if (mode == Mode::Requadre)
            {
                // començat a sobre d'un clip: el tros que ja estava triat (si el toca) o el clip sencer
                const bool toca = rang0.actiu && lloc0.pista >= rang0.pistaDe && lloc0.pista <= rang0.pistaFins && t0 >= rang0.t0 && t0 <= rang0.t1;
                estat.rang = rang0;
                if (! toca) estat.rang.actiu = false;
                estat.triats.clear();
                estat.triats.push_back ({ lloc0.pista, lloc0.clip });
            }
            else
            {
                restaura();
                estat.triats = triatsOriginals;
            }
            canviFet = false;
            triatsOriginals.clear();
            mode = Mode::Res;
            const int pi = lloc0.pista, ci = lloc0.clip;
            const auto& t2 = estat.projecte.pistes[(size_t) pi];
            if (const auto& ka = t2.clips[(size_t) ci]; ka.esAcord())
            {
                // 0.92: un acord de la pista d'Acords arrossegat fora: al Piano Roll (notes), a un pad del Chord Pad o a un bloc de patró
                const auto pad = mibase::harmonia::llegeixAcord (ka.acord);
                const auto notesA = mibase::harmonia::notesPad (pad, 4);
                const long long dur = std::llround (mibase::midi::ticks (estat.projecte, ka.fiVisible()) - mibase::midi::ticks (estat.projecte, ka.iniciVisible()));
                const auto nomA = juce::String::fromUTF8 (mibase::harmonia::nomPad (pad).c_str());
                repaint();
                PianoRoll::arrossegaAcord (*this, estat, notesA, nomA, juce::jmax (1LL, dur), false, {});
                estat.segell.acord = ka.acord;
                estat.info = "Deixa "_ca + nomA + " al Piano Roll, en un pad del Chord Pad o en un patró"_ca;
                estat.avisa();
                return;
            }
            const auto* s = ed::presa (estat.projecte, t2.clips[(size_t) ci].presa);
            const auto nom = s != nullptr ? dibuix::utf8 (s->nom) : juce::String ("Clip");
            juce::Image im (juce::Image::ARGB, 160, 28, true);
            {
                juce::Graphics g (im);
                g.setColour (EstatEstudi::colorPista (t2).withAlpha (0.85f));
                g.fillRoundedRectangle (0.0f, 0.0f, 160.0f, 28.0f, 6.0f);
                g.setColour (juce::Colours::black);
                g.setFont (dibuix::lletra (13.0f, true));
                g.drawText (nom, 6, 0, 148, 28, juce::Justification::centred, true);
            }
            estat.info = "Deixa «"_ca + nom + "» a sobre del samplejador o del Drumkit Extractor"_ca;
            estat.avisa();
            repaint();
            c->startDragging ("mibase-clip:" + juce::String (pi) + ":" + juce::String (ci), this, juce::ScaledImage (im), true);
            return;
        }

    switch (mode)
    {
        case Mode::Res:
            return;

        case Mode::ElasticVora:       // 0.86
        case Mode::ElasticMarcador:
            if (! elasticMogut && e.getDistanceFromDragStart() < 3) return;
            dragElastic (t);
            return;

        case Mode::Requadre:
            if (e.getDistanceFromDragStart() < 4) return;
            desplacaVoraRequadre (e.getPosition());   // 0.54: a la vora, la vista es desplaça sola
            inici = { juce::roundToInt (estat.x (ancoraT)), ancoraY - estat.desplY };
            actualitzaRequadre (e.getPosition(), e.mods.isCommandDown() || e.mods.isShiftDown());
            estat.avisa();
            return;

        case Mode::Llapis:
            tLlapis = tEina (t);
            estat.info = "Finestra: "_ca + posicio (p, juce::jmin (t0, tLlapis)) + " a " + posicio (p, juce::jmax (t0, tLlapis));
            repaint();
            estat.avisa();
            return;

        case Mode::Goma:
        {
            const auto l = llocA (e.getPosition());
            if (l.clip >= 0 && l.pista >= 0)
            {
                ed::treuClips (p, l.pista, { l.clip });
                canviFet = true;
                estat.capTriat();
                estat.info = "Esborrat";
                estat.avisa();
            }
            return;
        }

        case Mode::Cola:
            puntCola = e.getPosition();
            repaint();
            return;

        case Mode::Decidint:
        {
            const int dx = std::abs (e.x - inici.x), dy = std::abs (e.y - inici.y);
            if (juce::jmax (dx, dy) < 5) return;
            mode = dx >= dy ? Mode::MouTemps : Mode::MouPista;   // el primer moviment decideix el sentit
            mouseDrag (e);
            return;
        }

        case Mode::MouTemps:
        {
            restaura();
            estat.triats = triatsOriginals;
            const double dt = t - t0;

            if (p.snap == Snap::Lliure && estat.triats.size() == 1 && bandera0 >= 0.0)
            {
                const auto ref = estat.triats[0];
                auto& c = *estat.clip (ref);
                const double posNova = copiaInici.pistes[(size_t) ref.pista].clips[(size_t) ref.clip].pos + dt;
                if (ed::mouAmbBanderaFixa (p, c, posNova, bandera0))
                    estat.info = "Bandera fixa · àudio "_ca + (dt >= 0 ? "+" : "") + ms (dt);
                else
                {
                    c.pos = posNova;
                    estat.info = "La bandera quedaria fora del clip: es mou amb l'àudio"_ca;
                }
            }
            else
            {
                double desti = ed::enganxa (p, punt0 + dt, p.snap);
                double delta = desti - punt0;
                double minInici = 1e300;
                for (auto& ref : estat.triats)
                    minInici = juce::jmin (minInici, copiaInici.pistes[(size_t) ref.pista].clips[(size_t) ref.clip].iniciVisible());
                if (minInici + delta < 0.0) { delta = -minInici; desti = punt0 + delta; }
                for (auto& ref : estat.triats)
                    estat.clip (ref)->pos = copiaInici.pistes[(size_t) ref.pista].clips[(size_t) ref.clip].pos + delta;
                estat.info = (estat.triats.size() > 1 ? juce::String (estat.triats.size()) + " clips · "_ca : juce::String())
                           + "Compàs "_ca + posicio (p, desti, p.snap == Snap::Lliure);
            }
            estat.avisa();
            return;
        }

        case Mode::MouPista:
        {
            restaura();
            const int fila = juce::jlimit (0, estat.numPistes() - 1, estat.pistaA (e.y));
            // 0.87: un sol clip d'àudio a sobre de la pista d'Acords: no es mou; en deixar-lo, se'n treuen els acords.
            filaAcordsDeixar = -1;
            if (mibase::esAcords (p.pistes[(size_t) fila]) && triatsOriginals.size() == 1)
                if (const auto* c = estat.clip (triatsOriginals[0]); c != nullptr && ! c->midi && ! c->esAcord() && ! c->presa.empty())
                {
                    canviFet = false;
                    estat.triats = triatsOriginals;
                    estat.pistaTriada = lloc0.pista;
                    filaAcordsDeixar = fila;
                    filaDeixar = fila;
                    estat.info = "Deixa'l aquí: Mibase n'escoltarà els acords i els posarà a la pista d'Acords"_ca;
                    estat.avisa();
                    return;
                }
            if (filaDeixar >= 0) filaDeixar = -2;
            const int d = fila - lloc0.pista;
            estat.triats = ed::mouDePista (p, triatsOriginals, d);
            if (estat.triats == triatsOriginals) canviFet = false;
            int nova = lloc0.pista;
            for (auto& ref : estat.triats) if (ref.pista >= 0) nova = ref.pista;
            estat.pistaTriada = d == 0 ? lloc0.pista : nova;
            estat.info = "Pista: "_ca + dibuix::utf8 (p.pistes[(size_t) juce::jlimit (0, estat.numPistes() - 1, estat.pistaTriada)].nom);
            estat.avisa();
            return;
        }

        case Mode::RetallInici:
        case Mode::RetallFi:
        case Mode::FadeIn:
        case Mode::FadeOut:
        case Mode::Guany:
        case Mode::Bandera:
        {
            restaura();
            auto& c = p.pistes[(size_t) lloc0.pista].clips[(size_t) lloc0.clip];
            switch (mode)
            {
                case Mode::RetallInici:
                    ed::retallaInici (c, ed::enganxa (p, t, p.snap));
                    estat.info = "Inici: "_ca + posicio (p, c.iniciVisible(), p.snap == Snap::Lliure);
                    break;
                case Mode::RetallFi:
                    ed::retallaFi (c, ed::enganxa (p, t, p.snap));
                    estat.info = "Final: "_ca + posicio (p, c.fiVisible(), p.snap == Snap::Lliure);
                    break;
                case Mode::FadeIn:
                    ed::fadeIn (c, t);
                    estat.info = "Fade in: " + ms (c.fadeIn);
                    break;
                case Mode::FadeOut:
                    ed::fadeOut (c, t);
                    estat.info = "Fade out: " + ms (c.fadeOut);
                    break;
                case Mode::Guany:
                {
                    const double alt = (estat.altP (lloc0.pista) - 10) * 0.8;
                    ed::guany (c, guany0 - (e.y - inici.y) * (-ed::guanyMinDb) / alt);
                    estat.info = "Volum del clip: " + EstatEstudi::textDb (c.guanyDb);
                    break;
                }
                case Mode::Bandera:
                    ed::posaBandera (p, c, t);
                    if (const auto* s = ed::presa (p, c.presa))
                        estat.info = "Bandera: "_ca + posicio (p, c.pos + mibase::elastic::aClip (c, s->primer), true);
                    break;
                case Mode::Res: case Mode::Requadre: case Mode::Decidint: case Mode::MouTemps: case Mode::MouPista:
                case Mode::Llapis: case Mode::Goma: case Mode::Cola: case Mode::ElasticVora: case Mode::ElasticMarcador:
                    break;
            }
            estat.avisa();
            return;
        }
    }
}

void VistaPistes::mouseUp (const juce::MouseEvent& e)
{
    if (mode == Mode::CompTria || mode == Mode::CompVora)   // 0.81: el tros triat passa al comp
    {
        const auto m = mode;
        mode = Mode::Res;
        auto& p = estat.projecte;
        const double a = juce::jmin (compA, compB), b = juce::jmax (compA, compB);
        const auto nom = "Presa "_ca + juce::String (compTakeIdx + 1);
        if (compPista >= 0 && compPista < estat.numPistes())
        {
            if (m == Mode::CompTria)
            {
                if (std::abs (e.x - inici.x) >= 3 && b - a >= ed::longitudMinima)
                {
                    auto copia = p;
                    if (ed::compTake (p, compPista, compTakeIdx, a, b))
                    {
                        estat.desfes.abans (copia);
                        estat.canviat ("Comp: "_ca + nom + " de " + dibuix::utf8 (ed::textPosicio (p, a)) + " a " + dibuix::utf8 (ed::textPosicio (p, b)));
                    }
                }
            }
            else if (std::abs (a - compZona0.first) > 1.0e-6 || std::abs (b - compZona0.second) > 1.0e-6)
            {
                estat.desfes.abans (p);
                ed::treuDelComp (p, compPista, compZona0.first, compZona0.second);
                if (b - a >= ed::longitudMinima) ed::compTake (p, compPista, compTakeIdx, a, b);
                estat.canviat ("Comp: canviat el tros de la "_ca + nom);
            }
        }
        compPista = compTakeIdx = -1;
        repaint();
        return;
    }
    if (dibuixaAcord)
    {
        // 0.42: finestra dibuixada (o un clic sol: fins al final del compàs, com abans); ara, quin acord hi va
        dibuixaAcord = false;
        const double a = juce::jmin (acordT0, acordT1), b = juce::jmax (acordT0, acordT1);
        repaint();
        if (pistaAcord >= 0 && pistaAcord < estat.numPistes())
            obreFinestraAcords (pistaAcord, -1, b - a > 0.02 ? a : juce::jmax (0.0, estat.t ((float) e.x)), e.getPosition(), b - a > 0.02 ? b : -1.0);
        return;
    }
    if (e.mods.isPopupMenu()) { mode = Mode::Res; return; }

    switch (mode)
    {
        case Mode::Decidint:
            if (! e.mods.isCommandDown() && ! e.mods.isShiftDown())
                estat.triaClip (lloc0.pista, lloc0.clip);
            canviFet = false;
            estat.avisa();
            break;

        case Mode::Requadre:
            if (nomesSeleccio && e.getDistanceFromDragStart() < 4 && lloc0.pista >= 0 && lloc0.clip >= 0 && lloc0.pista < estat.numPistes())
            {
                // Maj + clic sense arrossegar: tots els de la pista entre l'últim triat i aquest (com abans)
                const auto& t = estat.projecte.pistes[(size_t) lloc0.pista];
                if (lloc0.clip < (int) t.clips.size())
                {
                    if (! estat.triats.empty() && estat.triats.back().pista == lloc0.pista && estat.triats.back().clip < (int) t.clips.size())
                    {
                        const double a = t.clips[(size_t) estat.triats.back().clip].iniciVisible();
                        const double b = t.clips[(size_t) lloc0.clip].iniciVisible();
                        for (int k = 0; k < (int) t.clips.size(); ++k)
                        {
                            const double x = t.clips[(size_t) k].iniciVisible();
                            if (x >= juce::jmin (a, b) - 1e-9 && x <= juce::jmax (a, b) + 1e-9 && ! estat.clipTriat (lloc0.pista, k))
                                estat.triats.push_back ({ lloc0.pista, k });
                        }
                    }
                    else if (! estat.clipTriat (lloc0.pista, lloc0.clip))
                        estat.triats.push_back ({ lloc0.pista, lloc0.clip });
                }
            }
            nomesSeleccio = false;
            if (estat.triats.size() == 1) estat.pistaTriada = estat.triats[0].pista;
            if (! estat.rang.actiu && estat.triats.empty())
            {
                estat.info.clear();   // 1.24: ja no es diu on anirà el Ctrl+V cada cop que es fa un requadre
            }
            estat.avisa();
            break;

        case Mode::Llapis:
        {
            const bool perCtrl = llapisPerCtrl;
            llapisPerCtrl = false;
            if (perCtrl && (e.getDistanceFromDragStart() < 4 || std::abs (tLlapis - t0) < 1e-6))
            {
                estat.avisa();   // Ctrl + clic sense arrossegar: res
                break;
            }
            comencaCanvi();
            restaura();
            double a = juce::jmin (t0, tLlapis), b = juce::jmax (t0, tLlapis);
            if (b - a < 1e-6) b = a + ed::segonsPerCompas (estat.projecte);   // sense arrossegar: un compàs
            const int nou = ed::creaFinestra (estat.projecte, lloc0.pista, a, b);
            estat.triaClip (lloc0.pista, nou);
            if (perCtrl)
                if (auto* c = estat.clip ({ lloc0.pista, nou }))
                {
                    estat.clipPreparat = { estat.projecte.pistes[(size_t) lloc0.pista].id, c->iniciVisible(), c->fiVisible() };
                    estat.info = "Clip buit preparat per gravar: arma la pista (botó vermell) i prem 0 al teclat numèric"_ca;
                }
            acabaCanvi (perCtrl ? juce::String ("Clip buit preparat per gravar"_ca) : juce::String());
            if (perCtrl) break;   // no s'obre el Piano Roll: és un lloc per gravar
            if (auto* c = estat.clip ({ lloc0.pista, nou }); c != nullptr && c->midi && onObreMidi)
                onObreMidi (lloc0.pista, nou);   // clip MIDI nou: s'obre al Piano Roll per dibuixar-hi
            break;
        }

        case Mode::Goma:
            acabaCanvi();
            break;

        case Mode::Cola:
        {
            const auto l = llocA (e.getPosition());
            estat.info.clear();
            if (l.clip >= 0 && l.pista == lloc0.pista && l.clip != lloc0.clip)
            {
                comencaCanvi();
                restaura();
                const auto r = ed::enganxaClips (estat.projecte, lloc0.pista, lloc0.clip, l.clip);
                if (r.fet)
                {
                    estat.triaClip (lloc0.pista, r.clip);
                    acabaCanvi();
                }
                else
                {
                    canviFet = false;
                    if (r.calConsolidar && onConsolida) onConsolida (lloc0.pista, lloc0.clip, l.clip);
                }
            }
            else if (l.clip >= 0 && l.pista != lloc0.pista)
                estat.info = "Només es poden enganxar clips de la mateixa pista"_ca;
            estat.avisa();
            break;
        }

        case Mode::Res:
            break;

        case Mode::MouTemps: case Mode::MouPista: case Mode::RetallInici: case Mode::RetallFi:
        case Mode::FadeIn: case Mode::FadeOut: case Mode::Guany: case Mode::Bandera:
            acabaCanvi();
            if (mode == Mode::MouPista && filaAcordsDeixar >= 0 && triatsOriginals.size() == 1)   // 0.87
            {
                filaDeixar = -2;
                filaAcordsDeixar = -1;
                const auto ref = triatsOriginals[0];
                if (onAcordsDeClip) onAcordsDeClip (ref.pista, ref.clip);
            }
            filaAcordsDeixar = -1;
            break;

        case Mode::ElasticVora:   // 0.86
            acabaCanvi (elasticMogut ? "Elastic Audio: clip estirat"_ca : juce::String());
            break;

        case Mode::ElasticMarcador:
            if (! elasticMogut && (elastic0.zona == 3 || elastic0.zona == 4) && elastic0.pista >= 0)
            {
                // Un clic sense arrossegar: un marcador nou allà (per exemple, a sobre d'un cop).
                restaura();
                auto& c = estat.projecte.pistes[(size_t) elastic0.pista].clips[(size_t) elastic0.clip];
                const auto* s = ed::presa (estat.projecte, c.presa);
                if (s == nullptr || mibase::elastic::afegeixMarcador (c, s->durada, elasticT0) < 0) canviFet = false;
                acabaCanvi ("Elastic Audio: marcador nou"_ca);
            }
            else acabaCanvi (elasticMogut ? "Elastic Audio: marcador mogut"_ca : juce::String());
            break;
    }
    triatsOriginals.clear();
    mode = Mode::Res;
    repaint();
}

void VistaPistes::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto [pl, kl] = estat.laneA (e.y); pl >= 0)   // 0.81: doble clic a una presa: sona sencera
    {
        mode = Mode::Res;
        estat.desfes.abans (estat.projecte);
        if (ed::compTakeSencera (estat.projecte, pl, kl)) estat.canviat ("Comp: Presa "_ca + juce::String (kl + 1) + " sencera");
        return;
    }
    if (estat.eina == Eina::Elastic)   // 0.86: doble clic a un marcador: es treu
    {
        const auto le = elasticA (e.getPosition());
        if (le.zona == 2)
        {
            mode = Mode::Res;
            comencaCanvi();
            restaura();
            mibase::elastic::treuMarcador (estat.projecte.pistes[(size_t) le.pista].clips[(size_t) le.clip], le.marcador);
            acabaCanvi ("Elastic Audio: marcador tret"_ca);
        }
        return;
    }
    if (const int fila = estat.pistaA (e.y); fila >= 0 && fila < estat.numPistes() && estat.filaCarpeta (fila))
    {
        if (auto* c = ed::carpeta (estat.projecte, estat.projecte.pistes[(size_t) fila].carpeta)) c->plegada = false;
        estat.canviat();
        return;
    }
    const auto l = llocA (e.getPosition());
    if (l.pista >= 0 && l.clip >= 0 && estat.projecte.pistes[(size_t) l.pista].clips[(size_t) l.clip].midi)
    {
        if (onObreMidi) onObreMidi (l.pista, l.clip);
        return;
    }
    if (l.pista >= 0 && l.clip >= 0 && mibase::teVeu (estat.projecte.pistes[(size_t) l.pista])
        && ! estat.projecte.pistes[(size_t) l.pista].clips[(size_t) l.clip].presa.empty())
    {
        if (onObreVeu) onObreVeu (l.pista, l.clip);
        return;
    }
    // 0.36: doble clic a la pista d'Acords: posar o canviar un acord
    if (l.pista >= 0 && l.pista < estat.numPistes() && mibase::esAcords (estat.projecte.pistes[(size_t) l.pista]))
    {
        mode = Mode::Res;
        obreFinestraAcords (l.pista, l.clip, juce::jmax (0.0, estat.t ((float) e.x)), e.getPosition());   // 0.37
        return;
    }
    // 0.31: doble clic amb la fletxa en un lloc buit d'una pista: una finestra (clip) d'un compàs
    if (l.pista >= 0 && l.clip < 0 && l.pista < estat.numPistes() && estat.eina == Eina::Fletxa && ! estat.filaCarpeta (l.pista)
        && ! mibase::esBus (estat.projecte.pistes[(size_t) l.pista]))
    {
        comencaCanvi();
        restaura();
        const double a = juce::jmax (0.0, tEina (estat.t ((float) e.x)));
        const int nou = ed::creaFinestra (estat.projecte, l.pista, a, a + ed::segonsPerCompasA (estat.projecte, a));
        estat.pistaTriada = l.pista;
        estat.triaClip (l.pista, nou);
        acabaCanvi ("Finestra nova d'un compàs"_ca);
        mode = Mode::Res;
        return;
    }
    if (l.pista < 0 && ! l.pistaNova && e.y > estat.yPista (estat.numPistes()))
        menuPistaNova (*this, [this] (const juce::String& tipus, int canals) { if (onPistaNova) onPistaNova (tipus, canals); });
}

bool VistaPistes::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"))
            return true;
    return false;
}

void VistaPistes::filesDropped (const juce::StringArray& files, int x, int y)
{
    filaDeixar = -2;
    int fila = estat.pistaA (y);
    if (fila >= 0 && fila < estat.numPistes() && mibase::esBus (estat.projecte.pistes[(size_t) fila])) fila = -1;   // 0.34: a un bus no: pista nova
    if (onImporta) onImporta (files, (fila >= 0 && fila < estat.numPistes()) ? fila : -1, tEina (estat.t ((float) x)));
    repaint();
}

//==============================================================================
// Capcaleres
//==============================================================================
juce::Rectangle<int> Capcaleres::rectTecla (int pista, int quina) const
{
    // 1.20: tecles en una graella de 3 columnes: a baix M / S / gravar; a sobre instrument / Ac / E/S.
    // L'alçada s'ajusta perquè hi càpiguen el nom i les dues files.
    const int y = estat.yPista (pista);
    const int h = juce::jlimit (14, 20, (estat.altP (pista) - 33) / 2);
    const int baix = y + estat.altP (pista) - 6;
    return { 14 + quina * 31, baix - h, 28, h };
}

juce::Rectangle<int> Capcaleres::rectCellaDalt (int pista, int quina) const
{
    const auto r = rectTecla (pista, quina);
    return r.translated (0, -(r.getHeight() + 3));
}

Capcaleres::Tecla Capcaleres::teclaA (int pista, juce::Point<int> p) const
{
    if (rectTecla (pista, 0).contains (p)) return Tecla::Mut;
    if (rectTecla (pista, 1).contains (p)) return Tecla::Solo;
    if (rectTecla (pista, 2).contains (p)) return Tecla::Grava;
    return Tecla::Cap;
}

void Capcaleres::paint (juce::Graphics& g)
{
    g.fillAll (tema::lateral);
    const auto& p = estat.projecte;

    // 0.17: el màster, sempre a dalt.
    {
        const int y = estat.yMaster();
        auto r = juce::Rectangle<int> (0, y, getWidth(), estat.altPista);
        vintage::panell (g, r.toFloat());   // 0.27: metall, com un aparell (les pistes són llises)
        g.setColour (juce::Colour (0x40f5b445));
        g.fillRect (r);
        if (estat.masterTriat()) { g.setColour (tema::triat.withAlpha (0.55f)); g.fillRect (r); }
        g.setColour (tema::guitarra);
        g.fillRect (r.getX(), r.getY() + 4, 4, r.getHeight() - 8);
        g.setColour (tema::guitarra.withAlpha (0.6f));
        g.fillRect (r.getX(), r.getY(), r.getWidth(), 1);
        auto text = r.withTrimmedLeft (14).withTrimmedRight (22).withTrimmedTop (7);
        g.setColour (tema::guitarra);
        g.setFont (dibuix::lletra (14.0f, true));
        g.drawText (dibuix::majuscules ("Màster"_ca), text.removeFromTop (20), juce::Justification::centredLeft, true);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText ("L+R · "_ca + textSortidaMaster (p) + " · "_ca + EstatEstudi::textDb (p.masterDb), text.removeFromTop (20), juce::Justification::centredLeft, true);
        dibuixEstudi::vumetres (g, juce::Rectangle<float> ((float) getWidth() - 16.0f, (float) y + 8.0f, 10.0f, (float) estat.altPista - 16.0f),
                                estat.nivellsSortida[0], estat.nivellsSortida[1]);
        g.setColour (tema::guitarra.withAlpha (0.55f));
        g.fillRect (0, r.getBottom() - 2, getWidth(), 2);
    }

    for (int i = 0; i < estat.numPistes(); ++i)
    {
        const auto& t = p.pistes[(size_t) i];
        const int y = estat.yPista (i);
        if (estat.altDe (i) == 0 || y > getHeight() || y + estat.altP (i) < 0) continue;
        auto r = juce::Rectangle<int> (0, y, getWidth(), estat.altP (i));

        if (estat.filaCarpeta (i))
        {
            // Carpeta plegada (0.11): nom de la carpeta i M / S per a totes les seves pistes.
            const auto membres = ed::pistesDeCarpeta (p, t.carpeta);
            bool totesTriades = true, totesMut = true, algunaSolo = false;
            for (int m : membres) { totesTriades &= estat.pistaEsTriada (m); totesMut &= p.pistes[(size_t) m].mut; algunaSolo |= p.pistes[(size_t) m].solo; }
            g.setColour (totesTriades ? tema::triat : juce::Colour (0xff1d1d23));
            g.fillRect (r);
            g.setColour (vintage::ledGroc.withAlpha (0.9f));
            g.strokePath (dibuix::icona (dibuix::Icona::Carpeta, juce::Rectangle<float> (12.0f, (float) y + 8.0f, 18.0f, 18.0f)), juce::PathStrokeType (1.4f));
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (14.0f, true));
            if (auto* c = ed::carpeta (const_cast<Projecte&> (p), t.carpeta))
                g.drawText (dibuix::utf8 (c->nom), juce::Rectangle<int> (36, y + 7, getWidth() - 60, 20), juce::Justification::centredLeft, true);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawText (juce::String ((int) membres.size()) + " pistes", rectTecla (i, 1).withX (rectTecla (i, 2).getRight() + 8).withWidth (80),
                        juce::Justification::centredLeft, false);
            dibuixEstudi::teclaPetita (g, rectTecla (i, 0), "M", totesMut, vintage::ledBlau);
            dibuixEstudi::teclaPetita (g, rectTecla (i, 1), "S", algunaSolo, vintage::ledGroc);
            g.setColour (tema::linia.withAlpha (0.6f));
            g.fillRect (0, r.getBottom() - 1, getWidth(), 1);
            continue;
        }

        if (mibase::esAcords (t))
        {
            // 0.36: la pista d'Acords
            const auto col = juce::Colour (0xffa98bff);
            g.setColour (col.withAlpha (0.08f));
            g.fillRect (r);
            if (estat.pistaEsTriada (i)) { g.setColour (tema::triat.withAlpha (0.8f)); g.fillRect (r); }
            g.setColour (col);
            g.fillRect (r.getX(), r.getY() + 4, 4, r.getHeight() - 8);
            auto text = r.withTrimmedLeft (14).withTrimmedRight (10).withTrimmedTop (6);
            g.setFont (dibuix::lletra (14.0f, true));
            g.drawText ("ACORDS", text.removeFromTop (20), juce::Justification::centredLeft);
            // 0.65: la tonalitat de la cançó (la mateixa que fa servir tot el programa) i «Una altra» si en dubta
            namespace hm = mibase::harmonia;
            const auto det = hm::detecta (p);
            const bool hiHaAcords = std::any_of (t.clips.begin(), t.clips.end(), [] (const mibase::Clip& c) { return c.esAcord(); });
            if (hiHaAcords || det.usable)
            {
                const auto ton = hm::tonalitatEfectiva (p);
                auto fila = text.removeFromTop (22);
                if (const auto rb = rectAltraTonalitat (i); ! rb.isEmpty())
                {
                    fila.setRight (rb.getX() - 6);
                    vintage::tecla (g, rb.toFloat(), false, false, col);
                    g.setColour (tema::text);
                    g.setFont (dibuix::lletra (10.5f, true));
                    g.drawText ("Una altra"_ca, rb, juce::Justification::centred);
                }
                g.setColour (p.tonalitatAuto && det.dubtosa ? tema::textMig : tema::text);
                g.setFont (dibuix::lletra (12.5f, true));
                g.drawFittedText ("To: "_ca + dibuix::utf8 (hm::nomTo (ton.to, ton)) + (ton.escala == 1 ? " menor"_ca : (ton.escala == 0 ? " major"_ca
                                      : " (" + dibuix::utf8 (hm::nomTonalitat (ton)) + ")"))
                                  + (p.tonalitatAuto && det.dubtosa ? " ?" : ""), fila, juce::Justification::centredLeft, 1, 0.8f);
            }
            else
            {
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (10.5f));
                g.drawFittedText ("Arrossega-hi acords del Chord Pad o fes-hi doble clic"_ca, text.withTrimmedBottom (6), juce::Justification::topLeft, 2, 0.8f);
            }
            g.setColour (col.withAlpha (0.6f));
            g.fillRect (0, r.getBottom() - 2, getWidth(), 2);
            continue;
        }
        if (mibase::esBus (t))
        {
            // 0.34: grups i retorns, a baix de tot: nom, M, S i on van (no graven ni tenen clips)
            const auto col = EstatEstudi::colorPista (t);
            g.setColour (col.withAlpha (0.10f));
            g.fillRect (r);
            if (estat.pistaEsTriada (i)) { g.setColour (tema::triat.withAlpha (0.8f)); g.fillRect (r); }
            g.setColour (sona (p, t) ? col : tema::suau);
            g.fillRect (r.getX(), r.getY() + 4, 4, r.getHeight() - 8);
            auto text = r.withTrimmedLeft (14).withTrimmedRight (22).withTrimmedTop (7);
            auto fila = text.removeFromTop (20);
            g.setColour (col);
            g.setFont (dibuix::lletra (10.0f, true));
            const auto etiqueta = t.tipus == "fx" ? juce::String ("RETORN") : juce::String ("GRUP");
            g.drawText (etiqueta, fila.removeFromLeft (54), juce::Justification::centredLeft);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (14.0f, true));
            g.drawText (dibuix::utf8 (t.nom), fila, juce::Justification::centredLeft, true);
            dibuixEstudi::teclaPetita (g, rectTecla (i, 0), "M", mutAra (p, t), vintage::ledBlau);
            dibuixEstudi::teclaPetita (g, rectTecla (i, 1), "S", t.solo, vintage::ledGroc);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawFittedText (juce::String::fromUTF8 ("\xe2\x86\x92 ") + EstatEstudi::textDesti (p, t),
                              juce::Rectangle<int> (rectTecla (i, 1).getRight() + 10, rectTecla (i, 1).getY(), getWidth() - rectTecla (i, 1).getRight() - 32, rectTecla (i, 1).getHeight()),
                              juce::Justification::centredLeft, 1, 0.8f);
            dibuixEstudi::vumetres (g, juce::Rectangle<float> ((float) getWidth() - 16.0f, (float) y + 8.0f, 10.0f, (float) estat.altP (i) - 16.0f),
                                    estat.nivell (i, 0), estat.nivell (i, 1));
            g.setColour (tema::linia.withAlpha (0.6f));
            g.fillRect (0, r.getBottom() - 1, getWidth(), 1);
            if (i == 0 || ! mibase::esBus (p.pistes[(size_t) (i - 1)]))
            {
                // la ratlla que separa les pistes dels busos
                g.setColour (tema::accent.withAlpha (0.7f));
                g.fillRect (0, r.getY(), getWidth(), 2);
            }
            continue;
        }

        if (estat.pistaEsTriada (i))
        {
            g.setColour (tema::triat);
            g.fillRect (r);
        }
        g.setColour (EstatEstudi::colorPista (t).withAlpha (0.09f));   // 0.84: la capçalera, també tenyida
        g.fillRect (r);
        g.setColour (sona (p, t) ? EstatEstudi::colorPista (t) : tema::suau);
        g.fillRect (r.getX(), r.getY() + 4, 4, r.getHeight() - 8);

        auto text = r.withTrimmedLeft (14).withTrimmedRight (22).withTrimmedTop (7);
        auto fila = text.removeFromTop (20);
        g.setColour (tema::suau);
        g.setFont (dibuix::mono (12.0f));
        g.drawText (juce::String (i + 1), fila.removeFromLeft (22), juce::Justification::centredLeft);
        if (const auto rp = rectPreses (i); ! rp.isEmpty())
        {
            // 0.81: «▸ 3 preses» / «▾ 3 preses»
            fila.setRight (juce::jmin (fila.getRight(), rp.getX() - 4));
            vintage::tecla (g, rp.toFloat(), t.takesObertes, false, EstatEstudi::colorPista (t));
            juce::Path f;
            const float fx = (float) rp.getX() + 6.0f, fy = (float) rp.getCentreY();
            if (t.takesObertes) f.addTriangle (fx, fy - 2.5f, fx + 7.0f, fy - 2.5f, fx + 3.5f, fy + 3.0f);
            else f.addTriangle (fx + 1.0f, fy - 4.0f, fx + 1.0f, fy + 4.0f, fx + 6.5f, fy);
            g.setColour (tema::text);
            g.fillPath (f);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawFittedText (juce::String ((int) t.takes.size()) + " preses"_ca, rp.withTrimmedLeft (16).withTrimmedRight (3), juce::Justification::centredLeft, 1, 0.8f);
        }
        if (const auto rm = rectPuntMix (i); ! rm.isEmpty())   // 1.24: el Mix Assistant hi veu coses
        {
            const int pr = estat.puntsMix.at (t.id);
            const auto c = pr == 0 ? tema::error : pr == 1 ? tema::accent : tema::suau;
            fila.setRight (juce::jmin (fila.getRight(), rm.getX() - 2));
            g.setColour (c.withAlpha (0.25f));
            g.fillEllipse (rm.toFloat());
            g.setColour (c);
            g.fillEllipse (rm.toFloat().reduced (3.5f));
        }
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (14.0f, true));
        g.drawText (dibuix::utf8 (t.nom), fila, juce::Justification::centredLeft, true);

        dibuixEstudi::teclaPetita (g, rectTecla (i, 0), "M", mutAra (p, t), vintage::ledBlau);
        dibuixEstudi::teclaPetita (g, rectTecla (i, 1), "S", t.solo, vintage::ledGroc);
        dibuixEstudi::teclaPetita (g, rectTecla (i, 2), {}, t.grava, vintage::ledVermell, true);

        // 1.20: la fila de sobre: instrument (a sobre de la M), Ac (a sobre de la S) i E/S (a sobre del gravar)
        if (mibase::esMidi (t))
        {
            // 0.20: botonet per obrir l'instrument (o els kits, a la bateria).
            const auto rb = rectObreInstrument (i).toFloat();
            vintage::tecla (g, rb, false, false, EstatEstudi::colorPista (t));
            dibuix::pintaIcona (g, mibase::esKit (t) ? dibuix::Icona::Bateria : dibuix::Icona::Finestra, rb.reduced (3.0f).withSizeKeepingCentre (juce::jmin (rb.getWidth(), rb.getHeight()) - 6.0f, juce::jmin (rb.getWidth(), rb.getHeight()) - 6.0f), tema::text);
        }
        if (const auto rso = rectSo (i); ! rso.isEmpty())   // 1.21: tria l'instrument i el so
        {
            vintage::tecla (g, rso.toFloat(), false, false, EstatEstudi::colorPista (t));
            const float m = (float) juce::jmin (rso.getWidth(), rso.getHeight()) - 6.0f;
            dibuix::pintaIcona (g, dibuix::Icona::Piano, rso.toFloat().withSizeKeepingCentre (m, m), tema::text);
        }
        if (const auto rs = rectSegueix (i); ! rs.isEmpty())
            dibuixEstudi::teclaPetita (g, rs, "Ac", t.segueixAcords, juce::Colour (0xffb18cff));   // 0.41: lila quan està encès
        if (const auto z = rectES (i); ! z.isEmpty())   // 0.36: sempre un sol botó E/S
        {
            const int d = ed::pistaPerId (p, t.sortida);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (z.toFloat(), 3.0f);
            g.setColour (d >= 0 ? EstatEstudi::colorPista (p.pistes[(size_t) d]) : t.sortidaTargeta >= 0 ? tema::accent : tema::linia);
            g.drawRoundedRectangle (z.toFloat().reduced (0.5f), 3.0f, 1.0f);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (10.0f, true));
            g.drawText ("E/S", z, juce::Justification::centred);
        }

        // Vúmetre de la pista (si té el botó de gravar encès, també el que entra).
        dibuixEstudi::vumetres (g, juce::Rectangle<float> ((float) getWidth() - 16.0f, (float) y + 8.0f, 10.0f, (float) estat.altP (i) - 16.0f),
                                estat.nivell (i, 0), estat.nivell (i, t.canals == 2 ? 1 : 0));

        g.setColour (tema::linia.withAlpha (0.6f));
        g.fillRect (0, r.getBottom() - 1, getWidth(), 1);

        if (const int nl = estat.numLanes (i); nl > 0)
        {
            // 0.81: el nom de cada subpista i un llum si sona al comp
            const auto zones = ed::zonesTakes (p, i);
            const auto col = EstatEstudi::colorPista (t);
            for (int k = 0; k < nl; ++k)
            {
                const auto rl = juce::Rectangle<int> (0, estat.yLane (i, k), getWidth(), estat.altLane());
                g.setColour (juce::Colour (0xff131317));
                g.fillRect (rl);
                g.setColour (col.withAlpha (0.35f));
                g.fillRect (rl.getX() + 14, rl.getY() + 4, 2, rl.getHeight() - 8);
                const bool sona = k < (int) zones.size() && ! zones[(size_t) k].empty();
                g.setColour (sona ? col : juce::Colours::black.withAlpha (0.6f));
                g.fillEllipse ((float) rl.getX() + 24.0f, (float) rl.getCentreY() - 4.0f, 8.0f, 8.0f);
                g.setColour (col.withAlpha (0.7f));
                g.drawEllipse ((float) rl.getX() + 24.0f, (float) rl.getCentreY() - 4.0f, 8.0f, 8.0f, 1.0f);
                g.setColour (sona ? tema::text : tema::suau);
                g.setFont (dibuix::lletra (12.0f, sona));
                g.drawText ("Presa "_ca + juce::String (k + 1), rl.withTrimmedLeft (40).withTrimmedRight (24), juce::Justification::centredLeft, true);
                g.setColour (tema::linia.withAlpha (0.4f));
                g.fillRect (0, rl.getBottom() - 1, getWidth(), 1);
            }
        }
    }

    {
        const int y = estat.yPista (estat.numPistes());
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (13.0f));
        g.drawText ("+ Pista nova", juce::Rectangle<int> (14, y + 6, getWidth() - 20, 32), juce::Justification::centredLeft, true);
    }

    if (arrossegant >= 0 && desti >= 0 && desti != arrossegant)
    {
        const int y = desti > arrossegant ? estat.yPista (desti + 1) : estat.yPista (desti);
        g.setColour (tema::accent);
        g.fillRect (0, y - 1, getWidth(), 3);
    }

    g.setColour (tema::linia);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
}

void Capcaleres::menu (int pista)
{
    // 1.83: amb més d'una pista triada (Ctrl/Maj), el menú fa la feina a totes
    if (estat.pistaEsTriada (pista) && estat.indexsTriades().size() > 1) { menuDiverses(); return; }
    const auto& t = estat.projecte.pistes[(size_t) pista];
    juce::PopupMenu colors;
    for (int c = 0; c < ed::colorsPista; ++c)
        colors.addColouredItem (20 + c, EstatEstudi::nomColor (c), EstatEstudi::colorPista (c), true, t.color == c);

    juce::PopupMenu entrades = EstatEstudi::menuEntrades (estat.nomsEntrades, t, 1000);   // 0.34: mono i estèreo junts

    juce::PopupMenu sons;
    if (t.tipus == "midi")
    {
        sons.addItem (56, "Mibase LEAD (sinte de solistes)"_ca, true, mibase::lead::esLead (t));   // 0.89 (abans, els sons del sinte bàsic)
        sons.addSubMenu ("General MIDI (128 sons)"_ca, bancgm::menu (200, mibase::gm::programa (t.instrument)), true, juce::Image(), mibase::gm::programa (t.instrument) >= 0);   // 0.31
        sons.addSubMenu ("Guitarres (SoundFonts)"_ca, guitarres::menu (7000, t.instrument), true, juce::Image(), t.instrument.rfind ("sf2:", 0) == 0);   // 0.43
        sons.addItem (58, "Samplejador"_ca, true, mibase::esSampler (t));
        sons.addItem (57, "Mibase SUB & BASS (sinte de baixos)"_ca, true, mibase::subbass::esSubBass (t));   // 0.88
        sons.addItem (60, "Mibase ATMOS (pads i atmosferes)"_ca, true, mibase::atmos::esAtmos (t));   // 0.90
        sons.addItem (61, "Mibase NEO (síntesi híbrida, disseny de so)"_ca, true, mibase::neo::esNeo (t));   // 0.93
        sons.addItem (62, "Mibase VINTAGE (analògic clàssic)"_ca, true, mibase::analogic::esVintage (t));   // 1.4
        sons.addItem (63, "Mibase Vocal Melody (veu que taral·leja)"_ca, true, mibase::vocal::esVocal (t));   // 1.55
        sons.addSeparator();
        sons.addItem (59, "Plugins VST3: a la columna esquerra, «Instrument»"_ca, false);
    }

    juce::PopupMenu m;
    m.addItem (1, "Canvia el nom…"_ca);
    m.addSubMenu ("Color", colors);
    if (t.tipus == "midi")
        m.addSubMenu ("Instrument"_ca, sons);
    else if (mibase::esKit (t) || mibase::esBus (t) || mibase::esAcords (t)) {}
    else
    {
        m.addItem (3, t.canals == 2 ? "Fes-la mono" : "Fes-la estèreo"_ca);
        m.addSubMenu ("Entrada per gravar"_ca, entrades);
        if (! t.takes.empty())   // 0.81
        {
            m.addSeparator();
            m.addItem (12, t.takesObertes ? "Plega les preses"_ca : "Desplega les preses ("_ca + juce::String ((int) t.takes.size()) + ")");
            m.addItem (13, "Consolida el comp: un àudio nou amb els trossos triats"_ca);
            m.addItem (15, "Esborra totes les preses (el que sona es queda)"_ca);   // 1.24
        }
    }
    if (! mibase::esBus (t) && ! mibase::esAcords (t))   // 0.82: també les pistes MIDI
    {
        m.addSeparator();
        m.addItem (14, "Print: un àudio nou amb els efectes aplicats"_ca, ed::rangClips (t).second > ed::rangClips (t).first);
    }
    m.addSeparator();
    if (! mibase::esAcords (t)) m.addItem (16, "Duplica la pista"_ca);   // 1.83
    m.addItem (2, "Esborra la pista");
    m.addSeparator();
    m.addItem (9, "Afegeix una pista…"_ca);   // 0.42: sense haver d'anar al final de la taula
    m.addItem (11, "Automatització… (A)"_ca + (t.autos.empty() ? juce::String() : " · " + juce::String ((int) t.autos.size()) + " línies"_ca));   // 0.56
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, pista] (int r)
    {
        if (r == 0 || pista >= estat.numPistes()) return;
        if (r == 1) { if (onCanviaNom) onCanviaNom (pista); return; }
        if (r == 11) { if (onAutomatitzacio) onAutomatitzacio (pista); return; }   // 0.56
        if (r == 12) { auto& tt = estat.projecte.pistes[(size_t) pista]; tt.takesObertes = ! tt.takesObertes; estat.canviat(); return; }   // 0.81
        if (r == 13) { if (onConsolidaComp) onConsolidaComp (pista); return; }
        if (r == 15)   // 1.24
        {
            estat.desfes.abans (estat.projecte);
            const int n = ed::treuTotesLesTakes (estat.projecte, pista);
            estat.info = "Esborrades "_ca + juce::String (n) + " preses (els fitxers es conserven; Ctrl+Z ho desfà)"_ca;
            estat.canviat();
            return;
        }
        if (r == 14) { if (onPrint) onPrint (pista); return; }   // 0.82
        if (r == 9)
        {
            VistaPistes::menuPistaNova (*this, [this] (const juce::String& tipus, int canals) { if (onPistaNova) onPistaNova (tipus, canals); });
            return;
        }
        comencaCanvi();
        restaura();
        auto& tt = estat.projecte.pistes[(size_t) pista];
        juce::String evolucio;
        if (r == 16)   // 1.83
        {
            evolucio = "Pista duplicada: «"_ca + dibuix::utf8 (tt.nom) + "»"_ca;
            ed::duplicaPista (estat.projecte, pista);
            estat.recalculaFiles();
        }
        else if (r == 2)
        {
            evolucio = "Pista esborrada: «"_ca + dibuix::utf8 (tt.nom) + "»"_ca;
            ed::esborraPista (estat.projecte, pista);
            estat.capTriat();
        }
        else if (r == 3) tt.canals = tt.canals == 2 ? 1 : 2;
        else if (r == 57 && ! mibase::subbass::esSubBass (tt))   // 0.88
        {
            tt.instrument = mibase::subbass::idInstrument;
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: Mibase SUB & BASS"_ca;
        }
        else if (r == 58)
        {
            tt.instrument = mibase::instrumentSampler;
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: samplejador"_ca;
        }
        else if (r >= 7000 && r < 12000)
        {
            const auto ins = guitarres::tria (r - 7000);   // 0.43
            if (! ins.empty())
            {
                tt.instrument = ins;
                tt.nomInstrument.clear(); tt.estatInstrument.clear();
                evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: "_ca + juce::String::fromUTF8 (mibase::midi::nomInstrument (ins).c_str());
            }
        }
        else if (r >= 200 && r < 328)
        {
            tt.instrument = mibase::gm::instrument (r - 200);
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: General MIDI "_ca + juce::String::fromUTF8 (mibase::gm::nomPrograma (r - 200));
            juce::MessageManager::callAsync ([this] { bancgm::assegura (this, {}); });
        }
        else if (r == 63 && ! mibase::vocal::esVocal (tt))   // 1.55
        {
            tt.instrument = mibase::vocal::idInstrument;
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: Mibase Vocal Melody"_ca;
        }
        else if (r == 62 && ! mibase::analogic::esVintage (tt))   // 1.4
        {
            tt.instrument = mibase::analogic::idInstrument;
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: Mibase VINTAGE"_ca;
        }
        else if (r == 61 && ! mibase::neo::esNeo (tt))   // 0.93
        {
            tt.instrument = mibase::neo::idInstrument;
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: Mibase NEO"_ca;
        }
        else if (r == 60 && ! mibase::atmos::esAtmos (tt))   // 0.90
        {
            tt.instrument = mibase::atmos::idInstrument;
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: Mibase ATMOS"_ca;
        }
        else if (r == 56 && ! mibase::lead::esLead (tt))   // 0.89
        {
            tt.instrument = mibase::lead::idInstrument;
            tt.nomInstrument.clear(); tt.estatInstrument.clear();
            evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: Mibase LEAD"_ca;
        }
        else if (EstatEstudi::aplicaEntrada (tt, r, 1000)) evolucio = "Pista «"_ca + dibuix::utf8 (tt.nom) + "»: entrada "_ca + EstatEstudi::textEntrada (tt);
        else if (r >= 20 && r < 40) { tt.color = r - 20; tt.rgb = 0; }
        acabaCanvi (evolucio);
    });
}

void Capcaleres::menuDiverses()
{
    // 1.83: el menú del botó dret quan hi ha diverses pistes triades: color, duplica, silencia, solo, esborra
    std::vector<std::string> ids;
    for (int i : estat.indexsTriades()) ids.push_back (estat.projecte.pistes[(size_t) i].id);
    const int n = (int) ids.size();
    juce::PopupMenu colors;
    for (int c = 0; c < ed::colorsPista; ++c)
        colors.addColouredItem (20 + c, EstatEstudi::nomColor (c), EstatEstudi::colorPista (c), true, false);
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (n) + " pistes triades"_ca);
    m.addSubMenu ("Color (a totes)"_ca, colors);
    m.addItem (4, "Duplica-les"_ca);
    m.addItem (5, "Silencia-les / treu el silenci"_ca);
    m.addItem (6, "Solo a totes / treu el solo"_ca);
    m.addSeparator();
    m.addItem (2, "Esborra les "_ca + juce::String (n) + " pistes");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, ids, n] (int r)
    {
        if (r == 0) return;
        comencaCanvi();
        restaura();
        auto& p = estat.projecte;
        auto index = [&] (const std::string& id) { return ed::pistaPerId (p, id); };
        juce::String evolucio;
        if (r == 2)
        {
            for (auto& id : ids) if (const int i = index (id); i >= 0) ed::esborraPista (p, i);
            estat.pistesTriades.clear();
            estat.capTriat();
            evolucio = "Esborrades "_ca + juce::String (n) + " pistes";
        }
        else if (r == 4)
        {
            std::vector<std::string> copies;
            for (auto& id : ids)
                if (const int i = index (id); i >= 0)
                    if (const int c = ed::duplicaPista (p, i); c >= 0) copies.push_back (p.pistes[(size_t) c].id);
            evolucio = "Duplicades "_ca + juce::String ((int) copies.size()) + " pistes";
        }
        else if (r == 5 || r == 6)
        {
            bool totes = true;
            for (auto& id : ids) if (const int i = index (id); i >= 0) totes = totes && (r == 5 ? p.pistes[(size_t) i].mut : p.pistes[(size_t) i].solo);
            for (auto& id : ids) if (const int i = index (id); i >= 0) (r == 5 ? p.pistes[(size_t) i].mut : p.pistes[(size_t) i].solo) = ! totes;
        }
        else if (r >= 20 && r < 40)
            for (auto& id : ids) if (const int i = index (id); i >= 0) { p.pistes[(size_t) i].color = r - 20; p.pistes[(size_t) i].rgb = 0; }
        estat.recalculaFiles();
        acabaCanvi (evolucio);
    });
}

juce::Rectangle<int> Capcaleres::rectPuntMix (int fila) const
{
    // 1.24: just abans del botó de les preses (o del vúmetre), a la fila del nom
    if (fila < 0 || fila >= estat.numPistes() || estat.puntsMix.empty()) return {};
    const auto& t = estat.projecte.pistes[(size_t) fila];
    if (estat.puntsMix.find (t.id) == estat.puntsMix.end()) return {};
    const auto rp = rectPreses (fila);
    const int dreta = rp.isEmpty() ? getWidth() - 24 : rp.getX() - 4;
    return { dreta - 14, estat.yPista (fila) + 9, 14, 14 };
}

juce::Rectangle<int> Capcaleres::rectPreses (int fila) const
{
    // 0.81: plega / desplega les subpistes de les preses (al costat del nom)
    if (fila < 0 || fila >= estat.numPistes() || estat.modeFila (fila) != 1) return {};
    const auto& t = estat.projecte.pistes[(size_t) fila];
    if (t.takes.empty() || mibase::esMidi (t) || mibase::esBus (t)) return {};
    const int w = juce::jmin (70, getWidth() - 120);
    if (w < 40) return {};
    return { getWidth() - 24 - w, estat.yPista (fila) + 6, w, 19 };
}

juce::Rectangle<int> Capcaleres::zonaES (int fila) const
{
    // 1.20: a sobre del botó de gravar. 1.21: a les pistes d'instrument, una més a la dreta (instrument, so, Ac, E/S)
    return rectTecla (fila, 3);   // 1.133: sempre al costat del gravar, a totes les pistes igual
}

juce::Rectangle<int> Capcaleres::rectES (int fila) const
{
    // 0.37: el botó E/S, el mateix rectangle per pintar-lo i per clicar-lo (si no hi cap, no hi és)
    // 0.65: sempre a la dreta i de la mateixa mida a totes les pistes
    return zonaES (fila);   // 1.20: sempre, a la graella
}

juce::Rectangle<int> Capcaleres::rectAltraTonalitat (int fila) const
{
    // 0.65: el botó «Una altra» de la tonalitat, a la capçalera de la pista d'Acords (a la segona fila)
    if (fila < 0 || fila >= estat.numPistes() || ! mibase::esAcords (estat.projecte.pistes[(size_t) fila])) return {};
    const int y = estat.yPista (fila) + 6 + 20;
    const juce::Rectangle<int> r (getWidth() - 10 - 64, y + 1, 64, 20);
    return r.getX() > 110 && estat.altP (fila) >= 50 ? r : juce::Rectangle<int>();
}

bool Capcaleres::esEstreta (int fila) const
{
    const auto& t = estat.projecte.pistes[(size_t) fila];
    return zonaES (fila).getWidth() < (t.tipus == "audio" ? 104 : 52);
}

juce::Rectangle<int> Capcaleres::rectEntradaCap (int fila) const
{
    // 0.35: la meitat esquerra de la zona E/S (només a les pistes d'àudio)
    if (fila >= estat.numPistes() || estat.projecte.pistes[(size_t) fila].tipus != "audio") return {};
    auto z = zonaES (fila);
    return z.removeFromLeft ((z.getWidth() - 4) / 2);
}

juce::Rectangle<int> Capcaleres::rectSortidaCap (int fila) const
{
    auto z = zonaES (fila);
    if (fila < estat.numPistes() && estat.projecte.pistes[(size_t) fila].tipus == "audio") z.removeFromLeft ((z.getWidth() - 4) / 2 + 4);
    return z;
}

juce::Rectangle<int> Capcaleres::rectSegueix (int fila) const
{
    // 0.41: «segueix la pista d'Acords», a les pistes d'instrument, després del botó de l'instrument (si hi cap)
    if (fila < 0 || fila >= estat.numPistes()) return {};
    const auto& t = estat.projecte.pistes[(size_t) fila];
    if (! mibase::esMidi (t) || mibase::esAcords (t) || mibase::esKit (t)) return {};
    return rectCellaDalt (fila, 2);   // 1.21: a sobre del gravar (el so va al costat de l'instrument)
}

juce::Rectangle<int> Capcaleres::rectSo (int fila) const
{
    // 1.21: a les pistes d'instrument (no a la bateria ni a la pista d'Acords), al costat del botó de l'instrument
    if (fila < 0 || fila >= estat.numPistes()) return {};
    const auto& t = estat.projecte.pistes[(size_t) fila];
    if (! mibase::esMidi (t) || mibase::esAcords (t) || mibase::esKit (t)) return {};
    return rectCellaDalt (fila, 1);
}

juce::Rectangle<int> Capcaleres::rectObreInstrument (int fila) const
{
    return rectCellaDalt (fila, 0);   // 1.20: a sobre de la M
}

int Capcaleres::voraA (juce::Point<int> p) const
{
    for (int i = 0; i < estat.numPistes(); ++i)
    {
        if (estat.modeFila (i) != 1) continue;
        const int baix = estat.yPista (i) + estat.altP (i);
        if (std::abs (p.y - baix) <= 3) return i;
    }
    return -1;
}

void Capcaleres::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (voraA (e.getPosition()) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void Capcaleres::mouseDown (const juce::MouseEvent& e)
{
    const int fila = estat.pistaA (e.y);
    arrossegant = desti = -1;
    redimensiona = voraA (e.getPosition());
    if (redimensiona >= 0)
    {
        // 1.59: la pista es fa més alta (o més baixa, fins a la mínima); queda desada amb el projecte
        alcada0 = estat.altP (redimensiona);
        inici = e.getPosition();
        comencaCanvi();
        return;
    }

    if (fila == estat.numPistes() && e.y < estat.yPista (fila) + 44)
    {
        VistaPistes::menuPistaNova (*this, [this] (const juce::String& tipus, int canals) { if (onPistaNova) onPistaNova (tipus, canals); });
        return;
    }
    if (fila == -1 && e.y >= estat.yMaster())
    {
        estat.pistaTriada = EstatEstudi::master;   // 0.17: tria el màster (la columna esquerra en mostra el fader i la sortida)
        estat.triats.clear();
        estat.avisa();
        return;
    }
    if (fila < 0 || fila >= estat.numPistes()) return;
    if (rectPuntMix (fila).expanded (3).contains (e.getPosition()) && onPuntMix)   // 1.24: obre el Mix Assistant a la pista
    {
        onPuntMix (estat.projecte.pistes[(size_t) fila].id);
        return;
    }
    if (rectPreses (fila).contains (e.getPosition()))   // 0.81: plega / desplega les preses
    {
        auto& tt = estat.projecte.pistes[(size_t) fila];
        tt.takesObertes = ! tt.takesObertes;
        estat.canviat();
        return;
    }
    if (estat.laneA (e.y).first >= 0) return;   // 0.81: el nom d'una subpista (les preses es trien a la taula)

    if (estat.filaCarpeta (fila))
    {
        // Carpeta plegada: M / S per a totes; un clic tria totes les seves pistes; doble clic la desplega.
        const auto membres = ed::pistesDeCarpeta (estat.projecte, estat.projecte.pistes[(size_t) fila].carpeta);
        const auto b = teclaA (fila, e.getPosition());
        if (b == Tecla::Mut || b == Tecla::Solo)
        {
            comencaCanvi();
            restaura();
            bool tots = true;
            for (int m : membres) tots &= b == Tecla::Mut ? estat.projecte.pistes[(size_t) m].mut : estat.projecte.pistes[(size_t) m].solo;
            for (int m : membres) (b == Tecla::Mut ? estat.projecte.pistes[(size_t) m].mut : estat.projecte.pistes[(size_t) m].solo) = ! tots;
            acabaCanvi();
            return;
        }
        if (! e.mods.isCommandDown() && ! e.mods.isShiftDown()) { estat.pistesTriades.clear(); estat.capTriat(); }
        for (int m : membres) estat.pistesTriades.push_back (estat.projecte.pistes[(size_t) m].id);
        estat.pistaTriada = fila;
        estat.avisa();
        return;
    }

    // Ctrl: afegeix o treu la pista de les triades; Maj: totes des de la triada fins a aquesta.
    if (e.mods.isCommandDown() && ! e.mods.isPopupMenu())
    {
        const auto& id = estat.projecte.pistes[(size_t) fila].id;
        auto& v = estat.pistesTriades;
        if (estat.pistaTriada >= 0 && estat.pistaTriada < estat.numPistes())
        {
            const auto& principal = estat.projecte.pistes[(size_t) estat.pistaTriada].id;
            if (std::find (v.begin(), v.end(), principal) == v.end()) v.push_back (principal);
        }
        if (auto it = std::find (v.begin(), v.end(), id); it != v.end() && fila != estat.pistaTriada) v.erase (it);
        else if (it == v.end()) v.push_back (id);
        estat.avisa();
        return;
    }
    if (e.mods.isShiftDown() && ! e.mods.isPopupMenu() && estat.pistaTriada >= 0)
    {
        for (int i = juce::jmin (fila, estat.pistaTriada); i <= juce::jmax (fila, estat.pistaTriada); ++i)
            if (estat.altDe (i) > 0) estat.pistesTriades.push_back (estat.projecte.pistes[(size_t) i].id);
        estat.avisa();
        return;
    }
    if (! e.mods.isPopupMenu()) estat.pistesTriades.clear();

    if (estat.pistaTriada != fila) estat.capTriat();
    estat.pistaTriada = fila;

    if (! e.mods.isPopupMenu() && rectSo (fila).contains (e.getPosition()))   // 1.21
    {
        estat.avisa();
        if (onMenuSo) onMenuSo (fila, localAreaToGlobal (rectSo (fila)));
        return;
    }
    if (! e.mods.isPopupMenu() && mibase::esMidi (estat.projecte.pistes[(size_t) fila]) && rectObreInstrument (fila).contains (e.getPosition()))
    {
        estat.avisa();
        if (onObreInstrument) onObreInstrument (fila);
        return;
    }

    if (e.mods.isPopupMenu())
    {
        estat.avisa();
        menu (fila);
        return;
    }

    if (mibase::esAcords (estat.projecte.pistes[(size_t) fila]) && rectAltraTonalitat (fila).contains (e.getPosition()))
    {
        // 0.65: «Una altra»: la següent tonalitat possible (es queda mentre les notes i els acords la permetin)
        namespace hm = mibase::harmonia;
        comencaCanvi();
        restaura();
        auto& p = estat.projecte;
        p.tonalitatPreferida = hm::seguentCandidata (p);
        p.tePreferida = true;
        p.tonalitatAuto = true;
        const auto ton = hm::tonalitatEfectiva (p);
        acabaCanvi ("Tonalitat: "_ca + dibuix::utf8 (hm::nomTonalitat (ton)) + " (provant-ne una altra)"_ca);
        estat.info = "Tonalitat: "_ca + dibuix::utf8 (hm::nomTonalitat (ton)) + ". Si afegeixes acords que no hi encaixen, tornarà a la més probable."_ca;
        return;
    }
    if (mibase::esAcords (estat.projecte.pistes[(size_t) fila]))   // 0.36: la pista d'Acords no té tecles ni E/S: només es tria
    {
        estat.pistaTriada = fila;
        estat.avisa();
        return;
    }

    // 0.35: entrada i sortida (les dues caixes, o el botó E/S si la capçalera és estreta)
    if (! e.mods.isPopupMenu() && rectSegueix (fila).contains (e.getPosition()))
    {
        // 0.41: els patrons d'aquesta pista llegeixen (o no) la pista d'Acords
        comencaCanvi();
        restaura();
        auto& ts = estat.projecte.pistes[(size_t) fila];
        ts.segueixAcords = ! ts.segueixAcords;
        acabaCanvi ("«"_ca + dibuix::utf8 (ts.nom) + (ts.segueixAcords ? "» segueix la pista d'Acords"_ca : "» ja no segueix la pista d'Acords"_ca));
        return;
    }
    if (! mibase::esBus (estat.projecte.pistes[(size_t) fila]))
    {
        const auto pos = e.getPosition();
        const bool estreta = true;   // 0.36: sempre el botó E/S
        const auto zE = rectES (fila);   // 0.37: només on hi ha el botó pintat
        const bool clicEntrada = ! estreta && rectEntradaCap (fila).contains (pos);
        const bool clicSortida = ! estreta && rectSortidaCap (fila).contains (pos);
        const bool clicES = estreta && zE.contains (pos);
        if (clicEntrada || clicSortida || clicES)
        {
            estat.avisa();
            const auto& p = estat.projecte;
            const auto& t = p.pistes[(size_t) fila];
            juce::PopupMenu m;
            if ((clicEntrada || clicES) && t.tipus == "audio")
            {
                // 0.36: IN ▸ (entrades disponibles)
                if (clicES)
                {
                    // 0.37: IN i OUT són dues seccions iguals
                    m.addSectionHeader ("IN");
                    m.addSubMenu (EstatEstudi::textEntrada (t), EstatEstudi::menuEntrades (estat.nomsEntrades, t, 1000));
                }
                else m = EstatEstudi::menuEntrades (estat.nomsEntrades, t, 1000);
            }
            const auto llistaTeclats = clicES && mibase::esMidi (t) && teclats ? teclats() : juce::Array<juce::MidiDeviceInfo>();
            if (clicES && mibase::esMidi (t))
            {
                // 0.40: a les pistes d'instrument, IN és el teclat MIDI que la toca
                m.addSectionHeader ("IN");
                juce::PopupMenu sub;
                sub.addItem (5000, "Qualsevol (el que toca la pista triada)", true, t.entradaMidi.empty());
                for (int k = 0; k < llistaTeclats.size(); ++k)
                    sub.addItem (5001 + k, llistaTeclats[k].name, true, t.entradaMidi == llistaTeclats[k].identifier.toStdString());
                if (llistaTeclats.isEmpty()) sub.addItem (-1, "No hi ha cap teclat MIDI connectat", false);
                m.addSubMenu ("Teclat: "_ca + (t.entradaMidi.empty() ? "qualsevol"_ca : dibuix::utf8 (t.entradaMidiNom)), sub);
            }
            if (clicSortida || clicES)
                EstatEstudi::afegeixMenuSortida (m, p, t, estat.nomsSortides);   // OUT: MASTER L+R, FX ▸, Grups ▸, Targeta ▸
            juce::Component::SafePointer<Capcaleres> jo (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, fila, llistaTeclats] (int r)
            {
                if (jo == nullptr || r <= 0 || fila >= jo->estat.numPistes()) return;
                jo->comencaCanvi();
                jo->restaura();
                auto& tt = jo->estat.projecte.pistes[(size_t) fila];
                juce::String text;
                if (r >= 5000 && r <= 5000 + llistaTeclats.size())
                {
                    if (r == 5000) { tt.entradaMidi.clear(); tt.entradaMidiNom.clear(); text = "la toca qualsevol teclat"_ca; }
                    else
                    {
                        const auto d = llistaTeclats[r - 5001];
                        tt.entradaMidi = d.identifier.toStdString(); tt.entradaMidiNom = d.name.toStdString();
                        text = "la toca el teclat «"_ca + d.name + "»"_ca;
                    }
                }
                else if (EstatEstudi::aplicaEntrada (tt, r, 1000)) text = "entrada "_ca + EstatEstudi::textEntrada (tt);
                else
                {
                    text = EstatEstudi::aplicaSortida (jo->estat.projecte, fila, r);   // 1.17: també la targeta
                    if (text.isEmpty()) text = "sortida canviada"_ca;
                }
                jo->acabaCanvi ("Pista «"_ca + dibuix::utf8 (jo->estat.projecte.pistes[(size_t) fila].nom) + "»: "_ca + text);
            });
            return;
        }
    }

    const auto b = teclaA (fila, e.getPosition());
    if (b == Tecla::Grava && mibase::esBus (estat.projecte.pistes[(size_t) fila])) { estat.avisa(); return; }   // els busos no graven
    if (b != Tecla::Cap)
    {
        comencaCanvi();
        restaura();
        auto& t = estat.projecte.pistes[(size_t) fila];
        if (b == Tecla::Mut) { const auto m = commutaMut (estat.projecte, fila); if (m.isNotEmpty()) estat.info = m; }
        else if (b == Tecla::Solo) t.solo = ! t.solo;
        else ed::triaGravacio (estat.projecte, fila);
        acabaCanvi();
        return;
    }

    arrossegant = fila;
    inici = e.getPosition();
    estat.avisa();
}

void Capcaleres::mouseDrag (const juce::MouseEvent& e)
{
    if (redimensiona >= 0 && redimensiona < estat.numPistes())
    {
        const int h = juce::jmax (estat.altPista, alcada0 + e.y - inici.y);
        estat.projecte.pistes[(size_t) redimensiona].alcada = juce::jlimit (1.0f, 6.0f, (float) h / (float) estat.altPista);
        estat.info = "Alçada de la pista: "_ca + juce::String (estat.altP (redimensiona)) + " px";
        estat.avisa();
        return;
    }
    if (arrossegant < 0) return;
    // 0.10: una pista MIDI arrossegada fora dels noms es pot deixar al botó de notes fantasma d'un Piano Roll.
    if (! getLocalBounds().contains (e.getPosition()) && arrossegant < estat.numPistes()
        && mibase::esMidi (estat.projecte.pistes[(size_t) arrossegant]))
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            const auto& t = estat.projecte.pistes[(size_t) arrossegant];
            const auto nom = dibuix::utf8 (t.nom);
            juce::Image im (juce::Image::ARGB, 140, 28, true);
            {
                juce::Graphics g (im);
                g.setColour (EstatEstudi::colorPista (t).withAlpha (0.85f));
                g.fillRoundedRectangle (0.0f, 0.0f, 140.0f, 28.0f, 6.0f);
                g.setColour (juce::Colours::black);
                g.setFont (dibuix::lletra (13.0f, true));
                g.drawText (nom, 6, 0, 128, 28, juce::Justification::centred, true);
            }
            arrossegant = desti = -1;
            estat.info = "Deixa «"_ca + nom + "» al botó de notes fantasma d'un Piano Roll"_ca;
            estat.avisa();
            c->startDragging ("mibase-pista:" + juce::String (t.id), this, juce::ScaledImage (im), true);
            return;
        }
    if (std::abs (e.y - inici.y) < 6) return;
    desti = juce::jlimit (0, estat.numPistes() - 1, estat.pistaA (e.y));
    estat.info = "Mou la pista a la posició "_ca + juce::String (desti + 1);
    estat.avisa();
}

void Capcaleres::mouseUp (const juce::MouseEvent&)
{
    if (redimensiona >= 0)
    {
        redimensiona = -1;
        acabaCanvi();
        estat.info.clear();
        estat.avisa();
        return;
    }
    if (arrossegant >= 0 && desti >= 0 && desti != arrossegant)
    {
        comencaCanvi();
        restaura();
        ed::mouPista (estat.projecte, arrossegant, desti);
        estat.pistaTriada = desti;
        acabaCanvi();
    }
    arrossegant = desti = -1;
    estat.info.clear();
    estat.avisa();
}

void Capcaleres::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int fila = estat.pistaA (e.y);
    if (fila >= 0 && fila < estat.numPistes() && estat.filaCarpeta (fila))
    {
        if (auto* c = ed::carpeta (estat.projecte, estat.projecte.pistes[(size_t) fila].carpeta)) c->plegada = false;
        estat.canviat();
        return;
    }
    if (fila >= 0 && fila < estat.numPistes() && teclaA (fila, e.getPosition()) == Tecla::Cap && onCanviaNom)
        onCanviaNom (fila);
}

//==============================================================================
// ColumnaEsquerra
//==============================================================================
ColumnaEsquerra::ColumnaEsquerra (EstatEstudi& e) : SeccioEstudi (e)
{
    addChildComponent (seguidors);   // 0.37
    addChildComponent (opcions);
    for (auto* b : { &btTreball, &btMescles, &btEstructura })
    {
        addAndMakeVisible (b);
        b->setMidaText (12.0f);
        b->setLlum (vintage::ledTaronja);
    }
    btTreball.onClick = [this] { estat.vistaMescles = estat.vistaEstructura = false; estat.avisa(); };
    btMescles.onClick = [this] { if (onMescles) onMescles(); };   // 1.16: obre o tanca la finestra de la taula de mescles (F9)
    btEstructura.onClick = [this] { estat.vistaEstructura = true; estat.vistaMescles = false; estat.avisa(); };
    changeListenerCallback (nullptr);
}

void ColumnaEsquerra::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const bool ambOpcions = ! estat.foraTreball() && ! ambEditor() && ! ambAcords();
    seguidors.setVisible (ambAcords());   // 0.37
    if (seguidors.isVisible()) seguidors.refresca();
    const int alt = ambOpcions ? opcions.alcada() : 0;
    opcions.setVisible (ambOpcions && alt > 0);
    if (opcions.isVisible()) opcions.actualitza();
    if (alt != altOpcions) { altOpcions = alt; resized(); }
    btTreball.setToggleState (! estat.foraTreball(), juce::dontSendNotification);
    btMescles.setToggleState (estat.mesclesFinestra, juce::dontSendNotification);
    btEstructura.setToggleState (estat.vistaEstructura, juce::dontSendNotification);
    if (panellEditor != nullptr && panellEditor->isVisible() != ambEditor())
    {
        panellEditor->setVisible (ambEditor());
        resized();
    }
    repaint();
}

void ColumnaEsquerra::resized()
{
    // 0.57: pestanyes més primes (en pantalles baixes encara més), per deixar lloc al que hi ha a sota
    auto r = getLocalBounds().reduced (8, 6);
    const int altBoto = getHeight() < 640 ? 24 : 28;
    btTreball.setBounds (r.removeFromTop (altBoto));
    r.removeFromTop (3);
    btMescles.setBounds (r.removeFromTop (altBoto));
    r.removeFromTop (3);
    btEstructura.setBounds (r.removeFromTop (altBoto));
    r.removeFromTop (10);
    if (panellEditor != nullptr) panellEditor->setBounds (r.withTrimmedLeft (-2).withTrimmedRight (-4).withTrimmedBottom (-6));
    seguidors.setBounds (r);   // 0.37
    zonaNom = r.removeFromTop (44);
    opcions.setBounds (r.removeFromTop (altOpcions));
    if (altOpcions > 0) r.removeFromTop (8);
    zonaPan = r.removeFromTop (52);
    zonaTecles = r.removeFromBottom (30);
    zonaLcd = r.removeFromBottom (30);
    zonaFader = r;
}

void ColumnaEsquerra::paint (juce::Graphics& g)
{
    vintage::panell (g, getLocalBounds().toFloat());
    g.setColour (tema::linia);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    // A la taula de mescles, cada pista ja té la seva tira: aquí només hi ha les pestanyes.
    // Amb un editor obert, hi ha el seu panell (el d'harmonia) en lloc del fader.
    if (estat.foraTreball() || ambEditor() || ambAcords()) return;

    auto* t = estat.pista (estat.pistaTriada);
    auto cap = zonaNom.withTrimmedLeft (2);
    if (estat.masterTriat())
    {
        // 0.17: el màster: nom, fader i nivell de la sortida (la sortida es tria a les opcions de sobre).
        g.setColour (tema::accent);
        g.fillRect (cap.getX(), cap.getY() + 2, 4, 34);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (13.0f, true));
        g.drawText ("Màster"_ca, cap.withTrimmedLeft (10).removeFromTop (20), juce::Justification::centredLeft, true);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText ("L+R · on arriben les pistes"_ca, cap.withTrimmedLeft (10).withTrimmedTop (20), juce::Justification::centredLeft, true);
        dibuixEstudi::faderVertical (g, zonaFader.toFloat(), estat.projecte.masterDb, tema::accent, true, estat.nivellsSortida[0], estat.nivellsSortida[1]);
        vintage::lcd (g, zonaLcd.reduced (2, 3).toFloat(), EstatEstudi::textDb (estat.projecte.masterDb), {});
        return;
    }
    if (t == nullptr)
    {
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (12.0f));
        g.drawFittedText ("Tria una pista", cap, juce::Justification::centredLeft, 2);
        return;
    }

    g.setColour (EstatEstudi::colorPista (*t));
    g.fillRect (cap.getX(), cap.getY() + 2, 4, 34);
    g.setColour (tema::text);
    g.setFont (dibuix::lletra (13.0f, true));
    g.drawFittedText (dibuix::utf8 (t->nom), cap.withTrimmedLeft (10).removeFromTop (20), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (11.0f));
    g.drawText ("Pista " + juce::String (estat.pistaTriada + 1) + " · "_ca + textCanals (*t), cap.withTrimmedLeft (10).withTrimmedTop (20),
                juce::Justification::centredLeft, true);

    const bool actiu = sona (estat.projecte, *t);
    const auto color = EstatEstudi::colorPista (*t);
    vintage::pom (g, rectPom().toFloat(), (float) estat.panMostrat (*t), color, actiu);
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (10.5f, true));
    auto text = zonaPan.withTrimmedLeft (rectPom().getRight() - zonaPan.getX() + 8);
    g.drawText ("PAN", text.removeFromTop (zonaPan.getHeight() / 2), juce::Justification::bottomLeft);
    g.setColour (tema::textMig);
    g.setFont (dibuix::mono (12.0f));
    g.drawText (EstatEstudi::textPan (estat.panMostrat (*t)), text, juce::Justification::topLeft);

    dibuixEstudi::faderVertical (g, zonaFader.toFloat(), estat.faderMostrat (*t), color, actiu,
                                 estat.nivell (estat.pistaTriada, 0), estat.nivell (estat.pistaTriada, t->canals == 2 ? 1 : 0));

    vintage::lcd (g, zonaLcd.reduced (2, 3).toFloat(), EstatEstudi::textDb (estat.faderMostrat (*t)), {});

    const int ample = 28, sep = 4;
    auto tecles = zonaTecles.withSizeKeepingCentre (ample * 3 + sep * 2, 26);
    dibuixEstudi::teclaPetita (g, tecles.removeFromLeft (ample), "M", mutAra (estat.projecte, *t), vintage::ledBlau);
    tecles.removeFromLeft (sep);
    dibuixEstudi::teclaPetita (g, tecles.removeFromLeft (ample), "S", t->solo, vintage::ledGroc);
    tecles.removeFromLeft (sep);
    dibuixEstudi::teclaPetita (g, tecles.removeFromLeft (ample), {}, t->grava, vintage::ledVermell, true);
}

juce::Rectangle<int> ColumnaEsquerra::rectPom() const
{
    return zonaPan.withWidth (44).withSizeKeepingCentre (44, 44).withX (zonaPan.getX() + 4);
}

void ColumnaEsquerra::mouseDown (const juce::MouseEvent& e)
{
    movent = Arrossega::Res;
    if (ambEditor()) return;
    if (estat.masterTriat() && ! estat.foraTreball())
    {
        if (! zonaFader.contains (e.getPosition())) return;
        movent = Arrossega::Fader;
        valor0 = EstatEstudi::posFader (estat.projecte.masterDb);
        ultimaY = e.position.y;
        comencaCanvi();
        return;
    }
    auto* t = estat.pista (estat.pistaTriada);
    if (t == nullptr || estat.foraTreball()) return;

    auto tecles = zonaTecles.withSizeKeepingCentre (28 * 3 + 8, 26);
    for (int i = 0; i < 3; ++i)
    {
        if (juce::Rectangle<int> (tecles.getX() + i * 32, tecles.getY(), 28, 26).contains (e.getPosition()))
        {
            comencaCanvi();
            restaura();
            auto& tt = estat.projecte.pistes[(size_t) estat.pistaTriada];
            if (i == 0) { const auto m = commutaMut (estat.projecte, estat.pistaTriada); if (m.isNotEmpty()) estat.info = m; }
            else if (i == 1) tt.solo = ! tt.solo;
            else ed::triaGravacio (estat.projecte, estat.pistaTriada);
            acabaCanvi();
            return;
        }
    }

    if (zonaPan.contains (e.getPosition()))
    {
        movent = Arrossega::Pan;
        valor0 = (float) t->pan;
    }
    else if (zonaFader.contains (e.getPosition()))
    {
        movent = Arrossega::Fader;
        valor0 = EstatEstudi::posFader (t->faderDb);
    }
    else return;
    ultimaY = e.position.y;
    comencaCanvi();
}

void ColumnaEsquerra::mouseDrag (const juce::MouseEvent& e)
{
    if (movent == Arrossega::Res) return;
    restaura();
    const float dy = e.position.y - ultimaY;
    ultimaY = e.position.y;
    if (estat.masterTriat())
    {
        const auto carril = dibuixEstudi::carrilVertical (zonaFader.toFloat());
        valor0 = juce::jlimit (0.0f, 1.0f, valor0 - dy / carril.getHeight() * (e.mods.isShiftDown() ? 0.1f : 1.0f));
        estat.projecte.masterDb = EstatEstudi::dbFader (valor0);
        estat.info = "Volum del màster: "_ca + EstatEstudi::textDb (estat.projecte.masterDb);
        estat.avisa();
        return;
    }
    auto* t = estat.pista (estat.pistaTriada);
    if (t == nullptr) return;
    if (movent == Arrossega::Pan)
    {
        valor0 = juce::jlimit (-1.0f, 1.0f, valor0 - dy / (e.mods.isShiftDown() ? 1500.0f : 150.0f));
        t->pan = std::abs (valor0) < 0.005f ? 0.0 : (double) valor0;
        estat.info = "Panorama de «"_ca + dibuix::utf8 (t->nom) + "»: "_ca + EstatEstudi::textPan (t->pan);
    }
    else
    {
        const auto carril = dibuixEstudi::carrilVertical (zonaFader.toFloat());
        valor0 = juce::jlimit (0.0f, 1.0f, valor0 - dy / carril.getHeight() * (e.mods.isShiftDown() ? 0.1f : 1.0f));
        t->faderDb = EstatEstudi::dbFader (valor0);
        estat.info = "Volum de «"_ca + dibuix::utf8 (t->nom) + "»: "_ca + EstatEstudi::textDb (t->faderDb) + "  (Maj: més fi; doble clic: 0 dB)";
    }
    estat.avisa();
}

void ColumnaEsquerra::mouseUp (const juce::MouseEvent&)
{
    if (movent != Arrossega::Res) acabaCanvi();
    movent = Arrossega::Res;
}

void ColumnaEsquerra::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (estat.masterTriat() && ! estat.foraTreball() && ! ambEditor() && ! ambAcords() && zonaFader.contains (e.getPosition()))
    {
        comencaCanvi(); restaura(); estat.projecte.masterDb = 0.0; acabaCanvi();
        return;
    }
    if (estat.pista (estat.pistaTriada) == nullptr || estat.foraTreball() || ambEditor() || ambAcords()) return;
    const bool pan = zonaPan.contains (e.getPosition());
    if (! pan && ! zonaFader.contains (e.getPosition())) return;
    comencaCanvi();
    restaura();
    if (pan) estat.pista (estat.pistaTriada)->pan = 0.0;
    else estat.pista (estat.pistaTriada)->faderDb = 0.0;
    acabaCanvi();
}

//==============================================================================
// TaulaMescles
//==============================================================================
TaulaMescles::Geo TaulaMescles::geo (juce::Rectangle<int> r, bool master) const
{
    Geo g;
    const int x = r.getX() + 6, w = r.getWidth() - 12;
    g.nom = { x, 14, w, 24 };
    int y = 44;
    g.etInserts = { x, y, w, 12 };
    y += 14;
    for (int k = 0; k < numInserts; ++k) { g.inserts[(size_t) k] = { x, y, w, 18 }; y += 21; }
    y += 4;
    if (! master)
    {
        g.etEnvia = { x, y, w, 12 };
        y += 14;
        for (int k = 0; k < numEnvia; ++k) { g.envia[(size_t) k] = { x, y, w, 18 }; y += 21; }
        y += 2;
        g.entrada = { x, y, w, 18 };   // 0.34: d'on grava (pistes d'àudio), com a Pro Tools: entrada a sobre, sortida a sota
        y += 21;
        g.sortida = { x, y, w, 18 };   // 0.33: on va el so de la pista
        y += 24;
        g.pan = { x, y, w, 46 };
        y += 50;
        const int ample = 26, sep = 3;
        const int x0 = r.getCentreX() - (ample * 3 + sep * 2) / 2;
        for (int k = 0; k < 3; ++k) g.tecles[(size_t) k] = { x0 + k * (ample + sep), y, ample, 24 };
        y += 30;
    }
    else
        y = 44 + 14 + numInserts * 21 + 4 + 14 + numEnvia * 21 + 2 + 21 + 24 + 50 + 30;   // alineat amb les altres tires
    const int alt = juce::jlimit (90, 280, getHeight() - y - 30 - 26);
    g.fader = { r.getX() + 4, y, r.getWidth() - 8, alt };
    g.lcd = { x + 2, g.fader.getBottom() + 4, w - 4, 26 };
    g.numero = { r.getX(), g.lcd.getBottom() + 4, r.getWidth(), 18 };
    return g;
}

void TaulaMescles::pintaTira (juce::Graphics& g, juce::Rectangle<int> r, int i)
{
    const bool master = i < 0;
    const auto& p = estat.projecte;
    const auto* t = master ? nullptr : &p.pistes[(size_t) i];
    const auto color = master ? tema::accent : EstatEstudi::colorPista (*t);
    const auto ge = geo (r, master);

    vintage::panell (g, r.reduced (2, 0).toFloat(), 6.0f);
    if (! master && mibase::esBus (*t))
    {
        // 0.33: els busos, tenyits del seu color perquè es distingeixin de les pistes.
        g.setColour (color.withAlpha (0.07f));
        g.fillRoundedRectangle (r.reduced (2, 0).toFloat(), 6.0f);
    }
    if (! master && i == estat.pistaTriada)
    {
        g.setColour (tema::accent.withAlpha (0.6f));
        g.drawRoundedRectangle (r.reduced (2, 0).toFloat().reduced (0.5f), 6.0f, 1.5f);
    }
    g.setColour (color);
    g.fillRect (r.getX() + 8, 8, r.getWidth() - 16, 3);
    g.setColour (tema::text);
    g.setFont (dibuix::lletra (12.0f, true));
    g.drawFittedText (master ? "Màster"_ca : dibuix::utf8 (t->nom), ge.nom, juce::Justification::centred, 1, 0.75f);

    auto etiqueta = [&] (juce::Rectangle<int> z, const juce::String& text)
    {
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (9.5f, true));
        g.drawText (text, z, juce::Justification::centredLeft);
    };
    auto ranura = [&] (juce::Rectangle<int> z)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (z.toFloat(), 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (z.getX() + 3, z.getBottom() - 1, z.getWidth() - 6, 1);
        g.setColour (tema::linia2);
        g.setFont (dibuix::lletra (10.5f));
        g.drawText (juce::String::fromUTF8 ("—"), z, juce::Justification::centred);
    };
    etiqueta (ge.etInserts, "INSERTS");
    {
        // 0.20: els inserts de veritat (llumeta, nom, canviar). Si n'hi ha més de 4, l'últim diu quants en falten.
        const auto& v = master ? p.insertsMaster : t->inserts;
        for (int k = 0; k < numInserts; ++k)
        {
            const auto z = ge.inserts[(size_t) k];
            if (k == numInserts - 1 && (int) v.size() > numInserts)
            {
                ranura (z);
                g.setColour (tema::suau);
                g.fillRect (z.reduced (1));
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.fillRoundedRectangle (z.toFloat(), 3.0f);
                g.setColour (tema::text);
                g.setFont (dibuix::lletra (10.5f));
                g.drawText ("+" + juce::String ((int) v.size() - numInserts + 1) + " (columna esquerra)"_ca, z, juce::Justification::centred);
                continue;
            }
            inserts::pinta (g, z, k < (int) v.size() ? &v[(size_t) k] : nullptr, k == (int) v.size(), true);
        }
    }

    if (! master)
    {
        etiqueta (ge.etEnvia, "ENVIAMENTS");
        for (int k = 0; k < numEnvia; ++k)
        {
            const auto z = ge.envia[(size_t) k];
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (z.toFloat(), 3.0f);
            if (k >= (int) t->enviaments.size())
            {
                g.setColour (k == (int) t->enviaments.size() ? tema::suau : tema::linia2);
                g.setFont (dibuix::lletra (10.5f));
                g.drawText (k == (int) t->enviaments.size() ? juce::String ("+") : juce::String::fromUTF8 ("—"), z, juce::Justification::centred);
                continue;
            }
            // Llumeta (color = mode; apagada si no envia), nom del bus i nivell.
            const auto& e = t->enviaments[(size_t) k];
            const int d = ed::pistaPerId (p, e.desti);
            const bool encesa = e.actiu && ! e.mut;
            const auto led = e.mode == 0 ? vintage::ledGroc : (e.mode == 2 ? vintage::ledBlau : vintage::ledVerd);
            g.setColour (encesa ? led : tema::linia2);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) z.getX() + 8.0f, (float) z.getCentreY() }));
            g.setColour (encesa ? tema::text : tema::suau);
            g.setFont (dibuix::lletra (10.0f));
            g.drawText (d >= 0 ? dibuix::utf8 (p.pistes[(size_t) d].nom) : juce::String ("?"), z.withTrimmedLeft (15).withTrimmedRight (27),
                        juce::Justification::centredLeft, true);
            g.setColour (encesa ? tema::textMig : tema::suau);
            g.setFont (dibuix::mono (9.5f));
            g.drawText (e.nivellDb <= -59.9 ? juce::String ("-oo") : juce::String (e.nivellDb, 1), z.withTrimmedRight (3), juce::Justification::centredRight);
        }
        {
            // 0.34: d'on ve el so (només les pistes d'àudio graven d'una entrada de la targeta)
            const auto z = ge.entrada;
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (z.toFloat(), 3.0f);
            const bool audio = t->tipus == "audio";
            juce::Path fletxa;
            const float fx = (float) z.getX() + 5.0f, fy = (float) z.getCentreY();
            fletxa.addTriangle (fx + 6.0f, fy - 4.0f, fx + 6.0f, fy + 4.0f, fx, fy);   // cap a dins
            g.setColour (audio ? (t->grava ? vintage::ledVermell : tema::textMig) : tema::suau.withAlpha (0.4f));
            g.fillPath (fletxa);
            juce::String text;
            if (audio)
            {
                const auto& noms = estat.nomsEntrades;
                text = EstatEstudi::textEntrada (*t);
                if (t->entrada < noms.size() && noms[t->entrada].isNotEmpty())
                    text += "  " + noms[t->entrada] + (t->canals == 2 && t->entrada + 1 < noms.size() ? " / " + noms[t->entrada + 1] : juce::String());
            }
            else text = mibase::esBus (*t) ? juce::String() : juce::String ("MIDI");
            g.setColour (audio ? tema::text : tema::suau);
            g.setFont (dibuix::lletra (10.0f));
            g.drawText (text, z.withTrimmedLeft (15).withTrimmedRight (3), juce::Justification::centredLeft, true);
        }
        {
            // On va el so: fletxa i nom del bus (o «Sortida»).
            const auto z = ge.sortida;
            const int d = ed::pistaPerId (p, t->sortida);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (z.toFloat(), 3.0f);
            const auto c = d >= 0 ? EstatEstudi::colorPista (p.pistes[(size_t) d]) : tema::suau;
            juce::Path fletxa;
            const float fx = (float) z.getX() + 5.0f, fy = (float) z.getCentreY();
            fletxa.addTriangle (fx, fy - 4.0f, fx, fy + 4.0f, fx + 6.0f, fy);
            g.setColour (c);
            g.fillPath (fletxa);
            g.setColour (d >= 0 || t->sortidaTargeta >= 0 ? tema::text : tema::suau);
            g.setFont (dibuix::lletra (10.0f));
            g.drawText (EstatEstudi::textDesti (p, *t), z.withTrimmedLeft (15).withTrimmedRight (3),
                        juce::Justification::centredLeft, true);
        }

        const bool actiu = sona (p, *t);
        auto pomR = ge.pan.withWidth (44).withX (ge.pan.getX());
        vintage::pom (g, pomR.toFloat(), (float) estat.panMostrat (*t), color, actiu);
        auto text = ge.pan.withTrimmedLeft (48);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (9.5f, true));
        g.drawText ("PAN", text.removeFromTop (ge.pan.getHeight() / 2), juce::Justification::bottomLeft);
        g.setColour (tema::textMig);
        g.setFont (dibuix::mono (11.5f));
        g.drawText (EstatEstudi::textPan (estat.panMostrat (*t)), text, juce::Justification::topLeft);

        dibuixEstudi::teclaPetita (g, ge.tecles[0], "M", mutAra (estat.projecte, *t), vintage::ledBlau);
        dibuixEstudi::teclaPetita (g, ge.tecles[1], "S", t->solo, vintage::ledGroc);
        if (! mibase::esBus (*t)) dibuixEstudi::teclaPetita (g, ge.tecles[2], {}, t->grava, vintage::ledVermell, true);

        dibuixEstudi::faderVertical (g, ge.fader.toFloat(), estat.faderMostrat (*t), color, actiu, estat.nivell (i, 0), estat.nivell (i, t->canals == 2 ? 1 : 0));
        vintage::lcd (g, ge.lcd.toFloat(), EstatEstudi::textDb (estat.faderMostrat (*t)), {});
        g.setColour (tema::suau);
        g.setFont (dibuix::mono (12.0f));
        if (mibase::esBus (*t))
        {
            g.setColour (color);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawText (t->tipus == "fx" ? "RETORN FX" : "GRUP", ge.numero, juce::Justification::centred);
        }
        else
            g.drawText (juce::String (i + 1) + "  " + (mibase::esKit (*t) ? juce::String ("BAT") : t->tipus == "midi" ? juce::String ("MIDI") : EstatEstudi::textEntrada (*t)), ge.numero, juce::Justification::centred);
    }
    else
    {
        dibuixEstudi::faderVertical (g, ge.fader.toFloat(), p.masterDb, color, true, estat.nivellsSortida[0], estat.nivellsSortida[1]);
        vintage::lcd (g, ge.lcd.toFloat(), EstatEstudi::textDb (p.masterDb), {});
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText ("L  R", ge.numero, juce::Justification::centred);
    }
}

void TaulaMescles::paint (juce::Graphics& g)
{
    g.fillAll (tema::fons);
    pintaTira (g, rectMaster(), -1);

    if (estat.numPistes() == 0)
    {
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (14.0f));
        g.drawText ("Encara no hi ha pistes. Crea'n una a la taula de treball.", getLocalBounds().withRight (rectMaster().getX()).reduced (20),
                    juce::Justification::topLeft);
        return;
    }

    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (0, 0, rectMaster().getX() - 6, getHeight());
    const auto ordre = ordreTires();
    for (int lloc = 0; lloc < (int) ordre.size(); ++lloc)
    {
        auto r = rectLloc (lloc);
        if (r.getRight() < 0 || r.getX() > getWidth()) continue;
        pintaTira (g, r, ordre[(size_t) lloc]);
    }
    pintaNou (g);
}

void TaulaMescles::pintaNou (juce::Graphics& g)
{
    // 0.33: dos botons per fer busos, després de l'última tira.
    const auto r = rectNou();
    const char* textos[] = { "+ Grup", "+ Retorn" };
    for (int k = 0; k < 2; ++k)
    {
        const auto z = juce::Rectangle<int> (r.getX() + 6, 14 + k * 30, r.getWidth() - 12, 24);
        const auto c = k == 0 ? EstatEstudi::colorGrup : EstatEstudi::colorRetorn;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (z.toFloat(), 4.0f);
        g.setColour (c.withAlpha (0.8f));
        g.drawRoundedRectangle (z.toFloat().reduced (0.5f), 4.0f, 1.0f);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (11.0f, true));
        g.drawText (textos[k], z, juce::Justification::centred);
    }
}

std::vector<int> TaulaMescles::ordreTires() const
{
    std::vector<int> v;
    const auto& ps = estat.projecte.pistes;
    for (const char* tipus : { "", "bus", "fx" })
        for (int i = 0; i < (int) ps.size(); ++i)
            if (*tipus == 0 ? ! mibase::esBus (ps[(size_t) i]) && ! mibase::esAcords (ps[(size_t) i]) : ps[(size_t) i].tipus == tipus) v.push_back (i);   // 0.36: sense la pista d'Acords
    return v;
}

juce::Rectangle<int> TaulaMescles::rectTira (int i) const
{
    const auto ordre = ordreTires();
    for (int lloc = 0; lloc < (int) ordre.size(); ++lloc)
        if (ordre[(size_t) lloc] == i) return rectLloc (lloc);
    return {};
}

void TaulaMescles::canvia (const juce::String& evolucio, const std::function<void (mibase::Projecte&)>& f)
{
    comencaCanvi();
    restaura();
    f (estat.projecte);
    acabaCanvi (evolucio);
}

void TaulaMescles::menuSortida (int pista)
{
    const auto& p = estat.projecte;
    const auto& t = p.pistes[(size_t) pista];
    juce::PopupMenu m;
    EstatEstudi::afegeixMenuSortida (m, p, t, estat.nomsSortides);   // 0.36: MASTER L+R, FX ▸, Grups ▸ (1.17: i Targeta ▸)
    m.addSeparator();
    m.addItem (2, "Bus de grup nou…"_ca);
    juce::Component::SafePointer<TaulaMescles> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, pista] (int r)
    {
        if (jo == nullptr || r == 0 || pista >= jo->estat.numPistes()) return;
        if (r == 2) { if (jo->onBusNou) jo->onBusNou (false, pista, true); return; }
        const auto nom = dibuix::utf8 (jo->estat.projecte.pistes[(size_t) pista].nom);
        auto prova = jo->estat.projecte;
        const auto text = EstatEstudi::aplicaSortida (prova, pista, r);   // 1.17: també la targeta
        if (text.isEmpty()) return;
        jo->canvia ("«"_ca + nom + "»: "_ca + text, [&] (mibase::Projecte& q) { EstatEstudi::aplicaSortida (q, pista, r); });
    });
}

void TaulaMescles::menuEntrada (int pista)
{
    const auto& t = estat.projecte.pistes[(size_t) pista];
    if (t.tipus != "audio") return;
    auto m = EstatEstudi::menuEntrades (estat.nomsEntrades, t, 1000);
    juce::Component::SafePointer<TaulaMescles> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, pista] (int r)
    {
        if (jo == nullptr || r <= 0 || pista >= jo->estat.numPistes()) return;
        const auto nom = dibuix::utf8 (jo->estat.projecte.pistes[(size_t) pista].nom);
        jo->canvia ("«"_ca + nom + "»: entrada canviada"_ca, [&] (mibase::Projecte& q) { EstatEstudi::aplicaEntrada (q.pistes[(size_t) pista], r, 1000); });
    });
}

void TaulaMescles::menuEnviament (int pista, int k, bool nou)
{
    const auto& p = estat.projecte;
    const auto& t = p.pistes[(size_t) pista];
    juce::PopupMenu m, destins;
    auto& on = nou ? m : destins;
    if (nou) m.addSectionHeader ("Envia una còpia a"_ca);
    bool algun = false;
    for (const char* tipus : { "fx" })   // 0.34: només als retorns d'efectes (als grups s'hi va amb la sortida, no amb enviaments)
    {
        bool primer = true;
        for (int i : ordreTires())
            if (p.pistes[(size_t) i].tipus == tipus && ed::potConnectar (p, t.id, p.pistes[(size_t) i].id))
            {
                if (primer && algun) on.addSeparator();
                primer = false;
                on.addItem (100 + i, dibuix::utf8 (p.pistes[(size_t) i].nom), true, ! nou && t.enviaments[(size_t) k].desti == p.pistes[(size_t) i].id);
                algun = true;
            }
    }
    if (nou)
    {
        if (algun) m.addSeparator();
        m.addItem (5, "Retorn FX nou…"_ca);
    }
    if (! nou)
    {
        const auto& e = t.enviaments[(size_t) k];
        m.addItem (1, "Encès"_ca, true, e.actiu);
        m.addItem (2, "Silenciat", true, e.mut);
        m.addSeparator();
        m.addItem (10, "Pre-fader (no segueix el fader)", true, e.mode == 0);
        m.addItem (11, "Post-fader (segueix el fader)", true, e.mode == 1);
        m.addItem (12, "Post-pan (segueix el fader i el panorama)", true, e.mode == 2);
        m.addSeparator();
        m.addSubMenu ("Canvia la destinació"_ca, destins);
        m.addItem (3, "Ves al bus");
        m.addSeparator();
        m.addItem (4, "Treu l'enviament");
    }
    juce::Component::SafePointer<TaulaMescles> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, pista, k, nou] (int r)
    {
        if (jo == nullptr || r == 0 || pista >= jo->estat.numPistes()) return;
        auto& est = jo->estat;
        const auto& tt = est.projecte.pistes[(size_t) pista];
        if (! nou && k >= (int) tt.enviaments.size()) return;
        const auto nom = dibuix::utf8 (tt.nom);
        if (r == 5) { if (jo->onBusNou) jo->onBusNou (true, pista, false); return; }
        if (r == 3)
        {
            const int d = ed::pistaPerId (est.projecte, tt.enviaments[(size_t) k].desti);
            if (d < 0) return;
            est.capTriat();
            est.pistaTriada = d;
            jo->mostraTira (d);
            est.avisa();
            return;
        }
        if (r >= 100 && r - 100 < est.numPistes())
        {
            const auto desti = est.projecte.pistes[(size_t) (r - 100)];
            jo->canvia ("«"_ca + nom + "» envia a «"_ca + dibuix::utf8 (desti.nom) + "»"_ca, [&] (mibase::Projecte& q)
            {
                if (nou) ed::afegeixEnviament (q, pista, desti.id);
                else ed::destiEnviament (q, pista, k, desti.id);
            });
            return;
        }
        if (nou) return;
        jo->canvia (r == 4 ? "«"_ca + nom + "»: enviament tret"_ca : juce::String(), [&] (mibase::Projecte& q)
        {
            auto& e = q.pistes[(size_t) pista].enviaments[(size_t) k];
            if (r == 1) e.actiu = ! e.actiu;
            else if (r == 2) e.mut = ! e.mut;
            else if (r >= 10 && r <= 12) e.mode = r - 10;
            else if (r == 4) ed::treuEnviament (q, pista, k);
        });
    });
}

void TaulaMescles::menuBus (int pista)
{
    juce::PopupMenu m;
    m.addItem (1, "Canvia el nom…"_ca);
    m.addSeparator();
    m.addItem (2, "Esborra el bus");
    juce::Component::SafePointer<TaulaMescles> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, pista] (int r)
    {
        if (jo == nullptr || r == 0 || pista >= jo->estat.numPistes()) return;
        if (r == 1) { if (jo->onCanviaNom) jo->onCanviaNom (pista); return; }
        const auto nom = dibuix::utf8 (jo->estat.projecte.pistes[(size_t) pista].nom);
        jo->estat.capTriat();
        jo->estat.pistaTriada = -1;
        jo->canvia ("Bus esborrat: «"_ca + nom + "» (el que hi anava torna a la sortida)"_ca, [&] (mibase::Projecte& q) { ed::esborraPista (q, pista); });
    });
}

void TaulaMescles::mostraTira (int i)
{
    const auto r = rectTira (i);
    const int visible = rectMaster().getX() - 6;
    if (r.getX() < 0) despl += r.getX();
    else if (r.getRight() > visible) despl += r.getRight() - visible;
    despl = juce::jmax (0, despl);
    repaint();
}

bool TaulaMescles::troba (juce::Point<int> p, int& quina, Zona& zona, int& tecla) const
{
    tecla = -1;
    zona = Zona::Res;
    juce::Rectangle<int> r;
    if (rectMaster().contains (p)) { quina = -1; r = rectMaster(); }
    else
    {
        if (p.x >= rectMaster().getX() - 6) return false;
        if (rectNou().contains (p))
        {
            // 0.33: els botons de bus nou.
            for (int k = 0; k < 2; ++k)
                if (juce::Rectangle<int> (rectNou().getX() + 6, 14 + k * 30, rectNou().getWidth() - 12, 24).contains (p))
                {
                    quina = -1; zona = Zona::BusNou; tecla = k;
                    return true;
                }
            return false;
        }
        const auto ordre = ordreTires();
        const int lloc = (p.x + despl) / ampleTira;
        if (p.x + despl < 0 || lloc >= (int) ordre.size()) return false;
        quina = ordre[(size_t) lloc];
        r = rectLloc (lloc);
    }
    const auto ge = geo (r, quina < 0);
    if (quina >= 0)
        for (int k = 0; k < 3; ++k)
            if (ge.tecles[(size_t) k].contains (p))
            {
                if (k == 2 && mibase::esBus (estat.projecte.pistes[(size_t) quina])) return true;   // un bus no grava
                zona = Zona::Tecla; tecla = k;
                return true;
            }
    if (quina >= 0 && ge.pan.contains (p)) zona = Zona::Pan;
    else if (ge.fader.contains (p)) zona = Zona::Fader;
    else
    {
        for (int k = 0; k < numInserts; ++k) if (ge.inserts[(size_t) k].contains (p)) { zona = Zona::Insert; tecla = k; }
        if (quina >= 0)
        {
            for (int k = 0; k < numEnvia; ++k) if (ge.envia[(size_t) k].contains (p)) { zona = Zona::Envia; tecla = k; }
            if (ge.sortida.contains (p)) zona = Zona::Sortida;
            if (ge.entrada.contains (p)) zona = Zona::Entrada;
            if (ge.nom.contains (p)) zona = Zona::Nom;
        }
    }
    return true;
}

void TaulaMescles::mouseDown (const juce::MouseEvent& e)
{
    int i = -1, k = -1;
    Zona z;
    arrossega = Zona::Res;
    if (! troba (e.getPosition(), i, z, k)) return;
    tira = i;
    if (i >= 0)
    {
        if (estat.pistaTriada != i) estat.capTriat();
        estat.pistaTriada = i;
    }

    if (z == Zona::Tecla)
    {
        comencaCanvi();
        restaura();
        auto& t = estat.projecte.pistes[(size_t) i];
        if (k == 0) { const auto m = commutaMut (estat.projecte, i); if (m.isNotEmpty()) estat.info = m; }
        else if (k == 1) t.solo = ! t.solo;
        else ed::triaGravacio (estat.projecte, i);
        acabaCanvi();
        return;
    }
    if (z == Zona::Insert)
    {
        const auto ge = geo (i < 0 ? rectMaster() : rectTira (i), i < 0);
        auto r = ge.inserts[(size_t) k];
        const auto* v = inserts::llista (estat, i);
        if (v != nullptr && k == numInserts - 1 && (int) v->size() > numInserts)
        {
            estat.info = "Aquesta pista té més efectes: els veuràs tots a la columna esquerra (pestanya Taula de treball)."_ca;
            estat.avisa();
            return;
        }
        inserts::clic (estat, plugins, i, k, r, e.getPosition(), e.mods.isPopupMenu(), this);
        estat.info = inserts::ajuda();
        estat.avisa();
        return;
    }
    if (z == Zona::BusNou)
    {
        if (onBusNou) onBusNou (k == 1, -1, false);
        return;
    }
    if (z == Zona::Sortida)
    {
        estat.avisa();
        menuSortida (i);
        return;
    }
    if (z == Zona::Entrada)
    {
        estat.avisa();
        menuEntrada (i);
        return;
    }
    if (z == Zona::Nom)
    {
        estat.avisa();
        if (e.mods.isPopupMenu() && mibase::esBus (estat.projecte.pistes[(size_t) i])) menuBus (i);
        return;
    }
    if (z == Zona::Envia)
    {
        const auto& v = estat.projecte.pistes[(size_t) i].enviaments;
        estat.info = "Enviament: arrossega amunt i avall = nivell (Maj: més fi; doble clic: 0 dB) · llumeta = encén/apaga · botó dret = mode, destinació, treure"_ca;
        estat.avisa();
        if (k >= (int) v.size()) { menuEnviament (i, (int) v.size(), true); return; }
        if (e.mods.isPopupMenu()) { menuEnviament (i, k, false); return; }
        const auto zona = geo (rectTira (i), false).envia[(size_t) k];
        if (e.x < zona.getX() + 15)
        {
            canvia ({}, [&] (mibase::Projecte& q) { auto& x = q.pistes[(size_t) i].enviaments[(size_t) k]; x.actiu = ! x.actiu; });
            return;
        }
        arrossega = z;
        enviaK = k;
        valor0 = EstatEstudi::posFader (v[(size_t) k].nivellDb);
        ultimaY = e.position.y;
        comencaCanvi();
        return;
    }
    if (z == Zona::Pan || z == Zona::Fader)
    {
        arrossega = z;
        if (z == Zona::Pan) valor0 = (float) estat.projecte.pistes[(size_t) i].pan;
        else valor0 = EstatEstudi::posFader (i < 0 ? estat.projecte.masterDb : estat.projecte.pistes[(size_t) i].faderDb);
        ultimaY = e.position.y;
        comencaCanvi();
    }
    estat.avisa();
}

void TaulaMescles::mouseDrag (const juce::MouseEvent& e)
{
    if (arrossega == Zona::Res) return;
    restaura();
    const bool fi = e.mods.isShiftDown();
    const float dy = e.position.y - ultimaY;
    ultimaY = e.position.y;
    if (arrossega == Zona::Pan && tira >= 0)
    {
        auto& t = estat.projecte.pistes[(size_t) tira];
        valor0 = juce::jlimit (-1.0f, 1.0f, valor0 - dy / (fi ? 1500.0f : 150.0f));
        t.pan = std::abs (valor0) < 0.005f ? 0.0 : (double) valor0;
        estat.info = "Panorama de «"_ca + dibuix::utf8 (t.nom) + "»: "_ca + EstatEstudi::textPan (t.pan);
    }
    else if (arrossega == Zona::Envia && tira >= 0)
    {
        auto& t = estat.projecte.pistes[(size_t) tira];
        if (enviaK < 0 || enviaK >= (int) t.enviaments.size()) return;
        valor0 = juce::jlimit (0.0f, 1.0f, valor0 - dy / (fi ? 1500.0f : 150.0f));
        auto& x = t.enviaments[(size_t) enviaK];
        x.nivellDb = EstatEstudi::dbFader (valor0);
        const int d = ed::pistaPerId (estat.projecte, x.desti);
        estat.info = "Enviament de «"_ca + dibuix::utf8 (t.nom) + "» a «"_ca + (d >= 0 ? dibuix::utf8 (estat.projecte.pistes[(size_t) d].nom) : juce::String ("?"))
                     + "»: "_ca + EstatEstudi::textDb (x.nivellDb);
    }
    else if (arrossega == Zona::Fader)
    {
        const auto r = tira < 0 ? rectMaster() : rectTira (tira);
        const auto carril = dibuixEstudi::carrilVertical (geo (r, tira < 0).fader.toFloat());
        valor0 = juce::jlimit (0.0f, 1.0f, valor0 - dy / carril.getHeight() * (fi ? 0.1f : 1.0f));
        const double db = EstatEstudi::dbFader (valor0);
        if (tira < 0)
        {
            estat.projecte.masterDb = db;
            estat.info = "Volum de la sortida: "_ca + EstatEstudi::textDb (db);
        }
        else
        {
            auto& t = estat.projecte.pistes[(size_t) tira];
            t.faderDb = db;
            estat.info = "Volum de «"_ca + dibuix::utf8 (t.nom) + "»: "_ca + EstatEstudi::textDb (db) + "  (Maj: més fi; doble clic: 0 dB)";
        }
    }
    estat.avisa();
}

void TaulaMescles::mouseUp (const juce::MouseEvent&)
{
    if (arrossega != Zona::Res) acabaCanvi();
    arrossega = Zona::Res;
}

void TaulaMescles::mouseDoubleClick (const juce::MouseEvent& e)
{
    int i = -1, k = -1;
    Zona z;
    if (! troba (e.getPosition(), i, z, k)) return;
    if (z == Zona::Nom && i >= 0) { if (onCanviaNom) onCanviaNom (i); return; }
    if (z == Zona::Envia && i >= 0 && k < (int) estat.projecte.pistes[(size_t) i].enviaments.size())
    {
        canvia ({}, [&] (mibase::Projecte& q) { q.pistes[(size_t) i].enviaments[(size_t) k].nivellDb = 0.0; });
        return;
    }
    if (z != Zona::Pan && z != Zona::Fader) return;
    comencaCanvi();
    restaura();
    if (i < 0) estat.projecte.masterDb = 0.0;
    else if (z == Zona::Pan) estat.projecte.pistes[(size_t) i].pan = 0.0;
    else estat.projecte.pistes[(size_t) i].faderDb = 0.0;
    acabaCanvi();
}

void TaulaMescles::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
    const int maxim = juce::jmax (0, estat.numPistes() * ampleTira + ampleNou - (rectMaster().getX() - 6));
    despl = juce::jlimit (0, maxim, despl - juce::roundToInt (d * 200.0f));
    repaint();
}

//==============================================================================
// PanellPista
//==============================================================================
PanellPista::PanellPista (EstatEstudi& e) : SeccioEstudi (e)
{
    addChildComponent (btDuplica);
    addChildComponent (btTreu);
    btDuplica.onClick = [this] { if (onDuplica) onDuplica(); };
    btTreu.onClick = [this] { if (onTreu) onTreu(); };
    addChildComponent (btElastic);   // 0.86
    btElastic.setTooltip ("Elastic Audio del clip: algorisme, marcadors als cops, quantitzar i tornar a l'original"_ca);
    btElastic.onClick = [this] { if (onElastic) onElastic (btElastic); };
    addChildComponent (btAcords);   // 0.87
    btAcords.setTooltip ("Escolta el clip i posa'n els acords a la pista d'Acords (els dubtosos surten amb un «?»). També pots arrossegar el clip a la pista d'Acords."_ca);
    btAcords.onClick = [this] { if (onAcords) onAcords(); };
    addChildComponent (btRitme);   // 1.140
    btRitme.setTooltip ("Una guitarra gravada amb el clic: en treu el rasgueig o l'arpegi i l'obre a l'editor per retocar-lo i desar-lo. Si has marcat un tros amb el requadre, només escolta aquell tros."_ca);
    btRitme.onClick = [this] { if (onAprenRitme) onAprenRitme(); };
    // 0.87: notes de la pista triada
    addAndMakeVisible (notes);
    notes.setMultiLine (true, true);
    notes.setReturnKeyStartsNewLine (true);
    notes.setScrollbarsShown (true);
    notes.setFont (dibuix::lletra (13.0f));
    notes.setTextToShowWhenEmpty ("Notes de la pista (què falta, quin so, idees…)"_ca, tema::suau);
    notes.setColour (juce::TextEditor::backgroundColourId, tema::superficie);
    notes.setColour (juce::TextEditor::outlineColourId, tema::linia);
    notes.setColour (juce::TextEditor::focusedOutlineColourId, tema::accent);
    notes.setColour (juce::TextEditor::textColourId, tema::text);
    notes.onFocusLost = [this] { desaNotes(); };
    notes.onEscapeKey = [this] { desaNotes(); unfocusAllComponents(); };
    addChildComponent (modesTeclat);   // 0.92
    modesTeclat.setTooltip ("Com toca el teclat MIDI aquesta pista. Visual: tal qual (al Piano Roll es ressalta l'escala). Assistit: una tecla fora de l'escala toca la més propera. Bloquejat: les tecles fora de l'escala no sonen."_ca);
    modesTeclat.onCanvi = [this] (int i)
    {
        auto* t = estat.pista (estat.pistaTriada);
        if (t == nullptr) return;
        comencaCanvi();
        restaura();
        if (auto* q = estat.pista (estat.pistaTriada)) { q->modeEscala = i; q->escalaTeclat = true; }
        acabaCanvi();
    };
    addAndMakeVisible (btEstructura);
    btEstructura.setTooltip ("Quina estructura sona en fer play: la línia de temps tal com és (lineal) o una de la taula d'estructura"_ca);
    btEstructura.onClick = [this]
    {
        const auto& p = estat.projecte;
        juce::PopupMenu m;
        m.addItem (1, "Lineal (la línia de temps tal com és)"_ca, true, p.estructuraActiva.empty());
        for (int i = 0; i < (int) p.estructures.size(); ++i)
            m.addItem (10 + i, juce::String (i + 1) + " · " + dibuix::utf8 (p.estructures[(size_t) i].nom)
                                   + " (" + juce::String ((int) p.estructures[(size_t) i].peces.size()) + " peces)",
                       true, p.estructures[(size_t) i].id == p.estructuraActiva);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btEstructura), [this] (int r)
        {
            if (r <= 0) return;
            comencaCanvi();
            restaura();
            auto& pp = estat.projecte;
            pp.estructuraActiva = r == 1 ? std::string() : pp.estructures[(size_t) (r - 10)].id;
            acabaCanvi();
        });
    };
}

bool PanellPista::ambTeclat() const
{
    const auto* t = estat.pista (estat.pistaTriada);
    return t != nullptr && mibase::esMidi (*t) && ! mibase::esKit (*t);
}

void PanellPista::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const bool hiHaClips = ! estat.triats.empty() || estat.rang.actiu;
    btDuplica.setVisible (hiHaClips);
    btTreu.setVisible (hiHaClips);
    {
        const auto* c = estat.clipUnicTriat();   // 0.86: només per a un clip d'àudio
        btElastic.setVisible (c != nullptr && ! c->midi && ! c->esAcord() && ! c->presa.empty());
        btAcords.setVisible (btElastic.isVisible());
        btRitme.setVisible (btElastic.isVisible());
    }
    {
        // 0.87: si ha canviat la pista triada, es desen les notes de l'anterior i es mostren les de la nova
        const auto* t = estat.pista (estat.pistaTriada);
        const std::string id = t != nullptr ? t->id : std::string();
        if (id != idNotes)
        {
            desaNotes();
            idNotes = id;
            notes.setText (t != nullptr ? juce::String::fromUTF8 (t->notes.c_str()) : juce::String(), juce::dontSendNotification);
        }
        else if (t != nullptr && ! notes.hasKeyboardFocus (true) && notes.getText().toStdString() != t->notes)
            notes.setText (juce::String::fromUTF8 (t->notes.c_str()), juce::dontSendNotification);   // desfer / refer
        notes.setVisible (t != nullptr);
        modesTeclat.setVisible (ambTeclat());
        if (t != nullptr && ambTeclat())
            modesTeclat.setTriat (t->escalaTeclat ? (int) mibase::modeEscalaDe (estat.projecte, *t) : 0);
        resized();
    }
    {
        const auto* e = ed::estructura (estat.projecte, estat.projecte.estructuraActiva);
        btEstructura.setButtonText (e == nullptr ? "Estructura: lineal"_ca : "Estructura: "_ca + dibuix::utf8 (e->nom));
    }
    repaint();
}

void PanellPista::resized()
{
    auto botons = getLocalBounds().reduced (18, 16).withTrimmedTop (230).withHeight (36);
    btDuplica.setBounds (botons.removeFromLeft (botons.getWidth() / 2 - 5));
    botons.removeFromLeft (10);
    btTreu.setBounds (botons);
    {
        auto fila = getLocalBounds().reduced (18, 16).withTrimmedTop (274).withHeight (32);   // 0.86 / 0.87
        btElastic.setBounds (fila.removeFromLeft (fila.getWidth() / 2 - 5));
        fila.removeFromLeft (10);
        btAcords.setBounds (fila);
        btRitme.setBounds (getLocalBounds().reduced (18, 16).withTrimmedTop (314).withHeight (32));   // 1.140
    }
    // 0.87: la pista triada: títol i 4 línies d'informació, i a sota les notes (0.92: targetes separades i el teclat)
    yPista = 16 + (btElastic.isVisible() ? 352 : 280) + 18;
    {
        int notesY = yPista + 30 + 4 * 22 + 6;
        if (const auto* tp = estat.pista (estat.pistaTriada); tp != nullptr && mibase::esMidi (*tp) && tp->segueixAcords) notesY += 22;   // 0.92.1: la línia «Acords»
        if (ambTeclat())
        {
            modesTeclat.setBounds (18 + 74, notesY, getWidth() - 36 - 74, 28);
            notesY += 36;
        }
        const int baix = getHeight() - 16 - 34 - 10;
        notes.setBounds (18, notesY, getWidth() - 36, juce::jlimit (40, 160, baix - notesY));
        fiPista = notes.getBottom() + 12;
    }
    btEstructura.setBounds (getLocalBounds().reduced (18, 16).removeFromBottom (34));
}

void PanellPista::paint (juce::Graphics& g)
{
    g.fillAll (tema::lateral);
    g.setColour (tema::linia);
    g.fillRect (0, 0, 1, getHeight());

    auto r = getLocalBounds().reduced (18, 16);
    auto* c = estat.clipUnicTriat();
    const auto& p = estat.projecte;

    // 0.92: dues targetes ben separades, cadascuna amb el seu títol: el clip triat i la pista triada
    auto targeta = [&] (int y0, int y1, const juce::String& titol, juce::Colour color)
    {
        auto b = juce::Rectangle<int> (8, y0, getWidth() - 16, y1 - y0).toFloat();
        g.setColour (tema::superficie.withAlpha (0.55f));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (tema::linia);
        g.drawRoundedRectangle (b, 8.0f, 1.0f);
        auto cap = b.removeFromTop (28.0f);
        g.setColour (color);
        g.fillRoundedRectangle (cap.getX() + 10.0f, cap.getCentreY() - 7.0f, 4.0f, 14.0f, 2.0f);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (13.5f, true));
        g.drawText (titol.toUpperCase(), cap.withTrimmedLeft (22.0f), juce::Justification::centredLeft);
    };
    targeta (8, yPista - 10, c != nullptr ? "Clip triat"_ca : "Clips", tema::accent);
    if (estat.pista (estat.pistaTriada) != nullptr) targeta (yPista - 2, fiPista, "Pista triada"_ca, vintage::ledVerd);
    r.removeFromTop (26);
    auto info = r.withHeight (204);
    if (c != nullptr)
    {
        const auto* s = ed::presa (p, c->presa);
        auto linia = [&] (const juce::String& etiqueta, const juce::String& valor)
        {
            auto fila = info.removeFromTop (24);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.0f));
            g.drawText (etiqueta, fila.removeFromLeft (74), juce::Justification::centredLeft);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.5f));
            g.drawText (valor, fila, juce::Justification::centredLeft, true);
        };
        if (c->midi)
        {
            int toMin = 127, toMax = 0;
            for (auto& n : c->notes) { toMin = juce::jmin (toMin, n.to); toMax = juce::jmax (toMax, n.to); }
            linia ("Clip", "MIDI");
            linia ("Notes", juce::String ((int) c->notes.size()) + (c->notes.empty() ? juce::String()
                       : "  (" + juce::String::fromUTF8 (midi::nomNota (toMin).c_str()) + " a " + juce::String::fromUTF8 (midi::nomNota (toMax).c_str()) + ")"));
            linia ("Comença"_ca, posicio (p, c->iniciVisible(), true));
            linia ("Llargada", juce::String (c->longitud() / ed::segonsPerCompas (p), 2).replaceCharacter ('.', ',') + " compassos");
            linia ("Estat", c->mut ? "silenciat" : "sona");
            linia ("Edita", "doble clic: Piano Roll (P)");
        }
        else
        {
        linia ("Presa", s ? dibuix::utf8 (s->nom) : juce::String ("finestra buida"));
        linia ("Fitxer", s ? dibuix::utf8 (s->fitxer).fromLastOccurrenceOf ("/", false, false) : juce::String ("-"));
        linia ("Comença"_ca, posicio (p, c->iniciVisible(), true));
        linia ("Llargada", juce::String (c->longitud(), 2).replaceCharacter ('.', ',') + " s");
        linia ("Fades", ms (c->fadeIn) + " / " + ms (c->fadeOut));
        linia ("Volum", EstatEstudi::textDb (c->guanyDb) + (c->mut ? " · silenciat"_ca : ""));
        linia ("Bandera", s && ed::banderaVisible (p, *c) ? posicio (p, ed::puntSnap (p, *c), true)
                                                          : (s && s->primer >= 0 ? juce::String ("fora del clip") : juce::String ("no en té"_ca)));
        if (s != nullptr)   // 0.86
        {
            namespace el = mibase::elastic;
            const double f0 = el::aFont (*c, c->inici), f1 = el::aFont (*c, c->fi);
            const int n = (int) el::marcadors (*c).size();
            linia ("Elastic", ! el::actiu (*c) ? juce::String ("original")
                              : juce::String (juce::roundToInt (f1 > f0 ? c->longitud() / (f1 - f0) * 100.0 : 100.0)) + " %"
                                + (n > 0 ? " · "_ca + juce::String (n) + (n == 1 ? " marcador" : " marcadors") : juce::String())
                                + " · "_ca + juce::String::fromUTF8 (el::nomMode (c->elastic)));
        }
        }
    }
    else
    {
        g.setColour (estat.triats.size() > 1 || estat.rang.actiu ? tema::textMig : tema::suau);
        g.setFont (dibuix::lletra (12.5f));
        g.drawFittedText (estat.rang.actiu ? "Tros triat: "_ca + posicio (p, estat.rang.t0) + " a " + posicio (p, estat.rang.t1) + ", "
                                             + juce::String (estat.rang.pistaFins - estat.rang.pistaDe + 1) + " pistes.\nCtrl+C copia només aquest tros."_ca
                          : estat.triats.size() > 1 ? juce::String (estat.triats.size()) + " clips triats"
                                                       : "Clica un clip (amb la fletxa) per veure'n les dades."_ca,
                          info.removeFromTop (60), juce::Justification::topLeft, 3);
    }

    // 0.87: la pista triada (sense haver d'obrir la taula de mescles)
    if (const auto* t = estat.pista (estat.pistaTriada))
    {
        auto zona = juce::Rectangle<int> (18, yPista + 30, getWidth() - 36, 4 * 22 + 40);
        auto fila = [&] (const juce::String& etiqueta, const juce::String& valor)
        {
            auto f = zona.removeFromTop (22);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.0f));
            g.drawText (etiqueta, f.removeFromLeft (74), juce::Justification::centredLeft);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.5f));
            g.drawText (valor, f, juce::Justification::centredLeft, true);
        };
        auto nomPista = [&] (const std::string& id) -> juce::String
        {
            for (auto& x : p.pistes) if (x.id == id) return dibuix::utf8 (x.nom);
            return "?";
        };
        const juce::String tipus = mibase::esAcords (*t) ? "acords"_ca : mibase::esBus (*t) ? (t->tipus == "fx" ? "retorn d'efectes"_ca : "grup"_ca)
                                 : mibase::esKit (*t) ? "bateria (MIDI)"_ca : mibase::esMidi (*t) ? "instrument (MIDI)"_ca
                                 : (t->canals == 2 ? "àudio estèreo"_ca : "àudio mono"_ca);
        fila ("Pista", dibuix::utf8 (t->nom) + "  · "_ca + tipus);
        if (! mibase::esAcords (*t))
        {
            const juce::String entrada = mibase::esBus (*t) ? juce::String ("busos i enviaments")
                                       : mibase::esMidi (*t) ? (t->entradaMidiNom.empty() ? juce::String ("teclat de la pista triada") : dibuix::utf8 (t->entradaMidiNom))
                                       : juce::String (t->entrada + 1) + (t->canals == 2 ? "-" + juce::String (t->entrada + 2) : juce::String());
            fila ("E / S", entrada + "  >  "_ca + (! t->sortida.empty() ? nomPista (t->sortida) : t->sortidaTargeta >= 0 ? EstatEstudi::textTargeta (*t) : juce::String ("Màster"_ca)));
            juce::StringArray efectes;
            for (auto& x : t->inserts) efectes.add (dibuix::utf8 (x.nom) + (x.actiu ? "" : " (apagat)"));
            fila ("Efectes", efectes.isEmpty() ? juce::String ("cap") : efectes.joinIntoString (", "));
            juce::StringArray env;
            for (auto& x : t->enviaments) env.add (nomPista (x.desti) + " " + EstatEstudi::textDb (x.nivellDb));
            fila ("Enviaments", env.isEmpty() ? juce::String ("cap") : env.joinIntoString (", "));
        }
        if (mibase::esMidi (*t) && t->segueixAcords)   // 0.92.1: si toca sola els acords o no, i per què
        {
            bool hiHaAcords = false;
            for (auto& x : p.pistes) if (mibase::esAcords (x)) for (auto& k : x.clips) hiHaAcords |= k.esAcord() && ! k.mut;
            const auto ra = mibase::resumAcordsClips (*t);   // 0.94: per clips
            juce::String txt;
            if (ra.clips == 0) txt = hiHaAcords ? "toca sola els de la pista d'Acords"_ca : "no hi ha acords a la pista d'Acords"_ca;
            else
            {
                juce::StringArray parts;
                auto compte = [] (int n, const char* u, const char* m) { return juce::String (n) + " " + juce::String::fromUTF8 (n == 1 ? u : m); };
                if (ra.acords > 0) parts.add (compte (ra.acords, "clip toca els acords", "clips toquen els acords"));
                if (ra.notes > 0) parts.add (compte (ra.notes, "té notes", "tenen notes"));
                if (ra.patrons > 0) parts.add (compte (ra.patrons, "té patrons", "tenen patrons"));
                if (ra.muts > 0) parts.add (compte (ra.muts, "silenciat", "silenciats"));
                txt = parts.joinIntoString (", ");
                if (ra.acords > 0 && ! hiHaAcords) txt += " (no hi ha acords)"_ca;
            }
            fila ("Acords", txt);
        }
        if (ambTeclat())
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.0f));
            g.drawText ("Teclat", juce::Rectangle<int> (18, modesTeclat.getY(), 74, modesTeclat.getHeight()), juce::Justification::centredLeft);
        }
        r = r.withTop (fiPista + 14);
    }
    else r.removeFromTop (btElastic.isVisible() ? 362 : 290);
    if (r.getHeight() < 80) return;
    dibuix::pintaEtiquetaSeccio (g, "Eines", r.removeFromTop (20));
    const char* linies[] = {
        "Fletxa (1): tria i mou. Arrossega en un lloc buit per fer un requadre. Cantonades: retallar i fades; punt del mig: volum.",
        "Llapis (2): clica i arrossega per fer una finestra; sense arrossegar, d'un compàs.",
        "Goma (3) · Tisores (4) · Cola (5): clica un clip i arrossega fins al del costat · Silenci (6).",
        "Elastic Audio (7): vores = estirar sense canviar el to. A l'ona: clic = marcador, arrossegar = moure el temps. Doble clic o Alt+clic al marcador: el treu.",
        "M: silencia el triat. Ctrl+C / Ctrl+X / Ctrl+V: copia, retalla i enganxa al capçal. Insert: enganxar inserint o trepitjant.",
        "Z: tot el projecte a la pantalla · Maj+Z: el que hi ha triat. Q / W / E: graella Compàs / Temps / Lliure.",
        "Botó dret en un lloc buit: fletxa. El capçal es mou clicant la regla.",
        "Roda: amunt i avall · Maj: de costat · Ctrl: zoom · Alt: alçada.",
    };
    g.setFont (dibuix::lletra (12.0f));
    for (auto* l : linies)
    {
        if (r.getHeight() < 46) break;
        g.setColour (tema::suau);
        g.drawFittedText (juce::String::fromUTF8 (l), r.removeFromTop (46), juce::Justification::topLeft, 3, 0.9f);
    }
}

//==============================================================================
// 0.86: Elastic Audio (eina 7)
//==============================================================================
namespace
{
    /** «112 % (més lent)»: la durada d'un tros comparada amb l'original. */
    juce::String textRitme (double ratio)
    {
        const int pc = juce::roundToInt (ratio * 100.0);
        return juce::String (pc) + " %" + (pc > 100 ? " (més lent)"_ca : pc < 100 ? " (més ràpid)"_ca : " (original)"_ca);
    }

    const juce::Colour colorLent { 0xff6fa8ff }, colorRapid { 0xffff8a2a };
}

VistaPistes::LlocElastic VistaPistes::elasticA (juce::Point<int> p) const
{
    namespace el = mibase::elastic;
    LlocElastic l;
    const int fila = estat.pistaA (p.y);
    if (fila < 0 || fila >= estat.numPistes() || estat.filaCarpeta (fila)) return l;
    const auto& t = estat.projecte.pistes[(size_t) fila];
    if (mibase::esMidi (t) || mibase::esBus (t)) return l;
    const auto pf = p.toFloat();
    for (int i = (int) t.clips.size(); --i >= 0;)
    {
        const auto& c = t.clips[(size_t) i];
        if (c.midi || c.esAcord() || c.presa.empty() || ed::presa (estat.projecte, c.presa) == nullptr) continue;
        const auto r = rectClip (fila, c);
        if (! r.expanded (6.0f, 0.0f).contains (pf)) continue;
        l.pista = fila;
        l.clip = i;
        const float vora = juce::jmin (8.0f, r.getWidth() / 4.0f);
        if (std::abs (pf.x - r.getX()) <= vora) { l.zona = -1; return l; }
        if (std::abs (pf.x - r.getRight()) <= vora) { l.zona = 1; return l; }
        float millor = 7.0f;
        for (int m : el::marcadors (c))
        {
            const float d = std::abs (estat.x (c.pos + c.warp[(size_t) m].desti) - pf.x);
            if (d <= millor) { millor = d; l.zona = 2; l.marcador = m; }
        }
        if (l.zona == 2) return l;
        if (el::marcadors (c).empty() && std::abs ((r.getX() + r.getRight()) / 2.0f - pf.x) <= 7.0f) { l.zona = 3; return l; }
        l.zona = 4;
        return l;
    }
    return l;
}

void VistaPistes::mouseDownElastic (const juce::MouseEvent& e)
{
    namespace el = mibase::elastic;
    elastic0 = elasticA (e.getPosition());
    elasticMogut = false;
    if (elastic0.clip < 0)
    {
        estat.capTriat();
        if (lloc0.pista >= 0) estat.pistaTriada = lloc0.pista;
        estat.avisa();
        return;
    }
    estat.triaClip (elastic0.pista, elastic0.clip);
    estat.pistaTriada = elastic0.pista;
    const auto& c = estat.projecte.pistes[(size_t) elastic0.pista].clips[(size_t) elastic0.clip];
    if (elastic0.zona == 2 && e.mods.isAltDown())   // Alt+clic: treu el marcador
    {
        comencaCanvi();
        restaura();
        el::treuMarcador (estat.projecte.pistes[(size_t) elastic0.pista].clips[(size_t) elastic0.clip], elastic0.marcador);
        acabaCanvi ("Elastic Audio: marcador tret"_ca);
        return;
    }
    comencaCanvi();
    switch (elastic0.zona)
    {
        case -1: case 1:
            mode = Mode::ElasticVora;
            elasticT0 = elastic0.zona < 0 ? c.iniciVisible() : c.fiVisible();
            estat.info = "Elastic Audio: arrossega per estirar o escurçar el clip (el to no canvia)"_ca;
            break;
        case 2:
            mode = Mode::ElasticMarcador;
            elasticT0 = c.pos + c.warp[(size_t) elastic0.marcador].desti;
            break;
        case 3:
            mode = Mode::ElasticMarcador;
            elasticT0 = (c.iniciVisible() + c.fiVisible()) / 2.0;
            estat.info = "Elastic Audio: el marcador del mig reparteix el temps entre les dues meitats"_ca;
            break;
        default:
            mode = Mode::ElasticMarcador;
            elasticT0 = t0;
            break;
    }
    estat.avisa();
}

void VistaPistes::dragElastic (double t)
{
    namespace el = mibase::elastic;
    if (elastic0.pista < 0 || elastic0.clip < 0) return;
    restaura();
    auto& p = estat.projecte;
    auto& c = p.pistes[(size_t) elastic0.pista].clips[(size_t) elastic0.clip];
    const auto* s = ed::presa (p, c.presa);
    if (s == nullptr) return;
    elasticMogut = true;
    const double desti = elasticT0 + (t - t0);
    if (mode == Mode::ElasticVora)
    {
        el::estiraVora (c, s->durada, elastic0.zona > 0, ed::enganxa (p, desti, p.snap));
        const double f0 = el::aFont (c, c.inici), f1 = el::aFont (c, c.fi);
        estat.info = "Elastic Audio: "_ca + juce::String (c.longitud(), 2).replaceCharacter ('.', ',') + " s · "_ca
                   + textRitme (f1 > f0 ? c.longitud() / (f1 - f0) : 1.0);
    }
    else
    {
        int m = elastic0.marcador;
        if (m < 0)
        {
            m = el::afegeixMarcador (c, s->durada, elasticT0);
            if (m < 0) { canviFet = false; estat.avisa(); return; }
        }
        // Els marcadors s'enganxen a la graella (si és «Compàs», als temps: un compàs sencer és massa gros).
        const auto snap = p.snap == mibase::Snap::Compas ? mibase::Snap::Temps : p.snap;
        const double on = el::mouMarcador (c, m, ed::enganxa (p, desti, snap));
        estat.info = "Marcador: "_ca + posicio (p, on, true) + " · abans "_ca + textRitme (el::ratioTros (c.warp, (size_t) m - 1))
                   + " · després "_ca + textRitme (el::ratioTros (c.warp, (size_t) m));
    }
    estat.avisa();
}

void VistaPistes::pintaElastic (juce::Graphics& g, int pista, int indexClip, const mibase::Clip& c, juce::Rectangle<float> r)
{
    namespace el = mibase::elastic;
    const bool eina = estat.eina == Eina::Elastic;
    const bool aquest = sobreElastic.pista == pista && sobreElastic.clip == indexClip;
    const bool triat = estat.clipTriat (pista, indexClip);
    const bool arrossegant = (mode == Mode::ElasticVora || mode == Mode::ElasticMarcador) && elastic0.pista == pista && elastic0.clip == indexClip;

    // Els trossos que van més lents (blau) o més ràpids (taronja).
    if (el::actiu (c))
        for (size_t i = 0; i + 1 < c.warp.size(); ++i)
        {
            const double ratio = el::ratioTros (c.warp, i);
            if (std::abs (ratio - 1.0) < 0.005) continue;
            const double a = juce::jmax (c.warp[i].desti, c.inici), b = juce::jmin (c.warp[i + 1].desti, c.fi);
            if (b <= a) continue;
            const float x0 = estat.x (c.pos + a), x1 = estat.x (c.pos + b);
            const auto col = ratio > 1.0 ? colorLent : colorRapid;
            const float forca = (float) juce::jlimit (0.3, 1.0, std::abs (std::log2 (ratio)) * 2.0);
            g.setColour (col.withAlpha ((eina ? 0.16f : 0.08f) * forca + 0.03f));
            g.fillRect (juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight()));
            if (eina && x1 - x0 > 44.0f && r.getHeight() > 34.0f)
            {
                g.setColour (col.withAlpha (0.95f));
                g.setFont (dibuix::lletra (11.0f, true));
                g.drawText (juce::String (juce::roundToInt (ratio * 100.0)) + " %", juce::Rectangle<float> (x0, r.getBottom() - 16.0f, x1 - x0, 14.0f),
                            juce::Justification::centred, false);
            }
        }

    // Els marcadors (i, amb l'eina, les vores fixes).
    if (el::actiu (c))
        for (size_t i = 0; i < c.warp.size(); ++i)
        {
            const double d = c.warp[i].desti;
            if (d < c.inici - 1.0e-9 || d > c.fi + 1.0e-9) continue;
            const float x = estat.x (c.pos + d);
            if (el::esVora (c, i) || i == 0 || i + 1 == c.warp.size())
            {
                if (! eina || ! (triat || aquest)) continue;
                g.setColour (tema::accent.withAlpha (0.6f));   // vora fixa: un claudàtor petit
                const float dx = std::abs (x - r.getX()) < 2.0f ? 1.0f : -1.0f;
                g.fillRect (juce::Rectangle<float> (x - (dx < 0 ? 2.0f : 0.0f), r.getY() + 2.0f, 2.0f, 10.0f));
                g.fillRect (juce::Rectangle<float> (dx > 0 ? x : x - 6.0f, r.getY() + 2.0f, 6.0f, 2.0f));
                continue;
            }
            const bool destacat = (aquest && sobreElastic.zona == 2 && sobreElastic.marcador == (int) i)
                                  || (arrossegant && mode == Mode::ElasticMarcador && (elastic0.marcador == (int) i || elastic0.marcador < 0));
            g.setColour (tema::accent.withAlpha (eina ? (destacat ? 1.0f : 0.85f) : 0.35f));
            g.fillRect (juce::Rectangle<float> (x - (destacat ? 1.0f : 0.6f), r.getY(), destacat ? 2.0f : 1.2f, r.getHeight()));
            if (eina)
            {
                juce::Path tri;
                tri.addTriangle (x - 5.0f, r.getY(), x + 5.0f, r.getY(), x, r.getY() + 8.0f);
                g.fillPath (tri);
            }
        }

    if (! eina) return;

    // Mode B: el marcador del mig, a punt per arrossegar (encara no hi és).
    if (el::marcadors (c).empty() && (triat || aquest) && ! arrossegant && r.getWidth() > 40.0f)
    {
        const float x = (r.getX() + r.getRight()) / 2.0f;
        const bool sobreMig = aquest && sobreElastic.zona == 3;
        g.setColour (tema::accent.withAlpha (sobreMig ? 0.95f : 0.55f));
        const float guions[] = { 4.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (x, r.getY() + 9.0f, x, r.getBottom()), guions, 2, sobreMig ? 2.0f : 1.2f);
        juce::Path tri;
        tri.addTriangle (x - 5.0f, r.getY(), x + 5.0f, r.getY(), x, r.getY() + 8.0f);
        g.strokePath (tri, juce::PathStrokeType (1.4f));
    }

    // Les vores: es poden estirar (una barra de color, diferent de les manetes de retallar de la fletxa).
    if (aquest && (sobreElastic.zona == -1 || sobreElastic.zona == 1) && ! arrossegant)
    {
        const float x = sobreElastic.zona < 0 ? r.getX() : r.getRight() - 4.0f;
        g.setColour (tema::accent.withAlpha (0.9f));
        g.fillRect (juce::Rectangle<float> (x, r.getY(), 4.0f, r.getHeight()));
    }
    if (arrossegant && mode == Mode::ElasticVora)
    {
        const float x = elastic0.zona < 0 ? r.getX() : r.getRight() - 4.0f;
        g.setColour (tema::accent);
        g.fillRect (juce::Rectangle<float> (x, r.getY(), 4.0f, r.getHeight()));
    }
}

void PanellPista::desaNotes()
{
    // 0.87: les notes de la pista es desen en sortir del quadre (o en canviar de pista), amb Ctrl+Z
    if (idNotes.empty()) return;
    const auto text = notes.getText().toStdString();
    for (int i = 0; i < estat.numPistes(); ++i)
        if (estat.projecte.pistes[(size_t) i].id == idNotes)
        {
            if (estat.projecte.pistes[(size_t) i].notes == text) return;
            comencaCanvi();
            restaura();
            estat.projecte.pistes[(size_t) i].notes = text;
            acabaCanvi ("Notes de la pista «"_ca + dibuix::utf8 (estat.projecte.pistes[(size_t) i].nom) + "»");
            return;
        }
}
