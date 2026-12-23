#pragma once

#include "mibase/Projecte.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/** Els projectes al disc: carpeta, fitxer del projecte, diari d'evolució, còpies i noms de les preses.

    Estructura d'un projecte:
        <carpeta triada>/<Nom>/
            <Nom>.mibase        el projecte (JSON, text)
            Evolució.txt        diari del projecte, el més recent a dalt
            Àudios/             les gravacions: «Pista - presa 01.wav»
            Còpies/             còpies automàtiques del fitxer del projecte (les 10 últimes)

    Tots els textos (noms, camins) són UTF-8. Les hores les dona qui crida
    (així el motor no depèn del rellotge i es pot provar). */
namespace mibase
{
    namespace disc
    {
        inline const char* extensio = ".mibase";
        inline const char* carpetaAudios = "Àudios";
        inline const char* carpetaCopies = "Còpies";
        inline const char* fitxerEvolucio = "Evolució.txt";
        constexpr int maxCopies = 10;
        inline const char* carpetaDiaries = "Per dia";   // 1.131: dins de Còpies
        constexpr int maxDiaries = 30;

        /** Camí a partir d'un text UTF-8 (a Windows, amb accents, cal fer-ho així). */
        std::filesystem::path cami (const std::string& utf8);
        /** Text UTF-8 d'un camí. */
        std::string text (const std::filesystem::path& p);

        struct Validacio
        {
            bool correcte = false;
            std::string missatge;
        };

        /** Comprova que un nom serveixi per a una carpeta de Windows. */
        Validacio validaNom (const std::string& nom);

        /** Treu els caràcters que Windows no accepta en un nom de fitxer. */
        std::string netejaNom (const std::string& nom);

        struct Resultat
        {
            bool correcte = false;
            std::string error;
            std::filesystem::path fitxer;   // el .mibase
            std::vector<std::string> avisos;   // coses que no han anat del tot bé però no l'aturen
        };

        /** Carpeta del projecte (mare/nom). */
        std::filesystem::path carpetaDe (const std::filesystem::path& carpetaMare, const std::string& nom);

        /** Crea la carpeta, el fitxer, Àudios, Còpies i el diari. No trepitja res que ja existeixi. */
        Resultat creaProjecte (const std::filesystem::path& carpetaMare, const Projecte& projecte,
                               const std::string& araIso, const std::string& araText);

        /** Llegeix un .mibase. */
        std::optional<Projecte> llegeix (const std::filesystem::path& fitxer, std::string* error = nullptr);

        /** Desa el projecte. Si el fitxer ja hi era, abans en guarda una còpia a Còpies (com a molt 10).
            araPerNom: data per al nom de la còpia, que s'ha de poder ordenar («2026-11-03 094512»).
            ferCopia: false per no fer còpia aquesta vegada (l'estudi en fa una de tant en tant, no a cada canvi). */
        Resultat desa (const std::filesystem::path& fitxer, Projecte projecte,
                       const std::string& araIso, const std::string& araPerNom, bool ferCopia = true);

        /** 1.131: la còpia del dia: el projecte tal com estava la primera vegada que s'obre un dia, abans de tocar-hi res, a
            Còpies/Per dia/«Nom 23-12-2026.mibase». Se'n guarden les 30 últimes de cada projecte (o versió). */
        struct CopiaDiaria
        {
            std::filesystem::path fitxer;
            int dia = 0, mes = 0, any = 0;
            int hora = -1, minut = 0;   // hora >= 0: la que es fa sola just abans de tornar a un altre dia
        };
        /** La més recent primer. */
        std::vector<CopiaDiaria> copiesDiaries (const std::filesystem::path& fitxer);
        /** Fa la còpia d'avui si encara no hi és. Torna true si l'ha feta (error, només si no ha pogut). */
        bool copiaDelDia (const std::filesystem::path& fitxer, int dia, int mes, int any, std::string* error = nullptr);
        /** El projecte torna a ser el d'aquella còpia. El que hi havia es guarda abans com una còpia més, amb l'hora: si no es
            pot guardar, no es toca res. */
        Resultat tornaACopia (const std::filesystem::path& fitxer, const std::filesystem::path& copia,
                              int dia, int mes, int any, int hora, int minut);

        /** Camí d'un fitxer relatiu al projecte («Àudios/x.wav»). */
        std::filesystem::path camiRelatiu (const std::filesystem::path& carpetaProjecte, const std::string& relatiu);

        /** Nova versió a partir d'aquí (com una branca): un altre .mibase a la mateixa carpeta,
            que comparteix els àudios i el diari. */
        Resultat novaVersio (const std::filesystem::path& fitxerActual, const Projecte& projecte, const std::string& nomNou,
                             const std::string& araIso, const std::string& araText);

        /** Exporta el projecte: una carpeta nova dins «destiMare» amb el projecte i NOMÉS els àudios que fa servir,
            preparada per obrir-la en un altre ordinador. */
        Resultat recopila (const std::filesystem::path& carpetaProjecte, const Projecte& projecte,
                           const std::filesystem::path& destiMare, const std::string& araIso, const std::string& araText);

        /** Afegeix una línia al diari, a dalt de tot (sota el títol). */
        bool afegeixEvolucio (const std::filesystem::path& carpetaProjecte, const std::string& quan, const std::string& text);

        struct EntradaEvolucio
        {
            std::string quan, text;
        };

        /** Les entrades del diari, la més recent primer. */
        std::vector<EntradaEvolucio> llegeixEvolucio (const std::filesystem::path& carpetaProjecte, int maxim);

        /** Nom per a la propera presa d'una pista: «Guitarra - presa 01.wav», «… 02», etc. */
        std::string nomPresa (const std::filesystem::path& carpetaAudios, const std::string& nomPista);

        /** Quantes preses (.wav) hi ha a Àudios. */
        int comptaPreses (const std::filesystem::path& carpetaProjecte);

        /** És una carpeta de projecte (té un .mibase a dins)? */
        bool esCarpetaDeProjecte (const std::filesystem::path& carpeta);

        /** El .mibase d'una carpeta de projecte (o buit). */
        std::filesystem::path fitxerDe (const std::filesystem::path& carpetaProjecte);

        /** Quants projectes hi ha just a dins d'aquesta carpeta. */
        int comptaProjectes (const std::filesystem::path& carpeta);
    }
}
