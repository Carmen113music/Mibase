#include "FinestraSongCreator.h"
#include "FinestraGuitarraSola.h"

#include "Controls.h"
#include "Descarregues.h"   // 1.147
#include "DialegText.h"
#include "Dibuix.h"
#include "EditorEstructura.h"
#include "PianoRoll.h"
#include "EditorRasgueig.h"   // 1.148
#include "mibase/AprenRitme.h"
#include "EscGlobal.h"
#include "Tema.h"

#include "Kits.h"
#include <mibase/BibliotecaCancons.h>
#include <mibase/EscoltaPart.h>
#include <mibase/LectorBaix.h>
#include <mibase/LectorBateria.h>
#include <mibase/XarxaBateria.h>
#include <mibase/Internet.h>
#include <mibase/XarxaAmbient.h>
#include <mibase/DadesCanco.h>
#include <mibase/LectorMetrica.h>
#include "BinaryData.h"
#include <mibase/LectorCancons.h>
#include <mibase/MixAssistant.h>
#include <mibase/PatronsApresos.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <deque>
#include <set>
#include <thread>
#include <optional>
#include <tuple>

/* 1.33: Song Creator, primera peça: el Lector de cançons.
   - S'afegeix un disc (una carpeta amb mp3): es llegeixen les etiquetes (ID3) i el camí (Grup > Disc > «01 - Títol»),
     es pregunta l'estil i les etiquetes del disc i quines cançons hi entren.
   - Un fil a part (prioritat baixa, mai el d'àudio) descodifica cada cançó, la passa a mono a ~11 kHz i l'analitza.
   - Cada fitxa es revisa a mà: estils, etiquetes, tempo (×2, ÷2), tonalitat, noms de les parts, referència, revisada.
   - «Copia el resultat» posa al porta-retalls el resum del disc (per a la prova de fiabilitat). */

namespace
{
    using mibase::cancons::Biblioteca;
    using mibase::cancons::Fitxa;

    juce::String S (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
    std::string U (const juce::String& s) { return s.toStdString(); }

    juce::File carpetaSongCreator()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mibase").getChildFile ("Song Creator");
    }
    juce::File fitxerBiblioteca() { return carpetaSongCreator().getChildFile ("biblioteca.json"); }

    // ---- 1.61: suggeriments d'internet (MusicBrainz sense clau; Last.fm si hi ha clau) ----------------------------------
    juce::File fitxerClauLastfm() { return carpetaSongCreator().getChildFile ("clau-lastfm.txt"); }
    juce::File fitxerTaulaInternet()
    {
        auto f = carpetaSongCreator().getChildFile ("etiquetes-internet.txt");
        if (! f.existsAsFile()) { f.getParentDirectory().createDirectory(); f.replaceWithText (juce::String::fromUTF8 (mibase::internet::taulaPerDefecte().c_str())); }
        return f;
    }

    /** Demana una adreça i en torna el text (buit si no hi ha connexió o falla). */
    std::string baixaText (const std::string& adreca)
    {
        const juce::URL u (juce::String::fromUTF8 (adreca.c_str()));
        auto op = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                      .withExtraHeaders ("User-Agent: " + juce::String::fromUTF8 (mibase::internet::agentUsuari (MIBASE_VERSIO).c_str()) + "\r\nAccept: application/json")
                      .withConnectionTimeoutMs (10000);
        if (auto in = u.createInputStream (op)) return in->readEntireStreamAsString().toStdString();
        return {};
    }

    struct CancoACercar { std::string fitxer, titol; };
    struct ResultatInternet
    {
        bool connexio = false;
        std::vector<std::string> generes;
        std::vector<std::pair<std::string, std::vector<std::string>>> etiquetes;   // fitxer → etiquetes traduïdes
    };

    /** Tota la cerca d'un disc (en un fil a part): MusicBrainz a 1 petició per segon, com demanen. */
    ResultatInternet cercaDisc (const std::string& grup, const std::string& disc, const std::vector<CancoACercar>& cancons,
                                const std::string& clauLastfm, const std::string& textTaula, const std::atomic<bool>& atura)
    {
        namespace in = mibase::internet;
        ResultatInternet r;
        const auto taula = in::taula (textTaula);
        auto mb = [&] (const std::string& url) { if (atura) return std::string(); juce::Thread::sleep (1100); return baixaText (url); };
        const auto cerca = mb (in::urlCercaDisc (grup, disc));
        r.connexio = ! cerca.empty();
        if (! r.connexio) return r;
        if (const auto id = in::idDelDisc (cerca); ! id.empty()) r.generes = in::generes (mb (in::urlGeneresDisc (id)));
        if (r.generes.empty()) r.generes = in::generes (mb (in::urlCercaGrup (grup)));
        for (auto& c : cancons)
        {
            if (atura) break;
            std::vector<std::pair<std::string, int>> tots;
            if (const auto id = in::idDeLaCanco (mb (in::urlCercaCanco (grup, c.titol))); ! id.empty())
                for (auto& e : in::tradueix (in::etiquetesMusicBrainz (mb (in::urlEtiquetesCanco (id))), taula, 1)) tots.push_back ({ e, 100 });
            if (! clauLastfm.empty() && ! atura)
                for (auto& e : in::tradueix (in::etiquetesLastfm (baixaText (in::urlEtiquetesLastfm (grup, c.titol, clauLastfm))), taula)) tots.push_back ({ e, 100 });
            std::vector<std::string> v;
            for (auto& [e, p] : tots) if (std::find (v.begin(), v.end(), e) == v.end()) v.push_back (e);
            r.etiquetes.push_back ({ c.fitxer, v });
        }
        return r;
    }

    const char* extensionsAudio = "*.mp3;*.flac;*.wav;*.ogg;*.aif;*.aiff";

    juce::Colour colorLletra (char l)
    {
        static const juce::Colour c[] = { tema::midi, tema::accent, tema::veu, tema::guitarra, tema::bateria, tema::sinte, tema::audio };
        return c[(size_t) std::max (0, l - 'A') % 7];
    }

    /** 1.69: el color d'una part pel seu nom (totes les estrofes del mateix color...); si el nom no és dels de sempre, per la lletra. */
    juce::Colour colorPart (const mibase::lector::Seccio& s)
    {
        const juce::String n = juce::String::fromUTF8 (s.nom.c_str()).trim().toLowerCase();
        struct P { const char* nom; juce::Colour c; };
        // els mateixos colors que al Creador
        const P ps[] = { { "intro", tema::midi }, { "estrofa", tema::accent }, { "pont", tema::veu }, { "tornada", tema::guitarra },
                         { "solo", tema::errorText }, { "interludi", tema::audio }, { "final", tema::sinte } };
        for (auto& p : ps) if (n.startsWith (p.nom)) return p.c;
        if (n == "c") return tema::bateria;
        return colorLletra (s.lletra);
    }

    // 1.36: els noms d'en Roger: el «Pont» és el que va abans de la tornada i la «C», la part diferent de la segona meitat.
    const char* nomsParts[] = { "Intro", "Estrofa", "Pont", "Tornada", "C", "Solo", "Interludi", "Final" };

    juce::String textBpm (double v) { return juce::String (v, 1).replaceCharacter ('.', ','); }

    // =================================================================================================================
    // 1.34: la separació d'instruments (Demucs). El programa MibaseSeparador va al costat de Mibase; el model es baixa.
    const char* nomModel = "ggml-model-htdemucs-6s-f16.bin";
    const char* urlModel = "https://huggingface.co/datasets/Retrobear/demucs.cpp/resolve/main/ggml-model-htdemucs-6s-f16.bin";
    juce::File fitxerModel() { return carpetaSongCreator().getChildFile ("Models").getChildFile (nomModel); }
    // 1.37: el model per a la targeta gràfica (ONNX, HTDemucs de 4 fonts, 174 MB). El separador fa servir DirectML si hi
    // ha una targeta amb memòria pròpia, i si no, el processador (ONNX Runtime).
    const char* nomModelOnnx = "htdemucs.onnx";
    const char* urlModelOnnx = "https://huggingface.co/Ghilda/htdemucs-onnx/resolve/main/htdemucs.onnx";
    juce::File fitxerModelOnnx() { return carpetaSongCreator().getChildFile ("Models").getChildFile (nomModelOnnx); }
    bool modelOnnxInstallat() { return fitxerModelOnnx().getSize() > 150000000; }
   #if JUCE_WINDOWS
    constexpr bool potOnnx = true;
   #else
    constexpr bool potOnnx = false;
   #endif
    juce::File fitxerSeparador (bool gpu = false)
    {
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
       #if JUCE_WINDOWS
        return exe.getSiblingFile (gpu ? "MibaseSeparadorGPU.exe" : "MibaseSeparador.exe");
       #else
        return exe.getSiblingFile (gpu ? "MibaseSeparadorGPU" : "MibaseSeparador");
       #endif
    }
    bool modelInstallat() { return fitxerModel().getSize() > 50000000; }
    std::atomic<bool> separacioActiva { true };   // el botó «Separa els instruments» (es desa a separa.txt)
    std::atomic<bool> bateriaSeparada { false };   // 1.105: la xarxa de bateria escolta la bateria separada (es desa a bateria.txt)
    std::atomic<bool> mapaSencer { true };        // 1.97: se separa tota la cançó (el mapa de qui toca a cada compàs, sencer; es desa a mapa.txt)
    std::atomic<bool> roformerActiu { false };     // 1.147: el BS-RoFormer (6 instruments, targeta gràfica) en lloc del Demucs
    bool algunModel() { return descarregues::usaRoformer() || (modelInstallat() && fitxerSeparador().existsAsFile()) || (potOnnx && modelOnnxInstallat() && fitxerSeparador (true).existsAsFile()); }
    bool separadorDisponible() { return separacioActiva.load() && algunModel(); }

    /** El resultat d'analitzar una cançó (al fil de missatges). */
    struct Resultat
    {
        mibase::lector::Analisi analisi;
        std::vector<mibase::lector::Graella> bateria;
        std::vector<mibase::lector::CompasBaix> baix;
        std::map<std::string, mibase::lector::EstadistiquesVeu> veu;
        std::vector<mibase::lector::CompasAcomp> acomp;   // 1.92   // 1.43
        std::vector<mibase::lector::CompasPresencia> presencia;   // 1.97: qui toca a cada compàs
        juce::String avisSeparacio;     // buit si ha anat bé (o si no hi ha separador)
        juce::String dispositiu;        // 1.37: amb què s'ha separat (targeta gràfica o processador)
        double segons = 0.0;
        bool separada = false;
        bool graellaDeBateria = false;   // 1.54: els compassos surten de la bateria
        bool bateriaDeSeparada = false;  // 1.105: els cops de la bateria són de la bateria separada (no de la cançó sencera)
        bool bateria44 = false;          // 1.114: i a 44,1 kHz (amb els aguts)
        bool roformer = false;           // 1.147: separada amb el BS-RoFormer
        bool refet = false;              // 1.105: refet amb les dades desades (moure l'u...), no analitzat de nou
        std::vector<std::string> etiquetesAmbient;   // 1.63: escoltant la cançó (en català)
        std::shared_ptr<mibase::lector::DadesCanco> dades;   // 1.66: el que s'ha sentit (per moure l'u sense tornar a analitzar)
    };

    // ---- 1.66: les dades de cada cançó (el que s'ha sentit, temps a temps), comprimides, a «Song Creator/dades» ----
    juce::File fitxerDades (const std::string& canco)
    {
        return carpetaSongCreator().getChildFile ("dades").getChildFile (juce::String::toHexString (juce::String (S (canco)).hashCode64()) + ".mbd");
    }
    /** 1.147: les dades de la mateixa cançó fetes amb l'altre separador (per comparar o tornar enrere sense tornar a analitzar). */
    juce::File fitxerDadesDe (const std::string& canco, int separador)
    {
        const auto f = fitxerDades (canco);
        return f.getParentDirectory().getChildFile (separador == mibase::lector::SepRoformer ? "bsroformer" : "demucs").getChildFile (f.getFileName());
    }
    std::optional<mibase::lector::DadesCanco> llegeixDadesDe (const std::string& canco);
    bool desaDades (const std::string& canco, const mibase::lector::DadesCanco& d)
    {
        // 1.147: si les que hi ha són fetes amb l'altre separador, es guarden
        if (const auto f = fitxerDades (canco); d.separada && f.existsAsFile())
            if (const auto abans = llegeixDadesDe (canco); abans && abans->separada && abans->separador != d.separador)
            {
                const auto g = fitxerDadesDe (canco, abans->separador);
                g.getParentDirectory().createDirectory();
                f.copyFileTo (g);
            }
        const auto bytes = mibase::lector::desa (d);
        juce::MemoryOutputStream mo;
        {
            juce::GZIPCompressorOutputStream gz (mo, 9);
            gz.write (bytes.data(), bytes.size());
        }
        auto f = fitxerDades (canco);
        f.getParentDirectory().createDirectory();
        return f.replaceWithData (mo.getData(), mo.getDataSize());
    }
    std::optional<mibase::lector::DadesCanco> llegeixDadesDe (const std::string& canco)
    {
        juce::MemoryBlock mb;
        if (! fitxerDades (canco).loadFileAsData (mb)) return std::nullopt;
        juce::MemoryInputStream mi (mb, false);
        juce::GZIPDecompressorInputStream gz (mi);
        juce::MemoryOutputStream mo;
        mo.writeFromInputStream (gz, -1);
        return mibase::lector::llegeixDades (std::string ((const char*) mo.getData(), mo.getDataSize()));
    }

    /** El fil que analitza les cançons, una rere l'altra. Mai toca la interfície: el resultat va amb callAsync. */
    class Analitzador : public juce::Thread
    {
    public:
        Analitzador() : juce::Thread ("Mibase - Lector de cancons") { formats.registerBasicFormats(); }
        ~Analitzador() override
        {
            signalThreadShouldExit();
            notify();
            {
                const juce::ScopedLock l (csProces);
                if (proces != nullptr) proces->kill();   // el separador s'atura de seguida
            }
            stopThread (10000);
        }

        std::function<void (const std::string&, const Resultat&)> onFet;   // al fil de missatges

        /** 1.62: el primer temps mogut a mà (0..3 temps) d'una cançó, per a la propera anàlisi. */
        void posaDesplacament (const std::string& f, int d, const std::vector<mibase::lector::AjustU>& aj = {}, const std::string& compas = {},
                               double factorTemps = 1.0, const mibase::tap::Nodes& tap = {})
        {
            const juce::ScopedLock l (cs);
            if (tap.empty()) taps.erase (f); else taps[f] = tap;   // 1.145
            if (std::abs (factorTemps - 1.0) < 1e-9) factorsTemps.erase (f); else factorsTemps[f] = factorTemps;   // 1.102
            if (compas.empty()) compassosForcats.erase (f); else compassosForcats[f] = compas;   // 1.99
            if (d == 0) desplacaments.erase (f); else desplacaments[f] = d;
            if (aj.empty()) ajustos.erase (f); else ajustos[f] = aj;   // 1.67
        }

        void afegeix (const std::string& f)
        {
            {
                const juce::ScopedLock l (cs);
                if (std::find (cua.begin(), cua.end(), f) != cua.end() || f == actual) return;
                cua.push_back (f);
            }
            if (! isThreadRunning()) startThread (juce::Thread::Priority::background);
            notify();
        }
        void treu (const std::string& f)
        {
            const juce::ScopedLock l (cs);
            cua.erase (std::remove (cua.begin(), cua.end(), f), cua.end());
        }
        /** 1.106: treu totes les cançons de la cua (la que s'està analitzant ara s'acaba). Torna les que s'han tret. */
        std::vector<std::string> buidaCua()
        {
            const juce::ScopedLock l (cs);
            std::vector<std::string> v (cua.begin(), cua.end());
            cua.clear();
            return v;
        }
        std::string enCurs() const { const juce::ScopedLock l (cs); return actual; }
        int pendents() const { const juce::ScopedLock l (cs); return (int) cua.size() + (actual.empty() ? 0 : 1); }
        float progres() const { return prog.load(); }
        bool separant() const { return fase.load() == 1; }

    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                std::string f;
                {
                    const juce::ScopedLock l (cs);
                    if (! cua.empty()) { f = cua.front(); cua.pop_front(); actual = f; prog = 0.0f; }
                }
                if (f.empty()) { wait (400); continue; }
                const auto r = analitza (juce::File (S (f)));
                {
                    const juce::ScopedLock l (cs);
                    actual.clear();
                }
                fase = 0;
                if (threadShouldExit()) break;
                auto fet = onFet;
                juce::MessageManager::callAsync ([fet, f, r] { if (fet) fet (f, r); });
            }
        }

        Resultat analitza (const juce::File& fitxer)
        {
            Resultat res;
            auto& a = res.analisi;
            const bool separa = separadorDisponible();
            const float pesMescla = separa ? 0.2f : 1.0f;   // amb la separació, la mescla és només el principi
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (fitxer));
            if (r == nullptr) { a.error = "No es pot llegir el fitxer (format no reconegut o fitxer malmès)"; return res; }
            const double fs = r->sampleRate;
            const auto llarg = r->lengthInSamples;
            if (fs <= 0.0 || llarg <= 0) { a.error = "El fitxer no té so"; return res; }
            if ((double) llarg / fs > 1200.0) { a.error = "La cançó és massa llarga (més de 20 minuts)"; return res; }
            const int canals = (int) juce::jlimit (1u, 2u, r->numChannels);
            juce::AudioBuffer<float> estereo (2, (int) llarg);
            for (juce::int64 p = 0; p < llarg; p += 65536)
            {
                const int n = (int) std::min<juce::int64> (65536, llarg - p);
                r->read (&estereo, (int) p, n, p, true, canals > 1);
                prog = pesMescla * 0.25f * (float) p / (float) llarg;
                if (threadShouldExit()) return res;
            }
            if (canals == 1) estereo.copyFrom (1, 0, estereo, 0, 0, (int) llarg);
            r.reset();
            {
                std::vector<float> mono ((size_t) llarg);
                for (int i = 0; i < (int) llarg; ++i) mono[(size_t) i] = 0.5f * (estereo.getSample (0, i) + estereo.getSample (1, i));
                // 1.52: la bateria, amb la xarxa entrenada sobre la cançó sencera (no cal la separació)
                std::vector<mibase::lector::Activacio> act;
                if (const auto& x = xarxa(); x.llesta())
                {
                    fase = 2;
                    act = x.activacions (mono.data(), mono.size(), fs, [this, pesMescla] (float p)
                    {
                        prog = pesMescla * (0.25f + 0.45f * p);
                        return ! threadShouldExit();
                    });
                    fase = 0;
                    if (threadShouldExit()) return res;
                }
                // 1.63: com sona (agressiva, trista, ballable...): 16 trossos de 3 s repartits per la cançó
                if (const auto& xa = xarxaAmbient(); xa.llesta())
                {
                    const auto amb = xa.escolta (mono.data(), mono.size(), fs, 16, [this] (float) { return ! threadShouldExit(); });
                    res.etiquetesAmbient = mibase::lector::etiquetesAmbient (amb);
                    if (threadShouldExit()) return res;
                }
                // 1.54: els temps i els compassos, a partir de la bateria (si n'hi ha prou)
                auto graella = act.empty() ? std::nullopt : mibase::lector::graellaDeLaBateria (act);
                int desplacament = 0;
                {
                    const juce::ScopedLock l (cs);
                    if (auto it = desplacaments.find (actual); it != desplacaments.end()) desplacament = it->second;
                    auto ia = ajustos.find (actual);
                    ajustosActuals = ia != ajustos.end() ? ia->second : std::vector<mibase::lector::AjustU> {};
                }
                if (desplacament != 0)   // 1.62: en Roger ha mogut l'u
                {
                    if (! graella) graella = mibase::lector::GraellaExterna {};
                    graella->desplacament = desplacament;
                }
                double fsN = fs;
                auto petit = mibase::lector::redueix (mono.data(), mono.size(), fs, fsN);
                std::vector<float>().swap (mono);
                a = mibase::lector::analitza (petit.data(), petit.size(), fsN, [this, pesMescla] (float p)
                {
                    prog = pesMescla * (0.7f + 0.3f * p);
                    return ! threadShouldExit();
                }, graella ? &*graella : nullptr);
                res.graellaDeBateria = graella.has_value() && ! graella->temps.empty();
                if (a.correcte && a.escoltat != nullptr)   // 1.66
                {
                    res.dades = std::make_shared<mibase::lector::DadesCanco>();
                    res.dades->escoltat = *a.escoltat;
                    res.dades->graellaDeBateria = res.graellaDeBateria;
                    if (! act.empty()) res.dades->cops = mibase::lector::copsXarxa (act);
                    // 1.99: el compàs (el que trobi el Lector o el que hagi triat en Roger) i, si no és de 4 temps, els compassos refets
                    std::string forcat;
                    {
                        const juce::ScopedLock l (cs);
                        if (auto it = compassosForcats.find (actual); it != compassosForcats.end()) forcat = it->second;
                    }
                    mibase::lector::posaMetrica (*res.dades, forcat);
                    auto esc = std::make_shared<const mibase::lector::Escoltat> (res.dades->escoltat);
                    if (res.dades->escoltat.tempsPerCompas != 4)
                    {
                        auto a2 = mibase::lector::reagrupa (*esc, desplacament);
                        if (a2.correcte) a = std::move (a2);
                    }
                    else { a.nomCompas = esc->nomCompas; a.ternari = esc->ternari; a.seguretatCompas = esc->seguretatCompas; }
                    a.escoltat = esc;
                }
                if (a.correcte && ! act.empty()) res.bateria = mibase::lector::graellaDeCops (mibase::lector::copsXarxa (act), a);
                desplacamentActual = desplacament;
            }
            if (a.correcte && separa && ! threadShouldExit()) separa44 (estereo, fs, res);
            // 1.66: el resultat final surt de les dades (com quan es mou l'u), i les dades es desen
            if (a.correcte && res.dades != nullptr && ! threadShouldExit())
            {
                res.dades->separada = res.separada;
                mibase::lector::arrodoneix (*res.dades);
                // 1.102: si en Roger ha doblat o partit el tempo, el resultat surt dels temps refets (les dades es desen com eren)
                double factor = 1.0;
                std::string forcat;
                mibase::tap::Nodes picats;
                {
                    const juce::ScopedLock l (cs);
                    if (auto it = factorsTemps.find (actual); it != factorsTemps.end()) factor = it->second;
                    if (auto it = taps.find (actual); it != taps.end()) picats = it->second;
                    if (auto it = compassosForcats.find (actual); it != compassosForcats.end()) forcat = it->second;
                }
                auto ambTempo = *res.dades;
                if (std::abs (factor - 1.0) > 1e-9 || ! picats.empty())
                {
                    mibase::tap::posaTemps (ambTempo, picats);
                    mibase::lector::canviaTempo (ambTempo, factor);
                    mibase::lector::posaMetrica (ambTempo, forcat);
                }
                auto rc = mibase::lector::reconstrueix (ambTempo, desplacamentActual, ajustosActuals);
                if (rc.analisi.correcte)
                {
                    rc.analisi.escoltat = a.escoltat;
                    res.analisi = std::move (rc.analisi);
                    if (! rc.bateria.empty()) res.bateria = std::move (rc.bateria);
                    if (res.separada) { res.baix = std::move (rc.baix); res.veu = std::move (rc.veu); res.acomp = std::move (rc.acomp); res.presencia = std::move (rc.presencia); }
                }
                desaDades (actual, *res.dades);
            }
            return res;
        }

        // La separació: els trossos de la cançó (la primera vegada de cada part) a 44,1 kHz en un fitxer temporal,
        // MibaseSeparador, i després la bateria i el baix a MIDI. Els compassos no separats fan servir els de la seva part.
        void separa44 (juce::AudioBuffer<float>& estereo, double fs, Resultat& res)
        {
            fase = 1;
            auto& a = res.analisi;
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase Lector")
                                 .getChildFile (juce::String (juce::Time::currentTimeMillis()));
            dir.createDirectory();
            struct Neteja { juce::File d; ~Neteja() { d.deleteRecursively(); } } neteja { dir };
            const auto entrada = dir.getChildFile ("entrada.f32");

            // Els trossos, amb 1,5 s de context a cada costat (Demucs separa millor si sent el que hi ha abans i després)
            // 1.97: amb el mapa sencer, tota la cançó (si no, la primera vegada de cada part)
            const auto trossos = mapaSencer && a.numCompassos() > 0 ? std::vector<mibase::lector::Tros> { { 0, a.numCompassos() } }
                                                                     : mibase::lector::trossosASeparar (a);
            const double durada = (double) estereo.getNumSamples() / fs;
            std::vector<RangTros> rangs;   // segons a la cançó i on comença al fitxer (mostres a 44,1 kHz)
            size_t total44 = 0;
            for (auto& t : trossos)
            {
                const double i0 = std::max (0.0, mibase::lector::iniciDeCompas (a, t.compasIni) - 1.5);
                const double i1 = std::min (durada, mibase::lector::iniciDeCompas (a, t.compasFi) + 1.5);
                if (i1 <= i0) continue;
                rangs.push_back ({ i0, i1, total44 });
                total44 += (size_t) ((i1 - i0) * 44100.0) + 22050;   // + mig segon de silenci entre trossos
            }
            if (rangs.empty()) { res.avisSeparacio = "No hi ha res per separar"; return; }
            {
                std::vector<float> inter (total44 * 2, 0.0f);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float* x = estereo.getReadPointer (ch);
                    for (auto& r : rangs)
                    {
                        const int s0 = (int) (r.ini * fs), s1 = std::min (estereo.getNumSamples(), (int) (r.fi * fs));
                        const int n44 = (int) ((double) (s1 - s0) * 44100.0 / fs);
                        if (std::abs (fs - 44100.0) < 1.0)
                            for (int i = 0; i < s1 - s0; ++i) inter[(r.a44 + (size_t) i) * 2 + (size_t) ch] = x[s0 + i];
                        else
                        {
                            std::vector<float> y ((size_t) n44);
                            juce::LagrangeInterpolator li;
                            li.process (fs / 44100.0, x + s0, y.data(), n44, s1 - s0, 0);
                            for (int i = 0; i < n44; ++i) inter[(r.a44 + (size_t) i) * 2 + (size_t) ch] = y[(size_t) i];
                        }
                    }
                }
                estereo.setSize (1, 1);   // ja no cal: es deixa la memòria al separador
                juce::FileOutputStream out (entrada);
                if (! out.openedOk() || ! out.write (inter.data(), inter.size() * sizeof (float)))
                {
                    res.avisSeparacio = "No s'ha pogut escriure el fitxer temporal per separar els instruments";
                    return;
                }
            }
            const int fils = juce::jlimit (1, 4, juce::SystemStats::getNumCpus() - 2);
            // Primer el model ONNX (targeta gràfica); si falla i hi ha el de demucs.cpp, es torna a provar amb aquest.
            std::vector<juce::File> models;
            if (roformerActiu && descarregues::usaRoformer()) models.push_back (descarregues::modelRoformer());   // 1.147
            if (potOnnx && modelOnnxInstallat() && fitxerSeparador (true).existsAsFile()) models.push_back (fitxerModelOnnx());
            if (modelInstallat() && fitxerSeparador().existsAsFile()) models.push_back (fitxerModel());
            juce::int64 codi = -1;
            for (size_t im = 0; im < models.size() && codi != 0; ++im)
            {
                if (im > 0) for (const char* nom : { "drums", "bass", "other", "vocals", "guitar", "piano", "drums44" }) dir.getChildFile (juce::String (nom) + ".f32").deleteFile();
                res.roformer = models[im].hasFileExtension ("gguf");
                // 1.114: amb la bateria separada (i tota la cançó), també la bateria a 44,1 kHz per a la xarxa
                const bool bat44 = bateriaSeparada && trossos.size() == 1 && trossos[0].compasIni == 0;
                codi = executaSeparador (models[im], entrada, dir, fils, res, bat44);
                if (threadShouldExit()) return;
                if (codi != 0 && im + 1 < models.size())
                    res.avisSeparacio = res.roformer ? "El BS-RoFormer no ha anat ("_ca + motiuRoformer ((int) codi) + "): s'ha fet amb el Demucs"
                                                     : "La targeta gràfica no ha anat (codi "_ca + juce::String ((int) codi) + "): s'ha fet amb el processador";
            }
            if (codi != 0 || ! dir.getChildFile ("drums.f32").existsAsFile())
            {
                res.avisSeparacio = "El separador d'instruments ha fallat (codi " + juce::String ((int) codi) + ")";
                return;
            }
            recompon (a, dir, rangs, trossos, durada, res);
        }

        static juce::String motiuRoformer (int codi)   // 1.147
        {
            switch (codi)
            {
                case 4: return "no s'ha pogut obrir el model"_ca;
                case 6: return "ha fallat separant, potser per falta de memòria de la targeta"_ca;
                case 8: return "no s'ha trobat cap targeta gràfica amb Vulkan"_ca;
                case 9: return "la targeta donava un resultat dolent"_ca;
                default: return "codi "_ca + juce::String (codi);
            }
        }

        // Engega MibaseSeparador amb un model i n'espera el final (llegint-ne el progrés, el dispositiu i els segons).
        juce::int64 executaSeparador (const juce::File& model, const juce::File& entrada, const juce::File& dir, int fils, Resultat& res, bool bat44 = false)
        {
            const bool gpu = model.hasFileExtension ("onnx");
            juce::StringArray args { (model.hasFileExtension ("gguf") ? descarregues::programaRoformer() : fitxerSeparador (gpu)).getFullPathName(), model.getFullPathName(),
                                           entrada.getFullPathName(), dir.getFullPathName(), juce::String (fils) };
            if (bat44) args.add ("bateria44");
            auto p = std::make_unique<juce::ChildProcess>();
            if (! p->start (args, juce::ChildProcess::wantStdOut))
            {
                res.avisSeparacio = "No s'ha pogut engegar el separador d'instruments";
                return -1;
            }
            {
                const juce::ScopedLock l (csProces);
                proces = p.get();
            }
            std::string linia;
            double tros = 0.0;
            char buf[512];
            for (;;)
            {
                const int n = p->readProcessOutput (buf, sizeof (buf));
                if (n <= 0) { if (! p->isRunning()) break; juce::Thread::sleep (50); if (threadShouldExit()) break; continue; }
                for (int i = 0; i < n; ++i)
                {
                    if (buf[i] != '\n') { linia += buf[i]; continue; }
                    if (linia.rfind ("PROGRES ", 0) == 0) prog = 0.2f + 0.75f * (float) std::atof (linia.c_str() + 8);
                    else if (linia.rfind ("DISPOSITIU ", 0) == 0) res.dispositiu = S (linia.substr (11)).trim();
                    else if (linia.rfind ("TROS ", 0) == 0) tros = std::atof (linia.c_str() + 5) / 44100.0;   // 1.147
                    else if (linia.rfind ("SEGONS ", 0) == 0) res.segons = std::atof (linia.c_str() + 7);
                    linia.clear();
                }
                if (threadShouldExit()) break;
            }
            {
                const juce::ScopedLock l (csProces);
                proces = nullptr;
            }
            if (threadShouldExit()) { p->kill(); return -1; }
            p->waitForProcessToFinish (5000);
            if (tros > 0.0) res.dispositiu += " \xc2\xb7 trossos de "_ca + juce::String (tros, 1).replaceCharacter ('.', ',') + " s";
            return (juce::int64) p->getExitCode();
        }

        struct RangTros { double ini, fi; size_t a44; };
        void recompon (mibase::lector::Analisi& a, const juce::File& dir, const std::vector<RangTros>& rangs,
                       const std::vector<mibase::lector::Tros>& trossos, double durada, Resultat& res)
        {
            // Torna a posar cada tros al seu lloc de la cançó (a 22 050 Hz; la resta, silenci)
            const double fsS = 22050.0;
            const size_t llarg = (size_t) (durada * fsS) + 1;
            auto recolloca = [&] (const char* nom)
            {
                std::vector<float> tot (llarg, 0.0f);
                juce::MemoryBlock mb;
                dir.getChildFile (nom).loadFileAsData (mb);
                const auto* x = (const float*) mb.getData();
                const size_t n = mb.getSize() / sizeof (float);
                for (auto& r : rangs)
                {
                    const size_t d0 = (size_t) (r.ini * fsS), o0 = r.a44 / 2;
                    const size_t q = (size_t) ((r.fi - r.ini) * fsS);
                    for (size_t i = 0; i < q && o0 + i < n && d0 + i < llarg; ++i) tot[d0 + i] = x[o0 + i];
                }
                return tot;
            };
            const auto origen = mibase::lector::origenDeCompassos (a, trossos);
            {
                const auto bat = recolloca ("drums.f32");
                // 1.105 (per provar): la xarxa de bateria, sobre la bateria separada en comptes de la cançó sencera. Només si
                // s'ha separat tota la cançó (mapa sencer); els temps i els compassos continuen sortint de la cançó sencera
                if (bateriaSeparada && trossos.size() == 1 && trossos[0].compasIni == 0 && res.dades != nullptr)
                    if (const auto& x = xarxa(); x.llesta())
                    {
                        // 1.114: si hi és, la bateria a 44,1 kHz (amb els aguts del charles, el ride i els plats); si no, la de 22 kHz
                        std::vector<float> bat44;
                        {
                            juce::MemoryBlock mb;
                            if (dir.getChildFile ("drums44.f32").loadFileAsData (mb) && ! rangs.empty())
                            {
                                const auto* x44 = (const float*) mb.getData();
                                const size_t n44 = mb.getSize() / sizeof (float);
                                bat44.assign ((size_t) (durada * 44100.0) + 1, 0.0f);
                                for (auto& r : rangs)
                                {
                                    const size_t d0 = (size_t) (r.ini * 44100.0), o0 = r.a44;
                                    const size_t q = (size_t) ((r.fi - r.ini) * 44100.0);
                                    for (size_t i = 0; i < q && o0 + i < n44 && d0 + i < bat44.size(); ++i) bat44[d0 + i] = x44[o0 + i];
                                }
                            }
                        }
                        res.bateria44 = ! bat44.empty();
                        if (res.bateria44) res.dispositiu += " \xc2\xb7 bateria a 44,1 kHz";
                        const auto act2 = bat44.empty() ? x.activacions (bat.data(), bat.size(), fsS, [this] (float) { return ! threadShouldExit(); })
                                                        : x.activacions (bat44.data(), bat44.size(), 44100.0, [this] (float) { return ! threadShouldExit(); });
                        if (! act2.empty() && ! threadShouldExit())
                        {
                            res.dades->cops = mibase::lector::copsXarxa (act2);
                            res.bateria = mibase::lector::graellaDeCops (res.dades->cops, a);
                            res.bateriaDeSeparada = true;
                        }
                    }
                // si la xarxa no ha pogut (sense pesos), el detector d'abans sobre la bateria separada
                if (res.bateria.empty())
                {
                    res.bateria = mibase::lector::transcriuBateria (bat.data(), bat.size(), fsS, a);
                    mibase::lector::ompleDesDelOrigen (res.bateria, origen, mibase::lector::Graella {});
                    if (res.dades != nullptr)
                        mibase::lector::compassosASetzenes (res.bateria, mibase::lector::temps1 (a), res.dades->escoltat.perTemps.size(), res.dades->bateria16,
                                                            a.tempsPerCompas);
                }
                bool diag = false;
                { const juce::ScopedLock l (cs); diag = desaBat.erase (actual) > 0; }
                if (diag) escriuDiagnosi (bat, fsS, a, res.bateria);
            }
            // 1.62: els acords, sobretot de l'acompanyament (guitarres, sintes, teclats); el baix només ajuda
            // 1.66: es guarda el que s'ha sentit, temps a temps; els acords, el baix i la veu es fan després (reconstrueix)
            const int t0 = mibase::lector::temps1 (a);
            const size_t nT = a.temps.size() > 0 ? a.temps.size() - 1 : 0;
            auto separatDeDebo = [&] (size_t temps)   // el compàs d'aquest temps és separat de debò (no copiat)?
            {
                if ((long long) temps < t0) return false;
                const size_t c = (temps - (size_t) t0) / (size_t) a.tempsPerCompas;   // 1.99
                return c < origen.size() && origen[c] == (int) c;
            };
            if (res.dades == nullptr) res.dades = std::make_shared<mibase::lector::DadesCanco>();
            auto& dd = *res.dades;
            if (dir.getChildFile ("other.f32").existsAsFile())
            {
                auto ot = recolloca ("other.f32");
                // 1.147: amb el BS-RoFormer, els acords surten de la guitarra, el piano i la resta junts (com la «resta» del Demucs de 4)
                if (res.roformer)
                    for (const char* nom : { "guitar.f32", "piano.f32" })
                    {
                        const auto x = recolloca (nom);
                        for (size_t i = 0; i < ot.size() && i < x.size(); ++i) ot[i] += x[i];
                    }
                dd.acomp = mibase::lector::cromaPerTemps (ot.data(), ot.size(), fsS, a.temps, a.afinacio);
                mibase::lector::acompPerSetzenes (ot.data(), ot.size(), fsS, a.temps, dd.acompAtac, dd.acompNivell);   // 1.92
                dd.acompValid.assign (dd.acomp.size(), 0);
                for (size_t i = 0; i < dd.acompValid.size(); ++i) dd.acompValid[i] = separatDeDebo (i) ? 1 : 0;
            }
            if (dir.getChildFile ("bass.f32").existsAsFile())
            {
                const auto bx = recolloca ("bass.f32");
                auto baix = mibase::lector::transcriuBaix (bx.data(), bx.size(), fsS, a);
                dd.baixNotes = mibase::lector::notesBaix (bx.data(), bx.size(), fsS, a);   // 1.100: en segons (setzenes i tresets)
                mibase::lector::ompleDesDelOrigen (baix, origen, mibase::lector::CompasBaix {});
                mibase::lector::compassosASetzenes (baix, t0, nT, dd.baixNota, dd.baixAtac, a.tempsPerCompas);
                dd.baixValid.assign (dd.baixNota.size(), 0);
                for (size_t i = 0; i < dd.baixValid.size(); ++i) dd.baixValid[i] = separatDeDebo (i / 4) ? 1 : 0;
            }
            // 1.43: com canta la veu de cada part (les notes es guarden a les dades; a la fitxa, només estadístiques)
            if (dir.getChildFile ("vocals.f32").existsAsFile())
            {
                const auto vx = recolloca ("vocals.f32");
                dd.veu = mibase::lector::transcriuVeu (vx.data(), vx.size(), fsS, a);
            }
            // 1.97: el nivell de cada instrument, per setzenes (per al mapa de qui toca a cada compàs)
            {
                const char* fitxers[mibase::lector::numFontsPresencia] = { "drums.f32", "bass.f32", "vocals.f32", "guitar.f32", "piano.f32", "other.f32" };
                for (int ff = 0; ff < mibase::lector::numFontsPresencia; ++ff)
                {
                    dd.font16[(size_t) ff].clear();
                    dd.copsFont[(size_t) ff].clear();
                    if (! dir.getChildFile (fitxers[ff]).existsAsFile()) continue;
                    const auto x = recolloca (fitxers[ff]);
                    dd.font16[(size_t) ff] = mibase::lector::nivellPerSetzenes (x.data(), x.size(), fsS, a.temps);
                    // 1.100: els cops de la guitarra, el piano i la resta, en segons (per als ritmes en tresets o de 3 temps)
                    if (ff == mibase::lector::PGuitarra || ff == mibase::lector::PPiano || ff == mibase::lector::PResta)
                        dd.copsFont[(size_t) ff] = mibase::lector::copsInstrument (x.data(), x.size(), fsS);
                }
                dd.fontValid.assign (nT, 0);
                for (size_t i = 0; i < nT; ++i) dd.fontValid[i] = separatDeDebo (i) ? 1 : 0;
            }
            // 1.104: què fa l'acompanyament (guitarres, piano i la resta, junts): rasgueig, arpegi, riff, lead...
            {
                std::vector<float> ac;
                for (const char* nom : { "guitar.f32", "piano.f32", "other.f32" })
                {
                    if (! dir.getChildFile (nom).existsAsFile()) continue;
                    const auto x = recolloca (nom);
                    if (ac.empty()) ac = x;
                    else for (size_t i = 0; i < ac.size() && i < x.size(); ++i) ac[i] += x[i];
                }
                dd.altres = ac.empty() ? mibase::lector::EscoltaAltres {} : mibase::lector::escoltaAltres (ac.data(), ac.size(), fsS, a.afinacio);
            }
            // 1.147: i la guitarra i el piano, cadascun pel seu compte (amb el Demucs no surten prou nets)
            dd.separador = res.roformer ? mibase::lector::SepRoformer : mibase::lector::SepDemucs;
            dd.sols = {};
            dd.copsGuitarra = {};
            if (res.roformer)
                for (auto [nom, q] : { std::pair { "guitar.f32", mibase::lector::SolGuitarra }, std::pair { "piano.f32", mibase::lector::SolPiano } })
                {
                    const auto x = recolloca (nom);
                    auto& sol = dd.sols[(size_t) q];
                    mibase::lector::acompPerSetzenes (x.data(), x.size(), fsS, a.temps, sol.atac, sol.nivell);
                    sol.escolta = mibase::lector::escoltaAltres (x.data(), x.size(), fsS, a.afinacio);
                    if (q == mibase::lector::SolGuitarra)   // 1.148: els cops i les notes, per aprendre'n els patrons
                        dd.copsGuitarra = mibase::guitarra::escoltaCanco (x.data(), x.size(), fsS, [this] (double) { return ! threadShouldExit(); });
                }
            res.separada = true;
            prog = 1.0f;
        }

        juce::AudioFormatManager formats;
        juce::CriticalSection cs, csProces;
        std::deque<std::string> cua;
        std::string actual;
        std::map<std::string, int> desplacaments;   // 1.62
        std::map<std::string, std::string> compassosForcats;   // 1.99: el compàs triat a mà
        std::map<std::string, mibase::tap::Nodes> taps;        // 1.145
        std::map<std::string, double> factorsTemps;            // 1.102: el tempo doblat o a la meitat
        int desplacamentActual = 0;                 // 1.66
        std::map<std::string, std::vector<mibase::lector::AjustU>> ajustos;   // 1.67
        std::vector<mibase::lector::AjustU> ajustosActuals;
        std::set<std::string> desaBat;   // 1.51: de quines cançons s'ha de desar la bateria separada (diagnosi)

    public:
        static const mibase::lector::XarxaBateria& xarxa()
        {
            static const mibase::lector::XarxaBateria x = []
            {
                mibase::lector::XarxaBateria n;
                n.carrega (BinaryData::adtof_bateria_bin, (size_t) BinaryData::adtof_bateria_binSize);
                return n;
            }();
            return x;
        }
        static const mibase::lector::XarxaAmbient& xarxaAmbient()   // 1.63
        {
            static const mibase::lector::XarxaAmbient x = []
            {
                mibase::lector::XarxaAmbient n;
                n.carrega (BinaryData::essentia_ambient_bin, (size_t) BinaryData::essentia_ambient_binSize);
                return n;
            }();
            return x;
        }
        static juce::File carpetaDiagnosi() { return juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Mibase bateria"); }
        void desaBateria (const std::string& f)
        {
            { const juce::ScopedLock l (cs); desaBat.insert (f); }
            afegeix (f);
        }
    private:
        // 1.51: la bateria separada (wav) i el que n'ha tret el Lector (txt), per poder-ho ajustar amb exemples reals
        void escriuDiagnosi (const std::vector<float>& bat, double fs, const mibase::lector::Analisi& a, const std::vector<mibase::lector::Graella>& g)
        {
            const auto d = carpetaDiagnosi();
            d.createDirectory();
            const auto nom = juce::File::createLegalFileName (juce::File (S (actual)).getFileNameWithoutExtension());
            const auto fw = d.getChildFile (nom + " - bateria.wav");
            fw.deleteFile();
            if (auto os = std::unique_ptr<juce::OutputStream> (fw.createOutputStream()))
            {
                juce::WavAudioFormat wav;
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), fs, 1, 16, {}, 0)))
                {
                    os.release();
                    const float* canals[1] = { bat.data() };
                    w->writeFromFloatArrays (canals, 1, (int) bat.size());
                }
            }
            juce::String t;
            t << "Mibase " << MIBASE_VERSIO << "\n" << S (actual) << "\nbpm " << a.bpm << "\niniciCompas " << a.iniciCompas << "\ntemps";
            for (double x : a.temps) t << " " << juce::String (x, 4);
            t << "\n\n# compas: bombo | caixa | charles  (x = cop, . = res, per setzenes)\n";
            for (size_t c = 0; c < g.size(); ++c)
            {
                t << juce::String ((int) c + 1).paddedLeft (' ', 3) << ":";
                for (int ca = 0; ca < mibase::lector::Plat; ++ca)
                {
                    t << " ";
                    for (int st = 0; st < 16; ++st) t << (g[c][(size_t) ca][(size_t) st] > 0 ? "x" : ".");
                }
                t << "\n";
            }
            d.getChildFile (nom + " - bateria.txt").replaceWithText (t);
        }
    public:
        std::atomic<float> prog { 0.0f };
        std::atomic<int> fase { 0 };
        juce::ChildProcess* proces = nullptr;
    };

    // =================================================================================================================
    /** Una fila de llista simple: el model crida funcions (així el Contingut no ha de ser tres models alhora). */
    struct ModelLlista : public juce::ListBoxModel
    {
        std::function<int()> files;
        std::function<void (int, juce::Graphics&, int, int, bool)> pinta;
        std::function<void (int)> tria;
        int getNumRows() override { return files ? files() : 0; }
        void paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool sel) override { if (pinta) pinta (r, g, w, h, sel); }
        void selectedRowsChanged (int r) override { if (tria) tria (r); }
        std::function<void (int, int)> clic;   // 1.44: fila i x del clic
        std::function<void (int, const juce::MouseEvent&)> clicEvent;   // 1.58
        void listBoxItemClicked (int r, const juce::MouseEvent& e) override { if (clic) clic (r, e.x); if (clicEvent) clicEvent (r, e); }
    };

    void preparaLlista (juce::ListBox& l, int alcada)
    {
        l.setRowHeight (alcada);
        l.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff18181c));
        l.setColour (juce::ListBox::outlineColourId, tema::linia);
        l.setOutlineThickness (1);
    }

    void pintaFons (juce::Graphics& g, int w, int h, bool sel)
    {
        if (sel) { g.setColour (tema::triat); g.fillRect (0, 0, w, h); g.setColour (tema::accent); g.fillRect (0, 0, 3, h); }
        g.setColour (tema::linia.withAlpha (0.5f));
        g.drawHorizontalLine (h - 1, 0.0f, (float) w);
    }

    void preparaEditor (juce::TextEditor& e, float mida = 13.5f)
    {
        e.setFont (dibuix::lletra (mida));
        e.setIndents (8, 5);
        e.setColour (juce::TextEditor::backgroundColourId, tema::fons);
        e.setColour (juce::TextEditor::outlineColourId, tema::linia2);
        e.setColour (juce::TextEditor::focusedOutlineColourId, tema::accent);
    }

    std::vector<std::string> llegeixEtiquetes (const juce::String& text)
    {
        std::vector<std::string> r;
        juce::StringArray parts;
        parts.addTokens (text.replaceCharacters (",;", "  "), " ", "\"");
        for (auto& p : parts)
        {
            const auto e = mibase::cancons::netejaEtiqueta (U (p));
            if (! e.empty() && std::find (r.begin(), r.end(), e) == r.end()) r.push_back (e);
        }
        return r;
    }
    juce::String textEtiquetes (const std::vector<std::string>& v)
    {
        juce::String s;
        for (auto& e : v) s += (s.isEmpty() ? "#" : " #") + S (e);
        return s;
    }
}

