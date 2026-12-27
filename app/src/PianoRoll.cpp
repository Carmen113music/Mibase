#include "DeixaAlExtractor.h"
#include "PianoRoll.h"
#include "MenuAfinacio.h"
#include "ColorsParts.h"
#include "EditorRasgueig.h"
#include "EditorBaix.h"
#include "FinestraPatronsInstrument.h"
#include "PatronsAmagats.h"
#include "FinestraPatronsBateria.h"
#include "DialegText.h"
#include "Guitarres.h"
#include <mibase/Piano.h>
#include <mibase/Bateria.h>

#include <mibase/PresetsPads.h>
#include "EditorAcord.h"

#include <numeric>

using namespace mibase;
namespace ed = mibase::edicio;

namespace
{
    juce::String txt (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    /** «3.2» (compàs que es veu . temps) d'un tick absolut. */
    juce::String posicioTick (const Projecte& p, double tickAbs)
    {
        return dibuix::utf8 (ed::textPosicio (p, midi::segons (p, tickAbs) + 1e-9));
    }

    juce::String nomGraella (int i) { return txt (midi::valorsGraella()[(size_t) juce::jlimit (0, (int) midi::valorsGraella().size() - 1, i)].nom); }

    /** Color d'una nota segons la velocitat: més fosca com més fluixa. */
    juce::Colour colorNota (juce::Colour base, int vel)
    {
        const float f = 0.35f + 0.65f * (float) vel / 127.0f;
        return base.withMultipliedBrightness (0.55f + 0.5f * f).withMultipliedSaturation (0.75f + 0.25f * f);
    }
}

//==============================================================================
void CaixaNumero::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isMouseOverOrDragging() ? tema::accent : tema::linia2);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setFont (dibuix::lletra (11.0f));
    g.setColour (tema::suau);
    g.drawText (text, r.reduced (8.0f, 0.0f), juce::Justification::centredLeft);
    g.setFont (dibuix::mono (14.0f));
    g.setColour (vintage::lcdText);
    g.drawText (juce::String (valor), r.reduced (8.0f, 0.0f), juce::Justification::centredRight);
}

//==============================================================================
PianoRoll::PianoRoll (EstatEstudi& e, int idx)
    : SeccioEstudi (e), index (idx), iniciVista (e.vistaEditors.iniciVista), pxPerTick (e.vistaEditors.pxPerTick)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);

    struct E { dibuix::Icona icona; const char* ajuda; };
    const E llista[] = {
        { dibuix::Icona::Fletxa2, "Fletxa (1): tria, mou i allarga notes; arrossega per un lloc buit per fer un requadre. Doble clic: nota nova (o l'esborra)." },
        { dibuix::Icona::Llapis,  "Llapis (2): dibuixa notes (arrossega cap a la dreta per fer-les més llargues)." },
        { dibuix::Icona::Goma,    "Goma (3): esborra les notes per on passes." },
    };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = eines.add (new Boto ({}, llista[i].icona, Boto::Estil::Tecla));
        b->setLlum (vintage::ledTaronja);
        b->setTooltip (juce::String::fromUTF8 (llista[i].ajuda));
        b->onClick = [this, i] { triaEina ((EinaPR) i); };
        addAndMakeVisible (b);
    }

    btGraella.setTooltip ("Graella i quantització: on s'enganxen les notes. Alt mentre arrossegues: sense graella."_ca);
    btGraella.onClick = [this] { menuGraella(); };
    btDurada.setTooltip ("Durada de les notes noves"_ca);
    btDurada.onClick = [this] { menuDurada(); };
    btQuantitza.setTooltip ("Quantitza les notes triades (o totes, si no n'hi ha cap) a la graella. Tecla Q; Maj+Q també el final."_ca);
    btQuantitza.onClick = [this] { quantitza (false); };
    velNova.setTooltip ("Velocitat de les notes noves (arrossega amunt i avall; doble clic: 100)"_ca);
    btFantasmes.setLlum (vintage::ledBlau);
    btFantasmes.setTooltip ("Notes fantasma: arrossega aquí el nom d'una pista MIDI per veure'n les notes com a referència. "
                            "Clica per triar-les o treure-les."_ca);
    btFantasmes.onClick = [this]
    {
        // 0.12: el cursor passa a ser el fantasma; es clica el clip de la taula de treball (MIDI o àudio).
        estat.triantFantasma = estat.triantFantasma == index ? -1 : index;
        info = estat.triantFantasma >= 0 ? "Clica el clip de la taula de treball que vols veure en fantasma (un altre cop: el treus)"_ca : juce::String();
        estat.avisa();
    };
    btBloqueja.setLlum (vintage::ledGroc);
    btBloqueja.setTooltip ("Bloqueja aquest editor amb el seu clip: si obres un altre clip MIDI, s'obre en un editor nou a sota"_ca);
    btBloqueja.onClick = [this]
    {
        if (index < 0 || index >= (int) estat.editors.size()) return;
        auto& ed = estat.editors[(size_t) index];
        ed.bloquejat = ! ed.bloquejat;
        info = ed.bloquejat ? "Bloquejat: es queda amb aquest clip"_ca : "Desbloquejat: hi obrirà el clip MIDI on facis doble clic"_ca;
        estat.avisa();
    };
    btSolo.setLlum (vintage::ledGroc);
    btSolo.setTooltip ("Solo: només sona la pista d'aquest editor; en apagar-lo, les pistes tornen com estaven (tecla * del teclat numèric)"_ca);
    btSolo.onClick = [this] { if (onSolo) onSolo(); };
    addAndMakeVisible (btSolo);
    btDesenganxa.setTooltip ("Desenganxa el Piano Roll en una finestra a part (per portar-lo a una altra pantalla)"_ca);
    btDesenganxa.onClick = [this] { if (onDesenganxa) onDesenganxa(); };
    btTanca.setTooltip ("Amaga el Piano Roll (doble clic a un clip MIDI el torna a obrir)"_ca);
    btTanca.onClick = [this] { if (onTanca) onTanca(); };

    for (auto* b : std::initializer_list<juce::Component*> { &btGraella, &btQuantitza, &velNova, &btFantasmes,
                                                             &btBloqueja, &btDesenganxa, &btTanca, &pestanyes })
        addAndMakeVisible (b);

    // Chord Pad.
    pestanyes.setTooltip ("L'eina amb què treballes el clip. Totes escriuen notes; el so el fa l'instrument de la pista"_ca);
    pestanyes.onTria = [this] (int i) { triaPestanya (i); };
    btInstrPads.setTooltip ("Instrument de la pista: qui fa el so"_ca);
    btInstrPads.onClick = [this] { if (estat.editorActiu != index) { estat.editorActiu = index; if (onActiu) onActiu(); } if (onMenuInstrument) onMenuInstrument (btInstrPads); };
    btSoPads.setTooltip ("So (preset) de l'instrument de la pista"_ca);
    btSoPads.onClick = [this] { if (estat.editorActiu != index) { estat.editorActiu = index; if (onActiu) onActiu(); } if (onMenuSo) onMenuSo (btSoPads); };
    addChildComponent (btInstrPads);
    addChildComponent (btSoPads);
    btPresetPads.setTooltip ("Preset de pads: els acords de la tonalitat o les seqüències de 50 cançons"_ca);
    btPresetPads.onClick = [this] { menuPresetsPads(); };
    btLlapisPads.setLlum (vintage::ledTaronja);
    btLlapisPads.setTooltip ("Llapis: clica un pad per canviar-ne l'acord (també amb el botó dret)"_ca);
    btLlapisPads.onClick = [this] { btLlapisPads.setToggleState (! btLlapisPads.getToggleState(), juce::dontSendNotification); repaint(); };
    octavaPads.setTooltip ("Octava de la fonamental dels pads (4 = la del do central)");
    octavaPads.onCanvi = [this] (int) { estat.avisa(); };
    voicingPads.setLlum (vintage::ledTaronja);
    voicingPads.setTooltip ("Com es col·loquen les notes de l'acord. Guitarra: la posició de l'acord al mànec"_ca);
    voicingPads.onCanvi = [this] (int) { actualitzaControlsPads(); resized(); repaint(); estat.avisa(); };
    btRasgueig.setTooltip ("Rasgueig: ritme que s'escriu quan arrossegues un pad al Piano Roll (dura el que diu «1 compàs / 1/2 / 1/4»)"_ca);
    btRasgueig.onClick = [this] { if (modeGuitarra()) obreFinestraPatrons(); else menuRasgueig(); };   // 0.53: la finestra de patrons
    // 0.40: eina de patrons de guitarra
    static bool propisLlegits = false;
    if (! propisLlegits) { propisLlegits = true; rasgueigs::carrega(); baixos::carrega(); }   // 1.121: i els baixos
    addChildComponent (btEditaRasgueig);
    btEditaRasgueig.setTooltip ("Editor de rasgueigs: canvia'l pas a pas i desa'l com a teu"_ca);
    btEditaRasgueig.onClick = [this] { obreEditorRasgueig(); };
    addChildComponent (btForma);   // 0.49
    btForma.setTooltip ("Com es toquen els acords: oberts (rasgueig de sempre), powerchords (fonamental i quinta, per tocar amb distorsió) o octaves. Si hi ha un patró triat a la línia de dalt, també li canvia"_ca);
    btForma.onClick = [this] { menuForma(); };
    addChildComponent (btOctava);   // 0.68
    btOctava.setLlum (tema::accent);
    btOctava.setTooltip ("Encès: totes les notes dels patrons de guitarra d'aquest clip sonen una octava més amunt "
                         "(per als plugins de guitarra que fan servir les notes greus per a efectes, com mutes o slides)"_ca);
    btOctava.onClick = [this] { posaOctavaGuitarra (octavaGuitarra > 0 ? 0 : 1); };
    addChildComponent (btSegueix);
    btSegueix.setLlum (juce::Colour (0xffb18cff));
    btSegueix.setTooltip ("Encès: aquest clip toca els acords de la pista d'Acords. Apagat: els que hi posis tu amb els pads (el clip queda ratllat a la taula de treball). Per a tota la pista, el botó Ac."_ca);
    btSegueix.onClick = [this] { commutaSegueix(); };
    // 0.41: un retoc a mà de les notes d'un bloc el deixa bloquejat (ja no es reescriu sol)
    onAbansDeTancar = [this] (const mibase::Projecte& abans)
    {
        auto* c = clip();
        if (c == nullptr || c->blocs.empty()) return;
        const auto r = estat.editors[(size_t) index].clip;
        if (r.pista < 0 || r.pista >= (int) abans.pistes.size() || r.clip < 0 || r.clip >= (int) abans.pistes[(size_t) r.pista].clips.size()) return;
        if (guitarra::marcaEditats (*c, abans.pistes[(size_t) r.pista].clips[(size_t) r.clip]) > 0)
            info = "Has retocat notes d'un patró: queda bloquejat (botó dret al patró per desbloquejar-lo)"_ca;
    };
    selDuradaPads.setLlum (vintage::ledTaronja);
    selDuradaPads.setTooltip ("Durada de l'acord quan l'arrossegues al Piano Roll");
    btMinimPads.setLlum (vintage::ledGroc);
    btMinimPads.setToggleState (true, juce::dontSendNotification);
    btMinimPads.setTooltip ("Moviment mínim: l'acord que deixes es col·loca a prop de l'anterior"_ca);
    btMinimPads.onClick = [this] { btMinimPads.setToggleState (! btMinimPads.getToggleState(), juce::dontSendNotification); };
    for (auto* b : std::initializer_list<juce::Component*> { &btPresetPads, &btLlapisPads, &octavaPads, &voicingPads, &selDuradaPads, &btMinimPads, &btRasgueig })
        addChildComponent (b);
    for (auto* b : { &barraV, &barraH })
    {
        addAndMakeVisible (b);
        b->addListener (this);
        b->setAutoHide (false);
        b->setColour (juce::ScrollBar::thumbColourId, tema::linia2);
    }
    triaEina (EinaPR::Fletxa);
    changeListenerCallback (nullptr);
}

PianoRoll::~PianoRoll()
{
    finestraPatrons.reset();
    finestraRitmes.reset();
    apagaProva();
}

void PianoRoll::setDesenganxat (bool d)
{
    desenganxat = d;
    btDesenganxa.setIcona (d ? dibuix::Icona::Enganxa : dibuix::Icona::Desenganxa);
    btDesenganxa.setTooltip (d ? "Torna a posar el Piano Roll a baix de l'estudi"_ca
                               : "Desenganxa el Piano Roll en una finestra a part (per portar-lo a una altra pantalla)"_ca);
    resized();
}

//==============================================================================
// Geometria
//==============================================================================
// 0.38: al Chord Pad, els pads són a dalt (sota la barra) i la graella a sota; al Piano Roll i al Drumpad, el carril és a baix.
juce::Rectangle<int> PianoRoll::zonaRegla() const
{
    return { ampleTeclat(), alcadaBarra + (modePads() ? altCarrilEf() + 6 : 0), getWidth() - ampleTeclat() - gruix, alcadaRegla };
}
juce::Rectangle<int> PianoRoll::zonaGraella() const
{
    const int y = zonaRegla().getBottom() + (modeGuitarra() ? altPartsEf() + altBlocs : altPartsEf());   // 0.40: la línia dels blocs
    return { ampleTeclat(), y, getWidth() - ampleTeclat() - gruix,
             juce::jmax (20, baix() - (modePads() ? 0 : altCarrilEf() + 6) - y - (modeGuitarra() ? altPatronsEf() : liniaRitmes() ? altPatrons : 0)) };   // 0.41: a sota, la línia dels patrons
}
juce::Rectangle<int> PianoRoll::zonaTeclat() const  { auto g = zonaGraella(); const int x0 = bateria() ? 0 : ampleOctava; return { x0, g.getY(), ampleTeclat() - x0, g.getHeight() }; }
juce::Rectangle<int> PianoRoll::rectOctava (bool amunt) const
{
    auto g = zonaGraella();
    return { 1, g.getY() + (amunt ? 4 : 42), ampleOctava - 2, 34 };
}
juce::Rectangle<int> PianoRoll::zonaVoraCarril() const
{
    if (modePads()) return { 0, alcadaBarra + altCarrilEf(), getWidth(), 6 };
    auto g = zonaGraella();
    return { 0, g.getBottom() + (liniaRitmes() ? altPatrons : 0), getWidth(), 6 };
}
juce::Rectangle<int> PianoRoll::zonaCarril() const
{
    if (modePads()) return { 0, alcadaBarra, getWidth(), altCarrilEf() };   // de banda a banda
    auto v = zonaVoraCarril();
    return { ampleTeclat(), v.getBottom(), getWidth() - ampleTeclat() - gruix, juce::jmax (10, baix() - v.getBottom()) };
}

PianoRoll::Zona PianoRoll::zonaA (juce::Point<int> p) const
{
    if (p.y < alcadaBarra) return Zona::Barra;
    if (zonaVoraCarril().contains (p)) return Zona::VoraCarril;
    if (zonaRegla().contains (p)) return Zona::Regla;
    if (zonaTeclat().contains (p)) return Zona::Teclat;
    if (! bateria() && p.x < ampleOctava && p.y >= zonaGraella().getY() && p.y < zonaGraella().getBottom()) return Zona::Octava;
    if (modeGuitarra() && zonaBlocs().contains (p)) return Zona::Blocs;
    if (rasgueigVisible() && zonaRasgueig().contains (p)) return Zona::Rasgueig;   // 1.134
    if (modeGuitarra() && zonaPatrons().contains (p)) return Zona::Patrons;
    if (liniaRitmes() && zonaPatrons().contains (p)) return Zona::PatronsBat;   // 1.138
    if (modeGuitarra() && zonaVariacions().contains (p)) return Zona::Variacions;
    if (zonaGraella().contains (p)) return Zona::Graella;
    if (modeGuitarra() && zonaLlista().contains (p)) return Zona::Llista;
    if (zonaCarril().contains (p)) return modePads() ? (zonaPads().contains (p) ? Zona::Pads : Zona::Res) : Zona::Carril;
    return Zona::Res;
}

float PianoRoll::xTick (double t) const { return (float) zonaGraella().getX() + (float) ((t - iniciVista) * pxPerTick); }
double PianoRoll::tickX (float x) const { return iniciVista + (double) (x - (float) zonaGraella().getX()) / pxPerTick; }
float PianoRoll::yTo (int to) const
{
    const int f = filaDeTo (to);
    if (f < 0) return -100000.0f;
    return (float) (zonaGraella().getY() + f * altNota - desplY);
}
int PianoRoll::filaY (float y) const
{
    return juce::jlimit (0, numFiles() - 1, (int) std::floor ((y - (float) zonaGraella().getY() + (float) desplY) / (float) altNota));
}
int PianoRoll::toY (float y) const { return toDeFila (filaY (y)); }

bool PianoRoll::bateria() const
{
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    return t != nullptr && index >= 0 && index < (int) estat.editors.size() && estat.editors[(size_t) index].drum;   // 0.39: és l'eina, no el tipus de pista
}
int PianoRoll::numFiles() const
{
    if (! bateria()) return 128;
    return juce::jmax (1, (int) const_cast<PianoRoll*> (this)->pista()->files.size());
}
int PianoRoll::filaDeTo (int to) const
{
    if (! bateria()) return 127 - juce::jlimit (0, 127, to);
    const auto& f = const_cast<PianoRoll*> (this)->pista()->files;
    for (int i = 0; i < (int) f.size(); ++i) if (f[(size_t) i].nota == to) return i;
    return -1;
}
int PianoRoll::toDeFila (int f) const
{
    if (! bateria()) return 127 - juce::jlimit (0, 127, f);
    const auto& v = const_cast<PianoRoll*> (this)->pista()->files;
    if (v.empty()) return 36;
    return v[(size_t) juce::jlimit (0, (int) v.size() - 1, f)].nota;
}
void PianoRoll::mouFiles (mibase::Clip& k, std::vector<int>& idx, int dFiles)
{
    for (int i : idx)
    {
        auto& n = k.notes[(size_t) i];
        const int f = filaDeTo (n.to);
        if (f >= 0) n.to = toDeFila (juce::jlimit (0, numFiles() - 1, f + dFiles));
    }
    midi::ordena (k.notes, idx);
}

//==============================================================================
// Clip obert
//==============================================================================
mibase::Clip* PianoRoll::clip() { return estat.clipEditor (index); }
const mibase::Clip* PianoRoll::clip() const { return const_cast<EstatEstudi&> (estat).clipEditor (index); }
mibase::Pista* PianoRoll::pista() { return clip() != nullptr ? estat.pista (estat.editors[(size_t) index].clip.pista) : nullptr; }

int PianoRoll::altCarrilEf() const
{
    // El carril de velocitats no es menja la graella quan l'editor és baix (per exemple, amb diversos editors).
    if (modePads())
        return juce::jlimit (110, 250, (baix() - alcadaBarra - alcadaRegla) / 2);
    return juce::jlimit (30, juce::jmax (30, altCarril), (baix() - alcadaBarra - alcadaRegla) / 3);
}

int PianoRoll::pistaEditor() const
{
    return clip() != nullptr ? estat.editors[(size_t) index].clip.pista : -1;
}

double PianoRoll::posTicks() const
{
    const auto* c = clip();
    return c != nullptr ? midi::ticks (estat.projecte, c->pos) : 0.0;
}

long long PianoRoll::pas() const { return midi::valorsGraella()[(size_t) graella].ticks; }

long long PianoRoll::duradaNova() const
{
    if (durada > 0) return midi::valorsGraella()[(size_t) durada].ticks;
    if (pas() > 0) return pas();
    return ultimaDurada > 0 ? ultimaDurada : ticksPerNegra / 4;
}

long long PianoRoll::enganxaAbs (double t, bool avall) const
{
    const long long p = pas();
    double s = t;
    if (p > 0) s = (avall ? std::floor (t / (double) p) : std::round (t / (double) p)) * (double) p;
    return (long long) std::llround (s - posTicks());
}

PianoRoll::Toc PianoRoll::tocA (juce::Point<float> p) const
{
    Toc t;
    const auto* c = clip();
    if (c == nullptr || ! zonaGraella().toFloat().contains (p)) return t;
    const int to = toY (p.y);
    for (int i = (int) c->notes.size(); --i >= 0;)
    {
        const auto& n = c->notes[(size_t) i];
        if (n.to != to) continue;
        const float x0 = xTick (tickAbs (n)), x1 = juce::jmax (x0 + 3.0f, xTick (tickAbs (n) + (double) n.dur));
        if (p.x < x0 - 1.0f || p.x > x1 + 1.0f) continue;
        t.nota = i;
        const float w = x1 - x0;
        const float vora = w > 18.0f ? 6.0f : w * 0.3f;
        if (p.x >= x1 - vora) t.part = Part::Fi;
        else if (w > 18.0f && p.x <= x0 + 4.0f) t.part = Part::Inici;
        return t;
    }
    return t;
}

int PianoRoll::notaCarrilA (juce::Point<float> p) const
{
    const auto* c = clip();
    if (c == nullptr) return -1;
    int millor = -1;
    float dist = 6.0f;
    for (int i = 0; i < (int) c->notes.size(); ++i)
    {
        const float x = xTick (tickAbs (c->notes[(size_t) i]));
        float d = std::abs (p.x - x - 2.0f);
        if (std::find (triadesNotes.begin(), triadesNotes.end(), i) != triadesNotes.end()) d -= 0.5f;   // les triades guanyen
        if (d < dist) { dist = d; millor = i; }
    }
    return millor;
}

//==============================================================================
// Estat
//==============================================================================
void PianoRoll::changeListenerCallback (juce::ChangeBroadcaster*)
{
    clip();   // posa al dia la pista (si s'ha mogut)
    const auto obert = index >= 0 && index < (int) estat.editors.size() ? estat.editors[(size_t) index].clip : ed::RefClip {};
    if (obert.pista != pistaVista || obert.clip != clipVist)
    {
        pistaVista = obert.pista;
        clipVist = obert.clip;
        triadesNotes.clear();
        apagaProva();
        recuperaPatronsDelClip();   // 0.66
        // L'horitzontal és comuna: només s'encaixa si és l'únic editor (o encara no s'havia fet mai).
        resized();   // 0.20: la columna del teclat és més ampla al Drumpad
        if (clip() != nullptr) encaixaVista (estat.editors.size() <= 1 || ! estat.vistaEditors.feta);
    }
    {
        const bool bloquejat = index >= 0 && index < (int) estat.editors.size() && estat.editors[(size_t) index].bloquejat;
        btBloqueja.setToggleState (bloquejat, juce::dontSendNotification);
        btSolo.setToggleState (estat.soloEditor.actiu, juce::dontSendNotification);
    }
    actualitzaControlsPads();
    actualitzaFantasmes();
    netejaTriades();
    for (int i = 0; i < eines.size(); ++i)
        eines[i]->setToggleState ((int) eina == i, juce::dontSendNotification);
    btGraella.setButtonText ("Graella " + nomGraella (graella));
    btDurada.setButtonText ("Nota " + (durada == 0 ? juce::String ("= graella") : nomGraella (durada)));
    actualitzaBarres();
    repaint();
}

void PianoRoll::netejaTriades()
{
    const auto* c = clip();
    const int n = c != nullptr ? (int) c->notes.size() : 0;
    triadesNotes.erase (std::remove_if (triadesNotes.begin(), triadesNotes.end(), [n] (int i) { return i < 0 || i >= n; }), triadesNotes.end());
}

void PianoRoll::encaixaVista (bool tambeHoritzontal)
{
    const auto* c = clip();
    const auto g = zonaGraella();
    if (c == nullptr) return;
    if (g.getWidth() < 40) { vistaPendent = true; return; }
    vistaPendent = false;
    if (tambeHoritzontal)
    {
        const double a = posTicks() + midi::ticks (estat.projecte, c->inici);
        const double b = posTicks() + midi::ticks (estat.projecte, c->fi);
        pxPerTick = juce::jlimit (0.004, 2.0, (double) (g.getWidth() - 40) / juce::jmax (1.0, b - a));
        iniciVista = a - 16.0 / pxPerTick;
        estat.vistaEditors.feta = true;
        vistaCanviada();
    }

    if (bateria())
    {
        // Drumpad: que hi càpiguen totes les files (si no, com a molt 14 px per fila i es desplaça).
        altNota = juce::jlimit (14, 30, g.getHeight() / numFiles());
        desplY = 0;
        actualitzaBarres();
        return;
    }
    int toMin = 127, toMax = 0;
    for (auto& n : c->notes) { toMin = juce::jmin (toMin, n.to); toMax = juce::jmax (toMax, n.to); }
    const int centre = c->notes.empty() ? 64 : (toMin + toMax) / 2;
    desplY = juce::jlimit (0, juce::jmax (0, numFiles() * altNota - g.getHeight()), (127 - centre) * altNota - g.getHeight() / 2);
    actualitzaBarres();
}

void PianoRoll::ajustaVista() { encaixaVista (true); repaint(); }

void PianoRoll::zoomTriades()
{
    // Maj+Z (0.12): les notes triades a la pantalla (si no n'hi ha cap, tot el clip).
    const auto* c = clip();
    if (c == nullptr || triadesNotes.empty()) { ajustaVista(); return; }
    const auto g = zonaGraella();
    double a = 1e18, b = -1e18;
    int toMin = 127, toMax = 0;
    for (int i : triadesNotes)
    {
        if (i < 0 || i >= (int) c->notes.size()) continue;
        const auto& n = c->notes[(size_t) i];
        a = juce::jmin (a, tickAbs (n)); b = juce::jmax (b, tickAbs (n) + (double) n.dur);
        toMin = juce::jmin (toMin, n.to); toMax = juce::jmax (toMax, n.to);
    }
    if (b <= a) return;
    pxPerTick = juce::jlimit (0.004, 2.0, (double) (g.getWidth() - 40) / juce::jmax (1.0, b - a));
    iniciVista = a - 16.0 / pxPerTick;
    vistaCanviada();
    desplY = juce::jlimit (0, juce::jmax (0, numFiles() * altNota - g.getHeight()), (127 - (toMin + toMax) / 2) * altNota - g.getHeight() / 2);
    actualitzaBarres();
    repaint();
}

mibase::Tonalitat PianoRoll::tonalitat() const { return harmonia::tonalitatEfectiva (estat.projecte); }
bool PianoRoll::escalaActiva() const { return modeEscala() != ModeEscala::Visual && ! bateria(); }

ModeEscala PianoRoll::modeEscala() const
{
    const int i = pistaEditor();
    return i >= 0 && i < (int) estat.projecte.pistes.size() ? mibase::modeEscalaDe (estat.projecte, estat.projecte.pistes[(size_t) i])
                                                            : estat.projecte.modeEscala;
}

juce::Colour PianoRoll::colorFila (int to, juce::Colour fons, const std::vector<int>& acordAra) const
{
    const auto t = tonalitat();
    if (! harmonia::aEscala (to, t)) fons = fons.darker (0.45f);
    else if (((to - t.to) % 12 + 12) % 12 == 0) fons = fons.interpolatedWith (tema::accent, 0.13f);
    (void) acordAra;   // 0.13: ja no es ressalta l'acord que sona (embrutava)
    if (onColorFila) fons = onColorFila (to, fons);
    return fons;
}

int PianoRoll::dToEscala (const Clip& k, const std::vector<int>& idx, int desitjat) const
{
    if (! escalaActiva()) return desitjat;
    const auto t = tonalitat();
    for (int dist = 0; dist <= 12; ++dist)
        for (int sentit : { 1, -1 })
        {
            const int d = desitjat + dist * sentit;
            bool val = true;
            for (int i : idx)
            {
                if (i < 0 || i >= (int) k.notes.size()) continue;
                const int to = k.notes[(size_t) i].to;
                if (to + d < 0 || to + d > 127) { val = false; break; }
                if (harmonia::aEscala (to, t) && ! harmonia::aEscala (to + d, t)) { val = false; break; }
            }
            if (val) return d;
            if (dist == 0) break;
        }
    return 0;
}

std::vector<int> PianoRoll::segellA (juce::Point<float> p) const
{
    auto n = estat.segell.notes;
    if (n.empty() || ! estat.segell.rasgueig.empty()) return n;   // el rasgueig de guitarra no canvia d'octava
    const int salt = 12 * (int) std::round ((double) (toY (p.y) - n.front()) / 12.0);
    for (auto& x : n) x = juce::jlimit (0, 127, x + salt);
    return n;
}

void PianoRoll::posaSegell (juce::Point<float> p, bool mante)
{
    auto* c = clip();
    if (c == nullptr || ! estat.segell.actiu()) return;
    auto notes = segellA (p);
    const long long ini = enganxaAbs (tickX (p.x), true);
    if (estat.segell.enllaca)
    {
        // Amb moviment mínim des de l'acord d'abans d'aquest clip (si n'hi ha).
        long long millor = -(1LL << 60);
        for (auto& n : c->notes) if (n.ini < ini) millor = juce::jmax (millor, n.ini);
        std::vector<int> abans;
        for (auto& n : c->notes) if (n.ini == millor) abans.push_back (n.to);
        if (abans.size() >= 2) notes = harmonia::enllaca (abans, notes);
    }
    const auto nom = estat.segell.nom;
    const long long dur = estat.segell.durada > 0 ? estat.segell.durada : duradaNova();
    if (! estat.segell.acordBloc.empty())
    {
        // 0.41: a l'eina de patrons, un pad arrossegat posa l'acord a mà (si la pista no segueix la pista d'Acords)
        const std::string ac = estat.segell.acordBloc;
        estat.segell = {};
        if (segueixAcords())
        {
            // 0.48: amb «Segueix acords», el pad arrossegat fixa l'acord d'aquell compàs (mana sobre la pista d'Acords)
            long long bi = 0, bd = 0;
            if (! compasA ((int) p.x, bi, bd)) { bi = juce::jmax (0LL, ini); bd = dur; }
            canviaBlocs ([&] (Clip& k) { guitarra::posaAcordFix (k, { bi, bd, ac }); },
                         juce::String::fromUTF8 ("Acord ") + nom + " fixat a "_ca + posicioTick (estat.projecte, posTicks() + (double) bi) + " (botó dret per tornar al de la pista d'Acords)"_ca);
            return;
        }
        canviaBlocs ([&] (Clip& k) { acordTriat = guitarra::posaAcord (k, { juce::jmax (0LL, ini), dur, ac }); },
                     juce::String::fromUTF8 ("Acord ") + nom + " a " + posicioTick (estat.projecte, posTicks() + (double) juce::jmax (0LL, ini)));
        return;
    }
    if (! estat.segell.rasgueig.empty())
    {
        // 0.29: rasgueig de guitarra, ja escrit nota per nota (són notes normals: després es poden editar).
        const auto rasgueig = estat.segell.rasgueig;
        aplica ([&] (Clip& k) { triadesNotes = guitarra::afegeix (k, rasgueig, ini); },
                "Rasgueig de " + nom + " a " + posicioTick (estat.projecte, posTicks() + (double) ini));
        escoltaAcord (notes);
        estat.segell = {};
        estat.avisa();
        return;
    }
    aplica ([&] (Clip& k) { triadesNotes = harmonia::afegeixAcord (k, notes, ini, dur, velNova.getValor()); },
            "Acord " + nom + " a " + posicioTick (estat.projecte, posTicks() + (double) ini) + (mante ? "" : "  (Maj+clic: continua posant-ne)"));
    escoltaAcord (notes);
    if (! mante)
    {
        estat.segell = {};
        estat.avisa();
    }
}

void PianoRoll::sonaNotes (const std::vector<int>& notes, bool encen)
{
    if (! onDirecte || pistaEditor() < 0) return;
    for (int n : notes)
        onDirecte (pistaEditor(), encen ? 0x90 : 0x80, (std::uint8_t) juce::jlimit (0, 127, n), encen ? (std::uint8_t) velNova.getValor() : 0);
}

void PianoRoll::escoltaAcord (const std::vector<int>& notes)
{
    if (! onDirecte || pistaEditor() < 0) return;
    sonaNotes (notes, true);
    juce::Component::SafePointer<PianoRoll> jo (this);
    juce::Timer::callAfterDelay (900, [jo, notes] { if (jo != nullptr) jo->sonaNotes (notes, false); });
}

