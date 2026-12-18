#pragma once

#include "mibase/ContextMusical.h"
#include "mibase/Instrument.h"
#include "mibase/Limitador.h"
#include "mibase/Reverb.h"

#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

/** 1.111: la família «MiB OneKnobs»: vuit efectes interns separats, cadascun amb un pom principal (0-100 %) que mou
    alhora diversos paràmetres interns. Són plugins independents (un id per efecte, «intern:ok-pump»…), però comparteixen
    la base (OneKnob): paràmetres, estat de text, presets, Mix, Sortida i l'ON/OFF sense clics.

    - MiB PUMP: bombeig al tempo de la cançó (1/1, 1/2, 1/4, 1/8), sense compressor ni sidechain.
    - MiB FILTER: passa-baix, passa-alt o DJ (baix ← → alt), 12 o 24 dB, ressonància automàtica amb protecció.
    - MiB COMPRESS: llindar relatiu al nivell del material, ratio, atac i release que pugen amb el pom, makeup igualat.
    - MiB SPACE: la Reverb de Mibase per dins (Decay, Size, Damping, Diffusion, pre-delay i EQ que segueixen el pom).
    - MiB FAT: cos i greus (banda greu, cos, harmònics) amb control dinàmic perquè no s'acumulin.
    - MiB BRIGHT: presència i aire amb EQ dinàmica que s'aparta de les sibilàncies.
    - MiB DRIVE: saturació (cinta, vàlvula, analògic, crunch, heavy) amb oversampling x2/x4 automàtic i volum compensat.
    - MiB LOUD: compressor suau + el Limitador de Mibase (true peak), amb sostre fix.

    Normes de fils: com tots els efectes interns. processa() no demana memòria ni s'espera (tot es reserva a prepara()). */
namespace mibase::oneknob
{
    enum Tipus : int { Pump, Filter, Compress, Space, Fat, Bright, Drive, Loud, numTipus };

    const char* idPlugin (int t);      // «intern:ok-pump»…
    const char* nomPlugin (int t);     // «MiB PUMP»
    const char* nomCurt (int t);       // «PUMP»
    const char* subtitol (int t);      // «Rhythmic Pumping»
    const char* descripcio (int t);    // una frase
    const char* etiquetaPom (int t);   // el que diu el pom gran («PUMP», «CUTOFF»…)
    int tipusPerId (const std::string& id);   // -1 si no és un OneKnob
    inline bool esOneKnob (const std::string& id) { return tipusPerId (id) >= 0; }

    // ---- Paràmetres: els quatre comuns i, després, els propis de cada efecte (com a molt 4) ----
    enum Comu : int { Knob, Mix, Sortida, On, numComuns };
    constexpr int maxParams = numComuns + 4;

    struct InfoParam
    {
        const char* clau;
        const char* nom;
        float mn, mx, def;
        bool enter;
        const char* ajuda;
        std::vector<const char*> opcions;   // si en té, és un selector (valor = índex)
    };
    /** Els paràmetres d'un tipus (els comuns primer). */
    const std::vector<InfoParam>& params (int t);
    /** Té el control Mix? (el FILTER i el LOUD no: no té sentit barrejar-los amb el so sec) */
    bool teMix (int t);
    /** Té el control Sortida? (el LOUD no: el sostre del limitador és el final) */
    bool teSortida (int t);

    // ---- Presets ----
    struct Preset { std::string nom, categoria, descripcio, estat; };
    const std::vector<Preset>& presetsFabrica (int t);
    class BibliotecaPresets
    {
    public:
        explicit BibliotecaPresets (int t = 0) : tipus (t) {}
        int tipus;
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

