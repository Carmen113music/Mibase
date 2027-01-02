#pragma once
#include "mibase/Guitarra.h"
#include "mibase/LectorAcomp.h"
#include "mibase/RitmesClars.h"

#include "mibase/LectorBaix.h"
#include "mibase/LectorBateria.h"
#include "mibase/LectorCancons.h"
#include "mibase/LectorPresencia.h"
#include "mibase/LectorVeu.h"

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

/** 1.33: la biblioteca de cançons del Song Creator (el que llegeix el Lector). Només hi ha dades: d'on ve cada cançó
    (grup, disc, títol), com està classificada (estils, etiquetes, referència, revisada) i el que n'ha tret el Lector
    (tempo, tonalitat, acords, parts, energia). Mai l'àudio. Es desa en un JSON a Documents\Mibase\Song Creator. */
namespace mibase::cancons
{
    struct Metadades
    {
        std::string grup, disc, titol;
        int pista = 0, any = 0;
    };

    /** Llegeix l'etiqueta ID3v2 (2.3 o 2.4; també 2.2) del principi d'un MP3: títol, artista, disc, pista i any.
        Si no n'hi ha o està malmesa, torna els camps buits. */
    Metadades llegeixId3 (const unsigned char* dades, size_t mida);
    /** El que es pot saber pel camí «…/Grup/Disc/01 - Títol.mp3». */
    Metadades deCami (const std::string& camiUtf8);
    /** Ajunta: l'ID3 mana, el camí omple el que hi falti. */
    Metadades combina (const Metadades& id3, const Metadades& cami);

    struct AcordDesat { double compas = 0, durada = 0.5; int arrel = 0; bool menor = false; float seguretat = 0; int baix = -1; };

    struct Fitxa
    {
        std::string fitxer;                 // camí complet (UTF-8): és la clau
        long long mida = 0, data = 0;       // per saber si el fitxer ha canviat (no es torna a analitzar si no)
        Metadades meta;

        std::vector<std::string> estils, etiquetes;
        // 1.61: el que s'ha trobat a internet (només suggeriments: en Roger els accepta o no)
        std::vector<std::string> etiquetesSuggerides;
        std::string estilSuggerit;
        bool cercadaInternet = false;
        std::vector<std::string> generesInternet;   // 1.62: els estils que hi ha a internet (per triar-ne)
        int desplacamentCompas = 0;                 // 1.62: el primer temps, mogut a mà (0..3 temps)
        std::vector<std::pair<double, int>> ajustosU;
        std::vector<std::pair<double, double>> ancoresU;
        std::vector<std::pair<double, double>> tempsTap;   // 1.145: els temps picats amb TAP (segons, número de temps); buit: els del Lector
        std::vector<double> tallsU;   // 1.146: on torna a començar l'u (mig compàs de més, un temps mort)
        std::vector<double> banderetesU;   // 1.89: on en Roger ha posat les banderetes de l'u (per tornar-les a veure a l'editor)
        double bpmGraella = 0.0;           // 1.89: compassos a tempo fix (bpm amb decimals); 0 = seguint els cops de la cançó   // 1.88: banderetes de l'u: l'u de «segons» va exactament a «cap»   // 1.67: a partir de cada moment (segons), l'u mogut tants temps
        std::vector<std::string> etiquetesEscoltades;   // 1.63: les que proposa Mibase escoltant la cançó (en català)
        bool referencia = false;            // pesa més a l'estil
        bool revisada = false;              // en Roger ja l'ha revisada
        long long analitzadaEl = 0;         // 1.101: quan es va analitzar (ms des de 1970; 0 = abans de la 1.101)
        std::string origen;                 // 1.50: buit = meva; si no, de qui s'ha importat («Alfredo»). La clau porta «[Alfredo] » davant

        // El que n'ha tret el Lector
        bool analitzada = false;
        std::string error;                  // si no s'ha pogut analitzar
        double durada = 0.0;
        double bpm = 0.0, bpmAlternatiu = 0.0;
        float seguretatBpm = 0.0f;
        int to = 0; bool menor = false;
        float seguretatTon = 0.0f;
        int toAlternatiu = 0; bool menorAlternatiu = false;
        std::vector<float> energia;         // per compàs
        std::vector<AcordDesat> acords;
        std::vector<lector::Seccio> seccions;

