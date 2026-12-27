#pragma once
// 0.29: guitarra — posicions d'acords al mànec i rasgueigs escrits com a notes MIDI normals.
// No és cap instrument: genera notes que després sonen amb el so que tingui la pista (sinte, samplejador o VST3).
#include "Harmonia.h"
#include "PartCanco.h"
#include "Baix.h"
#include "Piano.h"
#include "Projecte.h"
#include <array>
#include <string>
#include <vector>

namespace mibase::guitarra
{
    constexpr int numCordes = 6;
    /** Afinació normal, de la 6a corda (greu) a la 1a: E2 A2 D3 G3 B3 E4. */
    constexpr std::array<int, numCordes> afinacio { 40, 45, 50, 55, 59, 64 };

    /** Una posició al mànec: el trast de cada corda, de la 6a a la 1a (0 = a l'aire, -1 = no sona). */
    struct Posicio
    {
        std::array<int, numCordes> trast { -1, -1, -1, -1, -1, -1 };
        bool buida() const noexcept;
        /** Les notes que sonen, de la corda més greu a la més aguda. */
        std::vector<int> notes() const;
        /** «x32010» (amb trasts de dues xifres, separats per guions: «x-10-12-12-11-10»). */
        std::string text() const;
        bool operator== (const Posicio&) const = default;
    };
    /** Llegeix «x32010» (per a les proves i la taula d'acords oberts). */
    Posicio llegeixPosicio (const std::string& text);

    /** La posició de guitarra d'un acord dels pads: els acords oberts de sempre (C, G, D, Am, Em…) i, per a la resta,
        la posició més còmoda que es troba (celleta, màxim 4 dits i 4 trasts). La inversió del pad no compta (la guitarra
        té el seu ordre); la nota greu («C/E») sí. Buida si no se'n troba cap. */
    Posicio posicio (const harmonia::AcordPad& a);
    /** Les notes de la posició, de greu a aguda (si no n'hi ha, les del pad amb voicing tancat). */
    std::vector<int> notes (const harmonia::AcordPad& a);

    /** 0.49: com es toca l'acord a la guitarra. Oberts: la posició de sempre. Powerchords: fonamental i quinta
        a les cordes greus (0.49.1: sense l'octava) (sense tercera: Am i A donen el mateix A5). Octaves: fonamental i octava, greus (6a/5a corda)
        o una octava més amunt (4a/3a corda). */
    enum class Forma { Oberts = 0, Power = 1, OctavesGreus = 2, OctavesAgudes = 3 };
    inline constexpr int numFormes = 4;
    /** El text que es desa al bloc: "" (oberts), "power", "oct", "oct+". */
    std::string textForma (Forma f);
    Forma llegeixForma (const std::string& text);
    /** El nom per a la interfície: «Oberts», «Powerchords», «Octaves greus», «Octaves agudes». */
    const char* nomForma (Forma f);
    Posicio posicio (const harmonia::AcordPad& a, Forma f);
    std::vector<int> notes (const harmonia::AcordPad& a, Forma f);

    // ---- 0.61: posicions CAGED ----
    /** Una posició de l'acord al mànec i la forma CAGED d'on surt ('C', 'A', 'G', 'E', 'D'; 0 si no ve de cap,
        com la d'un acord amb una altra nota greu; a les powerchords i octaves, '6' '5' '4' '3' = la corda de la fonamental). */
    struct PosicioCaged { Posicio pos; char forma = 0; };
    /** Les posicions de l'acord pujant pel mànec, sense repetir: les cinc formes CAGED que es poden tocar (les dels
        acords oberts, moguts amb celleta; si un tipus d'acord no en té, la més còmoda a la mateixa zona del mànec).
        La de sempre (posicio()) hi és sempre. */
    std::vector<PosicioCaged> posicionsCaged (const harmonia::AcordPad& a, Forma f = Forma::Oberts);
    /** La posició «pas» passos amunt (+) o avall (−) des de la de sempre, en cicle (0 = la de sempre). */
    PosicioCaged posicioCaged (const harmonia::AcordPad& a, Forma f, int pas);

