#include "ServeiAudio.h"
#include <mibase/GuitarRack.h>
#include "Tancaments.h"
#include <mibase/ContextMusical.h>

namespace
{
    juce::PropertiesFile::Options opcionsAjustos()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Mibase";
        o.folderName = "Mibase";
        o.filenameSuffix = ".ajustos";
        o.osxLibrarySubFolder = "Application Support";
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        return o;
    }
}

void instalaPrioritatFilsAudio();   // 1.10 (FilsAudio.cpp)

ServeiAudio::ServeiAudio (Historial& h) : historial (h)
{
    ajustos = std::make_unique<juce::PropertiesFile> (opcionsAjustos());
    instalaPrioritatFilsAudio();
    if (getDiversosNuclis()) setDiversosNuclis (true);   // 1.10
    plugins = std::make_unique<EscanerPlugins> (ajustos->getFile().getSiblingFile ("Plugins.xml"));

    // Fins a 32 entrades i 2 sortides (0.18; les altres s'activen a Preferències). Si hi ha ajustos desats, es fan servir.
    auto desat = ajustos->getXmlValue ("dispositiu");
        const auto error = gestor.initialise (32, 2, desat.get(), true);

    if (error.isNotEmpty())
    {
        ultimError = error;
        historial.afegeix ("No s'ha pogut obrir l'àudio: "_ca + error);
    }

    gestor.addChangeListener (this);
    gestor.addAudioCallback (this);
    gestor.addMidiInputDeviceCallback ({}, this);   // tots els teclats activats

    historial.afegeix ("Mibase " MIBASE_VERSIO " en marxa.");
    if (tancaments::nou())   // 0.83
        historial.afegeix ("Compte: Mibase es va tancar de cop la darrera vegada. Al diagnòstic hi ha on va petar (copia'l i passa'l a Claude)."_ca);
    tancaments::pas ("en marxa");
    actualitzaMidi();
    changeListenerCallback (nullptr);
    vigilaFons.f = [this] { revisaFons(); };   // 1.25
    vigilaFons.startTimer (400);
}

bool ServeiAudio::getAlliberaEnFons() const
{
    return ajustos == nullptr || ajustos->getBoolValue ("audio.alliberaEnFons", true);
}

void ServeiAudio::setAlliberaEnFons (bool b)
{
    if (ajustos != nullptr) { ajustos->setValue ("audio.alliberaEnFons", b); ajustos->saveIfNeeded(); }
    if (! b) revisaFons();   // si estava alliberada, la torna a agafar
}

void ServeiAudio::revisaFons()
{
    // 1.25: Mibase al darrere uns segons, sense sonar ni gravar → tanca la targeta (ASIO no deixa que altres programes
    // la facin servir mentre és oberta). Al davant de nou → la torna a obrir amb els mateixos ajustos.
    const bool davant = juce::Process::isForegroundProcess();
    if (targetaAlliberada)
    {
        if (davant || ! getAlliberaEnFons())
        {
            targetaAlliberada = false;
            gestor.restartLastAudioDevice();
            historial.afegeix (gestor.getCurrentAudioDevice() != nullptr ? "Mibase torna a ser al davant: targeta recuperada."_ca
                                                                         : "Mibase torna a ser al davant, però no s'ha pogut tornar a obrir la targeta (és oberta per un altre programa?). Tria-la a Preferències."_ca);
            changeListenerCallback (nullptr);
        }
        return;
    }
    if (davant || ! getAlliberaEnFons() || gestor.getCurrentAudioDevice() == nullptr || (potAlliberar && ! potAlliberar())) { enFonsDes = 0; return; }
    const auto ara = juce::Time::getMillisecondCounter();
    if (enFonsDes == 0) { enFonsDes = ara; return; }
    if (ara - enFonsDes < 2500) return;   // un Alt+Tab ràpid no la deixa anar
    enFonsDes = 0;
    desaAjustos();                        // els ajustos bons, abans de tancar
    targetaAlliberada = true;
    gestor.closeAudioDevice();
    historial.afegeix ("Mibase és al darrere: targeta alliberada per a les altres aplicacions (es recupera en tornar-hi)."_ca);
}

