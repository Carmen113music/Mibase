#pragma once
// Mibase 1.47: el Song Creator, primera versió. A partir d'una frase («una cançó rollo indie español, força canyera, que
// soni a himne d'estadi, amb una intro íntima de piano i veus») i de la biblioteca de cançons analitzades, proposa
// l'esquelet d'una cançó: tempo, tonalitat, estructura i acords de cada part. No fa servir IA: busca paraules conegudes
// (estils, etiquetes i sinònims) i fa servir les cançons que hi encaixen, amb més pes les que tenen les etiquetes
// demanades, les revisades i les de referència, i el que en Roger ha marcat a la fitxa d'estil.

#include "mibase/BibliotecaCancons.h"
#include "mibase/Bateria.h"
#include "mibase/Musics.h"
#include "mibase/Instrument.h"
#include "mibase/Projecte.h"
#include <functional>
#include <atomic>
#include <array>
#include <memory>

#include <map>
#include <random>
#include <string>
#include <vector>

namespace mibase::creador
{
    /** El que es demana per a una part concreta («una intro íntima de piano i veus»). */
    struct PeticioPart
    {
        double intensitat = 0.0;                 // -1 (íntima, suau) .. +1 (canyera, potent); 0 = res demanat
        std::vector<std::string> instruments;    // «piano», «veus», «guitarra acústica»...
        std::vector<std::string> sense;          // «bateria» (sense bateria)
        bool nomes = false;                      // 1.80: «una intro només amb pads»
        std::vector<std::string> entren;         // 1.81: «a l'estrofa entra la bateria»: abans no hi toca
        std::map<std::string, std::string> com;  // 1.81: com toca cada instrument: «bateria» → «suau»; «pads» → «greu»
    };

    struct Peticio
    {
        std::vector<std::string> estils;                 // estils de la biblioteca trobats a la frase
        std::vector<std::pair<std::string, double>> etiquetes;   // etiqueta → -1 (que no ho sigui) .. +1 (molt)
        std::map<std::string, PeticioPart> parts;        // «Intro» → ...
        double tempo = 0.5;                              // 0 = el més lent de l'estil .. 1 = el més ràpid
        PeticioPart global;                              // 1.79: el que es demana per a tota la cançó («sense bateria», «íntima»)
        bool nomes = false;                              // 1.79: «només amb pads»: la resta d'instruments no toca
        bool tempoDemanat = false;                       // 1.79: la frase diu lenta/ràpida (o relaxada...)
        // 1.128: «a l'estil de Coldplay», «semblant a Clicks»: les cançons esmentades (per títol o pel grup) manen
        std::vector<std::string> referencies;            // claus (Fitxa::fitxer) de les cançons de referència (de 4/4)
        std::vector<std::string> nomsReferencia;         // per ensenyar: «Coldplay (8 cançons)», «Clicks»
        std::vector<std::string> noTrobades;             // esmentades però que no hi són (o que no són de 4/4)
        double fidelitat = 0.6;                          // 0 = més a l'atzar (només hi donen un toc) .. 1 = gairebé calcat
    };

    /** Treu de la frase els estils, les etiquetes (amb sinònims en català, castellà i anglès) i el que es demana per part. */
    Peticio interpreta (const std::string& frase, const cancons::Biblioteca& b);

    /** Quantes cançons analitzades tenen l'etiqueta. */
    int quantesAmb (const cancons::Biblioteca& b, const std::string& etiqueta);

    /** El pes de cada cançó per a la petició (0 = no compta). */
    std::vector<double> pesos (const cancons::Biblioteca& b, const Peticio& p);

    /** 1.60: el groove de tota la cançó: un compàs de bateria i de baix típic de l'estil (el que més es repeteix a les
        cançons que encaixen amb la petició). Totes les parts en són variacions segons la intensitat. El baix es desa en
        semitons sobre l'arrel de l'acord, perquè segueixi els acords nous. */
    struct Ritme
    {
        bool hiHa = false;
        lector::Graella bateria {};
        std::array<int8_t, 16> baix;           // semitons sobre l'arrel (-128 = res)
        std::array<uint8_t, 16> atacBaix {};
        std::string origen;                    // «Gun (Soundgarden), Tornada»
        bool cadenat = false;
        Ritme() { baix.fill (-128); }
    };

