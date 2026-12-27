#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mibase
{
    /** Graella on s'enganxen els clips. */
    enum class Snap { Compas = 0, Temps = 1, Lliure = 2 };

    /** Resolució del MIDI: ticks per negra. Les notes es guarden en ticks (temps musical):
        si canvia el tempo, les notes el segueixen. */
    constexpr int ticksPerNegra = 960;

    /** Una nota MIDI d'un clip. Temps en ticks, des del començament del clip (Clip::pos). */
    struct Nota
    {
        long long ini = 0;       // ticks
        long long dur = 240;     // ticks (mínim 1)
        int to = 60;             // 0..127 (60 = C4, el do central)
        int vel = 100;           // 1..127
        int canal = 0;           // 0..15
        bool patro = false;      // 1.138: l'ha posat un patró de bateria (en canviar de patró es treu; els cops fets a mà es queden)
        bool operator== (const Nota&) const = default;
    };

    /** Un altre esdeveniment MIDI d'un clip (controladors, pitch bend, aftertouch…), en ticks des de Clip::pos.
        «tipus» és el nibble alt de l'estat MIDI: 0xB0 controlador, 0xE0 pitch bend (valor 0..16383, centre 8192),
        0xD0 aftertouch de canal, 0xA0 aftertouch polifònic (num = nota), 0xC0 canvi de programa.
        Es conserven (per exemple, d'un MIDI importat) i sonen; l'editor d'expressió arribarà més endavant. */
    struct EventMidi
    {
        long long tick = 0;
        int tipus = 0xB0;
        int num = 0;
        int valor = 0;
        int canal = 0;
        bool operator== (const EventMidi&) const = default;
    };

    /** 0.22: una nota del Vocal Editor dins d'una presa: on és (segons dins el fitxer), què s'hi ha detectat i què
        s'hi ha canviat. L'àudio original no es toca mai: aquests valors diuen com s'ha de transformar. */
    struct NotaVeu
    {
        double ini = 0.0, fi = 0.0;   // segons dins el fitxer
        double centre = 60.0;         // afinació detectada (MIDI amb decimals: 60,25 = C4 + 25 cents)
        double desplac = 0.0;         // semitons sumats al centre (Pitch Center)
        double modulacio = 1.0;       // vibrato: 0 = treure'l, 1 = l'original, 2 = el doble (Pitch Modulation)
        double deriva = 1.0;          // deriva lenta dins la nota: 0 = recta, 1 = l'original (Pitch Drift)
        double formant = 0.0;         // semitons (0 = es conserven els formants originals)
        double guanyDb = 0.0;         // volum de la nota
        bool operator== (const NotaVeu&) const = default;
    };

    /** 0.22: el que el Vocal Editor sap i ha canviat d'una presa. */
    struct VeuPresa
    {
        bool analitzada = false;          // les notes ja s'han detectat (l'anàlisi fina és a «<fitxer>.veu»)
        double transicio = 0.06;          // segons que tarda a passar d'una nota corregida a la següent
        int modeTon = 0;                  // 0.23: on van les notes: 0 tonalitat de la cançó, 1 cromàtic, 2 la triada aquí
        int to = 0, escala = 0;           // 0.23: tonalitat triada (modeTon = 2): to 0..11 i índex de harmonia::escales()
        std::vector<NotaVeu> notes;       // per ordre de temps
        bool operator== (const VeuPresa&) const = default;
    };

    /** Una gravació (un fitxer d'Àudios). Tots els temps, en segons. */
    struct Presa
    {
        std::string id;          // «s1», «s2»…
        std::string fitxer;      // relatiu a la carpeta del projecte: «Àudios/Guitarra - presa 01.wav»
        std::string nom;         // el que es mostra (no canvia el nom del fitxer)
        double durada = 0.0;
        double primer = -1.0;    // bandera del primer temps, dins el fitxer (negatiu: no en té)
        VeuPresa veu;            // 0.22: Vocal Editor
    };

    /** Un tros d'una presa col·locat a la línia de temps (una «finestra»). No toca mai el fitxer.
        Sense presa (presa buida) és una finestra buida, feta amb el llapis. */
    /** 0.41: un acord posat a mà dins d'un clip (amb els pads), per a les pistes que no segueixen la pista d'Acords. */
    struct AcordClip
    {
        long long ini = 0, dur = 0;   // ticks des de l'inici del clip
        std::string acord;            // «Am7», «G/B»
        bool operator== (const AcordClip&) const = default;
    };

    /** 0.61: la disposició d'un acord en un compàs d'un clip de patrons: inversió (piano) o posició CAGED (guitarra).
        «pas» = quants passos des de l'original (cíclic; 0 = l'original, i llavors no es desa). */
    struct VeuCompas
    {
        long long ini = 0, dur = 0;   // el compàs, en ticks des de l'inici del clip
        int pas = 0;
        bool operator== (const VeuCompas&) const = default;
    };

    /** 1.138: un patró de bateria posat al clip: diu què hi ha a cada tros (els cops són a Clip::notes, amb Nota::patro). */
    struct BlocBateria
    {
        long long ini = 0, dur = 0;   // ticks des de Clip::pos
        int num = 0;                  // PatroBat::num
        std::string nom;              // per ensenyar-lo
        int variacio = 0;             // bateria::Variacio
        unsigned capes = 31;          // bateria::Capa
        bool operator== (const BlocBateria&) const = default;
    };

    /** 0.41: bloc de patró dins d'un clip MIDI: el ritme (rasgueig) d'aquell tros. L'acord no és seu: surt de la
        pista d'Acords (si la pista la segueix) o dels acords del clip. Les notes són normals i es reescriuen soles
        quan canvia l'acord o el patró, tret que el bloc estigui «fix» (retocat a mà). Porta el rasgueig sencer en
        text: no depèn de la llista de patrons de l'ordinador. */
    struct BlocPatro
    {
        long long ini = 0, dur = 0;   // ticks des de l'inici del clip
        std::string patro, nom;       // id i nom del rasgueig (per ensenyar-lo)
        std::string passos;           // el rasgueig (sintaxi de guitarra::llegeixPassos); buit = l'acord sencer
        long long pasTicks = 480;
        double msCorda = 0.0;
        int crescendo = 0;
        double variacio = 0.0;
        unsigned llavor = 1;
        int vel = 88;
        bool fix = false;             // retocat a mà: no es reescriu fins que es desbloqueja
        std::string forma;            // 0.49: forma dels acords (guitarra::textForma): "" oberts, "power", "oct", "oct+"
        int octava = 0;               // 0.66: guitarra: +1 = tot una octava més amunt (plugins que fan servir els greus per a efectes)
        // ---- 0.47: patrons de piano («tipus» = "piano"; buit = rasgueig de guitarra). «passos» és la mà dreta. ----
        std::string tipus;
        std::string passosEsq;        // la mà esquerra
        long long pasTicksEsq = 480;
        double gate = 0.9;
        int pedal = 1;                // 0 sense · 1 un cop per compàs · 2 dos cops
        std::string compas;
        bool silenciat = false;       // 1.124: hi és però no sona (el Creador els deixa on la guitarra no toca: s'encén amb un clic)
        // 1.134: retocat cop a cop a la línia del rasgueig: sona exactament el que hi ha dibuixat (sense cops de més ni de menys)
        bool retocat = false;
        long long pasSo = 0;          // si s'han partit els passos per afegir-hi un cop, el pas d'abans (per la durada dels apagats); 0 = pasTicks
        bool operator== (const BlocPatro&) const = default;
    };

    /** 0.86: Elastic Audio. Un punt d'elasticitat (warp marker): el moment «font» del fitxer (segons) sona al moment
        «desti» del clip (segons des de Clip::pos). Entre dos punts, el temps s'estira o s'encongeix sense canviar el to. */
    struct PuntWarp
    {
        double font = 0.0, desti = 0.0;
        bool operator== (const PuntWarp&) const = default;
    };

    struct Clip
    {
        std::string presa;
        bool mut = false;        // silenciat amb l'eina X
        double pos = 0.0;        // on cau l'inici del FITXER a la línia de temps
        double inici = 0.0;      // finestra visible dins el fitxer (pot sortir de 0..durada: és silenci)
        double fi = 0.0;
        double fadeIn = 0.0, fadeOut = 0.0;
        double guanyDb = 0.0;    // de -24 a 0
        std::uint32_t rgb = 0;   // color propi (0xAARRGGBB); 0 = el de la pista

        // ---- Clip MIDI (pistes de tipus «midi») ----
        /** És un clip MIDI: les notes són a «notes» (ticks des de «pos») i «inici»/«fi» és la finestra que sona.
            Com l'àudio, no destructiu: el que queda fora de la finestra no sona però no s'esborra. */
        bool midi = false;
        /** 0.36: bloc de la pista d'Acords: el nom de l'acord («Am7», «G/B»). Buit = no és un bloc d'acord.
            No sona: és la guia de la cançó. Ocupa de iniciVisible() a fiVisible(). */
        std::string acord;
        bool esAcord() const noexcept { return ! acord.empty(); }
        bool dubtos = false;   // 0.87: acord proposat per la detecció d'un àudio i poc segur (cal revisar-lo)
        std::vector<Nota> notes;
        std::vector<EventMidi> events;
        std::vector<BlocPatro> blocs;   // 0.40: per ordre d'inici, sense trepitjar-se
        std::vector<BlocBateria> blocsBat;   // 1.138: els patrons de bateria, per ordre i sense solapar-se
        std::vector<AcordClip> acords;  // 0.41: acords posats a mà (si la pista no segueix la pista d'Acords)
        std::vector<AcordClip> acordsFixos;   // 0.48: acords fixats a mà en un clip que segueix la pista d'Acords (manen sobre els de la pista)
        std::vector<VeuCompas> veus;    // 0.61: inversions / posicions CAGED per compàs
        bool acordsPropis = false;      // 0.46: aquest clip no segueix la pista d'Acords encara que la pista sí (fa servir «acords»)
        /** 1.117: notes escrites que segueixen els acords (les del Creador, o les d'una pista amb «segueix els acords»):
            les notes tal com es van escriure i els acords que sonaven aleshores. Quan canvia un acord, cada nota es mou a
            la nota equivalent de l'acord nou (l'arrel a l'arrel, la tercera a la tercera...). Un retoc a mà passa a ser
            el nou original. «empremta»: de les notes que es van posar l'últim cop (si no coincideix, s'han retocat). */
        struct NotesQueSegueixen
        {
            bool actiu = false;
            std::vector<Nota> original;
            std::vector<AcordClip> acords;
            std::vector<AcordClip> aplicats;   // 1.125: els acords de l'últim cop que es van escriure les notes
            std::uint64_t empremta = 0;
            bool operator== (const NotesQueSegueixen&) const = default;
        };
        NotesQueSegueixen segueix;

        /** 0.86: Elastic Audio. Buit = l'àudio original (el temps del clip és el del fitxer). Si n'hi ha, «inici» i «fi»
            són temps del clip (ja estirat) i el primer punt és sempre el començament del fitxer (font 0, desti 0). */
        std::vector<PuntWarp> warp;
        int elastic = 0;   // algorisme: 0 general, 1 ritme (bateria), 2 veu / solista

        double iniciVisible() const noexcept { return pos + inici; }
        double fiVisible() const noexcept    { return pos + fi; }
        double longitud() const noexcept     { return fi - inici; }
    };

    /** 0.56: una font de sidechain d'un insert: el so d'una altra pista (o bus) que controla la dinàmica de l'efecte
        sense barrejar-se amb el que se sent. */
    struct FontSidechain
    {
        std::string pista;       // id de la pista d'on surt el so
        double nivellDb = 0.0;   // de -60 a +12
        int punt = 1;            // on es capta: 0 abans dels efectes, 1 després dels efectes (abans del fader), 2 després del fader
        bool actiu = true;
        bool operator== (const FontSidechain&) const = default;
    };

    /** 0.19: un plugin d'efecte en un insert (d'una pista o del màster). */
    struct Insert
    {
        std::string id;          // «i1», «i2»… (no canvia: serveix per retrobar el plugin viu)
        std::string plugin;      // identificador del plugin (el de la llista de plugins)
        std::string nom;         // per mostrar-lo encara que no s'hagi pogut obrir
        bool actiu = true;       // apagat: el so hi passa de llarg
        std::string estat;       // ajustos del plugin (base64)
        std::vector<FontSidechain> sidechain;   // 0.56: fonts externes (si el plugin en té entrada)
        bool encesAmbRM = false;   // 0.69: «Retard mínim» no l'apaga mai (per exemple, un ampli de guitarra)
    };

    /** 0.56: un punt d'automatització. La posició és en compassos interns (com les parts i el bucle): si canvia el tempo,
        la corba segueix la música. «forma» diu com es va d'aquest punt al següent. */
    struct PuntAuto
    {
        double compas = 0.0;
        double valor = 0.5;      // normalitzat 0..1
        int forma = 0;           // 0 lineal, 1 suau (corba en S), 2 esglaó (es manté fins al punt següent)
        double tensio = 0.0;     // -1..+1: corba el tram lineal (0 = recte)
        bool operator== (const PuntAuto&) const = default;
    };

    /** 0.56: una línia (lane) d'automatització d'una pista. «objectiu» diu què mou:
        «volum», «pan», «insert:<id insert>:<id paràmetre>» o «instrument:<id paràmetre>». */
    struct Automatitzacio
    {
        std::string id;          // «aN»
        std::string objectiu;
        std::string nom;         // per mostrar («Reverb · Mix»)
        bool activa = true;      // llegeix: apagada, no mou res (el paràmetre es queda on el deixis)
        int grava = 0;           // 0.57: com es grava movent el control mentre sona: 0 no, 1 toca, 2 enganxa, 3 escriu
        std::vector<PuntAuto> punts;   // per ordre de compàs
        bool operator== (const Automatitzacio&) const = default;
    };

    /** 0.44: els controls de la «Guitarra virtual» (instrument «sf2:…») d'una pista. */
    struct ParamsGuitarra
    {
        double volumDb = 0.0;    // -24 … +6
        double to = 1.0;         // 0 (fosc) … 1 (obert): com el pom de to de la guitarra
        double atac = 0.0;       // -1 (suau) … +1 (fort): desplaça la força amb què es toca
        double sustain = 0.5;    // 0 (s'apaga de seguida en deixar la nota) … 1 (queda sonant)
        int octava = 0;          // -2 … +2
        double afina = 0.0;      // cents, -50 … +50
        // 1.143: com està afinada la guitarra dels patrons (no toca el so: canvia quines notes fan els acords)
        int afinacio = 0;        // guitarra::Afinacions: 0 normal, 1 Re obert (D A D F# A D)
        int celleta = 0;         // 0 … 11
        bool exacte = false;     // Re obert: l'acord exacte d'entrada (si no, el de cordes a l'aire)
        bool operator== (const ParamsGuitarra&) const = default;
    };

    /** 0.26: el samplejador d'una pista (instrument «sampler»). Temps en segons dins el fitxer original. */
    struct ParamsSampler
    {
        std::string fitxer;               // relatiu a la carpeta del projecte («Samples/Gol.wav»); buit = cap so
        std::string nom;                  // nom del sample
        double inici = 0.0, fi = -1.0;    // fragment que sona (fi < 0: fins al final)
        double bucleDe = -1.0, bucleA = -1.0;   // bucle (< 0: sense)
        int modeBucle = 0;                // 0 Off, 1 Endavant, 2 Ping-pong, 3 Sustain + release des del final del bucle
        double crossfade = 0.02;          // s, al punt d'unió del bucle
        double fadeIn = 0.0, fadeOut = 0.005;   // s
        bool zeroCrossing = true;         // els marcadors s'enganxen al pas per zero (en editar)
        int modeToc = 0;                  // 0 Play, 1 One-shot, 2 Gate
        int veus = 0;                     // 0 Poli, 1 Mono, 2 Legato
        int maxVeus = 16;
        double guanyDb = 0.0, volDb = 0.0, pan = 0.0, width = 1.0;
        int root = 60;                    // nota original del sample
        double bpm = 0.0;                 // tempo del sample (0: no se sap)
        double tune = 0.0, fine = 0.0;    // semitons, cents
        double speed = 1.0;               // 0.25..4
        bool mantenTo = true;             // Speed sense canviar el to (time-stretch); si no, com una cinta
        bool durFixa = true;              // 0.26.1: tocar més agut o més greu no canvia la durada (si no, com un sampler clàssic)
        bool reversa = false, flat = false, smono = false;
        int filtre = 0;                   // 0 cap, 1 passa-baixos, 2 passa-alts, 3 passa-banda, 4 notch
        int pendent = 12;                 // 12 o 24 dB/oct
        double cutoff = 20000.0, reso = 0.0, drive = 0.0;   // Hz, 0..1, 0..1
        double atac = 0.002, decai = 0.2, sosteniment = 1.0, alliberament = 0.15;   // s, s, 0..1, s
        double vel = 0.7;                 // sensibilitat a la velocitat 0..1
        int entradaGrava = 0, canalsGrava = 1;   // 0.28: d'on grava el samplejador (entrada de la targeta, mono o estèreo)
    };
    inline constexpr const char* instrumentSampler = "sampler";

    /** 0.20: una fila del Drumpad (pista de bateria): un so del kit tocat per una nota MIDI. */
    struct FilaBateria
    {
        std::string tipus = "altres";   // kick, snare, hihat… (bateria::tipus())
        std::string so;                 // «intern:kick» o camí relatiu a la carpeta de kits («Kit rock/Kick 01.wav»)
        std::string nom;                // el que es mostra a la fila
        int nota = 36;                  // nota MIDI que la toca (General MIDI)
        double volumDb = 0.0;           // de -40 a +6
        double pan = 0.0;               // de -1 a +1
        double afina = 0.0;             // semitons, de -12 a +12
        double decai = 1.0;             // 0,05..1: quina part del so sona (1 = sencer)
        int talla = 0;                  // grup de tall (0 = cap): un cop d'un grup talla els altres sons del mateix grup
        bool mut = false;
        bool operator== (const FilaBateria&) const = default;
    };

    /** 0.33: un enviament d'una pista o d'un bus cap a un altre bus (una còpia del so; no toca el senyal original). */
    struct Enviament
    {
        std::string id;          // «v1», «v2»…
        std::string desti;       // id del bus on va
        double nivellDb = 0.0;   // de -60 (silenci) a +6
        double pan = 0.0;        // de -1 a +1
        bool actiu = true, mut = false;
        int mode = 1;            // 0 pre-fader, 1 post-fader (abans del panorama), 2 post-pan
    };

    struct Pista
    {
        std::string id;          // «t1», «t2»…
        std::string nom;
        std::string tipus = "audio";   // audio, midi (instrument), bus, fx, acords. 0.39: «bateria» ja no és un tipus: és una pista midi amb l'instrument «intern:bateria» (el kit)
        /** Pistes MIDI: qui fa el so. «intern:<so>» (sinte intern de Mibase, per exemple «intern:piano»);
            més endavant «vst3:<identificador>». */
        std::string instrument;
        /** Pistes MIDI: quin teclat MIDI la toca (identificador del dispositiu; buit = el que toca la pista triada)
            i el seu nom (per mostrar-lo encara que ara no estigui connectat). */
        std::string entradaMidi, entradaMidiNom;
        /** Pads d'acords (Chord Pad) de la pista: noms d'acord («Am7», «G/B»…; buit = pad buit) i el preset d'on surten.
            Si no n'hi ha cap, es mostren els acords de la tonalitat. */
        std::vector<std::string> pads;
        std::string presetPads;
        int canals = 1;                 // 1 mono, 2 estèreo
        int color = 0;                  // índex de la paleta de colors de pista
        std::uint32_t rgb = 0;          // color triat a mà (0xAARRGGBB); 0 = el de la paleta
        std::string notes;   // 0.87: anotacions d'en Roger sobre la pista (panell de la dreta)
        std::string mixInstrument;   // 1.23: quin instrument és, segons en Roger (Mix Assistant; buit = que ho endevini)
        std::vector<Clip> clips;
        bool mut = false, solo = false, grava = false;
        double faderDb = 0.0;    // de -60 (silenci) a +6
        double pan = 0.0;        // de -1 (tot a l'esquerra) a +1 (tot a la dreta)
        int entrada = 0;         // primera entrada de la targeta per gravar (0 = entrada 1); estèreo: aquesta i la següent
        bool escolta = true;     // 0.71: amb el botó de gravar encès, l'entrada se sent per Mibase (amb els efectes de la pista)
        std::string carpeta;     // 0.11: id de la carpeta on és (buit: cap)
        std::vector<Insert> inserts;           // 0.19: efectes, per ordre
        std::string nomInstrument, estatInstrument;   // 0.19: instrument VST3 («vst3:…»): nom i ajustos (base64)
        // ---- 0.20 ----
        bool escalaTeclat = true;                  // el teclat MIDI d'aquesta pista segueix l'escala (assistit/bloquejat)
        int modeEscala = -1;                       // 0.25: Visual/Assistit/Bloquejat d'aquesta pista (-1: el del projecte, com abans)
        std::vector<FilaBateria> files;            // bateria: les files del Drumpad (de dalt a baix)
        std::string kit;                           // bateria: nom del kit d'on surten els sons
        bool padsPerOrdre = false;                 // bateria: els pads del teclat (notes 36…) toquen les files per ordre
        ParamsSampler sampler;                     // 0.26: instrument «sampler»
        ParamsGuitarra guitarra;                   // 0.44: controls de la guitarra virtual
        // ---- 0.33 ----
        std::string sortida;                       // id del bus on va el so (buit: a la sortida)
        /** 1.17: sortida directa a la targeta, sense passar pel màster: canal de la targeta (0 = el primer, comptant
            també els apagats a les Preferències); -1 = no (va on diu «sortida»). canalsTargeta: 1 mono, 2 parell. */
        int sortidaTargeta = -1;
        int canalsTargeta = 2;
        bool segueixAcords = false;                // 0.37: els clips de patró d'aquesta pista llegeixen la pista d'Acords
        std::vector<Enviament> enviaments;
        std::vector<Automatitzacio> autos;         // 0.56: automatització
        // ---- 0.81: preses alternatives (takes) d'una pista d'àudio ----
        /** Cada gravació que competeix amb una altra al mateix tros, sencera i per ordre de gravació. No sonen:
            el que sona són els clips de la pista (el «comp»), que són finestres d'aquestes preses al mateix lloc. */
        std::vector<Clip> takes;
        bool takesObertes = true;                  // les subpistes es veuen (desplegades)
        float alcada = 1.0f;                       // 1.59: alçada a la taula, en vegades l'alçada base (1 = la mínima)
    };

    /** 0.20: és una pista de notes MIDI (instrument o bateria). */
    inline bool esMidi (const Pista& t) noexcept { return t.tipus == "midi" || t.tipus == "bateria"; }
    /** 0.39: l'instrument «kit de bateria» (el sampler de bateria amb les files de la pista). */
    inline constexpr const char* instrumentKit = "intern:bateria";
    /** 0.39: la pista sona amb un kit de bateria. (Els projectes antics amb tipus «bateria» es converteixen en llegir-los.) */
    inline bool esKit (const Pista& t) noexcept { return t.tipus == "bateria" || (t.tipus == "midi" && t.instrument == instrumentKit); }
    /** 0.33: és un bus (de grup, «bus», o retorn d'efectes, «fx»): no té clips, suma el que li arriba. */
    inline bool esBus (const Pista& t) noexcept { return t.tipus == "bus" || t.tipus == "fx"; }
    /** 0.36: la pista d'Acords (n'hi ha com a molt una, a dalt de tot). */
    inline bool esAcords (const Pista& t) noexcept { return t.tipus == "acords"; }
    /** 0.26: és una pista d'instrument amb el samplejador. */
    inline bool esSampler (const Pista& t) noexcept { return t.tipus == "midi" && t.instrument == instrumentSampler; }
    /** 1.121: sembla una pista de baix: MIDI, i el nom o l'instrument diuen baix («Baix», «Bass», «sinte:subbass», un
        programa General MIDI de baix, del 32 al 39 comptant des de 0). Per obrir-la amb els patrons de baix. */
    inline bool esPistaDeBaix (const Pista& t)
    {
        if (t.tipus != "midi" || esKit (t)) return false;
        auto minus = [] (std::string x) { for (auto& c : x) c = (char) ((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c); return x; };
        const auto n = minus (t.nom), i = minus (t.instrument);
        for (const char* w : { "baix", "bass", "bajo" })
            if (n.find (w) != std::string::npos || i.find (w) != std::string::npos) return true;
        if (i.rfind ("gm:", 0) == 0)
        {
            int prog = 0;
            for (size_t k = 3; k < i.size() && i[k] >= '0' && i[k] <= '9'; ++k) prog = prog * 10 + (i[k] - '0');
            return prog >= 32 && prog <= 39;
        }
        return false;
    }

    /** 0.22: identificador de l'insert intern del Vocal Editor. */
    inline constexpr const char* pluginVeu = "intern:veu";
    inline bool esInsertVeu (const Insert& x) noexcept { return x.plugin == pluginVeu; }
    /** La pista té el Vocal Editor encès (fa sonar les preses corregides). */
    inline bool veuActiva (const Pista& t) noexcept
    {
        for (auto& x : t.inserts) if (esInsertVeu (x)) return x.actiu;
        return false;
    }
    inline bool teVeu (const Pista& t) noexcept
    {
        for (auto& x : t.inserts) if (esInsertVeu (x)) return true;
        return false;
    }

    /** Estructura de la cançó (0.15): una llista de parts (peces) per provar ordres diferents sense tocar la línia de temps.
        A cada peça hi pot haver pistes que no sonen. */
    struct PecaEstructura
    {
        std::string part;                    // id de la Part
        std::vector<std::string> silencis;   // ids de les pistes que no sonen en aquesta peça
    };
    struct Estructura
    {
        std::string id;                      // «eN»
        std::string nom;
        std::vector<PecaEstructura> peces;
    };

    /** Carpeta de pistes (0.11): agrupa pistes (bateria, guitarres…). Plegada: a la taula de treball les seves pistes
        es veuen com una sola fila. Amagada: no es veuen a la taula de treball (però sonen). */
    struct Carpeta
    {
        std::string id;          // «fN»
        std::string nom;
        bool plegada = false, amagada = false;
    };

    /** Tonalitat: nota fonamental (0 = C … 11 = B) i escala (índex de harmonia::escales()). */
    struct Tonalitat
    {
        int to = 0;
        int escala = 0;
        bool operator== (const Tonalitat&) const = default;
    };

    /** Un canvi de tonalitat a partir d'un compàs (intern). Preparat per a més endavant: ara només compta la tonalitat del projecte. */
    struct CanviTonalitat
    {
        int compas = 0;
        Tonalitat tonalitat;
    };

    /** Com treballa el Piano Roll amb l'escala: 0 visual (només ressalta), 1 assistit (ajusta a la nota de l'escala
        més propera), 2 bloquejat (no deixa posar notes fora de l'escala). */
    enum class ModeEscala { Visual = 0, Assistit = 1, Bloquejat = 2 };

    /** Bucle per compassos sencers (índexs interns, des de 0): [de, a). */
    struct Bucle
    {
        bool marcat = false, actiu = false;
        double de = 0, a = 0;    // en compassos interns (0.13: amb decimals, per a seleccions a Temps o Lliure)
    };

    /** Part de la cançó (0.13): intro, estrofa, tornada… marcada a la regla. En compassos interns. */
    struct Part
    {
        std::string id;          // «mN»
        std::string nom;
        double de = 0, a = 0;
        std::uint32_t rgb = 0;
        double tempo = 0.0;             // 0.28: tempo propi de la part (0: el de la cançó); canvi brusc a l'inici
        int compasNum = 0, compasDen = 0;   // 0.28: compàs propi (0: el de la cançó)
    };

    /** 1.25: una «versió de mescla» (Mix Assistant): el volum, el panorama, el mute, els efectes (amb els seus ajustos) i
        els enviaments de cada pista, i el volum i els efectes del màster, amb un nom. No guarda àudio ni clips. */
    struct VersioMescla
    {
        struct DePista
        {
            std::string pista;
            double faderDb = 0.0, pan = 0.0;
            bool mut = false;
            std::vector<Insert> inserts;
            std::vector<Enviament> enviaments;
        };
        std::string nom, quan;
        std::vector<DePista> pistes;
        double masterDb = 0.0;
        std::vector<Insert> insertsMaster;
    };

    struct Projecte
    {
        std::string nom;
        double tempo = 120.0;
        int compasNum = 4;
        int compasDen = 4;
        std::string plantilla = "buit";
        std::string creat;       // ISO: 2026-11-03T09:45:00
        std::string modificat;

        std::vector<Presa> preses;
        std::vector<Pista> pistes;
        std::vector<Carpeta> carpetes;
        std::vector<Part> parts;
        std::vector<Estructura> estructures;
        std::string estructuraActiva;        // id; buit = lineal
        Bucle bucle;
        Snap snap = Snap::Compas;
        long long graella = 960;   // 0.42: subdivisió de la taula de treball per al mode «Graella» (ticks; 960 = negra)
        bool clic = true;
        double clicVolum = 1.0;  // 0 a 1,5
        int clicSo = 0;          // 0 digital, 1 fusta, 2 analògic, 3 campana
        double masterDb = 0.0;   // volum de la sortida (de -60 a +6)
        std::vector<Insert> insertsMaster;   // 0.19: cadena de màstering
        int sortidaMaster = 0;   // 0.17: parell de sortides del màster (0 = 1/2, 1 = 3/4…)
        /** 1.16: marcadors F1–F4 (segons; negatiu = no desat). Maj+F1…F4 hi desa el capçal; F1…F4 hi va. */
        std::array<double, 4> marcadors { -1.0, -1.0, -1.0, -1.0 };
        /** 1.18: banderoles d'inici i final de la cançó (segons; negatiu = automàtic: del primer clip al darrer).
            Diuen què s'exporta amb «Tota la cançó». */
        double iniciCanco = -1.0, fiCanco = -1.0;
        int comptador = 0;       // per fer identificadors únics
        std::vector<VersioMescla> versionsMescla;   // 1.25: Mix Assistant
        std::string estilMescla;                    // 1.30: l'estil amb què el Mix Assistant jutja la mescla (buit = Indie)
        std::string songCreator;                    // 1.117: la sessió del Song Creator (JSON; buit = cap)
        /** 1.26: historial del Mix Assistant (què s'ha preparat, aplicat o tret; versions). Només per consultar: el Desfés no el toca. */
        struct EntradaMix { std::string quan, pista, text; };
        std::vector<EntradaMix> historialMix;

        // ---- Harmonia (0.8) ----
        /** true: la tonalitat es dedueix de les notes MIDI (si n'hi ha prou); false: l'ha triada en Roger. */
        bool tonalitatAuto = true;
        Tonalitat tonalitat;                      // la triada (o la darrera detectada)
        /** 0.65: en automàtic, la que en Roger ha triat amb «Una altra» (la detecció la fa servir mentre sigui possible). */
        bool tePreferida = false;
        Tonalitat tonalitatPreferida;
        ModeEscala modeEscala = ModeEscala::Visual;
        bool ressaltaAcord = true;                // pinta les notes de l'acord que sona al capçal
        std::vector<CanviTonalitat> canvisTonalitat;   // per a més endavant (es desen i es llegeixen)

        /** 0.97: la fila d'acords de la Font d'inspiració (font::textIdea). Buit = encara no s'ha fet servir. */
        std::string fontInspiracio;

        /** El JSON tal com s'ha llegit: els camps que aquesta versió no coneix es conserven en desar. */
        std::string jsonOriginal;
    };

    /** 0.25: el mode d'escala d'una pista (cada editor té el seu; si la pista no en té, el del projecte). */
    inline ModeEscala modeEscalaDe (const Projecte& p, const Pista& t) noexcept
    {
        return t.modeEscala >= 0 ? (ModeEscala) t.modeEscala : p.modeEscala;
    }
}