#include "PanellCrear.h"   // 1.47

// =====================================================================================================================
/** El quadre d'afegir un disc: estil(s), etiquetes per a tot el disc i quines cançons hi entren. */
class PanellAfegeixDisc : public juce::Component
{
public:
    struct Candidata { std::string fitxer; mibase::cancons::Metadades meta; bool jaHiEs = false; };

    PanellAfegeixDisc (std::vector<Candidata> c, const std::vector<std::string>& estils, const std::vector<std::string>& triats,
                       std::function<void (std::vector<std::string>, std::vector<std::string>, std::vector<std::string>)> enAfegir,
                       std::function<void()> enTancar, std::function<void (std::function<void (const std::string&)>)> enEstilNou)
        : cands (std::move (c)), accepta (std::move (enAfegir)), tanca (std::move (enTancar)), estilNou (std::move (enEstilNou))
    {
        for (auto& e : estils) afegeixBotoEstil (e, std::find (triats.begin(), triats.end(), e) != triats.end());
        addAndMakeVisible (btEstilNou);
        btEstilNou.setMidaText (12.0f);
        btEstilNou.onClick = [this]
        {
            if (estilNou) estilNou ([sp = juce::Component::SafePointer<PanellAfegeixDisc> (this)] (const std::string& e)
            {
                if (sp != nullptr) { sp->afegeixBotoEstil (e, true); sp->resized(); }
            });
        };
        preparaEditor (etiquetes);
        etiquetes.setTextToShowWhenEmpty ("#canyera #estadi ... (per a totes les cançons del disc; es poden canviar després)"_ca, tema::suau);
        addAndMakeVisible (etiquetes);

        for (auto& k : cands)
        {
            auto* t = caselles.add (new juce::ToggleButton (k.jaHiEs ? S ((k.meta.pista > 0 ? juce::String (k.meta.pista).paddedLeft ('0', 2).toStdString() + "  " : std::string()) + k.meta.titol) + "   (ja hi és)"_ca
                                                                    : S ((k.meta.pista > 0 ? juce::String (k.meta.pista).paddedLeft ('0', 2).toStdString() + "  " : std::string()) + k.meta.titol)));
            t->setToggleState (! k.jaHiEs, juce::dontSendNotification);
            t->setEnabled (! k.jaHiEs);
            t->setColour (juce::ToggleButton::tickColourId, tema::accent);
            t->setColour (juce::ToggleButton::textColourId, tema::text);
            llista.addAndMakeVisible (t);
        }
        // 1.46: si són diversos discs (la carpeta d'un grup), un títol per disc que marca o desmarca totes les seves cançons
        for (size_t i = 0; i < cands.size(); ++i)
            if (i == 0 || cands[i].meta.disc != cands[i - 1].meta.disc || cands[i].meta.grup != cands[i - 1].meta.grup)
                iniciDisc.push_back ((int) i);
        if (iniciDisc.size() > 1)
            for (size_t d = 0; d < iniciDisc.size(); ++d)
            {
                const int a = iniciDisc[d], b = d + 1 < iniciDisc.size() ? iniciDisc[d + 1] : (int) cands.size();
                const auto& m = cands[(size_t) a].meta;
                auto* t = titolsDisc.add (new juce::ToggleButton (S (m.disc) + (m.any > 0 ? "  (" + juce::String (m.any) + ")" : juce::String())
                                                                  + "   \xc2\xb7   "_ca + juce::String (b - a) + (b - a == 1 ? " cançó"_ca : " cançons"_ca)));
                t->setToggleState (true, juce::dontSendNotification);
                t->setColour (juce::ToggleButton::tickColourId, tema::accent);
                t->setColour (juce::ToggleButton::textColourId, tema::accent);
                t->onClick = [this, t, a, b]
                {
                    for (int i = a; i < b; ++i) if (caselles[i]->isEnabled()) caselles[i]->setToggleState (t->getToggleState(), juce::dontSendNotification);
                };
                llista.addAndMakeVisible (t);
            }
        vista.setViewedComponent (&llista, false);
        vista.setScrollBarsShown (true, false);
        addAndMakeVisible (vista);

        for (auto* b : { &btAfegeix, &btCancella }) { b->setMidaText (13.0f); addAndMakeVisible (b); }
        btAfegeix.onClick = [this] { fes(); };
        btCancella.onClick = [this] { if (tanca) tanca(); };
        setWantsKeyboardFocus (true);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (tanca) tanca(); return true; }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xc0060608));
        g.setColour (tema::superficie);
        g.fillRoundedRectangle (panell.toFloat(), 14.0f);
        g.setColour (tema::linia2);
        g.drawRoundedRectangle (panell.toFloat(), 14.0f, 1.0f);
        auto r = panell.reduced (22, 18);
        const auto& m = cands.empty() ? mibase::cancons::Metadades {} : cands.front().meta;
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (18.0f, true));
        g.drawText (S (m.grup.empty() ? "Grup desconegut" : m.grup), r.removeFromTop (26), juce::Justification::centredLeft);
        g.setColour (tema::textMig);
        g.setFont (dibuix::lletra (14.0f));
        int noves = 0;
        for (auto& k : cands) if (! k.jaHiEs) ++noves;
        g.drawText ((iniciDisc.size() > 1 ? juce::String ((int) iniciDisc.size()) + " discs" : S (m.disc) + (m.any > 0 ? "  (" + juce::String (m.any) + ")" : juce::String())) + "   \xc2\xb7   "_ca
                        + juce::String ((int) cands.size()) + (cands.size() == 1 ? " cançó"_ca : " cançons"_ca)
                        + (noves < (int) cands.size() ? ", " + juce::String (noves) + " de noves" : juce::String()),
                    r.removeFromTop (22), juce::Justification::centredLeft);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f, true));
        g.drawText ("ESTIL (UN O MÉS)"_ca, zonaTitolEstils, juce::Justification::centredLeft);
        g.drawText ("ETIQUETES DEL DISC (OPCIONAL)"_ca, zonaTitolEtiquetes, juce::Justification::centredLeft);
        g.drawText (iniciDisc.size() > 1 ? "DISCS I CANÇONS QUE HI ENTREN (DESMARCA DIRECTES, RECOPILATORIS, REMIXOS...)"_ca
                                         : "CANÇONS QUE HI ENTREN (DESMARCA INTROS, DIRECTES, REMIXOS...)"_ca, zonaTitolLlista, juce::Justification::centredLeft);
        if (avis.isNotEmpty())
        {
            g.setColour (tema::errorText);
            g.setFont (dibuix::lletra (12.5f));
            g.drawText (avis, zonaAvis, juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        panell = getLocalBounds().withSizeKeepingCentre (juce::jmin (720, getWidth() - 40), juce::jmin (600, getHeight() - 40));
        auto r = panell.reduced (22, 18);
        r.removeFromTop (54);
        zonaTitolEstils = r.removeFromTop (20);
        // els estils en files
        auto fila = r.removeFromTop (30);
        int x = fila.getX();
        for (auto* b : botonsEstil)
        {
            const int w = b->ampladaIdeal();
            if (x + w > fila.getRight()) { fila = r.removeFromTop (34).withTrimmedTop (4); x = fila.getX(); }
            b->setBounds (x, fila.getY(), w, 28);
            x += w + 6;
        }
        const int wn = btEstilNou.ampladaIdeal();
        if (x + wn > fila.getRight()) { fila = r.removeFromTop (34).withTrimmedTop (4); x = fila.getX(); }
        btEstilNou.setBounds (x, fila.getY(), wn, 28);
        r.removeFromTop (10);
        zonaTitolEtiquetes = r.removeFromTop (20);
        etiquetes.setBounds (r.removeFromTop (30));
        r.removeFromTop (10);
        zonaTitolLlista = r.removeFromTop (20);
        auto baix = r.removeFromBottom (36);
        btAfegeix.setBounds (baix.removeFromRight (btAfegeix.ampladaIdeal()));
        baix.removeFromRight (8);
        btCancella.setBounds (baix.removeFromRight (btCancella.ampladaIdeal()));
        zonaAvis = baix;
        r.removeFromBottom (8);
        vista.setBounds (r);
        llista.setSize (r.getWidth() - 14, juce::jmax (r.getHeight(), caselles.size() * 26 + titolsDisc.size() * 34));
        int y = 0;
        for (int i = 0; i < caselles.size(); ++i)
        {
            if (titolsDisc.size() > 0)
                for (size_t d = 0; d < iniciDisc.size(); ++d)
                    if (iniciDisc[d] == i) { titolsDisc[(int) d]->setBounds (4, y + 6, llista.getWidth() - 8, 26); y += 34; }
            caselles[i]->setBounds (titolsDisc.size() > 0 ? 24 : 4, y, llista.getWidth() - (titolsDisc.size() > 0 ? 28 : 8), 24);
            y += 26;
        }
    }

private:
    void afegeixBotoEstil (const std::string& e, bool triat)
    {
        for (int i = 0; i < botonsEstil.size(); ++i)
            if (U (botonsEstil[i]->getButtonText()) == e) { botonsEstil[i]->setToggleState (triat, juce::dontSendNotification); return; }
        auto* b = botonsEstil.add (new Boto (S (e), std::nullopt, Boto::Estil::Tecla));
        b->setClickingTogglesState (true);
        b->setToggleState (triat, juce::dontSendNotification);
        b->setMidaText (12.5f);
        addAndMakeVisible (b);
    }

    void fes()
    {
        std::vector<std::string> estils, fitxers;
        for (auto* b : botonsEstil) if (b->getToggleState()) estils.push_back (U (b->getButtonText()));
        for (int i = 0; i < caselles.size(); ++i)
            if (caselles[i]->getToggleState() && ! cands[(size_t) i].jaHiEs) fitxers.push_back (cands[(size_t) i].fitxer);
        if (fitxers.empty()) { avis = "No hi ha cap cançó marcada."_ca; repaint(); return; }
        if (estils.empty()) { avis = "Tria almenys un estil (o crea'n un de nou)."_ca; repaint(); return; }
        if (accepta) accepta (fitxers, estils, llegeixEtiquetes (etiquetes.getText()));
    }

    std::vector<Candidata> cands;
    std::function<void (std::vector<std::string>, std::vector<std::string>, std::vector<std::string>)> accepta;
    std::function<void()> tanca;
    std::function<void (std::function<void (const std::string&)>)> estilNou;
    juce::OwnedArray<Boto> botonsEstil;
    Boto btEstilNou { "Estil nou...", dibuix::Icona::Mes, Boto::Estil::Discontinu };
    juce::TextEditor etiquetes;
    juce::Component llista;
    juce::Viewport vista;
    juce::OwnedArray<juce::ToggleButton> caselles;
    juce::OwnedArray<juce::ToggleButton> titolsDisc;   // 1.46
    std::vector<int> iniciDisc;
    Boto btAfegeix { "Afegeix i analitza", std::nullopt, Boto::Estil::Primari };
    Boto btCancella { "Cancel·la"_ca, std::nullopt, Boto::Estil::Secundari };
    juce::Rectangle<int> panell, zonaTitolEstils, zonaTitolEtiquetes, zonaTitolLlista, zonaAvis;
    juce::String avis;
};

// =====================================================================================================================
/** La fitxa d'una cançó (a la dreta del Lector): tot el que se'n sap i el que es pot corregir. */
// 1.50: les etiquetes que ja fas servir, sota el camp d'etiquetes mentre escrius (no prenen el teclat)
class SuggerimentsEtiqueta : public juce::Component
{
public:
    std::function<void (const std::string&)> onTria;
    SuggerimentsEtiqueta() { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); setInterceptsMouseClicks (true, false); }
    void mostra (std::vector<std::string> v) { llista = std::move (v); setVisible (! llista.empty()); repaint(); }
    void visibilityChanged() override { if (isVisible() && llista.empty()) setVisible (false); }
    void paint (juce::Graphics& g) override
    {
        zones.clear();
        g.setColour (juce::Colour (0xff18181d));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
        g.setColour (tema::linia);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
        auto r = getLocalBounds().reduced (6, 4);
        g.setFont (dibuix::lletra (12.0f));
        for (auto& e : llista)
        {
            const auto t = "#" + S (e);
            const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t)) + 16;
            if (w > r.getWidth()) break;
            const auto z = r.removeFromLeft (w);
            r.removeFromLeft (6);
            const bool sobre = z.contains (getMouseXYRelative());
            g.setColour (sobre ? tema::accent.withAlpha (0.35f) : tema::accent.withAlpha (0.15f));
            g.fillRoundedRectangle (z.toFloat(), 8.0f);
            g.setColour (tema::text);
            g.drawText (t, z, juce::Justification::centred, false);
            zones.push_back ({ z, e });
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (auto& [z, t] : zones) if (z.contains (e.getPosition()) && onTria) { onTria (t); return; }
    }
private:
    std::vector<std::string> llista;
    std::vector<std::pair<juce::Rectangle<int>, std::string>> zones;
};

// 1.122: el mini editor de la bateria d'una part (des dels dibuixets de la fitxa). Es tria quins cops i a quin carril
// van (bombo, caixa, charles, plats, tres toms) i, 1.124, a quina casella (de costat: sense quantitzar res més);
// també s'esborren o s'afegeixen. Cada canvi es desa com a canvi (es fa a tots els compassos de la part on hi és).
class EditorBateriaPart : public juce::Component
{
public:
    using Patro = mibase::lector::PatroBateria;
    using Canvi = mibase::lector::CanviBateria;
    std::function<void (const std::vector<Canvi>&)> onDesa;
    std::function<void()> onTreu, onEscolta, onTanca;
    static constexpr int ampleNoms = 88, cw = 20, ch = 22, sep = 14, numC = mibase::lector::numCarrils;

    EditorBateriaPart (Patro p, int caselles, int perTemps, const juce::String& titolPart, bool corregida)
        : pat (std::move (p)), original (pat), SC (juce::jlimit (1, 16, caselles)), P (juce::jmax (1, perTemps)), titol (titolPart)
    {
        for (auto* b : { &btEscolta, &btTreu, &btCancella, &btDesa }) addAndMakeVisible (b);
        btTreu.setVisible (corregida);
        btTreu.setTooltip ("Torna a deixar aquesta part com la va trobar el Lector (a totes les parts amb aquest nom)"_ca);
        btEscolta.setTooltip ("Escolta la part de la cançó (per comparar)"_ca);
        btEscolta.onClick = [this] { if (onEscolta) onEscolta(); };
        btTreu.onClick = [this] { if (onTreu) onTreu(); if (onTanca) onTanca(); };
        btCancella.onClick = [this] { if (onTanca) onTanca(); };
        btDesa.onClick = [this] { if (onDesa && ! canvis.empty()) onDesa (canvis); if (onTanca) onTanca(); };
        setWantsKeyboardFocus (true);
        setSize (juce::jmax (560, 14 + ampleNoms + quadres() * (SC * cw + sep) + 6), 14 + 22 + 18 + numC * ch + 10 + 34 + 12 + 34 + 12);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (14, 12).removeFromBottom (30);
        btEscolta.setBounds (b.removeFromLeft (130));
        b.removeFromLeft (6);
        btTreu.setBounds (b.removeFromLeft (170));
        btDesa.setBounds (b.removeFromRight (90));
        b.removeFromRight (6);
        btCancella.setBounds (b.removeFromRight (100));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::lateral);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (13.5f, true));
        g.drawText ("Bateria de «"_ca + titol + "»"_ca, 14, 10, getWidth() - 28, 20, juce::Justification::centredLeft, true);
        for (int c = 0; c < numC; ++c)
        {
            g.setColour (color (c));
            g.setFont (dibuix::lletra (12.0f, true));
            g.drawText (juce::String::fromUTF8 (nomCarril (c)), 14, y0() + c * ch, ampleNoms - 6, ch, juce::Justification::centredLeft);
        }
        for (int q = 0; q < quadres(); ++q)
        {
            const int x = x0 (q);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            const bool red = esRedoble (q);
            g.drawText (red ? juce::String ("Redoble") : (pat.compassos.size() > 1 ? "Compàs "_ca + juce::String (q + 1) : "Compàs"_ca),
                        x, y0() - 18, SC * cw, 16, juce::Justification::centredLeft);
            for (int c = 0; c < numC; ++c)
                for (int s = 0; s < SC; ++s)
                {
                    auto r = juce::Rectangle<float> ((float) (x + s * cw), (float) (y0() + c * ch), (float) cw, (float) ch).reduced (1.5f);
                    const int v = (int) graella (q)[(size_t) c][(size_t) s];
                    const bool selec = seleccio.count ({ q, c, s }) > 0;
                    g.setColour (v > 0 ? color (c).withAlpha (0.45f + 0.55f * (float) v / 127.0f)
                                       : juce::Colours::black.withAlpha (s % P == 0 ? 0.5f : 0.32f));
                    g.fillRoundedRectangle (r, 3.0f);
                    if (selec) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 2.0f); }
                    if ((v > 0) != (graellaOriginal (q)[(size_t) c][(size_t) s] > 0))   // el que ha canviat: un puntet
                    {
                        g.setColour (juce::Colours::white.withAlpha (0.8f));
                        g.fillEllipse (r.getRight() - 6.0f, r.getY() + 2.0f, 4.0f, 4.0f);
                    }
                }
        }
        if (movent && (filaDelta != 0 || casDelta != 0) && potMoure (filaDelta, casDelta))
        {
            g.setColour (juce::Colours::white.withAlpha (0.7f));
            for (auto& [q, c, s] : seleccio)
                g.drawRect (juce::Rectangle<float> ((float) (x0 (q) + (s + casDelta) * cw), (float) (y0() + (c + filaDelta) * ch), (float) cw, (float) ch).reduced (2.0f), 1.5f);
        }
        if (rectangle) { g.setColour (tema::accent.withAlpha (0.25f)); g.fillRect (*rectangle); g.setColour (tema::accent); g.drawRect (*rectangle, 1); }
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawFittedText ("Tria cops (clic, Ctrl + clic o un requadre) i arrossega'ls (o fletxes): amunt i avall canvien de peça; de costat, de casella, amb la seva força. "
                          "Supr: els esborra · clic en una casella buida: un cop nou · clic al nom d'una peça: omple-la o buida-la. Es corregeixen tots els compassos de la part."_ca,
                          14, y0() + numC * ch + 8, getWidth() - 28, 32, juce::Justification::topLeft, 2, 0.85f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        mogut = false;
        filaDelta = casDelta = 0;
        inici = e.getPosition();
        if (e.x < 14 + ampleNoms && e.y >= y0() && e.y < y0() + numC * ch) { menuFila ((e.y - y0()) / ch); return; }   // el nom d'una peça
        const auto cel = celaA (e.getPosition());
        if (! cel) { if (! e.mods.isCommandDown()) seleccio.clear(); comencaRect = true; repaint(); return; }
        const auto [q, c, s] = *cel;
        if (graella (q)[(size_t) c][(size_t) s] > 0)
        {
            if (e.mods.isCommandDown()) { if (! seleccio.erase (*cel)) seleccio.insert (*cel); }
            else if (seleccio.count (*cel) == 0) seleccio = { *cel };
            movent = seleccio.count (*cel) > 0;
            celaInici = *cel;
        }
        else
        {
            buida = *cel;   // si no s'arrossega: un cop nou
            if (! e.mods.isCommandDown()) seleccio.clear();
            comencaRect = true;
        }
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 3) mogut = true;
        if (movent)
        {
            const auto [q, c, s] = celaInici;
            filaDelta = juce::jlimit (0, numC - 1, (e.y - y0()) / ch) - c;
            casDelta = (int) std::floor ((double) (e.x - x0 (q)) / cw) - s;
        }
        else if (comencaRect && mogut)
        {
            rectangle = juce::Rectangle<int> (inici, e.getPosition());
            for (int q = 0; q < quadres(); ++q)
                for (int c = 0; c < numC; ++c)
                    for (int s = 0; s < SC; ++s)
                        if (graella (q)[(size_t) c][(size_t) s] > 0 && rectangle->intersects (juce::Rectangle<int> (x0 (q) + s * cw, y0() + c * ch, cw, ch)))
                            seleccio.insert ({ q, c, s });
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (movent && (filaDelta != 0 || casDelta != 0)) mou (filaDelta, casDelta);
        else if (comencaRect && ! mogut && buida)
        {
            const auto [q, c, s] = *buida;
            fes ({ Canvi::Tipus::Afegeix, q, { { c, s, 100, 0 } } });
            seleccio = { *buida };
        }
        movent = comencaRect = false;
        buida.reset();
        rectangle.reset();
        filaDelta = casDelta = 0;
        repaint();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::upKey) { mou (-1, 0); return true; }
        if (k == juce::KeyPress::downKey) { mou (1, 0); return true; }
        if (k == juce::KeyPress::leftKey) { mou (0, -1); return true; }
        if (k == juce::KeyPress::rightKey) { mou (0, 1); return true; }
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
        {
            std::map<int, Canvi> perQuadre;
            for (auto& [q, c, s] : seleccio) { auto& x = perQuadre[q]; x.tipus = Canvi::Tipus::Esborra; x.quadre = q; x.cops.push_back ({ c, s, 0, 0 }); }
            for (auto& [q, x] : perQuadre) fes (x);
            seleccio.clear();
            repaint();
            return true;
        }
        if (k == juce::KeyPress::returnKey) { btDesa.triggerClick(); return true; }
        return false;
    }

private:
    using Cela = std::tuple<int, int, int>;   // quadre, carril, casella
    Patro pat, original;
    const int SC, P;
    juce::String titol;
    std::vector<Canvi> canvis;
    std::set<Cela> seleccio;
    bool movent = false, comencaRect = false, mogut = false;
    int filaDelta = 0, casDelta = 0;
    Cela celaInici { 0, 0, 0 };
    juce::Point<int> inici;
    std::optional<Cela> buida;
    std::optional<juce::Rectangle<int>> rectangle;
    Boto btEscolta { "Escolta la part", std::nullopt, Boto::Estil::Secundari };
    Boto btTreu { "Torna al del Lector", std::nullopt, Boto::Estil::Secundari };
    Boto btCancella { "Cancel·la"_ca, std::nullopt, Boto::Estil::Secundari };
    Boto btDesa { "Desa", std::nullopt, Boto::Estil::Primari };

    static const char* nomCarril (int c)
    {
        static const char* const n[numC] = { "Bombo", "Caixa", "Charles", "Plats", "Tom 1", "Tom 2", "Tom 3 (terra)" };
        return n[c];
    }
    static juce::Colour color (int c)
    {
        const juce::Colour cs[numC] = { tema::accent, tema::guitarra, tema::veu, tema::sinte, tema::bateria,
                                        tema::bateria.withRotatedHue (0.06f), tema::bateria.withRotatedHue (0.12f) };
        return cs[c];
    }
    int quadres() const { return (int) pat.compassos.size() + (pat.teRedoble ? 1 : 0); }
    bool esRedoble (int q) const { return pat.teRedoble && q == (int) pat.compassos.size(); }
    int y0() const { return 14 + 22 + 18; }
    int x0 (int q) const { return 14 + ampleNoms + q * (SC * cw + sep); }
    mibase::lector::Graella& graella (int q) { return q < (int) pat.compassos.size() ? pat.compassos[(size_t) q] : pat.redoble; }
    const mibase::lector::Graella& graellaOriginal (int q) const { return q < (int) original.compassos.size() ? original.compassos[(size_t) q] : original.redoble; }
    std::optional<Cela> celaA (juce::Point<int> p) const
    {
        if (p.y < y0() || p.y >= y0() + numC * ch) return std::nullopt;
        for (int q = 0; q < quadres(); ++q)
            if (p.x >= x0 (q) && p.x < x0 (q) + SC * cw) return Cela { q, (p.y - y0()) / ch, (p.x - x0 (q)) / cw };
        return std::nullopt;
    }
    /** Fa un canvi: es veu al patró i es guarda per desar-lo. */
    void fes (const Canvi& c)
    {
        if (c.cops.empty()) return;
        canvis.push_back (c);
        mibase::lector::aplicaCanvis (pat, { c });
        repaint();
    }
    bool potMoure (int dc, int ds) const
    {
        if (seleccio.empty()) return false;
        for (auto& [q, c, s] : seleccio) if (c + dc < 0 || c + dc >= numC || s + ds < 0 || s + ds >= SC) return false;
        return true;
    }
    /** Els cops triats van «dc» peces amunt o avall i «ds» caselles de costat (dins del seu compàs). */
    void mou (int dc, int ds)
    {
        if ((dc == 0 && ds == 0) || ! potMoure (dc, ds)) return;
        std::map<int, Canvi> perQuadre;
        std::set<Cela> nova;
        for (auto& [q, c, s] : seleccio)
        {
            auto& x = perQuadre[q];
            x.tipus = Canvi::Tipus::Mou; x.quadre = q;
            x.cops.push_back ({ c, s, c + dc, s + ds });
            nova.insert ({ q, c + dc, s + ds });
        }
        for (auto& [q, x] : perQuadre) fes (x);
        seleccio = std::move (nova);
        repaint();
    }
    /** Clic al nom d'una peça: omplir-la (a negres, corxeres, setzenes) o buidar-la, a tots els compassos del patró. */
    void menuFila (int c)
    {
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 (nomCarril (c)));
        m.addItem (1, P == 3 ? "Omple-la a cada temps"_ca : "Omple-la a negres"_ca);
        if (P == 4) m.addItem (2, "Omple-la a corxeres"_ca);
        m.addItem (3, P == 3 ? "Omple-la a cada casella (tresets)"_ca : "Omple-la a setzenes"_ca);
        m.addSeparator();
        m.addItem (4, "Buida-la"_ca);
        juce::Component::SafePointer<EditorBateriaPart> jo (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (14, y0() + c * ch, ampleNoms, ch))), [jo, c] (int r)
        {
            if (jo == nullptr || r <= 0) return;
            const int pas = r == 1 ? jo->P : r == 2 ? 2 : 1;
            for (int q = 0; q < (int) jo->pat.compassos.size(); ++q)
            {
                Canvi x;
                x.quadre = q;
                x.tipus = r == 4 ? Canvi::Tipus::Esborra : Canvi::Tipus::Afegeix;
                for (int s = 0; s < jo->SC; s += (r == 4 ? 1 : pas))
                    if ((r == 4) == (jo->graella (q)[(size_t) c][(size_t) s] > 0))
                        x.cops.push_back ({ c, s, c == mibase::lector::Charles ? 70 : 95, 0 });
                jo->fes (x);
            }
            jo->seleccio.clear();
        });
    }
};