    struct Part
    {
        std::string nom;
        int compassos = 8;
        std::vector<std::string> graus;          // «vi IV I V»
        std::vector<std::string> acords;         // els mateixos, en la tonalitat triada
        bool cadenat = false;                    // el dau no la toca
        int intensitat = 1;                      // 1.60: 0 suau, 1 base, 2 intensa, 3 màxima
        bool intensitatTriada = false;           // l'ha triada en Roger (el dau d'estructura no la toca)
        std::array<bool, 4> calla {};            // 1.80: en aquesta part no toca (bateria, baix, acords, acords 2)
        bool pads = false;                       // 1.80: en aquesta part els acords són un pad
        std::string musicAcords;                 // 1.80: el que s'ha demanat per als acords d'aquesta part («guitarra arpegiada»)
        std::map<int, int> variant;              // 1.85: «un altre patró» d'aquest músic (per paper) en aquesta part
        std::map<int, std::string> musicPart;    // 1.85: «un altre músic» (per paper) en aquesta part
        std::string filtreBateria;               // 1.82: «només el bombo»: «bombo» o «bombo caixa» (buit = tota la bateria)
        std::string musicAcords2;                // 1.81: el segon instrument d'acords demanat per a aquesta part («piano»)
        std::array<int, 4> intensitatPaper { -1, -1, -1, -1 };   // 1.81: la d'un instrument («la bateria suau»); -1 = la de la part
        /** 1.96: l'arranjament après de les teves cançons (el dau d'estructura el torna a triar). Instruments: 0 bateria,
            1 baix, 2 veu, 3 acords (1.97: la veu i els acords, del mapa de qui toca a cada compàs). */
        struct Arranjament
        {
            std::array<int, 4> entra {};   // compassos sense l'instrument a l'inici de la part (== compassos: no hi toca)
            std::array<int, 4> surt {};    // compassos sense l'instrument al final
            int paro = 0;                  // a l'últim compàs, la banda (no la veu) calla des de la setzena 4 o 8; 0 = no
            bool pujada = false;           // l'últim compàs puja cap a la part següent (redoble de caixa que creix)
            int anticipa = 0;              // 1.97: la veu entra abans de l'u, a aquesta setzena del compàs d'abans (0 = no)
            int cancons = 0;               // de quantes cançons s'ha après
            bool buit() const { return entra == std::array<int, 4> {} && surt == std::array<int, 4> {} && paro == 0 && ! pujada && anticipa == 0; }
        };
        Arranjament arr;
        bool intensitatApresa = false;     // 1.96: la intensitat ve de les teves cançons (l'última tornada no puja sola)
    };

    /** 1.77: el so triat per a un instrument de la proposta (el que tindrà la pista quan es creï). Buit = so de prova. */
    struct SoPaper
    {
        std::string instrument;   // com a Pista::instrument: «sinte:subbass», «gm:33», «sf2:...», «intern:bateria»
        std::string estat;        // els ajustos del sinte (preset)
        std::string kit;          // el kit de bateria
        std::string nom;          // per ensenyar-lo: «SUB & BASS · Analog Bass»
        bool buit() const { return instrument.empty(); }
    };

    /** 1.81: un músic més enllà dels quatre de sempre (una tercera guitarra, un pad...), amb la seva pista. */
    struct Extra
    {
        std::string nom;          // «Piano», «Pad»
        std::string demanat;      // el que es va demanar («piano», «guitarra arpegiada»): per triar el músic de la banda
        int rol = 0;              // 0 = acords (un músic de banda); 1 = pad (acords llargs, sense banda); 2 = veu (1.91: la melodia)
        std::string font = "=";   // "=" = la banda de dalt; o la clau d'una altra banda. Veu: "-" apresa, "x" no canta, "m:<id>" un Melody Player
        std::string music;        // el músic de Jammer triat a mà (buit = el que s'assembla a «demanat»)
        SoPaper so;
        std::vector<std::string> parts;   // on toca (buit = a totes)
        bool greu = false;        // el pad, una octava avall
        bool perFrase = true;     // l'ha posat la frase (una frase nova el treu)
        bool autom = false;       // 1.129: l'ha triat el Creador sol (el dau dels músics el torna a triar)
    };

