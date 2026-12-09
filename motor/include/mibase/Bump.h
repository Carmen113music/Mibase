#pragma once

#include "mibase/ContextMusical.h"
#include "mibase/Instrument.h"

#include <array>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

/** 1.90: «BUMP (Mibase)», efecte intern («intern:bump»): bombeig, trèmolo, gate rítmic i autopan amb una corba dibuixada.

    La corba és un cicle que es repeteix al tempo de la cançó (divisió: de 4 compassos a 1/32, amb punts i tresets).
    Cada punt té dues nanses Bézier (entrada i sortida) que fan la forma del tram; les nanses no poden sortir del seu
    tram, perquè la corba no torni mai enrere en el temps. L'eix vertical va del volum mínim (0) al màxim (1), en guany
    lineal: el mínim pot ser silenci.

    Sincronia: la posició del cicle es calcula a cada bloc a partir d'on és la cançó (segons) i del mapa de tempo
    (ContextMusical), no se suma bloc a bloc: no es desplaça mai, ni en canviar el tempo, ni en aturar i tornar a tocar.
    Aturat, el cicle continua lliure (per sentir-lo amb l'entrada en directe).

    Fils: la corba es dibuixa a la interfície; posaCorba() en fa una taula (4096 valors) i la passa al fil d'àudio per
    tres buffers sense bloqueig. El fil d'àudio només llegeix la taula: cap memòria, cap espera. */
namespace mibase::bump
{
    inline constexpr const char* idPlugin = "intern:bump";
    inline constexpr const char* nomPlugin = "BUMP (Mibase)";

    // ---- Divisions (el llarg del cicle) ----
    int numDivisions();
    const char* nomDivisio (int i);
    double divisioEnNegres (int i);
    int divisioPerNom (const std::string& nom);   // -1 si no hi és

    enum Param : int { Div, Maxim, Minim, Quantitat, Suavitat, DesfaseLR, numParams };
    struct InfoParam
    {
        const char* clau;
        const char* nom;
        float mn, mx, def;
        bool enter;
        const char* ajuda;
    };
    const InfoParam& info (int p);
    std::string textValor (int p, float v);
    constexpr float silenciDb = -60.0f;   // el mínim de l'escala: a -60 dB, silenci total

    // ---- La corba ----
    struct Punt
    {
        double x = 0.0;            // 0..1 dins del cicle
        double y = 0.0;            // 0 = volum mínim, 1 = màxim
        double inX = 0.0, inY = 0.0;    // nansa d'entrada (relativa al punt; inX <= 0)
        double outX = 0.0, outY = 0.0;  // nansa de sortida (relativa al punt; outX >= 0)
    };
    struct Corba
    {
        std::vector<Punt> punts;   // ordenats per x; com a mínim 2. El cicle continua de l'últim al primer
        /** Ordena, limita els valors i deixa cada nansa dins del seu tram. */
        void normalitza();
        /** El valor (0..1) a la posició x (0..1) del cicle: avalua els trams Bézier. */
        double valor (double x) const;
        std::string text() const;
        bool llegeix (const std::string& s);
        static Corba perDefecte();   // un bombeig clàssic
    };

    struct Preset { std::string nom, categoria, descripcio, estat; };
    const std::vector<std::string>& categories();
    const std::vector<Preset>& presetsFabrica();
    class BibliotecaPresets
    {
    public:
        std::vector<Preset> usuari;
        std::vector<std::string> favorits;
        bool carrega (const std::filesystem::path& fitxer);
        bool desa (const std::filesystem::path& fitxer) const;
        void desaPreset (const Preset& p);
        bool esborra (const std::string& nom);
        bool reanomena (const std::string& nom, const std::string& nou);
        bool mou (const std::string& nom, const std::string& carpeta);
        const Preset* busca (const std::string& nom) const;
        std::vector<std::string> carpetes() const;
        static std::string clauFabrica (const std::string& nom) { return "f:" + nom; }
        static std::string clauUsuari (const std::string& nom) { return "u:" + nom; }
        bool esFavorit (const std::string& clau) const;
        void commutaFavorit (const std::string& clau);
        std::string nomLliure (const std::string& base) const;
    };

    struct Mesures
    {
        std::atomic<float> fase { 0.0f };          // on és el cicle ara (0..1), per a l'indicador
        std::atomic<float> faseR { 0.0f };         // el canal dret (amb el desfase L/R)
        std::atomic<float> guany { 1.0f };         // el guany d'ara (lineal, canal esquerre)
        std::atomic<float> entrada { 0.0f }, sortida { 0.0f };
        std::atomic<bool> sonant { false };
        static constexpr int numOna = 256;        // l'ona de l'entrada dins del cicle (per dibuixar-la darrere la corba)
        std::array<std::atomic<float>, numOna> ona {};
    };

    class Bump : public EfecteIntern
    {
    public:
        static constexpr int midaTaula = 4096;
        Bump();
        void prepara (double fs, int maxBloc) override;
        void processa (float* L, float* R, int n) noexcept override;

        int numParametres() const override { return numParams; }
        InfoParametre infoParametre (int i) const override;
        void posaParametre (int i, float v01) noexcept override;
        float parametre (int i) const noexcept override;
        std::string textParametre (int i, float v01) const override;
        static float normal (int p, float v) noexcept;
        static float deNormal (int p, float v01) noexcept;

        void posa (int p, float v) noexcept;
        float valor (int p) const noexcept;
        std::string estat() const override;
        void posaEstat (const std::string& s) override;
        void buida() noexcept override { demanaBuidar.store (true); }

        /** Fil de la interfície. */
        void posaCorba (const Corba& c);
        Corba corba() const;
        /** D'on llegeix el tempo quan no hi ha mapa publicat. nullptr = 120. */
        void posaTempo (const std::atomic<double>* t) noexcept { tempo = t; }
        /** Per a les proves: un context propi (per defecte, el global). */
        void posaContext (const ContextMusical* c) noexcept { ctx = c; }
        Mesures& mesures() noexcept { return mes; }

        /** Guany lineal d'un valor de la corba amb els ajustos d'ara (per dibuixar l'escala). */
        static float guanyDe (float y, float maxDb, float minDb) noexcept;

    private:
        void publicaTaula();
        std::array<std::atomic<float>, numParams> par;
        std::atomic<bool> demanaBuidar { false };
        Mesures mes;
        const std::atomic<double>* tempo = nullptr;
        const ContextMusical* ctx = nullptr;
        double fs = 48000.0;
        double negresLliure = 0.0;
        float gL = 1.0f, gR = 1.0f;      // guany suavitzat
        float pkE = 0.0f, pkS = 0.0f;
        int comptaOna = 0;

        mutable std::mutex mCorba;       // només la interfície
        Corba corbaActual;
        std::vector<float> taules[3];
        std::atomic<int> taulaActiva { 0 }, taulaLlegint { 0 };
    };
}