void PianoRoll::insereixAcords (const std::vector<std::vector<int>>& acords, long long duradaAcord, const juce::String& nom)
{
    auto* c = clip();
    if (c == nullptr || acords.empty()) return;
    const auto& p = estat.projecte;
    const double tpc = (double) midi::ticksPerCompas (p);
    const double a = posTicks() + midi::ticks (p, c->inici), b = posTicks() + midi::ticks (p, c->fi);
    double on = midi::ticks (p, estat.capcal);
    if (on < a - 1e-6 || on >= b) on = a;
    on = std::floor (on / tpc + 1e-9) * tpc;
    const long long ini = (long long) std::llround (on - posTicks());
    aplica ([&] (Clip& k)
    {
        triadesNotes.clear();
        for (size_t i = 0; i < acords.size(); ++i)
            for (int n : harmonia::afegeixAcord (k, acords[i], ini + (long long) i * duradaAcord, duradaAcord, velNova.getValor()))
                triadesNotes.push_back (n);
        // afegeixAcord reordena: es tornen a buscar les noves.
        triadesNotes.clear();
        for (int i = 0; i < (int) k.notes.size(); ++i)
            if (k.notes[(size_t) i].ini >= ini && k.notes[(size_t) i].ini < ini + (long long) acords.size() * duradaAcord) triadesNotes.push_back (i);
    }, nom + " a partir del compàs "_ca + juce::String (ed::numCompas ((int) std::llround (on / tpc))));
}

void PianoRoll::fesAcords (int tipus, bool deTonalitat, int inversio, harmonia::Voicing v)
{
    if (clip() == nullptr || triadesNotes.empty()) { info = "Tria primer les notes que han de ser la fonamental"_ca; repaint(); return; }
    const auto t = tonalitat();
    const int quantes = (int) triadesNotes.size();
    aplica ([&] (Clip& k)
    {
        auto originals = triadesNotes;
        std::vector<long long> inicis;
        for (int i : originals) inicis.push_back (k.notes[(size_t) i].ini);
        harmonia::ferAcords (k, originals, t, tipus, deTonalitat, inversio, v);
        triadesNotes.clear();
        for (int i = 0; i < (int) k.notes.size(); ++i)
            if (std::find (inicis.begin(), inicis.end(), k.notes[(size_t) i].ini) != inicis.end()) triadesNotes.push_back (i);
    }, juce::String (quantes) + (quantes == 1 ? " nota convertida en acord" : " notes convertides en acords"));
}

void PianoRoll::inverteixTriades (bool amunt)
{
    if (clip() == nullptr || triadesNotes.size() < 2) { info = "Tria les notes d'un acord (o de diversos)"_ca; repaint(); return; }
    aplica ([&] (Clip& k) { harmonia::inverteix (k, triadesNotes, amunt); }, amunt ? "Inversió amunt"_ca : "Inversió avall"_ca);
}

void PianoRoll::enllacaTriades()
{
    if (clip() == nullptr || triadesNotes.size() < 4) { info = "Tria dos acords o més"_ca; repaint(); return; }
    aplica ([&] (Clip& k) { harmonia::enllacaTriades (k, triadesNotes); }, "Acords enllaçats amb el mínim moviment"_ca);
}

void PianoRoll::vistaCanviada()
{
    actualitzaBarres();
    if (onVistaCanviada) onVistaCanviada();
    else repaint();
}

void PianoRoll::ticTransport()
{
    if (! isShowing() || clip() == nullptr) return;
    repaint();   // 0.54: el seguiment del capçal el fa ZonaEditors (un sol cop per a tots els editors)
}

void PianoRoll::canviaOctava (int d)
{
    desplY = juce::jlimit (0, juce::jmax (0, numFiles() * altNota - zonaGraella().getHeight()), desplY - d * 12 * altNota);
    actualitzaBarres();
    repaint();
}

void PianoRoll::actualitzaBarres()
{
    const auto g = zonaGraella();
    if (g.getWidth() <= 0) return;
    const auto* c = clip();
    const double visibles = g.getWidth() / pxPerTick;
    double final = iniciVista + visibles;
    if (c != nullptr) final = juce::jmax (final, posTicks() + midi::ticks (estat.projecte, c->fi) + 4.0 * ticksPerNegra * 4);
    barraH.setRangeLimits (juce::jmin (0.0, iniciVista), final, juce::dontSendNotification);
    barraH.setCurrentRange (iniciVista, visibles, juce::dontSendNotification);
    barraV.setRangeLimits (0.0, (double) numFiles() * altNota, juce::dontSendNotification);
    barraV.setCurrentRange (desplY, g.getHeight(), juce::dontSendNotification);
}

void PianoRoll::scrollBarMoved (juce::ScrollBar* b, double v)
{
    if (b == &barraH) { iniciVista = v; vistaCanviada(); }
    else desplY = juce::jmax (0, (int) v);
    repaint();
}

void PianoRoll::resized()
{
    auto b = getLocalBounds().removeFromTop (alcadaBarra).reduced (10, 7);
    // Primer els botons de la dreta (bloqueja, desenganxa, amaga): no s'han de tapar mai.
    btTanca.setBounds (b.removeFromRight (36)); b.removeFromRight (3);
    btDesenganxa.setBounds (b.removeFromRight (36)); b.removeFromRight (3);
    btBloqueja.setBounds (b.removeFromRight (36)); b.removeFromRight (3);
    btSolo.setBounds (b.removeFromRight (36));
    b.removeFromRight (10);

    // Si l'editor és estret, els botons de graella, durada i quantitza s'estrenyen.
    const int fixos = eines.size() * 39 + 12 + 8 + 10 + 86 + 46 + 39;
    const int ideal = 112 + btQuantitza.ampladaIdeal() + 8;
    const float fs = juce::jlimit (0.55f, 1.0f, (float) (b.getWidth() - fixos) / (float) ideal);
    for (auto* t : eines) { t->setBounds (b.removeFromLeft (36)); b.removeFromLeft (3); }
    b.removeFromLeft (12);
    btGraella.setBounds (b.removeFromLeft (juce::roundToInt (112 * fs))); b.removeFromLeft (4);
    // 0.12: sense el botó de durada: les notes noves fan el pas de la graella (o l'última allargada, en lliure).
    btQuantitza.setBounds (b.removeFromLeft (juce::roundToInt ((btQuantitza.ampladaIdeal() + 8) * fs))); b.removeFromLeft (10);
    velNova.setBounds (b.removeFromLeft (76).reduced (0, 2)); b.removeFromLeft (10);
    btFantasmes.setBounds (b.removeFromLeft (36)); b.removeFromLeft (10);
    zonaInfo = b;

    const auto g = zonaGraella();
    barraV.setBounds (g.getRight(), g.getY(), gruix, g.getHeight());
    barraH.setBounds (ampleTeclat(), baix(), getWidth() - ampleTeclat() - gruix, gruix);
    pestanyes.setBounds (0, getHeight() - alcadaPestanyes, getWidth(), alcadaPestanyes);
    if (vistaPendent && clip() != nullptr) encaixaVista (estat.editors.size() <= 1 || ! estat.vistaEditors.feta);
    {
        // Barra dels pads (a dalt de la zona de baix).
        auto c = zonaCarril();
        auto f = juce::Rectangle<int> (c.getX() + 6, c.getY() + 4, c.getWidth() - 12 - (modeGuitarra() ? ampleLlista() : 0), 28);
        // 0.29: el botó dels presets s'estreny el que calgui perquè la resta de controls hi càpiguen.
        // 0.38: preset, instrument i so (què sona) i després com es toquen els acords. Si no hi cap tot, s'estrenyen els tres primers.
        if (modeGuitarra())
        {
            // 0.40: preset, instrument i so; durada del bloc i «Acords de la cançó». (Un pad s'edita amb el botó dret.)
            // 0.41: «Segueix acords»; la durada només fa falta per posar acords a mà
            const bool seg = segueixAcords();
            // 0.49: el botó «Acords: …» va a la barra si hi cap; si no, a la capçalera de les variacions (sempre es veu).
            const int fixSense = (seg ? 0 : selDuradaPads.ampladaIdeal() + 6) + 150 + 3 * 6;
            const bool frm = ambForma() && f.getWidth() >= fixSense + 156 + 82 + 3 * 90;
            const int fix = fixSense + (frm ? 156 + 82 : 0);
            const int w3 = juce::jmax (56, (f.getWidth() - fix) / 3);
            btPresetPads.setBounds (f.removeFromLeft (w3)); f.removeFromLeft (6);
            btInstrPads.setBounds (f.removeFromLeft (w3)); f.removeFromLeft (6);
            btSoPads.setBounds (f.removeFromLeft (w3)); f.removeFromLeft (6);
            if (! seg) { selDuradaPads.setBounds (f.removeFromLeft (selDuradaPads.ampladaIdeal())); f.removeFromLeft (6); }
            btSegueix.setBounds (f.removeFromLeft (150));
            if (frm) { f.removeFromLeft (6); btForma.setBounds (f.removeFromLeft (150)); f.removeFromLeft (6); btOctava.setBounds (f.removeFromLeft (76)); }
            else if (ambForma())
            {
                auto z = zonaVariacions().removeFromTop (28);
                if (titolVariacions()) z.removeFromLeft (84);   // 1.133: si no hi cap tot, sense el títol (el botó quedava tallat)
                btOctava.setBounds (z.removeFromRight (70));
                z.removeFromRight (6);
                btForma.setBounds (z);
            }
            formaABarra = frm;
            auto h = zonaLlista().removeFromTop (28);
            btEditaRasgueig.setBounds (h.removeFromRight (modePiano() ? 0 : 84)); h.removeFromRight (modePiano() ? 0 : 5);
            btRasgueig.setBounds (h);
            btForma.setButtonText (textForma (frm));
            actualitzaBarres();
            return;
        }
        const int resta = 84 + 10 + 6 + voicingPads.ampladaIdeal() + 6 + selDuradaPads.ampladaIdeal() + 6 + (padsGuitarra() ? 200 : 84 + 6 + 110);
        const int lliure = f.getWidth() - resta - 22;
        const int wi = juce::jlimit (60, 140, lliure / 4);   // 0.93: amb l'editor estret, es fan més petits (abans tallaven «Mov. mínim»)
        btPresetPads.setBounds (f.removeFromLeft (juce::jlimit (70, 300, lliure - 2 * wi))); f.removeFromLeft (6);
        btInstrPads.setBounds (f.removeFromLeft (wi)); f.removeFromLeft (6);
        btSoPads.setBounds (f.removeFromLeft (wi)); f.removeFromLeft (10);
        btLlapisPads.setBounds (f.removeFromLeft (84)); f.removeFromLeft (10);
        if (! padsGuitarra()) { octavaPads.setBounds (f.removeFromLeft (84)); f.removeFromLeft (6); }
        voicingPads.setBounds (f.removeFromLeft (voicingPads.ampladaIdeal())); f.removeFromLeft (6);
        selDuradaPads.setBounds (f.removeFromLeft (selDuradaPads.ampladaIdeal())); f.removeFromLeft (6);
        if (! padsGuitarra())
        {
            const int wm = juce::jlimit (0, 110, f.getWidth());
            btMinimPads.setButtonText (wm < 96 ? "Mín."_ca : "Mov. mínim"_ca);
            btMinimPads.setBounds (f.removeFromLeft (wm));
        }
    }
    actualitzaBarres();
}

void PianoRoll::triaEina (EinaPR e)
{
    eina = e;
    for (int i = 0; i < eines.size(); ++i)
        eines[i]->setToggleState ((int) eina == i, juce::dontSendNotification);
    setMouseCursor (VistaPistes::cursor (e == EinaPR::Fletxa ? Eina::Fletxa : e == EinaPR::Llapis ? Eina::Llapis : Eina::Goma));
    repaint();
}

//==============================================================================
// So de prova
//==============================================================================
void PianoRoll::notaOn (int to, int vel)
{
    if (! onDirecte || pistaEditor() < 0) return;
    if (toSonant >= 0) notaOff (toSonant);
    if (modePads() && mode == Mode::Teclat)
    {
        // Amb el Chord Pad, el teclat toca l'acord del pad de la nota (en qualsevol octava).
        notesTeclatPad = notesDelPad (((to % 12) + 12) % 12);
        for (int n : notesTeclatPad)
            onDirecte (pistaEditor(), 0x90, (std::uint8_t) n, (std::uint8_t) juce::jlimit (1, 127, vel));
        padPremut = ((to % 12) + 12) % 12;
        repaint (zonaCarril());
    }
    else
        onDirecte (pistaEditor(), 0x90, (std::uint8_t) juce::jlimit (0, 127, to), (std::uint8_t) juce::jlimit (1, 127, vel));
    toSonant = to;
    premudes[(size_t) juce::jlimit (0, 127, to)] = true;
    repaint (zonaTeclat());
}

void PianoRoll::notaOff (int to)
{
    if (! onDirecte || to < 0) return;
    if (! notesTeclatPad.empty() && to == toSonant)
    {
        for (int n : notesTeclatPad) onDirecte (pistaEditor(), 0x80, (std::uint8_t) n, 0);
        notesTeclatPad.clear();
        padPremut = -1;
        repaint (zonaCarril());
    }
    else
        onDirecte (pistaEditor(), 0x80, (std::uint8_t) juce::jlimit (0, 127, to), 0);
    if (to == toSonant) toSonant = -1;
    premudes[(size_t) juce::jlimit (0, 127, to)] = false;
    repaint (zonaTeclat());
}

void PianoRoll::apagaProva()
{
    if (toSonant >= 0) notaOff (toSonant);
    premudes.fill (false);
}

void PianoRoll::sonaBreu (int to, int vel)
{
    if (! onDirecte || pistaEditor() < 0) return;
    const int p = pistaEditor();
    onDirecte (p, 0x90, (std::uint8_t) juce::jlimit (0, 127, to), (std::uint8_t) juce::jlimit (1, 127, vel));
    juce::Component::SafePointer<PianoRoll> jo (this);
    juce::Timer::callAfterDelay (220, [jo, p, to]
    {
        if (jo != nullptr && jo->onDirecte) jo->onDirecte (p, 0x80, (std::uint8_t) juce::jlimit (0, 127, to), 0);
    });
}

//==============================================================================
// Accions
//==============================================================================
void PianoRoll::aplica (const std::function<void (Clip&)>& f, const juce::String& text)
{
    if (clip() == nullptr) return;
    comencaCanvi();
    restaura();
    f (*clip());
    midi::encabeix (estat.projecte, *clip());
    info = text;
    acabaCanvi();
    repaint();
}

void PianoRoll::ordreBateria (const std::function<void (Clip&, std::vector<int>&, long long, long long, long long)>& f, const juce::String& nom)
{
    const auto* c = clip();
    if (c == nullptr) return;
    const long long despl = (long long) std::llround (posTicks());
    const long long iniT = (long long) std::llround (midi::ticks (estat.projecte, c->inici));
    const long long fiT = (long long) std::llround (midi::ticks (estat.projecte, c->fi));
    aplica ([&] (Clip& k) { f (k, triadesNotes, despl, iniT, fiT); }, nom);
    netejaTriades();
}

void PianoRoll::quantitza (bool tambeFinal, double forca)
{
    auto* c = clip();
    if (c == nullptr || c->notes.empty()) return;
    const long long p = pas() > 0 ? pas() : ticksPerNegra / 4;
    const bool totes = triadesNotes.empty();
    const int quantes = totes ? (int) c->notes.size() : (int) triadesNotes.size();
    // Es quantitza en temps absolut (la graella de la cançó), encara que el clip no comenci just en un compàs.
    aplica ([&] (Clip& k)
    {
        std::vector<int> idx = triadesNotes;
        if (totes) { idx.resize (k.notes.size()); std::iota (idx.begin(), idx.end(), 0); }
        const long long despl = (long long) std::llround (posTicks());
        for (int i : idx) k.notes[(size_t) i].ini += despl;
        midi::quantitza (k, idx, p, forca, tambeFinal);
        for (int i : idx) k.notes[(size_t) i].ini -= despl;
        if (! totes) triadesNotes = idx;
    }, "Quantitzat a "_ca + (pas() > 0 ? nomGraella (graella) : juce::String ("1/16")) + (tambeFinal ? " (inici i final)" : "")
       + " · "_ca + juce::String (quantes) + (quantes == 1 ? " nota" : " notes"));
}

void PianoRoll::esborraTriades()
{
    if (triadesNotes.empty()) return;
    const int n = (int) triadesNotes.size();
    auto t = triadesNotes;
    triadesNotes.clear();
    aplica ([t] (Clip& k) { midi::esborra (k, t); }, juce::String (n) + (n == 1 ? " nota esborrada" : " notes esborrades"));
}

void PianoRoll::duplicaTriades()
{
    if (triadesNotes.empty()) return;
    aplica ([this] (Clip& k) { triadesNotes = midi::duplica (k, triadesNotes, pas()); }, "Duplicat");
}

void PianoRoll::copia (bool retalla)
{
    const auto* c = clip();
    if (c == nullptr || triadesNotes.empty()) return;
    portaretalls = midi::copia (*c, triadesNotes);
    info = juce::String (portaretalls.notes.size()) + (retalla ? " notes retallades" : " notes copiades");
    if (retalla) esborraTriades();
    repaint();
}

void PianoRoll::enganxa()
{
    auto* c = clip();
    if (c == nullptr || portaretalls.buit()) return;
    // Al capçal si cau dins la vista; si no, al començament de la vista.
    double on = midi::ticks (estat.projecte, estat.capcal);
    const auto g = zonaGraella();
    if (on < iniciVista || on > tickX ((float) g.getRight())) on = tickX ((float) g.getX() + 20.0f);
    const long long tick = enganxaAbs (on, true);
    aplica ([this, tick] (Clip& k) { triadesNotes = midi::enganxa (k, portaretalls, tick); }, "Enganxat");
}

void PianoRoll::transposaTriades (int semitons)
{
    if (triadesNotes.empty()) return;
    if (bateria())
    {
        // Drumpad: amunt i avall = a la fila de sobre o de sota.
        aplica ([this, semitons] (Clip& k) { mouFiles (k, triadesNotes, semitons > 0 ? -1 : 1); }, semitons > 0 ? "Fila de sobre"_ca : "Fila de sota"_ca);
        return;
    }
    if (escalaActiva() && std::abs (semitons) == 1)
    {
        // Assistit o bloquejat: un grau de l'escala amunt o avall (cada nota per separat).
        const auto t = tonalitat();
        aplica ([&] (Clip& k)
        {
            for (int i : triadesNotes) k.notes[(size_t) i].to = harmonia::grau (k.notes[(size_t) i].to, t, semitons);
            midi::ordena (k.notes, triadesNotes);
        }, semitons > 0 ? "Un grau amunt" : "Un grau avall");
    }
    else
        aplica ([this, semitons] (Clip& k) { midi::transposa (k, triadesNotes, semitons); }, semitons > 0 ? "Amunt" : "Avall");
    if (const auto* c = clip(); c != nullptr && triadesNotes.size() == 1)
        sonaBreu (c->notes[(size_t) triadesNotes[0]].to, c->notes[(size_t) triadesNotes[0]].vel);
}

void PianoRoll::mouTriades (int passos)
{
    if (triadesNotes.empty()) return;
    const long long p = pas() > 0 ? pas() : ticksPerNegra / 4;
    aplica ([this, passos, p] (Clip& k)
    {
        midi::mou (k, triadesNotes, passos * p, 0, -(long long) std::llround (posTicks()));
    }, passos > 0 ? "Endavant" : "Enrere");
}

void PianoRoll::allargaTriades (int passos)
{
    if (triadesNotes.empty()) return;
    const long long p = pas() > 0 ? pas() : ticksPerNegra / 4;
    aplica ([this, passos, p] (Clip& k) { midi::canviaDurada (k, triadesNotes, passos * p, false, p); }, passos > 0 ? "Més llarga"_ca : "Més curta"_ca);
}

void PianoRoll::triaTotes()
{
    const auto* c = clip();
    if (c == nullptr) return;
    triadesNotes.resize (c->notes.size());
    std::iota (triadesNotes.begin(), triadesNotes.end(), 0);
    info = juce::String (triadesNotes.size()) + " notes triades";
    repaint();
}

void PianoRoll::menuGraella()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Graella i quantització"_ca);
    const auto& v = midi::valorsGraella();
    for (int i = 1; i < (int) v.size(); ++i)
    {
        if (i == 7) m.addSeparator();
        m.addItem (i, txt (v[(size_t) i].nom) + (i >= 7 ? "  (tresets)" : ""), true, graella == i);
    }
    m.addSeparator();
    m.addItem (100, "Lliure (sense graella)", true, graella == 0);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btGraella), [this] (int r)
    {
        if (r == 0) return;
        graella = r == 100 ? 0 : r;
        changeListenerCallback (nullptr);
    });
}

void PianoRoll::menuDurada()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Durada de les notes noves");
    m.addItem (100, "Igual que la graella", true, durada == 0);
    m.addSeparator();
    const auto& v = midi::valorsGraella();
    for (int i = 1; i < (int) v.size(); ++i)
    {
        if (i == 7) m.addSeparator();
        m.addItem (i, txt (v[(size_t) i].nom), true, durada == i);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btDurada), [this] (int r)
    {
        if (r == 0) return;
        durada = r == 100 ? 0 : r;
        changeListenerCallback (nullptr);
    });
}

void PianoRoll::menuNota (int nota)
{
    juce::ignoreUnused (nota);
    const bool hiHa = ! triadesNotes.empty();
    juce::PopupMenu vel;
    for (int v : { 127, 110, 100, 80, 64, 40 }) vel.addItem (200 + v, juce::String (v));
    vel.addSeparator();
    vel.addItem (10, "+10");
    vel.addItem (11, "-10");

    juce::PopupMenu m;
    m.addItem (1, "Copia   (Ctrl+C)", hiHa);
    m.addItem (2, "Duplica   (Ctrl+D)", hiHa);
    m.addItem (3, "Esborra   (Supr)", hiHa);
    m.addSeparator();
    m.addItem (4, "Quantitza l'inici   (Q)"_ca, hiHa);
    m.addItem (5, "Quantitza l'inici i el final   (Maj+Q)"_ca, hiHa);
    m.addItem (6, "Quantitza a mitges (50 %)", hiHa);
    m.addItem (7, "Totes amb la durada de la graella", hiHa && pas() > 0);
    m.addSubMenu ("Velocitat", vel, hiHa);
    m.addSeparator();
    m.addItem (8, "Puja una octava   (Maj+Amunt)", hiHa);
    m.addItem (9, "Baixa una octava   (Maj+Avall)", hiHa);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this] (int r)
    {
        switch (r)
        {
            case 1: copia (false); break;
            case 2: duplicaTriades(); break;
            case 3: esborraTriades(); break;
            case 4: quantitza (false); break;
            case 5: quantitza (true); break;
            case 6: quantitza (false, 0.5); break;
            case 7: aplica ([this] (Clip& k) { midi::fixaDurada (k, triadesNotes, pas()); }, "Durada " + nomGraella (graella)); break;
            case 8: transposaTriades (12); break;
            case 9: transposaTriades (-12); break;
            case 10: aplica ([this] (Clip& k) { midi::sumaVelocitat (k, triadesNotes, 10); }, "Velocitat +10"); break;
            case 11: aplica ([this] (Clip& k) { midi::sumaVelocitat (k, triadesNotes, -10); }, "Velocitat -10"); break;
            default:
                if (r >= 200) aplica ([this, r] (Clip& k) { midi::velocitat (k, triadesNotes, r - 200); }, "Velocitat " + juce::String (r - 200));
                break;
        }
    });
}

