#pragma once
// Mibase 1.75: els «músics» del Song Creator. Llegeix els estils de músic de Jammer Pro (fitxers .msty, de SoundTrek)
// i els desa en un format propi a l'ordinador d'en Roger (mai al repositori: són patrons comercials). Cada fitxer és
// un músic (bateria, baix, guitarra rítmica...) d'una «banda» (estil + variant: «Rock · 70's Rock 'n Roll») per a una
// part de la cançó (Intro, Groove 1, Fill 1, Groove 2, Ending...), amb un o més patrons alternatius.
//
// Els patrons estan escrits sobre un acord (sovint Do) a 120 divisions per temps. Cada nota diu com s'ha de moure quan
// canvia l'acord: fixa (bateria), pel grau de l'escala (la tercera, la setena...), cromàtica (es queda a la mateixa
// distància de l'arrel), nota d'un acord (una veu de l'acord) o «la tria el músic» (el baix hi posa l'arrel; un
// instrument d'acords hi toca l'acord sencer).

#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace mibase::musics
{
    constexpr int ticksTemps = 120;                  // divisions per temps (com Jammer)
    constexpr int ticksCompas = 4 * ticksTemps;      // un compàs de 4/4

    enum class Rol : uint8_t { Bateria = 0, Peca, Redobles, Baix, Ritme, Melodia, numRols };
    const char* nomRol (Rol r);

    enum class Tipus : uint8_t { Fixa = 0, Grau, Cromatica, VeuAcord, Lliure };

    struct Nota
    {
        int32_t tick = 0;       // dins del patró
        uint8_t nota = 60, vel = 100;
        uint16_t durada = 60;   // en ticks
        Tipus tipus = Tipus::Fixa;
    };

    struct Patro
    {
        int llargada = ticksCompas;   // en ticks
        int pes = 20;                 // com de sovint el tria el músic
        int arrel = 0;                // l'acord sobre el qual està escrit (0 = Do)
        std::vector<Nota> notes;
    };

    struct Music
    {
        std::string estil, variant, part, instrument;
        int numero = 1;
        Rol rol = Rol::Ritme;
        std::string veus;             // 1.76: com fa els acords sencers («Guitar (root+chord)», «keyboard (small)»...)
        std::vector<Patro> patrons;
    };

    /** 1.76: les formes d'acord de Jammer (.vt): per a un acord major i un de menor, unes quantes posicions reals. */
    struct Veu
    {
        int prioritat = 1;            // més alta = més plena (la que es prefereix)
        int base = 36, marge = 12;    // la nota greu (l'arrel) ha de caure entre base i base + marge
        std::vector<int> intervals;   // des de l'arrel: 0 7 12 16 19 24 (el Mi major de guitarra)
    };
    struct JocVeus
    {
        std::string nom;                           // «Guitar (root+chord)»
        int minima = 0;                            // la nota més greu de l'instrument (la guitarra: Mi2 = 40)
        std::vector<Veu> major, menor;
    };

    struct Biblioteca
    {
        std::vector<Music> musics;
        std::vector<JocVeus> veus;    // 1.76
    };

    /** 1.76: llegeix un fitxer de formes d'acord (.vt). El nom és el del fitxer sense l'extensió. */
    bool llegeixVt (const uint8_t* d, size_t n, const std::string& nom, JocVeus& v);
    /** 1.76: les notes d'un acord amb les formes del joc «nom» (o el de per defecte). Buit si no n'hi ha. */
    std::vector<int> notesAcord (const Biblioteca& b, const std::string& nom, int arrel, bool menor);
    /** 1.76: les transicions del baix de Jammer («-- Bass Medium Transitions.swing.jsty»): el que diu el nom.
        false si no és una transició. */
    bool esTransicio (const std::string& nomFitxer, std::string& velocitat, bool& swing);
    /** 1.76: llegeix un fitxer qualsevol de la carpeta de Jammer (.msty, .vt, transicions .jsty) i l'afegeix. */
    bool importa (const std::string& nomFitxer, const std::string& carpeta, const uint8_t* d, size_t n, Biblioteca& b);

    /** «Rock.70's Rock 'n Roll.Groove 1.Guitar.01.msty» → estil, variant, part, instrument i número. false si no ho sembla. */
    bool llegeixNom (const std::string& nomFitxer, Music& m);
    /** El paper del músic per la carpeta de Jammer («Drum Beats», «Bass Players»...). false si la carpeta no es coneix. */
    bool rolDeCarpeta (const std::string& carpeta, Rol& r);
    /** Llegeix el contingut d'un .msty (els patrons). Si «rolConegut» és fals, en dedueix el paper pel contingut. */
    bool llegeixMsty (const uint8_t* d, size_t n, Music& m, bool rolConegut);

    /** El format propi (text). */
    std::string desa (const Biblioteca& b);
    bool llegeix (const std::string& text, Biblioteca& b);

    /** La biblioteca carregada (la posa l'aplicació; es pot llegir des de qualsevol fil). */
    std::shared_ptr<const Biblioteca> actual();
    void posaActual (std::shared_ptr<const Biblioteca> b);

    // ---- Bandes ----
    struct Banda
    {
        std::string estil, variant;
        int tempsPerCompas = 4;
        std::vector<size_t> musics;   // índexs a Biblioteca::musics
        std::string clau() const { return estil + "|" + variant; }
        std::string nom() const;      // «Rock · 70's Rock 'n Roll»
        bool te (const Biblioteca& b, Rol r) const;
    };
    std::vector<Banda> bandes (const Biblioteca& b);
    /** 1.92: un músic de ritme que és una guitarra (no entra a cap banda: les guitarres les fa Mibase amb els seus patrons). */
    bool esGuitarra (const Music& m);
    /** Els estils i les variants que encaixen amb un paper de swing/blues: setenes de dominant. */
    bool esDominant (const std::string& estil);

    // ---- Tocar ----
    struct AcordCompas { int arrel = 0; bool menor = false; };
    struct Context
    {
        int to = 0; bool tonMenor = false;   // la tonalitat de la cançó (per triar les notes de l'escala)
        bool dominant = false;               // blues, funk, swing: la setena de l'acord major és la menor
        const Biblioteca* bib = nullptr;     // 1.76: per a les formes d'acord
    };
    struct NotaSona
    {
        int64_t tick = 0;      // des de l'inici del que es toca
        int nota = 60, vel = 100, durada = 60;
        Rol rol = Rol::Ritme;
        int grup = -1;         // 1.78: quin instrument de la proposta la toca (el fa servir el Creador)
    };

    /** 1.94.1: un interval (sobre l'arrel) a la nota de l'acord més propera (arrel, 3a, 5a). */
    int alAcord (int iv, int tercera);
    /** 1.94.1: unes notes d'acord (ordenades, sense repetides) que segur que porten l'arrel i la 3a: si en falta una, hi
        passa una nota que sobra (repetida en una altra octava o la 5a), o s'hi afegeix. */
    void completaAcord (std::vector<int>& notes, int arrel, int tercera);
    /** Les notes reals d'una nota del patró sobre un acord (una, o diverses si és un acord sencer). */
    void adapta (const Nota& n, int arrelPatro, Rol rol, const AcordCompas& a, const Context& c, std::vector<int>& notes,
                 const std::string& veus = {});
    /** Tria un dels patrons del músic segons el pes. -1 si no en té cap amb notes. */
    int triaPatro (const Music& m, std::mt19937& atzar);
    /** Toca el patró «p» del músic de «ini» a «fi» (ticks), repetit des d'«origen». «acord» diu l'acord de cada tick.
        «desDe»: el primer tick del patró que compta (per agafar només el final d'un redoble llarg). */
    void toca (const Music& m, int p, int64_t ini, int64_t fi, int64_t origen, const std::function<AcordCompas (int64_t)>& acord,
               const Context& c, float guany, std::vector<NotaSona>& out, int desDe = 0);
}