    struct Proposta
    {
        double bpm = 120.0, bpmMin = 90.0, bpmMax = 150.0;
        int to = 0; bool menor = false;
        std::vector<Part> parts;
        bool cadenatTempo = false, cadenatTon = false, cadenatEstructura = false;
        Ritme groove;                            // 1.60: el groove de tota la cançó (té el seu cadenat)
        std::string banda;                       // 1.75: la banda de músics («estil|variant»); buit = el groove de la biblioteca
        bool senseBanda = false;                 // 1.75: en Roger ha triat no fer servir cap banda
        /** 1.76: d'on ve cada instrument (bateria, baix, acords): "" = de la banda de dalt; "-" = de la biblioteca
            (el groove après de les teves cançons; per als acords, el so suau); o la clau d'una altra banda.
            1.79: "x" = aquest instrument no toca. */
        std::array<std::string, 4> fonts;        // 1.78: i Acords 2 ("" = cap; "=" = la banda de dalt; o una altra banda)
        std::array<SoPaper, 4> sons;             // 1.77: el so de cada instrument (bateria, baix, acords; 1.78: acords 2)
        std::array<bool, 4> callaPerFrase {};
        bool acords2PerFrase = false;
        std::vector<Extra> extres;               // 1.81: més músics (cada un, la seva pista)            // 1.80: l'Acords 2 l'ha encès la frase («una intro amb pads i guitarra»)     // 1.79: el «no toca» l'ha posat la frase (la propera frase el pot treure)
        /** 1.86: les línies de baix apreses de les cançons (un compàs cadascuna, en semitons sobre l'arrel del seu acord;
            -128 = silenci). Les toca el baix quan és «De la biblioteca: línies apreses» (musicsBanda[Baix] == "apres"). */
        struct BaixApres { std::array<int8_t, 16> nota {}; std::array<uint8_t, 16> atac {}; bool menor = false; double pes = 0.0; std::string origen; };
        std::vector<BaixApres> baixosApresos;
        std::array<std::string, 4> musicsBanda;  // 1.78: quin músic de la banda («Acoustic Grand Piano»); buit = el que triï Mibase
        /** 1.91: com canta la veu a les cançons que encaixen amb la petició (estadístiques sumades per part, separades per
            mode: els graus són respecte de la tònica de cada cançó). La melodia de la cançó nova es fa amb això. */
        struct VeuApresa
        {
            std::map<std::string, lector::EstadistiquesVeu> major, menor;
            int cancons = 0;          // cançons de la petició amb la veu transcrita
            int biblioteca = 0;       // cançons de tota la biblioteca amb la veu transcrita
        };
        VeuApresa veu;
        /** 1.92: l'acompanyament (la pista d'altres instruments del separador) de les cançons de la petició, per part:
            ritme dels cops, si sona sostingut o tallat i a quines parts sona. Serveix per triar el patró de guitarra. */
        std::map<std::string, lector::EstadistiquesAcomp> acomp;
        int canconsAcomp = 0;
        /** 1.147: la guitarra i el piano, cadascun pel seu compte (només de les cançons analitzades amb el BS-RoFormer):
            el ritme per part, què fan (rasgueig, arpegi, powerchords...) i a quantes cançons hi són de debò. */
        struct SolApres
        {
            std::map<std::string, lector::EstadistiquesAcomp> acomp;
            lector::PapersPart papers;
            int cancons = 0;
        };
        std::array<SolApres, lector::numSols> sols;
        int canconsSols = 0;
        /** 1.148: els patrons de guitarra apresos de les cançons d'aquest estil (id → pes). */
        std::map<std::string, double> guitarresApreses;
        /** 1.92: la guitarra amb els patrons de Mibase. Clau: "acords" (el músic d'acords, quan la banda no en té cap
            després de treure les guitarres de Jammer) o el nom demanat de l'extra («guitarra arpegiada»). Un sol patró
            per a tota la cançó (cada part en toca la variació). */
        struct GuitarraMibase { std::string patro; bool soAuto = true; };
        std::map<std::string, GuitarraMibase> guitarres;
        std::string paraules;                    // 1.92: els estils i etiquetes de la petició (minúscules), per triar patrons
        int cancons = 0;                         // cançons que hi han contribuït
        std::string avis;                        // si n'hi ha massa poques, etc.
    };