//==============================================================================
// Ratolí
//==============================================================================
void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    ratoli = e.position;
    if (estat.segell.actiu()) repaint (zonaGraella());
    const auto z = zonaA (e.getPosition());
    Toc t = z == Zona::Graella ? tocA (e.position) : Toc {};
    const int c = z == Zona::Carril ? notaCarrilA (e.position) : -1;
    const int tecla = (z == Zona::Teclat || z == Zona::Graella) ? toY (e.position.y) : -1;
    const int ps = z == Zona::Pads ? padA (e.getPosition()) : -1;
    if (ps != padSobre) { padSobre = ps; repaint (zonaCarril()); }
    // 0.61: (−) i (+) dels compassos
    {
        juce::String tt;
        if (z == Zona::Blocs)
            for (const auto& cv : controlsVeu())
            {
                if (cv.menys.contains (e.position)) tt = modePiano() ? "Inversió anterior, baixant (Ctrl + clic: l'original)"_ca : "Posició anterior, més greu (Ctrl + clic: l'original)"_ca;
                else if (cv.mes.contains (e.position)) tt = modePiano() ? "Inversió següent, pujant (Ctrl + clic: l'original)"_ca : "Posició següent, més aguda (Ctrl + clic: l'original)"_ca;
                else continue;
                break;
            }
        if (z == Zona::Rasgueig)   // 1.134
        {
            CasellaRasgueig cr;
            if (casellaRasgueig (e.position, cr)) {}   // sense globus: taparia les fletxes (ja es veu el cop que s'hi posarà)
            else if (cr.bloc >= 0) tt = "Acosta la vista (Ctrl + roda) per retocar els cops"_ca;
        }
        if (modeGuitarra() && rasgueigVisible()) repaint (zonaRasgueig());
        if (tt != tooltipVeu || z == Zona::Blocs) { tooltipVeu = tt; repaint (zonaBlocs()); }
    }
    if (t.nota != sobre.nota || t.part != sobre.part || c != sobreCarril || tecla != sobreTecla)
    {
        sobre = t;
        sobreCarril = c;
        sobreTecla = tecla;
        repaint();
    }
    switch (z)
    {
        case Zona::VoraCarril: setMouseCursor (juce::MouseCursor::UpDownResizeCursor); break;
        case Zona::Teclat: case Zona::Regla: case Zona::Octava: setMouseCursor (juce::MouseCursor::PointingHandCursor); break;
        case Zona::Carril: setMouseCursor (c >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::CrosshairCursor); break;
        case Zona::Graella:
            if (t.nota >= 0 && eina != EinaPR::Goma)
                setMouseCursor (t.part == Part::Cos ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
            else
                setMouseCursor (VistaPistes::cursor (eina == EinaPR::Fletxa ? Eina::Fletxa : eina == EinaPR::Llapis ? Eina::Llapis : Eina::Goma));
            break;
        case Zona::Pads: setMouseCursor (btLlapisPads.getToggleState() ? VistaPistes::cursor (Eina::Llapis) : juce::MouseCursor::PointingHandCursor); break;
        case Zona::Barra: case Zona::Res: setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

void PianoRoll::mouseExit (const juce::MouseEvent&)
{
    ratoli = { -1.0f, -1.0f };
    sobre = {};
    sobreCarril = sobreTecla = -1;
    repaint();
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    inici = ara = e.position;
    mode = Mode::Res;
    const auto z = zonaA (e.getPosition());
    auto* c = clip();
    if (estat.editorActiu != index)
    {
        estat.editorActiu = index;
        if (onActiu) onActiu();
    }

    if (z == Zona::Octava)
    {
        if (rectOctava (true).contains (e.getPosition())) { octavaPremuda = 1; canviaOctava (1); }
        else if (rectOctava (false).contains (e.getPosition())) { octavaPremuda = -1; canviaOctava (-1); }
        return;
    }

    if (z == Zona::VoraCarril) { mode = Mode::VoraCarril; alt0 = altCarrilEf(); return; }
    if (c == nullptr) return;

    if (z == Zona::Teclat && bateria())
    {
        // Drumpad: clic al nom = tria la fila (el panell de l'esquerra l'edita) i la fa sonar; a la «M» = la silencia.
        const int f = filaY (e.position.y);
        auto* t = pista();
        if (t == nullptr || f < 0 || f >= (int) t->files.size()) return;
        estat.filaBateria = f;
        if (e.position.x > (float) zonaTeclat().getRight() - 22.0f)
        {
            estat.desfes.abans (estat.projecte);
            t->files[(size_t) f].mut = ! t->files[(size_t) f].mut;
            estat.canviat();
            return;
        }
        mode = Mode::Teclat;
        notaOn (t->files[(size_t) f].nota, juce::jlimit (30, 127, 30 + (int) (97.0f * e.position.x / (float) ampleTeclat())));
        estat.avisa();
        return;
    }
    if (z == Zona::Teclat)
    {
        mode = Mode::Teclat;
        const int vel = juce::jlimit (30, 127, 30 + (int) (97.0f * e.position.x / (float) ampleTeclat()));
        notaOn (toY (e.position.y), vel);
        return;
    }
    if (z == Zona::Regla)
    {
        mode = Mode::Regla;
        reglaX0 = e.position.x;
        reglaBucle = false;
        estat.mouCapcal (juce::jmax (0.0, midi::segons (estat.projecte, tickX (e.position.x))), true);
        estat.avisa();
        return;
    }
    if (z == Zona::Llista || z == Zona::Variacions)
    {
        // 0.41: clic a un rasgueig (o a una variació): es tria i s'escolta; arrossegat, va a un compàs de la línia de patrons
        std::string id;
        if (z == Zona::Llista)
        {
            // 0.53: les parts de la cançó
            const auto zf = zonaFilesLlista();
            if (! zf.contains (e.getPosition())) return;
            const auto v = partsColumna();
            const int i = (e.y - zf.getY()) / altFilaParts();
            if (i < 0 || i >= (int) v.size()) return;
            id = v[(size_t) i].id;
        }
        else
        {
            // 0.53: les variacions de la part triada i les pròpies
            const int i = (e.y - zonaVariacions().getY() - 34) / altFilaVariacio();
            const auto vars = variacionsColumna();
            if (i < 0 || i >= (int) vars.size()) return;
            id = vars[(size_t) i].first.id;
        }
        triaRasgueig (id, e.getNumberOfClicks() >= 2);   // 0.47: un clic el tria; el doble clic el fa sonar
        patroArrossegat = id;
        arrossegaPatro = false;
        mode = Mode::Patro;
        return;
    }
    if (z == Zona::Blocs)
    {
        // 0.61: (−) i (+) d'un compàs
        for (const auto& cv : controlsVeu())
        {
            const bool mes = cv.mes.contains (e.position), menys = cv.menys.contains (e.position);
            if (! mes && ! menys) continue;
            const bool original = e.mods.isCommandDown();   // Ctrl + clic: torna a l'original
            const int delta = mes ? 1 : -1;
            const long long ini = cv.ini, dur = cv.dur;
            bool bloquejat = false;
            if (const auto* k = clip())
                for (const auto& bl : k->blocs) if (bl.fix && ini < bl.ini + bl.dur && bl.ini < ini + dur) bloquejat = true;
            int maxAbs = 0;   // 0.62.1: el piano puja i baixa d'octava (com a molt dues octaves); la guitarra fa cicle
            if (modePiano())
            {
                auto b = harmonia::llegeixAcord (cv.acord); b.inversio = 0; b.baix = -1;
                maxAbs = 2 * juce::jmax (1, (int) harmonia::notesPad (b).size());
            }
            canviaBlocs ([&] (Clip& k) { if (original) guitarra::treuVeu (k, ini); else guitarra::mouVeu (k, ini, dur, delta, maxAbs); },
                         original ? "Compàs a la disposició original"_ca
                                  : (modePiano() ? (mes ? "Inversió següent"_ca : "Inversió anterior"_ca) : (mes ? "Posició següent"_ca : "Posició anterior"_ca)));
            if (bloquejat) info = "El patró d'aquest compàs està bloquejat (retocat a mà): desbloqueja'l perquè se senti el canvi"_ca;
            return;
        }
        // la línia dels acords
        if (segueixAcords())
        {
            // 0.48: els fixats a mà es poden treure amb el botó dret
            const long long tk = (long long) (tickX ((float) e.x) - posTicks());
            const auto* c0 = clip();
            const bool fix = c0 != nullptr && std::any_of (c0->acordsFixos.begin(), c0->acordsFixos.end(), [&] (const AcordClip& a) { return tk >= a.ini && tk < a.ini + a.dur; });
            if (fix && e.mods.isPopupMenu())
            {
                juce::PopupMenu m;
                m.addItem (1, "Treu l'acord fixat (torna al de la pista d'Acords)"_ca);
                juce::Component::SafePointer<PianoRoll> jo (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, tk] (int r)
                {
                    if (jo == nullptr || r != 1) return;
                    jo->canviaBlocs ([&] (Clip& k) { guitarra::treuAcordsFixos (k, tk, tk + 1); }, "Acord fixat tret: torna a manar la pista d'Acords"_ca);
                });
                return;
            }
            info = fix ? "Acord fixat a mà: botó dret per tornar al de la pista d'Acords"_ca
                       : "Aquests acords venen de la pista d'Acords. Arrossega un pad a un compàs per fixar-hi un altre acord"_ca;
            repaint();
            return;
        }
        acordTriat = acordA (e.getPosition());
        repaint();
        if (acordTriat >= 0 && e.mods.isPopupMenu()) menuAcord (acordTriat);
        else if (acordTriat >= 0) info = "Acord posat a mà: botó dret per treure'l; arrossega-hi un altre pad per canviar-lo"_ca;
        return;
    }
    if (z == Zona::Rasgueig)   // 1.134: un clic treu el cop o n'hi posa un
    {
        CasellaRasgueig cr;
        if (! casellaRasgueig (e.position, cr))
        {
            if (cr.bloc >= 0) info = "Acosta la vista (Ctrl + roda) per retocar els cops"_ca;
            repaint();
            return;
        }
        if (e.mods.isPopupMenu()) { menuCop (cr); return; }
        guitarra::Pas nou;
        const bool hi = cr.pas.cop != guitarra::Cop::Res || cr.pas.dit != guitarra::Dit::Cap;
        if (! hi) nou.cop = cr.nouAmunt ? guitarra::Cop::Amunt : guitarra::Cop::Avall;
        posaCop (cr, nou, hi ? "Cop tret (botó dret: accent, fluix, palm mute…)"_ca : "Cop posat (botó dret: accent, fluix, palm mute…)"_ca);
        return;
    }
    if (z == Zona::PatronsBat)   // 1.138
    {
        const int i = blocBatA (e.getPosition());
        blocBatTriat = i;
        repaint();
        long long ini = 0, dur = 0;
        if (! compasA (e.x, ini, dur)) return;
        if (i >= 0) { ini = c->blocsBat[(size_t) i].ini; dur = c->blocsBat[(size_t) i].dur; }
        if (e.mods.isPopupMenu()) menuRitme (i, ini, dur);
        else if (e.getNumberOfClicks() >= 2) obreRitmes();
        else if (i >= 0) info = "Ritme: doble clic = canviar-lo · botó dret = variació, desar-lo o treure'l"_ca;
        return;
    }
    if (z == Zona::Patrons)
    {
        const int i = blocA (e.getPosition());
        blocTriat = i;
        repaint();
        if (i < 0) return;
        // 1.127: el patró del bloc passa a ser el triat (la biblioteca i l'editor s'obren amb ell: per exemple, el que hi
        // ha posat el Song Creator, sigui de sèrie o après)
        if (const auto& bl = c->blocs[(size_t) i]; ! bl.patro.empty())
            if (const auto* q = guitarra::patro (bl.patro); q != nullptr && tipusPatro (q) == tipusEina() && rasgueigPads != bl.patro)
            {
                rasgueigPads = bl.patro;
                actualitzaControlsPads();
            }
        if (e.mods.isPopupMenu()) menuBloc (i);
        else if (e.getNumberOfClicks() >= 2) variaBloc (i);
        else info = "Patró: doble clic = tocat d'una altra manera · botó dret = canviar-lo, bloquejar-lo o treure'l"_ca;
        return;
    }
    if (z == Zona::Pads)
    {
        const int i = padA (e.getPosition());
        if (i < 0) return;
        if (e.mods.isPopupMenu() || btLlapisPads.getToggleState()) { obreEditorPad (i); return; }
        notesPadPremut = notesDelPad (i);
        if (notesPadPremut.empty()) { obreEditorPad (i); return; }   // pad buit: es tria l'acord
        padPremut = i;
        if (const auto pa = padsActuals(); i < (int) pa.size()) acordProva = pa[(size_t) i];
        mode = Mode::Pad;
        if (const auto rs = modeGuitarra() ? rasgueigDe (notesPadPremut) : std::vector<Nota>(); ! rs.empty()) escoltaRasgueig (rs);   // 0.40: s'escolta amb el rasgueig
        else sonaNotes (notesPadPremut, true);
        info = juce::String::fromUTF8 (padsActuals()[(size_t) i].c_str()) + ": arrossega'l al Piano Roll per posar-lo"_ca;
        repaint();
        return;
    }
    if (z == Zona::Carril)
    {
        comencaCanvi();
        velIni.clear();
        for (auto& n : c->notes) velIni.push_back (n.vel);
        const int n = notaCarrilA (e.position);
        ultimVel = e.position;
        if (e.mods.isShiftDown() || n < 0)
            mode = Mode::LiniaVel;   // Maj: línia recta (crescendo, diminuendo); en un lloc buit: a mà alçada
        else
        {
            mode = Mode::Velocitat;
            toc0.nota = n;
        }
        mouseDrag (e);
        return;
    }
    if (z != Zona::Graella) return;

    toc0 = tocA (e.position);
    tick0 = tickX (e.position.x);
    to0 = toY (e.position.y);

    if (estat.segell.actiu())
    {
        if (e.mods.isPopupMenu()) { estat.segell = {}; info = "Acord descartat"; estat.avisa(); return; }
        posaSegell (e.position, e.mods.isShiftDown());
        return;
    }

    if (e.mods.isPopupMenu())
    {
        if (toc0.nota >= 0)
        {
            if (std::find (triadesNotes.begin(), triadesNotes.end(), toc0.nota) == triadesNotes.end())
                triadesNotes = { toc0.nota };
            repaint();
            menuNota (toc0.nota);
        }
        else
        {
            triaEina (EinaPR::Fletxa);
            info = "Fletxa";
        }
        return;
    }

    if (eina == EinaPR::Goma)
    {
        comencaCanvi();
        mode = Mode::Goma;
        mouseDrag (e);
        return;
    }

    if (toc0.nota >= 0)
    {
        // Sobre una nota (amb la fletxa o amb el llapis): triar, moure o allargar.
        auto& v = triadesNotes;
        const bool jaTriada = std::find (v.begin(), v.end(), toc0.nota) != v.end();
        if (e.mods.isCommandDown())
        {
            if (jaTriada) v.erase (std::find (v.begin(), v.end(), toc0.nota)); else v.push_back (toc0.nota);
            if (jaTriada) { repaint(); return; }
        }
        else if (e.mods.isShiftDown()) { if (! jaTriada) v.push_back (toc0.nota); }
        else if (! jaTriada) v = { toc0.nota };

        const auto& n = c->notes[(size_t) toc0.nota];
        ini0 = n.ini;
        dur0 = n.dur;
        to0 = n.to;
        comencaCanvi();
        triadesInici = triadesNotes;
        mode = toc0.part == Part::Fi ? Mode::DuradaFi : toc0.part == Part::Inici ? Mode::DuradaInici : Mode::Decidint;
        eixMou = 0;
        notaOn (n.to, n.vel);
        info = txt (midi::nomNota (n.to)) + " · "_ca + posicioTick (estat.projecte, tickAbs (n)) + " · vel " + juce::String (n.vel);
        repaint();
        return;
    }

    if (eina == EinaPR::Llapis)
    {
        // Nota nova on es clica (enganxada a la graella), amb la durada triada.
        int to = to0;
        if (modeEscala() == ModeEscala::Bloquejat && ! bateria() && ! harmonia::aEscala (to, tonalitat()))
        {
            info = "Bloquejat: "_ca + txt (midi::nomNota (to)) + " no és de l'escala ("_ca + txt (harmonia::nomTonalitat (tonalitat())) + ")";
            repaint();
            return;
        }
        if (modeEscala() == ModeEscala::Assistit && ! bateria()) to = harmonia::ajusta (to, tonalitat());
        if (bateria()) estat.filaBateria = filaY (e.position.y);
        comencaCanvi();
        restaura();
        ini0 = enganxaAbs (tick0, true);
        dur0 = duradaNova();
        to0 = to;
        notaNova = midi::afegeix (*clip(), { ini0, dur0, to, velNova.getValor(), 0 });
        midi::encabeix (estat.projecte, *clip());
        triadesNotes = { notaNova };
        mode = Mode::Dibuixa;
        notaOn (to, velNova.getValor());
        info = txt (midi::nomNota (to)) + " · "_ca + posicioTick (estat.projecte, posTicks() + (double) ini0);
        estat.avisa();
        return;
    }

    // Fletxa en un lloc buit: es treu la selecció i, arrossegant, es fa un requadre.
    if (! e.mods.isCommandDown() && ! e.mods.isShiftDown()) triadesNotes.clear();
    triadesInici = triadesNotes;
    mode = Mode::Requadre;
    ancoraTick = tickX (inici.x);            // 0.54: el requadre s'aguanta encara que la vista es desplaci
    ancoraY = inici.y + (float) desplY;
    beginDragAutoRepeat (30);                 // perquè es desplaci encara que el ratolí no es mogui
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    ara = e.position;
    if (mode == Mode::Patro)
    {
        // 0.41: un rasgueig de la llista, cap a un compàs
        if (! arrossegaPatro && e.getDistanceFromDragStart() > 6) { arrossegaPatro = true; ++escolta; setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        if (arrossegaPatro) repaint();
        return;
    }
    auto* c = clip();
    const bool senseGraella = e.mods.isAltDown();
    const long long p = senseGraella ? 0 : pas();
    auto enganxa = [p] (double t) { return p > 0 ? std::round (t / (double) p) * (double) p : t; };

    switch (mode)
    {
        case Mode::Res: return;

        case Mode::Pad:
            if (e.getDistanceFromDragStart() > 6 && padPremut >= 0)
            {
                sonaNotes (notesPadPremut, false);
                const int i = padPremut;
                padPremut = -1;
                mode = Mode::Res;
                llavorRasgueig = (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;   // 0.32: cada acord, la seva variació
                ++escolta;   // deixa d'escoltar-se
                arrossegaAcord (*this, estat, notesPadPremut, juce::String::fromUTF8 (padsActuals()[(size_t) i].c_str()), duradaPads(),
                                btMinimPads.getToggleState(), {});   // 0.38.1: al Chord Pad, l'acord sencer
                if (modeGuitarra()) estat.segell.acordBloc = padsActuals()[(size_t) i];   // 0.40: a l'eina de patrons, un bloc amb el rasgueig
                estat.segell.acord = padsActuals()[(size_t) i];   // 0.92: també es pot deixar en un altre pad
                repaint();
            }
            return;

        case Mode::VoraCarril:
            altCarril = juce::jlimit (40, juce::jmax (60, getHeight() / 2), alt0 - e.getDistanceFromDragStartY());
            resized();
            repaint();
            return;

        case Mode::Teclat:
        {
            const int to = toY (e.position.y);
            if (to != toSonant) notaOn (to, juce::jlimit (30, 127, 30 + (int) (97.0f * e.position.x / (float) ampleTeclat())));
            return;
        }

        case Mode::Regla:
            // 0.24: arrossegant la regla es fa el bucle (enganxat a la graella del projecte).
            if (! reglaBucle && std::abs (e.position.x - reglaX0) > 5.0f) { reglaBucle = true; comencaCanvi(); }
            if (reglaBucle)
            {
                restaura();
                estat.bucleEntre (midi::segons (estat.projecte, tickX (reglaX0)), midi::segons (estat.projecte, tickX (e.position.x)));
                info = "Bucle"_ca;
            }
            else estat.mouCapcal (juce::jmax (0.0, midi::segons (estat.projecte, tickX (e.position.x))), true);
            estat.avisa();
            return;

        case Mode::Requadre:
        {
            if (c == nullptr || e.getDistanceFromDragStart() < 3) return;
            // 0.54: a la vora (o fora) de la graella, la vista es desplaça sola cap a aquella banda
            {
                const auto g = zonaGraella();
                auto vel = [] (float fora) { return fora == 0.0f ? 0.0f : (fora > 0 ? 1.0f : -1.0f) * juce::jmin (60.0f, std::abs (fora) * 0.35f + 3.0f); };
                const float marge = 20.0f;
                const float fx = ara.x > (float) g.getRight() - marge ? ara.x - ((float) g.getRight() - marge) : ara.x < (float) g.getX() + marge ? ara.x - ((float) g.getX() + marge) : 0.0f;
                const float fy = ara.y > (float) g.getBottom() - marge ? ara.y - ((float) g.getBottom() - marge) : ara.y < (float) g.getY() + marge ? ara.y - ((float) g.getY() + marge) : 0.0f;
                bool mou = false;
                if (fx != 0.0f) { iniciVista += (double) vel (fx) / pxPerTick; mou = true; }
                if (fy != 0.0f)
                {
                    const int abans = desplY;
                    desplY = juce::jlimit (0, juce::jmax (0, numFiles() * altNota - g.getHeight()), desplY + (int) vel (fy));
                    mou = mou || desplY != abans;
                }
                if (mou) vistaCanviada();
                inici = { xTick (ancoraTick), ancoraY - (float) desplY };
            }
            const auto r = juce::Rectangle<float> (inici, ara);
            auto dins = midi::notesDins (*c, (long long) std::floor (tickX (r.getX()) - posTicks()), (long long) std::ceil (tickX (r.getRight()) - posTicks()),
                                         toY (r.getBottom()), toY (r.getY()));
            triadesNotes = triadesInici;
            for (int i : dins) if (std::find (triadesNotes.begin(), triadesNotes.end(), i) == triadesNotes.end()) triadesNotes.push_back (i);
            info = juce::String (triadesNotes.size()) + (triadesNotes.size() == 1 ? " nota triada" : " notes triades");
            repaint();
            return;
        }

        case Mode::Decidint:
            if (e.getDistanceFromDragStart() < 5) return;
            mode = Mode::Mou;
            // 1.138: en carril, com els clips de la taula: el primer moviment decideix si va en el temps o amunt i avall. Pujant o
            // baixant notes no es mouen mai del seu lloc (un grup de hihat al ride: només canvia el so).
            eixMou = std::abs (e.position.x - inici.x) > std::abs (e.position.y - inici.y) ? 1 : 2;
            [[fallthrough]];
        case Mode::Mou:
        {
            if (c == nullptr) return;
            restaura();
            triadesNotes = triadesInici;
            const double dT = tickX (e.position.x) - tick0;
            const double iniAbs = enganxa (posTicks() + (double) ini0 + dT);
            const long long dTicks = eixMou == 2 ? 0 : (long long) std::llround (iniAbs - posTicks()) - ini0;
            int dTo = eixMou == 1 ? 0 : toY (e.position.y) - toY (inici.y);
            if (bateria())
            {
                // Drumpad: es mou per files (cada cop va a la fila de sota o de sobre, encara que les notes no siguin seguides).
                const int dF = eixMou == 1 ? 0 : filaY (e.position.y) - filaY (inici.y);
                midi::mou (*clip(), triadesNotes, dTicks, 0, -(long long) std::llround (posTicks()));
                mouFiles (*clip(), triadesNotes, dF);
                midi::encabeix (estat.projecte, *clip());
                const int toAra = toDeFila (juce::jlimit (0, numFiles() - 1, filaDeTo (to0) + dF));
                if (toAra != toSonant && toSonant >= 0) notaOn (toAra, velNova.getValor());
                info = posicioTick (estat.projecte, posTicks() + (double) (ini0 + dTicks))
                     + (triadesNotes.size() > 1 ? " · "_ca + juce::String (triadesNotes.size()) + " cops"_ca : juce::String());
                estat.avisa();
                return;
            }
            if (escalaActiva() && dTo != 0 && triadesNotes.size() > 1)
            {
                // 0.14: un grup en assistit o bloquejat es mou per graus de l'escala: cada nota va on toca dins la
                // tonalitat (algunes pugen o baixen un semitò més o menys que d'altres).
                const auto t = tonalitat();
                const int base = harmonia::aEscala (to0, t) ? to0 : harmonia::ajusta (to0, t);
                const int desti = harmonia::ajusta (juce::jlimit (0, 127, to0 + dTo), t);
                const int graus = harmonia::grausEntre (base, desti, t);
                midi::mou (*clip(), triadesNotes, dTicks, 0, -(long long) std::llround (posTicks()));
                for (int i : triadesNotes)
                {
                    auto& n = clip()->notes[(size_t) i];
                    n.to = harmonia::aEscala (n.to, t) ? harmonia::mouGraus (n.to, t, graus) : juce::jlimit (0, 127, n.to + desti - base);
                }
                midi::ordena (clip()->notes, triadesNotes);
                dTo = desti - to0;
            }
            else
            {
                if (escalaActiva() && dTo != 0) dTo = dToEscala (*clip(), triadesNotes, dTo);   // una nota: només a notes de l'escala
                midi::mou (*clip(), triadesNotes, dTicks, dTo, -(long long) std::llround (posTicks()));
            }
            midi::encabeix (estat.projecte, *clip());
            const int toAra = juce::jlimit (0, 127, to0 + dTo);
            if (toAra != toSonant && toSonant >= 0) notaOn (toAra, velNova.getValor());
            info = txt (midi::nomNota (toAra)) + " · "_ca + posicioTick (estat.projecte, posTicks() + (double) (ini0 + dTicks))
                 + (triadesNotes.size() > 1 ? " · "_ca + juce::String (triadesNotes.size()) + " notes" : juce::String());
            estat.avisa();
            return;
        }

        case Mode::DuradaFi:
        case Mode::DuradaInici:
        {
            if (c == nullptr) return;
            if (eixMou == 0)   // 1.138: agafada per la vora però amunt o avall: es mou de fila, no s'allarga
            {
                if (e.getDistanceFromDragStart() < 3) return;
                eixMou = std::abs (e.position.x - inici.x) >= std::abs (e.position.y - inici.y) ? 1 : 2;
                if (eixMou == 2) { mode = Mode::Mou; mouseDrag (e); return; }
            }
            restaura();
            triadesNotes = triadesInici;
            const double dT = tickX (e.position.x) - tick0;
            if (mode == Mode::DuradaFi)
            {
                const double fiAbs = enganxa (posTicks() + (double) (ini0 + dur0) + dT);
                long long nova = (long long) std::llround (fiAbs - posTicks()) - ini0;
                if (nova < 1) nova = p > 0 ? p : 10;
                midi::canviaDurada (*clip(), triadesNotes, nova - dur0, false, 1);
                ultimaDurada = nova;
                info = "Durada: "_ca + juce::String ((double) nova / ticksPerNegra, 2).replaceCharacter ('.', ',') + " temps";
            }
            else
            {
                const double iniAbs = enganxa (posTicks() + (double) ini0 + dT);
                const long long d = (long long) std::llround (iniAbs - posTicks()) - ini0;
                midi::canviaDurada (*clip(), triadesNotes, d, true, 1);
                info = "Inici: "_ca + posicioTick (estat.projecte, posTicks() + (double) (ini0 + d));
            }
            midi::encabeix (estat.projecte, *clip());
            estat.avisa();
            return;
        }

        case Mode::Dibuixa:
        {
            if (c == nullptr) return;
            restaura();
            if (bateria())
            {
                // Drumpad: arrossegant amb el llapis es pinten cops a cada casella de la graella, a la mateixa fila.
                const long long pd = duradaNova();
                const double iniAbs = posTicks() + (double) ini0;
                const double fiAbs = enganxa (tickX (e.position.x));
                const long long n = (long long) std::floor (std::abs (fiAbs - iniAbs) / (double) pd + 1e-9);
                const long long sentit = fiAbs >= iniAbs ? 1 : -1;
                triadesNotes.clear();
                for (long long k = 0; k <= n; ++k)
                {
                    const long long ini = ini0 + sentit * k * pd;
                    if (ini < 0) break;
                    const bool hiEs = std::any_of (clip()->notes.begin(), clip()->notes.end(), [&] (const Nota& x) { return x.ini == ini && x.to == to0; });
                    if (! hiEs) triadesNotes.push_back (midi::afegeix (*clip(), { ini, pd, to0, velNova.getValor(), 0 }));
                }
                midi::encabeix (estat.projecte, *clip());
                info = juce::String ((int) n + 1) + " cops"_ca;
                estat.avisa();
                return;
            }
            const double fiAbs = tickX (e.position.x);
            const double iniAbs = posTicks() + (double) ini0;
            long long dur = duradaNova();
            if (fiAbs > iniAbs + 2.0 / pxPerTick)
            {
                const double d = fiAbs - iniAbs;
                dur = p > 0 ? (long long) std::ceil (d / (double) p - 1e-9) * p : (long long) std::llround (d);
                dur = juce::jmax (p > 0 ? p : 10LL, dur);
                ultimaDurada = dur;
            }
            notaNova = midi::afegeix (*clip(), { ini0, dur, to0, velNova.getValor(), 0 });
            midi::encabeix (estat.projecte, *clip());
            triadesNotes = { notaNova };
            info = txt (midi::nomNota (to0)) + " · durada "_ca + juce::String ((double) dur / ticksPerNegra, 2).replaceCharacter ('.', ',') + " temps";
            estat.avisa();
            return;
        }

        case Mode::Goma:
        {
            if (c == nullptr) return;
            const auto t = tocA (e.position);
            if (t.nota >= 0)
            {
                midi::esborra (*c, { t.nota });
                canviFet = true;
                triadesNotes.clear();
                info = "Esborrada";
                estat.avisa();
            }
            return;
        }

        case Mode::Velocitat:
        case Mode::LiniaVel:
        {
            if (c == nullptr) return;
            const auto zc = zonaCarril().toFloat().reduced (0.0f, 5.0f);
            auto velY = [&zc] (float y) { return juce::jlimit (1, 127, 1 + juce::roundToInt (126.0f * (zc.getBottom() - y) / zc.getHeight())); };
            if (mode == Mode::Velocitat)
            {
                restaura();
                auto& k = *clip();
                if ((int) velIni.size() != (int) k.notes.size()) return;
                const int n = toc0.nota;
                const bool grup = triadesNotes.size() > 1 && std::find (triadesNotes.begin(), triadesNotes.end(), n) != triadesNotes.end();
                const int v = velY (e.position.y);
                if (grup)
                {
                    const int d = v - velIni[(size_t) n];
                    for (int i : triadesNotes) k.notes[(size_t) i].vel = juce::jlimit (1, 127, velIni[(size_t) i] + d);
                    info = "Velocitat "_ca + (d >= 0 ? "+" : "") + juce::String (d) + " · "_ca + juce::String (triadesNotes.size()) + " notes";
                }
                else
                {
                    k.notes[(size_t) n].vel = v;
                    info = "Velocitat " + juce::String (v);
                }
            }
            else
            {
                // Línia: Maj = recta des d'on s'ha començat (crescendo o diminuendo); si no, a mà alçada.
                const bool recta = e.mods.isShiftDown();
                if (recta) restaura();
                auto& k = *clip();
                const auto a = recta ? inici : ultimVel, b = e.position;
                const float x0 = juce::jmin (a.x, b.x), x1 = juce::jmax (a.x, b.x);
                const bool nomesTriades = ! triadesNotes.empty();
                int tocades = 0;
                for (int i = 0; i < (int) k.notes.size(); ++i)
                {
                    if (nomesTriades && std::find (triadesNotes.begin(), triadesNotes.end(), i) == triadesNotes.end()) continue;
                    const float x = xTick (tickAbs (k.notes[(size_t) i]));
                    if (x < x0 - 2.0f || x > x1 + 2.0f) continue;
                    const float f = x1 - x0 < 1.0f ? 1.0f : (x - a.x) / (b.x - a.x);
                    k.notes[(size_t) i].vel = velY (a.y + (b.y - a.y) * juce::jlimit (0.0f, 1.0f, f));
                    ++tocades;
                }
                if (tocades > 0) canviFet = true;
                ultimVel = e.position;
                info = recta ? "Línia de velocitats (amolla per acabar)"_ca : "Velocitat " + juce::String (velY (e.position.y));
            }
            estat.avisa();
            return;
        }
    }
}

void PianoRoll::mouseUp (const juce::MouseEvent& e)
{
    octavaPremuda = 0;
    if (mode == Mode::Patro)
    {
        const bool deixat = arrossegaPatro && e.x >= ampleTeclat() && e.y >= zonaRegla().getY() && e.y <= zonaPatrons().getBottom();
        arrossegaPatro = false;
        mode = Mode::Res;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        guitarra::TrosPart t;
        if (deixat && partSota (e.position, t))   // 1.137: a la part, tota la part
        {
            const auto id = patroArrossegat;
            posaPatroAPart (t, id, false, [this] (const std::string& i, long long ini, long long dur) { return blocArrossegat (i, ini, dur); });
        }
        else if (deixat) posaPatroA (e.x);
        repaint();
        return;
    }
    if (mode == Mode::Regla && reglaBucle)
    {
        reglaBucle = false;
        mode = Mode::Res;
        acabaCanvi ("Bucle des de l'editor"_ca);
        return;
    }
    switch (mode)
    {
        case Mode::Pad:
            sonaNotes (notesPadPremut, false);
            padPremut = -1;
            break;
        case Mode::Teclat:
            apagaProva();
            break;
        case Mode::Decidint:
            if (! e.mods.isCommandDown() && ! e.mods.isShiftDown() && toc0.nota >= 0) triadesNotes = { toc0.nota };
            canviFet = false;
            apagaProva();
            break;
        case Mode::Mou: case Mode::DuradaFi: case Mode::DuradaInici: case Mode::Dibuixa:
            apagaProva();
            acabaCanvi();
            break;
        case Mode::Goma: case Mode::Velocitat: case Mode::LiniaVel:
            acabaCanvi();
            break;
        case Mode::Requadre:
            if (triadesNotes.empty()) info.clear();
            break;
        case Mode::Res: case Mode::VoraCarril: case Mode::Regla:
            break;
    }
    mode = Mode::Res;
    repaint();
}

void PianoRoll::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (zonaA (e.getPosition()) != Zona::Graella || clip() == nullptr || eina != EinaPR::Fletxa) return;
    const auto t = tocA (e.position);
    if (t.nota >= 0)
    {
        triadesNotes.clear();
        aplica ([t] (Clip& k) { midi::esborra (k, { t.nota }); }, "Nota esborrada");
        return;
    }
    int to = toY (e.position.y);
    if (modeEscala() == ModeEscala::Bloquejat && ! harmonia::aEscala (to, tonalitat()))
    {
        info = "Bloquejat: "_ca + txt (midi::nomNota (to)) + " no és de l'escala"_ca;
        repaint();
        return;
    }
    if (modeEscala() == ModeEscala::Assistit) to = harmonia::ajusta (to, tonalitat());
    const long long ini = enganxaAbs (tickX (e.position.x), true);
    aplica ([this, ini, to] (Clip& k) { triadesNotes = { midi::afegeix (k, { ini, duradaNova(), to, velNova.getValor(), 0 }) }; },
            "Nota nova: " + txt (midi::nomNota (to)));
    sonaBreu (to, velNova.getValor());
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float d = std::abs (w.deltaY) >= std::abs (w.deltaX) ? w.deltaY : w.deltaX;
    if (std::abs (d) < 1.0e-6f) return;
    if (modeGuitarra() && zonaLlista().contains (e.getPosition()))
    {
        desplLlista = juce::jmax (0, desplLlista - juce::roundToInt (d * 130.0f));   // 0.40: la llista de rasgueigs
        repaint (zonaCarril());
        return;
    }
    const auto g = zonaGraella();
    if (e.mods.isCommandDown())
    {
        // Zoom del temps a partir del ratolí (el punt de sota el ratolí no es mou).
        const double t = tickX (e.position.x);
        pxPerTick = juce::jlimit (0.004, 3.0, pxPerTick * (d > 0.0f ? 1.25 : 1.0 / 1.25));
        iniciVista = t - (double) (e.position.x - (float) g.getX()) / pxPerTick;
    }
    else if (e.mods.isAltDown())
    {
        const int to = toY (e.position.y);
        const float rel = e.position.y - yTo (to);
        altNota = juce::jlimit (6, 40, altNota + (d > 0.0f ? 2 : -2));
        desplY = (127 - to) * altNota + (int) rel - (int) (e.position.y - (float) g.getY());
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        iniciVista -= d * 300.0 / pxPerTick;
    else
        desplY -= juce::roundToInt (d * 220.0f);
    desplY = juce::jlimit (0, juce::jmax (0, numFiles() * altNota - g.getHeight()), desplY);
    vistaCanviada();
    repaint();
}

//==============================================================================
// Teclat de l'ordinador
//==============================================================================
bool PianoRoll::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    const int codi = k.getKeyCode();
    const bool cap = ! mods.isAnyModifierKeyDown();
    auto lletra = [codi] (char c) { return codi == c || codi == c + 32; };

    if (clip() != nullptr)
    {
        if (codi == juce::KeyPress::deleteKey || codi == juce::KeyPress::backspaceKey) { esborraTriades(); return true; }
        if (mods.isCommandDown() && lletra ('A')) { triaTotes(); return true; }
        if (mods.isCommandDown() && ! mods.isShiftDown() && lletra ('S')) { desseleccionaTot(); info = "Res triat"; repaint(); return true; }   // 0.31
        if (mods.isCommandDown() && lletra ('C')) { copia (false); return true; }
        if (mods.isCommandDown() && lletra ('X')) { copia (true); return true; }
        if (mods.isCommandDown() && lletra ('V')) { enganxa(); return true; }
        if (mods.isCommandDown() && lletra ('D')) { duplicaTriades(); return true; }
        if (! mods.isCommandDown() && ! mods.isAltDown() && lletra ('Q')) { quantitza (mods.isShiftDown()); return true; }
        if (codi == juce::KeyPress::upKey && ! mods.isCommandDown()) { transposaTriades (mods.isShiftDown() ? 12 : 1); return true; }
        if (codi == juce::KeyPress::downKey && ! mods.isCommandDown()) { transposaTriades (mods.isShiftDown() ? -12 : -1); return true; }
        if (codi == juce::KeyPress::rightKey) { if (mods.isShiftDown()) allargaTriades (1); else mouTriades (1); return true; }
        if (codi == juce::KeyPress::leftKey) { if (mods.isShiftDown()) allargaTriades (-1); else mouTriades (-1); return true; }
        if (cap && lletra ('Z')) { ajustaVista(); return true; }
        if (mods.isShiftDown() && ! mods.isCommandDown() && lletra ('Z')) { zoomTriades(); return true; }
    }
    if (mods.isCommandDown() && lletra ('Z')) { if (onDesfes) onDesfes (mods.isShiftDown()); info = mods.isShiftDown() ? "Refet" : "Desfet"; repaint(); return true; }
    if (mods.isCommandDown() && lletra ('Y')) { if (onDesfes) onDesfes (true); info = "Refet"; repaint(); return true; }
    if (cap && codi >= '1' && codi <= '3') { triaEina ((EinaPR) (codi - '1')); return true; }
    if (codi == juce::KeyPress::escapeKey)
    {
        if (estat.segell.actiu()) { estat.segell = {}; estat.avisa(); info = "Acord descartat"; repaint(); return true; }
        if (! triadesNotes.empty()) { triadesNotes.clear(); triaEina (EinaPR::Fletxa); info.clear(); repaint(); return true; }
        // 0.27: si no hi ha res a cancel·lar, l'Esc global (tanca els editors i torna a la taula de treball)
        if (onTeclaNoUsada) return onTeclaNoUsada (k);
        return true;
    }
    if (codi == juce::KeyPress::pageUpKey) { canviaOctava (1); return true; }
    if (codi == juce::KeyPress::pageDownKey) { canviaOctava (-1); return true; }

    // La resta (Espai, R, Ctrl+S…) la fa l'estudi. Si som en una finestra a part, no hi arriba sola.
    if (desenganxat && onTeclaNoUsada) return onTeclaNoUsada (k);
    return false;
}

bool PianoRoll::keyStateChanged (bool) { return false; }

//==============================================================================
// Dibuix
//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    g.fillAll (tema::fons);
    pintaBarra (g);
    if (clip() == nullptr)
    {
        pintaBuit (g);
        return;
    }
    pintaGraella (g);
    pintaNotes (g);
    pintaRegla (g);
    if (bateria()) pintaNomsBateria (g);
    else
    {
        pintaTeclat (g);
        pintaOctaves (g);
    }
    if (modePads()) pintaPads (g); else pintaCarril (g);
    if (modeGuitarra()) { pintaParts (g); pintaLlista (g); pintaVariacions (g); pintaBlocs (g); pintaPatrons (g); pintaRasgueig (g); }
    else if (liniaRitmes()) { pintaParts (g); pintaRitmes (g); }   // 1.138

    // Vora entre la graella i el carril.
    const auto v = zonaVoraCarril();
    vintage::panell (g, v.toFloat());
    g.setColour (mode == Mode::VoraCarril ? tema::accent : tema::linia2);
    g.fillRect (v.getCentreX() - 18, v.getCentreY() - 1, 36, 2);
    // Racó de baix a l'esquerra.
    g.setColour (tema::lateral);
    g.fillRect (0, baix(), ampleTeclat(), gruix);
}

void PianoRoll::pintaBuit (juce::Graphics& g)
{
    auto r = getLocalBounds().withTrimmedTop (alcadaBarra);
    g.setColour (tema::lateral);
    g.fillRect (r);
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (14.0f));
    g.drawFittedText ("Obre un clip MIDI: doble clic a un clip d'una pista d'instrument, o fes-ne un amb el llapis (2) en una pista d'instrument."_ca,
                      r.reduced (40), juce::Justification::centred, 3);
}

