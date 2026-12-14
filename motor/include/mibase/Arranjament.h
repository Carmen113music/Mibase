#pragma once
// Mibase 1.96: l'arranjament après de les teves cançons. De cada part d'una cançó analitzada (amb la bateria i el baix
// separats, i l'energia de cada compàs) en treu: com de forta és respecte de la resta de la cançó, si la bateria o el
// baix hi entren més tard o en surten abans d'acabar, si la banda fa un paró a l'últim compàs i si l'últim compàs fa
// una pujada cap a la part següent. Sumant les cançons que encaixen amb la petició, el Creador ho fa servir.
// Sense JUCE ni Windows: es prova sol.

#include "mibase/BibliotecaCancons.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace mibase::arranjament
{
    /** Els instruments que s'aprenen (1.97: també la veu i l'acompanyament, del mapa de qui toca a cada compàs). */
    enum Ins { InsBateria = 0, InsBaix, InsVeu, InsAcords, numIns };

    /** El que fa una cançó en una de les seves parts. */
    struct Seccio
    {
        std::string nom;                     // «Estrofa», «Tornada»...
        int ordre = 1;                       // la primera, la segona... d'aquest nom
        bool ultima = false;                 // l'última d'aquest nom (si n'hi ha més d'una)
        int compassos = 0;
        int nivell = -1;                     // 0 suau .. 3 màxima (respecte de la resta de la cançó); -1 = no se sap
        std::array<bool, numIns> dades {};   // se sap què fa l'instrument a tota la part
        std::array<int, numIns> entra {};    // compassos sense l'instrument a l'inici (== compassos: no hi toca gens)
        std::array<int, numIns> surt {};     // compassos sense l'instrument al final (abans de l'últim)
        bool potParo = false;                // es pot saber si hi ha paró (dades i una part darrere)
        int paro = 0;                        // a l'últim compàs, la bateria i el baix callen des de la setzena 4 o 8 (0 = no)
        bool potPujada = false;              // hi ha una part darrere
        bool pujada = false;                 // els dos últims compassos pugen (energia i caixa) cap a la part següent
        bool potAnticipa = false;            // 1.97: se sap si la veu entra abans de l'u (hi ha el compàs d'abans al mapa)
        int anticipa = 0;                    // 1.97: la veu comença al compàs d'abans, a aquesta setzena (8..14); 0 = no
    };

    /** Les parts d'una cançó analitzada (sense les de 2 compassos o menys; les seguides amb el mateix nom, juntes). */
    std::vector<Seccio> analitza (const cancons::Fitxa& f);

    /** La clau d'una part: «Tornada|1» (la primera), «Tornada|U» (l'última), «Tornada|2» (les del mig), «Tornada|*» (totes). */
    std::string clau (const std::string& nom, int ordre, bool ultima);

    /** El que fan les cançons de la petició en una part (sumat amb el pes de cada cançó). */
    struct Estadistica
    {
        int num = 0;                              // cançons
        double pes = 0.0;
        double nivell = 0.0, pesNivell = 0.0;     // mitjana ponderada
        std::array<double, numIns> pesDades {}, pesCalla {}, pesEntra {}, pesSurt {};
        std::array<std::vector<std::pair<double, double>>, numIns> fraccEntra, fraccSurt;   // (fracció de la part, pes)
        double pesPotParo = 0.0, pesParo = 0.0;
        std::map<int, double> paroPas;            // setzena → pes
        double pesPotPujada = 0.0, pesPujada = 0.0;
        double pesPotAnticipa = 0.0, pesAnticipa = 0.0;   // 1.97
        std::map<int, double> anticipaPas;                // setzena → pes
        std::vector<std::string> exemples;        // «Gun (Soundgarden)»
    };

    /** Totes les parts de totes les cançons amb pes > 0, per clau (també «Nom|*»). */
    std::map<std::string, Estadistica> apren (const cancons::Biblioteca& b, const std::vector<double>& pesos);

    /** La mediana ponderada d'una llista (fracció, pes). */
    double mediana (std::vector<std::pair<double, double>> v);

    /** Una fracció de la part en compassos, arrodonida a frases (de 4 si la part en té 8 o més; si no, de 2).
        Torna 0 si queda a l'inici, i com a màxim «compassos» (tota la part). */
    int aCompassos (double fraccio, int compassos);
}