    /** Una proposta nova (el que té cadenat, de «abans», es manté). */
    Proposta proposa (const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar, const Proposta* abans = nullptr);

    // El dau de cada element (respecten la resta)
    void tornaTempo (Proposta& r, const cancons::Biblioteca& b, const Peticio& p);       // segons p.tempo (no és a l'atzar)
    void dauTonalitat (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    void dauEstructura (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    /** 1.96: la intensitat i l'arranjament de cada part (qui entra o surt, parons, pujades), après de les cançons que
        encaixen amb la petició. No toca el que en Roger ha triat o demanat. Sense prou cançons (3), no fa res. */
    void dauArranjament (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    /** 1.96: si un instrument (0 bateria, 1 baix) toca al compàs «k» de la part, segons l'arranjament. */
    bool tocaAlCompas (const Part& pt, int instrument, int k);
    /** 1.96: per a «He entès»: l'arranjament de cada part que en té («Arranjament · Estrofa 1a: la bateria entra al compàs 5»). */
    std::vector<std::string> textArranjament (const Proposta& r);
    void dauAcords (Proposta& r, size_t part, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    /** Torna a escriure els acords de totes les parts en la tonalitat de la proposta (després de canviar-la). */
    void reescriuAcords (Proposta& r);

    /** 1.60: un altre groove per a tota la cançó, d'entre els de les cançons que encaixen amb la petició. */
    void dauGroove (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    /** La intensitat de partida d'una part (per nom, el que s'ha demanat i si és l'última tornada). */
    int intensitatPerDefecte (const std::string& nom, const Peticio& p, bool ultimaTornada);
    /** La bateria i el baix (en semitons sobre l'arrel) de cada compàs de la part: el groove variat segons la intensitat,
        amb frases de 4 compassos (plat a l'inici, redoble al final). */
    std::vector<lector::Graella> bateriaDePart (const Proposta& r, size_t part);
    std::vector<std::pair<std::array<int8_t, 16>, std::array<uint8_t, 16>>> baixDePart (const Proposta& r, size_t part,
                                                                                         const std::vector<lector::Graella>* bat = nullptr);
    /** Quin acord de la progressió (de «n») sona al compàs «k» de la part: s'encabeix en frases de 4 o 8 compassos. */
    int grauDeCompas (int n, int k);
    /** Quant dura la proposta (segons), a 4 temps per compàs. */
    double duradaSegons (const Proposta& r);
    /** Les parts amb el mateix nom, igual de llargues (o la meitat), i tot en múltiples de 4 compassos. */
    void regularitza (Proposta& r);
    /** L'arrel (0..11) i si és menor d'un grau («bVII», «vi») en una tonalitat. false si no s'entén. */
    bool arrelDeGrau (const std::string& grau, int to, int& arrel, bool& menorAcord);
    /** Els graus que es poden triar per canviar un acord a mà: primer els de la tonalitat, després la resta. */
    std::vector<std::string> grausPerTriar (bool tonMenor);

    /** «bVII» en Re major → «C». Buit si no s'entén. */
    std::string acordDeGrau (const std::string& grau, int to, bool tonMenor);
    /** Els noms de les parts que es poden afegir a l'estructura. */
    const std::vector<std::string>& nomsDeParts();

    // ---- 1.75: els músics (estils de Jammer importats) ----
    enum Paper { PaperBateria = 0, PaperBaix = 1, PaperAcords = 2, PaperAcords2 = 3, numPapers = 4 };
    /** 1.81: quants músics té la proposta (els quatre de sempre i els extres: el músic «p» >= 4 és extres[p - 4]). */
    int numMusics (const Proposta& r);
    /** 1.81: el so d'un músic qualsevol. */
    const SoPaper& soDe (const Proposta& r, int paper);
    SoPaper& soDe (Proposta& r, int paper);
    /** 1.81: el nom d'un músic («Bateria», «Acords 2», «Piano»...). */
    /** 1.82: el nom en català de l'instrument d'un músic de Jammer (buit si no se sap). */
    std::string nomInstrument (const std::string& music);
    std::string nomMusic (const Proposta& r, int paper);
    /** 1.81: si un músic toca en una part (no l'han fet callar). */
    bool tocaALaPart (const Proposta& r, int paper, const Part& pt);
    /** 1.81: el que ha entès el Creador, part per part: qui hi toca i com («Intro: pad greu · veu (aviat)»). */
    std::vector<std::string> entes (const Proposta& r, const Peticio& p);
    /** 1.83: un instrument de «He entès» (es pot encendre o apagar a cada part). */
    struct XipEntes
    {
        std::string clau;        // «bateria», «baix», «acords» (el músic d'acords de la banda), «pads», «piano», «guitarra arpegiada»...
        std::string nom;         // el que es veu: «Bateria», «Piano elèctric», «Pad»
        bool actiu = false;      // toca en aquesta part
        bool clicable = true;    // la veu encara no
    };
    struct FilaEntes { std::string part; std::vector<XipEntes> xips; };
    /** 1.85: un altre patró del músic «paper» a la part «part» (i a les altres parts amb el mateix nom); part -1 = a tota la cançó. */
    void unAltrePatro (Proposta& r, int part, int paper);
    /** 1.85: un altre músic de la banda per a «paper» (del mateix rol) a la part (i les del mateix nom) o a tota la cançó (-1).
        Torna el nom del músic nou, o buit si la banda no en té cap altre. */
    std::string unAltreMusic (Proposta& r, int part, int paper);
    /** 1.85: el músic que toca «paper» a la part (amb «un altre músic» si n'hi ha). */
    std::string musicALaPart (const Proposta& r, int paper, const Part& pt);
    /** 1.83: «He entès» part per part, amb quins instruments hi toquen i quins s'hi poden posar. */
    std::vector<FilaEntes> filesEntes (const Proposta& r, const Peticio& p);
    /** 1.83: encén o apaga un instrument en una part (canvia la petició; després cal aplicaInstruments). */
    void commutaEntes (Peticio& p, const Proposta& r, const std::string& part, const std::string& clau, bool encen);
    /** 1.76: la banda que toca un paper (buit = la biblioteca / el so suau dels acords; per a Acords 2, ningú). */
    std::string fontDe (const Proposta& r, int paper);
    /** 1.79: aquest instrument no toca («sense bateria»). */
    bool calla (const Proposta& r, int paper);
    /** 1.79: el que diu la frase per a tota la cançó, aplicat a la proposta: qui no toca, els pads, el músic d'acords. */
    void aplicaInstruments (Proposta& r, const Peticio& p);
    /** 1.129: el Creador tria sol els instruments que hi escauen (guitarres rítmica, arpegiada o de power chords, piano,
        pads), sense un nombre fix, i on toca cadascun amb lògica: el mateix a les parts del mateix nom, i cap instrument
        que només surti en una part. El que demana la frase mana (no es repeteix ni es posa on s'ha dit «sense»). */
    void triaInstrumentsLliures (Proposta& r, const Peticio& p, std::mt19937& atzar);
    /** 1.129: el paper d'una guitarra: 0 rítmica, 1 arpegiada, 2 power chords (-1 si no és una guitarra de Mibase). */
    int tipusGuitarra (const Proposta& r, int paper);
    /** 1.80: el que diu la frase per a cada part (qui no hi toca, pad, músic d'acords). També després de canviar l'estructura. */
    void aplicaPerParts (Proposta& r, const Peticio& p);
    /** 1.80: el músic d'una llista (els d'una banda) que s'assembla a un instrument demanat («guitarra arpegiada» →
        «Guitar Picking»; «piano» → «Acoustic Grand Piano»). Buit si cap. */
    std::string musicSemblant (const std::vector<std::string>& musics, const std::string& demanat);
    /** 1.80: una cançó dura com a mínim 2:30 (en segons). */
    constexpr double duradaMinima = 150.0;
    /** 1.80: si la proposta dura menys de 2:30, repeteix el bloc estrofa–pont–tornada abans del final. */
    void allargaMinim (Proposta& r);
    /** 1.82: una cançó dura com a màxim 4:30 (en segons). */
    constexpr double duradaMaxima = 270.0;
    /** 1.82: si la proposta dura més de 4:30, treu repeticions (o escurça les parts més llargues). */
    void retallaMaxim (Proposta& r);
    /** 1.86: recull les línies de baix de les cançons que encaixen amb la petició (les revisades compten el doble). */
    void omplBaixosApresos (Proposta& r, const cancons::Biblioteca& b, const Peticio& p);
    /** 1.86: el baix toca les línies apreses (no el de seguir el bombo). */
    inline bool baixApres (const Proposta& r) { return r.fonts[1] == "-" && r.musicsBanda[1] == "apres"; }
    /** 1.86: la línia apresa d'una part, compàs a compàs, adaptada a l'acord de cada compàs (semitons sobre l'arrel). */
    std::vector<std::pair<std::array<int8_t, 16>, std::array<uint8_t, 16>>> baixApresDePart (const Proposta& r, size_t part);
    // ---- 1.91: la melodia de la veu ----
    /** Menys cançons amb veu que això (per a una part): la melodia es completa amb regles generals. */
    constexpr int minimCanconsVeu = 20;
    /** Recull com canta la veu a les cançons que encaixen amb la petició (les de referència compten el doble). */
    void omplVeuApresa (Proposta& r, const cancons::Biblioteca& b, const Peticio& p);
    /** El músic de la veu (índex de músic, >= numPapers), o -1 si no n'hi ha. */
    int musicVeu (const Proposta& r);
    /** Les parts que canten si no es diu res (Estrofa, Pont, Tornada, C...). */
    bool cantaPerDefecte (const std::string& nomPart);
    /** Els Melody Players importats de Jammer: {id, nom per ensenyar}. L'id va a Extra::font com «m:<id>». */
    std::vector<std::pair<std::string, std::string>> melodyPlayers();
    /** Quanta veu apresa hi ha per a una part (cançons i notes) i si es completa amb regles. */
    struct InfoVeu { int cancons = 0, notes = 0; bool ambRegles = true; };
    InfoVeu infoVeu (const Proposta& r, const std::string& nomPart);
    /** La melodia d'una part que comença al tick «tick0» (ticks de 120 per temps), amb l'acord de cada compàs. Les parts
        amb el mateix nom canten la mateixa melodia (com una tornada); «un altre patró» (Part::variant) en fa una altra. */
    std::vector<musics::NotaSona> melodiaDePart (const Proposta& r, size_t part, int64_t tick0,
                                                 const std::vector<std::pair<int, bool>>& acords, int paper);

    // ---- 1.92: la guitarra amb els patrons de Mibase ----
    /** Aquest músic toca amb els patrons de guitarra de Mibase? (un extra amb font "g", o el músic d'acords d'una banda
        que no té cap instrument d'acords). */
    bool esGuitarraMibase (const Proposta& r, int paper);
    std::string clauGuitarra (const Proposta& r, int paper);
    /** Els patrons de guitarra que encaixen (4/4), del més adequat al menys: {id, punts}. Puntua l'estil (grups de
        patrons), el que s'ha demanat («arpegiada», «rasguejada», «apagada», «elèctrica»...), el tempo i, si n'hi ha prou,
        el ritme i el caràcter de l'acompanyament après de les teves cançons. */
    std::vector<std::pair<std::string, double>> patronsGuitarra (const Proposta& r, int paper);
    /** El patró d'aquest músic (el triat o, si no, el millor). Buit si no és guitarra de Mibase. */
    std::string patroGuitarra (const Proposta& r, int paper);
    void posaPatroGuitarra (Proposta& r, int paper, const std::string& id);
    /** Un altre patró per a tota la cançó (el següent dels més adequats). */
    void unAltrePatroGuitarra (Proposta& r, int paper);
    /** Les guitarres sense patró en reben un (i el so, si no en tenen). */
    void triaGuitarres (Proposta& r);
    void omplAcompApres (Proposta& r, const cancons::Biblioteca& b, const Peticio& p);
    /** La variació del patró per a cada part: Estrofa, Pont (pre-tornada), Tornada, C (pont) o l'original. */
    int partCancoDe (const std::string& nomPart, int intensitat);
    /** Les notes de la guitarra en una part (ticks del Creador). «acords»: el de cada compàs. */
    std::vector<musics::NotaSona> guitarraDePart (const Proposta& r, int paper, size_t part, int64_t tick0,
                                                  const std::vector<std::pair<int, bool>>& acords);
    /** Si la guitarra d'acords hi ha de tocar segons el que s'ha après (a les teves cançons d'aquest estil, l'acompanyament
        calla en aquesta part). Només amb prou dades. */
    bool acompCallaA (const Proposta& r, const std::string& nomPart);

    /** 1.79: la llargada màxima raonable d'una part («Intro» 8, «Estrofa» 24...). */
    int maximCompassos (const std::string& nomPart);
    /** 1.78: els músics d'acords d'una banda (guitarres, pianos, orgues...), el més adient primer. */
    std::vector<std::string> musicsAcords (const std::string& clauBanda);
    /** 1.78: el músic que toca un paper d'acords (el triat o el que tria Mibase). Buit si cap. */
    std::string musicDe (const Proposta& r, int paper);
    /** Les bandes de 4/4 que encaixen amb la petició i el tempo, amb el seu pes (la més adient, primer).
        1.76: amb «paper» >= 0, només les que tenen aquell instrument. */
    std::vector<std::pair<musics::Banda, double>> bandesPer (const Peticio& p, double bpm, int paper = -1);
    /** Una altra banda (si n'hi ha d'importades i no s'ha triat «sense banda»). Respecta el cadenat del groove. */
    void dauBanda (Proposta& r, const Peticio& p, std::mt19937& atzar);
    /** «Músics: Rock · 70's Rock 'n Roll (bateria, baix, guitarra)», o d'on ve cada instrument si es barregen. Buit si no n'hi ha. */
    std::string descripcioBanda (const Proposta& r);
    /** Les notes que toquen els músics a la part (o a tota la cançó, amb -1), en ticks de 120 per temps des de
        l'inici del que es toca: la part de Jammer que hi va (Intro, Groove 1, Groove 2, Ending...), els redobles,
        les notes adaptades als acords de cada compàs i (1.76) les transicions del baix. Només els instruments que
        venen d'una banda (fontDe); els de la biblioteca no hi són. */
    std::vector<musics::NotaSona> notesDeBanda (const Proposta& r, int part);

    /** 1.77: l'instrument per a un so triat (el crea l'aplicació, que sap fer-los) i, per a la bateria, les notes que té el kit. */
    struct InstrumentPaper
    {
        std::shared_ptr<Instrument> instrument;
        std::vector<int> notesKit;   // buit = qualsevol nota
    };
    using CreaInstrument = std::function<InstrumentPaper (int paper)>;
    /** 1.77: una nota de bateria General MIDI que el kit no té → la més semblant que sí que té (-1 si cap). */
    int notaDeKit (int gm, const std::vector<int>& disponibles);

    /** 1.79: «Passa a pistes». Afegeix al projecte una pista per a cada instrument que toca (bateria, baix, acords,
        acords 2) amb un clip MIDI de tota la cançó, els acords a la pista d'Acords i les parts a la regla, a partir del
        compàs intern «compas0». «plantilles»: la pista de cada instrument (instrument, preset, kit) tal com s'ha de
        crear; les notes de bateria que el kit no té van a la més semblant. Si «posaTempo», el projecte agafa el tempo,
        el compàs de 4/4 i la tonalitat de la proposta. No desa ni avisa: ho fa qui la crida (amb el Desfés). */
    struct ResultatPistes { int pistes = 0, acords = 0, parts = 0, compassos = 0; };
    ResultatPistes passaAPistes (Projecte& p, const Proposta& r, double compas0, const std::vector<Pista>& plantilles, bool posaTempo);

    /** 1.117: la sessió del Song Creator (la frase, la petició i la proposta), en text JSON, per desar-la amb el
        projecte. sessioDeText torna false si el text no s'entén (i no toca res). */
    std::string sessioAText (const std::string& frase, const Peticio& p, const Proposta& r);
    bool sessioDeText (const std::string& text, std::string& frase, Peticio& p, Proposta& r);

    /** 1.57: la proposta sonant (bateria, baix i acords), estèreo a «fs». «part» = -1: tota la cançó; si no, només aquesta.
        1.77: amb «crea», els instruments que tenen so triat sonen amb el seu instrument de debò. */
    std::shared_ptr<bateria::Mostra> sonaProposta (const Proposta& r, int part, double fs, const CreaInstrument& crea = {});
    /** 1.91.2: la proposta sonant mentre es prepara. Els instruments de debò es fan alhora (en «fils» fils; 0 = segons
        l'ordinador) i a trossos; quan hi ha «segonsAbans» de so preparat (o ja és tot), crida «llest» amb la mostra, que
        es continua omplint: Mostra::preparat diu fins on es pot llegir. Bloqueja fins que està tota feta (o «cancela»).
        Si no hi ha res a fer sonar, crida «llest» amb nullptr. No normalitza: un limitador suau evita que saturi. */
    void sonaPropostaViva (const Proposta& r, int part, double fs, const CreaInstrument& crea,
                           const std::function<void (std::shared_ptr<bateria::Mostra>)>& llest, const std::atomic<bool>* cancela = nullptr,
                           int fils = 0, double segonsAbans = 1.5);
    /** 1.79: les notes que toca cada instrument (bateria, baix, acords, acords 2) a la part (o a tota la cançó, amb -1):
        les de la banda o les de la biblioteca; buit si no toca. Ticks de 120 per temps; «grup» = l'instrument. */
    std::vector<std::vector<musics::NotaSona>> notesPerPaper (const Proposta& r, int part);
    /** 1.77: fa sonar unes notes (ticks de 120 per temps) amb un instrument, fora del fil d'àudio, i les suma a «m». */
    void sonaAmbInstrument (bateria::Mostra& m, Instrument& ins, const std::vector<musics::NotaSona>& notes, double segTick, float guany);
    // ---- 1.94: revisió harmònica ----
    /** Com de permissiva és la revisió amb les notes de pas (en ticks de 120 per temps): el baix, poc; la melodia, més. */
    struct ToleranciaHarmonia { int pas = 60; };
    /** Una nota encaixa amb l'acord (arrel 0..11, menor) i la tonalitat? Encaixa si és de l'acord. Si no, només si és una
        nota de pas: curta (fins a «pas» ticks), fora del primer temps i de la tonalitat sense fregar (mig to per sobre)
        cap nota de l'acord; o, si és cromàtica, molt curta (una setzena), fora de temps i va a parar a mig to d'una nota
        de l'acord («seguent», -1 = no se sap). */
    bool encaixa (int nota, int64_t tick, int durada, int arrel, bool menorAcord, int to, bool tonMenor,
                  const ToleranciaHarmonia& tol, int seguent = -1);
    /** La nota de l'acord més propera (a igual distància, la de sota). */
    int notaDeLacord (int nota, int arrel, bool menorAcord);
    /** 1.94: revisa les notes d'un instrument (ticks des de l'inici; «acords» = l'acord de cada compàs): la nota que no
        encaixa amb l'acord on comença va a la nota de l'acord més propera, i la que s'allarga dins d'un acord on no
        encaixa es talla al canvi d'acord. Les notes repetides (mateix to i moment) es treuen. Torna quantes n'ha tocat. */
    int revisaHarmonia (std::vector<musics::NotaSona>& notes, const std::vector<std::pair<int, bool>>& acords, int to,
                        bool tonMenor, const ToleranciaHarmonia& tol);
    /** 1.94: el mateix per al baix per setzenes (la graella de l'Escolta). */
    int revisaHarmoniaBaix (std::vector<lector::CompasBaix>& baix, const std::vector<std::pair<int, bool>>& acords, int to, bool tonMenor);
}