ServeiAudio::~ServeiAudio()
{
    *viu = false;
    gestor.removeMidiInputDeviceCallback ({}, this);
    gestor.removeAudioCallback (this);
    gestor.removeChangeListener (this);
    desaAjustos();
}

juce::String ServeiAudio::nomCatalaTipus (const juce::String& tipus)
{
    if (tipus == "ASIO")                             return "ASIO (el més ràpid)"_ca;
    if (tipus == "Windows Audio")                    return "Windows Audio (compartit)";
    if (tipus == "Windows Audio (Exclusive Mode)")   return "Windows Audio (exclusiu)";
    if (tipus == "Windows Audio (Low Latency Mode)") return "Windows Audio (baix retard)";
    if (tipus == "ALSA")                             return "ALSA (Linux)";
    if (tipus == "CoreAudio")                        return "Core Audio (Mac)";
    return tipus;
}

void ServeiAudio::actualitzaMidi()
{
    for (const auto& d : juce::MidiInput::getAvailableDevices())
    {
        if (! gestor.isMidiInputDeviceEnabled (d.identifier))
            gestor.setMidiInputDeviceEnabled (d.identifier, true);

        if (! midiConeguts.contains (d.identifier))
        {
            midiConeguts.add (d.identifier);
            historial.afegeix ("Teclat MIDI connectat: " + d.name);
        }
    }

    // Els que s'han desconnectat.
    juce::StringArray ara;
    for (const auto& d : juce::MidiInput::getAvailableDevices())
        ara.add (d.identifier);

    for (int i = midiConeguts.size(); --i >= 0;)
    {
        if (! ara.contains (midiConeguts[i]))
        {
            historial.afegeix ("Teclat MIDI desconnectat.");
            midiConeguts.remove (i);
        }
    }
}

juce::StringArray ServeiAudio::getNomsMidi() const
{
    juce::StringArray noms;
    for (const auto& d : juce::MidiInput::getAvailableDevices())
        noms.add (d.name);
    return noms;
}

void ServeiAudio::desaAjustos()
{
    if (auto xml = gestor.createStateXml())
        ajustos->setValue ("dispositiu", xml.get());
    ajustos->saveIfNeeded();
}

juce::String ServeiAudio::clauConfiguracio()
{
    auto* d = gestor.getCurrentAudioDevice();
    if (d == nullptr)
        return {};

    return "latencia|" + d->getTypeName() + "|" + d->getName() + "|"
         + juce::String ((int) d->getCurrentSampleRate()) + "|" + juce::String (d->getCurrentBufferSizeSamples());
}

juce::String ServeiAudio::getLatenciaDesada()
{
    const auto clau = clauConfiguracio();
    return clau.isEmpty() ? juce::String() : ajustos->getValue (clau);
}

void ServeiAudio::desaLatencia (int mostres, double ms)
{
    const auto clau = clauConfiguracio();
    if (clau.isEmpty())
        return;

    ajustos->setValue (clau, juce::String (mostres) + " mostres (" + juce::String (ms, 1) + " ms), "
                                 + juce::Time::getCurrentTime().formatted ("%d/%m/%Y %H:%M"));
    ajustos->saveIfNeeded();
}

juce::String ServeiAudio::resumDispositiu()
{
    auto* d = gestor.getCurrentAudioDevice();
    if (d == nullptr)
        return {};

    auto tipus = d->getTypeName();
    if (tipus.startsWith ("Windows Audio"))
        tipus = "WASAPI";

    const double fs = d->getCurrentSampleRate();
    const auto freq = std::fmod (fs, 1000.0) < 0.5 ? juce::String ((int) (fs / 1000.0)) : juce::String (fs / 1000.0, 1);
    return tipus + " · "_ca + d->getName() + " · "_ca + freq + " kHz · "_ca
         + juce::String (d->getCurrentBufferSizeSamples()) + " mostres";
}

double ServeiAudio::latenciaMsDesada()
{
    const auto t = getLatenciaDesada();
    if (t.isEmpty())
        return -1.0;
    // «123 mostres (2,6 ms), …» o «123 mostres (2.6 ms), …»
    return t.fromFirstOccurrenceOf ("(", false, false).upToFirstOccurrenceOf (" ms", false, false)
            .replaceCharacter (',', '.').getDoubleValue();
}

