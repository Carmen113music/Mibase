#pragma once
#include "mibase/DadesCanco.h"
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

/** 1.135: el ritme d'una part només quan es veu clar que el fa un sol instrument (idea d'en Roger). No es fa cap mitjana de
    compassos diferents: s'agafa el ritme que es repeteix igual. Si no és clar, no n'hi ha.
    Amb el separador de 6 instruments se sap quin sona (la guitarra, el piano o la resta). Amb el de 4 (la targeta gràfica)
    tot és a «altres»: s'hi busca que els cops siguin nets, que es repeteixin i que tots tinguin el mateix registre. */
namespace mibase::lector
{
    constexpr int versioRitmesClars = 2;   // si canvia la manera de mirar-ho, les cançons es tornen a revisar
    struct RitmeClar
    {
        EstadistiquesAcomp e;    // només dels compassos que fan aquest ritme, i només els seus cops
        char instrument = '?';   // 'g' guitarra · 'p' piano · '?' un de sol, però no se sap quin (separador de 4)
    };
    using Seccions = std::vector<std::pair<std::string, std::pair<int, int>>>;
    /** Com d'exigent és. Els valors d'aquí són els que es fan servir; l'informe (1.139) en prova d'altres. */
    struct CriterisRitme
    {
        bool nomesAcords = true;     // només compassos de rasgueig o de powerchords
        double dbMes = 12.0;         // quant ha de passar els altres l'instrument que mana (separador de 6)
        double semblanca = 0.8;      // com s'han d'assemblar dos compassos per ser el mateix ritme
        double salt = 0.2;           // distància entre el cop més fluix i el soroll més fort
        int dolents = 1;             // cops que poden no quadrar en un compàs
        double repetitCurt = 0.5, repetit = 0.4;   // quina part dels compassos que sonen l'han de fer (menys de 4 / 4 o més)
        bool plens = false;          // també negres, corxeres o setzenes seguides
        bool registre = true;        // tots els cops del mateix registre
    };
    /** Fins on arriba una part: l'etapa on s'atura (Bo = s'aprèn). */
    enum class EtapaRitme { Calla, NoAcords, MesDUn, NoRepeteix, NoNet, PocRepetit, Ple, Registre, Bo };
    struct MiradaPart
    {
        std::string part;
        EtapaRitme etapa = EtapaRitme::Calla;
        int sonen = 0, ambPaper = 0, sols = 0;   // compassos: que sonen, de rasgueig, i d'un sol instrument
        std::map<char, int> papers;
        std::vector<double> semblances;          // de cada compàs, la del que més s'hi assembla
        double salt = -1.0, repetit = -1.0, registre = -1.0;   // -1: no hi ha arribat
        uint16_t cops = 0;
    };
    std::map<std::string, RitmeClar> ritmesClars (const DadesCanco& d, const Reconstruccio& r, const Seccions& seccions,
                                                  const CriterisRitme& cr = {}, std::vector<MiradaPart>* mirades = nullptr);

    /** 1.139: per què no s'aprèn el ritme de les cançons. Es va omplint cançó a cançó i en surt un text per copiar. */
    class InformeRitmes
    {
    public:
        void senseDades() { ++cancons; ++noDades; }
        void afegeix (const std::string& titol, const DadesCanco& d, const Reconstruccio& r, const Seccions& seccions);
        std::string text() const;
    private:
        int cancons = 0, noDades = 0, noAcomp = 0, noQuatre = 0, noPapers = 0, de6 = 0, de4 = 0;
        std::map<int, int> etapaCanco, etapaPart;
        std::map<char, int> papers;
        std::vector<double> semblances, salts, repetits, registres;
        std::vector<int> proves;                 // cançons que en tindrien amb cada prova
        std::map<uint16_t, int> ritmesMig, ritmesTot;   // els ritmes que sortirien afluixant una mica / del tot
        std::vector<std::string> exemples;
    };
}
