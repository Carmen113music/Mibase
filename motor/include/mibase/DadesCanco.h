#pragma once

#include "mibase/EscoltaCops.h"
#include "mibase/LectorAcomp.h"
#include "mibase/LectorAltres.h"
#include "mibase/LectorBaix.h"
#include "mibase/LectorBateria.h"
#include "mibase/LectorCancons.h"
#include "mibase/LectorPresencia.h"
#include "mibase/LectorVeu.h"
#include "mibase/XarxaBateria.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

/** 1.66: tot el que el Lector ha sentit d'una cançó, temps a temps (unes desenes de kB). Amb això es tornen a fer els
    compassos, els acords, la bateria, el baix i la veu en un moment, sense tornar a escoltar ni separar res: per
    exemple quan en Roger mou l'u. Es fa servir també a la primera anàlisi, així que el resultat és idèntic. */
namespace mibase::lector
{
    /** 1.147: amb quin separador s'ha fet l'anàlisi. Amb el BS-RoFormer, la guitarra i el piano surten prou nets per
        aprendre'n per separat (amb el Demucs, tot és a «l'acompanyament»). */
    enum Separador : uint8_t { SepDemucs = 0, SepRoformer = 1 };
    enum Sol { SolGuitarra = 0, SolPiano, numSols };
    /** El que s'ha sentit de la pista d'un sol instrument: cops i nivell per setzenes, i què fa (rasgueig, arpegi, riff...). */
    struct PistaSola
    {
        std::vector<uint8_t> atac, nivell;
        EscoltaAltres escolta;
        bool buida() const { return atac.empty(); }
    };

    struct DadesCanco
    {
        Escoltat escoltat;
        std::vector<std::array<float, 13>> acomp;   // les notes de l'acompanyament separat, per temps (12 + energia)
        std::vector<uint8_t> acompValid;            // per temps: 1 si és separat de debò (0: copiat d'una altra part)
        std::vector<int8_t> baixNota;               // el baix separat, per setzenes (4 per temps; -1 = silenci)
        std::vector<uint8_t> baixAtac, baixValid;
        std::vector<std::array<uint8_t, numCarrilsXarxa>> bateria16;   // la bateria, per setzenes (si no hi ha la xarxa)
        std::array<std::vector<std::pair<double, float>>, numClassesXarxa> cops;   // els cops de la xarxa (segons, força)
        std::vector<NotaVeu> veu;
        bool graellaDeBateria = false, separada = false;
        std::vector<uint8_t> acompAtac, acompNivell;   // 1.92: l'acompanyament separat, per setzenes (cops i nivell)
        // 1.97: el nivell de cada instrument separat, per setzenes (buit = no n'hi ha), i quins temps s'han separat de debò
        std::array<std::vector<uint8_t>, numFontsPresencia> font16;
        std::vector<uint8_t> fontValid;
        // 1.100: el baix com a notes i els cops de la guitarra, el piano i la resta, en segons: no depenen de la graella,
        // així que amb aquestes dades es poden fer ritmes en tresets (6/8, 12/8) o de 3 temps sense tornar a analitzar
        std::vector<NotaBaix> baixNotes;
        std::array<std::vector<std::pair<double, float>>, numFontsPresencia> copsFont;
        // 1.104: què fa l'acompanyament (guitarres, sintes i teclats) cada 25 ms i les notes de la línia d'un sol
        // instrument (riffs i leads), en segons: el paper de cada compàs es torna a fer sense escoltar res
        EscoltaAltres altres;
        // 1.147: la guitarra i el piano, cadascun pel seu compte (buits amb el Demucs)
        uint8_t separador = SepDemucs;
        std::array<PistaSola, numSols> sols;
        guitarra::EscoltaCops copsGuitarra;   // 1.148: per aprendre'n els ritmes i els arpegis de cada part
        bool teEsdeveniments() const;
    };