//==============================================================================
void ServeiAudio::audioDeviceIOCallbackWithContext (const float* const* entrades, int numEntrades,
                                                    float* const* sortides, int numSortides, int numMostres,
                                                    const juce::AudioIODeviceCallbackContext&)
{
    // 1.8: els números minúsculs (cues de reverbs, filtres i delays que s'apaguen) es tracten com a zero.
    // Si no, el processador els calcula molt més a poc a poc i poden fer clics en els silencis.
    const juce::ScopedNoDenormals senseDenormals;
    const auto tic0 = juce::Time::getHighResolutionTicks();   // 1.8: per mesurar quant triga el bloc

    // Fil d'àudio: només el motor, que no demana memòria ni s'espera mai.
    motorDiag.processa (entrades, numEntrades, sortides, numSortides, numMostres);
    {
        // 0.19: on és la cançó, per als plugins (tempo i compàs els posa la pantalla de l'estudi).
        auto& r = RellotgePlugins::global();
        const auto e = motorEstudi.getEstat();
        r.sonant.store (e == mibase::MotorEstudi::Estat::Sonant || e == mibase::MotorEstudi::Estat::Gravant, std::memory_order_relaxed);
        r.segons.store (motorEstudi.getPosicio(), std::memory_order_relaxed);
        auto& cm = mibase::ContextMusical::global();   // 0.73: per a l'Harmonitzador (mode Acords)
        cm.segons.store (r.segons.load (std::memory_order_relaxed), std::memory_order_relaxed);
        cm.sonant.store (r.sonant.load (std::memory_order_relaxed), std::memory_order_relaxed);
    }
    motorEstudi.processa (entrades, numEntrades, sortides, numSortides, numMostres);
    {
        float pic = 0.0f;
        for (int c = 0; c < juce::jmin (2, numSortides); ++c)
            if (sortides[c] != nullptr)
                for (int i = 0; i < numMostres; ++i) pic = juce::jmax (pic, std::abs (sortides[c][i]));
        if (pic > picSortidaAudio.load (std::memory_order_relaxed)) picSortidaAudio.store (pic, std::memory_order_relaxed);
        blocsAudio.fetch_add (1, std::memory_order_relaxed);
        msUltimBloc.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    }

    // 0.20: el so que s'escolta (kits de bateria), sumat a les dues primeres sortides.
    if (const int gen = previaGen.load (std::memory_order_acquire); gen != previaVista) { previaVista = gen; previaPos = 0.0; }
    if (const auto* m = previa.load (std::memory_order_acquire); m != nullptr && ! m->L.empty() && numSortides > 0)
    {
        const double pas = m->fs / fsDispositiu;
        const auto& R = m->R.empty() ? m->L : m->R;
        double len = (double) m->L.size() - 1.0;
        if (m->preparat != nullptr) len = std::min (len, (double) m->preparat->load (std::memory_order_acquire) - 1.0);   // 1.91.2: el que ja està fet
        for (int i = 0; i < numMostres && previaPos < len; ++i, previaPos += pas)
        {
            const int p0 = (int) previaPos;
            const float f = (float) (previaPos - p0);
            if (sortides[0] != nullptr) sortides[0][i] += 0.8f * (m->L[(size_t) p0] + f * (m->L[(size_t) p0 + 1] - m->L[(size_t) p0]));
            if (numSortides > 1 && sortides[1] != nullptr) sortides[1][i] += 0.8f * (R[(size_t) p0] + f * (R[(size_t) p0 + 1] - R[(size_t) p0]));
        }
    }

    // 0.97: la Font d'inspiració, al parell del màster (si no hi és, a les dues primeres).
    {
        int c = 2 * parellFont.load (std::memory_order_relaxed);
        if (c + 1 >= numSortides) c = 0;
        reproductorFont.processa (c < numSortides ? sortides[c] : nullptr, c + 1 < numSortides ? sortides[c + 1] : nullptr, numMostres);
    }

    // 1.113: l'afinador (només copia l'entrada) i el Mode assaig (al mateix parell que la Font d'inspiració)
    numEntradesVistes.store (numEntrades, std::memory_order_relaxed);
    if (const int ca = canalAfinador.load (std::memory_order_relaxed); ca >= 0 && ca < numEntrades && entrades[ca] != nullptr)
        afinadorAudio.alimenta (entrades[ca], numMostres);
    {
        int c = 2 * parellFont.load (std::memory_order_relaxed);
        if (c + 1 >= numSortides) c = 0;
        reproductorAssaig.processa (c < numSortides ? sortides[c] : nullptr, c + 1 < numSortides ? sortides[c + 1] : nullptr, numMostres);
    }

    // 1.8: temps del bloc (sense demanar memòria ni esperar: només números atòmics).
    {
        const float ms = (float) juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - tic0) * 1000.0f;
        const float marge = fsDispositiu > 0.0 ? (float) (1000.0 * numMostres / fsDispositiu) : 0.0f;
        margeBlocMs.store (marge, std::memory_order_relaxed);
        if (ms > pitjorBlocMs.load (std::memory_order_relaxed)) pitjorBlocMs.store (ms, std::memory_order_relaxed);
        if (ms > pitjorBlocTotalMs.load (std::memory_order_relaxed)) pitjorBlocTotalMs.store (ms, std::memory_order_relaxed);
        if (marge > 0.0f && ms > 0.8f * marge) blocsAlLimit.fetch_add (1, std::memory_order_relaxed);
        if (marge > 0.0f && ms > marge) blocsTard.fetch_add (1, std::memory_order_relaxed);
    }
}