void PianoRoll::pintaBarra (juce::Graphics& g)
{
    auto b = getLocalBounds().removeFromTop (alcadaBarra);
    vintage::panell (g, b.toFloat());
    g.setColour (tema::linia);
    g.fillRect (0, b.getBottom() - 1, getWidth(), 1);
    if (estat.editors.size() > 1 && estat.editorActiu == index)
    {
        // L'editor actiu (el que fa servir el panell d'harmonia): una franja taronja a l'esquerra.
        g.setColour (tema::accent);
        g.fillRect (0, 0, 4, alcadaBarra);
    }

    if (! zonaInfo.isEmpty())
    {
        auto r = zonaInfo;
        juce::String titol = "PIANO ROLL";
        if (const auto* t = const_cast<PianoRoll*> (this)->pista())
            titol = dibuix::utf8 (t->nom) + " · "_ca + dibuix::utf8 (midi::nomInstrument (t->instrument.empty() ? "sinte:lead" : t->instrument));
        if (index >= 0 && index < (int) estat.editors.size() && estat.editors[(size_t) index].bloquejat) titol += " · bloquejat"_ca;
        g.setFont (dibuix::lletra (12.5f, true));
        g.setColour (tema::text);
        const int ampleTitol = juce::jmin (r.getWidth() / 2, 280);
        g.drawFittedText (titol, r.removeFromRight (ampleTitol), juce::Justification::centredRight, 1, 0.8f);
        g.setFont (dibuix::lletra (12.5f));
        g.setColour (info.isNotEmpty() ? tema::accent : tema::suau);
        g.drawFittedText (info.isNotEmpty() ? info : "Ctrl+roda: zoom · Alt+roda: alçada · Maj+roda: de costat · Q: quantitza · Fletxes: mou"_ca,
                          r.reduced (6, 0), juce::Justification::centredLeft, 1, 0.8f);
    }
}

void PianoRoll::pintaGraella (juce::Graphics& g)
{
    const auto zg = zonaGraella();
    const auto* c = clip();
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    const auto& p = estat.projecte;
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (zg);

    // Files: les de les tecles negres, més fosques; fora de l'escala, encara més; la fonamental amb un toc de taronja
    // i les notes de l'acord que sona al capçal, de verd. Línies entre si i mi-fa més marcades.
    std::vector<int> acordAra;
    if (p.ressaltaAcord)
        for (int n : harmonia::notesSonant (p, estat.capcal)) acordAra.push_back (n % 12);
    const int toDalt = toY ((float) zg.getY()), toBaix = toY ((float) zg.getBottom() - 1.0f);
    if (bateria()) pintaFilesBateria (g);
    else for (int to = toBaix; to <= toDalt; ++to)
    {
        const float y = yTo (to);
        juce::Colour fons = midi::esNegra (to) ? juce::Colour (0xff17171c) : juce::Colour (0xff1e1e25);
        fons = colorFila (to, fons, acordAra);
        if (to == sobreTecla) fons = fons.brighter (0.08f);
        g.setColour (fons);
        g.fillRect (juce::Rectangle<float> ((float) zg.getX(), y, (float) zg.getWidth(), (float) altNota));
        const int n = to % 12;
        g.setColour (n == 0 ? tema::linia2 : (n == 5 ? tema::linia : tema::linia.withAlpha (0.45f)));
        g.fillRect (juce::Rectangle<float> ((float) zg.getX(), y + (float) altNota - 1.0f, (float) zg.getWidth(), 1.0f));
    }

    // Fora de la finestra del clip: més fosc.
    const double a = posTicks() + midi::ticks (p, c->inici), b = posTicks() + midi::ticks (p, c->fi);
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillRect (juce::Rectangle<float> ((float) zg.getX(), (float) zg.getY(), juce::jmax (0.0f, xTick (a) - (float) zg.getX()), (float) zg.getHeight()));
    g.fillRect (juce::Rectangle<float> (xTick (b), (float) zg.getY(), juce::jmax (0.0f, (float) zg.getRight() - xTick (b)), (float) zg.getHeight()));

    // Línies verticals: compassos, temps i graella.
    const double tpc = (double) midi::ticksPerCompas (p);
    const long long pg = pas();
    const double t0 = tickX ((float) zg.getX()), t1 = tickX ((float) zg.getRight());
    auto linies = [&] (double interval, juce::Colour color, float gruixLinia)
    {
        if (interval * pxPerTick < 5.0) return;
        for (double k = std::floor (t0 / interval) * interval; k <= t1; k += interval)
        {
            g.setColour (color);
            g.fillRect (juce::Rectangle<float> (xTick (k) - gruixLinia / 2.0f, (float) zg.getY(), gruixLinia, (float) zg.getHeight()));
        }
    };
    if (pg > 0 && pg < ticksPerNegra) linies ((double) pg, tema::linia2.withAlpha (0.45f), 1.0f);
    linies ((double) ticksPerNegra, tema::linia2.withAlpha (0.85f), 1.0f);
    if (! ed::teCanvisTempo (p)) linies (tpc, tema::linia2.brighter (0.35f), 1.5f);
    else   // 0.28: amb el mapa de tempo, compàs a compàs
    {
        const int c0 = juce::jmax (0, (int) std::floor (ed::compasDeSegons (p, juce::jmax (0.0, midi::segons (p, juce::jmax (0.0, t0))))));
        for (int k = c0; k < c0 + 5000; ++k)
        {
            const double tk = midi::ticks (p, ed::segonsDeCompas (p, (double) k));
            if (tk > t1) break;
            g.setColour (tema::linia2.brighter (0.35f));
            g.fillRect (juce::Rectangle<float> (xTick (tk) - 0.75f, (float) zg.getY(), 1.5f, (float) zg.getHeight()));
        }
    }

    // Bucle.
    if (p.bucle.marcat)
    {
        const float xa = xTick (midi::ticks (p, ed::iniciBucle (p))), xb = xTick (midi::ticks (p, ed::fiBucle (p)));
        g.setColour (tema::guitarra.withAlpha (p.bucle.actiu ? 0.06f : 0.03f));
        g.fillRect (juce::Rectangle<float> (xa, (float) zg.getY(), xb - xa, (float) zg.getHeight()));
    }

    // 0.35: fora de la finestra del clip, més fosc (el que hi ha abans i després no és la part que s'edita)
    {
        const float xa = juce::jlimit ((float) zg.getX(), (float) zg.getRight(), xTick (a));
        const float xb = juce::jlimit ((float) zg.getX(), (float) zg.getRight(), xTick (b));
        g.setColour (juce::Colours::black.withAlpha (0.42f));
        if (xa > (float) zg.getX()) g.fillRect (juce::Rectangle<float> ((float) zg.getX(), (float) zg.getY(), xa - (float) zg.getX(), (float) zg.getHeight()));
        if (xb < (float) zg.getRight()) g.fillRect (juce::Rectangle<float> (xb, (float) zg.getY(), (float) zg.getRight() - xb, (float) zg.getHeight()));
    }

    // Vores de la finestra del clip.
    const auto colorPista = t != nullptr ? EstatEstudi::colorPista (*t) : tema::midi;
    g.setColour (colorPista.withAlpha (0.7f));
    g.fillRect (juce::Rectangle<float> (xTick (a) - 1.0f, (float) zg.getY(), 2.0f, (float) zg.getHeight()));
    g.fillRect (juce::Rectangle<float> (xTick (b) - 1.0f, (float) zg.getY(), 2.0f, (float) zg.getHeight()));

    // Notes fantasma: les de les pistes que s'hi han arrossegat (0.10; per defecte, cap), com a referència.
    if (auto* fs = const_cast<PianoRoll*> (this)->fantasmes(); fs != nullptr && ! fs->empty())
    {
        for (int i = 0; i < estat.numPistes(); ++i)
        {
            const auto& pt = p.pistes[(size_t) i];
            const bool totaLaPista = mibase::esMidi (pt) && std::find (fs->begin(), fs->end(), pt.id) != fs->end();
            const auto col = EstatEstudi::colorPista (pt);
            for (int k = 0; k < (int) pt.clips.size(); ++k)
            {
                if (i == pistaEditor() && k == estat.editors[(size_t) index].clip.clip) continue;
                const auto& kc = pt.clips[(size_t) k];
                if (! totaLaPista && std::find (fs->begin(), fs->end(), pt.id + "#" + std::to_string (k)) == fs->end()) continue;
                if (! kc.midi) { pintaOnaFantasma (g, kc, col, t0, t1); continue; }
                if (kc.mut) continue;
                const double pt0 = midi::ticks (p, kc.pos);
                const double w0 = pt0 + midi::ticks (p, kc.inici), w1 = pt0 + midi::ticks (p, kc.fi);
                if (w1 < t0 || w0 > t1) continue;
                for (const auto& n : kc.notes)
                {
                    const double na = pt0 + (double) n.ini;
                    if (na < w0 - 1e-6 || na >= w1) continue;
                    const double nb = juce::jmin (w1, na + (double) n.dur);
                    if (nb < t0 || na > t1) continue;
                    auto r = juce::Rectangle<float> (xTick (na), yTo (n.to) + 1.0f, juce::jmax (2.0f, xTick (nb) - xTick (na)), (float) altNota - 2.0f);
                    g.setColour (col.withAlpha (0.10f));
                    g.fillRoundedRectangle (r, 2.0f);
                    g.setColour (col.withAlpha (0.45f));
                    const float guions[] = { 3.0f, 2.0f };
                    juce::Path pth; pth.addRoundedRectangle (r, 2.0f);
                    juce::Path disc; juce::PathStrokeType (1.0f).createDashedStroke (disc, pth, guions, 2);
                    g.fillPath (disc);
                }
            }
        }
    }

    // Capçal.
    const float xc = xTick (midi::ticks (p, estat.capcal));
    g.setColour (estat.transport >= 2 ? vintage::ledVermell : (estat.transport == 1 ? vintage::ledVerd : tema::text));
    g.fillRect (juce::Rectangle<float> (xc - 0.75f, (float) zg.getY(), 1.5f, (float) zg.getHeight()));
}

void PianoRoll::pintaNotes (juce::Graphics& g)
{
    const auto zg = zonaGraella();
    const auto* c = clip();
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    const auto& p = estat.projecte;
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (zg);

    const auto base = c->rgb != 0 ? juce::Colour (c->rgb) : (t != nullptr ? EstatEstudi::colorPista (*t) : tema::midi);
    auto trep = midi::trepitjades (c->notes);
    if (bateria()) std::fill (trep.begin(), trep.end(), false);   // 0.20: a la bateria els cops sonen sencers: no es trepitgen
    const double a = posTicks() + midi::ticks (p, c->inici), b = posTicks() + midi::ticks (p, c->fi);
    const double t0 = tickX ((float) zg.getX()), t1 = tickX ((float) zg.getRight());
    std::vector<bool> triada (c->notes.size(), false);
    for (int i : triadesNotes) if (i >= 0 && i < (int) triada.size()) triada[(size_t) i] = true;

    for (int i = 0; i < (int) c->notes.size(); ++i)
    {
        const auto& n = c->notes[(size_t) i];
        const double na = tickAbs (n), nb = na + (double) n.dur;
        if (nb < t0 || na > t1) continue;
        const float y = yTo (n.to);
        if (y > (float) zg.getBottom() || y + (float) altNota < (float) zg.getY()) continue;
        auto r = juce::Rectangle<float> (xTick (na), y + 1.0f, juce::jmax (3.0f, xTick (nb) - xTick (na)), (float) altNota - 2.0f);
        const bool fora = na < a - 1e-6 || na >= b;   // fora de la finestra: no sona
        const bool tri = triada[(size_t) i];
        auto col = colorNota (base, n.vel);
        if (fora) col = col.withSaturation (0.1f).withAlpha (0.45f);

        g.setColour (col);
        g.fillRoundedRectangle (r, 2.5f);
        // Barra de velocitat dins la nota.
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRect (juce::Rectangle<float> (r.getX() + 1.5f, r.getBottom() - 3.0f, (r.getWidth() - 3.0f) * (float) n.vel / 127.0f, 1.5f));
        if (trep[(size_t) i])
        {
            // Trepitja una altra nota del mateix to: ratllada i vora vermella.
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (r.toNearestInt());
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 5.0f)
                g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
        }
        g.setColour (tri ? tema::text : (trep[(size_t) i] ? tema::error : col.darker (0.6f)));
        g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, tri ? 2.0f : 1.0f);
        if (sobre.nota == i && mode == Mode::Res)
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 2.5f);
            if (sobre.part != Part::Cos)
            {
                g.setColour (tema::text);
                const float x = sobre.part == Part::Fi ? r.getRight() - 3.0f : r.getX() + 1.0f;
                g.fillRect (juce::Rectangle<float> (x, r.getY() + 1.0f, 2.0f, r.getHeight() - 2.0f));
            }
        }
        if (r.getWidth() > 28.0f && altNota >= 11 && ! bateria())
        {
            g.setColour (juce::Colours::black.withAlpha (0.75f));
            g.setFont (dibuix::lletra (juce::jmin (11.0f, (float) altNota - 3.0f), true));
            g.drawText (txt (midi::nomNota (n.to)), r.reduced (4.0f, 0.0f), juce::Justification::centredLeft, false);
        }
    }

    // Segell: l'acord que es posarà amb un clic.
    if (estat.segell.actiu() && zg.toFloat().contains (ratoli))
    {
        const auto notes = segellA (ratoli);
        const double ini = posTicks() + (double) enganxaAbs (tickX (ratoli.x), true);
        const double dur = (double) (estat.segell.durada > 0 ? estat.segell.durada : duradaNova());
        for (auto& n : estat.segell.rasgueig)   // 0.29: el rasgueig, cop per cop
        {
            auto r = juce::Rectangle<float> (xTick (ini + (double) n.ini), yTo (n.to) + 1.0f,
                                             juce::jmax (3.0f, xTick (ini + (double) (n.ini + n.dur)) - xTick (ini + (double) n.ini)), (float) altNota - 2.0f);
            g.setColour (vintage::ledVerd.withAlpha (0.2f + 0.4f * (float) n.vel / 127.0f));
            g.fillRoundedRectangle (r, 2.0f);
        }
        if (estat.segell.rasgueig.empty())
        for (int n : notes)
        {
            auto r = juce::Rectangle<float> (xTick (ini), yTo (n) + 1.0f, juce::jmax (4.0f, xTick (ini + dur) - xTick (ini)), (float) altNota - 2.0f);
            g.setColour (vintage::ledVerd.withAlpha (0.35f));
            g.fillRoundedRectangle (r, 2.5f);
            g.setColour (vintage::ledVerd);
            g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.5f);
        }
        if (! notes.empty())
        {
            g.setColour (vintage::ledVerd);
            g.setFont (dibuix::lletra (12.0f, true));
            g.drawText (estat.segell.nom, juce::Rectangle<float> (xTick (ini), yTo (notes.back()) - 18.0f, 120.0f, 16.0f), juce::Justification::centredLeft, false);
        }
    }

    // Requadre.
    if (mode == Mode::Requadre && inici.getDistanceFrom (ara) > 3.0f)
    {
        const auto r = juce::Rectangle<float> (inici, ara);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (r);
        g.setColour (tema::text.withAlpha (0.8f));
        g.drawRect (r, 1.0f);
    }
}

void PianoRoll::pintaRegla (juce::Graphics& g)
{
    const auto zr = zonaRegla();
    const auto& p = estat.projecte;
    g.setColour (tema::lateral);
    g.fillRect (zr);
    g.setColour (tema::lateral);
    g.fillRect (0, zr.getY(), ampleTeclat(), zr.getHeight());
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (zr);
    const double tpc = (double) midi::ticksPerCompas (p);
    const double t0 = tickX ((float) zr.getX()), t1 = tickX ((float) zr.getRight());
    const int cada = tpc * pxPerTick < 36.0 ? (tpc * pxPerTick < 12.0 ? 8 : 2) : 1;
    if (p.bucle.marcat && p.bucle.a > p.bucle.de)   // 0.24: el bucle també es veu (i es fa) aquí
    {
        const float xa = xTick (midi::ticks (p, ed::iniciBucle (p))), xb = xTick (midi::ticks (p, ed::fiBucle (p)));
        g.setColour ((p.bucle.actiu ? tema::guitarra : tema::suau).withAlpha (p.bucle.actiu ? 0.35f : 0.18f));
        g.fillRect (juce::Rectangle<float> (xa, (float) zr.getY() + 2.0f, xb - xa, (float) zr.getHeight() - 4.0f));
    }
    g.setFont (dibuix::mono (11.5f));
    const bool mapa = ed::teCanvisTempo (p);   // 0.28: amb el mapa de tempo, compàs a compàs
    auto tickCompas = [&] (long long k) { return mapa ? midi::ticks (p, ed::segonsDeCompas (p, (double) k)) : (double) k * tpc; };
    const long long kIni = mapa ? (long long) std::floor (ed::compasDeSegons (p, juce::jmax (0.0, midi::segons (p, juce::jmax (0.0, t0))))) : (long long) std::floor (t0 / tpc);
    for (long long k = kIni; tickCompas (k) <= t1 && k - kIni < 5000; ++k)
    {
        const float x = xTick (tickCompas (k));
        const int numK = mapa ? ed::tramA (p, ed::segonsDeCompas (p, (double) k) + 1e-6).num : p.compasNum;
        if (k % cada == 0)
        {
            g.setColour (tema::linia2);
            g.fillRect (juce::Rectangle<float> (x, (float) zr.getY() + 4.0f, 1.0f, (float) zr.getHeight() - 4.0f));
            g.setColour (tema::textMig);
            g.drawText (juce::String (ed::numCompas ((int) k)), juce::Rectangle<float> (x + 4.0f, (float) zr.getY(), 50.0f, (float) zr.getHeight()),
                        juce::Justification::centredLeft, false);
        }
        if (ticksPerNegra * pxPerTick > 14.0)
            for (int b = 1; b < numK; ++b)
            {
                g.setColour (tema::linia);
                g.fillRect (juce::Rectangle<float> (xTick (tickCompas (k) + b * ticksPerNegra), (float) zr.getBottom() - 6.0f, 1.0f, 6.0f));
            }
    }
    const float xc = xTick (midi::ticks (p, estat.capcal));
    if (p.ressaltaAcord)
    {
        const auto r = harmonia::reconeix (harmonia::notesSonant (p, estat.capcal));
        if (r.trobat)
        {
            g.setColour (vintage::ledVerd);
            g.setFont (dibuix::lletra (12.0f, true));
            g.drawText (txt (r.nom), juce::Rectangle<float> (xc + 8.0f, (float) zr.getY(), 90.0f, (float) zr.getHeight()), juce::Justification::centredLeft, false);
        }
    }
    juce::Path tri;
    tri.addTriangle (xc - 6.0f, (float) zr.getY() + 6.0f, xc + 6.0f, (float) zr.getY() + 6.0f, xc, (float) zr.getBottom() - 2.0f);
    g.setColour (estat.transport >= 2 ? vintage::ledVermell : (estat.transport == 1 ? vintage::ledVerd : tema::text));
    g.fillPath (tri);
    g.setColour (tema::linia);
    g.fillRect (zr.getX(), zr.getBottom() - 1, zr.getWidth(), 1);
}

void PianoRoll::pintaTeclat (juce::Graphics& g)
{
    const auto zt = zonaTeclat();
    const auto* c = clip();
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (zt);
    g.setColour (juce::Colour (0xff0e0e11));
    g.fillRect (zt);

    // Notes que sonen ara (amb el transport en marxa).
    std::array<bool, 128> sonant {};
    if (estat.transport != 0 && c != nullptr)
    {
        const double ara2 = midi::ticks (estat.projecte, estat.capcal);
        for (auto& n : c->notes)
            if (tickAbs (n) <= ara2 && tickAbs (n) + (double) n.dur > ara2) sonant[(size_t) n.to] = true;
    }

    const int toDalt = toY ((float) zt.getY()), toBaix = toY ((float) zt.getBottom() - 1.0f);
    const float xNegra = (float) zt.getWidth() * 0.62f;
    for (int to = toBaix; to <= toDalt; ++to)
    {
        const float y = yTo (to);
        auto r = juce::Rectangle<float> ((float) zt.getX(), y, (float) zt.getWidth() - 1.0f, (float) altNota);
        const bool negra = midi::esNegra (to);
        const bool premuda = premudes[(size_t) to] || sonant[(size_t) to];
        if (negra)
        {
            g.setColour (juce::Colour (0xffe8e6ee));
            g.fillRect (r);
            auto rn = r.withWidth (xNegra).reduced (0.0f, 0.5f);
            g.setColour (premuda ? tema::accent : (to == sobreTecla ? juce::Colour (0xff3a3a44) : juce::Colour (0xff1c1c22)));
            g.fillRoundedRectangle (rn, 2.0f);
        }
        else
        {
            g.setColour (premuda ? tema::accent.withAlpha (0.85f) : (to == sobreTecla ? juce::Colour (0xffd7dbe6) : juce::Colour (0xffeeedf3)));
            g.fillRect (r);
            const int n = to % 12;
            if (n == 0 || n == 5)
            {
                g.setColour (juce::Colour (0xff9a99a6));
                g.fillRect (juce::Rectangle<float> (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f));
            }
        }
        // Marca de l'escala a la vora dreta de la tecla (taronja: la fonamental).
        {
            const auto t = tonalitat();
            if (harmonia::aEscala (to, t))
            {
                const bool arrel = ((to - t.to) % 12 + 12) % 12 == 0;
                g.setColour (arrel ? tema::accent : juce::Colour (0xff8d8c97));
                g.fillRect (juce::Rectangle<float> (r.getRight() - 4.0f, r.getY() + 1.0f, 3.0f, r.getHeight() - 2.0f));
            }
        }
        if (to % 12 == 0 || (altNota >= 15 && ! negra) || to == sobreTecla)
        {
            g.setColour (to % 12 == 0 ? juce::Colour (0xff222228) : juce::Colour (0xff6b6a76));
            g.setFont (dibuix::lletra (juce::jmin (11.0f, (float) altNota - 1.0f), to % 12 == 0));
            g.drawText (txt (midi::nomNota (to)), r.reduced (4.0f, 0.0f), juce::Justification::centredRight, false);
        }
    }
    g.setColour (tema::linia);
    g.fillRect (zt.getRight() - 1, zt.getY(), 1, zt.getHeight());
}

void PianoRoll::pintaOctaves (juce::Graphics& g)
{
    const auto zt = zonaTeclat();
    juce::Graphics::ScopedSaveState s2 (g);
    g.reduceClipRegion (0, zt.getY(), ampleOctava, zt.getHeight());
    g.setColour (tema::lateral);
    g.fillRect (0, zt.getY(), ampleOctava, zt.getHeight());
    for (int k = 0; k < 2; ++k)
    {
        const bool amunt = k == 0;
        auto r = rectOctava (amunt).toFloat();
        vintage::tecla (g, r, octavaPremuda == (amunt ? 1 : -1), false, tema::accent);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (15.0f, true));
        g.drawText (amunt ? "+" : "-", r, juce::Justification::centred, false);
    }
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (9.5f, true));
    g.drawFittedText ("OCT", rectOctava (false).translated (0, 38).withHeight (16), juce::Justification::centred, 1);
}

void PianoRoll::pintaCarril (juce::Graphics& g)
{
    const auto zc = zonaCarril();
    const auto* c = clip();
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    g.setColour (tema::lateral);
    g.fillRect (0, zc.getY(), ampleTeclat(), zc.getHeight());
    dibuix::pintaEtiquetaSeccio (g, "Velocitat", juce::Rectangle<int> (8, zc.getY() + 4, ampleTeclat() - 10, 16));
    g.setFont (dibuix::lletra (10.5f));
    g.setColour (tema::suau);
    g.drawFittedText ("Maj: línia"_ca, juce::Rectangle<int> (8, zc.getY() + 20, ampleTeclat() - 10, 28), juce::Justification::topLeft, 2);

    g.setColour (juce::Colour (0xff121216));
    g.fillRect (zc);
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (zc);
    const auto zi = zc.toFloat().reduced (0.0f, 5.0f);
    for (int v : { 32, 64, 96, 127 })
    {
        const float y = zi.getBottom() - zi.getHeight() * (float) (v - 1) / 126.0f;
        g.setColour (tema::linia.withAlpha (v == 64 ? 0.8f : 0.4f));
        g.fillRect (juce::Rectangle<float> (zi.getX(), y, zi.getWidth(), 1.0f));
    }
    if (c == nullptr) return;
    const auto base = c->rgb != 0 ? juce::Colour (c->rgb) : (t != nullptr ? EstatEstudi::colorPista (*t) : tema::midi);
    std::vector<bool> triada (c->notes.size(), false);
    for (int i : triadesNotes) if (i >= 0 && i < (int) triada.size()) triada[(size_t) i] = true;
    const double t0 = tickX ((float) zc.getX()) - 100.0, t1 = tickX ((float) zc.getRight());
    // Primer les altres, després les triades i, a sobre de tot, la que es toca (quan n'hi ha diverses al mateix lloc).
    std::vector<int> ordre;
    for (int passada = 0; passada < 3; ++passada)
        for (int i = 0; i < (int) c->notes.size(); ++i)
        {
            const bool sob = i == sobreCarril || (mode == Mode::Velocitat && i == toc0.nota);
            const int grup = sob ? 2 : (triada[(size_t) i] ? 1 : 0);
            if (grup == passada) ordre.push_back (i);
        }
    for (int i : ordre)
    {
        const auto& n = c->notes[(size_t) i];
        const double na = tickAbs (n);
        if (na < t0 || na > t1) continue;
        const float x = xTick (na);
        const float alt = zi.getHeight() * (float) (n.vel - 1) / 126.0f;
        const float ampleNota = xTick (na + (double) n.dur) - x;
        const float w = juce::jlimit (3.0f, 7.0f, ampleNota - 1.0f);
        const bool tri = triada[(size_t) i];
        const bool sob = i == sobreCarril || (mode == Mode::Velocitat && i == toc0.nota);
        g.setColour (tri ? tema::accent : colorNota (base, n.vel));
        g.fillRect (juce::Rectangle<float> (x, zi.getBottom() - alt, w, alt));
        g.fillEllipse (x + w / 2.0f - 3.5f, zi.getBottom() - alt - 3.5f, 7.0f, 7.0f);
        if (sob)
        {
            g.setColour (tema::text);
            g.drawEllipse (x + w / 2.0f - 4.5f, zi.getBottom() - alt - 4.5f, 9.0f, 9.0f, 1.5f);
            g.setFont (dibuix::mono (11.0f));
            g.drawText (juce::String (n.vel), juce::Rectangle<float> (x + 8.0f, zi.getBottom() - alt - 14.0f, 40.0f, 14.0f), juce::Justification::centredLeft, false);
        }
    }
    if (mode == Mode::LiniaVel && ara != inici && juce::ModifierKeys::currentModifiers.isShiftDown())
    {
        g.setColour (tema::text.withAlpha (0.8f));
        g.drawLine (juce::Line<float> (inici, ara), 1.5f);
    }
}


//==============================================================================
// Notes fantasma (0.10)
//==============================================================================
std::vector<std::string>* PianoRoll::fantasmes()
{
    if (index < 0 || index >= (int) estat.editors.size()) return nullptr;
    return &estat.editors[(size_t) index].fantasmes;
}

void PianoRoll::pintaOnaFantasma (juce::Graphics& g, const mibase::Clip& kc, juce::Colour col, double t0, double t1)
{
    // Un clip d'àudio en fantasma (0.12): la seva ona, tènue, sobre tota l'alçada de la graella.
    auto it = estat.ones.find (kc.presa);
    if (it == estat.ones.end() || it->second == nullptr || it->second->maxs.empty()) return;
    const auto& ona = *it->second;
    const auto& p = estat.projecte;
    const auto zg = zonaGraella();
    const double a = juce::jmax (t0, midi::ticks (p, kc.iniciVisible())), b = juce::jmin (t1, midi::ticks (p, kc.fiVisible()));
    if (b <= a) return;
    const float centre = (float) zg.getCentreY(), mig = (float) zg.getHeight() * 0.45f;
    g.setColour (col.withAlpha (0.22f));
    for (int x = (int) xTick (a); x < (int) xTick (b); ++x)
    {
        const double tf = midi::segons (p, tickX ((float) x)) - kc.pos;
        const auto bl = (size_t) juce::jlimit (0.0, (double) ona.maxs.size() - 1, tf * ona.sr / OnaPresa::bloc);
        const float hi = ona.maxs[bl], lo = ona.mins[bl];
        g.fillRect ((float) x, centre - hi * mig, 1.0f, juce::jmax (1.0f, (hi - lo) * mig));
    }
}

void PianoRoll::actualitzaFantasmes()
{
    auto* fs = fantasmes();
    if (fs != nullptr)   // les pistes esborrades ja no hi són
        fs->erase (std::remove_if (fs->begin(), fs->end(), [this] (const std::string& id)
        {
            const auto pista = id.substr (0, id.find ('#'));
            for (auto& t : estat.projecte.pistes) if (t.id == pista) return false;
            return true;
        }), fs->end());
    btFantasmes.setToggleState (sobreFantasmes || estat.triantFantasma == index || (fs != nullptr && ! fs->empty()), juce::dontSendNotification);
}

void PianoRoll::menuFantasmes()
{
    auto* fs = fantasmes();
    if (fs == nullptr) return;
    juce::PopupMenu m;
    m.addSectionHeader ("Notes fantasma de:"_ca);
    int n = 0;
    for (int i = 0; i < estat.numPistes(); ++i)
    {
        const auto& t = estat.projecte.pistes[(size_t) i];
        if (! mibase::esMidi (t)) continue;
        const bool hi = std::find (fs->begin(), fs->end(), t.id) == fs->end() ? false : true;
        m.addItem (100 + i, dibuix::utf8 (t.nom) + (i == pistaEditor() ? " (altres clips)"_ca : juce::String()), true, hi);
        ++n;
    }
    if (n == 0) m.addItem (-1, "No hi ha pistes MIDI"_ca, false);
    m.addSeparator();
    m.addItem (1, "Treu-les totes"_ca, ! fs->empty());
    m.addItem (-1, "Truc: arrossega el nom d'una pista fins a aquest botó"_ca, false);
    juce::Component::SafePointer<PianoRoll> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btFantasmes), [jo] (int r)
    {
        if (jo == nullptr || r <= 0) return;
        auto* f = jo->fantasmes();
        if (f == nullptr) return;
        if (r == 1) f->clear();
        else if (auto* t = jo->estat.pista (r - 100))
        {
            auto it = std::find (f->begin(), f->end(), t->id);
            if (it == f->end()) f->push_back (t->id); else f->erase (it);
        }
        jo->actualitzaFantasmes();
        jo->repaint();
    });
}

//==============================================================================
// Arrossegar acords
//==============================================================================
void PianoRoll::arrossegaAcord (juce::Component& origen, EstatEstudi& estat, const std::vector<int>& notes, const juce::String& nom,
                                long long durada, bool enllaca, std::vector<mibase::Nota> rasgueig)
{
    auto* contenidor = juce::DragAndDropContainer::findParentDragContainerFor (&origen);
    if (contenidor == nullptr || notes.empty()) return;
    estat.segell.notes = notes;
    estat.segell.durada = durada;
    estat.segell.enllaca = enllaca && rasgueig.empty();
    estat.segell.rasgueig = std::move (rasgueig);
    estat.segell.nom = nom;
    estat.segell.perArrossegar = true;
    estat.info = "Deixa " + nom + " al Piano Roll, on vulguis"_ca;
    estat.avisa();

    // La imatge que segueix el ratolí: una etiqueta amb el nom de l'acord.
    juce::Image im (juce::Image::ARGB, 90, 30, true);
    {
        juce::Graphics g (im);
        g.setColour (vintage::ledVerd.withAlpha (0.85f));
        g.fillRoundedRectangle (0.0f, 0.0f, 90.0f, 30.0f, 6.0f);
        g.setColour (juce::Colours::black);
        g.setFont (dibuix::lletra (15.0f, true));
        g.drawText (nom, 0, 0, 90, 30, juce::Justification::centred, true);
    }
    contenidor->startDragging (idArrossegaAcord, &origen, juce::ScaledImage (im), true);
}

