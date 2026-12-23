#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include <set>
#include <memory>
#include <mibase/Instrument.h>
#include <mibase/Projecte.h>
#include <mibase/Dinamica.h>
#include <mibase/Reverb.h>
#include <mibase/Equalitzador.h>
#include <mibase/Delay.h>
#include <mibase/Saturacio.h>
#include <mibase/Drive.h>
#include <mibase/Evolve.h>
#include <mibase/Bump.h>
#include <mibase/OneKnobs.h>
#include <mibase/GuitarRack.h>
#include <mibase/Limitador.h>
#include <mibase/Rack.h>
#include <mibase/Harmonitzador.h>

/** 0.19: el temps de la cançó per als plugins (tempo, posició, sonant), perquè els delays i similars vagin a tempo.
    El fil d'àudio el posa al dia a cada bloc (ServeiAudio); els plugins el llegeixen. */
struct RellotgePlugins : public juce::AudioPlayHead
{
    std::atomic<double> tempo { 120.0 }, segons { 0.0 };
    std::atomic<bool> sonant { false };
    std::atomic<int> num { 4 }, den { 4 };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        const double t = tempo.load(), s = segons.load();
        p.setBpm (t);
        p.setTimeInSeconds (s);
        p.setPpqPosition (s * t / 60.0 * (4.0 / juce::jmax (1, den.load())));
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { num.load(), den.load() });
        p.setIsPlaying (sonant.load());
        return p;
    }
    static RellotgePlugins& global() { static RellotgePlugins r; return r; }
};

/** 0.20: una finestra d'instrument amb un panell enganxat a la dreta (l'escala del teclat). El contingut principal
    (l'editor del plugin o el panell del sinte intern) mana l'alçada; si canvia de mida, tot s'hi adapta. */
#include "BarraBypass.h"

class AmbLateral : public juce::Component, private juce::ComponentListener
{
public:
    static constexpr int ampleLateral = 236;
    AmbLateral (juce::Component* principalPropi, std::unique_ptr<juce::Component> lat)
        : principal (principalPropi), lateral (std::move (lat))
    {
        addAndMakeVisible (*principal);
        if (lateral != nullptr) addAndMakeVisible (*lateral);
        principal->addComponentListener (this);
        ajusta();
    }
    ~AmbLateral() override { if (principal != nullptr) principal->removeComponentListener (this); }
    juce::Component* getPrincipal() const noexcept { return principal.get(); }
    void resized() override
    {
        const int l = lateral != nullptr ? ampleLateral : 0;
        if (lateral != nullptr) lateral->setBounds (getWidth() - l, 0, l, getHeight());
        if (! dinsAjusta)
        {
            const juce::ScopedValueSetter<bool> s (dinsAjusta, true);
            principal->setBounds (0, 0, juce::jmax (40, getWidth() - l), getHeight());
        }
    }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1b1b20)); }

private:
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override { if (wasResized && ! dinsAjusta) ajusta(); }
    void ajusta()
    {
        const juce::ScopedValueSetter<bool> s (dinsAjusta, true);
        const int l = lateral != nullptr ? ampleLateral : 0;
        setSize (principal->getWidth() + l, juce::jmax (principal->getHeight(), lateral != nullptr ? 330 : 0));
        if (lateral != nullptr) lateral->setBounds (getWidth() - l, 0, l, getHeight());
    }
    std::unique_ptr<juce::Component> principal, lateral;
    bool dinsAjusta = false;
};

/** 0.19: un plugin VST3 vist pel motor. Fa d'efecte (insert) o d'instrument (pista MIDI): el motor només coneix
    mibase::Efecte i mibase::Instrument. El buffer i el MIDI es preparen fora del fil d'àudio. */
class AdaptadorPlugin : public mibase::Efecte, public mibase::Instrument
{
public:
    explicit AdaptadorPlugin (std::unique_ptr<juce::AudioPluginInstance> p);
    ~AdaptadorPlugin() override;

    void prepara (double fs, int maxBloc) override;
    void processa (float* L, float* R, int n) noexcept override;                                   // efecte
    void processa (const mibase::EventInstrument* ev, int num, float* L, float* R, int n) noexcept override;   // instrument
    void apagaTot() noexcept override { apagar.store (true); }
    int latencia() const noexcept override { return plugin->getLatencySamples(); }

    // 0.56: paràmetres (automatització) i entrada de sidechain (si el plugin en té)
    int numParametres() const override;
    mibase::InfoParametre infoParametre (int i) const override;
    void posaParametre (int i, float v01) noexcept override;
    float parametre (int i) const noexcept override;
    std::string textParametre (int i, float v01) const override;
    bool admetSidechain() const noexcept override { return canalSc >= 0; }
    void posaSidechain (const float* l, const float* r) noexcept override { scL = l; scR = r; }