bool ServeiAudio::getDiversosNuclis() const
{
    return ajustos != nullptr && ajustos->getBoolValue ("audio.diversosNuclis", false);
}

void ServeiAudio::setDiversosNuclis (bool b)
{
    // El fil d'àudio i un nucli per a cadascun dels altres nuclis físics (els «fils» del processador no compten).
    const int n = b ? juce::jmax (2, juce::SystemStats::getNumPhysicalCpus()) : 1;
    motorEstudi.mesclador.setNuclis (n);
    pitjorBlocMs = 0.0f; pitjorBlocTotalMs = 0.0f; blocsAlLimit = 0; blocsTard = 0;   // 1.11: mesura nova
    if (ajustos != nullptr) { ajustos->setValue ("audio.diversosNuclis", b); ajustos->saveIfNeeded(); }
}

void ServeiAudio::escoltaSo (std::shared_ptr<const mibase::bateria::Mostra> m)
{
    previa.store (m.get(), std::memory_order_release);
    previaGen.fetch_add (1, std::memory_order_acq_rel);
    previaIdx = (previaIdx + 1) % (int) previesVives.size();
    previesVives[(size_t) previaIdx] = std::move (m);
}

void ServeiAudio::setMapaBateria (int slot, const std::vector<int>& notesFiles)
{
    const juce::SpinLock::ScopedLockType bloqueig (midiEntrant);
    slotBateria = slot;
    for (int n = 0; n < 128; ++n) mapaBateria[(size_t) n] = n;
    for (int k = 0; k < (int) notesFiles.size() && 36 + k < 128; ++k) mapaBateria[(size_t) (36 + k)] = notesFiles[(size_t) k];
}