bool PianoRoll::isInterestedInDragSource (const SourceDetails& d)
{
    if (d.description.toString().startsWith ("mibase-sample:")) return bateria();
    if (d.description.toString().startsWith (FinestraPatronsBateria::prefixArrossega)) return liniaRitmes();   // 1.138
    if (d.description.toString().startsWith (FinestraPatronsInstrument::prefixArrossega))   // 1.133: un patró de la biblioteca
        return clip() != nullptr && modeGuitarra() && d.description.toString().startsWith (FinestraPatronsInstrument::prefixArrossega + juce::String (tipusEina()) + ":");
    if (d.description.toString().startsWith (prefixArrossegaPista)) return fantasmes() != nullptr;
    return d.description.toString() == idArrossegaAcord && clip() != nullptr && estat.segell.actiu();
}

void PianoRoll::itemDragMove (const SourceDetails& d)
{
    if (d.description.toString().startsWith (prefixArrossegaPista))
    {
        const bool damunt = btFantasmes.getBounds().expanded (8).contains (d.localPosition);
        if (damunt != sobreFantasmes) { sobreFantasmes = damunt; actualitzaFantasmes(); repaint(); }
        return;
    }
    if (d.description.toString().startsWith (FinestraPatronsInstrument::prefixArrossega) || d.description.toString().startsWith (FinestraPatronsBateria::prefixArrossega))
    {
        ara = d.localPosition.toFloat();
        arrossegaPatro = d.localPosition.x >= ampleTeclat() && d.localPosition.y >= zonaRegla().getY() && d.localPosition.y <= zonaPatrons().getBottom();
        repaint();
        return;
    }
    ratoli = d.localPosition.toFloat();
    repaint (zonaGraella().expanded (0, 4));
}

void PianoRoll::itemDragExit (const SourceDetails&)
{
    arrossegaPatro = false;
    ratoli = { -1.0f, -1.0f };
    sobreFantasmes = false;
    actualitzaFantasmes();
    repaint();
}

void PianoRoll::itemDropped (const SourceDetails& d)
{
    if (d.description.toString().startsWith (FinestraPatronsInstrument::prefixArrossega))
    {
        const bool hi = arrossegaPatro;
        arrossegaPatro = false;
        if (hi) posaPatroDeixat (d.description.toString(), d.localPosition);
        repaint();
        return;
    }
    if (d.description.toString().startsWith (FinestraPatronsBateria::prefixArrossega))   // 1.138
    {
        const bool hi = arrossegaPatro;
        arrossegaPatro = false;
        if (hi) posaRitmeDeixat (d.description.toString(), d.localPosition);
        repaint();
        return;
    }
    if (extractor::deixaSiEsSobre (d, *this)) { ratoli = { -1.0f, -1.0f }; repaint(); return; }   // 1.110.3
    if (d.description.toString().startsWith ("mibase-sample:"))
    {
        ratoli = { -1.0f, -1.0f };
        const int fila = filaDeTo (toY ((float) d.localPosition.y));
        if (fila < 0) { info = "Deixa el sample damunt d'una fila"_ca; repaint(); return; }
        if (onSampleAFila) onSampleAFila (fila, juce::File (d.description.toString().fromFirstOccurrenceOf ("mibase-sample:", false, false)));
        repaint();
        return;
    }
    if (d.description.toString().startsWith (prefixArrossegaPista))
    {
        sobreFantasmes = false;
        const auto id = d.description.toString().fromFirstOccurrenceOf (prefixArrossegaPista, false, false).toStdString();
        auto* fs = fantasmes();
        if (fs == nullptr) return;
        if (! btFantasmes.getBounds().expanded (8).contains (d.localPosition))
        {
            info = "Deixa la pista damunt del botó de notes fantasma"_ca;
            repaint();
            return;
        }
        juce::String nom;
        for (auto& t : estat.projecte.pistes) if (t.id == id) nom = dibuix::utf8 (t.nom);
        if (std::find (fs->begin(), fs->end(), id) == fs->end()) fs->push_back (id);
        info = "Notes fantasma de «"_ca + nom + "»"_ca;
        actualitzaFantasmes();
        repaint();
        return;
    }
    const auto p = d.localPosition.toFloat();
    if (modePads() && zonaPads().toFloat().contains (p) && ! estat.segell.acord.empty())
    {
        // 0.92: un acord deixat damunt d'un pad del Chord Pad: el pad passa a ser aquest acord
        const int i = padA (d.localPosition);
        const auto ac = estat.segell.acord;
        estat.segell = {};
        if (i >= 0)
        {
            desaPad (i, ac);
            info = "Pad "_ca + juce::String (i + 1) + ": "_ca + juce::String::fromUTF8 (harmonia::nomPad (harmonia::llegeixAcord (ac)).c_str());
        }
        ratoli = { -1.0f, -1.0f };
        estat.avisa();
        repaint();
        return;
    }
    if (modeGuitarra() && estat.segell.acordBloc.empty() && ! estat.segell.acord.empty())
        estat.segell.acordBloc = estat.segell.acord;   // 0.92: un acord de la pista d'Acords a l'eina de patrons: el bloc amb aquest acord
    if (zonaGraella().toFloat().contains (p) || (modeGuitarra() && zonaBlocs().toFloat().contains (p)))
    {
        if (estat.editorActiu != index) { estat.editorActiu = index; if (onActiu) onActiu(); }
        posaSegell (p, false);
    }
    ratoli = { -1.0f, -1.0f };
    repaint();
}

//==============================================================================
// Chord Pad
//==============================================================================
namespace
{
}

bool PianoRoll::modeGuitarra() const
{
    return modePads() && estat.editors[(size_t) index].patro;
}

juce::Rectangle<int> PianoRoll::zonaLlista() const
{
    return zonaCarril().withTrimmedTop (4).removeFromRight (ampleLlista()).removeFromLeft (ampleColumna()).reduced (4, 0).withTrimmedBottom (4);
}
juce::Rectangle<int> PianoRoll::zonaFilesLlista() const { return zonaLlista().withTrimmedTop (34); }
juce::Rectangle<int> PianoRoll::zonaVariacions() const
{
    return zonaCarril().withTrimmedTop (4).removeFromRight (ampleColumna()).reduced (4, 0).withTrimmedBottom (4);
}
juce::Rectangle<int> PianoRoll::zonaBlocs() const
{
    const auto r = zonaRegla();
    return { r.getX(), r.getBottom() + altPartsEf(), r.getWidth(), altBlocs };
}

//==============================================================================
// 1.137: les parts de la cançó
//==============================================================================
int PianoRoll::altPartsEf() const
{
    if (estat.projecte.parts.empty()) return 0;
    if (liniaRitmes()) return baix() - zonaRegla().getBottom() - altCarrilEf() - 6 - altPatrons - altParts >= 70 ? altParts : 0;   // 1.138
    if (! modeGuitarra()) return 0;
    // si l'editor és molt baix, no hi surt (però deixar un patró a la regla fa el mateix)
    return baix() - zonaRegla().getBottom() - altBlocs - altPatrons - (tipusEina() == 0 ? altRasgueig : 0) - altParts >= 40 ? altParts : 0;
}
juce::Rectangle<int> PianoRoll::zonaParts() const
{
    const auto r = zonaRegla();
    return { r.getX(), r.getBottom(), r.getWidth(), altPartsEf() };
}
bool PianoRoll::sobreParts (juce::Point<float> p) const
{
    const auto r = zonaRegla();
    return p.x >= (float) r.getX() && p.y >= (float) r.getY() && p.y < (float) (r.getBottom() + altPartsEf());
}
bool PianoRoll::partSota (juce::Point<float> p, guitarra::TrosPart& t) const
{
    const auto* c = clip();
    const auto* pt = const_cast<PianoRoll*> (this)->pista();
    if (c == nullptr || pt == nullptr || ! (modeGuitarra() || liniaRitmes()) || ! sobreParts (p)) return false;
    const double k = tickX (p.x) - posTicks();
    for (auto& x : guitarra::trossosPerParts (estat.projecte, *pt, *c))
        if (k >= (double) x.ini && k < (double) (x.ini + x.dur)) { t = x; return true; }
    return false;
}

void PianoRoll::pintaParts (juce::Graphics& g)
{
    const auto z = zonaParts();
    guitarra::TrosPart sota;
    const bool hi = arrossegaPatro && partSota (ara, sota);
    if (z.getHeight() > 0)
    {
        g.setColour (tema::lateral);
        g.fillRect (z.withLeft (0));
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (10.0f, true));
        g.drawText ("PARTS", juce::Rectangle<int> (0, z.getY(), ampleTeclat() - 6, z.getHeight()), juce::Justification::centredRight);
    }
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (z.getUnion (zonaRegla()));
    const auto& p = estat.projecte;
    if (z.getHeight() > 0)
        for (int i = 0; i < (int) p.parts.size(); ++i)
        {
            const auto& x = p.parts[(size_t) i];
            const float x0 = xTick (midi::ticks (p, ed::segonsDeCompas (p, x.de))), x1 = xTick (midi::ticks (p, ed::segonsDeCompas (p, x.a)));
            if (x1 < (float) z.getX() || x0 > (float) z.getRight()) continue;
            const juce::Rectangle<float> r (x0 + 1.0f, (float) z.getY() + 1.0f, juce::jmax (3.0f, x1 - x0 - 2.0f), (float) z.getHeight() - 2.0f);
            g.setColour (dibuix::colorPart (x, i).withAlpha (0.75f));
            g.fillRoundedRectangle (r, 2.5f);
            // el nom, sempre a la vista encara que la part comenci més a l'esquerra
            g.setColour (juce::Colours::black);
            g.setFont (dibuix::lletra (10.5f, true));
            g.drawText (juce::String::fromUTF8 (x.nom.c_str()), r.withLeft (juce::jmax (r.getX(), (float) z.getX())).reduced (5.0f, 0.0f), juce::Justification::centredLeft, true);
        }
    if (hi)
    {
        const float x0 = xTick (posTicks() + (double) sota.ini), x1 = xTick (posTicks() + (double) (sota.ini + sota.dur));
        const auto a = z.getUnion (zonaRegla()).toFloat();
        g.setColour (tema::accent.withAlpha (0.35f));
        g.fillRect (x0, a.getY(), x1 - x0, a.getHeight());
        g.setColour (tema::accent);
        g.drawRect (x0, a.getY(), x1 - x0, a.getHeight(), 2.0f);
    }
}

void PianoRoll::posaPatroAPart (guitarra::TrosPart t, const std::string& id, bool auto_, const std::function<BlocPatro (const std::string&, long long, long long)>& fes)
{
    // auto_: la variació de la part; si no, la que s'ha arrossegat
    t.posa = true;
    std::string posat = id;
    if (auto_ && guitarra::partDe (id) == PartCanco::Original && guitarra::patro (guitarra::idPart (id, t.variacio)) != nullptr) posat = guitarra::idPart (id, t.variacio);
    const auto* p = guitarra::patro (posat);
    const auto nom = p != nullptr ? juce::String::fromUTF8 (p->nom.c_str()) : "Acord sencer"_ca;
    const auto part = juce::String::fromUTF8 (t.nom.c_str());
    int n = 0;
    canviaBlocs ([&] (Clip& k)
    {
        n = guitarra::posaPerParts (estat.projecte, k, { t }, [&] (PartCanco, long long ini, long long dur) { return fes (posat, ini, dur); });
        blocTriat = -1;
    }, "Patró «"_ca + nom + "» a tota la part «"_ca + part + "»"_ca);
    info = n > 0 ? "«"_ca + nom + "» a tota la part «"_ca + part + "»"_ca : "Aquesta part ja té patrons amb cadenat"_ca;
    repaint();
}
juce::Rectangle<int> PianoRoll::zonaPatrons() const
{
    const auto g = zonaGraella();
    return { g.getX(), g.getBottom(), g.getWidth(), altPatronsEf() };
}

//==============================================================================
// 1.138: la línia de patrons de la bateria
//==============================================================================
bool PianoRoll::liniaRitmes() const
{
    return bateria() && clip() != nullptr && baix() - zonaRegla().getBottom() - altCarrilEf() - 6 - altPatrons >= 70;
}
int PianoRoll::blocBatA (juce::Point<int> p) const
{
    const auto* c = clip();
    if (c == nullptr) return -1;
    const double t = tickX ((float) p.x) - posTicks();
    for (int i = 0; i < (int) c->blocsBat.size(); ++i)
        if (const auto& b = c->blocsBat[(size_t) i]; t >= (double) b.ini && t < (double) (b.ini + b.dur)) return i;
    return -1;
}

static juce::String nomRitme (const BlocBateria& b)
{
    return juce::String::fromUTF8 (b.nom.c_str()) + (b.variacio > 0 ? " · "_ca + juce::String::fromUTF8 (mibase::bateria::nomVariacio ((mibase::bateria::Variacio) b.variacio)) : juce::String());
}

void PianoRoll::pintaRitmes (juce::Graphics& g)
{
    const auto z = zonaPatrons();
    g.setColour (tema::lateral);
    g.fillRect (z.withLeft (0));
    g.setColour (tema::linia2);
    g.fillRect (z.getX(), z.getY(), z.getWidth(), 1);
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (10.0f, true));
    g.drawText ("PATRONS", juce::Rectangle<int> (0, z.getY(), ampleTeclat() - 6, z.getHeight()), juce::Justification::centredRight);
    const auto* c = clip();
    const auto* pt = const_cast<PianoRoll*> (this)->pista();
    if (c == nullptr || pt == nullptr) return;
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (z);
    if (c->blocsBat.empty() && ! arrossegaPatro)
    {
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText (altPartsEf() > 0 ? "Doble clic: biblioteca de ritmes. Arrossega'n un aquí (un compàs) o a la part de color de dalt (tota la part)"_ca
                                     : "Doble clic: biblioteca de ritmes. Arrossega'n un aquí, a un compàs"_ca, z.withTrimmedLeft (8), juce::Justification::centredLeft, true);
    }
    const auto color = EstatEstudi::colorPista (*pt);
    for (int i = 0; i < (int) c->blocsBat.size(); ++i)
    {
        const auto& b = c->blocsBat[(size_t) i];
        const float x0 = xTick (posTicks() + (double) b.ini), x1 = xTick (posTicks() + (double) (b.ini + b.dur));
        if (x1 < (float) z.getX() || x0 > (float) z.getRight()) continue;
        const auto r = juce::Rectangle<float> (x0 + 1.0f, (float) z.getY() + 3.0f, juce::jmax (4.0f, x1 - x0 - 2.0f), (float) z.getHeight() - 6.0f);
        g.setColour (color.withAlpha (i == blocBatTriat ? 0.95f : 0.6f));
        g.fillRoundedRectangle (r, 3.0f);
        if (i == blocBatTriat) { g.setColour (tema::text); g.drawRoundedRectangle (r, 3.0f, 1.2f); }
        g.setColour (juce::Colours::black);
        g.setFont (dibuix::lletra (12.0f, true));
        g.drawText (nomRitme (b), r.withLeft (juce::jmax (r.getX(), (float) z.getX())).reduced (6.0f, 0.0f), juce::Justification::centredLeft, true);
    }
    if (arrossegaPatro)
    {
        long long ini = 0, dur = 0;
        guitarra::TrosPart part;
        const bool tota = partSota (ara, part);
        if (tota) { ini = part.ini; dur = part.dur; }
        if (tota || compasA (juce::roundToInt (ara.x), ini, dur))
        {
            const float x0 = xTick (posTicks() + (double) ini), x1 = xTick (posTicks() + (double) (ini + dur));
            g.setColour (tema::accent.withAlpha (0.55f));
            g.fillRoundedRectangle (x0 + 1.0f, (float) z.getY() + 3.0f, x1 - x0 - 2.0f, (float) z.getHeight() - 6.0f, 3.0f);
        }
    }
}

void PianoRoll::obreRitmes()
{
    const auto* c = clip();
    if (c == nullptr || ! bateria()) return;
    if (finestraRitmes == nullptr)
    {
        auto f = std::make_unique<FinestraPatronsBateria>();
        juce::Component::SafePointer<PianoRoll> jo (this);
        f->ticksCompas = [jo] { return jo != nullptr ? (long long) midi::ticksPerCompas (jo->estat.projecte) : 3840LL; };
        f->msPerTick = [jo] { return jo != nullptr ? 60000.0 / (juce::jmax (20.0, edicio::tramA (jo->estat.projecte, jo->estat.capcal).tempo) * (double) ticksPerNegra) : 0.52; };
        f->files = [jo] { auto* t = jo != nullptr ? jo->pista() : nullptr; return t != nullptr ? t->files : std::vector<FilaBateria>(); };
        f->compasCanco = [jo] () -> std::string { return jo != nullptr ? std::to_string (jo->estat.projecte.compasNum) + "/" + std::to_string (jo->estat.projecte.compasDen) : std::string(); };
        f->onEscolta = [jo] (const std::vector<Nota>& notes) { if (jo != nullptr) jo->escoltaNotes (notes); };
        f->onAtura = [jo] { if (jo != nullptr) jo->paraEscolta(); };
        f->onDesfes = [jo] (bool refer) { if (jo != nullptr && jo->onDesfes) jo->onDesfes (refer); };
        f->parts = [jo] () -> std::vector<guitarra::TrosPart>
        {
            if (jo == nullptr || jo->clip() == nullptr || jo->pista() == nullptr) return {};
            return guitarra::trossosPerParts (jo->estat.projecte, *jo->pista(), *jo->clip());
        };
        f->onPosa = [jo] (const mibase::bateria::PatroBat& p, mibase::bateria::Variacio v, unsigned capes, int on) { return jo != nullptr ? jo->posaRitme (p.num, (int) v, capes, on) : juce::String(); };
        f->onPosaParts = [jo] (int num, unsigned capes, const std::vector<guitarra::TrosPart>& v) { return jo != nullptr ? jo->posaRitmeParts (num, capes, v) : juce::String(); };
        f->comenca();
        finestraRitmes = std::make_unique<FinestraRitmesFlotant> (std::move (f), [jo] { if (jo != nullptr) jo->finestraRitmes.reset(); });
    }
    if (blocBatTriat >= 0 && blocBatTriat < (int) c->blocsBat.size())
        finestraRitmes->panell->mostra (c->blocsBat[(size_t) blocBatTriat].num, c->blocsBat[(size_t) blocBatTriat].variacio);
    else finestraRitmes->panell->refresca();
    finestraRitmes->toFront (true);
}

void PianoRoll::posaRitmeA (int num, int variacio, unsigned capes, long long ini, long long dur, const juce::String& on)
{
    namespace bt = mibase::bateria;
    const auto* p = bt::patroBat (num);
    const auto* t = pista();
    if (p == nullptr || t == nullptr || clip() == nullptr) return;
    const auto files = t->files;
    const auto tc = midi::ticksPerCompas (estat.projecte);
    const juce::String nom = juce::String::fromUTF8 (p->nom);
    int n = 0;
    canviaBlocs ([&] (Clip& k)
    {
        n = bt::posaBloc (k, *p, (bt::Variacio) variacio, capes, files, tc, ini, ini + dur);
        blocBatTriat = -1;
        for (int i = 0; i < (int) k.blocsBat.size(); ++i) if (k.blocsBat[(size_t) i].ini == ini) blocBatTriat = i;
    }, "Ritme «"_ca + nom + "» "_ca + on);
    if (n == 0) info = "No s'ha posat res: la pista no té cap fila per a aquestes capes"_ca;
}

juce::String PianoRoll::posaRitme (int num, int variacio, unsigned capes, int on)
{
    const auto* c = clip();
    const auto* p = mibase::bateria::patroBat (num);
    if (c == nullptr || p == nullptr || ! bateria()) return "Obre un clip al Drumpad (doble clic al clip)"_ca;
    const auto tc = midi::ticksPerCompas (estat.projecte);
    const long long a = juce::jmax (0LL, (long long) std::llround (midi::ticks (estat.projecte, c->iniciVisible()) - posTicks()));
    const long long b = std::llround (midi::ticks (estat.projecte, c->fiVisible()) - posTicks());
    long long ini = a, dur = b - a;
    juce::String onText = "a tot el clip"_ca;
    if (on == 3)
    {
        if (blocBatTriat < 0 || blocBatTriat >= (int) c->blocsBat.size()) return "Tria primer un bloc de la línia Patrons (un clic)"_ca;
        ini = c->blocsBat[(size_t) blocBatTriat].ini;
        dur = c->blocsBat[(size_t) blocBatTriat].dur;
        onText = "al bloc triat"_ca;
    }
    else if (on != 0)
    {
        long long i0 = 0, d0 = 0;
        const double t = midi::ticks (estat.projecte, estat.capcal);
        if (! compasDeTick (t, i0, d0) || i0 + d0 <= a || i0 >= b) return "Posa el capçal dins del clip"_ca;
        ini = juce::jmax (a, i0);
        dur = juce::jmin (b, ini + (on == 1 ? 4 : 8) * tc) - ini;
        onText = "a partir del capçal"_ca;
    }
    if (dur <= 0) return {};
    posaRitmeA (num, variacio, capes, ini, dur, onText);
    return "Posat "_ca + onText + ": "_ca + juce::String::fromUTF8 (p->nom) + ". Els cops fets a mà damunt d'un patró es queden"_ca;
}

juce::String PianoRoll::posaRitmeParts (int num, unsigned capes, const std::vector<guitarra::TrosPart>& v)
{
    namespace bt = mibase::bateria;
    const auto* p = bt::patroBat (num);
    const auto* t = pista();
    if (p == nullptr || t == nullptr || clip() == nullptr || ! bateria()) return "Obre un clip al Drumpad (doble clic al clip)"_ca;
    const auto files = t->files;
    const auto tc = midi::ticksPerCompas (estat.projecte);
    const juce::String nom = juce::String::fromUTF8 (p->nom);
    int n = 0;
    canviaBlocs ([&] (Clip& k)
    {
        n = guitarra::posaPerParts (estat.projecte, k, v, [&] (Clip& x, PartCanco q, long long ini, long long fi) { return bt::posaBloc (x, *p, (bt::Variacio) (int) q, capes, files, tc, ini, fi); });
        blocBatTriat = -1;
    }, "Ritme «"_ca + nom + "» per parts"_ca);
    return "Posat: "_ca + nom + " a "_ca + juce::String (n) + (n == 1 ? " part"_ca : " parts"_ca) + ". Ctrl+Z ho desfà tot"_ca;
}

void PianoRoll::posaRitmeDeixat (const juce::String& descripcio, juce::Point<int> on)
{
    const auto t = juce::StringArray::fromTokens (descripcio, ":", {});   // mibase-ritme:variació:capes:número
    if (t.size() < 4 || clip() == nullptr) return;
    const int num = t[3].getIntValue();
    int var = juce::jlimit (0, mibase::bateria::numVariacions - 1, t[1].getIntValue());
    const auto capes = (unsigned) t[2].getIntValue();
    preferits::usat (FinestraPatronsBateria::idDe (num));
    if (guitarra::TrosPart part; partSota (on.toFloat(), part))   // tota la part, amb la seva variació si no se n'ha triat cap altra
    {
        if (var == 0) var = (int) part.variacio;
        part.posa = true;
        if (var < numPartsCanco) { part.variacio = (PartCanco) var; posaRitmeParts (num, capes, { part }); }
        else posaRitmeA (num, var, capes, part.ini, part.dur, {});   // «Sense tall» no és cap part
        info = "Ritme a tota la part «"_ca + juce::String::fromUTF8 (part.nom.c_str()) + "»"_ca;
        return;
    }
    long long ini = 0, dur = 0;
    if (compasA (on.x, ini, dur)) posaRitmeA (num, var, capes, ini, dur, "a "_ca + posicioTick (estat.projecte, posTicks() + (double) ini));
}

void PianoRoll::menuRitme (int quin, long long ini, long long dur)
{
    namespace bt = mibase::bateria;
    const auto* c = clip();
    if (c == nullptr) return;
    juce::PopupMenu m;
    m.addItem (1, quin >= 0 ? "Canvia el ritme…"_ca : "Biblioteca de ritmes…"_ca);
    if (quin >= 0)
    {
        const auto& b = c->blocsBat[(size_t) quin];
        juce::PopupMenu v;
        for (int i = 0; i < bt::numVariacions; ++i) v.addItem (10 + i, juce::String::fromUTF8 (bt::nomVariacio ((bt::Variacio) i)), true, b.variacio == i);
        m.addSubMenu ("Variació"_ca, v, bt::patroBat (b.num) != nullptr && b.nom.find (" + ") == std::string::npos);
    }
    m.addSeparator();
    m.addItem (2, "Desa aquests compassos com a ritme meu…"_ca);
    if (quin >= 0) { m.addSeparator(); m.addItem (3, "Treu el patró (els cops fets a mà es queden)"_ca); }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo = juce::Component::SafePointer<PianoRoll> (this), quin, ini, dur] (int r)
    {
        if (jo == nullptr || r <= 0 || jo->clip() == nullptr) return;
        const auto& v = jo->clip()->blocsBat;
        if (quin >= (int) v.size()) return;
        jo->blocBatTriat = quin;
        if (r == 1) jo->obreRitmes();
        else if (r == 2) jo->desaRitme (ini, quin >= 0 ? dur : dur * 4);
        else if (r == 3) jo->canviaBlocs ([&] (Clip& k) { bt::treuBloc (k, quin); jo->blocBatTriat = -1; }, "Ritme tret"_ca);
        else if (r >= 10) { const auto b = v[(size_t) quin]; jo->posaRitmeA (b.num, r - 10, b.capes, b.ini, b.dur, "· "_ca + juce::String::fromUTF8 (bt::nomVariacio ((bt::Variacio) (r - 10)))); }
    });
}

void PianoRoll::desaRitme (long long ini, long long dur)
{
    namespace bt = mibase::bateria;
    const auto* c = clip();
    const auto* t = pista();
    if (c == nullptr || t == nullptr) return;
    const auto& p = estat.projecte;
    if (p.compasDen != 4 || (p.compasNum != 4 && p.compasNum != 3)) { info = "De moment només es poden desar ritmes de 4/4 i de 3/4"_ca; repaint(); return; }
    const auto tc = midi::ticksPerCompas (p);
    const int compassos = juce::jlimit (1, 4, (int) ((dur + tc / 2) / tc)), caselles = p.compasNum * 4, temps = p.compasNum;
    const auto g = bt::graellaDeNotes (c->notes, t->files, ini, compassos, tc, caselles);
    if (bt::capesDe (g) == 0) { info = "Aquests compassos no tenen cap cop de bateria"_ca; repaint(); return; }
    dialegRitme = std::make_unique<DialegText> ("Desa el ritme"_ca,
        "Es desen "_ca + juce::String (compassos) + (compassos == 1 ? " compàs"_ca : " compassos"_ca) + ", a setzenes, i el trobaràs a «Meus» amb les seves variacions."_ca, "Desa'l"_ca,
        [] (const juce::String& n) -> juce::String
        {
            if (n.trim().isEmpty()) return "Escriu un nom."_ca;
            if (ritmesPropis::existeix (n)) return "Ja tens un ritme amb aquest nom."_ca;
            return {};
        },
        [jo = juce::Component::SafePointer<PianoRoll> (this), g, caselles, temps] (const juce::String& n)
        {
            if (jo == nullptr) return;
            const bool be = ritmesPropis::afegeix (n, g, caselles, temps) != 0;
            jo->info = be ? "Ritme «"_ca + n.trim() + "» desat: és a «Meus»"_ca : "No s'ha pogut escriure el fitxer dels ritmes"_ca;
            if (jo->finestraRitmes != nullptr) jo->finestraRitmes->panell->refresca();
            jo->repaint();
        });
    DialegText::mostra (*this, dialegRitme);
}

//==============================================================================
// 1.134: la línia del rasgueig
//==============================================================================
bool PianoRoll::rasgueigVisible() const
{
    return modeGuitarra() && tipusEina() == 0 && baix() - zonaRegla().getBottom() - altBlocs - altPatrons - altRasgueig >= 50;   // (la línia de les parts surt només si, a més, hi cap)
}

/** Cada quant hi ha una casella: les corxeres (o les semicorxeres i els tresets, si el patró ja en fa). */
long long PianoRoll::pasPrincipal (const BlocPatro& b)
{
    if (b.passos.empty() || b.pasTicks <= 0) return 480;
    return b.pasTicks > 480 && b.pasTicks % 480 == 0 ? 480 : b.pasTicks;
}

static constexpr float margeFletxa = 8.0f;   // la fletxa va just després de la ratlla del seu temps

bool PianoRoll::casellaRasgueig (juce::Point<float> p, CasellaRasgueig& c) const
{
    const auto* k = clip();
    if (k == nullptr || ! rasgueigVisible()) return false;
    c.bloc = blocA (p.toInt());
    if (c.bloc < 0) return false;
    const auto& b = k->blocs[(size_t) c.bloc];
    if (! b.tipus.empty()) return false;
    const long long pas = pasPrincipal (b), fiBloc = b.ini + b.dur;
    if ((float) pas * pxPerTick < 7.0f) return false;   // massa lluny per encertar-ne un
    const long long t = juce::jlimit (b.ini, fiBloc - 1, (long long) std::llround (tickX (p.x) - posTicks()));
    if (! compasDeTick (posTicks() + (double) t, c.ini, c.dur)) return false;
    const long long a = juce::jmax (c.ini, b.ini), f = juce::jmin (c.ini + c.dur, fiBloc);
    const double rel = juce::jmax (0.0, tickX (p.x - margeFletxa) - posTicks() - (double) a);
    // la casella més propera; entre dues corxeres, si hi ha prou lloc, la semicorxera
    long long r = std::llround (rel / (double) pas) * pas;
    const bool mig = pas == 480 && 240.0 * pxPerTick >= 12.0 && std::abs (rel - (double) r) > 0.32 * (double) pas;
    if (mig) r = (long long) std::floor (rel / (double) pas) * pas + 240;
    while (r > 0 && a + r >= f) r -= pas;
    c.tick = a + r;
    const auto v = guitarra::passosTram (b, a, f - a);
    const long long seu = b.passos.empty() || b.pasTicks <= 0 ? 480 : b.pasTicks;
    c.pas = r % seu == 0 && (size_t) (r / seu) < v.size() ? v[(size_t) (r / seu)] : guitarra::Pas {};
    const long long unitat = mig ? 240 : pas;
    c.nouAmunt = (((a - c.ini + r) % 960) / unitat) % 2 != 0;   // avall als temps, amunt entremig
    return true;
}

void PianoRoll::posaCop (const CasellaRasgueig& c, const guitarra::Pas& nou, const juce::String& text)
{
    const auto* k = clip();
    if (k == nullptr || c.bloc < 0 || c.bloc >= (int) k->blocs.size()) return;
    if (k->blocs[(size_t) c.bloc].fix)
    {
        info = "Aquest patró té el cadenat posat: botó dret al nom per desbloquejar-lo"_ca;
        repaint();
        return;
    }
    canviaBlocs ([&] (Clip& x) { blocTriat = guitarra::canviaCop (x, c.bloc, c.ini, c.dur, c.tick, nou); }, text);
}