    // ---- 1.143: altres afinacions i celleta ----
    /** Com està afinada la guitarra d'una pista. A les Posicio, el trast 0 és la corda a l'aire (o a la celleta). */
    struct Afinat
    {
        int quina = 0;           // 0 normal, 1 Re obert (D A D F# A D)
        int celleta = 0;
        bool exacte = false;     // Re obert: d'entrada l'acord exacte; si no, el que deixa sonar cordes a l'aire
        bool normal() const noexcept { return quina == 0 && celleta == 0; }
        /** Les cordes a l'aire (amb la celleta), de la 6a a la 1a. */
        std::array<int, numCordes> cordes() const;
        bool operator== (const Afinat&) const = default;
    };
    inline constexpr int numAfinacions = 2;
    const char* nomAfinacio (int quina);          // «Normal», «Re obert (D A D F# A D)»
    Afinat afinatDe (const Pista& t);
    std::vector<int> notes (const Posicio& p, const Afinat& af);
    /** Les posicions de l'acord pujant pel mànec; «0» és la d'entrada (la que surt amb pas 0). */
    std::vector<PosicioCaged> posicions (const harmonia::AcordPad& a, Forma f, const Afinat& af, int* entrada = nullptr);
    PosicioCaged posicioPas (const harmonia::AcordPad& a, Forma f, int pas, const Afinat& af);
    std::vector<int> notes (const harmonia::AcordPad& a, Forma f, const Afinat& af, int pas = 0);
    /** Totes les notes de la posició són de l'acord, i hi són les que cal. */
    bool esExacta (const harmonia::AcordPad& a, const Posicio& p, const Afinat& af);
    /** La celleta que fa servir millor les cordes a l'aire en aquesta tonalitat (0..11; tònica 0 = Do). */
    int celletaProposada (int tonica, bool menor, int quina);
    /** La posició que toca un clip en un moment (ticks del clip). Diu si n'hi ha. */
    bool posicioA (const Projecte& p, const Pista& t, const Clip& c, long long tick, Posicio& pos, std::string& acord);

