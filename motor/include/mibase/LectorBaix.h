#pragma once

#include "mibase/LectorBateria.h"
#include "mibase/LectorCancons.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

/** 1.35: la línia de baix a MIDI i la separació a trossos.
    - Baix: a partir de la pista de baix separada (Demucs) i dels temps del Lector, quina nota toca a cada setzena
      (YIN, una nota alhora) i on la torna a tocar. El patró de cada part s'escriu respecte de l'acord que sona:
      «R» = l'arrel, «5» = la quinta, «8» = l'octava, «3», «b7»…, «-» = la nota s'allarga, «.» = silenci.
    - Trossos: per anar més de pressa, només se separa la primera vegada de cada part (fins a 12 compassos, i l'últim
      compàs si n'és més llarga, pels redobles). Les altres vegades de la mateixa part fan servir aquells compassos. */
namespace mibase::lector
{
    // ---- Trossos ----------------------------------------------------------------------------------------------------
    struct Tros { int compasIni = 0, compasFi = 0; };   // [ini, fi) en compassos

    /** Els trossos que cal separar (en ordre i sense encavalcar-se). Sense parts, tota la cançó. */
    std::vector<Tros> trossosASeparar (const Analisi& a, int maxCompassos = 12);
    /** Per a cada compàs, de quin compàs separat s'han d'agafar les dades: ell mateix si és dins d'un tros, el mateix
        compàs de la primera vegada de la seva part si no (l'últim compàs, de l'últim), o -1 si no n'hi ha cap. */
    std::vector<int> origenDeCompassos (const Analisi& a, const std::vector<Tros>& trossos);
    /** Quan comença i acaba un compàs (segons). */
    double iniciDeCompas (const Analisi& a, int compas);

    /** Omple els compassos no separats amb les dades del seu origen (els que no en tenen queden com «buit»). */
    template <typename T>
    void ompleDesDelOrigen (std::vector<T>& perCompas, const std::vector<int>& origen, const T& buit)
    {
        const auto original = perCompas;
        for (size_t k = 0; k < perCompas.size() && k < origen.size(); ++k)
        {
            const int o = origen[k];
            perCompas[k] = (o >= 0 && (size_t) o < original.size()) ? original[(size_t) o] : buit;
        }
    }

    // ---- Baix -------------------------------------------------------------------------------------------------------
    struct CompasBaix
    {
        std::array<int8_t, 16> nota;    // nota MIDI de cada setzena (-1 = silenci)
        std::array<uint8_t, 16> atac;   // 1 = la nota s'hi toca (0 = s'allarga la d'abans)
        CompasBaix() { nota.fill (-1); atac.fill (0); }
        bool operator== (const CompasBaix& o) const { return nota == o.nota && atac == o.atac; }
    };

    /** Un compàs per cada compàs de l'anàlisi. «baix» és el baix sol, en mono, a «fs» Hz (22 050 va bé). */
    std::vector<CompasBaix> transcriuBaix (const float* baix, size_t n, double fs, const Analisi& a);
    /** La nota del baix (classe de to) que més sona a cada mig compàs, o -1 (per a milloraAmbBaix). */
    std::vector<int> baixPerMig (const std::vector<CompasBaix>& b, int tempsPerCompas = 4);

    /** 1.100: les notes del baix com a esdeveniments (segons), mirant cada dotzè de temps: així hi caben tant les
        setzenes com els tresets (6/8, 12/8, shuffle) i es poden tornar a posar a qualsevol graella sense tornar a analitzar. */
    struct NotaBaix { double ini = 0.0, fi = 0.0; int midi = 40; };
    std::vector<NotaBaix> notesBaix (const float* baix, size_t n, double fs, const Analisi& a);
    /** El patró del baix d'una part [ini, fi), per corxeres i respecte de l'acord: «R - R - 5 - R 8» (un compàs) o
        dos compassos separats per «|». Buit si no hi ha baix. */
    std::string patroBaix (const std::vector<CompasBaix>& b, const Analisi& a, int ini, int fi);
    /** El mateix, a partir dels acords d'una fitxa (arrel per mig compàs, -1 si no n'hi ha). */
    std::string patroBaix (const std::vector<CompasBaix>& b, const std::vector<int>& arrelPerMig, int ini, int fi,
                           int temps = 4, int perTemps = 4);   // 1.108: temps per compàs i caselles per temps (4 setzenes, 3 tresets)
    std::vector<int> arrelPerMig (const Analisi& a);

    // ---- 1.93: netejar la bateria i el baix extrets (es fa en fer-los servir; les dades desades no es toquen) ----
    /** El shaker (o una pandereta) que la xarxa ha pres per caixa: en un compàs amb molts cops de caixa, els que no són
        al 2 i al 4 i són més fluixos que els del 2 i el 4 passen al charles; si cap no és al 2 ni al 4 i són molts i
        iguals, tots. Els redobles de caixa (forts) es queden. */
    std::vector<Graella> bateriaNeta (const std::vector<Graella>& g);
    /** El baix quadrat amb la bateria: si a tota la cançó els atacs del baix cauen sistemàticament una setzena abans o
        després dels cops de bombo i caixa, es mou tot; i cada atac que cau just al costat d'un cop de bombo (o de caixa)
        on no n'hi ha cap es posa amb el cop. */
    std::vector<CompasBaix> baixQuadrat (const std::vector<CompasBaix>& b, const std::vector<Graella>& bat);
}