void PianoRoll::menuCop (const CasellaRasgueig& c)
{
    using namespace mibase::guitarra;
    const bool hi = c.pas.cop != Cop::Res || c.pas.dit != Dit::Cap;
    const auto cap = sentit (c.pas);
    const bool avall = cap == Cop::Avall || cap == Cop::MutAvall, amunt = cap == Cop::Amunt || cap == Cop::MutAmunt;
    const bool mut = c.pas.cop == Cop::MutAvall || c.pas.cop == Cop::MutAmunt;
    juce::PopupMenu m;
    m.addSectionHeader ("Aquest cop (només en aquest compàs)"_ca);
    m.addItem (1, "Avall", true, avall);
    m.addItem (2, "Amunt", true, amunt);
    m.addSeparator();
    m.addItem (3, "Accent", true, hi && c.pas.accent);
    m.addItem (4, "Fluix", true, hi && c.pas.suau);
    m.addItem (5, "Palm mute", true, hi && c.pas.tec == Tecnica::Palm);
    m.addItem (6, "Cordes apagades", true, mut);
    m.addSeparator();
    m.addItem (7, "Silenci (talla el so aquí)"_ca, true, c.pas.cop == Cop::Silenci);
    m.addItem (8, "Treu el cop", hi);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo = juce::Component::SafePointer<PianoRoll> (this), c, hi] (int r)
    {
        if (jo == nullptr || r <= 0) return;
        auto p = c.pas;
        if (r == 7 || r == 8)
        {
            p = {};
            if (r == 7) p.cop = Cop::Silenci;
            jo->posaCop (c, p, r == 7 ? "Silenci al rasgueig"_ca : "Cop tret"_ca);
            return;
        }
        if (! hi || p.cop == Cop::Silenci) { p = {}; p.cop = c.nouAmunt ? Cop::Amunt : Cop::Avall; }
        p.dit = Dit::Cap;
        if (p.cop == Cop::Res) p.cop = c.nouAmunt ? Cop::Amunt : Cop::Avall;
        const bool m = p.cop == Cop::MutAvall || p.cop == Cop::MutAmunt, am = p.cop == Cop::Amunt || p.cop == Cop::MutAmunt;
        if (r == 1) p.cop = m ? Cop::MutAvall : Cop::Avall;
        else if (r == 2) p.cop = m ? Cop::MutAmunt : Cop::Amunt;
        else if (r == 3) { p.accent = ! p.accent; if (p.accent) p.suau = false; }
        else if (r == 4) { p.suau = ! p.suau; if (p.suau) p.accent = false; }
        else if (r == 5) { p.tec = p.tec == Tecnica::Palm ? Tecnica::Obert : Tecnica::Palm; p.cop = am ? Cop::Amunt : Cop::Avall; }
        else if (r == 6) { p.cop = m ? (am ? Cop::Amunt : Cop::Avall) : (am ? Cop::MutAmunt : Cop::MutAvall); p.tec = Tecnica::Obert; }
        jo->posaCop (c, p, "Cop canviat"_ca);
    });
}

void PianoRoll::pintaRasgueig (juce::Graphics& g)
{
    namespace gt = mibase::guitarra;
    const auto* c = clip();
    if (c == nullptr || ! rasgueigVisible()) return;
    const auto z = zonaRasgueig();
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (10.0f, true));
    g.drawText ("RASGUEIG", juce::Rectangle<int> (0, z.getY(), ampleTeclat() - 6, z.getHeight()), juce::Justification::centredRight);
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (z);
    const float y0 = (float) z.getY(), h = (float) z.getHeight() - 4.0f, yc = y0 + h * 0.5f;
    CasellaRasgueig sobre;
    const bool hiSoc = z.toFloat().contains (ratoli) && ! arrossegaPatro && casellaRasgueig (ratoli, sobre);
    for (int i = 0; i < (int) c->blocs.size(); ++i)
    {
        const auto& b = c->blocs[(size_t) i];
        if (! b.tipus.empty()) continue;
        const float x0 = xTick (posTicks() + (double) b.ini), x1 = xTick (posTicks() + (double) (b.ini + b.dur));
        if (x1 < (float) z.getX() || x0 > (float) z.getRight()) continue;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (x0 + 1.0f, y0, x1 - x0 - 2.0f, h);
        const long long pas = pasPrincipal (b), seu = b.passos.empty() || b.pasTicks <= 0 ? 480 : b.pasTicks;
        const float w = (float) ((double) pas * pxPerTick);
        const auto v = guitarra::passosTram (b, b.ini, juce::jmin (b.dur, seu * 64));   // el patró sencer (com a molt 64 passos)
        const auto cicle = b.passos.empty() || b.pasTicks <= 0 ? 0LL : (long long) gt::llegeixPassos (b.passos).size();
        const float apagat = b.silenciat || b.fix ? 0.45f : 1.0f;
        for (long long t = 0; t < b.dur; t += pas)
        {
            const float xt = xTick (posTicks() + (double) (b.ini + t));
            if (xt > (float) z.getRight()) break;
            if (xt + w < (float) z.getX()) continue;
            const bool temps = t % 960 == 0;
            if (temps || w >= 14.0f)
            {
                g.setColour (juce::Colours::white.withAlpha (temps ? 0.16f : 0.06f));
                g.fillRect (xt, y0, 1.0f, h);
            }
            gt::Pas x;
            if (t % seu == 0)
            {
                const long long q = t / seu;
                const auto k = (size_t) (cicle > 0 ? q % cicle : q);
                if (k < v.size() && (cicle > 0 || q == 0)) x = v[k];
            }
            const float cx = xt + juce::jmin (margeFletxa, juce::jmax (1.5f, w * 0.5f));
            const bool aquest = hiSoc && sobre.bloc == i && sobre.tick == b.ini + t;
            const bool avall = x.cop == gt::Cop::Avall || x.cop == gt::Cop::MutAvall, amunt = x.cop == gt::Cop::Amunt || x.cop == gt::Cop::MutAmunt;
            const bool mut = x.cop == gt::Cop::MutAvall || x.cop == gt::Cop::MutAmunt, palm = x.tec == gt::Tecnica::Palm;
            if (aquest)
            {
                g.setColour (juce::Colours::white.withAlpha (0.12f));
                g.fillRoundedRectangle (cx - 7.0f, y0 + 1.0f, 14.0f, h - 2.0f, 3.0f);
            }
            const auto col = (mut ? tema::textMig : palm ? tema::accent : tema::guitarra).withMultipliedAlpha ((x.suau ? 0.6f : 1.0f) * apagat);
            g.setColour (col);
            if (x.dit != gt::Dit::Cap)
            {
                static const char* const dits[] = { "", "P", "P2", "I", "M", "A", "Pk", "PA", "T", "Rg" };
                g.setFont (dibuix::lletra (x.accent ? 13.0f : 11.5f, x.accent));
                g.drawText (dits[std::clamp ((int) x.dit, 0, 9)], juce::Rectangle<float> (cx - 9.0f, y0, 18.0f, h), juce::Justification::centred);
            }
            else if (avall || amunt)
            {
                const float llarg = h * (x.accent ? 0.86f : x.suau ? 0.48f : 0.68f) * (x.abast != gt::Abast::Totes ? 0.7f : 1.0f);
                const float gruix2 = x.accent ? 2.8f : x.suau ? 1.3f : 1.9f;
                if (w < 11.0f) g.fillRect (cx - 1.0f, avall ? y0 + 2.0f : y0 + h - 2.0f - llarg, juce::jmin (gruix2, w - 1.0f), llarg);   // de lluny: ratlletes
                else
                {
                    const float ya = yc - llarg * 0.5f, yb = yc + llarg * 0.5f, cap = juce::jmin (w * 0.42f, 6.5f) + gruix2;
                    g.drawArrow ({ cx, avall ? ya : yb, cx, avall ? yb : ya }, gruix2, cap, cap * 0.85f);
                    if (mut)
                    {
                        g.setColour (tema::text.withMultipliedAlpha (apagat));
                        g.drawLine (cx - 3.5f, yc - 3.5f, cx + 3.5f, yc + 3.5f, 1.4f);
                        g.drawLine (cx - 3.5f, yc + 3.5f, cx + 3.5f, yc - 3.5f, 1.4f);
                    }
                }
            }
            else if (x.cop == gt::Cop::Silenci)
            {
                g.setColour (tema::textMig.withMultipliedAlpha (apagat));
                g.fillRect (cx - 4.0f, yc - 1.0f, 8.0f, 2.0f);
            }
            else if (w >= 9.0f)
            {
                g.setColour (tema::suau.withAlpha (0.7f * apagat));
                g.fillEllipse (cx - 1.5f, yc - 1.5f, 3.0f, 3.0f);
            }
        }
        // on aniria el cop nou
        if (hiSoc && sobre.bloc == i && sobre.pas.cop == gt::Cop::Res && sobre.pas.dit == gt::Dit::Cap && ! b.fix)
        {
            const float cx = xTick (posTicks() + (double) sobre.tick) + juce::jmin (margeFletxa, juce::jmax (1.5f, w * 0.5f)), l = h * 0.34f;
            g.setColour (tema::guitarra.withAlpha (0.45f));
            g.drawArrow ({ cx, sobre.nouAmunt ? yc + l : yc - l, cx, sobre.nouAmunt ? yc - l : yc + l }, 1.9f, 7.0f, 6.0f);
        }
    }
}

std::string PianoRoll::patroBase() const
{
    const auto on = rasgueigPads.rfind ('~');
    return on == std::string::npos ? rasgueigPads : rasgueigPads.substr (0, on);
}

bool PianoRoll::segueixAcords() const
{
    // El que val per al clip de l'editor: la pista segueix la pista d'Acords i aquest clip no se n'ha desmarcat (0.46).
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    const auto* c = clip();
    return t != nullptr && t->segueixAcords && (c == nullptr || ! c->acordsPropis);
}

int PianoRoll::velRasgueig() const { return juce::jmax (30, velNova.getValor() - 12); }   // els accents pugen fins a +32

std::vector<int> PianoRoll::cordesDeProva() const
{
    if (! notesPadPremut.empty()) return notesPadPremut;
    const auto af = afinat();
    return guitarra::notes (harmonia::llegeixAcord (ambForma() && formaGuitarra != guitarra::Forma::Oberts ? "A" : af.quina == 1 ? "D" : "C"), ambForma() ? formaGuitarra : guitarra::Forma::Oberts, af);
}

std::vector<const guitarra::Patro*> PianoRoll::patronsLlista() const
{
    // Els rasgueigs del mateix grup que el triat (o els bàsics).
    const auto* triat = guitarra::patro (rasgueigPads);
    std::vector<const guitarra::Patro*> v;
    if (modeBaix())   // 1.121
    {
        const std::string gp = triat != nullptr && triat->baix ? triat->grup : guitarra::patronsBaix().back().grup;
        for (auto& p : guitarra::patronsBaix()) if (p.grup == gp && (! amagats::es (p.id) || p.id == rasgueigPads)) v.push_back (&p);
        return v;
    }
    if (modePiano())   // 0.47
    {
        const std::string gp = triat != nullptr && triat->piano ? triat->grup : guitarra::patronsPiano().front().grup;
        for (auto& p : guitarra::patronsPiano()) if (p.grup == gp && (! amagats::es (p.id) || p.id == rasgueigPads)) v.push_back (&p);
        return v;
    }
    const std::string grup = triat != nullptr ? triat->grup : guitarra::patrons().front().grup;
    for (auto& p : guitarra::propis()) if (p.grup == grup && p.de.empty()) v.push_back (&p);
    for (auto& p : guitarra::patrons()) if (p.grup == grup && (! amagats::es (p.id) || p.id == rasgueigPads)) v.push_back (&p);   // 1.127
    return v;
}

void PianoRoll::pintaLlista (juce::Graphics& g)
{
    // 0.53: la columna de l'esquerra són les parts de la cançó del patró triat (Original, Estrofa, Pont, Tornada, C).
    if (clip() == nullptr) return;
    const auto z = zonaFilesLlista();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (z.toFloat(), 4.0f);
    const auto v = partsColumna();
    const bool propia = guitarra::arrelDe (rasgueigPads) != rasgueigPads.substr (0, rasgueigPads.find ('~'));   // una variació pròpia: cap part
    const int triada = propia ? -1 : (int) guitarra::partDe (rasgueigPads);
    for (int i = 0; i < (int) v.size(); ++i)
    {
        const int hf = altFilaParts();
        const auto f = juce::Rectangle<int> (z.getX(), z.getY() + i * hf, z.getWidth(), hf).reduced (3, 2);
        if (f.getBottom() > z.getBottom()) break;
        const bool triat = i == triada;
        g.setColour (triat ? tema::accent.withAlpha (0.45f) : tema::accent.withAlpha (0.16f));
        g.fillRoundedRectangle (f.toFloat(), 3.0f);
        g.setColour (triat ? tema::text : tema::textMig);
        g.setFont (dibuix::lletra (11.5f, triat));
        g.drawText (juce::String::fromUTF8 (nomPart ((PartCanco) i)), f.withTrimmedLeft (6).withWidth (74), juce::Justification::centredLeft, true);
        g.setColour (triat ? tema::text : tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText (juce::String::fromUTF8 (v[(size_t) i].dibuix.c_str()), f.withTrimmedLeft (82).withTrimmedRight (4), juce::Justification::centredLeft, true);
    }
}

void PianoRoll::pintaVariacions (juce::Graphics& g)
{
    // 0.53: la columna de la dreta són les variacions de la part triada (més ple, més buit, apagats… o, al piano, arpegi,
    // doble, 8va…) i les variacions pròpies del patró (desades des de l'editor).
    if (clip() == nullptr) return;
    auto z = zonaVariacions();
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (10.5f, true));
    const auto zt = z.removeFromTop (28).withTrimmedLeft (4);
    if (titolVariacions()) g.drawText ("VARIACIONS", zt, juce::Justification::centredLeft);
    z.removeFromTop (6);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (z.toFloat(), 4.0f);
    const auto v = variacionsColumna();
    const int hf = altFilaVariacio();
    for (int i = 0; i < (int) v.size(); ++i)
    {
        const auto f = juce::Rectangle<int> (z.getX(), z.getY() + i * hf, z.getWidth(), hf).reduced (3, 2);
        if (f.getBottom() > z.getBottom()) break;
        const bool triat = v[(size_t) i].first.id == rasgueigPads;
        const bool propia = v[(size_t) i].first.id.rfind ("propi:", 0) == 0;
        g.setColour (triat ? tema::accent.withAlpha (0.45f) : propia ? tema::bateria.withAlpha (0.20f) : tema::accent.withAlpha (0.16f));
        g.fillRoundedRectangle (f.toFloat(), 3.0f);
        g.setColour (triat ? tema::text : tema::textMig);
        g.setFont (dibuix::lletra (11.0f, triat));
        g.drawText (v[(size_t) i].second, f.withTrimmedLeft (6).withWidth (74), juce::Justification::centredLeft, true);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText (juce::String::fromUTF8 (v[(size_t) i].first.dibuix.c_str()), f.withTrimmedLeft (82).withTrimmedRight (4), juce::Justification::centredLeft, true);
    }
}

void PianoRoll::pintaBlocs (juce::Graphics& g)
{
    // La línia dels acords que valen per a aquest clip (els de la pista d'Acords o els posats a mà).
    const auto z = zonaBlocs();
    g.setColour (tema::lateral);
    g.fillRect (z);
    g.setColour (tema::linia2);
    g.fillRect (z.getX(), z.getBottom() - 1, z.getWidth(), 1);
    const auto* c = clip();
    const auto* pt = const_cast<PianoRoll*> (this)->pista();
    if (c == nullptr || pt == nullptr) return;
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (z);
    const bool segueix = pt->segueixAcords;
    const auto color = segueix ? juce::Colour (0xffb18cff) : EstatEstudi::colorPista (*pt);
    const auto trams = guitarra::acordsDe (estat.projecte, *pt, *c);
    if (trams.empty())
    {
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText (segueix ? "La pista d'Acords no té cap acord aquí"_ca : "Arrossega aquí un acord dels pads (o encén «Segueix acords»)"_ca,
                    z.withTrimmedLeft (8), juce::Justification::centredLeft, true);
        return;
    }
    const auto cvs = controlsVeu();
    for (int i = 0; i < (int) trams.size(); ++i)
    {
        const float x0 = xTick (posTicks() + (double) trams[(size_t) i].ini), x1 = xTick (posTicks() + (double) trams[(size_t) i].fi);
        if (x1 < (float) z.getX() || x0 > (float) z.getRight()) continue;
        const auto r0 = juce::Rectangle<float> (x0 + 1.0f, (float) z.getY() + 2.0f, juce::jmax (4.0f, x1 - x0 - 2.0f), (float) z.getHeight() - 5.0f);
        auto r = r0;
        const bool fix = trams[(size_t) i].fix;   // 0.48: fixat a mà: del color de la pista i amb cadenat
        g.setColour ((fix ? EstatEstudi::colorPista (*pt) : color).withAlpha (fix || (! segueix && i == acordTriat) ? 0.95f : 0.6f));
        g.fillRoundedRectangle (r, 3.0f);
        if (fix && r.getWidth() > 26.0f)
            dibuix::pintaIcona (g, dibuix::Icona::Cadenat, r.removeFromRight (20.0f).reduced (3.0f, 3.0f), juce::Colours::black);
        g.setColour (juce::Colours::black);
        g.setFont (dibuix::lletra (11.5f, true));
        bool ambControls = false;   // 0.61: si cap compàs d'aquest acord té lloc per als controls, només el nom
        for (const auto& cv : cvs) ambControls = ambControls || cv.seg.intersects (r0);
        if (! ambControls)
            g.drawText (juce::String::fromUTF8 (trams[(size_t) i].acord.c_str()), r.reduced (5.0f, 0.0f), juce::Justification::centredLeft, false);
    }
    // 0.61: a cada compàs, (−) nom (+) i, si no és l'original, la inversió o la forma CAGED
    for (const auto& cv : cvs)
    {
        auto boto = [&] (juce::Rectangle<float> b, bool mes)
        {
            const bool sobreB = b.contains (ratoli);
            g.setColour (juce::Colours::black.withAlpha (sobreB ? 0.45f : 0.22f));
            g.fillRoundedRectangle (b, 2.5f);
            g.setColour (juce::Colours::white.withAlpha (sobreB ? 1.0f : 0.8f));
            const auto c0 = b.getCentre();
            g.fillRect (c0.x - 3.0f, c0.y - 0.6f, 6.0f, 1.2f);
            if (mes) g.fillRect (c0.x - 0.6f, c0.y - 3.0f, 1.2f, 6.0f);
        };
        boto (cv.menys, false);
        boto (cv.mes, true);
        g.setColour (juce::Colours::black);
        g.setFont (dibuix::lletra (11.5f, true));
        g.drawText (juce::String::fromUTF8 (cv.acord.c_str()), juce::Rectangle<float> (cv.seg.getX() + 5.0f, cv.seg.getY(), cv.menys.getX() - cv.seg.getX(), cv.seg.getHeight()),
                    juce::Justification::centredLeft, false);
        if (cv.pas != 0)
        {
            // canviat: un punt taronja i la disposició després dels botons
            g.setFont (dibuix::lletra (9.5f, true));
            g.setColour (juce::Colours::black.withAlpha (0.75f));
            g.drawText (textVeu (cv.acord, cv.pas, cv.ini),
                        juce::Rectangle<float> (cv.mes.getRight() + 4.0f, cv.seg.getY(), cv.seg.getRight() - cv.mes.getRight() - 10.0f, cv.seg.getHeight()),
                        juce::Justification::centredLeft, true);
            g.setColour (tema::accent);
            g.fillEllipse (cv.seg.getRight() - 6.0f, cv.seg.getY() + 1.0f, 4.0f, 4.0f);
        }
    }
}

std::vector<PianoRoll::ControlVeu> PianoRoll::controlsVeu() const
{
    std::vector<ControlVeu> v;
    const auto* c = clip();
    const auto* pt = const_cast<PianoRoll*> (this)->pista();
    if (c == nullptr || pt == nullptr || ! modeGuitarra()) return v;
    const auto z = zonaBlocs();
    for (const auto& tr : guitarra::acordsDe (estat.projecte, *pt, *c))
    {
        long long t = tr.ini;
        for (int volta = 0; t < tr.fi && volta < 512; ++volta)
        {
            long long ini = 0, dur = 0;
            if (! compasDeTick ((double) (posTicks() + t + 1), ini, dur) || ini + dur <= t) break;
            const long long fi = juce::jmin (tr.fi, ini + dur);
            const float x0 = xTick (posTicks() + (double) t), x1 = xTick (posTicks() + (double) fi);
            t = fi;
            // 0.62.1: nom, i just al costat (−)(+) junts
            const float wNom = (float) juce::GlyphArrangement::getStringWidth (dibuix::lletra (11.5f, true), juce::String::fromUTF8 (tr.acord.c_str()));
            if (x1 < (float) z.getX() || x0 > (float) z.getRight() || x1 - x0 < wNom + 42.0f) continue;
            ControlVeu cv;
            cv.seg = { x0 + 1.0f, (float) z.getY() + 2.0f, x1 - x0 - 2.0f, (float) z.getHeight() - 5.0f };
            cv.menys = { cv.seg.getX() + 5.0f + wNom + 5.0f, cv.seg.getCentreY() - 6.0f, 13.0f, 12.0f };
            cv.mes = cv.menys.translated (15.0f, 0.0f);
            cv.ini = ini; cv.dur = dur; cv.pas = tr.pas; cv.acord = tr.acord;
            v.push_back (cv);
        }
    }
    return v;
}

juce::String PianoRoll::textVeu (const std::string& acord, int pas, long long tick) const
{
    const auto a = harmonia::llegeixAcord (acord);
    if (modePiano())
    {
        auto b = a; b.inversio = 0; b.baix = -1;
        const int n = juce::jmax (1, (int) harmonia::notesPad (b).size());
        const int k = ((pas % n) + n) % n, oct = (pas - k) / n;
        juce::String t = k == 0 ? "fonamental"_ca : juce::String (k) + "a inv."_ca;
        if (oct != 0) t << " " << (oct > 0 ? "+" : "−"_ca) << juce::String (std::abs (oct)) << " oct";
        return t;
    }
    guitarra::Forma f = formaGuitarra;
    if (const auto* c = clip())
        for (const auto& bl : c->blocs) if (tick >= bl.ini && tick < bl.ini + bl.dur) { f = guitarra::llegeixForma (bl.forma); break; }
    if (const auto af = afinat(); ! af.normal())   // 1.143: els trasts, vistos des de la celleta
        return juce::String (guitarra::posicioPas (a, f, pas, af).pos.text());
    const auto pc = guitarra::posicioCaged (a, f, pas);
    if (pc.forma >= '3' && pc.forma <= '6') return juce::String::charToString ((juce::juce_wchar) pc.forma) + "a corda"_ca;
    return pc.forma != 0 ? "forma "_ca + juce::String::charToString ((juce::juce_wchar) pc.forma) : "posició "_ca + juce::String (pas);
}

void PianoRoll::pintaPatrons (juce::Graphics& g)
{
    g.setColour (tema::lateral);
    g.fillRect (zonaPatrons());
    const auto z = zonaPatrons().withHeight (altPatrons);   // 1.134: a sota hi va el rasgueig
    g.setColour (tema::linia2);
    g.fillRect (z.getX(), z.getY(), z.getWidth(), 1);
    g.setColour (tema::suau);
    g.setFont (dibuix::lletra (10.0f, true));
    g.drawText ("PATRONS", juce::Rectangle<int> (0, z.getY(), ampleTeclat() - 6, z.getHeight()), juce::Justification::centredRight);
    const auto* c = clip();
    const auto* pt = const_cast<PianoRoll*> (this)->pista();
    if (c == nullptr || pt == nullptr) return;
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (z);
    const auto color = EstatEstudi::colorPista (*pt);
    if (c->blocs.empty() && ! arrossegaPatro)
    {
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText ((altPartsEf() > 0 ? "Arrossega aquí un patró: un per compàs. Deixa'l a la part de color de dalt i omplirà tota la part"_ca : "Arrossega aquí un patró de la llista o una variació: un per compàs (o «Biblioteca…» a dalt)"_ca), z.withTrimmedLeft (8), juce::Justification::centredLeft, true);
    }
    for (int i = 0; i < (int) c->blocs.size(); ++i)
    {
        const auto& b = c->blocs[(size_t) i];
        const float x0 = xTick (posTicks() + (double) b.ini), x1 = xTick (posTicks() + (double) (b.ini + b.dur));
        if (x1 < (float) z.getX() || x0 > (float) z.getRight()) continue;
        auto r = juce::Rectangle<float> (x0 + 1.0f, (float) z.getY() + 3.0f, juce::jmax (4.0f, x1 - x0 - 2.0f), (float) z.getHeight() - 6.0f);
        g.setColour ((b.fix ? tema::suau : color).withAlpha ((i == blocTriat ? 0.95f : 0.6f) * (b.silenciat ? 0.35f : 1.0f)));
        g.fillRoundedRectangle (r, 3.0f);
        if (b.silenciat)   // 1.124: hi és però no sona
        {
            g.setColour (color.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            if (r.getWidth() > 26.0f)
                dibuix::pintaIcona (g, dibuix::Icona::Silenci, r.removeFromRight (20.0f).reduced (3.0f, 4.0f), juce::Colours::white.withAlpha (0.8f));
        }
        if (b.fix && r.getWidth() > 26.0f)
            dibuix::pintaIcona (g, dibuix::Icona::Cadenat, r.removeFromRight (20.0f).reduced (3.0f, 4.0f), juce::Colours::black);
        g.setColour (juce::Colours::black);
        g.setFont (dibuix::lletra (11.5f, true));
        const auto nom = (b.passos.empty() ? "Acord sencer"_ca : juce::String::fromUTF8 (b.nom.c_str())) + (b.retocat ? " (retocat)"_ca : juce::String()) + (b.silenciat ? " (silenciat)"_ca : juce::String());
        g.drawText (nom, r.reduced (5.0f, 0.0f), juce::Justification::centredLeft, true);
        const float wn = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), nom) + 14.0f;
        if (r.getWidth() > wn + 50.0f && ! b.passos.empty() && ! (rasgueigVisible() && b.tipus.empty()))
        {
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.setFont (dibuix::lletra (10.5f));
            g.drawText (juce::String::fromUTF8 (b.tipus == "piano" || b.tipus == "baix" ? b.passos.c_str() : guitarra::dibuixPassos (guitarra::llegeixPassos (b.passos)).c_str()), r.withTrimmedLeft (wn).reduced (2.0f, 0.0f),
                        juce::Justification::centredLeft, true);
        }
    }
    if (arrossegaPatro)
    {
        // On caurà el rasgueig que s'arrossega: tot el compàs de sota el ratolí.
        // 1.137: a la línia de les parts (o a la regla), tota la part.
        long long ini = 0, dur = 0;
        guitarra::TrosPart part;
        const bool tota = partSota (ara, part);
        if (tota) { ini = part.ini; dur = part.dur; }
        if (tota || compasA (juce::roundToInt (ara.x), ini, dur))
        {
            const float x0 = xTick (posTicks() + (double) ini), x1 = xTick (posTicks() + (double) (ini + dur));
            g.setColour (tema::accent.withAlpha (0.55f));
            g.fillRoundedRectangle (x0 + 1.0f, (float) z.getY() + 3.0f, x1 - x0 - 2.0f, (float) z.getHeight() - 6.0f, 3.0f);
        }
    }
}

bool PianoRoll::compasA (int x, long long& ini, long long& dur) const
{
    const auto* c = clip();
    if (c == nullptr || x < ampleTeclat()) return false;
    return compasDeTick (juce::jmax (0.0, tickX ((float) x)), ini, dur);
}

bool PianoRoll::compasDeTick (double t, long long& ini, long long& dur) const
{
    if (clip() == nullptr) return false;
    // 0.41.1: els compassos, exactament on els pinta la regla (amb canvis de tempo no són múltiples fixos de ticks)
    const auto& p = estat.projecte;
    const double tpc = (double) juce::jmax (1LL, midi::ticksPerCompas (p));
    double a = std::floor (t / tpc) * tpc, b = a + tpc;
    if (ed::teCanvisTempo (p))
    {
        const double k = std::floor (ed::compasDeSegons (p, midi::segons (p, t)) + 1.0e-6);
        a = midi::ticks (p, ed::segonsDeCompas (p, k));
        b = midi::ticks (p, ed::segonsDeCompas (p, k + 1.0));
    }
    // Si el clip comença a menys d'una fusa del compàs, el patró comença amb el clip (no un pèl més tard).
    long long i0 = std::llround (a - posTicks());
    const long long i1 = std::llround (b - posTicks());
    if (const auto* cl = clip())
    {
        const long long iniciClip = std::llround (midi::ticks (p, cl->iniciVisible()) - posTicks());
        if (std::llabs (i0 - iniciClip) < 180 && iniciClip < i1) i0 = iniciClip;
    }
    ini = juce::jmax (0LL, i0);
    dur = i1 - ini;
    return dur > 30;
}

int PianoRoll::blocA (juce::Point<int> p) const
{
    const auto* c = clip();
    if (c == nullptr) return -1;
    const double t = tickX ((float) p.x) - posTicks();
    for (int i = 0; i < (int) c->blocs.size(); ++i)
        if (t >= (double) c->blocs[(size_t) i].ini && t < (double) (c->blocs[(size_t) i].ini + c->blocs[(size_t) i].dur)) return i;
    return -1;
}

int PianoRoll::acordA (juce::Point<int> p) const
{
    const auto* c = clip();
    if (c == nullptr) return -1;
    const double t = tickX ((float) p.x) - posTicks();
    for (int i = 0; i < (int) c->acords.size(); ++i)
        if (t >= (double) c->acords[(size_t) i].ini && t < (double) (c->acords[(size_t) i].ini + c->acords[(size_t) i].dur)) return i;
    return -1;
}

void PianoRoll::canviaBlocs (const std::function<void (Clip&)>& f, const juce::String& text)
{
    // Canvis de blocs i d'acords del clip: les notes les torna a escriure EstatEstudi::canviat (guitarra::actualitza).
    if (clip() == nullptr) return;
    estat.desfes.abans (estat.projecte);
    f (*clip());
    triadesNotes.clear();
    info = text;
    estat.canviat (text);
    repaint();
}