    // ---- Mesures (el fil d'àudio les escriu; la finestra les llegeix) ----
    struct Mesures
    {
        std::atomic<float> entrada { 0.0f }, sortida { 0.0f };   // pics (lineal)
        std::atomic<float> rmsSortida { 0.0f };                   // RMS dels últims ~300 ms (lineal)
        std::atomic<float> reduccio { 0.0f };                     // reducció de guany ara (dB, positiu)
        std::atomic<float> activitat { 0.0f };                    // 0..1: el que mostra l'indicador (bombeig, tall, drive…)
        std::atomic<float> fase { 0.0f };                         // PUMP: on és el cicle (0..1)
        std::array<std::atomic<float>, 4> dada {};                // valors interns d'ara (per al text de la finestra)
        std::atomic<float> on { 1.0f };                           // 0..1: si l'efecte sona (amb la fosa)
        std::atomic<std::uint32_t> blocs { 0 };
    };

    class OneKnob : public EfecteIntern
    {
    public:
        static constexpr int midaBloc = 256;   // es processa a trossos d'aquesta mida (cap dependència de la targeta)
        explicit OneKnob (int tipus);
        ~OneKnob() override;

        int tipus() const noexcept { return tip; }

        void prepara (double fs, int maxBloc) override;
        void processa (float* L, float* R, int n) noexcept override;
        int latencia() const noexcept override { return latInterna; }

        int numParametres() const override { return (int) params (tip).size(); }
        InfoParametre infoParametre (int i) const override;
        void posaParametre (int i, float v01) noexcept override;
        float parametre (int i) const noexcept override;
        std::string textParametre (int i, float v01) const override;

        float normal (int p, float v) const noexcept;
        float deNormal (int p, float v01) const noexcept;
        void posa (int p, float v) noexcept;
        float valor (int p) const noexcept;
        /** El valor amb unitats («62 %», «-6,0 dB», «1/4», «Suau»). */
        std::string textValor (int p, float v) const;
        /** El que fa ara el pom, en paraules («Ratio 3,2:1 · Llindar -14 dB · Atac 12 ms»). Fil de la interfície. */
        std::string resumViu() const;

        std::string estat() const override;
        void posaEstat (const std::string& s) override;
        void buida() noexcept override { demanaBuidar.store (true); }

        /** D'on llegeix el tempo quan no hi ha mapa publicat (PUMP, pre-delay de l'SPACE). nullptr = 120. */
        void posaTempo (const std::atomic<double>* t) noexcept;
        /** Per a les proves: un context propi (per defecte, el global). */
        void posaContext (const ContextMusical* c) noexcept { ctx = c; }
        Mesures& mesures() noexcept { return mes; }
        const Mesures& mesures() const noexcept { return mes; }

        /** Per a les proves: el factor d'oversampling del DRIVE ara (1, 2 o 4). */
        int oversamplingAra() const noexcept;

        struct Nucli;   // el processament propi de cada tipus (a OneKnobs.cpp)
        /** On és la cançó al principi d'un tros (en negres) i quantes negres avança cada mostra. */
        struct Temps { double negres = 0.0, pas = 0.0, inici = 0.0, bpm = 120.0; bool sonant = false; };

    private:
        double negresLliure = 0.0;
        std::array<float, midaBloc> onArr {}, mixArr {};
        void processaTros (float* L, float* R, int n, const Temps& t) noexcept;
        const int tip;
        std::array<std::atomic<float>, maxParams> par;
        std::atomic<bool> demanaBuidar { false };
        Mesures mes;
        const std::atomic<double>* tempo = nullptr;
        const ContextMusical* ctx = nullptr;
        double fs = 48000.0;
        int latInterna = 0;
        std::unique_ptr<Nucli> nucli;
        // buffers (reservats a prepara)
        std::vector<float> secL, secR, retL, retR;   // el so sec (i retardat, si l'efecte té latència)
        int posRet = 0;
        float onS = 1.0f, on1 = 1.0f, mixS = 1.0f, mix1 = 1.0f, sortS = 1.0f;   // valors suavitzats
        float rmsAcum = 0.0f, knobS = 0.0f;
        bool preparat = false;
    };

    /** Crea l'efecte d'un id («intern:ok-…»); nullptr si no és un OneKnob. */
    std::shared_ptr<OneKnob> crea (const std::string& id);
}