    // ---- Rasgueig ----
    enum class Cop { Res, Silenci, Avall, Amunt, MutAvall, MutAmunt };
    /** 0.32: com es toca el cop (a més de la direcció). */
    enum class Tecnica { Obert, Palm, Slap };           // Palm: apagat amb el palmell (so curt amb nota); Slap: cop sec percussiu
    enum class Abast { Totes, Baix, Aguts };             // (b) només la corda greu; (t) només les 4 agudes
    enum class Dit { Cap, P, P2, I, M, A, Pluck, PolzeAcord, Tap, Rasguejat };
    struct Pas
    {
        Cop cop = Cop::Res;
        bool accent = false;
        Tecnica tec = Tecnica::Obert;
        Abast abast = Abast::Totes;
        Dit dit = Dit::Cap;
        bool curt = false;       // «!»: staccato (s'apaga a un terç del pas)
        bool suau = false;       // «d» / «u» en minúscula: més fluix
        int lliure = 0;          // 0.49: «D5» «D6» «D7»: només fonamental i una nota més (quinta, sexta o setena menor,
                                 // la que marca el dit lliure als riffs de rock'n'roll). Cal que l'acord tingui la quinta
                                 // a la segona corda que sona (powerchords, Mi, La, Re oberts…); si no, és un cop normal.
        bool operator== (const Pas&) const = default;
    };
    /** 1.141.1: cap on va la mà, per ensenyar-ho: el polze sempre avall; índex, mitjà, anular i pessic, sempre amunt.
        (El so no en depèn: amb dits, cada nota ja se sap de quina corda és.) */
    inline Cop sentit (const Pas& p)
    {
        const bool amunt = p.dit == Dit::I || p.dit == Dit::M || p.dit == Dit::A || p.dit == Dit::Pluck;
        return p.dit == Dit::Cap || p.cop == Cop::Res || p.cop == Cop::Silenci ? p.cop : amunt ? Cop::Amunt : Cop::Avall;
    }
    /** Un ritme de rasgueig: una fila de passos iguals (corxeres o semicorxeres) que es repeteix. */
    struct Patro
    {
        std::string id, nom;
        long long pasTicks = 480;       // 480 = corxera, 240 = semicorxera; 0 = un sol rasgueig i prou
        std::vector<Pas> passos;
        std::string dibuix;             // per al menú: «↓ · ↓ ↑ · ↑ ↓ ↑»
        std::string grup;               // 0.32: submenú («Bàsics», «Pop, rock i indie»…)
        std::string compas = "4/4";     // 0.32: per al nom del menú
        double msCorda = 0.0;           // 0.32: retard entre cordes propi del patró (0 = el de les opcions)
        int crescendo = 0;              // 0.32: la força puja aquests punts al llarg del patró
        Forma forma = Forma::Oberts;    // 0.49: la forma d'acord que li escau (els de rock: powerchords o octaves)
        bool piano = false;             // 0.47: és un patró de piano (mibase::piano); aquí només hi ha el nom i el dibuix
        bool baix = false;              // 1.121: és un patró de baix (mibase::baix); aquí només hi ha el nom i el dibuix
        std::string de;                 // 0.53: un rasgueig propi desat com a variació d'aquest patró (id); buit = patró nou
    };
    /** 0.47: els patrons de piano, vistos com a patrons de la llista (nom, grup, dibuix). */
    const std::vector<Patro>& patronsPiano();
    /** 1.121: els patrons de baix (els de sèrie i els meus, sense les variacions pròpies), vistos com a patrons de la llista. */
    const std::vector<Patro>& patronsBaix();
    /** Una casella per paraula, separades per espais:
        «D» avall, «U» amunt («d» / «u»: fluix), «.» deixa sonar, «_» silenci, «X» / «x» nota morta (avall / amunt).
        Davant: «P» palm mute («PD», «PU»), «X» nota morta («XD», «XU»), «S» slap («S» o «SD»).
        Darrere: «>» accent, «!» curt, «(b)» només la corda greu, «(t)» només les agudes, «5» «6» «7» dit lliure.
        Dits: «[p]» polze (la greu), «[p2]» la segona greu, «[i]» «[m]» «[a]» les tres agudes, «[pc]» polze + acord,
        «[pl]» pluck de les tres agudes alhora, «[tap]» tapping (nota aguda), «[r]» rasgueado flamenc (4 dits). */
    std::vector<Pas> llegeixPassos (const std::string& text);
    const std::vector<Patro>& patrons();
    /** 1.119: els rasgueigs apresos per Mibase de les cançons de la biblioteca (grup «Après per Mibase…»). patrons()
        els porta al final. posaApresos els canvia (els punters a patrons d'abans deixen de valer). */
    const std::vector<Patro>& apresos();
    void posaApresos (std::vector<Patro> v, std::vector<Patro> variacions = {}, std::vector<piano::Patro> variacionsPiano = {});
    /** El patró amb aquest id (nullptr si no n'hi ha cap). */
    const Patro* patro (const std::string& id);