BlocPatro PianoRoll::blocArrossegat (const std::string& id, long long ini, long long dur) const
{
    const auto llavor = (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    auto b = guitarra::blocDe (guitarra::patro (id), ini, dur, variacioRasgueig, llavor, velRasgueig());
    if (b.tipus.empty()) { b.forma = guitarra::textForma (formaGuitarra); b.octava = octavaGuitarra; }
    if (b.tipus == "baix") b.octava = octavaGuitarra;   // 1.121   // 0.49: amb la forma triada (0.66: i l'octava)
    return b;
}

void PianoRoll::posaPatroA (int x)
{
    long long ini = 0, dur = 0;
    const auto* p = guitarra::patro (patroArrossegat);
    if (! compasA (x, ini, dur)) return;
    const auto b = blocArrossegat (patroArrossegat, ini, dur);
    canviaBlocs ([&] (Clip& k) { blocTriat = guitarra::posaBloc (k, b); },
                 "Patró «"_ca + (p != nullptr ? juce::String::fromUTF8 (p->nom.c_str()) : "acord sencer"_ca) + "» a "_ca + posicioTick (estat.projecte, posTicks() + (double) ini));
}

std::vector<guitarra::Patro> PianoRoll::partsColumna() const
{
    // 0.53: les parts de la cançó del patró triat (columna de l'esquerra).
    std::vector<guitarra::Patro> v;
    if (const auto* base = guitarra::patro (guitarra::arrelDe (rasgueigPads)))
        for (int k = 0; k < numPartsCanco; ++k) v.push_back (guitarra::variacioPart (*base, (PartCanco) k));
    return v;
}

std::vector<std::pair<guitarra::Patro, juce::String>> PianoRoll::variacionsColumna() const
{
    // 0.53: la part triada tal com és, les seves variacions i les variacions pròpies del patró (columna de la dreta).
    std::vector<std::pair<guitarra::Patro, juce::String>> v;
    const auto arrel = guitarra::arrelDe (rasgueigPads);
    const bool propia = arrel != rasgueigPads.substr (0, rasgueigPads.find ('~'));
    const auto* part = guitarra::patro (guitarra::idPart (arrel, propia ? PartCanco::Original : guitarra::partDe (rasgueigPads)));
    if (part == nullptr) return v;
    v.push_back ({ *part, "Tal com és"_ca });
    static const std::pair<const char*, const char*> noms[] = { { "ple", "Més ple" }, { "buit", "Més buit" }, { "mutes", "Apagats" },
        { "arpegi", "Arpegi" }, { "blocs", "Blocs" }, { "doble", "Doble" }, { "espaiat", "Espaiat" }, { "8va", "8va" }, { "suau", "Suau" } };
    for (auto& x : guitarra::variacions (*part))
    {
        const auto suf = x.id.substr (x.id.rfind ('~') + 1);
        juce::String nom = juce::String::fromUTF8 (suf.c_str());
        for (auto& [a, b] : noms) if (suf == a) nom = juce::String::fromUTF8 (b);
        v.push_back ({ x, nom });
    }
    for (auto* p : guitarra::variacionsPropies (arrel)) v.push_back ({ *p, juce::String::fromUTF8 (p->nom.c_str()) });
    return v;
}

std::vector<guitarra::Tram> PianoRoll::acordsProva (long long durada) const
{
    // 0.51: els acords per escoltar un patró a la finestra: els del clip a partir del compàs del capçal; si no n'hi ha,
    // I – V – vi – IV de la tonalitat de la cançó.
    std::vector<guitarra::Tram> r;
    const auto& p = estat.projecte;
    const long long tpc = juce::jmax (1LL, midi::ticksPerCompas (p));
    const auto* c = clip();
    auto* t = const_cast<PianoRoll*> (this)->pista();
    if (c != nullptr && t != nullptr)
    {
        const double rel = midi::ticks (p, estat.capcal) - posTicks();
        const long long a = juce::jmax (0LL, (long long) std::floor (rel / (double) tpc) * tpc);
        long long cobert = 0;
        for (auto x : guitarra::acordsDe (p, *t, *c))
        {
            x.ini = juce::jmax (0LL, x.ini - a); x.fi = juce::jmin (durada, x.fi - a);
            if (x.fi - x.ini < 60 || x.acord.empty()) continue;
            cobert += x.fi - x.ini;
            r.push_back (x);
        }
        if (cobert >= durada / 2) return r;
        r.clear();
    }
    const auto ac = harmonia::acordsDeTonalitat (harmonia::tonalitatEfectiva (p));
    const int graus[] = { 0, 4, 5, 3 };
    for (int k = 0; k < 4 && ! ac.empty(); ++k)
    {
        const auto& g = ac[(size_t) juce::jmin ((int) ac.size() - 1, graus[k])];
        r.push_back ({ k * durada / 4, (k + 1) * durada / 4, g.nom, false });
    }
    return r;
}

BlocPatro PianoRoll::blocFinestra (const std::string& id, unsigned mans, long long ini, long long dur, unsigned llavor) const
{
    auto b = guitarra::blocDe (guitarra::patro (id), ini, dur, variacioRasgueig, llavor, velRasgueig());
    if (b.tipus.empty()) { b.forma = guitarra::textForma (formaGuitarra); b.octava = octavaGuitarra; }
    if (b.tipus == "baix") b.octava = octavaGuitarra;   // 1.121
    else
    {
        if ((mans & 1u) == 0) b.passos = ".";      // sense la mà dreta
        if ((mans & 2u) == 0) b.passosEsq = ".";   // sense la mà esquerra
    }
    return b;
}

void PianoRoll::obreFinestraPatrons()
{
    // 0.51: la biblioteca de patrons de guitarra o de piano, a sobre de l'estudi (com la de bateria).
    // 1.133: i s'hi queda, fins que es tanca amb la X; si ja hi és, passa a davant amb el patró de l'editor.
    if (clip() == nullptr) return;
    if (finestraPatrons != nullptr && finestraPatrons->panell->tipus() == tipusEina())
    {
        finestraPatrons->panell->mostra (rasgueigPads);
        finestraPatrons->toFront (true);
        return;
    }
    finestraPatrons.reset();
    auto f = std::make_unique<FinestraPatronsInstrument> (tipusEina(), rasgueigPads);
    juce::Component::SafePointer<PianoRoll> jo (this);
    f->msPerTick = [jo] { return jo != nullptr ? 60000.0 / (juce::jmax (20.0, edicio::tramA (jo->estat.projecte, jo->estat.capcal).tempo) * (double) ticksPerNegra) : 0.52; };
    f->compasCanco = [jo] () -> std::string
    {
        if (jo == nullptr) return {};
        const auto* c = jo->clip();
        const auto t = edicio::tramA (jo->estat.projecte, c != nullptr ? c->iniciVisible() + 0.001 : jo->estat.capcal);
        return std::to_string (t.num) + "/" + std::to_string (t.den);
    };
    f->parts = [jo] () -> std::vector<guitarra::TrosPart>
    {
        if (jo == nullptr || jo->clip() == nullptr || jo->pista() == nullptr) return {};
        return guitarra::trossosPerParts (jo->estat.projecte, *jo->pista(), *jo->clip());
    };
    f->onPosaParts = [jo] (const std::string& id, unsigned mans, const std::vector<guitarra::TrosPart>& v) -> juce::String
    {
        return jo != nullptr ? jo->posaPatroParts (id, mans, v) : juce::String();
    };
    f->prova = [jo] (const std::string& id, unsigned mans)
    {
        FinestraPatronsInstrument::Prova r;
        if (jo == nullptr) return r;
        const double tempo = juce::jmax (20.0, edicio::tramA (jo->estat.projecte, jo->estat.capcal).tempo);
        r.durada = 4 * juce::jmax (1LL, midi::ticksPerCompas (jo->estat.projecte));
        r.acords = jo->acordsProva (r.durada);
        r.notes = guitarra::notesBloc (jo->blocFinestra (id, mans, 0, r.durada, 7u), r.acords, tempo);
        std::sort (r.notes.begin(), r.notes.end(), [] (const Nota& x, const Nota& y) { return x.ini < y.ini; });
        return r;
    };
    f->onEscolta = [jo] (const std::vector<Nota>& n) { if (jo != nullptr) jo->escoltaRasgueig (n); };
    f->onDesfes = [jo] (bool refer) { if (jo != nullptr && jo->onDesfes) jo->onDesfes (refer); };
    f->onAtura = [jo] { if (jo != nullptr) jo->aturaEscolta(); };
    f->onTria = [jo] (const std::string& id) { if (jo != nullptr) jo->triaRasgueig (id, false); };
    f->forma = [jo] { return jo != nullptr ? (int) jo->formaGuitarra : 0; };
    f->onForma = [jo] (int k) { if (jo != nullptr) jo->posaForma ((guitarra::Forma) k, false); };
    f->onPosa = [jo] (const std::string& id, unsigned mans, int on) -> juce::String
    {
        return jo != nullptr ? jo->posaPatroFinestra (id, mans, on) : juce::String();
    };
    f->comenca();
    finestraPatrons = std::make_unique<FinestraPatronsFlotant> (std::move (f), [jo] { if (jo != nullptr) jo->finestraPatrons.reset(); });
    clauFinestra = clauPatrons();
}

std::string PianoRoll::clauPatrons() const
{
    const auto* c = clip();
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    if (c == nullptr || t == nullptr || ! modeGuitarra()) return {};
    return t->id + "/" + std::to_string (c->pos) + "/" + std::to_string (tipusEina()) + "/" + std::to_string (estat.projecte.compasNum) + "/" + std::to_string (estat.projecte.compasDen);
}

void PianoRoll::segueixFinestraPatrons()
{
    // 1.133: la finestra oberta segueix l'editor: un altre clip (els seus acords) o una altra eina (guitarra, piano, baix).
    if (finestraPatrons == nullptr) return;
    const auto clau = clauPatrons();
    if (clau.empty() || clau == clauFinestra) return;
    clauFinestra = clau;
    juce::MessageManager::callAsync ([jo = juce::Component::SafePointer<PianoRoll> (this)]
    {
        if (jo == nullptr || jo->finestraPatrons == nullptr || ! jo->modeGuitarra() || jo->clip() == nullptr) return;
        if (jo->finestraPatrons->panell->tipus() == jo->tipusEina()) jo->finestraPatrons->panell->refresca();
        else jo->obreFinestraPatrons();
    });
}

bool PianoRoll::finestraEncaixa() const
{
    return finestraPatrons == nullptr || (clip() != nullptr && modeGuitarra() && finestraPatrons->panell->tipus() == tipusEina());
}

juce::String PianoRoll::posaPatroParts (const std::string& id, unsigned mans, const std::vector<guitarra::TrosPart>& v)
{
    const auto* p = guitarra::patro (id);
    if (! finestraEncaixa() || p == nullptr) return "Obre un clip amb l'eina de patrons d'aquest instrument"_ca;
    int n = 0;
    const auto nom = juce::String::fromUTF8 (p->nom.c_str());
    canviaBlocs ([&] (Clip& k)
    {
        n = guitarra::posaPerParts (estat.projecte, k, v, [&] (PartCanco x, long long ini, long long dur)
        {
            return blocFinestra (guitarra::idPart (id, x), mans, ini, dur, (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u);
        });
        blocTriat = -1;
    }, "Patró «"_ca + nom + "» per parts"_ca);
    juce::String s = "Posat: "_ca + nom + " a "_ca + juce::String (n) + (n == 1 ? " part"_ca : " parts"_ca) + ". Ctrl+Z ho desfà tot"_ca;
    if (clip() != nullptr && pista() != nullptr && guitarra::acordsDe (estat.projecte, *pista(), *clip()).empty())
        s << ". Encara no hi ha acords: posa'ls amb els pads o fes que la pista segueixi la pista d'Acords"_ca;
    return s;
}

void PianoRoll::posaPatroDeixat (const juce::String& descripcio, juce::Point<int> on)
{
    const auto t = juce::StringArray::fromTokens (descripcio, ":", {});   // mibase-patro:tipus:mans:id (l'id pot tenir «:»)
    long long ini = 0, dur = 0;
    if (t.size() < 4) return;
    const auto id = t.joinIntoString (":", 3).toStdString();
    const auto* p = guitarra::patro (id);
    if (p == nullptr) return;
    if (guitarra::TrosPart part; partSota (on.toFloat(), part))   // 1.137: a la part, tota la part (amb la seva variació, si no se n'ha triat cap)
    {
        preferits::usat (guitarra::arrelDe (id));
        posaPatroAPart (part, id, true, [this, mans = (unsigned) t[2].getIntValue()] (const std::string& i, long long a, long long d)
        {
            return blocFinestra (i, mans, a, d, (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u);
        });
        return;
    }
    if (! compasA (on.x, ini, dur)) return;
    preferits::usat (guitarra::arrelDe (id));
    const auto b = blocFinestra (id, (unsigned) t[2].getIntValue(), ini, dur, (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u);
    canviaBlocs ([&] (Clip& k) { blocTriat = guitarra::posaBloc (k, b); },
                 "Patró «"_ca + juce::String::fromUTF8 (p->nom.c_str()) + "» a "_ca + posicioTick (estat.projecte, posTicks() + (double) ini));
}

juce::String PianoRoll::posaPatroFinestra (const std::string& id, unsigned mans, int on)
{
    const auto* c = clip();
    const auto* p = guitarra::patro (id);
    if (c == nullptr || p == nullptr || ! finestraEncaixa()) return "Obre un clip (doble clic al clip) amb l'eina de patrons d'aquest instrument"_ca;
    const auto& pj = estat.projecte;
    const long long tpc = juce::jmax (1LL, midi::ticksPerCompas (pj));
    const long long a = juce::jmax (0LL, (long long) std::llround (midi::ticks (pj, c->iniciVisible()) - posTicks()));
    const long long b = (long long) std::llround (midi::ticks (pj, c->fiVisible()) - posTicks());
    long long ini = a, fi = b;
    if (on != 0)
    {
        const double rel = midi::ticks (pj, estat.capcal) - posTicks();
        const long long k = (long long) std::floor (rel / (double) tpc) * tpc;   // el compàs del capçal
        ini = juce::jlimit (a, juce::jmax (a, b - 1), k);
        fi = juce::jmin (b, ini + (on == 1 ? 1 : on == 2 ? 4 : 8) * tpc);
    }
    if (fi - ini < 30) return "El capçal és fora del clip"_ca;
    const auto llavor = (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    const auto bl = blocFinestra (id, mans, ini, fi - ini, llavor);
    canviaBlocs ([&] (Clip& k) { blocTriat = guitarra::posaBloc (k, bl); },
                 "Patró «"_ca + juce::String::fromUTF8 (p->nom.c_str()) + "» a "_ca + posicioTick (pj, posTicks() + (double) ini));
    const long long n = (fi - ini + tpc - 1) / tpc;
    juce::String s = "Posat: "_ca + juce::String::fromUTF8 (p->nom.c_str()) + " · "_ca + juce::String (n) + (n == 1 ? " compàs"_ca : " compassos");
    if (guitarra::acordsDe (pj, *pista(), *clip()).empty())
        s << ". Encara no hi ha acords: posa'ls amb els pads o fes que la pista segueixi la pista d'Acords"_ca;
    return s;
}

void PianoRoll::variaBloc (int quin)
{
    const auto* c = clip();
    if (c == nullptr || quin < 0 || quin >= (int) c->blocs.size()) return;
    if (c->blocs[(size_t) quin].fix) { info = "Aquest patró està bloquejat (l'has retocat a mà): desbloqueja'l amb el botó dret"_ca; repaint(); return; }
    const auto llavor = (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    const double var = juce::jmax (0.25, variacioRasgueig);
    canviaBlocs ([&] (Clip& k) { auto& b = k.blocs[(size_t) quin]; b.llavor = llavor; if (b.variacio <= 0.0) b.variacio = var; }, "Patró tocat d'una altra manera"_ca);
    blocTriat = quin;
}

void PianoRoll::menuBloc (int quin)
{
    const auto* c = clip();
    if (c == nullptr || quin < 0 || quin >= (int) c->blocs.size()) return;
    const auto& b = c->blocs[(size_t) quin];
    const auto* pr = guitarra::patro (rasgueigPads);
    juce::PopupMenu m;
    m.addSectionHeader (b.passos.empty() ? "Acord sencer"_ca : juce::String::fromUTF8 (b.nom.c_str()));
    m.addItem (6, b.silenciat ? "Fes-lo sonar"_ca : "Silencia'l (es queda, però no sona)"_ca);   // 1.124
    m.addItem (1, "Toca'l d'una altra manera (petites diferències)"_ca, ! b.fix);
    m.addItem (2, "Posa-hi el rasgueig triat: "_ca + (pr != nullptr ? juce::String::fromUTF8 (pr->nom.c_str()) : "acord sencer"_ca));
    m.addSeparator();
    if (b.tipus.empty())   // 0.49: la forma dels acords d'aquest patró
    {
        juce::PopupMenu fm;
        const auto ara = guitarra::llegeixForma (b.forma);
        for (int k = 0; k < guitarra::numFormes; ++k)
            fm.addItem (10 + k, juce::String::fromUTF8 (guitarra::nomForma ((guitarra::Forma) k)), ! b.fix, ara == (guitarra::Forma) k);
        m.addSubMenu ("Acords: "_ca + juce::String::fromUTF8 (guitarra::nomForma (ara)).toLowerCase(), fm);
    }
    m.addItem (3, b.fix ? "Desbloqueja'l (torna a seguir els acords; es perden els retocs)"_ca : "Bloqueja'l (les notes ja no es reescriuen)"_ca);
    m.addSeparator();
    m.addItem (4, "Treu el patró i les seves notes"_ca);
    m.addItem (5, "Treu el patró però deixa les notes"_ca);
    juce::Component::SafePointer<PianoRoll> jo (this);
    const std::string triat = rasgueigPads;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, quin, triat] (int r)
    {
        if (jo == nullptr || r <= 0 || jo->clip() == nullptr || quin >= (int) jo->clip()->blocs.size()) return;
        if (r == 1) { jo->variaBloc (quin); return; }
        if (r == 6)   // 1.124
        {
            const bool ara = jo->clip()->blocs[(size_t) quin].silenciat;
            jo->canviaBlocs ([&] (Clip& k) { k.blocs[(size_t) quin].silenciat = ! ara; }, ara ? "Patró encès"_ca : "Patró silenciat"_ca);
            jo->blocTriat = quin;
            return;
        }
        const auto llavor = (unsigned) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
        const double var = jo->variacioRasgueig;
        const int vel = jo->velRasgueig();
        jo->canviaBlocs ([&] (Clip& k)
        {
            auto& b = k.blocs[(size_t) quin];
            if (r >= 10 && r < 10 + guitarra::numFormes) b.forma = guitarra::textForma ((guitarra::Forma) (r - 10));   // 0.49
            else if (r == 2)
            {
                b = guitarra::blocDe (guitarra::patro (triat), b.ini, b.dur, var, llavor, vel);
                if (b.tipus.empty()) { b.forma = guitarra::textForma (jo->formaGuitarra); b.octava = jo->octavaGuitarra; }
                if (b.tipus == "baix") b.octava = jo->octavaGuitarra;   // 1.121
            }
            else if (r == 3)
            {
                b.fix = ! b.fix;
                if (! b.fix) guitarra::treuAcordsFixos (k, b.ini, b.ini + b.dur);   // 0.48: torna a seguir la pista d'Acords
            }
            else guitarra::treuBloc (k, quin, r == 4);
        }, r >= 10 ? "Acords del patró: "_ca + juce::String::fromUTF8 (guitarra::nomForma ((guitarra::Forma) (r - 10))).toLowerCase() : r == 2 ? "Patró canviat"_ca : r == 3 ? "Patró bloquejat o desbloquejat"_ca : "Patró tret"_ca);
        jo->blocTriat = r >= 4 && r < 10 ? -1 : quin;
    });
}

void PianoRoll::menuAcord (int quin)
{
    const auto* c = clip();
    if (c == nullptr || quin < 0 || quin >= (int) c->acords.size()) return;
    juce::PopupMenu m;
    m.addSectionHeader (juce::String::fromUTF8 (c->acords[(size_t) quin].acord.c_str()));
    m.addItem (1, "Treu l'acord");
    juce::Component::SafePointer<PianoRoll> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [jo, quin] (int r)
    {
        if (jo == nullptr || r != 1) return;
        jo->canviaBlocs ([&] (Clip& k) { guitarra::treuAcord (k, quin); }, "Acord tret"_ca);
        jo->acordTriat = -1;
    });
}

void PianoRoll::commutaSegueix()
{
    // 0.46: el botó de l'eina és per a AQUEST clip (el de la pista sencera és «Ac», a la capçalera). Si la pista no
    // segueix la pista d'Acords, l'encén; si la segueix, treu o torna a posar aquest clip.
    auto* t = pista();
    auto* c = clip();
    if (t == nullptr || c == nullptr) return;
    estat.desfes.abans (estat.projecte);
    juce::String text;
    if (! t->segueixAcords) { t->segueixAcords = true; c->acordsPropis = false; text = "«"_ca + juce::String::fromUTF8 (t->nom.c_str()) + "» segueix la pista d'Acords"_ca; }
    else
    {
        c->acordsPropis = ! c->acordsPropis;
        text = c->acordsPropis ? "Aquest clip ja no segueix la pista d'Acords (els acords, amb els pads)"_ca : "Aquest clip torna a seguir la pista d'Acords"_ca;
    }
    triadesNotes.clear();
    info = text;
    estat.canviat (text);
    actualitzaControlsPads();
    resized();
    repaint();
}

void PianoRoll::recuperaPatronsDelClip()
{
    if (modeGuitarra())   // 1.121: el patró triat ha de ser de l'eina oberta (guitarra, piano o baix)
        if (const int abans = tipusPatro (guitarra::patro (rasgueigPads)); abans != tipusEina())
        {
            recordats[(size_t) abans] = rasgueigPads;
            rasgueigPads = recordats[(size_t) tipusEina()];
        }
    const auto* c = clip();
    if (c == nullptr || c->blocs.empty()) return;
    const double ara = midi::ticks (estat.projecte, estat.capcal) - posTicks();
    std::string formaBloc;
    auto busca = [&] (const char* tipus) -> std::string
    {
        const BlocPatro* millor = nullptr;
        for (const auto& b : c->blocs)
        {
            if (b.tipus != tipus || guitarra::patro (b.patro) == nullptr) continue;
            if (millor == nullptr) millor = &b;
            if (ara >= (double) b.ini && ara < (double) (b.ini + b.dur)) { millor = &b; break; }
        }
        if (millor != nullptr && std::string (tipus).empty()) { formaBloc = millor->forma; octavaGuitarra = millor->octava; }
        if (millor != nullptr && std::string (tipus) == "baix") octavaGuitarra = millor->octava;
        return millor != nullptr ? millor->patro : std::string();
    };
    const auto g = busca (""), pi = busca ("piano"), bx = busca ("baix");
    if (! g.empty()) formaGuitarra = guitarra::llegeixForma (formaBloc);   // la forma dels acords (oberts, powerchords…)
    // 1.121: cada eina recorda el seu; el de l'eina d'ara passa a ser el triat
    if (! g.empty()) recordats[0] = g;
    if (! pi.empty()) recordats[1] = pi;
    if (! bx.empty()) recordats[2] = bx;
    const int abans = tipusPatro (guitarra::patro (rasgueigPads)), t = modeGuitarra() ? tipusEina() : abans;
    if (abans != t || (t == 0 && ! g.empty()) || (t == 1 && ! pi.empty()) || (t == 2 && ! bx.empty())) rasgueigPads = recordats[(size_t) t];
}

void PianoRoll::triaRasgueig (const std::string& id, bool escoltaL)
{
    rasgueigPads = id;
    // 0.49: un patró de rock porta la seva forma (powerchords o octaves); els altres deixen la que hi hagi.
    if (const auto* p = guitarra::patro (id); p != nullptr && ! p->piano && p->forma != guitarra::Forma::Oberts && ambForma())
        if (! (p->forma == guitarra::Forma::OctavesAgudes && formaGuitarra == guitarra::Forma::OctavesGreus))   // les octaves greus també valen
        {
            if (formaGuitarra != p->forma) notesPadPremut.clear();
            formaGuitarra = p->forma;
        }
    actualitzaControlsPads();
    if (escoltaL)
        if (const auto rs = rasgueigDe (cordesDeProva()); ! rs.empty()) escoltaRasgueig (rs);
    repaint();
}

void PianoRoll::aturaEscolta()
{
    // 0.49.1: talla l'escolta de prova (les notes pendents ja no sonaran i les que sonen s'apaguen).
    ++escolta;
    if (! onDirecte || pistaEditor() < 0) return;
    for (int to = 0; to < 128; ++to)
        if (serieEscolta[(size_t) to] != 0) { onDirecte (pistaEditor(), 0x80, (std::uint8_t) to, 0); serieEscolta[(size_t) to] = 0; }
}

void PianoRoll::escoltaRasgueig (const std::vector<Nota>& notes)
{
    // Sona per la pista de l'editor, nota per nota al seu moment (per escoltar-lo abans de posar-lo).
    if (! onDirecte || pistaEditor() < 0 || notes.empty()) return;
    const unsigned id = ++escolta;
    const int pista = pistaEditor();
    // 0.46: abans, les apagades pendents de l'escolta anterior tallaven les notes de la nova (clicant rasgueigs
    // un rere l'altre gairebé no se sentia res). Ara s'apaga de cop el que sonava, i cada apagada només val per
    // a la seva encesa (número de sèrie per nota).
    for (int to = 0; to < 128; ++to)
        if (serieEscolta[(size_t) to] != 0) { onDirecte (pista, 0x80, (std::uint8_t) to, 0); serieEscolta[(size_t) to] = 0; }
    const double msTick = 60000.0 / (juce::jmax (20.0, edicio::tramA (estat.projecte, estat.capcal).tempo) * (double) ticksPerNegra);
    juce::Component::SafePointer<PianoRoll> jo (this);
    for (const auto& n : notes)
    {
        const int t0 = juce::roundToInt ((double) n.ini * msTick), t1 = juce::jmax (t0 + 12, juce::roundToInt ((double) (n.ini + n.dur) * msTick) - 6);
        const auto to = (std::uint8_t) juce::jlimit (0, 127, n.to), vel = (std::uint8_t) juce::jlimit (1, 127, n.vel);
        const unsigned serie = ++comptaEscolta;
        auto encen = [jo, id, pista, to, vel, serie]
        {
            if (jo == nullptr || jo->escolta != id || ! jo->onDirecte) return;
            if (jo->serieEscolta[to] != 0) jo->onDirecte (pista, 0x80, to, 0);   // la mateixa nota, tornada a tocar
            jo->serieEscolta[to] = serie;
            jo->onDirecte (pista, 0x90, to, vel);
        };
        if (t0 <= 0) encen(); else juce::Timer::callAfterDelay (t0, encen);
        juce::Timer::callAfterDelay (t1, [jo, pista, to, serie]
        {
            if (jo == nullptr || ! jo->onDirecte || jo->serieEscolta[to] != serie) return;   // ja l'ha apagat (o tornat a encendre) algú altre
            jo->serieEscolta[to] = 0;
            jo->onDirecte (pista, 0x80, to, 0);
        });
    }
}

void PianoRoll::menuForma()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Com es toquen els acords"_ca);
    static const char* const ajuda[] = { "el rasgueig de sempre", "fonamental i quinta: per a la distorsió", "fonamental i octava, a les cordes greus", "fonamental i octava, una octava més amunt" };
    for (int k = 0; k < guitarra::numFormes; ++k)
        m.addItem (1 + k, juce::String::fromUTF8 (guitarra::nomForma ((guitarra::Forma) k)) + juce::String::fromUTF8 ("  (") + juce::String::fromUTF8 (ajuda[k]) + ")", true, (int) formaGuitarra == k);
    // 1.143: l'afinació de la guitarra d'aquesta pista
    const auto af = afinat();
    m.addSeparator();
    menuAfinacio::omple (m, af, estat.projecte);
    juce::Component::SafePointer<PianoRoll> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btForma), [jo, af] (int r)
    {
        if (jo == nullptr) return;
        const auto n = menuAfinacio::tria (r, af);
        if (! (n == af)) { jo->posaAfinat (n); return; }
        if (jo != nullptr && r >= 1 && r <= guitarra::numFormes) jo->posaForma ((guitarra::Forma) (r - 1), true);
    });
}

juce::String PianoRoll::textForma (bool llarg) const
{
    auto t = llarg ? "Acords: "_ca + juce::String::fromUTF8 (guitarra::nomForma (formaGuitarra)).toLowerCase()
                   : juce::String::fromUTF8 (guitarra::nomForma (formaGuitarra));
    const auto af = afinat();   // 1.143
    if (af.quina == 1) t << " · Re obert"_ca;
    if (af.celleta > 0) t << " · C"_ca << af.celleta;
    return t;
}

guitarra::Afinat PianoRoll::afinat() const
{
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    return t != nullptr && ! esKit (*t) ? guitarra::afinatDe (*t) : guitarra::Afinat {};
}

void PianoRoll::posaAfinat (const guitarra::Afinat& af)
{
    auto* t = pista();
    if (t == nullptr) return;
    estat.desfes.abans (estat.projecte);
    t->guitarra.afinacio = af.quina;
    t->guitarra.celleta = af.celleta;
    t->guitarra.exacte = af.exacte;
    estat.canviat ("Afinació de la guitarra: "_ca + menuAfinacio::text (af));
    notesPadPremut.clear();
    actualitzaControlsPads();
    repaint();
}

void PianoRoll::posaOctavaGuitarra (int o)
{
    // 0.66: tots els patrons de guitarra d'aquest clip (els no bloquejats) i els que es posin d'ara endavant
    // 0.68: també els blocs bloquejats (retocats a mà): les seves notes es mouen 12 semitons
    octavaGuitarra = o;
    const auto* c = clip();
    bool cal = false;
    if (c != nullptr)
        for (const auto& b : c->blocs) if ((b.tipus.empty() || b.tipus == "baix") && b.octava != o) cal = true;
    if (cal)
        canviaBlocs ([o] (Clip& k)
                     {
                         for (auto& b : k.blocs)
                         {
                             if ((! b.tipus.empty() && b.tipus != "baix") || b.octava == o) continue;
                             const int d = 12 * (o - b.octava);
                             b.octava = o;
                             if (b.fix)
                                 for (auto& n : k.notes)
                                     if (n.ini >= b.ini && n.ini < b.ini + b.dur) n.to = juce::jlimit (0, 127, n.to + d);
                         }
                     },
                     o > 0 ? "Patrons de guitarra una octava més amunt"_ca : "Patrons de guitarra a l'octava de sempre"_ca);
    else info = o > 0 ? "Els patrons de guitarra que posis aniran una octava més amunt"_ca : "Els patrons de guitarra, a l'octava de sempre"_ca;
    notesPadPremut.clear();
    actualitzaControlsPads();
    repaint();
}

void PianoRoll::posaForma (guitarra::Forma f, bool tambeBloc)
{
    formaGuitarra = f;
    notesPadPremut.clear();   // l'escolta de prova, amb la forma nova
    actualitzaControlsPads();
    // Si hi ha un patró triat (i no està bloquejat), també li canvia la forma.
    const auto* c = clip();
    if (tambeBloc && c != nullptr && blocTriat >= 0 && blocTriat < (int) c->blocs.size())
    {
        const auto& b = c->blocs[(size_t) blocTriat];
        if (b.tipus.empty() && ! b.fix && guitarra::llegeixForma (b.forma) != f)
        {
            const int quin = blocTriat;
            canviaBlocs ([&] (Clip& k) { k.blocs[(size_t) quin].forma = guitarra::textForma (f); },
                         "Acords del patró: "_ca + juce::String::fromUTF8 (guitarra::nomForma (f)).toLowerCase());
            blocTriat = quin;
        }
    }
    if (const auto rs = rasgueigDe (cordesDeProva()); ! rs.empty()) escoltaRasgueig (rs);
    repaint();
}

void PianoRoll::obreEditorRasgueig()
{
    if (modeBaix()) { obreEditorBaix(); return; }   // 1.121
    auto ed = std::make_unique<EditorRasgueig> (guitarra::patro (rasgueigPads));
    // 0.53: es pot desar com a variació del patró triat (o d'un altre)
    if (const auto* a = guitarra::patro (guitarra::arrelDe (rasgueigPads)); a != nullptr && ! a->piano && a->id.rfind ("propi:", 0) != 0)
        ed->posaArrel (a->id, a->nom);
    ed->forma = ambForma() ? formaGuitarra : guitarra::Forma::Oberts;   // 0.49: es desa amb la forma amb què s'ha fet
    juce::Component::SafePointer<PianoRoll> jo (this);
    ed->onEscolta = [jo] (const guitarra::Patro& p)
    {
        if (jo == nullptr) return;
        guitarra::Opcions o;
        o.vel = jo->velRasgueig();
        o.tempo = edicio::tramA (jo->estat.projecte, jo->estat.capcal).tempo;
        // 0.49.1: una volta justa del patró (perquè el bucle de l'editor encaixi)
        jo->escoltaRasgueig (guitarra::rasgueja (jo->cordesDeProva(), p, (long long) p.passos.size() * p.pasTicks, o));
    };
    ed->onAtura = [jo] { if (jo != nullptr) jo->aturaEscolta(); };
    ed->onAplica = [jo] (const guitarra::Patro& p, const std::string& arrel) { if (jo != nullptr) jo->canviaPatroALaPista (p.id, arrel); };   // 1.127
    ed->msPerTick = 60000.0 / (juce::jmax (20.0, edicio::tramA (estat.projecte, estat.capcal).tempo) * (double) ticksPerNegra);
    ed->onDesa = [jo] (const guitarra::Patro& p)
    {
        auto v = guitarra::propis();
        std::erase_if (v, [&] (const guitarra::Patro& x) { return x.id == p.id; });
        v.insert (v.begin(), p);
        guitarra::posaPropis (v);
        const bool desat = rasgueigs::desa();
        if (jo == nullptr) return;
        jo->triaRasgueig (p.id, false);
        jo->info = desat ? "Rasgueig desat: «"_ca + juce::String::fromUTF8 (p.nom.c_str()) + "»"_ca : "No s'ha pogut desar el fitxer dels rasgueigs"_ca;
        jo->repaint();
    };
    ed->onEsborra = [jo] (const std::string& id)
    {
        auto v = guitarra::propis();
        std::erase_if (v, [&] (const guitarra::Patro& x) { return x.id == id; });
        guitarra::posaPropis (v);
        rasgueigs::desa();
        if (jo == nullptr) return;
        if (jo->rasgueigPads == id) jo->triaRasgueig ("folk", false);
        jo->repaint();
    };
    juce::CallOutBox::launchAsynchronously (std::move (ed), localAreaToGlobal (btEditaRasgueig.getBounds()), nullptr);
}