class PanellFitxa : public juce::Component, private juce::TextEditor::Listener
{
public:
    std::function<Fitxa*()> fitxa;                 // la cançó triada (o nullptr)
    std::function<Biblioteca&()> biblioteca;
    std::function<void (const juce::String&)> onCanvi;   // s'ha canviat alguna cosa (es desa)
    std::function<void()> onReanalitza;
    std::function<void()> onEditaEstructura;   // 1.87
    std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> onEscoltaPatro;   // 1.148
    std::function<void (int)> onGuitarraSola;   // 1.144 (-1: tota la cançó)
    std::function<void (int)> onDesplaca;
    std::function<void (const std::string&)> onCompas;   // 1.99: «» = el que trobi el Lector
    std::function<void (double)> onTempo;                // 1.102: «x2» (2) o «/2» (0,5)
    std::function<void()> onTempoEscrit;                 // 1.106.4: has escrit el tempo (els compassos el segueixen)
    std::function<void (double, int)> onAjustaU;   // 1.67: segons on comença la part, temps (0 = treu l'ajust)   // 1.62: el primer temps nou (0..3), i es torna a analitzar
    std::function<void()> onDesaBateria;   // 1.51
    std::function<void (std::function<void (const std::string&)>)> onEstilNou;
    // 1.49: «Escolta» una part (índex de la secció); quina sona ara (-1 = cap); què s'hi sent
    std::function<void (int)> onEscolta;
    std::function<int()> seccioSonant;
    std::function<void (int)> onEscoltaDes;   // 1.58: fa sonar la part (encara que ja soni, torna a començar)
    std::function<void()> onAtura;            // 1.58
    bool escOriginal = true, escBateria = true, escBaix = true;

    PanellFitxa()
    {
        vistaRitmes.setViewedComponent (&contRitmes, false);   // 1.58
        vistaRitmes.setScrollBarsShown (false, false);   // 1.97.1: es veu sencera (es desplaça tota la fitxa)
        vistaRitmes.setScrollBarThickness (10);
        addChildComponent (vistaRitmes);
        for (auto* b : { &btEstils, &btAfegeixEtiqueta, &btDoble, &btMeitat, &btPrimerTemps, &btCompas, &btTon, &btReferencia, &btRevisada, &btReanalitza, &btDesaBateria, &btEditaEstructura, &btGuitarraSola })
        {
            b->setMidaText (12.5f);
            addAndMakeVisible (b);
        }
        btReferencia.setClickingTogglesState (true);
        btRevisada.setClickingTogglesState (true);
        btRevisada.setLlum (juce::Colour (0xff63d66e));
        btReferencia.setTooltip ("Una cançó de referència pesa el doble a l'estil (les que més t'agraden o les que més s'assemblen al que vols fer)"_ca);
        btRevisada.setTooltip ("Ja l'has revisada: compta sencera a l'estil (sense revisar, compta la meitat)"_ca);
        btDoble.setTooltip ("El doble del tempo (l'error típic del Lector)"_ca);
        btMeitat.setTooltip ("La meitat del tempo"_ca);
        btReanalitza.setTooltip ("Torna a analitzar el fitxer (les correccions de tempo i tonalitat es mantenen)"_ca);
        for (auto* e : { &edEtiquetes, &edBpm })
        {
            preparaEditor (*e);
            e->addListener (this);
            addAndMakeVisible (e);
        }
        addChildComponent (suggeriments);
        suggeriments.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        suggeriments.onTria = [this] (const std::string& t)
        {
            // substitueix el que s'està escrivint per l'etiqueta triada
            auto text = edEtiquetes.getText();
            const int tall = juce::jmax (text.lastIndexOfChar (' '), text.lastIndexOfChar (','));
            text = text.substring (0, tall + 1) + "#" + S (t) + " ";
            edEtiquetes.setText (text, false);
            edEtiquetes.moveCaretToEnd();
            suggeriments.setVisible (false);
            edEtiquetes.grabKeyboardFocus();
        };
        edEtiquetes.setTextToShowWhenEmpty ("#canyera #íntima ..."_ca, tema::suau);
        edBpm.setInputRestrictions (6, "0123456789,.");

        btEstils.onClick = [this] { menuEstils(); };
        btAfegeixEtiqueta.onClick = [this] { menuEtiquetes(); };
        // 1.102: doblar o partir el tempo també refà els temps (i els compassos) de la cançó
        btDoble.onClick = [this] { if (onTempo) onTempo (2.0); };
        btMeitat.onClick = [this] { if (onTempo) onTempo (0.5); };
        btTon.onClick = [this] { menuTonalitat(); };
        btReferencia.onClick = [this] { if (auto* f = fitxa()) { f->referencia = btReferencia.getToggleState(); canviat (f->referencia ? "Marcada com a referència"_ca : "Ja no és de referència"_ca); } };
        btRevisada.onClick = [this] { if (auto* f = fitxa()) { f->revisada = btRevisada.getToggleState(); canviat (f->revisada ? "Revisada" : "Torna a estar per revisar"); } };
        btReanalitza.onClick = [this] { if (onReanalitza) onReanalitza(); };
        btEditaEstructura.onClick = [this] { if (onEditaEstructura) onEditaEstructura(); };   // 1.87
        btGuitarraSola.onClick = [this] { if (onGuitarraSola) onGuitarraSola (seccioSonant && seccioSonant() >= 0 ? seccioSonant() : 0); };   // 1.144
        btGuitarraSola.setTooltip ("Separa la guitarra d'una part o de tota la cançó, escolta-la sola i aprèn-ne el ritme o l'arpegi"_ca);
        btEditaEstructura.setTooltip ("Obre l'editor d'estructura: l'ona de la cançó, els compassos i les parts, per escoltar-la i corregir-la a mà"_ca);
        btPrimerTemps.setTooltip ("Si els compassos han quedat desplaçats (les parts comencen mig compàs abans o després), mou on cau l'u i torna a analitzar la cançó"_ca);
        btPrimerTemps.onClick = [this] { menuPrimerTemps(); };
        btCompas.onClick = [this] { menuCompas(); };   // 1.99
        btDesaBateria.setTooltip ("Torna a separar la cançó i desa la bateria sola (.wav) i el que n'ha tret el Lector (.txt) a la carpeta «Mibase bateria» de l'escriptori, per passar-ho a Claude"_ca);
        btDesaBateria.onClick = [this] { if (onDesaBateria) onDesaBateria(); };
    }

    void actualitza()
    {
        auto* f = fitxa ? fitxa() : nullptr;
        for (auto* c : getChildren()) c->setVisible (f != nullptr);
        if (f != nullptr)
        {
            juce::String e;
            for (auto& x : f->estils) e += (e.isEmpty() ? "" : ", ") + S (x);
            btEstils.setButtonText (e.isEmpty() ? "Cap estil (tria'n un)"_ca : e);
            if (! edEtiquetes.hasKeyboardFocus (true)) edEtiquetes.setText (textEtiquetes (f->etiquetes), false);
            if (! edBpm.hasKeyboardFocus (true)) edBpm.setText (f->analitzada ? textBpm (f->bpm) : juce::String(), false);
            btTon.setButtonText (f->analitzada ? S (f->nomTonalitat()) : "-");
            btReferencia.setToggleState (f->referencia, juce::dontSendNotification);
            btRevisada.setToggleState (f->revisada, juce::dontSendNotification);
            for (auto* b : { &btDoble, &btMeitat, &btTon }) b->setEnabled (f->analitzada);
            btPrimerTemps.setEnabled (f->analitzada && f->origen.empty());
            btCompas.setButtonText (S (f->compas));   // 1.99
            btCompas.setEnabled (f->analitzada && f->origen.empty());
            btCompas.setTooltip (f->compasCorregit ? "Compàs triat a mà. Clica per canviar-lo"_ca
                                 : "Compàs trobat pel Lector (seguretat "_ca + juce::String (juce::roundToInt (f->seguretatCompas * 100)) + " %). Clica per canviar-lo");
            edBpm.setEnabled (f->analitzada);
        }
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::lateral);
        g.setColour (tema::linia);
        g.drawRect (getLocalBounds());
        zonesPlay.clear();
        zonesAcord.clear();
        for (auto& z : zXips) z = {};
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (13.0f));
            g.drawFittedText ("Tria una cançó de la llista per veure'n la fitxa."_ca, getLocalBounds().reduced (20), juce::Justification::centred, 3);
            amagaRitmes();
            demanaAlcada (0);   // 1.97.1
            return;
        }
        auto r = getLocalBounds().reduced (16, 12);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (17.0f, true));
        g.drawText (S (f->meta.titol), r.removeFromTop (24), juce::Justification::centredLeft, true);
        g.setColour (tema::textMig);
        g.setFont (dibuix::lletra (12.5f));
        juce::String sub = S (f->meta.grup) + "  \xc2\xb7  "_ca + S (f->meta.disc);
        if (f->meta.any > 0) sub += " (" + juce::String (f->meta.any) + ")";
        if (f->analitzada) sub += "  \xc2\xb7  "_ca + juce::String ((int) (f->durada / 60)) + ":" + juce::String ((int) f->durada % 60).paddedLeft ('0', 2);
        g.drawText (sub, r.removeFromTop (18), juce::Justification::centredLeft, true);

        g.setFont (dibuix::lletra (11.0f, true));
        g.setColour (tema::suau);
        const std::pair<juce::Rectangle<int>, const char*> titols[] = { { zEstils, "ESTILS" }, { zEtiquetes, "ETIQUETES" }, { zTempo, "TEMPO" }, { zTon, "TONALITAT" } };
        for (auto& [zona, text] : titols)
            g.drawText (juce::String::fromUTF8 (text), zona, juce::Justification::centredLeft);

        if (! f->analitzada)
        {
            g.setColour (f->error.empty() ? tema::suau : tema::errorText);
            g.setFont (dibuix::lletra (13.0f));
            g.drawFittedText (f->error.empty() ? "Encara no s'ha analitzat: està a la cua."_ca : "No s'ha pogut analitzar: "_ca + S (f->error),
                              zEstructura.withHeight (60), juce::Justification::topLeft, 3);
            amagaRitmes();
            demanaAlcada (0);   // 1.97.1
            return;
        }
        // seguretat i alternatives
        g.setFont (dibuix::lletra (11.5f));
        g.setColour (tema::suau);
        g.drawText ("o " + textBpm (f->bpmAlternatiu) + "   \xc2\xb7   seguretat "_ca + juce::String (juce::roundToInt (f->seguretatBpm * 100)) + " %",
                    zTempoInfo, juce::Justification::centredLeft, true);
        g.drawText ("o " + S (mibase::lector::nomTonalitat (f->toAlternatiu, f->menorAlternatiu)) + "   \xc2\xb7   seguretat "_ca
                        + juce::String (juce::roundToInt (f->seguretatTon * 100)) + " %",
                    zTonInfo, juce::Justification::centredLeft, true);

        // L'estructura: les parts (colors per lletra) amb la corba d'energia a sobre
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f, true));
        const int total = f->energia.empty() ? 1 : (int) f->energia.size();
        g.drawText ("ESTRUCTURA (" + juce::String (total) + " COMPASSOS)",
                    zEstructura.withHeight (16), juce::Justification::centredLeft);
        const auto franja = zonaFranja();
        g.setColour (juce::Colour (0xff121216));
        g.fillRoundedRectangle (franja.toFloat(), 5.0f);
        for (size_t i = 0; i < f->seccions.size(); ++i)
        {
            const auto z = zonaSeccio (i);
            const auto& s = f->seccions[i];
            g.setColour (colorPart (s).withAlpha (i == (size_t) seccioSobre ? 0.55f : 0.35f));
            g.fillRoundedRectangle (z.toFloat().reduced (1.0f), 4.0f);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (11.5f, true));
            g.drawFittedText (S (s.nom), z.reduced (4, 3).removeFromTop (16), juce::Justification::topLeft, 1, 0.8f);
            g.setFont (dibuix::lletra (10.5f));
            g.setColour (tema::textMig);
            g.drawText (juce::String (s.compasFi - s.compasIni), z.reduced (4, 3), juce::Justification::bottomLeft, false);
        }
        {
            // 1.56: el límit que es pot arrossegar (o que s'arrossega), i on queda
            const int l = arrossegant >= 0 ? arrossegant : limitSobre;
            if (l >= 0 && l + 1 < (int) f->seccions.size())
            {
                const int x = zonaSeccio ((size_t) l + 1).getX();
                g.setColour (tema::accent);
                g.fillRect (x - 1, franja.getY() - 2, 3, franja.getHeight() + 4);
                if (arrossegant >= 0)
                {
                    const auto t = "compàs "_ca + juce::String (f->seccions[(size_t) l + 1].compasIni + 1);
                    g.setFont (dibuix::lletra (11.0f, true));
                    const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t)) + 12;
                    const juce::Rectangle<int> et (juce::jlimit (franja.getX(), franja.getRight() - w, x - w / 2), franja.getY() - 18, w, 16);
                    g.setColour (tema::accent);
                    g.fillRoundedRectangle (et.toFloat(), 4.0f);
                    g.setColour (juce::Colours::black);
                    g.drawText (t, et, juce::Justification::centred, false);
                }
            }
        }
        if (! f->energia.empty())
        {
            juce::Path p;
            for (size_t k = 0; k < f->energia.size(); ++k)
            {
                const float x = franja.getX() + (k + 0.5f) * franja.getWidth() / (float) total;
                const float y = franja.getBottom() - 4.0f - f->energia[k] * (franja.getHeight() - 22.0f);
                if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (juce::Colours::white.withAlpha (0.65f));
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }
        dibuixaMapa (g, *f, total);   // 1.97
        // Les progressions de cada part (una línia per nom)
        auto zl = zonaProgressions();
        {
            // 1.97.1: tota la fitxa es desplaça: es fa tan alta com calgui (les progressions, i la bateria i el baix sencers)
            std::set<std::string> noms;
            for (auto& s : f->seccions) noms.insert (s.nom);
            const int sota = getHeight() - zl.getBottom();   // el que hi ha sota (els botons)
            const int ritmes = f->bateria.empty() ? 16 : 16 + 24 + contRitmes.alcada() + 4;
            demanaAlcada (zl.getY() + (int) noms.size() * 20 + 8 + ritmes + sota);
        }
        std::set<std::string> vistes;
        for (auto& s : f->seccions)
        {
            if (! vistes.insert (s.nom).second || zl.getHeight() < 18) continue;
            auto fila = zl.removeFromTop (20);
            g.setColour (colorPart (s));
            g.fillRoundedRectangle (fila.removeFromLeft (4).toFloat().reduced (0.0f, 3.0f), 1.5f);
            fila.removeFromLeft (8);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (12.5f, true));
            g.drawText (S (s.nom), fila.removeFromLeft (92), juce::Justification::centredLeft, true);
            juce::String graus;
            std::vector<std::string> noms;
            std::string darrer;
            bool mes = false;
            for (auto& a : f->acords)
            {
                if (a.compas + a.durada <= s.compasIni + 1e-6 || a.compas >= s.compasFi - 1e-6) continue;
                // 1.74: l'acord que ve de la part d'abans i hi entra menys d'un compàs és d'aquella part, no d'aquesta
                if (a.compas < s.compasIni - 1e-6 && a.compas + a.durada < s.compasIni + 1.0 - 1e-6) continue;
                const auto n = mibase::cancons::nomAcord (*f, a);
                if (n == darrer) continue;
                darrer = n;
                noms.push_back (n);
            }
            // 1.69: si es repeteix un cicle (Am F C G...), només el cicle, i quantes vegades
            juce::String vegades;
            if (const auto [p, rep] = mibase::cancons::cicleAcords (noms); rep >= 2)
            {
                noms.resize (p);
                vegades = juce::String::fromUTF8 ("\xc3\x97") + juce::String (rep);
            }
            if (noms.size() > 8) { noms.resize (8); mes = true; }
            for (auto& x : s.graus) graus += (graus.isEmpty() ? "" : "  ") + S (x);
            g.setFont (dibuix::lletra (12.5f));
            const int wg = juce::jmin (fila.getWidth() / 2, 190);
            {
                // 1.50: cada acord es pot clicar per corregir-lo
                auto zn = fila.withTrimmedRight (wg + 8);
                for (auto& n : noms)
                {
                    const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), S (n))) + 4;
                    if (w > zn.getWidth()) { mes = true; break; }
                    const auto z = zn.removeFromLeft (w);
                    zn.removeFromLeft (6);
                    const bool sobre = z.contains (getMouseXYRelative());
                    g.setColour (sobre ? tema::text : tema::textMig);
                    g.drawText (S (n), z, juce::Justification::centredLeft, false);
                    if (sobre) g.fillRect (z.getX(), z.getBottom() - 3, z.getWidth() - 4, 1);
                    zonesAcord.push_back ({ z, s.nom, n });
                }
                if (mes) { g.setColour (tema::textMig); g.drawText ("...", zn, juce::Justification::centredLeft, false); }
                else if (vegades.isNotEmpty()) { g.setColour (tema::suau); g.drawText (vegades, zn, juce::Justification::centredLeft, false); }
            }
            g.setColour (tema::accent);
            g.drawText (graus, fila.removeFromRight (wg), juce::Justification::centredLeft, true);
        }
        // 1.34: la bateria de cada part (si s'ha separat)
        if (zl.getHeight() < 40) { amagaRitmes(); return; }
        zl.removeFromTop (8);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f, true));
        if (f->bateria.empty())
        {
            g.drawText ("BATERIA: TORNA A ANALITZAR LA CANÇÓ PER TREURE'N LA BATERIA"_ca, zl.removeFromTop (16), juce::Justification::centredLeft, true);
            amagaRitmes();
            return;
        }
        g.drawText ("BATERIA I BAIX DE CADA PART"_ca, zl.removeFromTop (16), juce::Justification::centredLeft, true);
        {
            // 1.49: què se sent amb el botó d'escoltar de cada part
            auto lx = zl.removeFromTop (24).withTrimmedTop (3);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText ("ESCOLTA:", lx.removeFromLeft (64), juce::Justification::centredLeft, false);
            const char* noms[3] = { "Original", "Bateria", "Baix" };
            const bool actius[3] = { escOriginal, escBateria, escBaix };
            for (int k = 0; k < 3; ++k)
            {
                g.setFont (dibuix::lletra (11.5f));
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), noms[k])) + 18;
                zXips[k] = lx.removeFromLeft (w).withSizeKeepingCentre (w, 18);
                lx.removeFromLeft (6);
                const auto zr = zXips[k].toFloat();
                g.setColour (actius[k] ? tema::accent.withAlpha (0.25f) : juce::Colour (0xff121216));
                g.fillRoundedRectangle (zr, 9.0f);
                g.setColour (actius[k] ? tema::accent : tema::linia);
                g.drawRoundedRectangle (zr.reduced (0.5f), 9.0f, 1.0f);
                g.setColour (actius[k] ? tema::text : tema::suau);
                g.drawText (noms[k], zXips[k], juce::Justification::centred, false);
            }
        }
        // 1.58: la bateria i el baix, per separat. 1.97.1: sencers (tota la fitxa es desplaça): la fitxa es fa tan alta com calgui
        zl.setHeight (contRitmes.alcada() + 4);
        if (vistaRitmes.getBounds() != zl)
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellFitxa> (this), zl]
            {
                if (sp == nullptr) return;
                sp->vistaRitmes.setBounds (zl);
                sp->contRitmes.setSize (juce::jmax (100, zl.getWidth() - sp->vistaRitmes.getScrollBarThickness()), sp->contRitmes.alcada());
            });
        if (! vistaRitmes.isVisible()) vistaRitmes.setVisible (true);
        contRitmes.setSize (juce::jmax (100, zl.getWidth() - vistaRitmes.getScrollBarThickness()), contRitmes.alcada());
        contRitmes.repaint();
    }

    /** 1.148: el patró de guitarra que s'ha après d'una part: escoltar-lo, corregir-lo o treure'l. */
    void menuPatroGuitarra (const std::string& part, juce::Rectangle<int> onEs)
    {
        using GA = Fitxa::GuitarraApresa;
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr || f->guitarraApresa.count (part) == 0) return;
        const auto x = f->guitarraApresa.at (part);
        const std::string fitxer = f->fitxer;
        const double tempo = juce::jmax (20.0, f->bpm);
        juce::Component::SafePointer<PanellFitxa> jo (this);
        auto busca = [jo, fitxer, part]() -> GA*
        {
            auto* g = jo != nullptr && jo->fitxa ? jo->fitxa() : nullptr;
            return g != nullptr && g->fitxer == fitxer && g->guitarraApresa.count (part) > 0 ? &g->guitarraApresa.at (part) : nullptr;
        };
        auto sona = [jo, tempo] (const mibase::guitarra::Patro& p)
        {
            namespace gt = mibase::guitarra;
            if (jo == nullptr || ! jo->onEscoltaPatro) return;
            gt::Opcions op;
            op.tempo = tempo;
            jo->onEscoltaPatro (gt::sonaCordes (gt::rasgueja (gt::notes (mibase::harmonia::llegeixAcord ("Am"), p.forma), p, 2 * (long long) p.passos.size() * p.pasTicks, op), tempo, 44100.0));
        };
        auto corregeix = [jo, busca, sona, part, tempo, onEs]
        {
            auto* g = busca();
            if (g == nullptr) return;
            auto inicial = g->patro;
            inicial.id.clear();   // no és dels meus: sense «Esborra»
            inicial.nom = part;
            auto ed = std::make_unique<EditorRasgueig> (&inicial);
            ed->posaAvis (g->arpegi ? "Arpegi: canvia els dits que calgui a «Dit»."_ca : "El sentit de les fletxes no se sent: gira les que calgui."_ca);
            ed->msPerTick = 60000.0 / (tempo * (double) mibase::ticksPerNegra);
            ed->onEscolta = sona;
            ed->onAtura = [jo] { if (jo != nullptr && jo->onEscoltaPatro) jo->onEscoltaPatro (nullptr); };
            ed->onDesaDirecte = [jo, busca, part] (const mibase::guitarra::Patro& p)
            {
                auto* d = busca();
                if (d == nullptr) return;
                d->patro = mibase::guitarra::fesPropi ({}, "4/4", p.pasTicks, p.passos, p.forma);
                d->estat = GA::AMa;
                if (jo->onCanvi) jo->onCanvi ("Patró de guitarra de «"_ca + S (part) + "» corregit"_ca);
                jo->contRitmes.repaint();
            };
            juce::CallOutBox::launchAsynchronously (std::move (ed), onEs, nullptr);
        };
        juce::PopupMenu m;
        if (x.estat != GA::Treta)
        {
            m.addItem (1, "Escolta'l (en La menor)"_ca);
            m.addItem (2, "Corregeix-lo..."_ca);
            m.addItem (3, "Treu-lo: no el vull als patrons"_ca);
        }
        if (x.estat != GA::Sol) m.addItem (4, "Torna a posar el que va aprendre Mibase"_ca);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (onEs), [jo, busca, sona, corregeix, part] (int r)
        {
            auto* g = busca();
            if (g == nullptr || r <= 0) return;
            if (r == 1) { sona (g->patro); return; }
            if (r == 2) { corregeix(); return; }
            if (r == 3) g->estat = GA::Treta;
            if (r == 4) { auto* fx = jo->fitxa(); fx->guitarraApresa.erase (part); fx->clauGuitarra.clear(); }   // onCanvi el torna a aprendre
            if (jo->onCanvi) jo->onCanvi ("Patró de guitarra de «"_ca + S (part) + (r == 3 ? "»: tret"_ca : "»: torna el de Mibase"_ca));
            jo->contRitmes.repaint();
        });
    }

    /** 1.122: corregir a mà la bateria d'una part (els dibuixets de la fitxa). */
    void obreEditorBateria (int idx, juce::Rectangle<int> onEs)
    {
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr || idx < 0 || idx >= (int) f->seccions.size()) return;
        const auto sc = f->seccions[(size_t) idx];
        const auto pat = mibase::cancons::patroBateria (*f, sc);
        if (pat.buit()) return;
        auto ed = std::make_unique<EditorBateriaPart> (pat, mibase::cancons::casellesRitme (*f), f->perTempsRitme == 3 ? 3 : 4, S (sc.nom),
                                                       mibase::cancons::bateriaCorregida (*f, sc.nom));
        juce::Component::SafePointer<PanellFitxa> jo (this);
        const std::string fitxer = f->fitxer, nom = sc.nom;
        auto busca = [jo, fitxer]() -> Fitxa*
        {
            if (jo == nullptr || ! jo->fitxa) return nullptr;
            auto* g = jo->fitxa();
            return g != nullptr && g->fitxer == fitxer ? g : nullptr;
        };
        ed->onDesa = [jo, busca, sc] (const std::vector<mibase::lector::CanviBateria>& canvis)
        {
            auto* g = busca();
            if (g == nullptr) return;
            const int n = mibase::cancons::corregeixBateria (*g, sc, canvis);
            if (n > 0 && jo->onCanvi) jo->onCanvi ("Bateria de «"_ca + S (sc.nom) + "» corregida ("_ca + juce::String (n) + (n == 1 ? " compàs)"_ca : " compassos)"_ca));
            jo->contRitmes.repaint();
        };
        ed->onTreu = [jo, busca, nom]
        {
            auto* g = busca();
            if (g == nullptr) return;
            if (mibase::cancons::treuCorreccionsBateria (*g, nom) > 0 && jo->onCanvi) jo->onCanvi ("Bateria de «"_ca + S (nom) + "»: torna la del Lector"_ca);
            jo->contRitmes.repaint();
        };
        ed->onEscolta = [jo, idx] { if (jo != nullptr && jo->onEscoltaDes) jo->onEscoltaDes (idx); };
        auto* edp = ed.get();
        auto& caixa = juce::CallOutBox::launchAsynchronously (std::move (ed), onEs, nullptr);
        juce::Component::SafePointer<juce::CallOutBox> cx (&caixa);
        edp->onTanca = [cx] { if (cx != nullptr) cx->dismiss(); };
    }

    /** 1.97.1: l'alçada que necessita la fitxa (dins de la vista que es desplaça); com a mínim, la de la vista. */
    int alcadaMinima = 0;
    void demanaAlcada (int h)
    {
        h = juce::jmax (alcadaMinima, h);
        if (h == getHeight()) return;
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellFitxa> (this), h] { if (sp != nullptr && sp->getHeight() != h) sp->setSize (sp->getWidth(), h); });
    }

    void amagaRitmes()
    {
        if (vistaRitmes.isVisible())
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PanellFitxa> (this)] { if (sp != nullptr) sp->vistaRitmes.setVisible (false); });
    }

    // ---- 1.58: el contingut de la zona de bateria i baix ----
    class ContingutRitmes : public juce::Component
    {
    public:
        explicit ContingutRitmes (PanellFitxa& p) : o (p) {}
        std::vector<std::pair<juce::Rectangle<int>, int>> zones;   // play de cada fila (índex de la part)
        std::vector<std::pair<juce::Rectangle<int>, int>> zonesBateria;   // 1.122: els dibuixets de la bateria (es cliquen per corregir-los)

        std::vector<std::pair<juce::Rectangle<int>, std::string>> zonesGuitarra;   // 1.148: els patrons de guitarra apresos (pel nom de la part)

        std::vector<const mibase::lector::Seccio*> parts() const
        {
            std::vector<const mibase::lector::Seccio*> r;
            auto* f = o.fitxa ? o.fitxa() : nullptr;
            if (f == nullptr) return r;
            std::set<std::string> vistes;
            for (auto& sc : f->seccions) if (vistes.insert (sc.nom).second) r.push_back (&sc);
            return r;
        }
        int alcada() const
        {
            const int n = (int) parts().size();
            const auto* f = o.fitxa ? o.fitxa() : nullptr;
            const int blocs = f != nullptr && ! f->separador.empty() ? 4 : 2;   // 1.147: la guitarra i el piano · 1.148: els patrons de guitarra
            return n == 0 ? 10 : blocs * (22 + n * 24) + (blocs - 1) * 12;
        }

        void paint (juce::Graphics& g) override
        {
            zones.clear();
            zonesBateria.clear();
            zonesGuitarra.clear();
            auto* f = o.fitxa ? o.fitxa() : nullptr;
            if (f == nullptr) return;
            const auto ps = parts();
            const juce::Colour colors[mibase::lector::numCarrils] = { tema::accent, tema::guitarra, tema::veu, tema::sinte, tema::bateria,
                                                                      tema::bateria.withRotatedHue (0.06f), tema::bateria.withRotatedHue (0.12f) };
            auto zl = getLocalBounds();
            auto filaPart = [&] (const mibase::lector::Seccio& sc)
            {
                auto fila = zl.removeFromTop (24).withTrimmedBottom (2);
                g.setColour (colorPart (sc));
                g.fillRoundedRectangle (fila.removeFromLeft (4).toFloat().reduced (0.0f, 3.0f), 1.5f);
                fila.removeFromLeft (6);
                const int idx = (int) (&sc - f->seccions.data());
                const auto zp = fila.removeFromLeft (20).withSizeKeepingCentre (20, 20);
                const bool sona = o.seccioSonant && o.seccioSonant() == idx;
                zones.push_back ({ zp, idx });
                dibuix::pintaIcona (g, sona ? dibuix::Icona::Atura : dibuix::Icona::Play, zp.toFloat().reduced (2.0f), sona ? tema::accent : tema::textMig);
                fila.removeFromLeft (6);
                g.setColour (tema::text);
                g.setFont (dibuix::lletra (12.5f, true));
                g.drawText (S (sc.nom), fila.removeFromLeft (86), juce::Justification::centredLeft, true);
                return fila;
            };
            auto capcalera = [&] (const juce::String& t)
            {
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (11.0f, true));
                g.drawText (t, zl.removeFromTop (22).withTrimmedTop (4), juce::Justification::centredLeft, true);
            };
            // ---- Bateria ----
            capcalera (f->perTempsRitme == 3 ? "BATERIA EN TRESETS (UN COMPÀS PER QUADRE: BOMBO, CAIXA, CHARLES, PLATS, TOMS)"_ca
                                             : "BATERIA (UN COMPÀS PER QUADRE: BOMBO, CAIXA, CHARLES, PLATS, TOMS)"_ca);
            // 1.108: les caselles de cada compàs (16 de 4/4, 12 de 3/4 o 12/8, 6 de 6/8) i les de cada temps (4 o 3, tresets)
            const int SC = mibase::cancons::casellesRitme (*f), P = f->perTempsRitme == 3 ? 3 : 4;
            auto dibuixaCompas = [&] (const mibase::lector::Graella& gr, juce::Rectangle<int> z)
            {
                const float cw = (float) z.getWidth() / (float) SC, ch = 16.0f / (float) mibase::lector::numCarrils;
                for (int pas = 0; pas < SC; pas += P)
                {
                    g.setColour (juce::Colour (0xff121216));
                    g.fillRect ((float) z.getX() + pas * cw, (float) z.getY(), cw * (float) P - 1.0f, ch * 4.0f + 2.0f);
                }
                for (int c = 0; c < mibase::lector::numCarrils; ++c)
                    for (int pas = 0; pas < SC; ++pas)
                    {
                        const int v = gr[(size_t) c][(size_t) pas];
                        if (v == 0) continue;
                        g.setColour (colors[c].withAlpha (0.45f + 0.55f * v / 127.0f));
                        g.fillRect ((float) z.getX() + pas * cw + 0.5f, (float) z.getY() + 1.0f + c * ch, juce::jmax (1.5f, cw - 1.5f), ch - 1.0f);
                    }
            };
            for (auto* sc : ps)
            {
                auto fila = filaPart (*sc);
                const auto pat = mibase::cancons::patroBateria (*f, *sc);
                if (pat.buit())
                {
                    g.setColour (tema::suau);
                    g.setFont (dibuix::lletra (11.5f));
                    g.drawText ("(sense bateria)", fila, juce::Justification::centredLeft, true);
                    continue;
                }
                const int quadres = (int) pat.compassos.size() + (pat.teRedoble ? 1 : 0);
                const int lloc = fila.getWidth() - 6 * quadres - (pat.teRedoble ? 54 : 0) - 22;
                const int w = juce::jlimit (24, 110, lloc / juce::jmax (1, quadres));
                const int idxSc = (int) (sc - f->seccions.data());
                const int xIni = fila.getX();
                for (auto& comp : pat.compassos)
                {
                    dibuixaCompas (comp, fila.removeFromLeft (w).withSizeKeepingCentre (w, 18));
                    fila.removeFromLeft (6);
                }
                if (pat.teRedoble)
                {
                    g.setColour (tema::suau);
                    g.setFont (dibuix::lletra (11.0f));
                    g.drawText ("redoble", fila.removeFromLeft (50), juce::Justification::centredRight);
                    fila.removeFromLeft (4);
                    dibuixaCompas (pat.redoble, fila.removeFromLeft (w).withSizeKeepingCentre (w, 18));
                }
                zonesBateria.push_back ({ juce::Rectangle<int> (xIni, fila.getY(), fila.getX() - xIni, fila.getHeight()), idxSc });   // 1.122
                if (mibase::cancons::bateriaCorregida (*f, sc->nom))   // 1.122: corregida a mà
                    dibuix::pintaIcona (g, dibuix::Icona::Llapis, fila.removeFromLeft (20).withSizeKeepingCentre (14, 14).toFloat(), tema::accent);
            }
            // ---- Baix ----
            zl.removeFromTop (12);
            capcalera (P == 3 ? "BAIX PER CORXERES DE TRESET (R = ARREL, 8 = OCTAVA, - = ALLARGA)"_ca : "BAIX PER CORXERES (R = ARREL, 8 = OCTAVA, - = ALLARGA)"_ca);
            const auto lletraBaix = juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.5f, juce::Font::plain));
            for (auto* sc : ps)
            {
                auto fila = filaPart (*sc);
                const auto pb = mibase::cancons::patroBaix (*f, *sc);
                g.setColour (pb.empty() ? tema::suau : tema::textMig);
                g.setFont (pb.empty() ? dibuix::lletra (11.5f) : lletraBaix);
                g.drawText (pb.empty() ? juce::String ("(sense baix: cal separar els instruments)") : S (pb), fila, juce::Justification::centredLeft, true);
            }
            // ---- 1.147: la guitarra i el piano, si s'han separat (BS-RoFormer) ----
            if (! f->separador.empty())
            {
                zl.removeFromTop (12);
                capcalera ("GUITARRA I PIANO (QUÈ FAN A CADA PART, EN COMPASSOS)"_ca);
                for (auto* sc : ps)
                {
                    auto fila = filaPart (*sc);
                    g.setFont (dibuix::lletra (11.5f));
                    for (auto [q, nom, c] : { std::tuple { mibase::lector::SolGuitarra, "Guitarra: ", juce::Colour (0xffff8a1f) },
                                              std::tuple { mibase::lector::SolPiano, "Piano: ", juce::Colour (0xff5b8def) } })
                    {
                        const auto t = mibase::cancons::textSol (*f, q, sc->nom);
                        g.setColour (t.empty() || t == "Calla" ? tema::suau : c);
                        const int ample = q == mibase::lector::SolGuitarra ? fila.getWidth() / 2 : fila.getWidth();
                        g.drawText (juce::String (nom) + (t.empty() ? juce::String ("-") : S (t)), fila.removeFromLeft (ample).withTrimmedRight (8), juce::Justification::centredLeft, true);
                    }
                }
                // ---- 1.148: el rasgueig o l'arpegi que n'ha après sol ----
                zl.removeFromTop (12);
                capcalera ("PATRONS DE GUITARRA APRESOS (CLICA'LS PER ESCOLTAR O CORREGIR)"_ca);
                for (auto* sc : ps)
                {
                    using GA = mibase::cancons::Fitxa::GuitarraApresa;
                    auto fila = filaPart (*sc);
                    const auto it = f->guitarraApresa.find (sc->nom);
                    g.setFont (dibuix::lletra (11.5f));
                    if (it == f->guitarraApresa.end() || it->second.estat == GA::Treta)
                    {
                        g.setColour (tema::suau);
                        g.drawText (it != f->guitarraApresa.end() ? "(tret a mà)"_ca : f->versioGuitarra == 0 ? "(cal tornar a analitzar la cançó)"_ca : "(cap ritme prou clar)"_ca,
                                    fila, juce::Justification::centredLeft, true);
                        if (it != f->guitarraApresa.end()) zonesGuitarra.push_back ({ fila, sc->nom });
                        continue;
                    }
                    zonesGuitarra.push_back ({ fila, sc->nom });
                    const auto& x = it->second;
                    if (x.estat == GA::AMa) dibuix::pintaIcona (g, dibuix::Icona::Llapis, fila.removeFromLeft (20).withSizeKeepingCentre (14, 14).toFloat(), tema::accent);
                    g.setColour (juce::Colour (0xffff8a1f));
                    g.drawText (x.arpegi ? "Arpegi"_ca : "Rasgueig"_ca, fila.removeFromLeft (62), juce::Justification::centredLeft, true);
                    g.setColour (tema::suau);
                    g.drawText (juce::String (x.iguals) + " de "_ca + juce::String (x.compassos) + " compassos", fila.removeFromRight (110), juce::Justification::centredRight, true);
                    g.setColour (tema::text);
                    g.setFont (dibuix::lletra (13.0f));
                    g.drawText (S (mibase::guitarra::dibuixPassos (x.patro.passos)), fila, juce::Justification::centredLeft, true);
                }
            }
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            bool sobre = false;
            for (auto& [z, i] : zones) sobre = sobre || z.contains (e.getPosition());
            for (auto& [z, i] : zonesBateria) sobre = sobre || z.contains (e.getPosition());   // 1.122
            for (auto& [z, n] : zonesGuitarra) sobre = sobre || z.contains (e.getPosition());   // 1.148
            setMouseCursor (sobre ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (auto& [z, i] : zones)
                if (z.contains (e.getPosition())) { if (o.onEscolta) o.onEscolta (i); return; }
            for (auto& [z, i] : zonesBateria)   // 1.122: el mini editor de la bateria
                if (z.contains (e.getPosition())) { o.obreEditorBateria (i, localAreaToGlobal (z)); return; }
            for (auto& [z, n] : zonesGuitarra)   // 1.148
                if (z.contains (e.getPosition())) { o.menuPatroGuitarra (n, localAreaToGlobal (z)); return; }
        }
    private:
        PanellFitxa& o;
    };

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 12);
        r.removeFromTop (48);
        auto filaAmb = [&r] (juce::Rectangle<int>& titol)
        {
            auto f = r.removeFromTop (32);
            titol = f.removeFromLeft (86);
            r.removeFromTop (4);
            return f.reduced (0, 2);
        };
        auto fe = filaAmb (zEstils);
        btEstils.setBounds (fe.removeFromLeft (juce::jmin (fe.getWidth(), juce::jmax (180, btEstils.ampladaIdeal()))));
        auto ft = filaAmb (zEtiquetes);
        btAfegeixEtiqueta.setBounds (ft.removeFromRight (btAfegeixEtiqueta.ampladaIdeal()));
        ft.removeFromRight (6);
        edEtiquetes.setBounds (ft);
        suggeriments.setBounds (ft.getX(), ft.getBottom() + 2, ft.getWidth() + btAfegeixEtiqueta.getWidth() + 6, 28);
        auto fb = filaAmb (zTempo);
        edBpm.setBounds (fb.removeFromLeft (70));
        fb.removeFromLeft (6);
        btDoble.setBounds (fb.removeFromLeft (44));
        fb.removeFromLeft (4);
        btMeitat.setBounds (fb.removeFromLeft (44));
        fb.removeFromLeft (6);
        btPrimerTemps.setBounds (fb.removeFromLeft (btPrimerTemps.ampladaIdeal()));
        fb.removeFromLeft (6);
        btCompas.setBounds (fb.removeFromLeft (juce::jmax (64, btCompas.ampladaIdeal())));   // 1.99
        fb.removeFromLeft (10);
        zTempoInfo = fb;
        auto fk = filaAmb (zTon);
        btTon.setBounds (fk.removeFromLeft (juce::jmax (130, btTon.ampladaIdeal())));
        fk.removeFromLeft (10);
        zTonInfo = fk;
        auto baix = r.removeFromBottom (34);
        btRevisada.setBounds (baix.removeFromLeft (btRevisada.ampladaIdeal()));
        baix.removeFromLeft (6);
        btReferencia.setBounds (baix.removeFromLeft (btReferencia.ampladaIdeal()));
        btReanalitza.setBounds (baix.removeFromRight (btReanalitza.ampladaIdeal()));
        baix.removeFromRight (6);
        btDesaBateria.setBounds (baix.removeFromRight (btDesaBateria.ampladaIdeal()));
        r.removeFromBottom (8);
        r.removeFromTop (8);
        zEstructura = r;
        btEditaEstructura.setBounds (r.getRight() - btEditaEstructura.ampladaIdeal(), r.getY() - 6, btEditaEstructura.ampladaIdeal(), 24);   // 1.87
        btGuitarraSola.setBounds (btEditaEstructura.getX() - 6 - btGuitarraSola.ampladaIdeal(), btEditaEstructura.getY(), btGuitarraSola.ampladaIdeal(), 24);
    }

    // 1.56: el límit entre dues parts seguides que hi ha sota el ratolí (índex de la part de l'esquerra), o -1
    int limitA (juce::Point<int> p) const
    {
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr || ! zonaFranja().expanded (0, 2).contains (p)) return -1;
        int millor = -1, dist = 6;
        for (size_t i = 0; i + 1 < f->seccions.size(); ++i)
        {
            if (f->seccions[i].compasFi != f->seccions[i + 1].compasIni) continue;
            if (const int d = std::abs (p.x - zonaSeccio (i + 1).getX()); d <= dist) { dist = d; millor = (int) i; }
        }
        return millor;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* f = fitxa ? fitxa() : nullptr;
        if (arrossegant < 0 || f == nullptr || arrossegant + 1 >= (int) f->seccions.size()) return;
        auto& a = f->seccions[(size_t) arrossegant];
        auto& b = f->seccions[(size_t) arrossegant + 1];
        const auto franja = zonaFranja();
        const int total = juce::jmax (1, (int) f->energia.size(), f->seccions.back().compasFi);
        const int c = (int) std::lround ((double) (e.x - franja.getX()) * total / juce::jmax (1, franja.getWidth()));
        const int nou = juce::jlimit (a.compasIni + 1, b.compasFi - 1, c);
        if (nou != a.compasFi) { a.compasFi = b.compasIni = nou; movut = true; repaint(); }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (arrossegant < 0) return;
        const int dreta = arrossegant + 1;
        arrossegant = -1;
        auto* f = fitxa ? fitxa() : nullptr;
        if (f != nullptr && movut)
        {
            f->seccionsCorregides = true;
            mibase::cancons::recalculaProgressions (*f);
            canviat ("Límit entre parts mogut"_ca);
            if (onEscoltaDes) onEscoltaDes (dreta);   // 1.58: sona la part des del límit nou
        }
        movut = false;
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (const int l = limitA (e.getPosition()); l != limitSobre) { limitSobre = l; repaint (zonaFranja().expanded (4, 22)); }
        if (limitSobre >= 0) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); return; }
        int s = -1;
        if (auto* f = fitxa ? fitxa() : nullptr)
            for (size_t i = 0; i < f->seccions.size(); ++i) if (zonaSeccio (i).contains (e.getPosition())) s = (int) i;
        bool boto = false;
        for (auto& [z, i] : zonesPlay) boto = boto || z.contains (e.getPosition());
        for (auto& z : zXips) boto = boto || z.contains (e.getPosition());
        bool acord = false;
        for (auto& za : zonesAcord) acord = acord || za.z.contains (e.getPosition());
        boto = boto || acord;
        if (acord != sobreAcord) { sobreAcord = acord; repaint (zonaProgressions()); }
        else if (acord) repaint (zonaProgressions());
        if (s != seccioSobre) { seccioSobre = s; repaint(); }
        setMouseCursor (s >= 0 || boto ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { if (seccioSobre >= 0 || limitSobre >= 0) { seccioSobre = limitSobre = -1; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr) return;
        if (! e.mods.isPopupMenu())
            if (const int l = limitA (e.getPosition()); l >= 0) { arrossegant = l; movut = false; repaint(); return; }   // 1.56
        // 1.62: un clic a una part la fa sonar (o l'atura si ja sona); el botó dret obre les opcions
        for (size_t i = 0; i < f->seccions.size(); ++i)
            if (zonaSeccio (i).contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu()) menuSeccio ((int) i);
                else if (seccioSonant && seccioSonant() == (int) i) { if (onAtura) onAtura(); }
                else if (onEscoltaDes) onEscoltaDes ((int) i);
                return;
            }
        if (seccioSonant && seccioSonant() >= 0 && zonaFranja().contains (e.getPosition())) { if (onAtura) onAtura(); return; }   // 1.58: un clic atura
        for (auto& [z, i] : zonesPlay)
            if (z.contains (e.getPosition())) { if (onEscolta) onEscolta (i); return; }
        for (auto& za : zonesAcord)
            if (za.z.contains (e.getPosition())) { menuAcord (za.part, za.nom); return; }
        bool* opcions[3] = { &escOriginal, &escBateria, &escBaix };
        for (int k = 0; k < 3; ++k)
            if (zXips[k].contains (e.getPosition())) { *opcions[k] = ! *opcions[k]; repaint(); return; }
        for (size_t i = 0; i < f->seccions.size(); ++i)
            if (zonaSeccio (i).contains (e.getPosition())) { menuSeccio ((int) i); return; }
    }