    struct Opcions
    {
        int vel = 90;               // força de base (1..127)
        double tempo = 120.0;       // per passar els mil·lisegons a ticks
        double msPerCorda = 7.0;    // retard entre corda i corda (si el patró no en porta un de propi)
        /** 0.32: variació (humanize), 0..1. Amb 0 sempre surt igual. Amb més, cada repetició canvia una mica:
            moments, força, cops fantasma de més, algun amunt que no hi és, rasgueigs que no agafen totes les cordes. */
        double variacio = 0.0;
        unsigned llavor = 1;        // la mateixa llavor dona la mateixa variació
        bool exacte = false;        // 1.134: la variació no afegeix ni treu cops (patrons retocats a mà)
        long long pasSo = 0;        // 1.134: el pas per a les durades (0 = el del patró)
    };
    /** Escriu el rasgueig d'un acord: «cordes» són les notes de greu a aguda. Les notes surten en ticks des de 0 i
        no passen de «durada». Avall: totes les cordes, de greu a aguda, la greu més forta. Amunt: només les 4 agudes,
        d'aguda a greu, més fluix. Cada corda sona fins que es torna a tocar, s'apaga (cop apagat o silenci) o s'acaba
        la durada. */
    std::vector<Nota> rasgueja (const std::vector<int>& cordes, const Patro& p, long long durada, const Opcions& o);
    // ---- 0.40: editor de rasgueigs, rasgueigs propis i blocs de patró ----
    /** El contrari de llegeixPassos: el text d'una fila de passos. */
    std::string textPassos (const std::vector<Pas>& v);
    /** El dibuix amb fletxes («↓ · ↓ ↑») d'una fila de passos. */
    std::string dibuixPassos (const std::vector<Pas>& v);
    inline constexpr const char* grupPropis = "Els meus rasgueigs";
    /** Els rasgueigs que ha fet l'usuari (id «propi:<nom>»). patro() també els troba. */
    const std::vector<Patro>& propis();
    void posaPropis (std::vector<Patro> v);
    Patro fesPropi (const std::string& nom, const std::string& compas, long long pasTicks, const std::vector<Pas>& passos,
                    Forma forma = Forma::Oberts, const std::string& de = {});
    /** 0.53: els rasgueigs propis desats com a variació del patró «arrel». */
    std::vector<const Patro*> variacionsPropies (const std::string& arrel);
    /** 0.53: el patró d'on ve un id: «folk~tornada~ple» → «folk»; una variació pròpia → el seu patró. */
    std::string arrelDe (const std::string& id);
    /** 0.53: la part de la cançó d'un id («folk~tornada~ple» → Tornada); l'original si no en porta. */
    PartCanco partDe (const std::string& id);
    /** 0.53: l'id de la part de la cançó d'un patró («folk», Tornada → «folk~tornada»). */
    std::string idPart (const std::string& arrel, PartCanco v);
    /** Per desar-los en un fitxer (JSON) i tornar-los a llegir. */
    std::string textPropis (const std::vector<Patro>& v);
    std::vector<Patro> llegeixPropis (const std::string& json);

/** 0.41: tres variacions d'un rasgueig, fetes pas a pas (més ple, més buit, amb notes mortes). Només les que
        surten diferents de l'original. */
    std::vector<Patro> variacions (const Patro& p);
    /** 0.51: la variació per a una part de la cançó (id «<id>~estrofa»…; l'original torna el mateix patró).
        Estrofa: més buit i suau · Pre-tornada: corxeres avall que empenyen i pugen · Tornada: ple, amb els temps 2 i 4
        marcats · Pont: un cop a cada mig compàs, deixant sonar. Als patrons de piano, la de piano::variacioPart. */
    Patro variacioPart (const Patro& p, PartCanco v);

    // ---- 0.45: el màstil de la guitarra virtual ----
    struct LlocMastil { int corda = 0; int trast = 0; int to = 0; };   // corda 0 = la sisena (la greu); trast 0 = a l'aire
    /** On es tocarien aquestes notes (les que sonen alhora) en una guitarra amb l'afinació normal. */
    std::vector<LlocMastil> alMastil (std::vector<int> tons, const Afinat& af = {});