    juce::AudioPluginInstance& instancia() noexcept { return *plugin; }
    std::string estat() const;
    void posaEstat (const std::string& base64);

    /** 0.25: per al diagnòstic (el fil d'àudio ho apunta sense bloquejos): quantes vegades s'ha cridat com a efecte
        i el pic que hi entra i en surt (l'últim bloc). */
    std::atomic<long long> crides { 0 };
    std::atomic<float> picEntrada { 0.0f }, picSortida { 0.0f };

private:
    void corre (int n) noexcept;

    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> buf;
    juce::MidiBuffer midi;
    int canals = 2, maxBloc = 0;
    std::atomic<bool> apagar { false };
    int canalSc = -1;                        // 0.56: primer canal de l'entrada de sidechain al buffer (-1: no en té)
    const float* scL = nullptr;
    const float* scR = nullptr;
};

/** 0.25: el diagnòstic demana l'informe dels plugins del projecte obert (el posa la pantalla de l'estudi). */
inline std::function<juce::String()>& informePlugins() { static std::function<juce::String()> f; return f; }

/** Els plugins vius del projecte obert: un per insert (per id) i un per pista d'instrument VST3.
    Fil de la interfície. També obre i tanca les seves finestres. */
class ServeiSidechain;

class GestorPlugins
{
public:
    ServeiSidechain* sidechain = nullptr;   // 0.57: per als botons SC de les finestres (el posa l'estudi)
    explicit GestorPlugins (const juce::KnownPluginList& llista);
    ~GestorPlugins();

    /** El plugin viu d'un insert (el mateix mentre no canviï de plugin). nullptr si no s'ha pogut obrir. */
    std::shared_ptr<mibase::Efecte> efecte (const mibase::Insert& x, double fs, int maxBloc);
    /** L'instrument VST3 d'una pista («vst3:<id>»). */
    std::shared_ptr<mibase::Instrument> instrument (const mibase::Pista& t, double fs, int maxBloc);
    /** Còpies noves (per exportar sense tocar els que sonen), amb els ajustos d'ara. */
    std::shared_ptr<mibase::Efecte> efecteNou (const mibase::Insert& x, double fs, int bloc);
    /** Un instrument nou per exportar o fer un Print. 0.83: en mode fora de temps real i, si és VST3, esperant «escalfa»
        segons perquè carregui les mostres (el Kontakt les carrega en segon pla: si no, el començament surt en silenci). */
    std::shared_ptr<mibase::Instrument> instrumentNou (const mibase::Pista& t, double fs, int bloc, double escalfa = 0.0);
    /** 0.83: segons d'espera recomanats abans d'exportar (si hi ha instruments VST3). */
    static constexpr double escalfamentVst3 = 4.0;
    /** 1.132: l'espera de dalt, a part, per fer-la en segon pla (la finestra no es queda quieta i es pot aturar). «avisa» rep
        la part feta; si torna false, es talla i torna false. */
    static bool escalfaInstrument (mibase::Instrument& nou, int bloc, double segons, const std::function<bool (double)>& avisa);

    /** Copia els ajustos dels plugins vius al projecte. Torna cert si n'ha canviat algun. */
    bool desaEstats (mibase::Projecte& p);
    /** 0.27.2: buida les cues de tots els plugins vius (reverbs, delays…): en aturar, en fer play i en moure el capçal.
        Fil de la interfície (els atura un moment amb suspendProcessing, com demana JUCE). */
    void buidaCues();
    /** 0.27: tanca totes les finestres dels plugins (Esc). */
    void tancaFinestres() { finestres.clear(); }
    /** Oblida (i tanca) els que ja no són al projecte. */
    void neteja (const mibase::Projecte& p);