private:
    std::vector<std::pair<juce::Rectangle<int>, int>> zonesPlay;   // 1.49 (1.58: ara, dins de contRitmes)
    ContingutRitmes contRitmes { *this };                          // 1.58
    juce::Viewport vistaRitmes;
    bool sobreAcord = false;
    struct ZonaAcord { juce::Rectangle<int> z; std::string part, nom; };
    std::vector<ZonaAcord> zonesAcord;                              // 1.50
    juce::Rectangle<int> zXips[3];
    juce::Rectangle<int> zonaFranja() const { return zEstructura.withTrimmedTop (20).withHeight (62); }
    // 1.97: el mapa de qui toca a cada compàs, just sota l'estructura
    static constexpr int altMapa = 84;   // 1.116: +14 (la llegenda de «Fa» va en una línia a part)
    juce::Rectangle<int> zonaMapa() const { return zEstructura.withTrimmedTop (88).withHeight (altMapa - 4); }
    juce::Rectangle<int> zonaProgressions() const { return zEstructura.withTrimmedTop (92 + altMapa); }

    struct ColorPaper { char lletra; uint32_t argb; juce::Colour color() const { return juce::Colour (argb); } };
    static constexpr ColorPaper papers[] = {   // 1.104: el que fa l'acompanyament (la fila «Fa» del mapa)
        { mibase::lector::paperRasgueig, 0xffff8a1f }, { mibase::lector::paperSostingut, 0xffa77bf0 },
        { mibase::lector::paperArpegi, 0xff5b8def },   { mibase::lector::paperRiff, 0xffe8463c },
        { mibase::lector::paperPower, 0xff9e1f1f },    { mibase::lector::paperLead, 0xfff2d03b } };

    void dibuixaMapa (juce::Graphics& g, const mibase::cancons::Fitxa& f, int total)
    {
        namespace lc = mibase::lector;
        const auto zm = zonaMapa();
        const auto franja = zonaFranja();
        if (f.presencia.empty())
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText ("QUI TOCA A CADA COMPÀS: TORNA A ANALITZAR LA CANÇÓ (AMB LA SEPARACIÓ ENCESA) PER VEURE'L"_ca,
                        zm.withHeight (16), juce::Justification::centredLeft, true);
            return;
        }
        // les files: només els instruments que se saben (amb 4 instruments, la guitarra i el piano van a «la resta»)
        struct Fila { int font; const char* nom; juce::Colour color; };
        const Fila totes[] = { { lc::PVeu, "Veu", juce::Colour (0xffe85d9a) }, { lc::PGuitarra, "Guitarra", juce::Colour (0xffff8a1f) },
                               { lc::PPiano, "Piano", juce::Colour (0xff5b8def) }, { lc::PResta, "Resta", juce::Colour (0xffa77bf0) },
                               { lc::PBaix, "Baix", juce::Colour (0xff3cc6c0) }, { lc::PBateria, "Bateria", juce::Colour (0xffc9c9d2) } };
        std::vector<Fila> files;
        for (auto& fl : totes)
        {
            bool sap = false;
            for (auto& c : f.presencia) sap = sap || c.sap (fl.font);
            if (sap) files.push_back (fl);
        }
        // 1.104: què fa l'acompanyament a cada compàs (una fila més, a sobre de tot)
        const bool ambPaper = std::any_of (f.presencia.begin(), f.presencia.end(), [] (const lc::CompasPresencia& c) { return c.valid && c.paper != 0; });
        if (ambPaper) files.insert (files.begin(), Fila { -1, "Fa", juce::Colour (0xffe0e0e6) });
        const bool senseGP = std::none_of (files.begin(), files.end(), [] (const Fila& x) { return x.font == lc::PGuitarra || x.font == lc::PPiano; });
        int separats = 0;
        for (auto& c : f.presencia) separats += c.valid;
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f, true));
        juce::String titol = "QUI TOCA A CADA COMPÀS"_ca;
        if (separats < (int) f.presencia.size()) titol += " \xc2\xb7 RATLLAT: NO SEPARAT (MAPA SENCER APAGAT)"_ca;
        if (senseGP) titol += " \xc2\xb7 GUITARRES I TECLATS VAN A «RESTA»"_ca;
        g.drawText (titol, zm.withHeight (14), juce::Justification::centredLeft, true);
        if (ambPaper)   // la llegenda de la fila «Fa» (1.116: en una línia a part, sota el títol; abans s'hi superposava)
        {
            g.setFont (dibuix::lletra (9.5f, true));
            int x = zm.getX();
            const int y = zm.getY() + 15;
            g.setColour (tema::suau);
            g.drawText ("FA:", x, y, 24, 13, juce::Justification::centredLeft, false);
            x += 24;
            for (int i = 0; i < (int) std::size (papers); ++i)
            {
                const auto nom = juce::String::fromUTF8 (lc::nomPaper (papers[i].lletra)).toUpperCase();
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), nom)) + 22;
                if (x + w > zm.getRight()) break;
                g.setColour (papers[i].color());
                g.fillRect (x, y + 3, 8, 8);
                g.setColour (tema::suau);
                g.drawText (nom, x + 11, y, w - 11, 13, juce::Justification::centredLeft, false);
                x += w;
            }
        }
        if (files.empty()) return;
        auto zf = zm.withTrimmedTop (ambPaper ? 30 : 16);
        const float alt = juce::jmin (9.0f, (float) zf.getHeight() / (float) files.size());
        const int n = (int) f.presencia.size();
        for (size_t i = 0; i < files.size(); ++i)
        {
            const float y = (float) zf.getY() + (float) i * alt;
            for (int k = 0; k < n && k < total; ++k)
            {
                const float x0 = (float) franja.getX() + (float) franja.getWidth() * (float) k / (float) total;
                const float x1 = (float) franja.getX() + (float) franja.getWidth() * (float) (k + 1) / (float) total;
                const auto rc = juce::Rectangle<float> (x0, y + 1.0f, juce::jmax (1.0f, x1 - x0 - 0.5f), alt - 2.0f);
                const auto& c = f.presencia[(size_t) k];
                if (! c.valid)
                {
                    g.setColour (juce::Colour (0xff1c1c22));
                    g.fillRect (rc);
                    if ((k + (int) i) % 2 == 0) { g.setColour (juce::Colour (0xff2a2a32)); g.fillRect (rc.withWidth (rc.getWidth() * 0.5f)); }
                    continue;
                }
                if (files[i].font < 0)   // 1.104: la fila «Fa»
                {
                    auto col = juce::Colour (0xff141418);
                    for (auto& p : papers) if (p.lletra == c.paper) col = p.color();
                    g.setColour (col);
                    g.fillRect (rc);
                    continue;
                }
                const int v = c.sap (files[i].font) ? c.nivell[(size_t) files[i].font] : 0;
                if (files[i].font == lc::PVeu && v > 0 && c.veu != 0 && rc.getWidth() >= 8.0f)
                {
                    // la veu: a quines setzenes canta (es veu si entra abans de l'u)
                    const int sv = std::clamp (f.tempsPerCompas, 2, 4) * 4;   // 1.108: setzenes del compàs (12 en 3/4)
                    for (int st = 0; st < sv; ++st)
                        if ((c.veu >> st) & 1)
                        {
                            g.setColour (files[i].color.withAlpha (0.3f + 0.23f * (float) v));
                            g.fillRect (rc.withX (rc.getX() + rc.getWidth() * (float) st / (float) sv).withWidth (rc.getWidth() / (float) sv + 0.3f));
                        }
                    continue;
                }
                g.setColour (v > 0 ? files[i].color.withAlpha (0.3f + 0.23f * (float) v) : juce::Colour (0xff141418));
                g.fillRect (rc);
            }
            g.setFont (dibuix::lletra (9.0f, true));
            const auto et = juce::Rectangle<float> ((float) franja.getX() + 2.0f, y, 54.0f, alt).toNearestInt();
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRect (et.withWidth (juce::jmin (54, (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), files[i].nom)) + 6)));
            g.setColour (files[i].color);
            g.drawText (files[i].nom, et.withTrimmedLeft (3), juce::Justification::centredLeft, false);
        }
    }
    juce::Rectangle<int> zonaSeccio (size_t i) const
    {
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr || i >= f->seccions.size()) return {};
        const auto franja = zonaFranja();
        const int total = juce::jmax (1, (int) f->energia.size(), f->seccions.back().compasFi);
        const int x0 = franja.getX() + franja.getWidth() * f->seccions[i].compasIni / total;
        const int x1 = franja.getX() + franja.getWidth() * f->seccions[i].compasFi / total;
        return { x0, franja.getY(), juce::jmax (2, x1 - x0), franja.getHeight() };
    }

    void canviat (const char* que) { canviat (juce::String::fromUTF8 (que)); }
    void canviat (const juce::String& que)
    {
        actualitza();
        if (onCanvi) onCanvi (que);
    }

    void textEditorReturnKeyPressed (juce::TextEditor& e) override { suggeriments.setVisible (false); aplicaEditor (e); }
    void textEditorTextChanged (juce::TextEditor& e) override
    {
        // 1.50: proposa les etiquetes que ja fas servir (sense accents ni majúscules)
        if (&e != &edEtiquetes || ! biblioteca) return;
        if (! edEtiquetes.hasKeyboardFocus (true)) { suggeriments.setVisible (false); return; }   // canvi de cançó, no s'escriu
        const auto text = e.getText();
        const int tall = juce::jmax (text.lastIndexOfChar (' '), text.lastIndexOfChar (','));
        const auto ara = text.substring (tall + 1).trimCharactersAtStart ("#");
        if (ara.isEmpty()) { suggeriments.setVisible (false); return; }
        auto ja = llegeixEtiquetes (text.substring (0, tall + 1));
        auto v = mibase::cancons::completaEtiqueta (biblioteca(), U (ara), ja);
        if (v.size() == 1 && mibase::cancons::netejaEtiqueta (U (ara)) == v[0]) v.clear();   // ja està escrita sencera
        suggeriments.mostra (std::move (v));
        suggeriments.toFront (false);
    }
    void textEditorFocusLost (juce::TextEditor& e) override { suggeriments.setVisible (false); aplicaEditor (e); }
    void textEditorEscapeKeyPressed (juce::TextEditor& e) override { e.unfocusAllComponents(); actualitza(); }
    void aplicaEditor (juce::TextEditor& e)
    {
        auto* f = fitxa ? fitxa() : nullptr;
        if (f == nullptr) return;
        if (&e == &edEtiquetes)
        {
            const auto v = llegeixEtiquetes (e.getText());
            if (v != f->etiquetes) { f->etiquetes = v; canviat ("Etiquetes canviades"); }
            else e.setText (textEtiquetes (f->etiquetes), false);
        }
        else if (&e == &edBpm && f->analitzada)
        {
            const double v = e.getText().replaceCharacter (',', '.').getDoubleValue();
            // 1.106.4: el tempo que escrius mana: si els compassos van al doble, a la meitat, a 3/2 o a 2/3, es refan
            if (v >= 30.0 && v <= 300.0)
            {
                if (std::abs (v - f->bpm) > 0.04) { mibase::cancons::corregeixBpm (*f, v); canviat ("Tempo corregit"); }
                else f->bpmCorregit = true;
                if (onTempoEscrit) onTempoEscrit();
            }
            else e.setText (textBpm (f->bpm), false);
        }
    }

    void menuEstils()
    {
        auto* f = fitxa();
        if (f == nullptr) return;
        auto& b = biblioteca();
        juce::PopupMenu m;
        for (size_t i = 0; i < b.estils.size(); ++i)
            m.addItem ((int) i + 1, S (b.estils[i]), true, std::find (f->estils.begin(), f->estils.end(), b.estils[i]) != f->estils.end());
        m.addSeparator();
        m.addItem (1000, "Estil nou..."_ca);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btEstils), [this, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            auto* f = fitxa();
            if (f == nullptr) return;
            if (r == 1000)
            {
                if (onEstilNou) onEstilNou ([sp] (const std::string& e)
                {
                    if (sp == nullptr) return;
                    if (auto* g = sp->fitxa()) { if (std::find (g->estils.begin(), g->estils.end(), e) == g->estils.end()) g->estils.push_back (e); sp->canviat ("Estil afegit"); }
                });
                return;
            }
            const auto& e = biblioteca().estils[(size_t) r - 1];
            auto it = std::find (f->estils.begin(), f->estils.end(), e);
            if (it != f->estils.end()) f->estils.erase (it); else f->estils.push_back (e);
            canviat ("Estils canviats");
        });
    }

    void menuEtiquetes()
    {
        auto* f = fitxa();
        if (f == nullptr) return;
        auto suggerides = mibase::cancons::etiquetesSuggerides (*f);
        const auto totes = biblioteca().etiquetes();
        llistaMenu.clear();
        juce::PopupMenu m;
        auto afegeix = [&] (const std::string& e)
        {
            const bool te = std::find (f->etiquetes.begin(), f->etiquetes.end(), e) != f->etiquetes.end();
            llistaMenu.push_back (e);
            m.addItem ((int) llistaMenu.size(), "#" + S (e), true, te);
        };
        if (! suggerides.empty())
        {
            m.addSectionHeader ("Proposades pel Lector"_ca);
            for (auto& e : suggerides) afegeix (e);
        }
        // 1.63: les que proposa Mibase escoltant la cançó
        std::vector<std::string> escoltades;
        for (auto& e : f->etiquetesEscoltades) if (std::find (suggerides.begin(), suggerides.end(), e) == suggerides.end()) escoltades.push_back (e);
        if (! escoltades.empty())
        {
            m.addSectionHeader ("Escoltant la cançó"_ca);
            for (auto& e : escoltades) afegeix (e);
        }
        suggerides.insert (suggerides.end(), escoltades.begin(), escoltades.end());
        // 1.61: les trobades a internet
        std::vector<std::string> internet;
        for (auto& e : f->etiquetesSuggerides) if (std::find (suggerides.begin(), suggerides.end(), e) == suggerides.end()) internet.push_back (e);
        if (! internet.empty())
        {
            m.addSectionHeader ("Trobades a internet"_ca);
            for (auto& e : internet) afegeix (e);
        }
        suggerides.insert (suggerides.end(), internet.begin(), internet.end());
        std::vector<std::string> altres;
        for (auto& e : totes) if (std::find (suggerides.begin(), suggerides.end(), e) == suggerides.end()) altres.push_back (e);
        if (! altres.empty())
        {
            m.addSectionHeader ("Les que ja fas servir"_ca);
            for (auto& e : altres) afegeix (e);
        }
        if (llistaMenu.empty()) m.addItem (-1, "Encara no hi ha etiquetes: escriu-les al quadre (#canyera #balada...)"_ca, false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btAfegeixEtiqueta), [this, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || r > (int) llistaMenu.size()) return;
            auto* f = fitxa();
            if (f == nullptr) return;
            const auto e = llistaMenu[(size_t) r - 1];
            auto it = std::find (f->etiquetes.begin(), f->etiquetes.end(), e);
            if (it != f->etiquetes.end()) f->etiquetes.erase (it); else f->etiquetes.push_back (e);
            edEtiquetes.setText (textEtiquetes (f->etiquetes), false);
            canviat ("Etiquetes canviades");
        });
    }

    void menuPrimerTemps()
    {
        auto* f = fitxa();
        if (f == nullptr || ! f->analitzada) return;
        const int d = f->desplacamentCompas;
        juce::PopupMenu m;
        const int N = std::clamp (f->tempsPerCompas, 2, 4);   // 1.99: de 4, 3 o 2 temps
        m.addSectionHeader ("On cau l'u del compàs"_ca);
        if (N == 4) m.addItem (2, "Mig compàs (2 temps): les parts comencen mig compàs desplaçades"_ca);
        m.addItem (1, "Un temps més tard"_ca);
        if (N > 2) m.addItem (N - 1, "Un temps més aviat"_ca);
        m.addSeparator();
        m.addItem (10, "Com ho havia trobat el Lector"_ca, d % N != 0, d % N == 0);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btPrimerTemps), [this, d, N, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || ! onDesplaca) return;
            onDesplaca (r == 10 ? 0 : (d + r) % N);
        });
    }

    // 1.99: el compàs de la cançó (el Lector el troba sol; si s'equivoca, el canvies aquí)
    void menuCompas()
    {
        auto* f = fitxa();
        if (f == nullptr || ! f->analitzada) return;
        juce::PopupMenu m;
        m.addSectionHeader ("Compàs de la cançó"_ca);
        static const char* noms[] = { "4/4", "3/4", "6/8", "12/8" };
        static const char* explica[] = { "4/4 (quatre temps)", "3/4 (tres temps, vals)", "6/8 (dos temps dividits en tres)", "12/8 (quatre temps dividits en tres)" };
        for (int k = 0; k < 4; ++k) m.addItem (1 + k, juce::String::fromUTF8 (explica[k]), true, f->compas == noms[k]);
        m.addSeparator();
        m.addItem (10, "El que trobi el Lector"_ca, f->compasCorregit, ! f->compasCorregit);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btCompas), [this, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r <= 0 || ! onCompas) return;
            onCompas (r == 10 ? std::string() : std::string (noms[r - 1]));
        });
    }

    void menuTonalitat()
    {
        auto* f = fitxa();
        if (f == nullptr || ! f->analitzada) return;
        juce::PopupMenu m, maj, men;
        m.addItem (100, "Proposta alternativa: "_ca + S (mibase::lector::nomTonalitat (f->toAlternatiu, f->menorAlternatiu)));
        const int relativa = f->menor ? (f->to + 3) % 12 : (f->to + 9) % 12;
        m.addItem (101, "Relativa: "_ca + S (mibase::lector::nomTonalitat (relativa, ! f->menor)));
        m.addSeparator();
        for (int t = 0; t < 12; ++t)
        {
            maj.addItem (1 + t, S (mibase::lector::nomTonalitat (t, false)), true, ! f->menor && f->to == t);
            men.addItem (13 + t, S (mibase::lector::nomTonalitat (t, true)), true, f->menor && f->to == t);
        }
        m.addSubMenu ("Majors"_ca, maj);
        m.addSubMenu ("Menors"_ca, men);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btTon), [this, relativa, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            auto* f = fitxa();
            if (f == nullptr) return;
            if (r == 100) mibase::cancons::corregeixTonalitat (*f, f->toAlternatiu, f->menorAlternatiu);
            else if (r == 101) mibase::cancons::corregeixTonalitat (*f, relativa, ! f->menor);
            else mibase::cancons::corregeixTonalitat (*f, (r - 1) % 12, r > 12);
            canviat ("Tonalitat corregida: "_ca + S (f->nomTonalitat()));
        });
    }

    // 1.50: corregir un acord (a totes les vegades de la part)
    void menuAcord (const std::string& part, const std::string& nom)
    {
        static const char* notes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        juce::PopupMenu m, maj, men;
        m.addSectionHeader (S (nom) + " a la part " + S (part) + ": canvia'l per..."_ca);
        for (int k = 0; k < 12; ++k)
        {
            maj.addItem (100 + k, notes[k]);
            men.addItem (200 + k, juce::String (notes[k]) + "m");
        }
        m.addSubMenu ("Major", maj);
        m.addSubMenu ("Menor", men);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, part, nom, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r < 100) return;
            auto* f = fitxa ? fitxa() : nullptr;
            if (f == nullptr) return;
            const int n = mibase::cancons::corregeixAcord (*f, part, nom, r % 100, r >= 200);
            if (n > 0) canviat ("Acord corregit: "_ca + S (nom) + " \xe2\x86\x92 "_ca + S (mibase::cancons::nomAcord (*f, [&] { mibase::cancons::AcordDesat a; a.arrel = r % 100; a.menor = r >= 200; return a; }())) + " a la part " + S (part) + " (" + juce::String (n) + ")");
        });
    }

    void menuSeccio (int i)
    {
        auto* f = fitxa();
        if (f == nullptr) return;
        const auto s = f->seccions[(size_t) i];
        juce::PopupMenu m;
        // 1.64: el nom que té ara (la lletra només diu quines parts s'assemblen)
        m.addSectionHeader (S (s.nom) + " (" + juce::String::charToString ((juce::juce_wchar) s.lletra) + ") \xc2\xb7 compassos "_ca + juce::String (s.compasIni + 1) + "-" + juce::String (s.compasFi));
        m.addItem (70, seccioSonant && seccioSonant() == i ? "Atura" : "Escolta aquesta part");   // 1.49
        m.addItem (71, "Separa la guitarra d'aquesta part..."_ca, f->analitzada && f->origen.empty());   // 1.144
        m.addSeparator();
        for (int k = 0; k < 8; ++k) m.addItem (1 + k, juce::String::fromUTF8 (nomsParts[k]), true, s.nom == nomsParts[k]);
        m.addSeparator();
        m.addItem (50, "Només aquesta (les altres "_ca + juce::String::charToString ((juce::juce_wchar) s.lletra) + " no canvien)", true, nomesAquesta);
        m.addSeparator();
        m.addItem (60, "Ajunta-la amb la part d'abans"_ca, i > 0);
        m.addItem (62, "Ajunta-la amb la part de després"_ca, i + 1 < (int) f->seccions.size());   // 1.56
        m.addItem (61, "Divideix-la per la meitat"_ca, s.compasFi - s.compasIni >= 4);
        // 1.67: l'u d'aquesta part (i de les que vénen), sense tocar les d'abans
        const double tIni = mibase::cancons::segonsCompas (*f, s.compasIni);
        bool teAjust = false;
        for (auto& [t, d] : f->ajustosU) if (std::abs (t - tIni) < 2.6 * 60.0 / std::max (40.0, f->bpm)) teAjust = true;
        if (i > 0 && f->analitzada && f->origen.empty())
        {
            juce::PopupMenu u;
            u.addItem (80, "Un temps més tard"_ca);
            u.addItem (81, "Un temps més aviat"_ca);
            u.addItem (82, "Mig compàs"_ca);
            u.addSeparator();
            u.addItem (83, "Com estava (treu aquest canvi)"_ca, teAjust);
            m.addSeparator();
            m.addSubMenu ("L'u comença desplaçat en aquesta part"_ca, u);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, i, tIni, sp = juce::Component::SafePointer<PanellFitxa> (this)] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            if (r >= 80 && r <= 83) { if (onAjustaU) onAjustaU (tIni, r == 80 ? 1 : r == 81 ? -1 : r == 82 ? 2 : 0); return; }
            auto* f = fitxa();
            if (f == nullptr || i >= (int) f->seccions.size()) return;
            auto& sc = f->seccions;
            if (r == 50) { nomesAquesta = ! nomesAquesta; menuSeccio (i); return; }
            if (r == 70) { if (onEscolta) onEscolta (i); return; }
            if (r == 71) { if (onGuitarraSola) onGuitarraSola (i); return; }
            if (r == 60 && i > 0)
            {
                sc[(size_t) i - 1].compasFi = sc[(size_t) i].compasFi;
                sc.erase (sc.begin() + i);
            }
            else if (r == 62 && i + 1 < (int) sc.size())
            {
                sc[(size_t) i].compasFi = sc[(size_t) i + 1].compasFi;
                sc.erase (sc.begin() + i + 1);
            }
            else if (r == 61)
            {
                auto meitat = sc[(size_t) i];
                const int mig = sc[(size_t) i].compasIni + (sc[(size_t) i].compasFi - sc[(size_t) i].compasIni) / 2;
                sc[(size_t) i].compasFi = mig;
                meitat.compasIni = mig;
                char lliure = 'A';
                for (auto& x : sc) lliure = std::max (lliure, (char) (x.lletra + 1));
                meitat.lletra = lliure;
                meitat.nom = std::string ("Part ") + lliure;
                sc.insert (sc.begin() + i + 1, meitat);
            }
            else if (r >= 1 && r <= 8)
            {
                const char l = sc[(size_t) i].lletra;
                for (size_t k = 0; k < sc.size(); ++k)
                    if ((int) k == i || (! nomesAquesta && sc[k].lletra == l)) sc[k].nom = nomsParts[r - 1];
            }
            f->seccionsCorregides = true;
            // es tornen a calcular les progressions de cada part (amb la mateixa tonalitat)
            mibase::cancons::recalculaProgressions (*f);
            canviat ("Parts corregides");
        });
    }

    Boto btEstils { {}, dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };
    Boto btAfegeixEtiqueta { "Afegeix", dibuix::Icona::Mes, Boto::Estil::Secundari };
    Boto btDoble { "x2", std::nullopt, Boto::Estil::Secundari };
    Boto btMeitat { "/2", std::nullopt, Boto::Estil::Secundari };
    Boto btPrimerTemps { "Mou l'u", dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };   // 1.62
    Boto btCompas { "4/4", dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };   // 1.99
    Boto btTon { "-", dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };
    Boto btReferencia { "Referència"_ca, std::nullopt, Boto::Estil::Tecla };
    Boto btRevisada { "Revisada", std::nullopt, Boto::Estil::Tecla };
    Boto btReanalitza { "Torna a analitzar", std::nullopt, Boto::Estil::Secundari };
    Boto btGuitarraSola { "Guitarra sola", std::nullopt, Boto::Estil::Secundari };   // 1.144
    Boto btEditaEstructura { "Edita l'estructura", dibuix::Icona::Llapis, Boto::Estil::Primari };   // 1.87
    Boto btDesaBateria { "Desa la bateria", std::nullopt, Boto::Estil::Secundari };   // 1.51
    juce::TextEditor edEtiquetes, edBpm;
    SuggerimentsEtiqueta suggeriments;   // 1.50
    juce::Rectangle<int> zEstils, zEtiquetes, zTempo, zTon, zTempoInfo, zTonInfo, zEstructura;
    int seccioSobre = -1;
    int limitSobre = -1, arrossegant = -1;   // 1.56: arrossegar el límit entre dues parts
    bool movut = false;
    bool nomesAquesta = false;
    std::vector<std::string> llistaMenu;
};

// =====================================================================================================================
class FinestraSongCreator::Contingut : public juce::Component, private juce::Timer
{
public:
    // 1.49: per fer sonar l'«Escolta» (el servei d'àudio; nullptr atura)
    std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta;
    std::function<juce::String (const juce::File&)> guitarraAPista;   // 1.144
    void posaPassaAPistes (std::function<juce::String (const mibase::creador::Proposta&)> f) { crear.onPassaAPistes = std::move (f); }   // 1.79
    std::string sessio() const { return crear.sessio(); }   // 1.117
    void posaSessio (const std::string& t) { crear.posaSessio (t); }
    void posaOnSessio (std::function<void (const std::string&)> f) { crear.onSessio = std::move (f); }
    void enviaSessio() { crear.enviaSessio(); }