        // 1.34: la bateria a MIDI (un compàs per compàs; buit si no s'ha pogut separar)
        std::vector<lector::Graella> bateria;
        /** 1.122: compassos de bateria corregits a mà: el que va trobar el Lector i com ha quedat. Tornar a analitzar
            els manté (si el compàs encara hi és). */
        struct CompasCorregit { lector::Graella lector {}, aMa {}; };
        std::map<int, CompasCorregit> bateriaAMa;
        // 1.35: el baix a MIDI (un compàs per compàs; buit si no s'ha pogut separar)
        std::vector<lector::CompasBaix> baix;
        // 1.43: com canta la veu a cada part (estadístiques, mai la melodia); buit si no s'ha pogut separar
        std::map<std::string, lector::EstadistiquesVeu> veu;
        std::map<std::string, lector::EstadistiquesAcomp> acomp;   // 1.92: l'acompanyament separat de cada part (ritme, sostingut, presència)
        // 1.135: el ritme de cada part, només si el fa clarament un sol instrument; versioClars < versioRitmesClars: no s'ha mirat
        std::map<std::string, lector::RitmeClar> clars;
        int versioClars = 0;
        // 1.147: amb el BS-RoFormer, la guitarra i el piano s'aprenen per separat: el ritme i què fan a cada part
        std::string separador;              // «bsroformer»; buit = Demucs (o sense separar)
        struct InstrumentSol
        {
            std::map<std::string, lector::EstadistiquesAcomp> acomp;
            std::map<std::string, lector::PapersPart> papers;
        };
        std::array<InstrumentSol, lector::numSols> sols;      // lector::SolGuitarra i lector::SolPiano
        /** 1.148: el rasgueig o l'arpegi que fa la guitarra a cada part, après sol en analitzar la cançó. */
        struct GuitarraApresa
        {
            enum Estat { Sol = 0, AMa, Treta };   // AMa: corregit per en Roger; Treta: no el vol (no torna a sortir)
            guitarra::Patro patro;                // sense nom (el posa PatronsApresos)
            bool arpegi = false;
            int compassos = 0, iguals = 0;        // «en 5 de 8 compassos»
            int estat = Sol;
        };
        std::map<std::string, GuitarraApresa> guitarraApresa;
        int versioGuitarra = 0;             // 0: encara no se n'han escoltat els cops (cal tornar-la a analitzar)
        std::string clauGuitarra;           // les parts i els compassos amb què es va aprendre (si canvien, es torna a fer)
        std::map<std::string, lector::RitmeClar> clarsPiano;  // els ritmes clars del piano («clars» té els de la guitarra)
        std::vector<lector::CompasPresencia> presencia;   // 1.97: qui toca a cada compàs (buit: cal tornar a analitzar la cançó)
        // 1.49: on comença cada compàs a l'àudio (segons) i on acaba l'últim (per a «Escolta»); buit a les fitxes d'abans
        std::vector<double> compassos;

        // Correccions a mà (manen sobre l'anàlisi)
        bool bpmCorregit = false, tonCorregida = false, seccionsCorregides = false;
        bool acordsCorregits = false;       // 1.50: s'ha corregit algun acord a mà (tornar a analitzar no els canvia)
        // 1.99: el compàs («4/4», «3/4», «6/8», «12/8»): el que ha trobat el Lector o, si compasCorregit, el que hi ha posat en Roger
        std::string compas = "4/4";
        bool compasCorregit = false, ternari = false;
        int tempsPerCompas = 4;             // quants temps del Lector fa cada compàs (4, 3 o 2)
        bool bateriaDeSeparada = false;     // 1.105: els cops de la bateria es van treure de la bateria separada (per comparar)
        int perTempsRitme = 4;              // 1.108: caselles per temps de la bateria i el baix desats (4 setzenes; 3 tresets)
        double factorTemps = 1.0;           // 1.102: «x2» / «/2»: els temps del Lector, doblats (2, 4) o a la meitat (0,5, 0,25)
        float seguretatCompas = 0.0f;

        /** Seguretat global (0..1): la mitjana de tempo, tonalitat i acords. */
        float seguretat() const;
        std::string nomTonalitat() const { return lector::nomTonalitat (to, menor); }
    };

    struct Biblioteca
    {
        std::vector<Fitxa> cancons;
        std::vector<std::string> estils;                       // la llista d'estils (en ordre)
        std::map<std::string, std::vector<std::string>> estilsDeGrup;   // el darrer estil triat per a cada grup
        // 1.44: el que en Roger ha marcat de cada estil: estil → element (vegeu ElementEstil::clau) → +1 m'agrada, -1 no
        std::map<std::string, std::map<std::string, int>> preferencies;