void PianoRoll::canviaPatroALaPista (const std::string& nou, const std::string& arrel)
{
    auto* t = pista();
    if (t == nullptr || nou.empty() || arrel.empty()) return;
    estat.desfes.abans (estat.projecte);
    int quants = 0;
    for (auto& k : t->clips)
        for (auto& b : k.blocs)
        {
            if (b.patro.empty() || b.fix || guitarra::arrelDe (b.patro) != arrel) continue;
            const auto part = guitarra::partDe (b.patro);
            const auto id = part == PartCanco::Original ? nou : guitarra::idPart (nou, part);
            const auto* q = guitarra::patro (id);
            if (q == nullptr) continue;
            auto nb = guitarra::blocDe (q, b.ini, b.dur, b.variacio, b.llavor, b.vel);
            nb.forma = b.forma; nb.octava = b.octava; nb.silenciat = b.silenciat;
            b = nb;
            ++quants;
        }
    rasgueigPads = nou;
    info = quants > 0 ? "Patró canviat a "_ca + juce::String (quants) + (quants == 1 ? " bloc de la pista"_ca : " blocs de la pista"_ca)
                      : "A la pista no hi havia cap bloc amb aquest patró (els bloquejats no es toquen)"_ca;
    estat.canviat ("Patró canviat a la pista"_ca);
    actualitzaControlsPads();
    repaint();
}

void PianoRoll::obreEditorBaix()
{
    // 1.121: l'editor de patrons de baix (amb el patró triat o el del bloc)
    const auto* q = baix::patro (rasgueigPads);
    auto ed = std::make_unique<EditorBaix> (q);
    if (const auto* a = guitarra::patro (guitarra::arrelDe (rasgueigPads)); a != nullptr && a->baix && a->id.rfind ("baix:propi:", 0) != 0)
        ed->posaArrel (a->id, a->nom);
    juce::Component::SafePointer<PianoRoll> jo (this);
    ed->onEscolta = [jo] (const baix::Patro& p)
    {
        if (jo == nullptr) return;
        auto ac = harmonia::llegeixAcord (jo->acordProva);
        if (ac.buit()) ac = harmonia::llegeixAcord ("C");
        baix::Opcions o;
        o.tempo = edicio::tramA (jo->estat.projecte, jo->estat.capcal).tempo;
        o.octava = jo->octavaGuitarra;
        jo->escoltaRasgueig (baix::toca (ac, {}, -1, p, (long long) p.passos.size() * p.pasTicks, o));
    };
    ed->onAtura = [jo] { if (jo != nullptr) jo->aturaEscolta(); };
    ed->onAplica = [jo] (const baix::Patro& p, const std::string& arrel) { if (jo != nullptr) jo->canviaPatroALaPista (p.id, arrel); };   // 1.127
    ed->msPerTick = 60000.0 / (juce::jmax (20.0, edicio::tramA (estat.projecte, estat.capcal).tempo) * (double) ticksPerNegra);
    ed->onDesa = [jo] (const baix::Patro& p)
    {
        auto v = baix::propis();
        std::erase_if (v, [&] (const baix::Patro& x) { return x.id == p.id; });
        v.insert (v.begin(), p);
        baix::posaPropis (v);
        const bool desat = baixos::desa();
        if (jo == nullptr) return;
        jo->triaRasgueig (p.id, false);
        jo->info = desat ? "Patró de baix desat: «"_ca + juce::String::fromUTF8 (p.nom.c_str()) + "»"_ca : "No s'ha pogut desar el fitxer dels baixos"_ca;
        jo->repaint();
    };
    ed->onEsborra = [jo] (const std::string& id)
    {
        auto v = baix::propis();
        std::erase_if (v, [&] (const baix::Patro& x) { return x.id == id; });
        baix::posaPropis (v);
        baixos::desa();
        if (jo == nullptr) return;
        if (jo->rasgueigPads == id) jo->triaRasgueig ("bx04", false);
        jo->repaint();
    };
    juce::CallOutBox::launchAsynchronously (std::move (ed), localAreaToGlobal (btEditaRasgueig.getBounds()), nullptr);
}

bool PianoRoll::modePads() const
{
    return index >= 0 && index < (int) estat.editors.size() && estat.editors[(size_t) index].pads && ! bateria();
}

void PianoRoll::canviaModePads (bool pads)
{
    if (index < 0 || index >= (int) estat.editors.size()) return;
    estat.editors[(size_t) index].pads = pads;
    actualitzaControlsPads();
    resized();
    repaint();
    estat.avisa();   // el teclat MIDI passa a tocar acords (o deixa de fer-ho)
}

void PianoRoll::actualitzaPestanyes()
{
    const bool bt = bateria();
    pestanyes.posa (bt ? 2 : modeBaix() ? 5 : modePiano() ? 4 : modeGuitarra() ? 3 : modePads() ? 1 : 0, { true, true, true, true, true, true });   // 1.121: patrons de baix   // 0.47: patrons de piano   // 0.40: patrons de guitarra   // 0.39: qualsevol eina a qualsevol pista d'instrument
}

void PianoRoll::triaPestanya (int i)
{
    if (estat.editorActiu != index) { estat.editorActiu = index; if (onActiu) onActiu(); }
    const bool bt = bateria();
    {
        // 0.39: l'eina es tria; no depèn del tipus de pista.
        auto& e = estat.editors[(size_t) index];
        if (i == 2 && ! bt)
        {
            if (auto* t = pista(); t != nullptr && t->files.empty())
            {
                // el Drumpad necessita files (quina nota és cada so): les del kit, que segueixen el mapa de bateria General MIDI
                estat.desfes.abans (estat.projecte);
                kits::posaKit (*t, kits::ultimKit());
                estat.canviat ("Drumpad: files del kit a la pista"_ca);
            }
            e.drum = true;
            info = pista() != nullptr && ! mibase::esKit (*pista()) ? "Drumpad: cada fila és una nota. Sona amb l'instrument de la pista"_ca : juce::String();
        }
        else if (i != 2) { if (bt) altNota = 14; e.drum = false; info.clear(); }
        e.patro = i == 3 || i == 4 || i == 5;   // 0.40
        e.piano = i == 4;             // 0.47
        e.baix = i == 5;              // 1.121
        if (i == 3) info = "Patrons de guitarra: obre la biblioteca amb el botó «Patrons» de dalt"_ca;
        if (i == 4) info = "Patrons de piano: obre la biblioteca amb el botó «Patrons de piano» de dalt"_ca;
        if (i == 5) info = "Patrons de baix: tria'n un a la llista (o obre la biblioteca) i pinta'l al clip; segueix els acords"_ca;
        if (i >= 3 && i <= 5)
        {
            // cada eina recorda el seu patró triat
            const int abans = tipusPatro (guitarra::patro (rasgueigPads)), ara = i - 3;
            if (abans != ara) { recordats[(size_t) abans] = rasgueigPads; rasgueigPads = recordats[(size_t) ara]; }
        }
        triadesNotes.clear();
        desplY = 0;
        canviaModePads (i == 1 || i == 3 || i == 4 || i == 5);
        encaixaVista (false);
    }
    repaint();
}

void PianoRoll::actualitzaControlsPads()
{
    const bool p = modePads();
    actualitzaPestanyes();
    segueixFinestraPatrons();   // 1.133
    {
        const bool v = p && clip() != nullptr;
        btInstrPads.setVisible (v); btSoPads.setVisible (v);
        if (const auto* t = const_cast<PianoRoll*> (this)->pista(); v && t != nullptr)
        {
            const bool smp = mibase::esSampler (*t), kit = mibase::esKit (*t), vst = t->instrument.rfind ("vst3:", 0) == 0;
            btInstrPads.setButtonText (guitarres::part (t->instrument, false).isNotEmpty() ? guitarres::part (t->instrument, false)   // 0.46: la guitarra virtual
                                       : kit ? "Kit de bateria"_ca : smp ? "Samplejador"_ca : vst ? juce::String::fromUTF8 (t->nomInstrument.c_str())
                                       : mibase::gm::programa (t->instrument) >= 0 ? juce::String ("General MIDI") : "Sinte de Mibase"_ca);
            btSoPads.setButtonText (kit ? "Kit: "_ca + juce::String::fromUTF8 ((t->kit.empty() ? std::string ("Intern") : t->kit).c_str()) : smp ? (t->sampler.nom.empty() ? "Sample: cap"_ca : juce::String::fromUTF8 (t->sampler.nom.c_str()))
                                    : vst ? "So: el del plugin"_ca
                                    : juce::String::fromUTF8 (midi::nomInstrument (t->instrument.empty() ? "sinte:lead" : t->instrument).c_str()));
        }
    }
    for (auto* b : std::initializer_list<juce::Component*> { &btPresetPads, &btLlapisPads, &octavaPads, &voicingPads, &selDuradaPads, &btMinimPads })
        b->setVisible (p && clip() != nullptr);
    // 0.29: amb «Guitarra», el botó del rasgueig ocupa el lloc de l'octava i del moviment mínim (que no hi pinten res).
    const bool gt = padsGuitarra();
    btRasgueig.setVisible (false);   // 0.38.1: el ritme no és cosa del Chord Pad; tornarà a l'eina de patrons de guitarra
    if (gt) { octavaPads.setVisible (false); btMinimPads.setVisible (false); }
    const auto* pr = guitarra::patro (modeGuitarra() ? guitarra::arrelDe (rasgueigPads) : rasgueigPads);   // 0.53: el nom del patró, sense la variació
    btRasgueig.setButtonText (pr != nullptr ? juce::String::fromUTF8 (pr->nom.c_str()) : "Sense ritme"_ca);
    if (modeGuitarra()) btRasgueig.setTooltip ("Obre la biblioteca de patrons per triar-ne un (doble clic per escoltar)"_ca);

    {
        // 0.40: a l'eina de patrons, el rasgueig triat, el seu editor i «Acords de la cançó»; ni voicing ni octava.
        const bool gm = modeGuitarra() && clip() != nullptr;
        btRasgueig.setVisible (gm); btEditaRasgueig.setVisible (gm && ! modePiano()); btSegueix.setVisible (gm);   // 1.121: el baix també té editor
        btSegueix.setToggleState (gm && segueixAcords(), juce::dontSendNotification);
        if (gm) selDuradaPads.setVisible (! segueixAcords());
        if (gm) { voicingPads.setVisible (false); btLlapisPads.setVisible (false); }
        // 0.88: si el llapis («Edita») queda amagat (eina de patrons, Chord Pad tancat), deixa d'editar acords
        if (! btLlapisPads.isVisible() && btLlapisPads.getToggleState()) btLlapisPads.setToggleState (false, juce::dontSendNotification);
        btForma.setVisible (gm && ! modePiano() && ! modeBaix());   // 0.49
        btOctava.setVisible (gm && ! modePiano());  // 0.68 (1.121: i el baix)
        btOctava.setToggleState (octavaGuitarra > 0, juce::dontSendNotification);
        btForma.setButtonText (textForma (formaABarra));
    }
    if (const auto* t = const_cast<PianoRoll*> (this)->pista())
        btPresetPads.setButtonText (t->presetPads.empty() || t->pads.empty() ? "Acords de la tonalitat"_ca : juce::String::fromUTF8 (t->presetPads.c_str()));
}

std::vector<std::string> PianoRoll::padsActuals() const
{
    if (const auto* t = const_cast<PianoRoll*> (this)->pista(); t != nullptr && (int) t->pads.size() == pads::numPads)
        return t->pads;
    return pads::padsDeTonalitat (tonalitat());
}

juce::Rectangle<int> PianoRoll::zonaPads() const
{
    auto z = zonaCarril().withTrimmedTop (36);
    if (modeGuitarra()) z.removeFromRight (ampleLlista());   // 0.40: la llista de rasgueigs, a la dreta
    return z.reduced (6, 4);
}

juce::Rectangle<int> PianoRoll::rectPad (int i) const
{
    // Com una octava de piano: les 7 blanques (C D E F G A B) a baix i les 5 negres (C# D# F# G# A#) a dalt, entre les blanques.
    const auto z = zonaPads();
    const int sep = 6;
    const int w = (z.getWidth() - sep * 6) / 7, h = (z.getHeight() - sep) / 2;
    static constexpr int posBlanca[12] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };   // per a les negres: la blanca de la dreta
    if (! pads::esNegre (i))
        return { z.getX() + posBlanca[i] * (w + sep), z.getY() + h + sep, w, h };
    const int wn = juce::roundToInt ((float) w * 0.84f);
    const int centre = z.getX() + posBlanca[i] * (w + sep) - sep / 2;
    return { centre - wn / 2, z.getY(), wn, h };
}

int PianoRoll::padA (juce::Point<int> p) const
{
    for (int i = 0; i < pads::numPads; ++i) if (rectPad (i).contains (p)) return i;
    return -1;
}

std::vector<int> PianoRoll::notesDelPad (int i) const
{
    const auto v = padsActuals();
    if (i < 0 || i >= (int) v.size()) return {};
    return notesAcordPad (harmonia::llegeixAcord (v[(size_t) i]));
}

std::vector<int> PianoRoll::notesAcordPad (const harmonia::AcordPad& a) const
{
    if (ambForma()) return guitarra::notes (a, formaGuitarra, afinat());   // 0.49: oberts, powerchords o octaves
    if (padsGuitarra()) return guitarra::notes (a, guitarra::Forma::Oberts, afinat());   // 0.29: la posició de guitarra (sempre a la seva octava real)
    return harmonia::notesPad (a, octavaPads.getValor(), (harmonia::Voicing) voicingPads.getTriat());
}

std::vector<Nota> PianoRoll::rasgueigDe (const std::vector<int>& cordes) const
{
    if (! padsGuitarra() || cordes.empty()) return {};
    const auto* p = guitarra::patro (rasgueigPads);
    if (p == nullptr) return {};
    if (p->baix)   // 1.121: el patró de baix amb l'últim acord tocat (o Do)
    {
        const auto* q = baix::patro (p->id);
        auto ac = harmonia::llegeixAcord (acordProva);
        if (ac.buit()) ac = harmonia::llegeixAcord ("C");
        if (q == nullptr) return {};
        baix::Opcions bo;
        bo.tempo = edicio::tramA (estat.projecte, estat.capcal).tempo; bo.variacio = variacioRasgueig; bo.llavor = llavorRasgueig; bo.octava = octavaGuitarra;
        return baix::toca (ac, {}, -1, *q, juce::jmax (4LL * ticksPerNegra, duradaPads()), bo);
    }
    if (p->piano)   // 0.47: el patró de piano amb l'últim acord tocat (o Do)
    {
        const auto* q = piano::patro (p->id);
        auto ac = harmonia::llegeixAcord (acordProva);
        if (ac.buit()) ac = harmonia::llegeixAcord ("C");
        if (q == nullptr) return {};
        piano::Opcions po;
        po.vel = 0; po.tempo = edicio::tramA (estat.projecte, estat.capcal).tempo; po.variacio = variacioRasgueig; po.llavor = llavorRasgueig;
        return piano::toca (ac, *q, juce::jmax (piano::ticksCompas (q->compas), duradaPads()), po);
    }
    guitarra::Opcions o;
    o.vel = juce::jmax (30, velNova.getValor() - 12);   // els accents pugen fins a +32: que «Vel 100» no saturi
    o.tempo = edicio::tramA (estat.projecte, estat.capcal).tempo;
    o.variacio = variacioRasgueig;   // 0.32
    o.llavor = llavorRasgueig;
    return guitarra::rasgueja (cordes, *p, duradaPads(), o);
}

void PianoRoll::menuRasgueig()
{
    // 0.32: per grups (els bàsics i els dels PDF d'en Roger) i la variació
    juce::PopupMenu m;
    m.addItem (1, "Sense ritme (l'acord sencer, amb la posició de guitarra)"_ca, true, rasgueigPads.empty());
    m.addSeparator();
    std::vector<guitarra::Patro> v = guitarra::propis();   // 0.40: primer els de l'usuari
    std::erase_if (v, [] (const guitarra::Patro& x) { return ! x.de.empty(); });   // 0.53: les variacions pròpies van a la columna
    v.insert (v.end(), guitarra::patrons().begin(), guitarra::patrons().end());
    if (modePiano()) v = guitarra::patronsPiano();   // 0.47
    if (modeBaix()) v = guitarra::patronsBaix();     // 1.121
    std::erase_if (v, [this] (const guitarra::Patro& x) { return amagats::es (x.id) && x.id != rasgueigPads; });   // 1.127
    std::vector<std::string> ids;
    for (auto& p : v) ids.push_back (p.id);
    std::vector<std::string> grups;
    for (auto& p : v) if (std::find (grups.begin(), grups.end(), p.grup) == grups.end()) grups.push_back (p.grup);
    for (auto& g : grups)
    {
        juce::PopupMenu sub;
        bool hiEs = false;
        for (int i = 0; i < (int) v.size(); ++i)
        {
            const auto& p = v[(size_t) i];
            if (p.grup != g) continue;
            auto text = juce::String::fromUTF8 (p.nom.c_str());
            if (p.pasTicks > 0)
                text += (p.compas != "4/4" && p.nom.find (p.compas) == std::string::npos ? "  (" + juce::String (p.compas) + ")" : juce::String())
                        + "     " + juce::String::fromUTF8 (p.dibuix.c_str());
            sub.addItem (10 + i, text, true, rasgueigPads == p.id);
            hiEs = hiEs || rasgueigPads == p.id;
        }
        m.addSubMenu (juce::String::fromUTF8 (g.c_str()), sub, true, juce::Image(), hiEs);
    }
    m.addSeparator();
    juce::PopupMenu var;
    const std::pair<double, const char*> nivells[] = { { 0.0, "Cap (sempre igual)" }, { 0.25, "Poca" }, { 0.5, "Normal" }, { 1.0, "Molta" } };
    for (int k = 0; k < 4; ++k)
        var.addItem (5 + k, juce::String::fromUTF8 (nivells[k].second), true, std::abs (variacioRasgueig - nivells[k].first) < 0.01);
    m.addSubMenu ("Variació (cada compàs una mica diferent)"_ca, var);
    m.addSectionHeader ("Llegenda: p palm · x nota morta · s slap · b greu · t agudes · > accent"_ca);
    juce::Component::SafePointer<PianoRoll> jo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btRasgueig), [jo, ids] (int r)
    {
        if (jo == nullptr || r <= 0) return;
        if (r >= 5 && r <= 8) { const double nv[] = { 0.0, 0.25, 0.5, 1.0 }; jo->variacioRasgueig = nv[r - 5]; return; }
        if (r >= 10 && r - 10 >= (int) ids.size()) return;
        jo->triaRasgueig (r == 1 ? std::string() : ids[(size_t) (r - 10)], false);
    });
}

std::array<std::vector<int>, 12> PianoRoll::acordsTeclat() const
{
    std::array<std::vector<int>, 12> r;
    for (int i = 0; i < 12; ++i) r[(size_t) i] = notesDelPad (i);
    return r;
}

long long PianoRoll::duradaPads() const
{
    switch (selDuradaPads.getTriat())
    {
        case 1: return ticksPerNegra * 2;
        case 2: return ticksPerNegra;
        default: return midi::ticksPerCompas (estat.projecte);
    }
}

void PianoRoll::desaPad (int i, const std::string& nom)
{
    auto* t = pista();
    if (t == nullptr || i < 0 || i >= pads::numPads) return;
    estat.desfes.abans (estat.projecte);
    if ((int) t->pads.size() != pads::numPads) { t->pads = padsActuals(); if (t->presetPads.empty()) t->presetPads = "Acords de la tonalitat"; }
    t->pads[(size_t) i] = nom;
    estat.canviat();
}

void PianoRoll::obreEditorPad (int i)
{
    auto* t = pista();
    if (t == nullptr) return;
    const auto v = padsActuals();
    juce::Component::SafePointer<PianoRoll> jo (this);
    auto ed = std::make_unique<EditorAcord> (harmonia::llegeixAcord (v[(size_t) i]),
        [jo, i] (const harmonia::AcordPad& a) { if (jo != nullptr) jo->desaPad (i, harmonia::textPad (a)); },
        [jo] (const harmonia::AcordPad& a)
        {
            if (jo != nullptr) jo->escoltaAcord (jo->notesAcordPad (a));
        });
    juce::CallOutBox::launchAsynchronously (std::move (ed), localAreaToGlobal (rectPad (i)), nullptr);
}

void PianoRoll::posaPads (const std::vector<std::string>& acords, const std::string& nom)
{
    auto* t = pista();
    if (t == nullptr) return;
    estat.desfes.abans (estat.projecte);
    t->pads = acords;
    t->pads.resize (pads::numPads);
    t->presetPads = nom;
    if (! modePads()) canviaModePads (true);
    info = "Pads: "_ca + txt (nom);
    estat.canviat ("Pads de «"_ca + dibuix::utf8 (t->nom) + "»: "_ca + txt (nom));
}

void PianoRoll::menuPresetsPads()
{
    auto* t = pista();
    if (t == nullptr) return;
    juce::PopupMenu m, pop, funk;
    m.addItem (1, "Acords de la tonalitat ("_ca + juce::String::fromUTF8 (harmonia::nomTonalitat (tonalitat()).c_str()) + ")");
    m.addSeparator();
    const auto& v = pads::presets();
    for (int i = 0; i < (int) v.size(); ++i)
    {
        const auto& p = v[(size_t) i];
        juce::String acords;
        for (int k = 0; k < 4; ++k) acords += (k > 0 ? " " : "") + juce::String (p.acords[(size_t) k]);
        const auto text = juce::String::fromUTF8 (p.titol) + " - " + juce::String::fromUTF8 (p.artista) + "      " + acords + " …";
        (juce::String::fromUTF8 (p.grup) == "Funk" ? funk : pop).addItem (100 + i, text, true, t->presetPads == p.titol);
    }
    // 0.12: una tonalitat qualsevol (nota i escala), amb el mateix sistema que «Acords de la tonalitat».
    juce::PopupMenu tonalitats;
    for (int to = 0; to < 12; ++to)
    {
        juce::PopupMenu esc;
        for (int e = 0; e < (int) harmonia::escales().size() && e < 20; ++e)
            esc.addItem (1000 + to * 20 + e, txt (harmonia::nomTonalitat ({ to, e })));
        tonalitats.addSubMenu (juce::String (harmonia::nomTo (to)), esc);
    }
    m.addSubMenu ("Tonalitat", tonalitats);
    m.addSubMenu ("Pop, rock i indie", pop);
    m.addSubMenu ("Funk", funk);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btPresetPads), [this] (int r)
    {
        auto* tt = pista();
        if (r == 0 || tt == nullptr) return;
        estat.desfes.abans (estat.projecte);
        if (r >= 1000)
        {
            const Tonalitat t { (r - 1000) / 20, (r - 1000) % 20 };
            tt->pads = pads::padsDeTonalitat (t);
            tt->presetPads = "Tonalitat: " + harmonia::nomTonalitat (t);
            info = "Pads: "_ca + txt (tt->presetPads);
            estat.canviat ("Pads de «"_ca + dibuix::utf8 (tt->nom) + "»: "_ca + txt (tt->presetPads));
            return;
        }
        if (r == 1)
        {
            tt->pads.clear();
            tt->presetPads.clear();
            info = "Pads: acords de la tonalitat"_ca;
        }
        else
        {
            const auto& p = pads::presets()[(size_t) (r - 100)];
            tt->pads = pads::padsDePreset (r - 100);
            tt->presetPads = p.titol;
            info = "Pads: "_ca + juce::String::fromUTF8 (p.titol) + " (a les tecles blanques, la seqüència; a les negres, acords de color)"_ca;
        }
        estat.canviat ("Pads de «"_ca + dibuix::utf8 (tt->nom) + "»: "_ca + (r == 1 ? "acords de la tonalitat"_ca : juce::String::fromUTF8 (pads::presets()[(size_t) (r - 100)].titol)));
    });
}

void PianoRoll::pintaPads (juce::Graphics& g)
{
    const auto zc = zonaCarril();
    vintage::panell (g, zc.toFloat());
    if (clip() == nullptr) return;

    const auto v = padsActuals();
    const auto t = tonalitat();
    const auto* pt = const_cast<PianoRoll*> (this)->pista();
    const auto color = pt != nullptr ? EstatEstudi::colorPista (*pt) : tema::midi;
    for (int i = 0; i < pads::numPads; ++i)
    {
        auto r = rectPad (i).toFloat();
        const bool premut = i == padPremut;
        const auto a = harmonia::llegeixAcord (v[(size_t) i]);
        auto cara = vintage::tecla (g, r, premut, premut, color, ! a.buit(), i == padSobre);
        if (a.buit())
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (20.0f));
            g.drawText ("+", cara, juce::Justification::centred, false);
            continue;
        }
        // Les notes de fora de l'escala, un punt taronja a baix (l'acord surt de la tonalitat).
        bool fora = false;
        for (int n : harmonia::notesPad (a)) if (! harmonia::aEscala (n, t)) fora = true;
        g.setColour (premut ? juce::Colours::black : tema::text);
        g.setFont (dibuix::lletra (juce::jlimit (12.0f, 22.0f, cara.getHeight() * 0.32f), true));
        g.drawFittedText (juce::String::fromUTF8 (harmonia::nomPad (a).c_str()), cara.toNearestInt().reduced (4, 2), juce::Justification::centred, 1, 0.7f);
        // La tecla del teclat que el toca (a dalt a l'esquerra) i la inversió (a dalt a la dreta).
        g.setFont (dibuix::lletra (10.0f));
        g.setColour ((premut ? juce::Colours::black : tema::suau).withAlpha (0.8f));
        g.drawText (juce::String (harmonia::nomTo (i)), cara.toNearestInt().reduced (5, 3), juce::Justification::topLeft, false);
        if (a.inversio != 0)
            g.drawText ((a.inversio > 0 ? "inv +" : "inv -") + juce::String (std::abs (a.inversio)), cara.toNearestInt().reduced (5, 3),
                        juce::Justification::topRight, false);
        if (fora)
        {
            g.setColour (tema::accent);
            g.fillEllipse (cara.getCentreX() - 2.5f, cara.getBottom() - 9.0f, 5.0f, 5.0f);
        }
    }
}

//==============================================================================
ZonaEditors::ZonaEditors (EstatEstudi& e, std::function<void (PianoRoll&)> f) : estat (e), configura (std::move (f))
{
    sincronitza();
}

void ZonaEditors::sincronitza()
{
    const int cal = (int) estat.editors.size();
    while (llista.size() > cal) llista.removeLast();
    while (llista.size() < cal)
    {
        auto* pr = llista.add (new PianoRoll (estat, llista.size()));
        if (configura) configura (*pr);
        pr->setDesenganxat (desenganxat);
        addAndMakeVisible (pr);
    }
    for (int i = 0; i < llista.size(); ++i) llista[i]->setIndex (i);
    resized();
    repintaTots();
}

void ZonaEditors::setDesenganxat (bool d)
{
    desenganxat = d;
    for (auto* p : llista) p->setDesenganxat (d);
}

void ZonaEditors::resized()
{
    // Tots de la mateixa alçada (així les referències són iguals), separats per una ratlla.
    auto r = getLocalBounds();
    const int n = llista.size();
    if (n == 0) return;
    const int sep = 3;
    const int alt = (r.getHeight() - sep * (n - 1)) / n;
    for (int i = 0; i < n; ++i)
    {
        llista[i]->setBounds (r.removeFromTop (i == n - 1 ? r.getHeight() : alt));
        r.removeFromTop (sep);
    }
}

//==============================================================================
// 0.20: Drumpad (pista de bateria)
//==============================================================================
void PianoRoll::pintaFilesBateria (juce::Graphics& g)
{
    const auto zg = zonaGraella();
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    if (t == nullptr) return;
    for (int f = 0; f < (int) t->files.size(); ++f)
    {
        const float y = (float) (zg.getY() + f * altNota - desplY);
        if (y > (float) zg.getBottom() || y + (float) altNota < (float) zg.getY()) continue;
        const auto& fila = t->files[(size_t) f];
        juce::Colour fons = (f % 2 == 0) ? juce::Colour (0xff1e1e25) : juce::Colour (0xff1a1a20);
        if (f == estat.filaBateria) fons = fons.brighter (0.12f);
        if (fila.mut) fons = fons.darker (0.5f);
        if (fila.nota == sobreTecla) fons = fons.brighter (0.06f);
        g.setColour (fons);
        g.fillRect (juce::Rectangle<float> ((float) zg.getX(), y, (float) zg.getWidth(), (float) altNota));
        g.setColour (tema::linia.withAlpha (0.6f));
        g.fillRect (juce::Rectangle<float> ((float) zg.getX(), y + (float) altNota - 1.0f, (float) zg.getWidth(), 1.0f));
    }
}

void PianoRoll::pintaNomsBateria (juce::Graphics& g)
{
    const auto zt = zonaTeclat();
    const auto* t = const_cast<PianoRoll*> (this)->pista();
    const auto* c = clip();
    juce::Graphics::ScopedSaveState guarda (g);
    g.reduceClipRegion (zt);
    g.setColour (juce::Colour (0xff141418));
    g.fillRect (zt);
    if (t == nullptr) return;
    std::array<bool, 128> sonant {};
    if (estat.transport != 0 && c != nullptr)
    {
        const double ara2 = midi::ticks (estat.projecte, estat.capcal);
        for (auto& n : c->notes)
            if (tickAbs (n) <= ara2 && tickAbs (n) + 120.0 > ara2) sonant[(size_t) n.to] = true;
    }
    const auto color = EstatEstudi::colorPista (*t);
    for (int f = 0; f < (int) t->files.size(); ++f)
    {
        const auto& fila = t->files[(size_t) f];
        auto r = juce::Rectangle<float> ((float) zt.getX(), (float) (zt.getY() + f * altNota - desplY), (float) zt.getWidth() - 1.0f, (float) altNota);
        if (r.getY() > (float) zt.getBottom() || r.getBottom() < (float) zt.getY()) continue;
        const bool encesa = premudes[(size_t) fila.nota] || sonant[(size_t) fila.nota];
        // 0.28: com les capçaleres de les pistes: fons fosc, llumeta (s'encén quan sona) i la «M» com les tecles M/S
        const bool triada = f == estat.filaBateria;
        g.setColour (triada ? tema::triat : (f % 2 == 0 ? juce::Colour (0xff1c1c22) : juce::Colour (0xff18181d)));
        g.fillRect (r);
        if (triada) { g.setColour (color); g.fillRect (r.withWidth (3.0f)); }
        g.setColour (tema::linia.withAlpha (0.7f));
        g.fillRect (r.withTop (r.getBottom() - 1.0f));
        auto led = juce::Rectangle<float> (r.getX() + 9.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (encesa ? color.brighter (0.4f) : juce::Colour (0xff3a3a43));
        g.fillEllipse (led);
        if (encesa) { g.setColour (color.withAlpha (0.35f)); g.fillEllipse (led.expanded (3.0f)); }
        // «M»: silenci de la fila.
        auto m = r.removeFromRight (24.0f).reduced (2.5f, juce::jmax (1.0f, (r.getHeight() - 16.0f) / 2.0f));
        vintage::tecla (g, m, fila.mut, fila.mut, juce::Colour (0xff6fa8ff));
        g.setColour (fila.mut ? tema::text : tema::textMig);
        g.setFont (dibuix::lletra (9.5f, true));
        g.drawText ("M", m, juce::Justification::centred, false);
        g.setColour (fila.mut ? tema::suau : (triada ? tema::text : tema::textMig));
        g.setFont (dibuix::lletra (juce::jmin (12.5f, (float) altNota - 2.0f), triada));
        g.drawFittedText (juce::String::fromUTF8 ((fila.nom.empty() ? mibase::bateria::nomTipus (fila.tipus) : fila.nom).c_str()),
                          r.withTrimmedLeft (20.0f).reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
    g.setColour (tema::linia);
    g.fillRect (zt.getRight() - 1, zt.getY(), 1, zt.getHeight());
}

FinestraPianoRoll::FinestraPianoRoll (juce::Component& pr, std::function<void()> enTancar)
    : juce::DocumentWindow ("Piano Roll · Mibase"_ca, tema::fons, juce::DocumentWindow::allButtons), tanca (std::move (enTancar))
{
    setUsingNativeTitleBar (true);
    setResizable (true, true);
    setResizeLimits (700, 360, 10000, 10000);
    setContentNonOwned (&pr, false);
    centreWithSize (1280, 720);
    setVisible (true);
}