    Contingut()
    {
        carrega();
        addAndMakeVisible (pestanyes);
        pestanyes.onCanvi = [this] (int p) { mostra ((Pestanya) p); };

        // ---- Lector ----
        // 1.58: agrupats per grup (plegables); botó dret: canviar el nom del grup o del disc
        modelDiscs.files = [this] { return (int) filesDiscs.size(); };
        modelDiscs.pinta = [this] (int r, juce::Graphics& g, int w, int h, bool sel) { pintaDisc (r, g, w, h, sel); };
        modelDiscs.tria = [this] (int r)
        {
            discTriat = r >= 0 && r < (int) filesDiscs.size() ? filesDiscs[(size_t) r].disc : -1;
            omplCancons();
        };
        modelDiscs.clicEvent = [this] (int r, const juce::MouseEvent& e)
        {
            if (r < 0 || r >= (int) filesDiscs.size()) return;
            const auto fd = filesDiscs[(size_t) r];
            if (e.mods.isPopupMenu()) { menuDisc (fd); return; }
            if (fd.disc < 0)
            {
                if (! desplegats.erase (fd.grup)) desplegats.insert (fd.grup);
                const int abans = discTriat;
                omplFilesDiscs();
                if (abans >= 0) triaDisc (abans, false);
            }
        };
        modelCancons.files = [this] { return (int) cancons.size(); };
        modelCancons.pinta = [this] (int r, juce::Graphics& g, int w, int h, bool sel) { pintaCanco (r, g, w, h, sel); };
        modelCancons.tria = [this] (int r)
        {
            const auto nova = r >= 0 && r < (int) cancons.size() ? cancons[(size_t) r] : std::string();
            if (nova != cancoTriada) { aturaEscolta(); vistaFitxa.setViewPosition (0, 0); }   // 1.97.1: la fitxa nova, des de dalt
            cancoTriada = nova;
            fitxa.actualitza();
        };
        modelCancons.clicEvent = [this] (int r, const juce::MouseEvent& e)   // 1.106.5: botó dret sobre una cançó
        {
            if (! e.mods.isPopupMenu() || r < 0 || r >= (int) cancons.size()) return;
            const auto fitxer = cancons[(size_t) r];
            const auto* f = bib.busca (fitxer);
            if (f == nullptr || ! f->origen.empty()) return;
            juce::PopupMenu m;
            m.addItem (1, "Torna a analitzar aquesta cançó"_ca);
            m.addItem (2, "Esborra l'anàlisi i comença de zero..."_ca);
            m.addSeparator();
            m.addItem (3, "Treu-la de la biblioteca..."_ca);   // 1.107
            m.showMenuAsync (juce::PopupMenu::Options(), [this, fitxer, sp = juce::Component::SafePointer<Contingut> (this)] (int res)
            {
                if (sp == nullptr) return;
                if (res == 1) { if (auto* g = bib.busca (fitxer)) { g->analitzada = false; g->error.clear(); desa(); cuaAnalisi (fitxer); repaint(); } }
                else if (res == 2) preguntaEsborraAnalisi (fitxer);
                else if (res == 3) preguntaTreuCanco (fitxer);
            });
        };
        llistaDiscs.setModel (&modelDiscs);
        llistaCancons.setModel (&modelCancons);
        preparaLlista (llistaDiscs, 30);
        preparaLlista (llistaCancons, 40);
        vistaFitxa.setViewedComponent (&fitxa, false);   // 1.97.1: tota la fitxa es desplaça
        vistaFitxa.setScrollBarsShown (true, false);
        vistaFitxa.setScrollBarThickness (10);
        for (auto* c : std::initializer_list<juce::Component*> { &llistaDiscs, &llistaCancons, &vistaFitxa, &btAfegeixDisc, &btTreuDisc, &btCopia, &btSeparador, &btReanalitzaDisc, &btBiblioteca, &btAturaAnalisi })
            addChildComponent (c);
        for (auto* b : { &btAfegeixDisc, &btTreuDisc, &btCopia, &btEstilNou, &btReanomena, &btEsborraEstil }) b->setMidaText (12.5f);
        btAfegeixDisc.onClick = [this] { triaDisc(); };
        btTreuDisc.onClick = [this] { treuDisc(); };
        btCopia.onClick = [this] { copiaResultat(); };
        btReanalitzaDisc.setMidaText (12.5f);
        btBiblioteca.setMidaText (12.5f);
        btBiblioteca.setTooltip ("Còpies de seguretat, importar la biblioteca d'un altre i exportar estils"_ca);
        btBiblioteca.onClick = [this] { menuBiblioteca(); };
        btReanalitzaDisc.setTooltip ("Torna a analitzar les cançons del disc: les que no has revisat, o totes (de les revisades es manté el que has revisat: parts, tempo, tonalitat, acords i banderetes)"_ca);
        btAturaAnalisi.setMidaText (12.5f);
        btAturaAnalisi.setTooltip ("Treu de la cua totes les cançons que falten per analitzar (la que s'està analitzant ara s'acaba). Les que ja tenien una anàlisi d'abans se la queden."_ca);
        btAturaAnalisi.onClick = [this] { aturaAnalisi(); };   // 1.106
        btReanalitzaDisc.onClick = [this]
        {
            // 1.92: també les revisades, si es vol (per aprendre'n coses noves): les parts, el tempo, la tonalitat, els
            // acords corregits i les banderetes de l'u es mantenen
            juce::PopupMenu m;
            m.addItem (1, "Les cançons que encara no has revisat"_ca);
            m.addItem (2, "Totes, també les revisades (el que has revisat es manté)"_ca);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btReanalitzaDisc),
                             [this, sp = juce::Component::SafePointer<juce::Component> (this)] (int r) { if (sp != nullptr && r > 0) reanalitzaDisc (r == 2); });
        };
        btSeparador.setMidaText (12.0f);
        btSeparador.setLlum (tema::accent);
        btSeparador.onClick = [this] { clicSeparador(); };
        {
            const auto f = carpetaSongCreator().getChildFile ("separa.txt");
            separacioActiva = ! f.existsAsFile() || f.loadFileAsString().trim() != "0";
            const auto fm = carpetaSongCreator().getChildFile ("mapa.txt");   // 1.97
            mapaSencer = ! fm.existsAsFile() || fm.loadFileAsString().trim() != "0";
            bateriaSeparada = carpetaSongCreator().getChildFile ("bateria.txt").loadFileAsString().trim() == "1";   // 1.105
        }
        actualitzaSeparador();
        btCopia.setTooltip ("Copia el resum de les cançons del disc (tempo, tonalitat, estructura i acords) per enganxar-lo on vulguis"_ca);
        fitxa.fitxa = [this] { return bib.busca (cancoTriada); };
        fitxa.biblioteca = [this] () -> Biblioteca& { return bib; };
        fitxa.onCanvi = [this] (const juce::String& que)
        {
            if (auto* f = bib.busca (cancoTriada)) refesAcomp (*f);   // 1.92: les parts poden haver canviat
            missatge = que; desa(); llistaCancons.repaint(); llistaDiscs.repaint(); repaint();
        };
        fitxa.onEditaEstructura = [this] { obreEditorEstructura(); };   // 1.87
        fitxa.onGuitarraSola = [this] (int i) { obreGuitarraSola (i); };   // 1.144
        fitxa.onReanalitza = [this]
        {
            if (auto* f = bib.busca (cancoTriada); f != nullptr && ! f->origen.empty())
            {
                missatge = "Aquesta cançó és de "_ca + S (f->origen) + ": no es pot tornar a analitzar aquí (no tens el fitxer)"_ca;
                repaint();
            }
            else if (auto* f = bib.busca (cancoTriada))
            {
                f->analitzada = false;
                f->error.clear();
                cuaAnalisi (f->fitxer);
                fitxa.actualitza();
                llistaCancons.repaint();
            }
        };
        fitxa.onAjustaU = [this] (double segons, int delta)   // 1.67: l'u d'una part (i de la resta de la cançó, a partir d'aquí)
        {
            auto* f = bib.busca (cancoTriada);
            if (f == nullptr || ! f->origen.empty()) return;
            const double tol = 2.6 * 60.0 / std::max (40.0, f->bpm);
            auto it = std::find_if (f->ajustosU.begin(), f->ajustosU.end(), [&] (auto& p) { return std::abs (p.first - segons) < tol; });
            if (delta == 0) { if (it != f->ajustosU.end()) f->ajustosU.erase (it); }
            else if (it != f->ajustosU.end())
            {
                int dd = (((it->second + delta) % 4) + 4) % 4;
                if (dd > 2) dd -= 4;
                if (dd == 0) f->ajustosU.erase (it); else it->second = dd;
            }
            else f->ajustosU.push_back ({ segons, delta });
            f->seccionsCorregides = true;   // les parts es queden on són (es reubiquen pel temps)
            desa();
            if (refaCompassos (cancoTriada))
                missatge = "S'ha mogut l'u a partir d'aquesta part (el compàs d'abans s'ha allargat o escurçat; la resta no canvia)"_ca;
            else
            {
                if (fitxa.onReanalitza) fitxa.onReanalitza();
                missatge = "S'ha mogut l'u a partir d'aquesta part: com que es va analitzar amb una versió d'abans, es torna a analitzar"_ca;
            }
            repaint();
        };
        fitxa.onTempoEscrit = [this] { quadraTempo (cancoTriada); };   // 1.106.4
        fitxa.onTempo = [this] (double x)   // 1.102
        {
            auto* f = bib.busca (cancoTriada);
            if (f == nullptr || ! f->origen.empty() || ! f->analitzada) return;
            const double nou = f->factorTemps * x;
            if (nou < 0.24 || nou > 4.1) { missatge = "El tempo ja no es pot canviar més d'aquesta manera"_ca; repaint(); return; }
            f->factorTemps = nou;
            mibase::cancons::corregeixBpm (*f, f->bpm * x);
            if (f->bpmGraella > 0.0) f->bpmGraella = std::round (f->bpmGraella * x * 100.0) / 100.0;   // 1.106.3: el tempo fix de l'editor, també
            if (! f->compasCorregit)   // el compàs es torna a mirar amb els temps nous (un 6/8 a 170 passa a ser a 85)
                if (auto d = llegeixDadesDe (f->fitxer))
                {
                    mibase::tap::posaTemps (*d, f->tempsTap);   // 1.145
                    mibase::lector::canviaTempo (*d, f->factorTemps);
                    f->compas = mibase::lector::detectaMetrica (*d).nom;
                }
            desa();
            const auto text = (std::abs (x - 2.0) < 1e-6 ? "Tempo doblat"_ca : std::abs (x - 0.5) < 1e-6 ? "Tempo a la meitat"_ca : "Tempo canviat"_ca)
                            + " (" + textBpm (f->bpm) + " bpm)";
            if (refaCompassos (cancoTriada))
            {
                missatge = text + ": s'han refet els compassos; les parts que havies corregit es queden al seu lloc"_ca;
                repaint();
                return;
            }
            if (fitxa.onReanalitza) fitxa.onReanalitza();
            missatge = text + ": com que aquesta cançó es va analitzar amb una versió d'abans, es torna a analitzar"_ca;
            repaint();
        };
        fitxa.onCompas = [this] (const std::string& nom)   // 1.99
        {
            auto* f = bib.busca (cancoTriada);
            if (f == nullptr || ! f->origen.empty()) return;
            f->compasCorregit = ! nom.empty();
            if (! nom.empty()) f->compas = nom;
            else if (auto d = llegeixDadesDe (f->fitxer)) f->compas = mibase::lector::detectaMetrica (*d).nom;
            desa();
            if (refaCompassos (cancoTriada))
            {
                missatge = "Compàs "_ca + S (f->compas) + ": s'han refet els compassos (les parts que havies corregit es mantenen al seu lloc)";
                repaint();
                return;
            }
            if (fitxa.onReanalitza) fitxa.onReanalitza();
            missatge = "Compàs "_ca + S (f->compas) + ": com que aquesta cançó es va analitzar amb una versió d'abans, es torna a analitzar";
            repaint();
        };
        fitxa.onDesplaca = [this] (int d)
        {
            auto* f = bib.busca (cancoTriada);
            if (f == nullptr || ! f->origen.empty()) return;
            f->desplacamentCompas = d;
            desa();
            // 1.66: si hi ha el que es va sentir, es tornen a fer els compassos en un moment
            if (refaCompassos (cancoTriada))
            {
                missatge = "S'ha mogut l'u del compàs (les parts que havies corregit es mantenen)"_ca;
                repaint();
                return;
            }
            if (fitxa.onReanalitza) fitxa.onReanalitza();
            missatge = "S'ha mogut l'u del compàs: com que aquesta cançó es va analitzar amb una versió d'abans, es torna a analitzar (les parts corregides es mantenen)"_ca;
            repaint();
        };
        fitxa.onDesaBateria = [this]
        {
            auto* f = bib.busca (cancoTriada);
            if (f == nullptr) return;
            if (! f->origen.empty()) { missatge = "Aquesta cançó és de "_ca + S (f->origen) + ": no tens el fitxer"_ca; repaint(); return; }
            f->analitzada = false;
            f->error.clear();
            analitzador.desaBateria (f->fitxer);
            missatge = "Es torna a separar «"_ca + S (f->meta.titol) + "»; quan acabi, la bateria serà a l'escriptori, a la carpeta «Mibase bateria»"_ca;
            fitxa.actualitza();
            llistaCancons.repaint();
            repaint();
        };
        fitxa.onEscolta = [this] (int i) { escoltaPart (i); };
        fitxa.onEscoltaPatro = [this] (std::shared_ptr<const mibase::bateria::Mostra> m) { if (escolta) escolta (std::move (m)); };   // 1.148
        fitxa.onEscoltaDes = [this] (int i) { escoltaPart (i, true); };
        fitxa.onAtura = [this] { aturaEscolta(); missatge = {}; repaint(); };
        fitxa.seccioSonant = [this] { return sonantSeccio; };
        fitxa.onEstilNou = [this] (std::function<void (const std::string&)> fet) { demanaEstilNou (std::move (fet)); };

        addChildComponent (crear);
        crear.onMissatge = [this] (const juce::String& t) { missatge = t; repaint(); };
        crear.onEscolta = [this] (std::shared_ptr<const mibase::bateria::Mostra> m) { if (escolta) escolta (std::move (m)); };   // 1.57
        // ---- Estils ----
        modelEstils.files = [this] { return (int) bib.estils.size(); };
        modelEstils.pinta = [this] (int r, juce::Graphics& g, int w, int h, bool sel) { pintaEstil (r, g, w, h, sel); };
        modelEstils.tria = [this] (int r) { estilTriat = r; omplFitxaEstil(); repaint(); };
        llistaEstils.setModel (&modelEstils);
        preparaLlista (llistaEstils, 40);
        // 1.44: la fitxa d'estil, element per element, amb m'agrada / no
        modelFitxaEstil.files = [this] { return (int) filesEstil.size(); };
        modelFitxaEstil.pinta = [this] (int r, juce::Graphics& g, int w, int h, bool) { pintaFilaEstil (r, g, w, h); };
        modelFitxaEstil.clic = [this] (int r, int x) { clicFilaEstil (r, x); };
        llistaFitxaEstil.setModel (&modelFitxaEstil);
        preparaLlista (llistaFitxaEstil, 24);
        llistaFitxaEstil.setOutlineThickness (0);
        llistaFitxaEstil.setColour (juce::ListBox::backgroundColourId, tema::lateral);
        for (auto* c : std::initializer_list<juce::Component*> { &llistaEstils, &llistaFitxaEstil, &btEstilNou, &btReanomena, &btEsborraEstil }) addChildComponent (c);
        btEstilNou.onClick = [this] { demanaEstilNou ([this] (const std::string&) { llistaEstils.updateContent(); repaint(); }); };
        btReanomena.onClick = [this] { reanomenaEstil(); };
        btEsborraEstil.onClick = [this] { esborraEstil(); };

        analitzador.onFet = [sp = juce::Component::SafePointer<Contingut> (this)] (const std::string& f, const Resultat& r)
        {
            if (sp != nullptr) sp->analitzada (f, r);
        };
        // les que van quedar pendents d'un altre dia
        for (auto& f : bib.cancons) if (! f.analitzada && f.error.empty()) cuaAnalisi (f.fitxer);

        buit.setText ("Encara no hi ha cap disc. Clica «Afegeix discs...» i tria la carpeta d'un disc o d'un grup "
                      "(Grup > Disc > mp3). Mibase en llegirà les cançons i n'omplirà les fitxes."_ca, juce::dontSendNotification);
        buit.setJustificationType (juce::Justification::centred);
        buit.setFont (dibuix::lletra (13.0f));
        buit.setColour (juce::Label::textColourId, tema::suau);
        buit.setInterceptsMouseClicks (false, false);
        addChildComponent (buit);
        omplDiscs();
        startTimer (250);
        setSize (1240, 720);
        revisaRitmes();   // 1.135
    }

    ~Contingut() override
    {
        aturaInternet->store (true);
        aturaEscolta();
        analitzador.onFet = nullptr;
        baixada.reset();
        juce::File (fitxerModel().getFullPathName() + ".part").deleteFile();
        juce::File (fitxerModelOnnx().getFullPathName() + ".part").deleteFile();
        juce::File (descarregues::modelRoformer().getFullPathName() + ".part").deleteFile();   // 1.147
    }

    void mostra (Pestanya p)
    {
        actual = p;
        pestanyes.setTriat ((int) p);
        const bool lector = p == Pestanya::Lector, estils = p == Pestanya::Estils;
        for (auto* c : std::initializer_list<juce::Component*> { &llistaDiscs, &llistaCancons, &vistaFitxa, &btAfegeixDisc, &btTreuDisc, &btCopia, &btSeparador, &btReanalitzaDisc, &btBiblioteca }) c->setVisible (lector);
        btAturaAnalisi.setVisible (lector && analitzador.pendents() > 1);   // 1.106
        for (auto* c : std::initializer_list<juce::Component*> { &llistaEstils, &btEstilNou, &btReanomena, &btEsborraEstil }) c->setVisible (estils);
        if (estils) { llistaEstils.updateContent(); omplFitxaEstil(); }
        llistaFitxaEstil.setVisible (estils && ! filesEstil.empty());   // 1.45: abans es quedava a sobre de les altres pestanyes
        crear.setVisible (p == Pestanya::Crear);
        if (p == Pestanya::Crear) crear.actualitza();
        if (lector) fitxa.actualitza();
        buit.setVisible (lector && discs.empty());
        resized();
        repaint();
    }

    bool teAfegirObert() const { return afegir != nullptr; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::fons);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (19.0f, true));
        g.drawText ("Song Creator", 18, 12, 200, 30, juce::Justification::centredLeft);

        if (actual == Pestanya::Lector)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText ("DISCS", llistaDiscs.getX(), llistaDiscs.getY() - 20, 200, 16, juce::Justification::centredLeft);
            g.drawText ("CANÇONS"_ca, llistaCancons.getX(), llistaCancons.getY() - 20, 200, 16, juce::Justification::centredLeft);
        }
        else if (actual == Pestanya::Estils) pintaFitxaEstil (g);

        // barra de baix: el que fa el Lector i l'últim missatge
        auto baix = zonaEstat;
        g.setColour (tema::lateral);
        g.fillRect (baix);
        g.setColour (tema::linia);
        g.drawHorizontalLine (baix.getY(), 0.0f, (float) getWidth());
        g.setFont (dibuix::lletra (12.5f));
        auto r = baix.reduced (18, 0);
        if (actual == Pestanya::Lector) r.removeFromRight (btCopia.getWidth() + btReanalitzaDisc.getWidth() + btBiblioteca.getWidth() + 28
                                                           + (btAturaAnalisi.isVisible() ? btAturaAnalisi.getWidth() + 8 : 0));
        const int pend = analitzador.pendents();
        juce::String t;
        if (pend > 0)
        {
            const auto ara = analitzador.enCurs();
            const auto* f = bib.busca (ara);
            t = "Analitzant"_ca + (f ? " «"_ca + S (f->meta.titol) + "»"_ca : juce::String()) + " (" + juce::String (juce::roundToInt (analitzador.progres() * 100)) + " %)"
                + (pend > 1 ? " \xc2\xb7 en queden "_ca + juce::String (pend - 1) : juce::String());
            g.setColour (tema::accent);
        }
        else
        {
            int n = (int) bib.cancons.size(), rev = 0;
            for (auto& f : bib.cancons) if (f.revisada) ++rev;
            t = juce::String (n) + (n == 1 ? " cançó"_ca : " cançons"_ca) + " \xc2\xb7 "_ca + juce::String (rev) + " revisades";
            g.setColour (tema::suau);
        }
        if (missatge.isNotEmpty()) t += "   \xc2\xb7   "_ca + missatge;
        g.drawText (t, r, juce::Justification::centredLeft, true);
    }

    // ---- 1.87: l'editor d'estructura -----------------------------------------------------------------------------------
    std::unique_ptr<EditorEstructura> editorEstructura;

    void obreEditorEstructura()
    {
        auto* f = bib.busca (cancoTriada);
        if (f == nullptr || ! f->analitzada || f->seccions.empty()) { missatge = "Primer s'ha d'analitzar la cançó"_ca; repaint(); return; }
        if (! f->origen.empty()) { missatge = "Aquesta cançó és de "_ca + S (f->origen) + ": no tens el fitxer per escoltar-la"_ca; repaint(); return; }
        if (f->compassos.size() < 2) { missatge = "Aquesta cançó es va analitzar amb una versió d'abans: torna-la a analitzar per editar l'estructura"_ca; repaint(); return; }
        if (quadraTempo (cancoTriada)) f = bib.busca (cancoTriada);   // 1.106.4: el tempo de la fitxa mana
        if (f == nullptr) return;
        aturaEscolta();
        EditorEstructura::Dades d;
        d.titol = S (f->meta.titol.empty() ? juce::File (S (f->fitxer)).getFileNameWithoutExtension().toStdString() : f->meta.titol);
        d.fitxer = juce::File (S (f->fitxer));
        d.parts = f->seccions;
        d.compassos = f->compassos;
        d.sentit = dadesAmbCompas (*f);   // 1.99: amb el compàs
        d.tempsPerCompas = f->tempsPerCompas;
        d.desplacament = f->desplacamentCompas;
        d.ajustos = ajustosDe (*f);
        d.banderetes = f->banderetesU;   // 1.89
        d.bpmGraella = f->bpmGraella;
        d.cru = llegeixDadesDe (f->fitxer);   // 1.145
        if (d.cru) mibase::lector::posaMetrica (*d.cru, f->compas);
        d.factorTemps = f->factorTemps;
        d.tempsTap = f->tempsTap;
        d.talls = f->tallsU;   // 1.146
        d.compas = f->compas;
        editorEstructura = std::make_unique<EditorEstructura> (std::move (d));
        editorEstructura->colorPart = [] (const mibase::lector::Seccio& s) { return colorPart (s); };
        editorEstructura->escolta = [this] (std::shared_ptr<mibase::bateria::Mostra> m) { if (escolta) escolta (m); };
        const auto fitxer = f->fitxer;
        editorEstructura->onDesa = [this, fitxer] (const EditorEstructura::Resultat& r)
        {
            auto* fx = bib.busca (fitxer);
            if (fx == nullptr) return;
            fx->seccions = r.parts;
            fx->compassos = r.compassos;   // les parts hi són a sobre: refaCompassos les reubica pel temps
            fx->seccionsCorregides = true;
            fx->revisada = true;           // revisada: compta sencera i no es torna a analitzar en bloc
            if (r.graellaCanviada)
            {
                fx->desplacamentCompas = r.desplacament;
                fx->ajustosU.clear();
                fx->ancoresU.clear();
                fx->tallsU = r.talls;   // 1.146
                for (auto& a : r.ajustos)
                {
                    if (a.tall >= 0.0) continue;
                    if (a.cap >= 0.0) fx->ancoresU.push_back ({ a.segons, a.cap });   // 1.88: l'u, exactament a la bandereta
                    else fx->ajustosU.push_back ({ a.segons, a.temps });
                }
                fx->banderetesU = r.banderetes;   // 1.89
                fx->bpmGraella = r.bpmGraella;
                fx->factorTemps = std::clamp (r.factorTemps, 0.25, 4.0);   // 1.106.3: el tempo fix ha refet els temps (×2, /2, ×3/2, ×2/3)
                if (r.bpmGraella <= 0.0 && (! r.tempsTap.empty() || ! fx->tempsTap.empty()) && r.bpm > 0.0)   // 1.145: picat, però no és fix
                {
                    fx->bpm = std::round (r.bpm * 100.0) / 100.0;
                    fx->bpmAlternatiu = r.bpm >= 100.0 ? r.bpm / 2.0 : r.bpm * 2.0;
                    fx->bpmCorregit = true;
                }
                fx->tempsTap = r.tempsTap;   // 1.145
                if (r.bpmGraella > 0.0)
                {
                    fx->bpm = r.bpmGraella;
                    fx->bpmAlternatiu = r.bpmGraella >= 100.0 ? r.bpmGraella / 2.0 : r.bpmGraella * 2.0;
                    fx->bpmCorregit = true;
                }
            }
            mibase::cancons::recalculaProgressions (*fx);
            desa();
            if (r.graellaCanviada && ! refaCompassos (fitxer)) cuaAnalisi (fitxer);
            missatge = r.graellaCanviada ? "Estructura desada; els compassos s'han refet amb el tempo i l'u que hi has posat. La cançó queda revisada."_ca
                                         : "Estructura desada. La cançó queda revisada."_ca;
            fitxa.actualitza();
            llistaCancons.repaint();
            omplDiscs();   // el comptador de revisades
            repaint();
        };
        editorEstructura->onTanca = [this]
        {
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<Contingut> (this)]
            {
                if (sp == nullptr) return;
                sp->editorEstructura.reset();
                sp->repaint();
            });
        };
        addAndMakeVisible (*editorEstructura);
        editorEstructura->setBounds (getLocalBounds());
        editorEstructura->grabKeyboardFocus();
    }

    void resized() override
    {
        if (editorEstructura != nullptr) editorEstructura->setBounds (getLocalBounds());   // 1.87
        auto r = getLocalBounds();
        zonaEstat = r.removeFromBottom (40);
        auto dalt = r.removeFromTop (54).reduced (18, 10);
        dalt.removeFromLeft (190);
        pestanyes.setBounds (dalt.removeFromLeft (pestanyes.ampladaIdeal()).withSizeKeepingCentre (pestanyes.ampladaIdeal(), 32));
        r = r.reduced (18, 6);
        r.removeFromTop (18);
        if (actual == Pestanya::Lector)
        {
            auto esq = r.removeFromLeft (juce::jlimit (220, 320, r.getWidth() / 4));
            auto botons = esq.removeFromBottom (34);
            esq.removeFromBottom (6);
            btSeparador.setBounds (esq.removeFromBottom (32));
            esq.removeFromBottom (8);
            llistaDiscs.setBounds (esq);
            btAfegeixDisc.setBounds (botons.removeFromLeft (btAfegeixDisc.ampladaIdeal()));
            botons.removeFromLeft (6);
            btTreuDisc.setBounds (botons.removeFromLeft (juce::jmin (botons.getWidth(), btTreuDisc.ampladaIdeal())));
            r.removeFromLeft (12);
            auto mig = r.removeFromLeft (juce::jlimit (280, 420, r.getWidth() * 2 / 5));
            llistaCancons.setBounds (mig);
            buit.setBounds (mig.reduced (24));
            r.removeFromLeft (12);
            vistaFitxa.setBounds (r.withTrimmedTop (-18));   // 1.97.1
            fitxa.alcadaMinima = vistaFitxa.getHeight();
            fitxa.setSize (vistaFitxa.getWidth() - vistaFitxa.getScrollBarThickness(), juce::jmax (fitxa.getHeight(), vistaFitxa.getHeight()));
            auto zb = zonaEstat.reduced (18, 4);
            btCopia.setBounds (zb.removeFromRight (btCopia.ampladaIdeal()));
            zb.removeFromRight (8);
            btReanalitzaDisc.setBounds (zb.removeFromRight (btReanalitzaDisc.ampladaIdeal()));
            zb.removeFromRight (8);
            btBiblioteca.setBounds (zb.removeFromRight (btBiblioteca.ampladaIdeal()));
            zb.removeFromRight (8);
            btAturaAnalisi.setBounds (zb.removeFromRight (btAturaAnalisi.ampladaIdeal()));   // 1.106
        }
        else if (actual == Pestanya::Estils)
        {
            auto esq = r.removeFromLeft (juce::jlimit (220, 300, r.getWidth() / 4));
            auto botons = esq.removeFromBottom (34);
            esq.removeFromBottom (8);
            llistaEstils.setBounds (esq);
            btEstilNou.setBounds (botons.removeFromLeft (btEstilNou.ampladaIdeal()));
            botons.removeFromLeft (6);
            btReanomena.setBounds (botons.removeFromLeft (btReanomena.ampladaIdeal()));
            botons.removeFromLeft (6);
            btEsborraEstil.setBounds (botons.removeFromLeft (juce::jmin (botons.getWidth(), btEsborraEstil.ampladaIdeal())));
            r.removeFromLeft (16);
            zonaEstil = r.withTrimmedTop (-18);
            llistaFitxaEstil.setBounds (zonaEstil.reduced (1).withTrimmedTop (84));
        }
        else { zonaCrear = r; crear.setBounds (r); }
        if (afegir != nullptr) afegir->setBounds (getLocalBounds());
    }