        Fitxa* busca (const std::string& fitxer);
        const Fitxa* busca (const std::string& fitxer) const;
        /** Totes les etiquetes que s'han fet servir (ordenades), per a l'autocompletat. */
        std::vector<std::string> etiquetes() const;
        /** Quantes cançons té cada estil. */
        std::map<std::string, int> comptaEstils() const;
        /** Els discs (grup — disc) amb quantes cançons i quantes revisades, en ordre d'entrada. */
        struct Disc { std::string grup, disc; int cancons = 0, revisades = 0; };
        std::vector<Disc> discs() const;
    };

    /** Posa a la fitxa el que ha trobat el Lector (si hi havia correccions de tempo o tonalitat, es mantenen). */
    void aplicaAnalisi (Fitxa& f, const lector::Analisi& a);
    /** 1.34: posa la bateria transcrita (de la pista separada). */
    /** 1.49: els inicis dels compassos d'una anàlisi (n + 1: l'últim és el final). */
    std::vector<double> iniciCompassos (const lector::Analisi& a);
    void aplicaBateria (Fitxa& f, std::vector<lector::Graella> g);
    /** 1.122: corregeix la bateria de totes les parts amb el nom de «s» com s'ha corregit el patró d'aquesta (vegeu
        lector::corregeixPart; el redoble, només el d'aquesta). Ho apunta a bateriaAMa. Torna quants compassos han canviat. */
    int corregeixBateria (Fitxa& f, const lector::Seccio& s, const lector::PatroBateria& despres);
    /** 1.124: el mateix amb els canvis fets a l'editor (moure cops de carril i de temps, esborrar-ne, afegir-ne). */
    int corregeixBateria (Fitxa& f, const lector::Seccio& s, const std::vector<lector::CanviBateria>& canvis);
    /** 1.122: torna els compassos corregits a mà de les parts amb aquest nom al que va trobar el Lector. */
    int treuCorreccionsBateria (Fitxa& f, const std::string& nomPart);
    /** 1.122: si alguna part amb aquest nom té la bateria corregida a mà. */
    bool bateriaCorregida (const Fitxa& f, const std::string& nomPart);

    /** 1.35: posa el baix transcrit. */
    void aplicaBaix (Fitxa& f, std::vector<lector::CompasBaix> b);
    /** 1.43: posa les estadístiques de la veu. */
    void aplicaVeu (Fitxa& f, std::map<std::string, lector::EstadistiquesVeu> v);
    /** 1.92: l'acompanyament de cada part, amb les parts de la fitxa (també les corregides a mà). Buit: no es toca. */
    void aplicaAcomp (Fitxa& f, const std::vector<lector::CompasAcomp>& c);
    /** 1.135: els ritmes clars de cada part (amb les parts de la fitxa). */
    void aplicaClars (Fitxa& f, const lector::DadesCanco& d, const lector::Reconstruccio& r);
    /** 1.147: la guitarra i el piano de cada part (o res, si l'anàlisi és de Demucs). */
    void aplicaSols (Fitxa& f, const lector::DadesCanco& d, const lector::Reconstruccio& r);
    /** 1.148: aprèn el rasgueig o l'arpegi de cada part (4/4). El que s'ha corregit o tret a mà no es toca. */
    void aplicaGuitarra (Fitxa& f, const lector::DadesCanco& d, const lector::Reconstruccio& r);
    /** Què fa un instrument sol (SolGuitarra, SolPiano) a les parts amb aquest nom: «Arpegi 6/8 · Rasgueig 2/8», «Calla»; buit si no se sap. */
    std::string textSol (const Fitxa& f, int quin, const std::string& nomPart);
    void aplicaPresencia (Fitxa& f, std::vector<lector::CompasPresencia> p);   // 1.97
    /** 1.98.1: torna a posar les correccions a mà (parts, tempo, tonalitat, acords) d'una còpia de la biblioteca a les
        cançons d'ara que no les tenen (les parts i els acords es reubiquen pel temps). Torna quantes cançons. */
    int recuperaCorreccions (Biblioteca& actual, const Biblioteca& copia, bool nomesCompta = false);
    /** 1.101: ajuntar la biblioteca d'un altre ordinador d'en Roger (la del portàtil, la de la feina...). Cada cançó de
        «remota» es reconeix a «local» pel grup, el títol i la durada (els camins poden ser diferents). Si és a totes dues,
        en queda una: la que té més correccions a mà (o, si en tenen igual, la que s'ha analitzat més tard; si no, la
        d'aquí), i de l'altra s'hi afegeixen les correccions que no tingui (parts, tempo, tonalitat, acords), els estils i
        les etiquetes. Les que no hi són s'afegeixen si l'àudio és en aquest ordinador: el camí es troba amb el canvi de
        carpeta que fan les cançons reconegudes («existeix» diu si un fitxer hi és). */
    struct ResultatAjunta
    {
        int iguals = 0;          // a totes dues: es queda la d'aquí
        int dAlla = 0;           // a totes dues: es queda la de l'altre ordinador
        int afegides = 0;        // només hi eren a l'altre
        int noTrobades = 0;      // només hi eren a l'altre, i l'àudio no és en aquest ordinador
        int ambCorreccions = 0;  // cançons on s'han afegit correccions de l'altra
        std::vector<std::pair<std::string, std::string>> dadesACopiar;   // (camí a l'altre, camí aquí): les dades a copiar
    };
    ResultatAjunta ajunta (Biblioteca& local, const Biblioteca& remota, const std::function<bool (const std::string&)>& existeix);