    // ---- 0.41: blocs de patró que llegeixen els acords ----
    struct Tram { long long ini = 0, fi = 0; std::string acord; bool fix = false;   // fix (0.48): fixat a mà al clip
                  int pas = 0; };   // 0.61: inversió (piano) o posició CAGED (guitarra) del compàs (Clip::veus)
    /** 0.48: fixa un acord en un tros d'un clip que segueix la pista d'Acords (mana sobre el de la pista). */
    int posaAcordFix (Clip& c, AcordClip a);
    /** Treu els acords fixos que toquen [ini, fi). Diu si n'ha tret cap. */
    bool treuAcordsFixos (Clip& c, long long ini, long long fi);
    /** Els acords que valen per a un clip, en ticks del clip i per ordre: els de la pista d'Acords si la pista
        la segueix; si no, els que s'hi han posat a mà. 0.61: els compassos amb una disposició pròpia (Clip::veus) surten
        en un tram a part amb el seu «pas». */
    std::vector<Tram> acordsDe (const Projecte& p, const Pista& t, const Clip& c);
    BlocPatro blocDe (const Patro* p, long long ini, long long dur, double variacio, unsigned llavor, int vel);
    Patro patroDeBloc (const BlocPatro& b);
    /** Les notes d'un bloc amb aquests acords (ticks del clip). El rasgueig no torna a començar a cada acord:
        segueix el seu ritme i canvia de notes on canvia l'acord. On no hi ha acord, silenci. */
    std::vector<Nota> notesBloc (const BlocPatro& b, const std::vector<Tram>& acords, double tempo, const Afinat& af = {});
    /** Torna a escriure les notes d'un bloc (treu les que comencen dins seu i talla les que hi entren sonant).
        Torna si ha canviat alguna cosa. */
    bool escriuBloc (Clip& c, int quin, const std::vector<Tram>& acords, double tempo, const Afinat& af = {});
    /** 0.47: el pedal (CC64) d'un bloc de piano amb aquests acords (ticks del clip). Buit si no és de piano. */
    std::vector<EventMidi> pedalBloc (const BlocPatro& b, const std::vector<Tram>& acords);
    /** Posa un bloc: els que trepitja s'escurcen o desapareixen, i les notes d'aquell tros s'esborren (les noves
        les escriu actualitza). Torna'n l'índex. */
    int posaBloc (Clip& c, BlocPatro b);
    void treuBloc (Clip& c, int quin, bool ambNotes);
    /** 1.134: els passos del rasgueig d'un bloc que cauen a [ini, ini + dur) (ticks del clip), començant pel d'«ini». */
    std::vector<Pas> passosTram (const BlocPatro& b, long long ini, long long dur);
    /** 1.134: canvia un sol cop del rasgueig, només al compàs [ini, ini + dur): el bloc es parteix si és més llarg. «tick»: on
        és el cop (ticks del clip); si cau entre dos passos, els passos d'aquell compàs es parteixen (fins a semicorxeres).
        Torna el bloc on ha quedat, o −1 si no es pot (amb cadenat o no és de guitarra). */
    int canviaCop (Clip& c, int quin, long long ini, long long dur, long long tick, const Pas& nou);
    /** 0.61: canvia el pas d'un compàs ([ini, ini + dur), ticks del clip). Torna el pas nou. Amb maxAbs > 0, el pas
        no passa de ±maxAbs (0.62.1: el piano no surt del teclat). */
    int mouVeu (Clip& c, long long ini, long long dur, int delta, int maxAbs = 0);
    /** 0.61: el pas d'un compàs (0 si no en té). */
    int veuDe (const Clip& c, long long ini);
    /** 0.61: torna el compàs a la disposició original. */
    void treuVeu (Clip& c, long long ini);
    /** Posa un acord a mà al clip (els que trepitja s'escurcen o desapareixen). */
    int posaAcord (Clip& c, AcordClip a);
    void treuAcord (Clip& c, int quin);
    /** Reescriu les notes de tots els blocs que no estan fixos, a tot el projecte. Es crida després de cada canvi:
        així, canviar un acord a la pista d'Acords (o encendre «segueix els acords») posa les notes bones. Torna si
        ha canviat alguna cosa. */
    bool actualitza (Projecte& p);
    /** Després d'un retoc a mà al Piano Roll: els blocs de «despres» amb notes diferents de les d'«abans» queden
        fixos. Torna quants. */
    int marcaEditats (Clip& despres, const Clip& abans);

    /** Posa les notes al clip a partir de «ini» (ticks del clip). Retorna els índexs de les notes noves. */
    std::vector<int> afegeix (Clip& c, const std::vector<Nota>& notes, long long ini);
}