private:
    // ---------------------------------------------------------------------------------------------------------------
    // La còpia de seguretat bona més nova (còpia, seguretat 1..3)
    std::pair<juce::File, std::optional<Biblioteca>> millorCopia()
    {
        std::vector<juce::File> v;
        const auto d = carpetaSongCreator();
        for (auto n : { juce::String ("biblioteca (còpia).json"_ca), juce::String ("biblioteca (seguretat 1).json"), juce::String ("biblioteca (seguretat 2).json"),
                        juce::String ("biblioteca (seguretat 3).json") })
            if (d.getChildFile (n).existsAsFile()) v.push_back (d.getChildFile (n));
        std::sort (v.begin(), v.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (auto& c : v)
            if (auto b = mibase::cancons::llegeix (U (c.loadFileAsString())); b && ! b->cancons.empty()) return { c, std::move (b) };
        return { {}, std::nullopt };
    }

    void carrega()
    {
        const auto f = fitxerBiblioteca();
        if (f.existsAsFile())
        {
            if (auto b = mibase::cancons::llegeix (U (f.loadFileAsString()))) bib = std::move (*b);
            else if (auto [copia, bc] = millorCopia(); bc)
            {
                // 1.47: la biblioteca no es pot llegir (per exemple, plena de zeros després d'un reinici): es carrega la còpia
                // de seguretat més nova que sigui bona, i la dolenta es guarda a part
                f.copyFileTo (f.getSiblingFile ("biblioteca (malmesa " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ").json"));
                bib = std::move (*bc);
                missatge = "La biblioteca no es podia llegir: s'ha carregat la còpia de seguretat del "_ca
                         + copia.getLastModificationTime().formatted ("%d/%m a les %H:%M") + " (" + copia.getFileName() + ")";
                desa();
            }
            else
            {
                // un fitxer malmès no s'esborra: es guarda a part, amb la data (1.47: abans es podia trepitjar una còpia anterior)
                f.copyFileTo (f.getSiblingFile ("biblioteca (malmesa " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ").json"));
                missatge = "La biblioteca estava malmesa: se n'ha guardat una còpia i se'n comença una de nova"_ca;
            }
        }
        // 1.47: les biblioteques «malmeses» d'abans es tornen a provar de llegir (ara la lectura és tolerant) i les cançons que
        // no hi ha a la d'ara s'hi afegeixen; el fitxer passa a dir-se «... recuperada» perquè no es torni a sumar.
        int recuperades = 0;
        for (auto& m : carpetaSongCreator().findChildFiles (juce::File::findFiles, false, "biblioteca (malmesa*.json"))
        {
            if (m.getFileName().contains ("recuperada")) continue;
            auto vella = mibase::cancons::llegeix (U (m.loadFileAsString()));
            if (! vella) continue;
            for (auto& c : vella->cancons)
                if (bib.busca (c.fitxer) == nullptr) { bib.cancons.push_back (c); ++recuperades; }
            for (auto& e : vella->estils) if (std::find (bib.estils.begin(), bib.estils.end(), e) == bib.estils.end()) bib.estils.push_back (e);
            for (auto& [g, v] : vella->estilsDeGrup) if (! bib.estilsDeGrup.count (g)) bib.estilsDeGrup[g] = v;
            for (auto& [e, v] : vella->preferencies) for (auto& [k, x] : v) if (! bib.preferencies[e].count (k)) bib.preferencies[e][k] = x;
            m.moveFileTo (m.getSiblingFile (m.getFileNameWithoutExtension() + " recuperada.json"));
        }
        if (recuperades > 0)
        {
            missatge = "S'han recuperat "_ca + juce::String (recuperades) + " cançons de la biblioteca que s'havia malmès"_ca;
            desa();
        }
        if (bib.estils.empty())
            for (int i = 0; i < mibase::mix::numEstils; ++i) bib.estils.push_back (mibase::mix::nomEstil ((mibase::mix::Estil) i));
        mibase::cancons::ordenaEstils (bib.estils);   // 1.70
    }

    // 1.47: desar amb seguretat. Un reinici de l'ordinador mentre es desava va deixar biblioteca.json de la mida bona però
    // ple de zeros. Ara: (1) s'escriu a un fitxer temporal i es força a disc (flush = FlushFileBuffers a Windows);
    // (2) es torna a llegir i es comprova que és una biblioteca bona; (3) només llavors substitueix l'anterior.
    // A més, la primera vegada de cada sessió, l'anterior (si és bona) passa a les còpies de seguretat (se'n guarden 3).
    static bool fitxerBo (const juce::File& f)
    {
        if (! f.existsAsFile() || f.getSize() < 2) return false;
        return mibase::cancons::llegeix (U (f.loadFileAsString())).has_value();
    }

    void desa()
    {
        if (senseDesar) return;   // 1.147: mentre es canvien moltes cançons seguides, es desa un sol cop al final
        mibase::cancons::ordenaEstils (bib.estils);   // 1.70: sempre per ordre (l'arrel primer)
        const auto dir = carpetaSongCreator();
        dir.createDirectory();
        const auto f = fitxerBiblioteca();
        if (! copiaFeta && fitxerBo (f))
        {
            auto seg = [&] (int n) { return f.getSiblingFile ("biblioteca (seguretat " + juce::String (n) + ").json"); };
            seg (3).deleteFile();
            seg (2).moveFileTo (seg (3));
            seg (1).moveFileTo (seg (2));
            f.copyFileTo (seg (1));
            f.copyFileTo (f.getSiblingFile ("biblioteca (còpia).json"_ca));
            copiaFeta = true;
        }
        const auto tmp = f.getSiblingFile ("biblioteca.json.tmp");
        const auto text = mibase::cancons::desa (bib);
        mibase::apres::posa (mibase::apres::dela (bib));   // 1.119: el que s'ha après va als menús de patrons
        bool be = false;
        {
            tmp.deleteFile();
            juce::FileOutputStream out (tmp);
            if (out.openedOk())
            {
                be = out.write (text.data(), text.size());
                out.flush();   // a disc de debò
                be = be && out.getStatus().wasOk();
            }
        }
        if (be && tmp.getSize() == (juce::int64) text.size() && fitxerBo (tmp) && tmp.moveFileTo (f))
        {
            // 1.50: una còpia a la carpeta triada (pendrive, núvol...), un cop per sessió
            if (! copiaExternaFeta && carpetaCopies().isDirectory()) { copiaExternaFeta = true; copiaExterna(); }
            return;
        }
        missatge = "No s'ha pogut desar la biblioteca a "_ca + f.getFullPathName() + " (la d'abans no s'ha tocat)"_ca;
        repaint();
    }

    // ---- Biblioteca: còpies, importar i exportar (1.50) --------------------------------------------------------------
    juce::File fitxerCarpetaCopies() { return carpetaSongCreator().getChildFile ("carpeta de les copies.txt"); }
    juce::File carpetaCopies()
    {
        const auto t = fitxerCarpetaCopies().loadFileAsString().trim();
        return t.isNotEmpty() && juce::File::isAbsolutePath (t) ? juce::File (t) : juce::File();
    }
    juce::Array<juce::File> copiesExternes()
    {
        auto v = carpetaCopies().isDirectory() ? carpetaCopies().findChildFiles (juce::File::findFiles, false, "Mibase biblioteca *.json") : juce::Array<juce::File>();
        std::sort (v.begin(), v.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
        return v;
    }
    // Torna true si s'ha fet. Una per dia (la del mateix dia es refà); se'n guarden les 10 últimes.
    bool copiaExterna()
    {
        const auto d = carpetaCopies();
        const auto f = fitxerBiblioteca();
        if (! d.isDirectory() || ! fitxerBo (f)) return false;
        const auto desti = d.getChildFile ("Mibase biblioteca " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d") + ".json");
        const auto tmp = d.getChildFile ("Mibase biblioteca (s'esta copiant).tmp");
        if (! f.copyFileTo (tmp) || ! fitxerBo (tmp) || ! tmp.moveFileTo (desti)) { tmp.deleteFile(); return false; }
        auto v = copiesExternes();
        for (int k = 0; k + 10 < v.size(); ++k) v[k].deleteFile();
        return true;
    }

    void triaCarpetaCopies (bool ferCopia)
    {
        tria = std::make_unique<juce::FileChooser> ("Tria on es guarden les còpies de la biblioteca (un pendrive, Google Drive, OneDrive...)"_ca,
                                                    carpetaCopies().isDirectory() ? carpetaCopies() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
        tria->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                           [this, ferCopia, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto d = fc.getResult();
            if (! d.isDirectory()) return;
            fitxerCarpetaCopies().replaceWithText (d.getFullPathName());
            missatge = "Les còpies es guardaran a "_ca + d.getFullPathName() + " (una cada dia que facis servir el Song Creator)";
            if (ferCopia) missatge = copiaExterna() ? "Còpia feta a "_ca + d.getFullPathName() : "No s'ha pogut fer la còpia a "_ca + d.getFullPathName();
            repaint();
        });
    }

    void menuBiblioteca()
    {
        juce::PopupMenu m;
        const auto d = carpetaCopies();
        const auto v = copiesExternes();
        m.addSectionHeader ("Còpies de seguretat"_ca);
        m.addItem (1, d.isDirectory() ? "Fes una còpia ara"_ca : "Fes una còpia ara (tria on)..."_ca);
        m.addItem (2, d.isDirectory() ? "Canvia on es guarden les còpies ("_ca + d.getFileName() + ")..." : "Tria on es guarden les còpies..."_ca);
        if (! v.isEmpty())
            m.addItem (0, "Última còpia: "_ca + v.getLast().getLastModificationTime().formatted ("%d/%m/%Y a les %H:%M"), false);
        m.addItem (3, "Recupera una còpia..."_ca);
        m.addItem (4, "Recupera les parts corregides a mà (de les còpies)..."_ca);   // 1.98.1
        m.addSeparator();
        m.addSectionHeader ("Compartir"_ca);
        m.addItem (10, "Importa la biblioteca d'un altre (o un estil)..."_ca);
        const auto ori = mibase::cancons::origens (bib);
        if (! ori.empty())
        {
            juce::PopupMenu t;
            int k = 0;
            for (auto& [o, n] : ori) t.addItem (100 + k++, S (o) + " (" + juce::String (n) + " cançons)"_ca);
            m.addSubMenu ("Treu les cançons importades de..."_ca, t);
        }
        juce::PopupMenu e;
        for (int k = 0; k < (int) bib.estils.size(); ++k) e.addItem (200 + k, S (bib.estils[(size_t) k]));
        m.addSubMenu ("Exporta un estil..."_ca, e, ! bib.estils.empty());
        m.addItem (11, "Exporta tota la biblioteca..."_ca);
        m.addSeparator();
        m.addSectionHeader ("Els teus ordinadors (casa, feina, portàtil)"_ca);   // 1.101
        m.addItem (20, "Exporta per a un altre ordinador meu..."_ca);
        m.addItem (21, "Ajunta la biblioteca d'un altre ordinador meu..."_ca);
        m.addSeparator();
        m.addSectionHeader ("Internet"_ca);
        m.addItem (12, "Equivalències d'etiquetes (energetic = canyera...)"_ca);
        m.addItem (13, fitxerClauLastfm().loadFileAsString().trim().isEmpty() ? "Clau de Last.fm (opcional)..."_ca : "Clau de Last.fm (posada)..."_ca);
        m.addSeparator();
        m.addSectionHeader ("Ritmes apresos"_ca);   // 1.139
        m.addItem (30, informeEnMarxa ? "S'està fent l'informe..."_ca : "Copia l'informe dels ritmes (per què no se n'aprenen més)"_ca, ! informeEnMarxa);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btBiblioteca), [this, ori, sp = juce::Component::SafePointer<Contingut> (this)] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            if (r == 1)
            {
                if (! carpetaCopies().isDirectory()) { triaCarpetaCopies (true); return; }
                missatge = copiaExterna() ? "Còpia feta a "_ca + carpetaCopies().getFullPathName() : "No s'ha pogut fer la còpia"_ca;
                repaint();
            }
            else if (r == 2) triaCarpetaCopies (false);
            else if (r == 30) informeRitmes();
            else if (r == 3) recuperaCopia();
            else if (r == 4) recuperaParts();
            else if (r == 10) importaBiblioteca();
            else if (r == 11) exporta (bib, "Mibase biblioteca.json");
            else if (r == 20) exportaPerOrdinador();   // 1.101
            else if (r == 21) ajuntaDOrdinador();
            else if (r == 12)
            {
                fitxerTaulaInternet().startAsProcess();
                missatge = "S'obre la taula al Bloc de notes: una línia per etiqueta (etiqueta d'internet = la teva). Desa-la i torna a buscar el disc."_ca;
                repaint();
            }
            else if (r == 13)
            {
                dialeg = std::make_unique<DialegText> ("Clau de Last.fm"_ca,
                    "Opcional: amb una clau de Last.fm hi haurà més etiquetes per cançó (Last.fm ara la dona només als comptes Pro). Sense clau es fa servir MusicBrainz. Deixa-ho buit per treure-la."_ca,
                    "Desa"_ca, [] (const juce::String&) { return juce::String(); },
                    [this] (const juce::String& t)
                    {
                        fitxerClauLastfm().getParentDirectory().createDirectory();
                        fitxerClauLastfm().replaceWithText (t.trim());
                        missatge = t.trim().isEmpty() ? "Clau de Last.fm treta"_ca : "Clau de Last.fm desada"_ca;
                        repaint();
                    }, fitxerClauLastfm().loadFileAsString().trim());
                DialegText::mostra (*this, dialeg);
            }
            else if (r >= 200 && r - 200 < (int) bib.estils.size())
            {
                const auto estil = bib.estils[(size_t) (r - 200)];
                const auto b = mibase::cancons::nomesEstil (bib, estil);
                if (b.cancons.empty()) { missatge = "L'estil «"_ca + S (estil) + "» encara no té cap cançó analitzada"_ca; repaint(); return; }
                exporta (b, "Estil " + juce::File::createLegalFileName (S (estil)) + ".json");
            }
            else if (r >= 100 && r < 200)
            {
                auto it = ori.begin();
                std::advance (it, r - 100);
                if (it == ori.end()) return;
                const auto o = it->first;
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Treu les cançons importades"_ca,
                    "Es trauran les "_ca + juce::String (it->second) + " cançons de "_ca + S (o) + ". Les teves no es toquen.", "Treu-les", "Cancel·la"_ca, this,
                    juce::ModalCallbackFunction::create ([this, o, sp] (int res)
                    {
                        if (sp == nullptr || res != 1) return;
                        const int n = mibase::cancons::treuOrigen (bib, o);
                        desa();
                        refresca();
                        missatge = "S'han tret "_ca + juce::String (n) + " cançons de "_ca + S (o);
                        repaint();
                    }));
            }
        });
    }

    void refresca()
    {
        omplDiscs();
        omplCancons();
        llistaEstils.updateContent();
        fitxa.actualitza();
        llistaDiscs.repaint();
        llistaCancons.repaint();
    }

    void exporta (const Biblioteca& b, const juce::String& nom)
    {
        tria = std::make_unique<juce::FileChooser> ("On la vols desar?", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (nom), "*.json");
        const auto text = mibase::cancons::desa (b);
        const int n = (int) b.cancons.size();
        tria->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                           [this, text, n, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            auto f = fc.getResult();
            if (f == juce::File()) return;
            if (! f.hasFileExtension ("json")) f = f.withFileExtension ("json");
            missatge = f.replaceWithText (S (text), false, false, "\n") ? "Exportades "_ca + juce::String (n) + " cançons a "_ca + f.getFullPathName()
                                                                         : "No s'ha pogut desar a "_ca + f.getFullPathName();
            repaint();
        });
    }

    // ---- 1.101: la biblioteca d'en Roger en més d'un ordinador -----------------------------------------------------------
    // Un .zip amb la biblioteca (només les cançons teves) i les dades de cada cançó (el que s'ha sentit), per ajuntar-ho a
    // l'altre ordinador sense tornar a analitzar.
    void exportaPerOrdinador()
    {
        const auto nom = "Mibase per a un altre ordinador " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d") + ".zip";
        tria = std::make_unique<juce::FileChooser> ("On el vols desar? (un pendrive, Google Drive, OneDrive...)"_ca,
                                                    juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (nom), "*.zip");
        tria->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                           [this, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            auto f = fc.getResult();
            if (f == juce::File()) return;
            if (! f.hasFileExtension ("zip")) f = f.withFileExtension ("zip");
            Biblioteca meva = bib;
            meva.cancons.erase (std::remove_if (meva.cancons.begin(), meva.cancons.end(), [] (const mibase::cancons::Fitxa& x) { return ! x.origen.empty(); }),
                                meva.cancons.end());
            const auto text = mibase::cancons::desa (meva);
            juce::ZipFile::Builder zb;
            zb.addEntry (new juce::MemoryInputStream (text.data(), text.size(), true), 9, "biblioteca.json", juce::Time::getCurrentTime());
            int ambDades = 0;
            for (auto& c : meva.cancons)
                if (const auto d = fitxerDades (c.fitxer); d.existsAsFile()) { zb.addFile (d, 0, "dades/" + d.getFileName()); ++ambDades; }
            const auto tmp = f.getSiblingFile (f.getFileNameWithoutExtension() + " (s'esta desant).tmp");
            bool be = false;
            {
                tmp.deleteFile();
                juce::FileOutputStream out (tmp);
                be = out.openedOk() && zb.writeToStream (out, nullptr);
                out.flush();
                be = be && out.getStatus().wasOk();
            }
            be = be && tmp.moveFileTo (f);
            if (! be) tmp.deleteFile();
            missatge = be ? "Desat: "_ca + juce::String ((int) meva.cancons.size()) + " cançons (" + juce::String (ambDades) + " amb les dades). A l'altre ordinador: Biblioteca > Ajunta la biblioteca d'un altre ordinador meu."
                          : "No s'ha pogut desar a "_ca + f.getFullPathName();
            repaint();
        });
    }

    void ajuntaDOrdinador()
    {
        tria = std::make_unique<juce::FileChooser> ("Tria el fitxer que has exportat a l'altre ordinador"_ca, juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.zip");
        tria->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [this, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto fz = fc.getResult();
            if (! fz.existsAsFile()) return;
            auto zip = std::make_shared<juce::ZipFile> (fz);
            const int ij = zip->getIndexOfFileName ("biblioteca.json");
            std::optional<Biblioteca> altra;
            if (ij >= 0)
                if (std::unique_ptr<juce::InputStream> in (zip->createStreamForEntry (ij)); in != nullptr)
                    altra = mibase::cancons::llegeix (U (in->readEntireStreamAsString()));
            if (! altra) { missatge = "Aquest fitxer no és una biblioteca exportada des d'un altre ordinador (Biblioteca > Exporta per a un altre ordinador meu)"_ca; repaint(); return; }
            auto nova = std::make_shared<Biblioteca> (bib);
            const auto res = std::make_shared<mibase::cancons::ResultatAjunta> (
                mibase::cancons::ajunta (*nova, *altra, [] (const std::string& c) { return juce::File::isAbsolutePath (S (c)) && juce::File (S (c)).existsAsFile(); }));
            juce::String text = "Cançons que ja tenies: "_ca + juce::String (res->iguals) + " (es queden les d'aquí)\n"
                + "Cançons que són a tots dos llocs i es queden les de l'altre ordinador (tenen més correccions o són més noves): "_ca + juce::String (res->dAlla) + "\n"
                + "Cançons noves: "_ca + juce::String (res->afegides) + "\n";
            if (res->ambCorreccions > 0) text += "Cançons a les quals s'afegeixen correccions de l'altre ordinador: "_ca + juce::String (res->ambCorreccions) + "\n";
            if (res->noTrobades > 0) text += "Cançons que no es troben en aquest ordinador (no s'afegeixen): "_ca + juce::String (res->noTrobades) + "\n";
            text += "\nLa biblioteca d'ara es guarda com a «biblioteca (abans d'ajuntar).json»."_ca;
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Ajunta la biblioteca"_ca, text, "Ajunta-les", "Cancel·la"_ca, this,
                juce::ModalCallbackFunction::create ([this, sp, nova, res, zip] (int r)
                {
                    if (sp == nullptr || r != 1) return;
                    fitxerBiblioteca().copyFileTo (fitxerBiblioteca().getSiblingFile ("biblioteca (abans d'ajuntar).json"));
                    int copiades = 0;
                    for (auto& [alla, aqui] : res->dadesACopiar)
                    {
                        const auto nomZip = "dades/" + juce::String::toHexString (juce::String (S (alla)).hashCode64()) + ".mbd";
                        const int i = zip->getIndexOfFileName (nomZip);
                        if (i < 0) continue;
                        std::unique_ptr<juce::InputStream> in (zip->createStreamForEntry (i));
                        if (in == nullptr) continue;
                        juce::MemoryBlock mb;
                        in->readIntoMemoryBlock (mb);
                        const auto desti = fitxerDades (aqui);
                        desti.getParentDirectory().createDirectory();
                        if (desti.replaceWithData (mb.getData(), mb.getSize())) ++copiades;
                    }
                    for (auto& [alla, aqui] : res->dadesACopiar)   // la mida i la data, les del fitxer d'aquest ordinador
                        if (auto* f = nova->busca (aqui))
                        {
                            const juce::File fl (S (aqui));
                            f->mida = fl.getSize();
                            f->data = fl.getLastModificationTime().toMilliseconds();
                        }
                    bib = std::move (*nova);
                    desa();
                    refresca();
                    missatge = "Biblioteca ajuntada: "_ca + juce::String (res->afegides) + " cançons noves, " + juce::String (res->dAlla)
                             + " de l'altre ordinador, " + juce::String (res->iguals) + " ja hi eren (" + juce::String (copiades) + " amb les dades copiades)";
                    repaint();
                }));
        });
    }

    void importaBiblioteca()
    {
        tria = std::make_unique<juce::FileChooser> ("Tria la biblioteca (o l'estil) que t'han passat"_ca, juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.json");
        tria->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [this, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            auto altra = mibase::cancons::llegeix (U (f.loadFileAsString()));
            int analitzades = 0;
            if (altra) for (auto& c : altra->cancons) if (c.analitzada) ++analitzades;
            if (! altra || analitzades == 0) { missatge = "Aquest fitxer no és una biblioteca de Mibase amb cançons analitzades"_ca; repaint(); return; }
            auto b = std::make_shared<Biblioteca> (std::move (*altra));
            dialeg = std::make_unique<DialegText> ("De qui és?"_ca,
                juce::String (analitzades) + " cançons analitzades. Escriu de qui són (per exemple: Alfredo). Si ja n'havies importat d'aquesta persona, s'actualitzen."_ca,
                "Importa-les"_ca,
                [] (const juce::String& t) -> juce::String { return t.trim().isEmpty() ? "Escriu un nom."_ca : juce::String(); },
                [this, b] (const juce::String& t)
                {
                    const auto o = U (t.trim().removeCharacters ("[]"));
                    const int n = mibase::cancons::importa (bib, *b, o);
                    desa();
                    refresca();
                    missatge = "Importades "_ca + juce::String (n) + " cançons de "_ca + S (o) + ". Compten als estils; les trobaràs als discs amb «· "_ca + S (o) + "».";
                    repaint();
                });
            DialegText::mostra (*this, dialeg);
        });
    }

    // 1.98.1: torna a posar les parts (i el tempo, la tonalitat i els acords) corregits a mà que es van perdre en tornar a
    // analitzar. Es miren totes les còpies (les de seguretat, la carpeta de còpies...), de la més nova a la més vella.
    std::vector<juce::File> totesLesCopies()
    {
        std::vector<juce::File> v;
        const auto d = carpetaSongCreator();
        for (auto& f : d.findChildFiles (juce::File::findFiles, false, "biblioteca (*.json")) v.push_back (f);
        for (auto& f : copiesExternes()) v.push_back (f);
        std::sort (v.begin(), v.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        return v;
    }

    void recuperaParts()
    {
        auto prova = std::make_shared<Biblioteca> (bib);
        int n = 0;
        for (auto& c : totesLesCopies())
            if (auto b = mibase::cancons::llegeix (U (c.loadFileAsString())))
                n += mibase::cancons::recuperaCorreccions (*prova, *b);
        if (n == 0)
        {
            missatge = "No hi ha cap còpia amb parts corregides que no tinguis ara"_ca;
            repaint();
            return;
        }
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Recupera les parts corregides"_ca,
            "Hi ha "_ca + juce::String (n) + " cançons amb parts (o tempo, tonalitat, acords) corregides a mà a les còpies que ara no hi són. "
            "Es tornen a posar (la resta no es toca). La biblioteca d'ara es guarda com a «biblioteca (abans de recuperar).json»."_ca,
            "Recupera-les", "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([this, prova, n, sp = juce::Component::SafePointer<Contingut> (this)] (int res)
            {
                if (sp == nullptr || res != 1) return;
                fitxerBiblioteca().copyFileTo (fitxerBiblioteca().getSiblingFile ("biblioteca (abans de recuperar).json"));
                bib = std::move (*prova);
                desa();
                refresca();
                missatge = "Recuperades les correccions de "_ca + juce::String (n) + " cançons"_ca;
                repaint();
            }));
    }

    void recuperaCopia()
    {
        const auto inici = carpetaCopies().isDirectory() ? carpetaCopies() : carpetaSongCreator();
        tria = std::make_unique<juce::FileChooser> ("Tria la còpia que vols recuperar"_ca, inici, "*.json");
        tria->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [this, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            auto b = mibase::cancons::llegeix (U (f.loadFileAsString()));
            if (! b) { missatge = "Aquest fitxer no és una biblioteca de Mibase"_ca; repaint(); return; }
            auto nova = std::make_shared<Biblioteca> (std::move (*b));
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Recupera la còpia"_ca,
                "La biblioteca d'ara ("_ca + juce::String ((int) bib.cancons.size()) + " cançons) se substitueix per la còpia ("_ca
                + juce::String ((int) nova->cancons.size()) + " cançons). La d'ara es guarda com a «biblioteca (abans de recuperar).json»."_ca,
                "Recupera-la", "Cancel·la"_ca, this,
                juce::ModalCallbackFunction::create ([this, sp, nova, nom = f.getFileName()] (int res)
                {
                    if (sp == nullptr || res != 1) return;
                    fitxerBiblioteca().copyFileTo (fitxerBiblioteca().getSiblingFile ("biblioteca (abans de recuperar).json"));
                    bib = std::move (*nova);
                    desa();
                    refresca();
                    missatge = "Recuperada la còpia "_ca + nom + " (" + juce::String ((int) bib.cancons.size()) + " cançons)"_ca;
                    repaint();
                }));
        });
    }

    // ---- Escolta (1.49) ---------------------------------------------------------------------------------------------
    // 1.144: la guitarra sola d'una part (o de tota la cançó)
    void obreGuitarraSola (int i)
    {
        const auto* f = bib.busca (cancoTriada);
        if (f == nullptr) return;
        aturaEscolta();
        FinestraGuitarraSola::Connexions c;
        c.escolta = escolta;
        c.aPista = guitarraAPista;
        c.enTancar = [sp = juce::Component::SafePointer<Contingut> (this)] { if (sp != nullptr) sp->guitarraSola = nullptr; };
        guitarraSola = nullptr;
        guitarraSola = std::make_unique<FinestraGuitarraSola> (*f, i, std::move (c));
    }

    void aturaEscolta()
    {
        ++generacioEscolta;
        if (sonantSeccio >= 0 && escolta) escolta (nullptr);
        sonantSeccio = -1;
        fitxa.repaint();
    }

    void escoltaPart (int i, bool forca = false)
    {
        auto* f = bib.busca (cancoTriada);
        if (f == nullptr || i < 0 || i >= (int) f->seccions.size()) return;
        if (! forca && sonantSeccio == i && sonantFitxer == cancoTriada) { aturaEscolta(); missatge = {}; repaint(); return; }
        aturaEscolta();
        if (guitarraSola != nullptr) guitarraSola->jaNoSona();   // 1.144
        const bool orig = fitxa.escOriginal, bat = fitxa.escBateria, bx = fitxa.escBaix;
        if (! orig && ! bat && ! bx) { missatge = "Tria què vols escoltar: l'original, la bateria o el baix"_ca; repaint(); return; }
        if (! orig && f->bateria.empty() && f->baix.empty())
        {
            missatge = "Aquesta cançó no té la bateria ni el baix (no s'han separat): escolta l'original"_ca;
            repaint();
            return;
        }
        const int gen = generacioEscolta;
        sonantFitxer = cancoTriada;
        sonantSeccio = i;
        sonantFins = 0;
        const bool calTemps = f->compassos.empty();
        missatge = calTemps ? "Preparant l'escolta (el primer cop es tornen a llegir els temps de la cançó: uns segons)..."_ca
                            : "Preparant l'escolta..."_ca;
        repaint();
        fitxa.repaint();
        juce::Thread::launch ([sp = juce::Component::SafePointer<Contingut> (this), copia = *f, i, orig, bat, bx, gen, calTemps]() mutable
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (S (copia.fitxer))));
            std::vector<double> nous;
            juce::String error;
            if (r != nullptr && calTemps)
            {
                // les fitxes d'abans de la 1.49 no tenen on comença cada compàs: es torna a fer l'anàlisi (sense separar)
                const auto llarg = r->lengthInSamples;
                juce::AudioBuffer<float> b (2, (int) llarg);
                r->read (&b, 0, (int) llarg, 0, true, true);
                std::vector<float> mono ((size_t) llarg);
                for (int k = 0; k < (int) llarg; ++k) mono[(size_t) k] = 0.5f * (b.getSample (0, k) + b.getSample (1, k));
                double fsN = r->sampleRate;
                auto petit = mibase::lector::redueix (mono.data(), mono.size(), r->sampleRate, fsN);
                const auto a = mibase::lector::analitza (petit.data(), petit.size(), fsN);
                if (a.correcte && a.numCompassos() > 0) nous = mibase::cancons::iniciCompassos (a);
                copia.compassos = nous;
            }
            const auto& s = copia.seccions[(size_t) i];
            const double fs = r != nullptr ? r->sampleRate : 44100.0;
            auto m = mibase::cancons::sonaPart (copia, s.compasIni, s.compasFi, fs, bat, bx);
            // 1.62: la primera part sona des del principi del fitxer (el que hi ha abans del primer u no es perd)
            const double previ = s.compasIni == 0 ? juce::jlimit (0.0, 20.0, mibase::cancons::segonsCompas (copia, 0)) : 0.0;
            if (m != nullptr && previ > 0.0)
            {
                const auto z = (size_t) std::llround (previ * fs);
                m->L.insert (m->L.begin(), z, 0.0f);
                m->R.insert (m->R.begin(), z, 0.0f);
            }
            if (orig)
            {
                if (r == nullptr) error = "No es pot llegir el fitxer original"_ca;
                else
                {
                    const double t0 = mibase::cancons::segonsCompas (copia, s.compasIni) - previ, t1 = mibase::cancons::segonsCompas (copia, s.compasFi);
                    const auto ini = (juce::int64) std::llround (t0 * fs);
                    const int n = (int) std::llround ((t1 - t0) * fs);   // 1.68: compassos sencers (abans, +0,4 s: se sentia l'u següent)
                    juce::AudioBuffer<float> b (2, juce::jmax (1, n));
                    b.clear();
                    r->read (&b, 0, n, ini, true, true);
                    if (m == nullptr)
                    {
                        m = std::make_shared<mibase::bateria::Mostra>();
                        m->fs = fs;
                        m->L.assign ((size_t) n, 0.0f);
                        m->R = m->L;
                    }
                    const float guany = (bat || bx) ? 0.6f : 1.0f;   // amb la transcripció a sobre, l'original una mica més fluix
                    for (int k = 0; k < n && k < (int) m->L.size(); ++k)
                    {
                        m->L[(size_t) k] += guany * b.getSample (0, k);
                        m->R[(size_t) k] += guany * b.getSample (1, k);
                    }
                }
            }
            // 1.68: s'acaba just abans de l'u del compàs següent (amb una baixada curta, perquè no peti)
            if (m != nullptr)
            {
                const double tA = mibase::cancons::segonsCompas (copia, s.compasIni) - previ, tB = mibase::cancons::segonsCompas (copia, s.compasFi);
                const size_t fi = (size_t) std::max (0.0, (tB - tA - 0.012) * fs);
                if (m->L.size() > fi) { m->L.resize (fi); m->R.resize (fi); }
                const size_t baixada = std::min (m->L.size(), (size_t) (0.025 * fs));
                for (size_t k = 0; k < baixada; ++k)
                {
                    const float g = (float) k / (float) std::max<size_t> (1, baixada);
                    m->L[m->L.size() - 1 - k] *= g;
                    m->R[m->R.size() - 1 - k] *= g;
                }
            }
            if (m != nullptr)
            {
                float pic = 0.0f;
                for (size_t k = 0; k < m->L.size(); ++k) pic = std::max ({ pic, std::abs (m->L[k]), std::abs (m->R[k]) });
                if (pic > 0.95f) for (size_t k = 0; k < m->L.size(); ++k) { m->L[k] *= 0.95f / pic; m->R[k] *= 0.95f / pic; }
            }
            const double segons = m != nullptr ? (double) m->L.size() / fs : 0.0;
            juce::MessageManager::callAsync ([sp, m, nous, error, gen, segons, fitxer = copia.fitxer, nom = s.nom, ini = s.compasIni, fi = s.compasFi]
            {
                if (sp == nullptr) return;
                auto& c = *sp;
                if (! nous.empty())
                    if (auto* f = c.bib.busca (fitxer)) { f->compassos = nous; c.desa(); }
                if (gen != c.generacioEscolta) return;   // mentrestant s'ha aturat o se n'ha triat una altra
                if (m == nullptr || error.isNotEmpty())
                {
                    c.sonantSeccio = -1;
                    c.missatge = error.isNotEmpty() ? error : "No hi ha res a escoltar en aquesta part"_ca;
                }
                else
                {
                    if (c.escolta) c.escolta (m);
                    c.sonantFins = juce::jmax<juce::uint32> (1, juce::Time::getMillisecondCounter() + (juce::uint32) (segons * 1000.0));
                    c.missatge = "Escoltant: "_ca + S (nom) + " (compassos " + juce::String (ini + 1) + "-" + juce::String (fi) + "). Torna a clicar per aturar-ho."_ca;
                }
                c.fitxa.repaint();
                c.repaint();
            });
        });
    }

    // ---- Lector ------------------------------------------------------------------------------------------------------
    void omplDiscs()
    {
        discs = bib.discs();
        omplFilesDiscs();
        buit.setVisible (actual == Pestanya::Lector && discs.empty());
        buit.toFront (false);
        llistaDiscs.repaint();
        omplCancons();
    }

    void omplCancons()
    {
        cancons.clear();
        if (discTriat >= 0 && discTriat < (int) discs.size())
        {
            const auto& d = discs[(size_t) discTriat];
            std::vector<const Fitxa*> v;
            for (auto& f : bib.cancons) if (f.meta.grup == d.grup && f.meta.disc == d.disc) v.push_back (&f);
            std::stable_sort (v.begin(), v.end(), [] (const Fitxa* a, const Fitxa* b) { return a->meta.pista < b->meta.pista; });
            for (auto* f : v) cancons.push_back (f->fitxer);
        }
        llistaCancons.updateContent();
        const auto it = std::find (cancons.begin(), cancons.end(), cancoTriada);
        if (it != cancons.end()) llistaCancons.selectRow ((int) (it - cancons.begin()), false, true);
        else if (! cancons.empty()) llistaCancons.selectRow (0);
        else { cancoTriada.clear(); fitxa.actualitza(); }
        llistaCancons.repaint();
    }

    // ---- 1.58: discs agrupats per grup ----
    struct FilaDisc { int disc = -1; std::string grup; int discs = 0, cancons = 0, revisades = 0; };
    std::vector<FilaDisc> filesDiscs;
    std::set<std::string> desplegats;   // 1.136: d'entrada tots tancats, només els noms dels grups

    void omplFilesDiscs()
    {
        filesDiscs.clear();
        std::vector<std::string> grups;
        for (auto& d : discs) if (std::find (grups.begin(), grups.end(), d.grup) == grups.end()) grups.push_back (d.grup);
        std::sort (grups.begin(), grups.end(), [] (const std::string& a, const std::string& b) { return S (a).compareNatural (S (b)) < 0; });
        for (auto& gr : grups)
        {
            FilaDisc cap;
            cap.grup = gr;
            for (auto& d : discs) if (d.grup == gr) { ++cap.discs; cap.cancons += d.cancons; cap.revisades += d.revisades; }
            filesDiscs.push_back (cap);
            if (desplegats.count (gr) == 0) continue;
            for (size_t i = 0; i < discs.size(); ++i)
                if (discs[i].grup == gr) { FilaDisc f; f.disc = (int) i; f.grup = gr; filesDiscs.push_back (f); }
        }
        llistaDiscs.updateContent();
        llistaDiscs.repaint();
    }

    // tria el disc «i» de «discs» (si el grup està plegat, el desplega)
    void triaDisc (int i, bool avisa = true)
    {
        if (i < 0 || i >= (int) discs.size()) { llistaDiscs.deselectAllRows(); return; }
        if (desplegats.insert (discs[(size_t) i].grup).second) omplFilesDiscs();
        for (size_t r = 0; r < filesDiscs.size(); ++r)
            if (filesDiscs[r].disc == i)
            {
                llistaDiscs.selectRow ((int) r, false, true);
                if (! avisa) discTriat = i;
                return;
            }
    }

    void pintaDisc (int r, juce::Graphics& g, int w, int h, bool sel)
    {
        if (r < 0 || r >= (int) filesDiscs.size()) return;
        const auto& fd = filesDiscs[(size_t) r];
        if (fd.disc < 0)
        {
            // capçalera del grup
            g.setColour (juce::Colour (0xff222228));
            g.fillRect (0, 0, w, h);
            g.setColour (tema::linia.withAlpha (0.6f));
            g.drawHorizontalLine (h - 1, 0.0f, (float) w);
            dibuix::pintaIcona (g, desplegats.count (fd.grup) == 0 ? dibuix::Icona::Fletxa : dibuix::Icona::FletxaAvall,
                                juce::Rectangle<float> (8.0f, (float) h / 2.0f - 6.0f, 12.0f, 12.0f), tema::textMig);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText (S (fd.grup), 26, 0, w - 110, h, juce::Justification::centredLeft, true);
            g.setFont (dibuix::lletra (11.5f));
            g.setColour (tema::suau);
            g.drawText (juce::String (fd.discs) + (fd.discs == 1 ? " disc" : " discs"), w - 84, 0, 74, h, juce::Justification::centredRight);
            return;
        }
        pintaFons (g, w, h, sel);
        const auto& d = discs[(size_t) fd.disc];
        g.setFont (dibuix::lletra (12.5f));
        g.setColour (sel ? tema::text : tema::textMig);
        g.drawText (S (d.disc), 28, 0, w - 104, h, juce::Justification::centredLeft, true);
        g.setColour (d.revisades == d.cancons ? juce::Colour (0xff63d66e) : tema::suau);
        g.setFont (dibuix::lletra (12.0f));
        g.drawText (juce::String (d.revisades) + "/" + juce::String (d.cancons), w - 76, 0, 66, h, juce::Justification::centredRight);
    }

    void menuDisc (const FilaDisc& fd)
    {
        juce::PopupMenu m;
        if (fd.disc < 0)
        {
            m.addSectionHeader (S (fd.grup));
            m.addItem (1, "Canvia el nom del grup..."_ca);
            m.addItem (5, "Torna a analitzar tots els seus discs"_ca);   // 1.69
            m.addItem (7, "Torna a analitzar tots els seus discs, també les revisades"_ca);   // 1.92
            m.addSeparator();
            m.addItem (6, "Treu el grup de la biblioteca..."_ca);
        }
        else
        {
            const auto d = discs[(size_t) fd.disc];
            m.addSectionHeader (S (d.disc));
            m.addItem (2, "Canvia el nom del disc..."_ca);
            juce::PopupMenu grups;
            int k = 0;
            std::vector<std::string> noms;
            for (auto& x : filesDiscs) if (x.disc < 0 && x.grup != d.grup) { noms.push_back (x.grup); grups.addItem (100 + k++, S (x.grup)); }
            grups.addSeparator();
            grups.addItem (3, "Un grup nou..."_ca);
            m.addSubMenu ("Mou-lo a un altre grup"_ca, grups);
            // 1.61: internet
            m.addSeparator();
            bool cercat = false;
            std::vector<std::string> trobats, teDisc;
            for (auto& f : bib.cancons)
                if (f.meta.grup == d.grup && f.meta.disc == d.disc)
                {
                    cercat = cercat || f.cercadaInternet;
                    if (trobats.empty()) trobats = f.generesInternet;
                    if (trobats.empty() && ! f.estilSuggerit.empty()) trobats = { f.estilSuggerit };   // cercat amb la 1.61
                    if (teDisc.empty()) teDisc = f.estils;
                }
            m.addItem (4, cercat ? "Torna a buscar l'estil i les etiquetes a internet"_ca : "Busca l'estil i les etiquetes a internet"_ca);
            if (! trobats.empty())
            {
                juce::PopupMenu es;
                for (size_t k = 0; k < trobats.size(); ++k)
                {
                    // si ja tens un estil amb aquest nom (sense majúscules), es fa servir el teu
                    auto nom = trobats[k];
                    for (auto& e : bib.estils) if (juce::String (S (e)).equalsIgnoreCase (S (nom))) nom = e;
                    const bool te = std::find (teDisc.begin(), teDisc.end(), nom) != teDisc.end();
                    es.addItem (300 + (int) k, S (nom), ! te, te);
                }
                m.addSubMenu ("Posa-hi un estil trobat a internet"_ca, es);
            }
            else if (cercat) m.addItem (0, "Internet no n'ha trobat l'estil"_ca, false);
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, d, noms, trobats, sp = juce::Component::SafePointer<Contingut> (this)] (int r)
            {
                if (sp == nullptr || r <= 0) return;
                if (r == 4) { buscaInternet (d.grup, d.disc, true); return; }
                if (r >= 300 && r - 300 < (int) trobats.size())
                {
                    auto nom = trobats[(size_t) r - 300];
                    for (auto& e : bib.estils) if (juce::String (S (e)).equalsIgnoreCase (S (nom))) nom = e;
                    aplicaEstilSuggerit (d.grup, d.disc, nom);
                    return;
                }
                if (r == 2) demanaNom ("Nom del disc"_ca, "El nom nou del disc «"_ca + S (d.disc) + "».", S (d.disc),
                                       [this, d] (const std::string& t) { return mibase::cancons::reanomenaDisc (bib, d.grup, d.disc, d.grup, t); }, d.grup, true);
                else if (r == 3) demanaNom ("Grup nou"_ca, "A quin grup va el disc «"_ca + S (d.disc) + "»?", {},
                                            [this, d] (const std::string& t) { return mibase::cancons::reanomenaDisc (bib, d.grup, d.disc, t, d.disc); }, d.disc, false);
                else if (r >= 100 && r - 100 < (int) noms.size())
                {
                    const auto g2 = noms[(size_t) r - 100];
                    mibase::cancons::reanomenaDisc (bib, d.grup, d.disc, g2, d.disc);
                    acabaReanomenar (g2, d.disc);
                }
            });
            return;
        }
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, fd, sp = juce::Component::SafePointer<Contingut> (this)] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            if (r == 5) { reanalitzaGrup (fd.grup); return; }
            if (r == 7) { reanalitzaGrup (fd.grup, true); return; }   // 1.92
            if (r == 6) { treuGrup (fd.grup); return; }
            if (r != 1) return;
            demanaNom ("Nom del grup"_ca, "El nom nou del grup. Si ja hi ha un grup amb aquest nom, s'ajunten."_ca, S (fd.grup),
                       [this, fd] (const std::string& t) { return mibase::cancons::reanomenaGrup (bib, fd.grup, t); }, {}, false);
        });
    }

    // «fes» aplica el canvi; «altre»: el disc (si el nom és del grup) o el grup (si el nom és del disc), per tornar-lo a triar
    void demanaNom (const juce::String& titol, const juce::String& text, const juce::String& actual,
                    std::function<int (const std::string&)> fes, const std::string& altre, bool esDisc)
    {
        dialeg = std::make_unique<DialegText> (titol, text, "D'acord"_ca,
            [] (const juce::String& t) -> juce::String { return t.trim().isEmpty() ? "Escriu un nom."_ca : juce::String(); },
            [this, fes, altre, esDisc] (const juce::String& t)
            {
                const auto nou = U (t.trim());
                const int n = fes (nou);
                if (n > 0) acabaReanomenar (esDisc ? altre : nou, esDisc ? nou : altre);
            }, actual);
        DialegText::mostra (*this, dialeg);
    }

    void acabaReanomenar (const std::string& grup, const std::string& disc)
    {
        desa();
        omplDiscs();
        for (size_t i = 0; i < discs.size(); ++i)
            if (discs[i].grup == grup && (disc.empty() || discs[i].disc == disc)) { triaDisc ((int) i); break; }
        missatge = "Nom canviat"_ca;
        fitxa.actualitza();
        repaint();
    }

    juce::String estatCanco (const Fitxa& f, juce::Colour& c) const
    {
        if (analitzador.enCurs() == f.fitxer)
        {
            c = tema::accent;
            return (analitzador.separant() ? "Separant "_ca : "Analitzant "_ca) + juce::String (juce::roundToInt (analitzador.progres() * 100)) + " %";
        }
        if (! f.analitzada && ! f.error.empty()) { c = tema::errorText; return "Error"; }
        if (! f.analitzada) { c = tema::suau; return "Pendent"; }
        if (f.revisada) { c = juce::Colour (0xff63d66e); return "Revisada"; }
        c = tema::guitarra;
        return "Per revisar";
    }

    void pintaCanco (int r, juce::Graphics& g, int w, int h, bool sel)
    {
        if (r < 0 || r >= (int) cancons.size()) return;
        const auto* f = bib.busca (cancons[(size_t) r]);
        if (f == nullptr) return;
        pintaFons (g, w, h, sel);
        g.setFont (dibuix::lletra (12.0f));
        g.setColour (tema::suau);
        g.drawText (f->meta.pista > 0 ? juce::String (f->meta.pista).paddedLeft ('0', 2) : juce::String ("-"), 10, 0, 24, h, juce::Justification::centredLeft);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (13.0f, f->referencia));
        g.drawText (S (f->meta.titol), 38, 3, w - 150, 18, juce::Justification::centredLeft, true);
        juce::Colour c;
        const auto estat = estatCanco (*f, c);
        g.setFont (dibuix::lletra (11.5f));
        g.setColour (c);
        g.drawText (estat, w - 110, 3, 100, 18, juce::Justification::centredRight);
        if (f->analitzada)
        {
            g.setColour (tema::textMig);
            juce::String linia = textBpm (f->bpm) + " bpm \xc2\xb7 "_ca + S (f->nomTonalitat()) + " \xc2\xb7 seguretat "_ca + juce::String (juce::roundToInt (f->seguretat() * 100)) + " %";
            if (f->referencia) linia += " \xc2\xb7 referència"_ca;
            if (! f->bateria.empty()) linia += f->bateriaDeSeparada ? " \xc2\xb7 bateria (separada)"_ca : " \xc2\xb7 bateria"_ca;   // 1.105
            g.drawText (linia, 38, 20, w - 48, 16, juce::Justification::centredLeft, true);
        }
    }

    void timerCallback() override
    {
        if (sonantSeccio >= 0 && sonantFins != 0 && juce::Time::getMillisecondCounter() > sonantFins)
        {
            sonantSeccio = -1;
            fitxa.repaint();
        }
        // mentre analitza, es repinta l'estat i la llista (el percentatge)
        const int pend = analitzador.pendents();
        if (const bool v = actual == Pestanya::Lector && pend > 1; v != btAturaAnalisi.isVisible()) { btAturaAnalisi.setVisible (v); repaint (zonaEstat); }   // 1.106
        if (pend > 0 || pendentsAbans > 0)
        {
            repaint (zonaEstat);
            llistaCancons.repaint();
        }
        pendentsAbans = pend;
    }

    void analitzada (const std::string& fitxer, const Resultat& r)
    {
        auto* f = bib.busca (fitxer);
        if (f == nullptr || ! f->origen.empty()) return;   // s'ha tret el disc mentrestant (o és importada: no es toca)
        mibase::cancons::aplicaAnalisi (*f, r.analisi);
        if (r.separada) { mibase::cancons::aplicaBaix (*f, r.baix); mibase::cancons::aplicaVeu (*f, r.veu); }
        if (r.separada) mibase::cancons::aplicaAcomp (*f, r.acomp);   // 1.92: amb les parts de la fitxa (també les corregides)
        if (r.separada) mibase::cancons::aplicaPresencia (*f, r.presencia);   // 1.97
        if (! r.bateria.empty()) mibase::cancons::aplicaBateria (*f, r.bateria);   // 1.52: també sense separar (xarxa)
        if (! r.refet) f->bateriaDeSeparada = r.bateriaDeSeparada;   // 1.105
        if (r.dispositiu.isNotEmpty())
        {
            darrerDispositiu = r.dispositiu + " \xc2\xb7 "_ca + juce::String (r.segons, 1).replaceCharacter ('.', ',') + " s";
            missatge = "Separat amb: "_ca + darrerDispositiu;
        }
        if (r.avisSeparacio.isNotEmpty()) missatge = "«"_ca + S (f->meta.titol) + "»: "_ca + r.avisSeparacio;
        const juce::File fl (S (fitxer));
        if (r.separada) refesAcomp (*f);   // 1.135: els ritmes clars (amb les dades que s'acaben de desar)
        f->analitzadaEl = juce::Time::currentTimeMillis();   // 1.101: per saber quina és la més nova si s'ajunten dues biblioteques
        f->mida = fl.getSize();
        f->data = fl.getLastModificationTime().toMilliseconds();
        // 1.104: el que fa l'acompanyament també proposa etiquetes (riff, powerchords, arpegis, pads, lead)
        auto proposades = r.etiquetesAmbient;
        if (r.separada)
            for (auto& e : mibase::lector::etiquetesAltres (f->presencia))
                if (std::find (proposades.begin(), proposades.end(), e) == proposades.end()) proposades.push_back (e);
        // les etiquetes que proposa el Lector no s'hi posen soles: es mostren al menú «Afegeix»
        if (! proposades.empty())   // 1.63: amb les equivalències d'en Roger («agressiva = canyera»)
        {
            const auto taula = mibase::internet::taula (fitxerTaulaInternet().loadFileAsString().toStdString());
            const auto abans = f->etiquetesEscoltades;
            f->etiquetesEscoltades.clear();
            for (auto& e : proposades)
            {
                auto x = mibase::cancons::netejaEtiqueta (e);
                for (auto& [de, a] : taula) if (de == x) { x = a; break; }
                if (std::find (f->etiquetesEscoltades.begin(), f->etiquetesEscoltades.end(), x) == f->etiquetesEscoltades.end()) f->etiquetesEscoltades.push_back (x);
            }
            // 1.65: es posen soles a la cançó; les que ja havia proposat abans no (si les has tret, no tornen)
            for (auto& x : f->etiquetesEscoltades)
                if (std::find (abans.begin(), abans.end(), x) == abans.end() && std::find (f->etiquetes.begin(), f->etiquetes.end(), x) == f->etiquetes.end())
                    f->etiquetes.push_back (x);
        }
        desa();
        omplDiscs();
        if (fitxer == cancoTriada) fitxa.actualitza();
        repaint();
        quadraTempo (fitxer);   // 1.106.4: si el tempo corregit a mà no és el dels compassos, els compassos el segueixen
    }

    /** 1.106.4: el tempo que fan de debò els compassos (la mediana de les seves durades). */
    static double tempoDeLaGraella (const mibase::cancons::Fitxa& f)
    {
        std::vector<double> d;
        for (size_t k = 0; k + 1 < f.compassos.size(); ++k) if (f.compassos[k + 1] > f.compassos[k]) d.push_back (f.compassos[k + 1] - f.compassos[k]);
        if (d.size() < 4) return 0.0;
        std::nth_element (d.begin(), d.begin() + (long) (d.size() / 2), d.end());
        return 60.0 * std::clamp (f.tempsPerCompas, 2, 4) / d[d.size() / 2];
    }
    /** 1.106.4: si el tempo de la fitxa (el que has escrit tu) és el doble, la meitat, 3/2 o 2/3 del que fan els compassos,
        es refan els temps perquè els compassos el segueixin. Torna la proporció aplicada (0: cap). */
    static double proporcioTempo (double bo, double graella)
    {
        if (bo <= 0.0 || graella <= 0.0) return 0.0;
        for (double x : { 2.0, 0.5, 1.5, 2.0 / 3.0 }) if (std::abs (bo / graella / x - 1.0) < 0.035) return x;
        return 0.0;
    }
    bool quadraTempo (const std::string& fitxer)
    {
        auto* f = bib.busca (fitxer);
        if (f == nullptr || ! f->origen.empty() || ! f->analitzada || ! f->bpmCorregit) return false;
        const double x = proporcioTempo (f->bpm, tempoDeLaGraella (*f));
        if (x == 0.0) return false;
        const double nou = f->factorTemps * x;
        if (nou < 0.24 || nou > 4.1) return false;
        const double bpm = f->bpm;
        f->factorTemps = nou;
        if (f->bpmGraella > 0.0) f->bpmGraella = bpm;
        if (! f->compasCorregit)   // el compàs es torna a mirar amb els temps nous
            if (auto d = llegeixDadesDe (f->fitxer))
            {
                mibase::tap::posaTemps (*d, f->tempsTap);   // 1.145
                    mibase::lector::canviaTempo (*d, f->factorTemps);
                f->compas = mibase::lector::detectaMetrica (*d).nom;
            }
        desa();
        if (! refaCompassos (fitxer)) return false;
        if (auto* g = bib.busca (fitxer)) g->bpm = bpm;   // el que has escrit tu
        desa();
        missatge = "Els compassos s'han refet al tempo que hi havies posat ("_ca + textBpm (bpm) + " bpm)";
        if (fitxer == cancoTriada) fitxa.actualitza();
        repaint();
        return true;
    }

    void triaDisc()
    {
        auto inici = juce::File (S (darreraCarpeta()));
        if (! inici.isDirectory()) inici = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
        tria = std::make_unique<juce::FileChooser> ("Tria la carpeta d'un disc o d'un grup (Grup > Disc)"_ca, inici);
        tria->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                           [this, sp = juce::Component::SafePointer<Contingut> (this)] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto d = fc.getResult();
            if (d.isDirectory()) preparaDisc (d);
        });
    }

    std::string darreraCarpeta() const
    {
        const auto f = carpetaSongCreator().getChildFile ("darrera-carpeta.txt");
        return f.existsAsFile() ? U (f.loadFileAsString().trim()) : std::string();
    }

    // 1.46: la carpeta d'on penja un disc: la de la cançó, o la de sobre si és «CD1», «Disc 2», «Disco 1»...
    static juce::File carpetaDelDisc (const juce::File& f)
    {
        auto c = f.getParentDirectory();
        const auto n = c.getFileName().trim().toLowerCase();
        for (const char* pre : { "cd", "disc", "disco", "disk", "disque" })
        {
            const juce::String p (pre);
            if (n.startsWith (p) && n.substring (p.length()).trim().removeCharacters ("-_.#").containsOnly ("0123456789") && n.length() > p.length())
                return c.getParentDirectory();
        }
        return c;
    }

    void preparaDisc (const juce::File& d)
    {
        carpetaSongCreator().createDirectory();
        carpetaSongCreator().getChildFile ("darrera-carpeta.txt").replaceWithText (d.getParentDirectory().getFullPathName());
        // 1.46: les cançons de la carpeta i de totes les de dins: si és la carpeta d'un grup, se'n treuen tots els discs
        // (un per carpeta; les «CD1», «CD2»... són del mateix disc)
        auto fitxers = d.findChildFiles (juce::File::findFiles, true, extensionsAudio);
        if (fitxers.isEmpty())
        {
            missatge = "Aquesta carpeta no té cap mp3 (ni wav, flac, ogg o aiff)"_ca;
            repaint();
            return;
        }
        std::map<juce::String, std::vector<juce::File>> perDisc;
        for (auto& f : fitxers) perDisc[carpetaDelDisc (f).getFullPathName()].push_back (f);
        if (perDisc.size() > 40 || fitxers.size() > 800)
        {
            missatge = "Hi ha massa discs en aquesta carpeta ("_ca + juce::String ((int) perDisc.size()) + "): tria la carpeta d'un grup o d'un disc"_ca;
            repaint();
            return;
        }
        const bool variosDiscs = perDisc.size() > 1;
        std::vector<PanellAfegeixDisc::Candidata> cands;
        std::set<std::string> nomsDisc;
        for (auto& [carpeta, llista] : perDisc)
        {
            std::vector<PanellAfegeixDisc::Candidata> grup;
            for (auto& f : llista)
            {
                PanellAfegeixDisc::Candidata c;
                c.fitxer = U (f.getFullPathName());
                mibase::cancons::Metadades id3;
                if (f.hasFileExtension ("mp3"))
                {
                    juce::FileInputStream in (f);
                    if (in.openedOk())
                    {
                        juce::MemoryBlock cap;
                        in.readIntoMemoryBlock (cap, 10);
                        const auto* bb = (const unsigned char*) cap.getData();
                        if (cap.getSize() == 10 && bb[0] == 'I' && bb[1] == 'D' && bb[2] == '3')
                        {
                            const size_t mida = ((size_t) (bb[6] & 0x7F) << 21) | ((size_t) (bb[7] & 0x7F) << 14) | ((size_t) (bb[8] & 0x7F) << 7) | (size_t) (bb[9] & 0x7F);
                            in.setPosition (0);
                            juce::MemoryBlock tot;
                            in.readIntoMemoryBlock (tot, (int) std::min<size_t> (mida + 10, 8u * 1024u * 1024u));
                            id3 = mibase::cancons::llegeixId3 ((const unsigned char*) tot.getData(), tot.getSize());
                        }
                    }
                }
                auto delCami = mibase::cancons::deCami (c.fitxer);
                if (f.getParentDirectory() != juce::File (carpeta))   // dins d'un «CD1»: el disc és la carpeta de sobre
                {
                    delCami.disc = U (juce::File (carpeta).getFileName());
                    delCami.grup = U (juce::File (carpeta).getParentDirectory().getFileName());
                }
                c.meta = mibase::cancons::combina (id3, delCami);
                c.jaHiEs = bib.busca (c.fitxer) != nullptr;
                grup.push_back (c);
            }
            // tot el disc amb el mateix grup i disc (el de la majoria), perquè no se'n faci un per cançó
            auto mesFreq = [&] (auto camp)
            {
                std::map<std::string, int> n;
                for (auto& c : grup) ++n[camp (c.meta)];
                std::string millor;
                int m = -1;
                for (auto& [k, v] : n) if (! k.empty() && v > m) { m = v; millor = k; }
                return millor;
            };
            const juce::File cd (carpeta);
            auto nomGrup = mesFreq ([] (const mibase::cancons::Metadades& m) { return m.grup; });
            auto nomDisc = mesFreq ([] (const mibase::cancons::Metadades& m) { return m.disc; });
            if (nomGrup.empty()) nomGrup = U (variosDiscs ? d.getFileName() : cd.getParentDirectory().getFileName());
            // si l'etiqueta del disc es repeteix entre carpetes (mp3 mal etiquetats), es fa servir el nom de la carpeta
            if (nomDisc.empty() || (variosDiscs && nomsDisc.count (nomGrup + "|" + nomDisc))) nomDisc = U (cd.getFileName());
            nomsDisc.insert (nomGrup + "|" + nomDisc);
            for (auto& c : grup) { c.meta.grup = nomGrup; c.meta.disc = nomDisc; }
            // per CD (la subcarpeta) i, dins de cada CD, per número de pista
            std::stable_sort (grup.begin(), grup.end(), [] (auto& x, auto& y)
            {
                const auto cx = juce::File (S (x.fitxer)).getParentDirectory().getFullPathName(), cy = juce::File (S (y.fitxer)).getParentDirectory().getFullPathName();
                return cx != cy ? cx < cy : x.meta.pista < y.meta.pista;
            });
            cands.insert (cands.end(), grup.begin(), grup.end());
        }

        std::vector<std::string> triats;
        if (auto it = bib.estilsDeGrup.find (cands.front().meta.grup); it != bib.estilsDeGrup.end()) triats = it->second;
        auto sp = juce::Component::SafePointer<Contingut> (this);
        afegir = std::make_unique<PanellAfegeixDisc> (cands, bib.estils, triats,
            [sp, cands] (std::vector<std::string> fitxers, std::vector<std::string> estils, std::vector<std::string> etiq)
            {
                if (sp != nullptr) sp->afegeixDisc (cands, fitxers, estils, etiq);
            },
            [sp] { if (sp != nullptr) juce::MessageManager::callAsync ([sp] { if (sp != nullptr) { sp->afegir.reset(); sp->repaint(); } }); },
            [sp] (std::function<void (const std::string&)> fet) { if (sp != nullptr) sp->demanaEstilNou (std::move (fet)); });
        addAndMakeVisible (*afegir);
        afegir->setBounds (getLocalBounds());
        afegir->grabKeyboardFocus();
    }

    void afegeixDisc (const std::vector<PanellAfegeixDisc::Candidata>& cands, const std::vector<std::string>& fitxers,
                      const std::vector<std::string>& estils, const std::vector<std::string>& etiq)
    {
        int afegides = 0;
        for (auto& c : cands)
        {
            if (std::find (fitxers.begin(), fitxers.end(), c.fitxer) == fitxers.end() || bib.busca (c.fitxer) != nullptr) continue;
            Fitxa f;
            f.fitxer = c.fitxer;
            f.meta = c.meta;
            f.estils = estils;
            f.etiquetes = etiq;
            bib.cancons.push_back (std::move (f));
            cuaAnalisi (c.fitxer);
            ++afegides;
        }
        for (auto& c : cands) bib.estilsDeGrup[c.meta.grup] = estils;
        desa();
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<Contingut> (this)] { if (sp != nullptr) { sp->afegir.reset(); sp->repaint(); } });
        omplDiscs();
        // es tria el disc nou
        for (size_t i = 0; i < discs.size(); ++i)
            if (! cands.empty() && discs[i].grup == cands.front().meta.grup && discs[i].disc == cands.front().meta.disc) { triaDisc ((int) i); break; }
        missatge = juce::String (afegides) + (afegides == 1 ? " cançó afegida"_ca : " cançons afegides"_ca) + ": s'analitzen en segon pla";
        repaint();
        if (! cands.empty() && afegides > 0) buscaInternet (cands.front().meta.grup, cands.front().meta.disc, false);
    }

    /** 1.99: les dades desades d'una cançó, amb el compàs de la fitxa (no es desa amb les dades). */
    std::optional<mibase::lector::DadesCanco> dadesAmbCompas (const mibase::cancons::Fitxa& f)
    {
        auto d = llegeixDadesDe (f.fitxer);
        if (d) mibase::tap::posaTemps (*d, f.tempsTap);   // 1.145
        if (d) mibase::lector::canviaTempo (*d, f.factorTemps);   // 1.102
        if (d) mibase::lector::posaMetrica (*d, f.compas);
        return d;
    }

    static std::vector<mibase::lector::AjustU> ajustosDe (const mibase::cancons::Fitxa& f)
    {
        std::vector<mibase::lector::AjustU> v;
        for (auto& [t, d] : f.ajustosU) v.push_back ({ t, d });
        for (auto& [t, cap] : f.ancoresU) { mibase::lector::AjustU a; a.segons = t; a.cap = cap; v.push_back (a); }   // 1.88
        for (double t : f.tallsU) { mibase::lector::AjustU a; a.segons = a.tall = t; v.push_back (a); }   // 1.146
        return v;
    }

    /** 1.66/1.67: torna a fer els compassos amb el que es va sentir (instantani). false si la cançó no en té les dades. */
    /** 1.92: l'acompanyament per part, tornat a agrupar amb les parts d'ara de la fitxa (instantani, amb les dades desades). */
    void refesAcomp (mibase::cancons::Fitxa& f)
    {
        auto dades = dadesAmbCompas (f);
        if (! dades || dades->acompAtac.empty()) return;
        auto rc = mibase::lector::reconstrueix (*dades, f.desplacamentCompas, ajustosDe (f));
        if (! rc.analisi.correcte) return;
        mibase::cancons::aplicaAcomp (f, rc.acomp);
        mibase::cancons::aplicaClars (f, *dades, rc);   // 1.135
        mibase::cancons::aplicaSols (f, *dades, rc);    // 1.147
        mibase::cancons::aplicaGuitarra (f, *dades, rc);   // 1.148
    }

    /** 1.135: els ritmes de les cançons que ja hi eren es tornen a mirar un sol cop, amb les dades desades (sense separar
        res): només es queden els que fa clarament un sol instrument. En segon pla; es desa al final. */
    void revisaRitmes()
    {
        auto feina = std::make_shared<std::vector<mibase::cancons::Fitxa>>();
        for (auto& f : bib.cancons)
            if (f.analitzada && f.origen.empty() && f.versioClars < mibase::lector::versioRitmesClars)
            {
                mibase::cancons::Fitxa x;   // només el que cal per refer els compassos
                x.fitxer = f.fitxer; x.seccions = f.seccions; x.compas = f.compas; x.factorTemps = f.factorTemps; x.tempsTap = f.tempsTap;
                x.desplacamentCompas = f.desplacamentCompas; x.ajustosU = f.ajustosU; x.ancoresU = f.ancoresU; x.tallsU = f.tallsU;
                feina->push_back (std::move (x));
            }
        if (feina->empty()) return;
        std::thread ([feina, atura = aturaInternet, sp = juce::Component::SafePointer<Contingut> (this)]
        {
            for (size_t i = 0; i < feina->size() && ! atura->load(); ++i)
            {
                auto& x = (*feina)[i];
                x.versioClars = mibase::lector::versioRitmesClars;   // si no té dades, tampoc no cal tornar-hi (en analitzar-la es mira)
                if (auto d = llegeixDadesDe (x.fitxer))
                {
                    mibase::tap::posaTemps (*d, x.tempsTap);   // 1.145
                    mibase::lector::canviaTempo (*d, x.factorTemps);
                    mibase::lector::posaMetrica (*d, x.compas);
                    const auto rc = mibase::lector::reconstrueix (*d, x.desplacamentCompas, ajustosDe (x));
                    if (rc.analisi.correcte) mibase::cancons::aplicaClars (x, *d, rc);
                }
                if (i % 5 == 0)
                    juce::MessageManager::callAsync ([sp, i, n = feina->size()]
                    {
                        if (sp == nullptr) return;
                        sp->missatge = "Revisant els ritmes apresos: "_ca + juce::String ((int) i + 1) + " de " + juce::String ((int) n);
                        sp->repaint();
                    });
            }
            if (atura->load()) return;
            juce::MessageManager::callAsync ([sp, feina]
            {
                if (sp == nullptr) return;
                int cancons = 0;
                for (auto& x : *feina)
                    if (auto* f = sp->bib.busca (x.fitxer); f != nullptr && f->versioClars < mibase::lector::versioRitmesClars)
                    {
                        f->clars = x.clars;
                        f->clarsPiano = x.clarsPiano;   // 1.147
                        f->versioClars = x.versioClars;
                        if (! f->clars.empty()) ++cancons;
                    }
                sp->desa();   // també torna a fer els patrons apresos
                sp->missatge = "Ritmes revisats: "_ca + juce::String (cancons) + " de " + juce::String ((int) feina->size())
                             + " cançons en tenen algun de clar (un sol instrument). Els altres patrons apresos s'han tret"_ca;
                sp->repaint();
            });
        }).detach();
    }

    /** 1.139: per què no s'aprenen els ritmes: mira totes les cançons amb les dades desades (sense separar res ni canviar cap
        fitxa), en segon pla, i en deixa el resum al porta-retalls i a Documents\\Mibase\\InformeRitmes.txt. */
    void informeRitmes()
    {
        auto feina = std::make_shared<std::vector<mibase::cancons::Fitxa>>();
        for (auto& f : bib.cancons)
            if (f.analitzada && f.origen.empty())
            {
                mibase::cancons::Fitxa x;
                x.fitxer = f.fitxer; x.meta.titol = f.meta.titol; x.seccions = f.seccions; x.compas = f.compas; x.factorTemps = f.factorTemps; x.tempsTap = f.tempsTap;
                x.desplacamentCompas = f.desplacamentCompas; x.ajustosU = f.ajustosU; x.ancoresU = f.ancoresU; x.tallsU = f.tallsU;
                feina->push_back (std::move (x));
            }
        if (feina->empty()) { missatge = "Encara no hi ha cap cançó analitzada"_ca; repaint(); return; }
        informeEnMarxa = true;
        missatge = "Informe dels ritmes: comença..."_ca;
        repaint();
        std::thread ([feina, atura = aturaInternet, sp = juce::Component::SafePointer<Contingut> (this)]
        {
            mibase::lector::InformeRitmes inf;
            for (size_t i = 0; i < feina->size() && ! atura->load(); ++i)
            {
                const auto& x = (*feina)[i];
                auto d = llegeixDadesDe (x.fitxer);
                if (! d) inf.senseDades();
                else
                {
                    mibase::tap::posaTemps (*d, x.tempsTap);   // 1.145
                    mibase::lector::canviaTempo (*d, x.factorTemps);
                    mibase::lector::posaMetrica (*d, x.compas);
                    const auto rc = mibase::lector::reconstrueix (*d, x.desplacamentCompas, ajustosDe (x));
                    mibase::lector::Seccions sc;
                    for (auto& t : x.seccions) sc.push_back ({ t.nom, { t.compasIni, t.compasFi } });
                    if (rc.analisi.correcte) inf.afegeix (x.meta.titol, *d, rc, sc); else inf.senseDades();
                }
                if (i % 5 == 0)
                    juce::MessageManager::callAsync ([sp, i, n = feina->size()]
                    {
                        if (sp == nullptr) return;
                        sp->missatge = "Informe dels ritmes: "_ca + juce::String ((int) i + 1) + " de " + juce::String ((int) n);
                        sp->repaint();
                    });
            }
            if (atura->load()) return;
            const auto text = juce::String::fromUTF8 (inf.text().c_str());
            juce::MessageManager::callAsync ([sp, text]
            {
                if (sp == nullptr) return;
                sp->informeEnMarxa = false;
                kits::carpeta().getParentDirectory().getChildFile ("InformeRitmes.txt").replaceWithText (text);
                juce::SystemClipboard::copyTextToClipboard (text);
                sp->missatge = "Informe dels ritmes copiat: enganxa'l a Claude (Ctrl+V)"_ca;
                sp->repaint();
            });
        }).detach();
    }

    bool refaCompassos (const std::string& fitxer)
    {
        auto* f = bib.busca (fitxer);
        if (f == nullptr) return false;
        auto dades = dadesAmbCompas (*f);
        if (! dades) return false;
        auto rc = mibase::lector::reconstrueix (*dades, f->desplacamentCompas, ajustosDe (*f));
        if (! rc.analisi.correcte) return false;
        Resultat r;
        r.analisi = std::move (rc.analisi);
        r.bateria = std::move (rc.bateria);
        r.baix = std::move (rc.baix);
        r.veu = std::move (rc.veu);
        r.acomp = std::move (rc.acomp);   // 1.92
        r.presencia = std::move (rc.presencia);   // 1.97
        r.separada = dades->separada;
        r.graellaDeBateria = dades->graellaDeBateria;
        r.refet = true;   // 1.105
        analitzador.posaDesplacament (fitxer, f->desplacamentCompas, ajustosDe (*f), mibase::cancons::compasForcat (*f), f->factorTemps, f->tempsTap);
        analitzada (fitxer, r);
        return true;
    }

    /** 1.106.5: esborra tot el que se sap d'una cançó (anàlisi, bateria, baix, acords, parts, tempo, compàs, banderetes i
        les dades desades) i la torna a analitzar de zero. Es queden el títol, els estils i les etiquetes. */
    void preguntaEsborraAnalisi (const std::string& fitxer)
    {
        const auto* f = bib.busca (fitxer);
        if (f == nullptr) return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Comença de zero"_ca,
            "S'esborrarà tot el que se sap de «"_ca + S (f->meta.titol) + "»: l'anàlisi, la bateria, el baix, els acords, les parts, "
            "el tempo, el compàs, les banderetes i les correccions que hi hagis fet. Es queden el títol, els estils i les etiquetes. "
            "Després es torna a analitzar."_ca,
            "Esborra-ho"_ca, "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([this, fitxer, sp = juce::Component::SafePointer<Contingut> (this)] (int res)
            {
                if (sp == nullptr || res != 1) return;
                auto* g = bib.busca (fitxer);
                if (g == nullptr) return;
                mibase::cancons::Fitxa n;
                n.fitxer = g->fitxer; n.mida = g->mida; n.data = g->data; n.meta = g->meta;
                n.estils = g->estils; n.etiquetes = g->etiquetes; n.etiquetesSuggerides = g->etiquetesSuggerides;
                n.estilSuggerit = g->estilSuggerit; n.cercadaInternet = g->cercadaInternet; n.generesInternet = g->generesInternet;
                n.referencia = g->referencia;
                *g = std::move (n);
                fitxerDades (fitxer).deleteFile();
                analitzador.treu (fitxer);
                desa();
                cuaAnalisi (fitxer);
                refresca();
                missatge = "S'ha esborrat l'anàlisi i es torna a analitzar de zero"_ca;
                repaint();
            }));
    }

    /** 1.107: treu una cançó de la biblioteca (i les seves dades). El fitxer de música no es toca. */
    void preguntaTreuCanco (const std::string& fitxer)
    {
        const auto* f = bib.busca (fitxer);
        if (f == nullptr) return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Treu la cançó"_ca,
            "Es treurà «"_ca + S (f->meta.titol) + "» de la biblioteca, amb tot el que se'n sap (anàlisi, correccions, estils i etiquetes). "
            "El fitxer de música no s'esborra: si la tornes a afegir (amb el seu disc), s'analitzarà de nou."_ca,
            "Treu-la"_ca, "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([this, fitxer, sp = juce::Component::SafePointer<Contingut> (this)] (int res)
            {
                if (sp == nullptr || res != 1) return;
                analitzador.treu (fitxer);
                fitxerDades (fitxer).deleteFile();
                bib.cancons.erase (std::remove_if (bib.cancons.begin(), bib.cancons.end(), [&] (const mibase::cancons::Fitxa& x) { return x.fitxer == fitxer; }),
                                   bib.cancons.end());
                if (cancoTriada == fitxer) cancoTriada.clear();
                desa();
                refresca();
                missatge = "S'ha tret la cançó de la biblioteca"_ca;
                repaint();
            }));
    }

    /** 1.106: atura l'anàlisi: buida la cua. Les cançons que es tornaven a analitzar es queden amb l'anàlisi d'abans (les
        dades no es van esborrar); les que no s'havien analitzat mai, s'analitzaran la propera vegada que s'obri Mibase. */
    void aturaAnalisi()
    {
        const auto tretes = analitzador.buidaCua();
        int abans = 0, noves = 0;
        for (auto& c : tretes)
            if (auto* f = bib.busca (c))
            {
                if (! f->analitzada && f->durada > 0.0 && ! f->seccions.empty()) { f->analitzada = true; ++abans; }
                else if (! f->analitzada) ++noves;
            }
        desa();
        refresca();
        btAturaAnalisi.setVisible (false);
        missatge = "Anàlisi aturada: s'han tret "_ca + juce::String ((int) tretes.size()) + " cançons de la cua (la que s'està analitzant ara s'acaba)."
                 + (abans > 0 ? " "_ca + juce::String (abans) + " es queden amb l'anàlisi d'abans."_ca : juce::String())
                 + (noves > 0 ? " "_ca + juce::String (noves) + " no s'havien analitzat mai: s'analitzaran quan tornis a obrir Mibase."_ca : juce::String());
        repaint();
    }

    /** 1.62: a la cua d'anàlisi, amb el primer temps que hagi mogut en Roger. */
    void cuaAnalisi (const std::string& fitxer)
    {
        if (const auto* f = bib.busca (fitxer)) analitzador.posaDesplacament (fitxer, f->desplacamentCompas, ajustosDe (*f), mibase::cancons::compasForcat (*f), f->factorTemps, f->tempsTap);
        analitzador.afegeix (fitxer);
    }

    // ---- 1.61: busca a internet l'estil del disc i les etiquetes de cada cançó (només suggeriments) -------------------
    void buscaInternet (const std::string& grup, const std::string& disc, bool avisa)
    {
        std::vector<CancoACercar> v;
        for (auto& f : bib.cancons)
            if (f.meta.grup == grup && f.meta.disc == disc && f.origen.empty() && ! f.meta.titol.empty()) v.push_back ({ f.fitxer, f.meta.titol });
        if (v.empty() || grup.empty()) return;
        const auto clau = fitxerClauLastfm().loadFileAsString().trim().toStdString();
        const auto taula = fitxerTaulaInternet().loadFileAsString().toStdString();
        ++cerquesInternet;
        if (avisa) { missatge = "Buscant «"_ca + S (disc) + "» a internet (uns "_ca + juce::String ((int) v.size() * 2 + 2) + " segons)..."; repaint(); }
        auto atura = aturaInternet;
        juce::Thread::launch ([grup, disc, v, clau, taula, atura, avisa, sp = juce::Component::SafePointer<Contingut> (this)]
        {
            auto r = std::make_shared<ResultatInternet> (cercaDisc (grup, disc, v, clau, taula, *atura));
            if (*atura) return;
            juce::MessageManager::callAsync ([sp, r, grup, disc, avisa]
            {
                if (sp == nullptr) return;
                sp->acabaInternet (*r, grup, disc, avisa);
            });
        });
    }

    void acabaInternet (const ResultatInternet& r, const std::string& grup, const std::string& disc, bool avisa)
    {
        cerquesInternet = juce::jmax (0, cerquesInternet - 1);
        if (! r.connexio)
        {
            if (avisa) { missatge = "No s'ha pogut connectar a internet (MusicBrainz). Torna-ho a provar més tard des del menú del disc (clic dret)."_ca; repaint(); }
            return;
        }
        const auto estil = mibase::internet::estilSuggerit (r.generes, bib.estils);
        int ambEtiquetes = 0;
        for (auto& f : bib.cancons)
        {
            if (f.meta.grup != grup || f.meta.disc != disc || ! f.origen.empty()) continue;
            f.cercadaInternet = true;
            f.estilSuggerit = estil;
            f.generesInternet.clear();   // 1.62: tots els estils trobats (els 6 més votats), per triar-ne
            for (auto& g : r.generes) if (f.generesInternet.size() < 6) { auto x = g; if (! x.empty()) x[0] = (char) std::toupper ((unsigned char) x[0]); f.generesInternet.push_back (x); }
            for (auto& [fitxer, e] : r.etiquetes)
                if (fitxer == f.fitxer) { f.etiquetesSuggerides = e; if (! e.empty()) ++ambEtiquetes; }
        }
        desa();
        if (! cancoTriada.empty()) fitxa.actualitza();
        juce::String t = "Internet («"_ca + S (disc) + "»): ";
        juce::StringArray gs;
        for (size_t k = 0; k < r.generes.size() && k < 6; ++k) gs.add (S (r.generes[k]));
        t << (gs.isEmpty() ? "no s'hi ha trobat l'estil"_ca : "estils trobats: "_ca + gs.joinIntoString (", "));
        t << "; " << ambEtiquetes << (ambEtiquetes == 1 ? " cançó amb etiquetes suggerides"_ca : " cançons amb etiquetes suggerides"_ca);
        t << ". Res no es posa sol: tria'ls al menú del disc (clic dret) i al botó «Afegeix» de les etiquetes."_ca;
        missatge = t;
        repaint();
    }

    void aplicaEstilSuggerit (const std::string& grup, const std::string& disc, const std::string& estil)
    {
        if (estil.empty()) return;
        if (std::find (bib.estils.begin(), bib.estils.end(), estil) == bib.estils.end()) bib.estils.push_back (estil);
        std::vector<std::string> estilsGrup;
        for (auto& f : bib.cancons)
            if (f.meta.grup == grup && f.meta.disc == disc && std::find (f.estils.begin(), f.estils.end(), estil) == f.estils.end())
            { f.estils.push_back (estil); estilsGrup = f.estils; }
        if (! estilsGrup.empty()) bib.estilsDeGrup[grup] = estilsGrup;
        desa();
        refresca();
        missatge = "Estil «"_ca + S (estil) + "» posat a tot el disc"_ca;
        repaint();
    }

    // 1.69: tot un grup
    void reanalitzaDisc (bool ambRevisades)   // 1.92
    {
        int n = 0, rev = 0;
        for (auto& c : cancons)
            if (auto* f = bib.busca (c); f != nullptr && f->origen.empty())
            {
                if (f->revisada && f->analitzada && ! ambRevisades) { ++rev; continue; }   // 1.84
                f->analitzada = false; f->error.clear(); cuaAnalisi (f->fitxer); ++n;
            }
        missatge = "Es tornen a analitzar "_ca + juce::String (n) + " cançons"_ca
                 + (rev > 0 ? " (les "_ca + juce::String (rev) + " revisades es queden com estan)"_ca : juce::String())
                 + (ambRevisades ? " (el que has revisat es manté)"_ca : juce::String());
        fitxa.actualitza();
        llistaCancons.repaint();
        repaint();
    }

    void reanalitzaGrup (const std::string& grup, bool ambRevisades = false)
    {
        int n = 0;
        for (auto& f : bib.cancons)
            if (f.meta.grup == grup && f.origen.empty() && (ambRevisades || ! (f.revisada && f.analitzada))) { f.analitzada = false; f.error.clear(); cuaAnalisi (f.fitxer); ++n; }   // 1.84: les revisades, no
        desa();
        missatge = "Es tornen a analitzar "_ca + juce::String (n) + " cançons de "_ca + S (grup);
        fitxa.actualitza();
        llistaCancons.repaint();
        llistaDiscs.repaint();
        repaint();
    }

    void treuGrup (const std::string& grup)
    {
        int discsGrup = 0, nCancons = 0;
        std::set<std::string> ds;
        for (auto& f : bib.cancons) if (f.meta.grup == grup) { ds.insert (f.meta.disc); ++nCancons; }
        discsGrup = (int) ds.size();
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Treure el grup"_ca,
            "Vols treure "_ca + S (grup) + " de la biblioteca ("_ca + juce::String (discsGrup) + (discsGrup == 1 ? " disc, "_ca : " discs, "_ca)
            + juce::String (nCancons) + " cançons)?\n\nEs perden les fitxes i les revisions d'aquests discs (els mp3 no es toquen)."_ca,
            "Treu-lo"_ca, "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Contingut> (this), grup] (int r)
            {
                if (sp == nullptr || r != 1) return;
                auto& v = sp->bib.cancons;
                for (auto& f : v) if (f.meta.grup == grup) sp->analitzador.treu (f.fitxer);
                v.erase (std::remove_if (v.begin(), v.end(), [&] (const Fitxa& f) { return f.meta.grup == grup; }), v.end());
                sp->desa();
                sp->discTriat = juce::jmin (sp->discTriat, (int) sp->bib.discs().size() - 1);
                sp->omplDiscs();
                if (sp->discTriat >= 0) sp->triaDisc (sp->discTriat);
                sp->missatge = "Grup tret: "_ca + S (grup);
                sp->repaint();
            }));
    }

    void treuDisc()
    {
        if (discTriat < 0 || discTriat >= (int) discs.size()) return;
        const auto d = discs[(size_t) discTriat];
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Treure el disc"_ca,
            "Vols treure «"_ca + S (d.disc) + "» de "_ca + S (d.grup) + " de la biblioteca?\n\nEs perden les fitxes i les revisions d'aquest disc "
            "(els mp3 no es toquen)."_ca, "Treu-lo"_ca, "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Contingut> (this), d] (int r)
            {
                if (sp == nullptr || r != 1) return;
                auto& v = sp->bib.cancons;
                for (auto& f : v) if (f.meta.grup == d.grup && f.meta.disc == d.disc) sp->analitzador.treu (f.fitxer);
                v.erase (std::remove_if (v.begin(), v.end(), [&] (const Fitxa& f) { return f.meta.grup == d.grup && f.meta.disc == d.disc; }), v.end());
                sp->desa();
                sp->discTriat = juce::jmin (sp->discTriat, (int) sp->bib.discs().size() - 1);
                sp->omplDiscs();
                if (sp->discTriat >= 0) sp->triaDisc (sp->discTriat);
                sp->missatge = "Disc tret: "_ca + S (d.disc);
                sp->repaint();
            }));
    }

    void copiaResultat()
    {
        if (cancons.empty()) return;
        juce::String t;
        if (darrerDispositiu.isNotEmpty()) t << "(Separació d'instruments: "_ca << darrerDispositiu << " per cançó)\n\n"_ca;
        for (auto& c : cancons)
            if (const auto* f = bib.busca (c)) t += S (mibase::cancons::resum (*f)) + "\n\n";
        juce::SystemClipboard::copyTextToClipboard (t.trimEnd());
        missatge = "Copiat el resultat de "_ca + juce::String ((int) cancons.size()) + " cançons: enganxa'l on vulguis (Ctrl+V)"_ca;
        repaint();
    }

    // ---- Separació d'instruments (1.34) --------------------------------------------------------------------------------
    struct OientBaixada : public juce::URL::DownloadTaskListener
    {
        juce::Component::SafePointer<Contingut> qui;
        void progress (juce::URL::DownloadTask*, juce::int64 baixat, juce::int64 total) override
        {
            const int pc = total > 0 ? (int) (100 * baixat / total) : (int) (baixat / 1740000);
            juce::MessageManager::callAsync ([q = qui, pc] { if (q != nullptr && pc != q->percentBaixada) { q->percentBaixada = pc; q->actualitzaSeparador(); } });
        }
        void finished (juce::URL::DownloadTask* t, bool ok) override
        {
            const bool bo = ok && ! t->hadError();
            juce::MessageManager::callAsync ([q = qui, bo] { if (q != nullptr) q->baixadaAcabada (bo); });
        }
    };

    void actualitzaSeparador()
    {
        btSeparador.setClickingTogglesState (false);
        roformerActiu = descarregues::usaRoformer();   // 1.147
        if (! fitxerSeparador().existsAsFile())
        {
            btSeparador.setButtonText ("Separador d'instruments: no hi és"_ca);
            btSeparador.setToggleState (false, juce::dontSendNotification);
            btSeparador.setTooltip ("Falta MibaseSeparador al costat de Mibase: torna a baixar el programa sencer."_ca);
        }
        else if (baixada != nullptr)
        {
            btSeparador.setButtonText ("Baixant el model: "_ca + juce::String (juce::jlimit (0, 99, percentBaixada)) + " %");
            btSeparador.setToggleState (false, juce::dontSendNotification);
        }
        else if (! algunModel())
        {
            btSeparador.setButtonText (potOnnx ? "Instal·la la separació d'instruments (174 MB)"_ca : "Instal·la la separació d'instruments (55 MB)"_ca);
            btSeparador.setToggleState (false, juce::dontSendNotification);
            btSeparador.setTooltip ("Baixa el model Demucs (55 MB, llicència MIT). Amb la separació, el Lector separa bateria, baix, veu i "
                                    "guitarra de cada cançó i en treu la bateria en MIDI. Va més lent (un o diversos minuts per cançó)."_ca);
        }
        else
        {
            btSeparador.setButtonText (roformerActiu.load() ? "Separa els instruments (6: BS-RoFormer)"_ca
                                     : potOnnx && ! modelOnnxInstallat() ? "Separa els instruments (sense la targeta gràfica)"_ca
                                                                         : "Separa els instruments"_ca);
            btSeparador.setToggleState (separacioActiva.load(), juce::dontSendNotification);
            btSeparador.setTooltip ("Encès: cada cançó es separa en instruments i se'n treu la bateria en MIDI (més lent). "
                                    "Apagat: només acords, tempo i estructura (ràpid)."_ca);
        }
        btSeparador.repaint();
    }

    void clicSeparador()
    {
        if (! fitxerSeparador().existsAsFile() || baixada != nullptr) return;
        if (algunModel())
        {
            // 1.97: un menú: encendre o apagar, el mapa sencer i (1.37) el model per a la targeta gràfica
            juce::PopupMenu m;
            m.addItem (1, separacioActiva ? "Apaga la separació"_ca : "Encén la separació"_ca);
            m.addItem (3, "Mapa sencer: separa tota la cançó (més lent, però se sap qui toca a cada compàs)"_ca, true, mapaSencer.load());
            m.addSectionHeader ("Els cops de la bateria (per provar quina va millor)"_ca);   // 1.105
            m.addItem (4, "De la cançó sencera (com fins ara)"_ca, true, ! bateriaSeparada.load());
            m.addItem (5, "De la bateria separada (cal el mapa sencer)"_ca, true, bateriaSeparada.load());
            // 1.147: amb quin programa se separa, i les anàlisis de cada un
            if (descarregues::programaRoformer().existsAsFile())
            {
                m.addSectionHeader ("El separador"_ca);
                const bool hiEs = descarregues::roformerInstallat();
                m.addItem (6, hiEs ? "BS-RoFormer: 6 instruments (la guitarra i el piano a part)"_ca
                                   : "Baixa el BS-RoFormer: 6 instruments, amb la targeta gràfica (350 MB)"_ca, true, hiEs && ! descarregues::triatDemucs());
                if (hiEs) m.addItem (7, "Demucs (com fins a la 1.146)"_ca, modelInstallat() || modelOnnxInstallat(), descarregues::triatDemucs());
                const int falten = roformerActiu ? faltenRoformer() : 0;
                if (falten > 0) m.addItem (8, "Torna a analitzar amb el BS-RoFormer les que falten ("_ca + juce::String (falten) + ")");
                if (const int n = guardades (mibase::lector::SepDemucs); n > 0)
                    m.addItem (9, "Torna a posar les anàlisis del Demucs ("_ca + juce::String (n) + ", sense tornar a analitzar)"_ca);
                if (const int n = guardades (mibase::lector::SepRoformer); n > 0)
                    m.addItem (10, "Torna a posar les anàlisis del BS-RoFormer ("_ca + juce::String (n) + ", sense tornar a analitzar)"_ca);
                m.addSeparator();
            }
            if (potOnnx && modelInstallat() && ! modelOnnxInstallat())
                m.addItem (2, "Baixa el model per a la targeta gràfica (174 MB, molt més ràpid)"_ca);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btSeparador), [sp = juce::Component::SafePointer<Contingut> (this)] (int r)
            {
                if (sp == nullptr) return;
                if (r == 1) sp->commutaSeparacio();
                else if (r == 2) sp->comencaBaixada();
                else if (r == 3) sp->commutaMapaSencer();
                else if (r == 4 || r == 5) sp->triaBateriaSeparada (r == 5);
                else if (r == 6 && ! descarregues::roformerInstallat()) sp->comencaBaixada (true);
                else if (r == 6 || r == 7) sp->triaRoformer (r == 6);
                else if (r == 8) sp->analitzaFalten();
                else if (r == 9 || r == 10) sp->posaAnalisis (r == 9 ? mibase::lector::SepDemucs : mibase::lector::SepRoformer);
            });
            return;
        }
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Separació d'instruments"_ca,
            (potOnnx ? "Es baixarà el model Demucs v4 per a la targeta gràfica (174 MB) de huggingface.co.\n\n"_ca
                     : "Es baixarà el model Demucs v4 de 6 instruments (55 MB) de huggingface.co.\n\n"_ca) +
            "Després, cada cançó que analitzi el Lector se separarà en bateria, baix, veu i la resta, "
            "i se'n traurà la bateria i el baix en MIDI. Va en segon pla i amb prioritat baixa. Amb una targeta gràfica "
            "(NVIDIA, AMD...) va molt més de pressa; sense, pot trigar uns minuts per cançó. Es pot apagar quan vulguis.\n\n"
            "Els pesos de Demucs són de Meta: per a ús personal, sense vendre res."_ca,
            "Baixa'l"_ca, "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Contingut> (this)] (int r)
            {
                if (sp != nullptr && r == 1) sp->comencaBaixada();
            }));
    }

    // ---- 1.147: BS-RoFormer o Demucs -----------------------------------------------------------------------------------
    /** Analitzada amb el Demucs o (1.148) amb la 1.147, que encara no escoltava els cops de la guitarra. */
    static bool faltaRoformer (const mibase::cancons::Fitxa& f) { return f.separador.empty() || f.versioGuitarra == 0; }
    int faltenRoformer() const
    {
        int n = 0;
        for (auto& f : bib.cancons) n += f.origen.empty() && f.analitzada && faltaRoformer (f);
        return n;
    }
    /** De quantes cançons hi ha guardades les dades fetes amb aquest separador (i ara en tenen unes de l'altre). */
    int guardades (int separador) const
    {
        std::set<juce::String> hiSon;
        for (auto& x : fitxerDadesDe ("x", separador).getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.mbd")) hiSon.insert (x.getFileName());
        int n = 0;
        if (! hiSon.empty())
            for (auto& f : bib.cancons)
                n += f.origen.empty() && f.analitzada && f.separador.empty() == (separador == mibase::lector::SepRoformer) && hiSon.count (fitxerDades (f.fitxer).getFileName()) > 0;
        return n;
    }

    void triaRoformer (bool si)
    {
        descarregues::triaSeparador (si);
        actualitzaSeparador();
        missatge = si ? "Separador: BS-RoFormer. Les cançons que analitzis a partir d'ara se separaran en 6 instruments"_ca
                      : "Separador: Demucs, com fins ara (les anàlisis que ja hi ha no canvien)"_ca;
        repaint();
        if (si && faltenRoformer() > 0) preguntaFalten();
    }

    void preguntaFalten()
    {
        // una còpia de la biblioteca d'abans, un sol cop
        if (const auto c = fitxerBiblioteca().getSiblingFile ("biblioteca (abans del BS-RoFormer).json"); ! c.existsAsFile()) fitxerBiblioteca().copyFileTo (c);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "BS-RoFormer"_ca,
            "Cançons per tornar a analitzar: "_ca + juce::String (faltenRoformer()) + ". Cal fer-ho perquè n'aprengui la guitarra (també els rasgueigs i els arpegis) i el piano.\n\n"
            "Et recomano començar per un disc que coneguis bé («Torna a analitzar el disc») i, si t'agrada, fer la resta des del menú del separador.\n\n"
            "El que has corregit a mà es manté, i les anàlisis del Demucs es guarden: hi pots tornar des del mateix menú."_ca,
            "Analitza-les totes ara"_ca, "Començo per un disc"_ca, this,
            juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Contingut> (this)] (int r) { if (sp != nullptr && r == 1) sp->analitzaFalten(); }));
    }

    void analitzaFalten()
    {
        int n = 0;
        for (auto& f : bib.cancons) if (f.origen.empty() && f.analitzada && faltaRoformer (f)) { cuaAnalisi (f.fitxer); ++n; }
        missatge = "Cançons que es tornen a analitzar amb el BS-RoFormer: "_ca + juce::String (n) + ". Pots aturar-ho i continuar un altre dia"_ca;
        repaint();
    }

    /** Torna a posar les anàlisis fetes amb un separador (les dades guardades), sense tornar a analitzar res. Les que hi ha
        ara es guarden, així que es pot anar d'unes a les altres. Les correccions a mà es mantenen. */
    void posaAnalisis (int separador)
    {
        if (analitzador.pendents() > 0) { missatge = "Espera que acabi d'analitzar (o atura-ho) abans de canviar les anàlisis"_ca; repaint(); return; }
        auto llista = std::make_shared<std::vector<std::string>>();
        for (auto& f : bib.cancons)
            if (f.origen.empty() && f.analitzada && f.separador.empty() == (separador == mibase::lector::SepRoformer) && fitxerDadesDe (f.fitxer, separador).existsAsFile())
                llista->push_back (f.fitxer);
        if (llista->empty() || senseDesar) return;
        descarregues::triaSeparador (separador == mibase::lector::SepRoformer);
        actualitzaSeparador();
        senseDesar = true;
        posaSeguent (llista, 0, separador, 0);
    }
    void posaSeguent (std::shared_ptr<std::vector<std::string>> llista, size_t i, int separador, int fetes)
    {
        const juce::String nom = separador == mibase::lector::SepRoformer ? "BS-RoFormer" : "Demucs";
        if (i >= llista->size())
        {
            senseDesar = false;
            desa();
            refresca();
            missatge = "Tornen a manar les anàlisis del "_ca + nom + ": "_ca + juce::String (fetes) + " cançons"_ca;
            repaint();
            return;
        }
        const auto& canco = (*llista)[i];
        const auto ara = fitxerDades (canco), altra = fitxerDadesDe (canco, separador),
                   desti = fitxerDadesDe (canco, separador == mibase::lector::SepRoformer ? mibase::lector::SepDemucs : mibase::lector::SepRoformer);
        desti.getParentDirectory().createDirectory();
        // primer es guarda la d'ara; si no es pot, aquesta cançó no es toca
        if (ara.copyFileTo (desti) && altra.copyFileTo (ara))
        {
            if (refaCompassos (canco)) ++fetes;
            else desti.copyFileTo (ara);
        }
        missatge = "Canviant les anàlisis: "_ca + juce::String ((int) i + 1) + " de " + juce::String ((int) llista->size());
        repaint();
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<Contingut> (this), llista, i, separador, fetes]
        {
            if (sp != nullptr) sp->posaSeguent (llista, i + 1, separador, fetes);
        });
    }

    void triaBateriaSeparada (bool sep)   // 1.105
    {
        bateriaSeparada = sep;
        carpetaSongCreator().createDirectory();
        carpetaSongCreator().getChildFile ("bateria.txt").replaceWithText (sep ? "1" : "0");
        missatge = sep ? (mapaSencer ? "Bateria: les cançons que analitzis a partir d'ara treuran els cops de la bateria separada. Torna a analitzar les que vulguis comparar."_ca
                                     : "Bateria separada: cal el mapa sencer (menú del separador); mentrestant es fa servir la cançó sencera"_ca)
                       : "Bateria: les cançons que analitzis a partir d'ara treuran els cops de la cançó sencera (com fins ara)"_ca;
        repaint();
    }

    void commutaMapaSencer()   // 1.97
    {
        mapaSencer = ! mapaSencer.load();
        carpetaSongCreator().createDirectory();
        carpetaSongCreator().getChildFile ("mapa.txt").replaceWithText (mapaSencer ? "1" : "0");
        missatge = mapaSencer ? "Mapa sencer: les cançons que s'analitzin se separaran senceres (més lent)"_ca
                              : "Mapa parcial: només se separa la primera vegada de cada part (més ràpid)"_ca;
        repaint();
    }

    void commutaSeparacio()
    {
        separacioActiva = ! separacioActiva.load();
        carpetaSongCreator().createDirectory();
        carpetaSongCreator().getChildFile ("separa.txt").replaceWithText (separacioActiva ? "1" : "0");
        actualitzaSeparador();
        missatge = separacioActiva ? "Separació d'instruments encesa (les cançons noves en trauran la bateria i el baix)"_ca
                                   : "Separació d'instruments apagada (anàlisi ràpida)"_ca;
        if (separacioActiva) ofereixSeparar();
        repaint();
    }

    void comencaBaixada (bool roformer = false)
    {
        const auto desti = roformer ? descarregues::modelRoformer() : potOnnx ? fitxerModelOnnx() : fitxerModel();   // 1.147
        baixantA = desti;
        desti.getParentDirectory().createDirectory();
        const juce::File part (desti.getFullPathName() + ".part");
        part.deleteFile();
        oient = std::make_unique<OientBaixada>();
        oient->qui = this;
        percentBaixada = 0;
        baixada = juce::URL (roformer ? descarregues::urlRoformer : potOnnx ? urlModelOnnx : urlModel).downloadToFile (part, juce::URL::DownloadTaskOptions().withListener (oient.get()));
        if (baixada == nullptr) missatge = "No s'ha pogut començar a baixar el model (hi ha connexió?)"_ca;
        actualitzaSeparador();
        repaint();
    }

    void baixadaAcabada (bool bo)
    {
        baixada.reset();
        const auto desti = baixantA;
        const juce::File part (desti.getFullPathName() + ".part");
        const bool roformer = desti == descarregues::modelRoformer();   // 1.147
        if (! bo || part.getSize() < (roformer ? descarregues::midaMinimaRoformer : desti.getFileName() == nomModelOnnx ? 150000000 : 50000000))
        {
            part.deleteFile();
            missatge = "No s'ha pogut baixar el model. Mira la connexió i torna-ho a provar."_ca;
        }
        else
        {
            desti.deleteFile();
            part.moveFileTo (desti);
            separacioActiva = true;
            carpetaSongCreator().getChildFile ("separa.txt").replaceWithText ("1");
            missatge = "Separació d'instruments instal·lada"_ca;
            if (roformer) triaRoformer (true); else ofereixSeparar();
        }
        actualitzaSeparador();
        repaint();
    }

    /** Les cançons ja analitzades sense bateria: es poden tornar a analitzar amb la separació. */
    void ofereixSeparar()
    {
        int n = 0;
        for (auto& f : bib.cancons) if (f.analitzada && f.bateria.empty()) ++n;
        if (n == 0) return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Separació d'instruments"_ca,
            "Hi ha " + juce::String (n) + (n == 1 ? " cançó analitzada"_ca : " cançons analitzades"_ca) + " sense la bateria. "
            "Les vols tornar a analitzar ara amb la separació? (Les correccions de tempo, tonalitat i parts es mantenen.)"_ca,
            "Sí, totes"_ca, "Ara no"_ca, this,
            juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Contingut> (this)] (int r)
            {
                if (sp == nullptr || r != 1) return;
                for (auto& f : sp->bib.cancons) if (f.analitzada && f.bateria.empty() && f.origen.empty()) sp->cuaAnalisi (f.fitxer);
                sp->repaint();
            }));
    }

    // ---- Estils -------------------------------------------------------------------------------------------------------
    void pintaEstil (int r, juce::Graphics& g, int w, int h, bool sel)
    {
        if (r < 0 || r >= (int) bib.estils.size()) return;
        pintaFons (g, w, h, sel);
        const auto n = bib.comptaEstils()[bib.estils[(size_t) r]];
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (13.5f, true));
        g.drawText (S (bib.estils[(size_t) r]), 12, 0, w - 100, h, juce::Justification::centredLeft, true);
        g.setColour (n > 0 ? tema::textMig : tema::suau);
        g.setFont (dibuix::lletra (12.0f));
        g.drawText (juce::String (n) + (n == 1 ? " cançó"_ca : " cançons"_ca), w - 100, 0, 90, h, juce::Justification::centredRight);
    }

    void pintaFitxaEstil (juce::Graphics& g)
    {
        auto r = zonaEstil;
        g.setColour (tema::lateral);
        g.fillRect (r);
        g.setColour (tema::linia);
        g.drawRect (r);
        r = r.reduced (18, 14);
        if (estilTriat < 0 || estilTriat >= (int) bib.estils.size())
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (13.0f));
            g.drawFittedText ("Tria un estil per veure què se'n sap. Cada estil s'omple amb les cançons que hi assignes al Lector: "
                              "com més discs llegeixis i revisis, millor el coneixerà el Song Creator."_ca, r, juce::Justification::centred, 4);
            return;
        }
        const auto& nom = bib.estils[(size_t) estilTriat];
        const auto e = mibase::cancons::estadistiques (bib, nom);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (18.0f, true));
        g.drawText (S (nom), r.removeFromTop (26), juce::Justification::centredLeft);
        g.setColour (tema::textMig);
        g.setFont (dibuix::lletra (12.5f));
        g.drawText (juce::String (e.cancons) + " cançons \xc2\xb7 "_ca + juce::String (e.analitzades) + " analitzades \xc2\xb7 "_ca + juce::String (e.revisades)
                        + " revisades \xc2\xb7 "_ca + juce::String (e.referencies) + " de referència"_ca,
                    r.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (12.0f));
        g.drawText (e.analitzades == 0 ? "Encara no hi ha cap cançó analitzada d'aquest estil."_ca
                                       : "Marca el que t'agrada (\xe2\x9c\x93) i el que no (\xc3\x97): el Creator ho tindrà en compte. El número de la dreta és el pes (quantes cançons, les revisades i de referència compten més)."_ca,
                    r.removeFromTop (20), juce::Justification::centredLeft, true);
    }

    // Les files de la fitxa d'estil: títols («ESTROFA · PROGRESSIONS») i elements
    struct FilaEstil { bool titol = false; juce::String text; mibase::cancons::ElementEstil el; };
    std::vector<FilaEstil> filesEstil;

    void omplFitxaEstil()
    {
        filesEstil.clear();
        if (estilTriat >= 0 && estilTriat < (int) bib.estils.size())
        {
            std::string grupAnterior = "-";
            for (auto& el : mibase::cancons::elementsEstil (bib, bib.estils[(size_t) estilTriat]))
            {
                const auto grup = el.part + "|" + el.categoria;
                if (grup != grupAnterior)
                {
                    FilaEstil t;
                    t.titol = true;
                    static const std::map<std::string, const char*> plurals = { { "Tempo", "Tempo" }, { "Tonalitat", "Tonalitats" }, { "Estructura", "Estructures" },
                        { "Llargada", "Llargada (compassos)" }, { "Progressi\xC3\xB3", "Progressions" }, { "Bateria", "Bateria" }, { "Baix", "Baix" }, { "Veu", "Veu" } };
                    const auto it = plurals.find (el.categoria);
                    const auto cat = juce::String::fromUTF8 (it != plurals.end() ? it->second : el.categoria.c_str());
                    t.text = (el.part.empty() ? cat : S (el.part) + " \xc2\xb7 "_ca + cat).toUpperCase();
                    filesEstil.push_back (t);
                    grupAnterior = grup;
                }
                FilaEstil f;
                f.el = el;
                f.text = S (el.text);
                filesEstil.push_back (f);
            }
        }
        llistaFitxaEstil.updateContent();
        llistaFitxaEstil.repaint();
        llistaFitxaEstil.setVisible (actual == Pestanya::Estils && ! filesEstil.empty());
    }

    void pintaFilaEstil (int r, juce::Graphics& g, int w, int h)
    {
        if (r < 0 || r >= (int) filesEstil.size()) return;
        const auto& f = filesEstil[(size_t) r];
        if (f.titol)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText (f.text, 16, 4, w - 32, h - 4, juce::Justification::bottomLeft, true);
            return;
        }
        const int pref = f.el.preferencia;
        int x = 16;
        if (f.el.marcable)
        {
            // dues caselles: m'agrada (marca) i no (creu), dibuixades a mà
            const juce::Rectangle<float> si ((float) x, (h - 16) * 0.5f, 16.0f, 16.0f), no ((float) x + 22, (h - 16) * 0.5f, 16.0f, 16.0f);
            g.setColour (pref > 0 ? tema::sinte : tema::linia2);
            if (pref > 0) g.fillRoundedRectangle (si, 3.0f); else g.drawRoundedRectangle (si, 3.0f, 1.0f);
            juce::Path v;
            v.startNewSubPath (si.getX() + 3.5f, si.getCentreY()); v.lineTo (si.getX() + 7.0f, si.getBottom() - 4.0f); v.lineTo (si.getRight() - 3.0f, si.getY() + 4.0f);
            g.setColour (pref > 0 ? tema::fons : tema::suau);
            g.strokePath (v, juce::PathStrokeType (1.6f));
            g.setColour (pref < 0 ? tema::error : tema::linia2);
            if (pref < 0) g.fillRoundedRectangle (no, 3.0f); else g.drawRoundedRectangle (no, 3.0f, 1.0f);
            juce::Path c;
            c.startNewSubPath (no.getX() + 4.5f, no.getY() + 4.5f); c.lineTo (no.getRight() - 4.5f, no.getBottom() - 4.5f);
            c.startNewSubPath (no.getRight() - 4.5f, no.getY() + 4.5f); c.lineTo (no.getX() + 4.5f, no.getBottom() - 4.5f);
            g.setColour (pref < 0 ? tema::fons : tema::suau);
            g.strokePath (c, juce::PathStrokeType (1.6f));
        }
        x += 50;
        const bool mono = f.el.categoria == "Bateria" || f.el.categoria == "Baix";
        g.setFont (mono ? juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain)) : dibuix::lletra (13.0f));
        g.setColour (pref < 0 ? tema::suau.withAlpha (0.6f) : (pref > 0 ? tema::text : tema::textMig));
        g.drawText (f.text, x, 0, w - x - 70, h, juce::Justification::centredLeft, true);
        if (pref < 0) { g.setColour (tema::suau.withAlpha (0.5f)); g.drawHorizontalLine (h / 2, (float) x, (float) juce::jmin (w - 70, x + (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), f.text))); }
        if (f.el.pes > 0.0)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.0f));
            const double p = f.el.pes;
            g.drawText (juce::String (p, std::abs (p - std::floor (p)) < 1e-9 ? 0 : 1).replaceCharacter ('.', ','), w - 66, 0, 50, h, juce::Justification::centredRight);
        }
    }

    void clicFilaEstil (int r, int x)
    {
        if (r < 0 || r >= (int) filesEstil.size() || estilTriat < 0 || estilTriat >= (int) bib.estils.size()) return;
        auto& f = filesEstil[(size_t) r];
        if (f.titol || ! f.el.marcable) return;
        int nou = f.el.preferencia;
        if (x >= 14 && x < 36) nou = nou > 0 ? 0 : 1;
        else if (x >= 36 && x < 58) nou = nou < 0 ? 0 : -1;
        else return;
        mibase::cancons::marcaPreferencia (bib, bib.estils[(size_t) estilTriat], f.el.clau, nou);
        f.el.preferencia = nou;
        desa();
        llistaFitxaEstil.repaintRow (r);
    }

    void demanaEstilNou (std::function<void (const std::string&)> fet)
    {
        dialeg = std::make_unique<DialegText> ("Estil nou"_ca, "Per exemple: Indie español, Pop-rock, Balada acústica..."_ca, "Crea'l"_ca,
            [this] (const juce::String& t) -> juce::String
            {
                const auto n = U (t.trim());
                if (n.empty()) return "Escriu un nom."_ca;
                if (std::find (bib.estils.begin(), bib.estils.end(), n) != bib.estils.end()) return "Ja hi ha un estil amb aquest nom."_ca;
                return {};
            },
            [this, fet] (const juce::String& t)
            {
                const auto n = U (t.trim());
                bib.estils.push_back (n);
                desa();
                llistaEstils.updateContent();
                if (fet) fet (n);
                missatge = "Estil nou: "_ca + S (n);
                repaint();
            });
        DialegText::mostra (*this, dialeg);
    }

    void reanomenaEstil()
    {
        if (estilTriat < 0 || estilTriat >= (int) bib.estils.size()) return;
        const auto vell = bib.estils[(size_t) estilTriat];
        dialeg = std::make_unique<DialegText> ("Canvia el nom de l'estil"_ca, "Es canvia a totes les cançons que el tenen."_ca, "Canvia'l"_ca,
            [this, vell] (const juce::String& t) -> juce::String
            {
                const auto n = U (t.trim());
                if (n.empty()) return "Escriu un nom."_ca;
                if (n != vell && std::find (bib.estils.begin(), bib.estils.end(), n) != bib.estils.end()) return "Ja hi ha un estil amb aquest nom."_ca;
                return {};
            },
            [this, vell] (const juce::String& t)
            {
                const auto n = U (t.trim());
                if (n == vell) return;
                mibase::cancons::reanomenaEstil (bib, vell, n);
                desa();
                omplFitxaEstil();
                llistaEstils.updateContent();
                missatge = "«"_ca + S (vell) + "» ara es diu «"_ca + S (n) + "»"_ca;
                repaint();
            }, S (vell));
        DialegText::mostra (*this, dialeg);
    }

    void esborraEstil()
    {
        if (estilTriat < 0 || estilTriat >= (int) bib.estils.size()) return;
        const auto nom = bib.estils[(size_t) estilTriat];
        if (bib.comptaEstils()[nom] > 0)
        {
            missatge = "Només es pot esborrar un estil sense cançons (treu-lo primer de les cançons o canvia-li el nom)"_ca;
            repaint();
            return;
        }
        bib.estils.erase (bib.estils.begin() + estilTriat);
        for (auto& [g, v] : bib.estilsDeGrup) v.erase (std::remove (v.begin(), v.end(), nom), v.end());
        estilTriat = -1;
        bib.preferencies.erase (nom);
        llistaEstils.deselectAllRows();
        omplFitxaEstil();
        desa();
        llistaEstils.updateContent();
        missatge = "Estil esborrat: "_ca + S (nom);
        repaint();
    }

    // ---- Crear -------------------------------------------------------------------------------------------------------
    void pintaCrear (juce::Graphics& g)
    {
        auto r = zonaCrear.withSizeKeepingCentre (juce::jmin (680, zonaCrear.getWidth()), juce::jmin (320, zonaCrear.getHeight()));
        g.setColour (tema::lateral);
        g.fillRoundedRectangle (r.toFloat(), 12.0f);
        r = r.reduced (28, 24);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (17.0f, true));
        g.drawText ("Crear una cançó"_ca, r.removeFromTop (28), juce::Justification::centredLeft);
        r.removeFromTop (8);
        int analitzades = 0, revisades = 0;
        for (auto& f : bib.cancons) { if (f.analitzada) ++analitzades; if (f.revisada) ++revisades; }
        g.setColour (tema::textMig);
        g.setFont (dibuix::lletra (13.5f));
        g.drawFittedText ("Aquí triaràs l'estil, les etiquetes (#canyera, #estadi...), l'ànim, el tempo i la tonalitat, i el Song Creator "
                          "et proposarà una cançó: estructura, acords, tempo i instruments, amb un cadenat per mantenir el que t'agradi "
                          "i un dau per tornar a sortejar la resta.\n\n"
                          "Primer cal omplir les fitxes: ves a la pestanya Lector, afegeix discs dels estils que t'agraden i revisa'n "
                          "les cançons. A la pestanya Estils veuràs com es va omplint cada estil.\n\n"_ca
                          + "Ara mateix: "_ca + juce::String ((int) bib.cancons.size()) + " cançons, "_ca + juce::String (analitzades) + " analitzades i "
                          + juce::String (revisades) + " revisades.",
                          r, juce::Justification::topLeft, 12);
    }

    Biblioteca bib;
    PanellCrear crear { bib };   // 1.47: la pestanya Crear
    Segmentat pestanyes { juce::StringArray { "Crear", "Estils", "Lector" } };
    Pestanya actual = Pestanya::Lector;
    juce::String missatge;
    // 1.49: l'«Escolta»
    std::string sonantFitxer;
    int sonantSeccio = -1, generacioEscolta = 0;
    juce::uint32 sonantFins = 0;   // 0 = encara s'està preparant
    juce::Rectangle<int> zonaEstat, zonaEstil, zonaCrear;
    bool copiaFeta = false;

    std::vector<Biblioteca::Disc> discs;
    std::vector<std::string> cancons;    // els fitxers del disc triat, en ordre de pista
    int discTriat = -1;
    std::string cancoTriada;
    ModelLlista modelDiscs, modelCancons, modelEstils;
    juce::ListBox llistaDiscs, llistaCancons, llistaEstils;
    PanellFitxa fitxa;
    juce::Viewport vistaFitxa;   // 1.97.1
    juce::Label buit;
    Boto btAfegeixDisc { "Afegeix discs...", dibuix::Icona::Carpeta, Boto::Estil::Primari };
    bool senseDesar = false;   // 1.147
    Boto btSeparador { "Separa els instruments", std::nullopt, Boto::Estil::Tecla };   // 1.34
    std::unique_ptr<juce::URL::DownloadTask> baixada;
    std::unique_ptr<OientBaixada> oient;
    std::unique_ptr<FinestraGuitarraSola> guitarraSola;   // 1.144
    int percentBaixada = -1;
    juce::String darrerDispositiu;   // 1.37: amb què s'ha separat l'última cançó i quant ha trigat
    juce::File baixantA;
    Boto btTreuDisc { "Treu-lo", std::nullopt, Boto::Estil::Secundari };
    Boto btCopia { "Copia el resultat del disc", std::nullopt, Boto::Estil::Secundari };
    Boto btReanalitzaDisc { "Torna a analitzar el disc", std::nullopt, Boto::Estil::Secundari };   // 1.36
    Boto btAturaAnalisi { "Atura l'anàlisi"_ca, std::nullopt, Boto::Estil::Secundari };   // 1.106
    Boto btBiblioteca { "Biblioteca", dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };          // 1.50
    bool copiaExternaFeta = false, informeEnMarxa = false;
    Boto btEstilNou { "Estil nou...", dibuix::Icona::Mes, Boto::Estil::Secundari };
    Boto btReanomena { "Canvia el nom...", std::nullopt, Boto::Estil::Secundari };
    Boto btEsborraEstil { "Esborra", std::nullopt, Boto::Estil::Secundari };
    int estilTriat = -1;
    ModelLlista modelFitxaEstil;   // 1.44
    juce::ListBox llistaFitxaEstil;
    int pendentsAbans = 0;
    std::unique_ptr<juce::FileChooser> tria;
    std::unique_ptr<PanellAfegeixDisc> afegir;
    std::unique_ptr<DialegText> dialeg;
    std::shared_ptr<std::atomic<bool>> aturaInternet = std::make_shared<std::atomic<bool>> (false);
    int cerquesInternet = 0;
    Analitzador analitzador;   // l'últim: s'atura abans que es destrueixi la resta
};