    /** 1.108: quantes caselles té cada compàs de la bateria i el baix desats (16 de 4/4, 12 de 3/4 o de 12/8, 6 de 6/8...). */
    inline int casellesRitme (const Fitxa& f) { return std::clamp (f.tempsPerCompas, 2, 4) * (f.perTempsRitme == 3 ? 3 : 4); }
    /** 1.99: el compàs que ha de fer servir el Lector per a aquesta cançó: buit si el tria ell (no s'ha corregit a mà). */
    inline std::string compasForcat (const Fitxa& f) { return f.compasCorregit ? f.compas : std::string(); }
    /** El patró del baix d'una part de la fitxa, respecte dels seus acords («R - R - 5 - R 8»; buit si no n'hi ha). */
    std::string patroBaix (const Fitxa& f, const lector::Seccio& s);
    /** El patró de bateria d'una part de la fitxa (buit si no hi ha bateria). */
    lector::PatroBateria patroBateria (const Fitxa& f, const lector::Seccio& s);

    /** Canvia la tonalitat (correcció a mà) i torna a escriure els graus de les parts. */
    void corregeixTonalitat (Fitxa& f, int to, bool menor);
    /** Torna a calcular la progressió de cada part (després de canviar les parts a mà). */
    void recalculaProgressions (Fitxa& f);
    /** Canvia el tempo a mà (també serveix per al doble / la meitat). */
    void corregeixBpm (Fitxa& f, double bpm);

    /** Etiquetes que proposa el Lector a partir de l'anàlisi («canyera», «íntima», «lenta», «ràpida»…). */
    std::vector<std::string> etiquetesSuggerides (const Fitxa& f);
    /** Treu el «#», els espais de més i ho passa a minúscules: «#Canyera » → «canyera». */
    /** 1.69: si una seqüència d'acords és un cicle que es repeteix (Am F C G Am F C G...), quants acords té el cicle
        i quantes vegades es repeteix (de prop: s'hi admet algun acord diferent). Si no n'hi ha, {mida, 1}. */
    std::pair<size_t, int> cicleAcords (const std::vector<std::string>& acords);

    std::string netejaEtiqueta (const std::string& t);

    /** Els acords de la fitxa (nom), escrits segons la seva tonalitat. */
    std::string nomAcord (const Fitxa& f, const AcordDesat& a);
    /** Resum de text d'una cançó (per «Copia el resultat»: la prova de fiabilitat). */
    std::string resum (const Fitxa& f);

    /** El que se sap d'un estil a partir de les seves cançons (la «fitxa d'estil» que es va omplint).
        Pesos: una cançó revisada compta 1; sense revisar, 0,5; de referència, el doble. */
    struct EstadistiquesEstil
    {
        int cancons = 0, analitzades = 0, revisades = 0, referencies = 0;
        double bpmMin = 0, bpmMax = 0, bpmMitja = 0;
        double menors = 0;                                          // 0..1 (proporció en tonalitat menor)
        std::vector<std::pair<std::string, double>> etiquetes;      // les més freqüents
        std::vector<std::pair<std::string, double>> estructures;    // «Intro · Estrofa · Tornada …»
        std::map<std::string, std::vector<std::pair<std::string, double>>> progressions;   // part → «vi IV I V» → pes
        std::map<std::string, std::vector<std::pair<std::string, double>>> bateria;        // 1.34: part → patró de bateria (text) → pes
        int ambBateria = 0;                                         // cançons amb la bateria transcrita
        std::map<std::string, std::vector<std::pair<std::string, double>>> baix;           // 1.35: part → patró del baix → pes
        std::map<std::string, lector::EstadistiquesVeu> veu;                               // 1.43: part → com canta (sumat)
        int ambVeu = 0;
        // 1.44: per a la fitxa d'estil
        std::vector<std::pair<std::string, double>> tempos;                                // «120–129» → pes
        std::vector<std::pair<std::string, double>> tonalitats;                            // «A menor» → pes
        std::map<std::string, std::vector<std::pair<std::string, double>>> llargades;      // part → «8» (compassos) → pes
    };
    EstadistiquesEstil estadistiques (const Biblioteca& b, const std::string& estil);
    /** 1.43: com canta un grup (totes les seves cançons analitzades amb la veu), per part. */
    std::map<std::string, lector::EstadistiquesVeu> veuDelGrup (const Biblioteca& b, const std::string& grup);