    /** 1.147: un instrument sol, compàs a compàs. Els compassos on no toca (o només s'hi sent una resta molt fluixa dels
        altres instruments) són a zero i amb el paper «calla». */
    struct SolPerCompas { std::vector<CompasAcomp> compassos; std::vector<char> papers; };

    struct Reconstruccio
    {
        Analisi analisi;
        std::vector<Graella> bateria;
        std::vector<CompasBaix> baix;
        std::map<std::string, EstadistiquesVeu> veu;
        std::vector<CompasAcomp> acomp;   // 1.92: per compàs (com la bateria), si hi ha l'acompanyament separat
        std::vector<CompasPresencia> presencia;   // 1.97: qui toca a cada compàs (buit si les dades no en tenen)
        std::vector<std::array<float, 3>> dbAltres;   // 1.135: per compàs, el nivell (dB) de la guitarra, el piano i la resta; −999 = no separat
        std::array<SolPerCompas, numSols> sols;   // 1.147: la guitarra i el piano (buits si no s'han separat bé)
    };

    /** 1.67: a partir d'un moment de la cançó (l'inici d'una part), l'u es mou «temps» temps (+ més tard, − més aviat).
        El compàs d'abans absorbeix la diferència (es fa més curt o més llarg) i la resta de la cançó no es toca. */
    struct AjustU
    {
        double segons = 0.0;
        int temps = 0;
        /** 1.88: una «àncora» (bandereta de l'u): l'u que era a «segons» passa a ser exactament a «cap» (segons). Entre
            dues àncores els temps s'estiren o s'arronsen; abans de la primera i després de l'última es mouen igual. -1: no ho és. */
        double cap = -1.0;
        /** 1.146: «aquí torna a començar l'u» (mig compàs de més, un temps mort): el que hi ha des de l'últim u queda en un
            compàs a part i, a partir d'aquest moment, els compassos segueixen al mateix tempo. -1: no ho és. */
        double tall = -1.0;
    };

    /** Els compassos de tot plegat, amb l'u mogut «desplacament» temps respecte del que es va trobar (a tota la cançó)
        i els ajustos de l'u de cada part. */
    Reconstruccio reconstrueix (const DadesCanco& d, int desplacament, const std::vector<AjustU>& ajustos = {});
    /** 1.102: el tempo doblat (factor 2, «x2») o a la meitat (0,5, «/2»; també 4 i 0,25): els temps es refan (a la
        meitat, un de cada dos; al doble, un de nou entre cada dos) i tot el que s'ha sentit s'hi reparteix. */
    void canviaTempo (DadesCanco& d, double factor);
    /** El que s'ha sentit als temps «T», repartit als temps «U». */
    DadesCanco ambTempsNous (const DadesCanco& d, const std::vector<double>& T, const std::vector<double>& U);
    /** Les dades amb els temps refets segons els ajustos (la fase ja hi inclou «desplacament»). */
    DadesCanco ambAjustos (const DadesCanco& d, int desplacament, const std::vector<AjustU>& ajustos);

    /** Passa una llista de compassos (16 setzenes cadascun, a partir del temps «t0») a setzenes de tota la cançó, i a l'inrevés. */
    void compassosASetzenes (const std::vector<CompasBaix>& c, int t0, size_t numTemps, std::vector<int8_t>& nota, std::vector<uint8_t>& atac,
                             int tempsPerCompas = 4);
    void compassosASetzenes (const std::vector<Graella>& c, int t0, size_t numTemps, std::vector<std::array<uint8_t, numCarrilsXarxa>>& s,
                             int tempsPerCompas = 4);

    /** Arrodoneix els nombres a 16 bits (com es desen: ocupa la meitat) perquè el que es fa ara i el que es farà amb el
        fitxer siguin idèntics. desa() ja ho fa; s'ha de cridar abans de reconstrueix() a la primera anàlisi. */
    void arrodoneix (DadesCanco& d);
    void arrodoneix (Escoltat& e);
    float arrodoneix16 (float x);

    std::string desa (const DadesCanco& d);
    std::optional<DadesCanco> llegeixDades (const std::string& bytes);
}