void ServeiAudio::audioDeviceAboutToStart (juce::AudioIODevice* d)
{
    motorDiag.prepara (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
    motorEstudi.prepara (d->getCurrentSampleRate(), juce::jmax (d->getCurrentBufferSizeSamples(), 2048));
    fsDispositiu = d->getCurrentSampleRate() > 0 ? d->getCurrentSampleRate() : 48000.0;
    pitjorBlocMs = 0.0f; pitjorBlocTotalMs = 0.0f; blocsAlLimit = 0; blocsTard = 0;   // 1.8: mesura nova
    reproductorFont.prepara (fsDispositiu, juce::jmax (d->getCurrentBufferSizeSamples(), 2048));   // 0.97
    afinadorAudio.prepara (fsDispositiu);         // 1.113
    reproductorAssaig.prepara (fsDispositiu);     // 1.113

    // Les entrades actives arriben juntes a la crida d'àudio: per a cada entrada, la seva posició.
    std::vector<int> mapa;
    const auto actives = d->getActiveInputChannels();
    int k = 0;
    for (int e = 0; e < juce::jmax (actives.getHighestBit() + 1, 0) && e < mibase::MotorEstudi::maxEntrades; ++e)
        mapa.push_back (actives[e] ? k++ : -1);
    motorEstudi.setMapaEntrades (mapa);

    // 1.17: el mateix per a les sortides (per a les sortides directes de les pistes)
    std::vector<int> mapaS;
    const auto activesS = d->getActiveOutputChannels();
    int ks = 0;
    for (int c = 0; c < juce::jmax (activesS.getHighestBit() + 1, 0) && c < mibase::maxSortidesDirectes; ++c)
        mapaS.push_back (activesS[c] ? ks++ : -1);
    motorEstudi.setMapaSortides (mapaS);
}

juce::StringArray ServeiAudio::getNomsEntrades()
{
    juce::StringArray noms;
    if (auto* d = gestor.getCurrentAudioDevice())
    {
        const auto actives = d->getActiveInputChannels();
        const auto tots = d->getInputChannelNames();
        for (int e = 0; e < tots.size() && e < mibase::MotorEstudi::maxEntrades; ++e)
            noms.add (actives[e] ? tots[e] : juce::String());   // buit: entrada apagada
    }
    return noms;
}

juce::StringArray ServeiAudio::getNomsSortides()
{
    juce::StringArray noms;
    if (auto* d = gestor.getCurrentAudioDevice())
    {
        const auto actives = d->getActiveOutputChannels();
        const auto tots = d->getOutputChannelNames();
        for (int c = 0; c < tots.size() && c < mibase::maxSortidesDirectes; ++c)
            noms.add (actives[c] ? tots[c] : juce::String());   // buit: sortida apagada
    }
    return noms;
}

double ServeiAudio::retardGravacio (bool& mesurat)
{
    const double ms = latenciaMsDesada();
    mesurat = ms > 0.0;
    if (mesurat) return ms / 1000.0;
    if (auto* d = gestor.getCurrentAudioDevice())
    {
        const double fs = d->getCurrentSampleRate();
        if (fs > 0.0)
            return (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) / fs;
    }
    return 0.0;
}

void ServeiAudio::audioDeviceStopped()
{
    motorDiag.latencia().cancella();
}

void ServeiAudio::audioDeviceError (const juce::String& error)
{
    std::weak_ptr<bool> encaraViu = viu;
    juce::MessageManager::callAsync ([this, error, encaraViu]
    {
        if (auto v = encaraViu.lock(); v == nullptr || ! *v)
            return;
        ultimError = error;
        historial.afegeix ("Error de l'àudio: "_ca + error);
    });
}

void ServeiAudio::setMapaTeclats (const std::vector<std::pair<juce::String, int>>& mapa, const juce::String& triada)
{
    const juce::SpinLock::ScopedLockType bloqueig (midiEntrant);
    if (mapa == mapaTeclats && triada == teclatTriada) return;
    mapaTeclats = mapa;
    teclatTriada = triada;
}

void ServeiAudio::setEscalaTeclat (int mode, const std::array<bool, 12>& escala)
{
    const juce::SpinLock::ScopedLockType bloqueig (midiEntrant);
    escalaTeclat.set (mode, escala);
}

void ServeiAudio::setChordPadTeclat (int slot, const std::array<std::vector<int>, 12>& acords)
{
    const juce::SpinLock::ScopedLockType bloqueig (midiEntrant);
    if (slot == slotChordPad && acords == acordsChordPad) return;
    slotChordPad = slot;
    acordsChordPad = acords;
    for (int i = 0; i < 12; ++i) teclatAcords.setAcord (i, acords[(size_t) i]);
}

void ServeiAudio::handleIncomingMidiMessage (juce::MidiInput* origen, const juce::MidiMessage& m)
{
    if (m.getRawDataSize() > 3 || m.isMidiClock() || m.isActiveSense())
        return;

    const auto* dades = m.getRawData();
    mibase::EsdevenimentMidi e;
    midiRebuts.fetch_add (1, std::memory_order_relaxed);   // 1.13
    e.estat = dades[0];
    e.dada1 = m.getRawDataSize() > 1 ? dades[1] : 0;
    e.dada2 = m.getRawDataSize() > 2 ? dades[2] : 0;

    // 1.6: els CC també van als Guitar Rack (MIDI learn: un pom o un pedal d'expressió del teclat)
    if ((e.estat & 0xF0) == 0xB0 && e.dada1 < 120) mibase::guitarrack::GuitarRack::ccPerATots (e.dada1, e.dada2);

    // Pot haver-hi més d'un teclat (un fil per teclat): un sol productor alhora.
    const juce::SpinLock::ScopedLockType bloqueig (midiEntrant);
    // 0.17: mana la pista MIDI triada (si no té assignat un altre teclat); si no, la pista a què el teclat està
    // assignat; si no n'hi ha cap, el so de prova de les Preferències.
    const auto id = origen != nullptr ? origen->getIdentifier() : juce::String();
    int desti = -2;
    const bool triadaAccepta = motorEstudi.getSlotTeclat() >= 0 && (teclatTriada.isEmpty() || teclatTriada == id);
    if (! triadaAccepta)
    {
        desti = -1;
        for (auto& [teclat, slot] : mapaTeclats)
            if (teclat == id) desti = slot;
    }
    // Chord Pad: si la pista on va el teclat el té obert, cada tecla toca l'acord del seu pad.
    const int slot = desti == -2 ? motorEstudi.getSlotTeclat() : desti;
    // 0.20: bateria amb els pads per ordre de files: la nota 36 + k toca la fila k.
    if (slotBateria >= 0 && slot == slotBateria && ((e.estat & 0xE0) == 0x80 || (e.estat & 0xF0) == 0xA0))
        e.dada1 = (std::uint8_t) mapaBateria[(size_t) (e.dada1 & 127)];
    const bool acords = slotChordPad >= 0 && slot == slotChordPad;
    // 0.73: les notes que toques, per a l'Harmonitzador en mode Teclat MIDI (si n'hi ha, no sona el so de prova)
    auto& cm = mibase::ContextMusical::global();
    if ((e.estat & 0xF0) == 0x90 && e.dada2 > 0) cm.notaOn (e.dada1 & 127);
    else if ((e.estat & 0xF0) == 0x80 || ((e.estat & 0xF0) == 0x90 && e.dada2 == 0)) cm.notaOff (e.dada1 & 127);
    else if ((e.estat & 0xF0) == 0xB0 && (e.dada1 == 123 || e.dada1 == 120)) cm.totesOff();
    const bool perHarmonitzador = cm.escoltantTeclat.load (std::memory_order_relaxed) > 0;
    auto envia = [this, desti, slot, perHarmonitzador] (std::uint8_t es, std::uint8_t d1, std::uint8_t d2)
    {
        const bool aPista = motorEstudi.enviaTeclat (es, d1, d2, desti);
        if (! aPista && ! perHarmonitzador)
            motorDiag.enviaMidi ({ es, d1, d2 });
        midiDarrerDesti.store (aPista ? slot : (perHarmonitzador ? -4 : -1), std::memory_order_relaxed);   // 1.13
    };
    // Primer el Chord Pad; el que hi passa tal qual, per l'escala (bloquejat / assistit).
    teclatAcords.tradueix (e.estat, e.dada1, e.dada2, acords, [this, &envia] (std::uint8_t es, std::uint8_t d1, std::uint8_t d2)
    {
        escalaTeclat.tradueix (es, d1, d2, envia);
    });
    cuaMostrar.posa (e);
}

void ServeiAudio::changeListenerCallback (juce::ChangeBroadcaster*)
{
    auto* d = gestor.getCurrentAudioDevice();

    if (targetaAlliberada) return;   // 1.25: tancada a propòsit (Mibase al darrere): no es desa com a «cap dispositiu»

    juce::String descripcio;
    if (d == nullptr)
        descripcio = "Àudio aturat (cap dispositiu obert)."_ca;
    else
        descripcio = "Àudio: "_ca + nomCatalaTipus (d->getTypeName()) + " · "_ca + d->getName() + " · "_ca
                   + juce::String ((int) d->getCurrentSampleRate()) + " Hz · buffer "_ca
                   + juce::String (d->getCurrentBufferSizeSamples());

    if (descripcio != ultimaDescripcio)
    {
        ultimaDescripcio = descripcio;
        historial.afegeix (descripcio);
        desaAjustos();
    }
}