    /** 1.44: la fitxa d'estil, element per element (el que el generador farà servir), amb el que en Roger hi ha marcat.
        Categories: «Tempo», «Tonalitat», «Estructura» i, per part, «Llargada», «Progressió», «Bateria», «Baix» i «Veu»
        (la veu només s'ensenya: no es marca). */
    struct ElementEstil
    {
        std::string categoria, part, text;
        double pes = 0.0;
        int preferencia = 0;       // +1 m'agrada, -1 no, 0 res
        bool marcable = true;
        std::string clau;          // «categoria|part|text»
    };
    std::vector<ElementEstil> elementsEstil (const Biblioteca& b, const std::string& estil);
    /** Marca un element d'un estil (+1, -1, o 0 per treure la marca). */
    void marcaPreferencia (Biblioteca& b, const std::string& estil, const std::string& clau, int valor);
    /** Canvia el nom d'un estil a les cançons, a la llista, als grups i a les preferències. */
    void reanomenaEstil (Biblioteca& b, const std::string& vell, const std::string& nou);

    // ---- 1.50 -------------------------------------------------------------------------------------------------------
    /** Corregeix un acord a mà: a totes les vegades que surt la part «part» (pel nom), els acords que es diuen «nomVell»
        (com a nomAcord) passen a ser «arrel» (0..11) «menor». Torna quants n'ha canviat. */
    int corregeixAcord (Fitxa& f, const std::string& part, const std::string& nomVell, int arrel, bool menor);

    /** Les etiquetes de la biblioteca que comencen per «inici» (sense «#», sense majúscules ni accents), les més
        fetes servir primer; no hi surten les que ja són a «jaHiSon». */
    std::vector<std::string> completaEtiqueta (const Biblioteca& b, const std::string& inici, const std::vector<std::string>& jaHiSon = {}, size_t maxim = 6);

    /** Importa les cançons analitzades d'una altra biblioteca (la d'un altre, o un estil exportat) amb l'origen «origen»
        («Alfredo»). Les que ja s'havien importat d'aquest origen s'actualitzen. Les que l'altre havia importat d'un tercer
        conserven el seu origen. Els estils nous s'afegeixen a la llista. Torna quantes n'ha importat. */
    int importa (Biblioteca& b, const Biblioteca& altra, const std::string& origen);
    /** Treu totes les cançons importades d'un origen. Torna quantes n'ha tret. */
    int treuOrigen (Biblioteca& b, const std::string& origen);

    /** 1.70: els estils per ordre alfabètic (sense fer cas de majúscules, accents, guions ni espais), l'arrel primer:
        Indie, Indie pop, Indie rock, Indie-folk... */
    void ordenaEstils (std::vector<std::string>& estils);
    /** Els orígens importats (sense repetir) i quantes cançons en té cadascun. */
    std::map<std::string, int> origens (const Biblioteca& b);
    /** Una biblioteca només amb les cançons analitzades d'un estil (per exportar-lo). */
    Biblioteca nomesEstil (const Biblioteca& b, const std::string& estil);

    /** 1.58: canvia el nom d'un grup a totes les seves cançons (si el nom nou ja existeix, s'ajunten; els estils del grup
        també). Torna quantes cançons ha canviat. */
    int reanomenaGrup (Biblioteca& b, const std::string& vell, const std::string& nou);
    /** 1.58: canvia el nom d'un disc (i, si cal, de grup) a totes les seves cançons. Torna quantes n'ha canviat. */
    int reanomenaDisc (Biblioteca& b, const std::string& grup, const std::string& disc, const std::string& grupNou, const std::string& discNou);

    std::string desa (const Biblioteca& b);
    std::optional<Biblioteca> llegeix (const std::string& json);
}