// =====================================================================================================================
FinestraSongCreator::FinestraSongCreator (Pestanya inicial, std::function<void()> enTancar,
                                          std::function<void (std::shared_ptr<const mibase::bateria::Mostra>)> escolta,
                                          std::function<juce::String (const mibase::creador::Proposta&)> passaAPistes,
                                          std::function<juce::String (const juce::File&)> guitarraAPista)
    : juce::DocumentWindow ("Song Creator", tema::fons, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
      tancar (std::move (enTancar))
{
    setUsingNativeTitleBar (true);
    contingut = new Contingut();
    contingut->escolta = std::move (escolta);
    contingut->posaPassaAPistes (std::move (passaAPistes));   // 1.79
    contingut->guitarraAPista = std::move (guitarraAPista);   // 1.144
    setContentOwned (contingut, true);
    setResizable (true, false);
    setResizeLimits (1000, 600, 4000, 3000);
    centreWithSize (1240, 720);
    contingut->mostra (inicial);
    setVisible (true);
}

FinestraSongCreator::~FinestraSongCreator() = default;

void FinestraSongCreator::mostraPestanya (Pestanya p)
{
    if (contingut != nullptr) contingut->mostra (p);
    toFront (true);
}

std::string FinestraSongCreator::sessio() const { return contingut != nullptr ? contingut->sessio() : std::string(); }
void FinestraSongCreator::posaSessio (const std::string& t) { if (contingut != nullptr) contingut->posaSessio (t); }
void FinestraSongCreator::posaOnSessio (std::function<void (const std::string&)> f) { if (contingut != nullptr) contingut->posaOnSessio (std::move (f)); }

void FinestraSongCreator::closeButtonPressed()
{
    if (contingut != nullptr) contingut->enviaSessio();   // 1.117: el que s'ha fet l'últim segon també es desa
    juce::MessageManager::callAsync ([t = tancar] { if (t) t(); });
}

bool FinestraSongCreator::keyPressed (const juce::KeyPress& k)
{
    // L'Esc no tanca el Song Creator (com el Mix Assistant); la resta de tecles van a l'estudi (Espai = play...).
    if (k == juce::KeyPress::escapeKey) return true;
    return cridaTeclaGlobal (k);
}

// 1.119: en obrir Mibase, els patrons apresos de la biblioteca (es llegeix en un fil a part; pot fer uns quants MB)
void carregaPatronsApresos()
{
    const auto f = fitxerBiblioteca();
    if (! f.existsAsFile()) return;
    std::thread ([f]
    {
        auto b = mibase::cancons::llegeix (f.loadFileAsString().toStdString());
        if (! b) return;
        auto p = std::make_shared<mibase::apres::Patrons> (mibase::apres::dela (*b));
        juce::MessageManager::callAsync ([p] { mibase::apres::posa (*p); });
    }).detach();
}
