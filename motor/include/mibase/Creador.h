#pragma once
// Mibase 1.47: el Song Creator, primera versió. A partir d'una frase («una cançó rollo indie español, força canyera, que
// soni a himne d'estadi, amb una intro íntima de piano i veus») i de la biblioteca de cançons analitzades, proposa
// l'esquelet d'una cançó: tempo, tonalitat, estructura i acords de cada part. No fa servir IA: busca paraules conegudes
// (estils, etiquetes i sinònims) i fa servir les cançons que hi encaixen, amb més pes les que tenen les etiquetes
// demanades, les revisades i les de referència, i el que en Roger ha marcat a la fitxa d'estil.

#include "mibase/BibliotecaCancons.h"
#include "mibase/Bateria.h"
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
    };

    struct Peticio
    {
        std::vector<std::string> estils;                 // estils de la biblioteca trobats a la frase
        std::vector<std::pair<std::string, double>> etiquetes;   // etiqueta → -1 (que no ho sigui) .. +1 (molt)
        std::map<std::string, PeticioPart> parts;        // «Intro» → ...
        double tempo = 0.5;                              // 0 = el més lent de l'estil .. 1 = el més ràpid
    };

    /** Treu de la frase els estils, les etiquetes (amb sinònims en català, castellà i anglès) i el que es demana per part. */
    Peticio interpreta (const std::string& frase, const cancons::Biblioteca& b);

    /** Quantes cançons analitzades tenen l'etiqueta. */
    int quantesAmb (const cancons::Biblioteca& b, const std::string& etiqueta);

    /** El pes de cada cançó per a la petició (0 = no compta). */
    std::vector<double> pesos (const cancons::Biblioteca& b, const Peticio& p);

    /** 1.57: el ritme d'una part: un compàs de bateria i de baix d'una cançó de la biblioteca (de la mateixa part i d'un
        tempo semblant). El baix es desa en semitons sobre l'arrel de l'acord, perquè segueixi els acords nous. */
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
        Ritme ritme;                             // 1.57
    };

    struct Proposta
    {
        double bpm = 120.0, bpmMin = 90.0, bpmMax = 150.0;
        int to = 0; bool menor = false;
        std::vector<Part> parts;
        bool cadenatTempo = false, cadenatTon = false, cadenatEstructura = false;
        int cancons = 0;                         // cançons que hi han contribuït
        std::string avis;                        // si n'hi ha massa poques, etc.
    };

    /** Una proposta nova (el que té cadenat, de «abans», es manté). */
    Proposta proposa (const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar, const Proposta* abans = nullptr);

    // El dau de cada element (respecten la resta)
    void tornaTempo (Proposta& r, const cancons::Biblioteca& b, const Peticio& p);       // segons p.tempo (no és a l'atzar)
    void dauTonalitat (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    void dauEstructura (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    void dauAcords (Proposta& r, size_t part, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    /** Torna a escriure els acords de totes les parts en la tonalitat de la proposta (després de canviar-la). */
    void reescriuAcords (Proposta& r);

    /** 1.57: un altre ritme (bateria i baix) per a les parts que es diuen com la «part» (si no tenen cadenat). */
    void dauRitme (Proposta& r, size_t part, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar);
    /** L'arrel (0..11) i si és menor d'un grau («bVII», «vi») en una tonalitat. false si no s'entén. */
    bool arrelDeGrau (const std::string& grau, int to, int& arrel, bool& menorAcord);
    /** Els graus que es poden triar per canviar un acord a mà: primer els de la tonalitat, després la resta. */
    std::vector<std::string> grausPerTriar (bool tonMenor);

    /** «bVII» en Re major → «C». Buit si no s'entén. */
    std::string acordDeGrau (const std::string& grau, int to, bool tonMenor);
    /** Els noms de les parts que es poden afegir a l'estructura. */
    const std::vector<std::string>& nomsDeParts();

    /** 1.57: la proposta sonant (bateria, baix i acords), estèreo a «fs». «part» = -1: tota la cançó; si no, només aquesta. */
    std::shared_ptr<bateria::Mostra> sonaProposta (const Proposta& r, int part, double fs);
}