    /** Obre (o porta davant) la finestra del plugin d'un insert (clau = id) o d'una pista (clau = «inst:» + id). */
    /** 0.20: «lateral» (si n'hi ha) fa el panell que va enganxat a la dreta de l'editor (l'escala del teclat). */
    void obreFinestra (const std::string& clau, const juce::String& titol, std::function<std::unique_ptr<juce::Component>()> lateral = {});
    /** 0.55: obre la finestra d'un efecte intern de Mibase (Reverb, 0.56 Dinàmica) d'un insert (el crea si encara no sona,
        per exemple si està apagat). */
    void obreIntern (const mibase::Insert& x, const juce::String& titol);
    /** 0.78: «Implementa a pistes reals» des de la finestra del Vocal Studio (id de l'insert; 0 = quants busos, 1 = implementa, 2 = treu). */
    std::function<int (const std::string& idInsert, int accio)> onAccioRack;
    /** 1.90: el botó BYPASS de les finestres: si l'insert (id) sona, i encén / apaga l'insert. Els posa PantallaEstudi. */
    std::function<bool (const std::string& idInsert)> insertActiu;
    std::function<void (const std::string& idInsert)> commutaInsert;
    /** 0.78: després de desfer/refer, els Vocal Studio vius agafen els ajustos del projecte (si han canviat). */
    void restauraRacks (const mibase::Projecte& p);
    /** 1.25: l'EQ Pro, la Dinàmica i l'Estèreo vius prenen els ajustos del projecte (en recuperar una versió de mescla). */
    void restauraInterns (const mibase::Projecte& p, bool nomesMixAssistant = false);   // 1.26: o només els del Mix Assistant
    static bool esIntern (const std::string& plugin) { return plugin == mibase::reverb::idPlugin || plugin == mibase::dinamica::idPlugin || plugin == mibase::eq::idPlugin
                                                                  || plugin == mibase::delay::idPlugin || plugin == mibase::saturacio::idPlugin
                                                                  || plugin == mibase::drive::idPlugin || plugin == mibase::tune::idPlugin
                                                                  || plugin == mibase::limitador::idPlugin || plugin == mibase::guitarrack::idPlugin
                                                                  || plugin == mibase::evolve::idPlugin || plugin == mibase::bump::idPlugin
                                                                  || mibase::oneknob::esOneKnob (plugin)   // 1.111
                                                                  || mibase::rack::esRack (plugin); }
    /** 0.56: els paràmetres d'un insert (clau = id) o d'un instrument VST3 («inst:» + id de pista). Si l'insert és intern i
        encara no és viu, el crea (sense sonar). nullptr si no n'hi ha. */
    mibase::Parametritzable* parametres (const mibase::Insert& x);
    mibase::Parametritzable* parametresInstrument (const std::string& idPista);
    /** 0.88: els instruments interns amb paràmetres (SUB & BASS): els posa PantallaEstudi. */
    std::function<mibase::Parametritzable* (const std::string& idPista)> instrumentIntern;
    std::function<bool (mibase::Projecte&)> desaInterns;
    /** 0.56: aquest insert accepta sidechain? (els interns, sí; un VST3, si té entrada lateral) */
    bool admetSidechain (const mibase::Insert& x);

    const juce::KnownPluginList& llista() const noexcept { return plugins; }
    /** Menú dels plugins (instruments o efectes), per fabricant. Els ids dels ítems comencen a «base». */
    juce::PopupMenu menu (bool instruments, int base, juce::Array<juce::PluginDescription>& tipus) const;

    static bool esVst3 (const std::string& instrument) { return instrument.rfind ("vst3:", 0) == 0; }
    juce::String getUltimError() const { return ultimError; }
    /** 0.25: com estan els efectes i instruments VST3 del projecte (per al diagnòstic). */
    juce::String informe (const mibase::Projecte& p) const;
    /** 0.68: quantes mostres retarda aquest insert (0 si no en retarda o encara no és viu). */
    int latencia (const std::string& idInsert) const;
    double latenciaMs (const std::string& idInsert) const { return latencia (idInsert) * 1000.0 / (ultimFs > 1000.0 ? ultimFs : 48000.0); }

private:
    void connectaBypass (juce::DocumentWindow& w, const std::string& clau);   // 1.90
    std::shared_ptr<AdaptadorPlugin> crea (const std::string& id, const std::string& estat, double fs, int maxBloc, bool foraTempsReal = false);
    AdaptadorPlugin* viu (const std::string& clau);

    const juce::KnownPluginList& plugins;
    juce::AudioPluginFormatManager formats;
    struct Viu { std::string plugin; std::shared_ptr<AdaptadorPlugin> a; };
    std::map<std::string, Viu> vius;
    /** 0.55: les reverbs internes (insert «intern:reverb»), per id d'insert. «adormides»: inserts apagats (en tornar-los
        a encendre s'oblida la cua vella, perquè no soni de cop). */
    std::map<std::string, std::shared_ptr<mibase::EfecteIntern>> reverbs;   // 0.56: tots els interns (Reverb, Dinàmica)
    std::shared_ptr<mibase::EfecteIntern> creaIntern (const mibase::Insert& x);
    double ultimFs = 48000.0;
    int ultimBloc = 512;
    std::set<std::string> adormides;
    std::set<std::string> sensePreparar;   // creades per la finestra abans de sonar: es preparen en entrar al pla
    std::map<std::string, std::string> fallats;   // clau → plugin que no s'ha pogut obrir (no es torna a provar)
    std::map<std::string, std::unique_ptr<juce::DocumentWindow>> finestres;
    juce::String ultimError;
};
