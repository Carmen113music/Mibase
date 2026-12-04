#pragma once

#include "mibase/Delay.h"
#include "mibase/Drive.h"
#include "mibase/Projecte.h"
#include "mibase/Reverb.h"
#include "mibase/SinteBase.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

/** 1.55: «Mibase Vocal Melody», un instrument que taral·leja les melodies MIDI amb síl·labes («Tu-re ta ta-ra»).
    No fa servir gravacions: és una veu sintetitzada per formants (la gola fa un pols, uns filtres fan de boca i nas).
    Vocals a e i o u (i «uh», «mmm»), consonants t d p b n m r l y h w, finals en m o n («pam», «dum») i diftongs («yeah», «hey»).
    Va sobre el motor comú dels sintes (presets, automatització, MIDI learn, estat al projecte).

    Com sona a temps: l'instrument declara un retard de 80 ms (que Mibase compensa) i el fa servir per mirar endavant.
    Així la consonant comença abans del temps i la vocal cau just a sobre, com fan els cantants; sap si la nota següent
    va lligada i acaba la cua abans de la consonant següent (sense clics). Amb «Consonants abans» apagat no hi ha retard
    (per tocar amb el teclat en directe) i la consonant comença amb la nota. */
namespace mibase::vocal
{
    inline constexpr const char* idInstrument = "sinte:vocal";
    inline constexpr const char* nom = "Mibase Vocal Melody";
    inline bool esVocal (const Pista& t) { return t.tipus == "midi" && t.instrument == idInstrument; }

    enum Param : int
    {
        Veu, Octava, Timbre, Ale, Brillantor,
        Estil, ModeSil, Silaba, Combinacio,
        Mode, Legato, Portament, Vibrato, VibVel, VibRetard, Expressio, Humanitza, Variacio, Consonants, Anticipa,
        CorVeus, CorDispersio, Ample,
        RvMix, RvMida, DlMix, DlNota, DlFeedback, Volum,
        numParams
    };
    enum Seccio : int { SVeu, SSilabes, SInterpretacio, SCor, SSortida };
    enum ModeSilaba : int { Fixa, Sequencia, Taraleig };
    enum EstilSil : int { Scat, Pop, Soul, Cor, Indie };

    const sinte::InfoParam& info (int p);
    std::string textValor (int p, float v);

    // ---- síl·labes ----
    /** Sons de la boca. Vocals: a e i o u, ʌ («uh») i M (el «mmm» amb la boca tancada). */
    enum Vocal : std::uint8_t { VA, VE, VI, VO, VU, VUh, VM, numVocals };
    /** Consonant d'inici (cap: comença per la vocal). */
    enum Cons : std::uint8_t { CCap, CT, CD, CP, CB, CN, CM, CR, CL, CY, CH, CW, numCons };
    struct Sil
    {
        std::uint8_t inici = CCap, v1 = VA, v2 = 255, coda = CCap;   // v2: diftong (255 = cap); coda: CM, CN o CCap
    };
    /** Llegeix una síl·laba escrita («Ta», «re», «pam», «Yeah», «Ooh», «Mmm»). Torna false si no hi ha cap vocal. */
    bool llegeixSil (const std::string& text, Sil& s);
    /** Una seqüència («Tu-re ta ta-ra ti-tu-pam», separada per espais, guions o comes); com a molt maxSeq síl·labes. */
    constexpr int maxSeq = 64;
    std::vector<Sil> llegeixSeq (const std::string& text);
    std::string textSil (const Sil& s);
    /** Les síl·labes del selector «Síl·laba» (mode Fixa). */
    const std::vector<std::string>& silabesFixes();

    using Preset = drive::Preset;
    using BibliotecaPresets = drive::BibliotecaPresets;
    const std::vector<std::string>& categories();
    const std::vector<Preset>& presetsFabrica();
    std::string estatInicial();
    /** Un preset a partir de canvis «clau=valor» separats per espais sobre l'estat inicial (seq="..." per a la seqüència). */
    std::string construeix (const std::string& canvis);
    std::string aleatori (unsigned llavor);
    std::string varia (const std::string& estat, unsigned llavor, float quant);
    float previsualitza (const std::string& estat, float* sortida, int n, int nota = 60);

    class VocalMelody : public sinte::Base
    {
    public:
        static constexpr int maxNotesCor = 8, maxVeusCor = 4, maxGoles = maxNotesCor * maxVeusCor, maxClaus = 48, maxCua = 256;
        VocalMelody();
        std::string textValor (int p, float v) const override { return vocal::textValor (p, v); }
        std::string nomComplet (int p) const override;
        int latencia() const noexcept override;

        // ---- la seqüència de síl·labes (mode Seqüència) ----
        void posaSequencia (const std::string& text);   // fil de la interfície
        std::string sequencia() const { return textSeq; }
        std::string estatExtra() const override;
        void extraPerDefecte() override;
        void posaExtra (const std::string& clau, const std::string& valor) override;

        /** Per a la interfície: la síl·laba que canta ara (buit si no canta) i quantes n'ha cantat. */
        std::string silabaAra() const;
        int comptador() const noexcept { return comptaSil.load (std::memory_order_relaxed); }

    protected:
        void preparaSo (double fs) override;
        void notaOn (int nota, int vel) noexcept override;
        void notaOff (int nota) noexcept override;
        void apagaVeus() noexcept override;
        bool veusSonen() const noexcept override;
        int numVeusActives() const noexcept override;
        void renderitza (float* L, float* R, int n) noexcept override;

    public:
        // ---- la gola: una veu sintetitzada (font glotal + nas + 5 formants en cascada) ----
        enum Ctrl : int { CAmp, CAsp, CF1, CF2, CF3, CF4, CF5, CB1, CB2, CB3, CNas, numCtrl };
        struct Rampa { float v = 0, obj = 0, pas = 0; int queden = 0; };
        struct Clau { long long t; std::int16_t ctrl; float v, ms; };   // ctrl -1: ràfega (v = força, ms = tipus 0 aguda 1 greu 2 mitjana)
        struct Gola
        {
            bool viva = false;
            Rampa c[numCtrl];
            double fase = 0, semis = 60, semisObj = 60, pasSemis = 0; int quedenSemis = 0;
            float hz = 200, prevFlux = 0, tilt = 0, jitVal = 0, ampS = 0;
            float y1[5] {}, y2[5] {}, np1 = 0, np2 = 0, nz1 = 0, nz2 = 0;
            float ca[5] {}, cb[5] {}, cc[5] {}, za = 1, zb = 0, zc = 0;   // coeficients (cada tros de control)
            // la ràfega de les consonants: soroll per un pas banda, amb pujada d'1 ms i caiguda exponencial
            float raf = 0, rafCau = 0, rafComptador = 0, rb0 = 0, ra1 = 0, ra2 = 0, rx1 = 0, rx2 = 0, ry1 = 0, ry2 = 0;
            float vib = 0, vibObj = 0, faseVib = 0, vibHz = 5.3f, deriva = 0, derivaObj = 0;
            float esc = 1.0f, inclina = 0.0f, pan = 0.0f, detune = 0.0f;   // per veu del cor i per nota (variació)
            long long iniciVocal = 0;
            Clau claus[maxClaus]; int nClaus = 0;
            std::uint32_t rnd = 1;
        };

    private:
        // cua d'esdeveniments (retardats amb el temps de mirar endavant)
        struct Ev { long long t; int nota, vel; bool on, fet = false; Sil sil {}; bool silFeta = false, lligat = false; };
        Ev cua[maxCua]; int nCua = 0;
        long long ara = 0;
        std::atomic<int> retard { 0 };   // mostres de mirar endavant (0 amb «Consonants abans» apagat)
        int salta[128] {};               // notes repetides que s'encavalquen: quantes «off» s'han de saltar
        int tickQueda = 0;
        double durAnt = 0.0;               // durada de la nota anterior (s)
        int idxSeq = 0;
        Sil silCor {}; long long tCor = -1000000;

        // la nota que canta (mode Solista)
        struct Actual { bool viva = false, deixada = false, lligant = false, codaFeta = false, alliberada = false; int nota = 60; Sil sil {}; long long iniciVocal = 0, fiCua = 0; float nivell = 1; };
        Actual cur;
        // les notes del mode Cor
        struct NotaCor { bool viva = false; int nota = 0; Sil sil {}; long long off = -1; bool codaFeta = false; int goles[maxVeusCor] {}; };
        NotaCor notesCor[maxNotesCor];

        Gola goles[maxGoles];
        // taral·leig i seqüència
        int notaFrase = 0, paraula = 0, notaParaula = 0, notaAnt = -1; long long fiAnt = -1000000;
        Sil seq[2][maxSeq]; int nSeq[2] {}; std::atomic<int> seqActiva { 0 };
        std::string textSeq;
        std::atomic<int> comptaSil { 0 }, silAra { -1 };   // silAra: inici*256*256 + v1*256 + coda (-1: res)
        float bufL[tros] {}, bufR[tros] {};
        float volSuau = 1.0f, dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, segueix = 0;
        delay::Delay dl;
        reverb::Reverb rv;
        float darrerDl[3] { -1, -1, -1 }, darrerRv[2] { -1, -1 };
        float polA = 0, polB = 0, polC = 0;   // el pol nasal fix (270 Hz)

        // ---- articulació ----
        void tractaCua() noexcept;
        Sil triaSil (const Ev& e, bool lligat) noexcept;
        int anticipacio (std::uint8_t cons, bool lligat) const noexcept;
        void disparaSolista (Ev& e) noexcept;
        void deixaSolista (const Ev& off, const Ev* seguent) noexcept;
        void codaSolista (long long tFi) noexcept;
        void disparaCor (Ev& e) noexcept;
        void deixaCor (const Ev& off) noexcept;
        void silaba (Gola& g, const Sil& s, long long tCons, long long tVocal, bool lligat, float nivell, bool femenina, float escala) noexcept;
        void coda (Gola& g, std::uint8_t c, long long t0, long long tFi, float nivell, bool femenina, float escala) noexcept;
        void allibera (Gola& g, long long t0, long long t1) noexcept;
        void afegeix (Gola& g, long long t, int ctrl, float v, float ms) noexcept;
        void aplicaClaus (Gola& g) noexcept;
        void controlGola (Gola& g) noexcept;
        void renderitzaGola (Gola& g, float* L, float* R, int n) noexcept;
        void efectes (float* L, float* R, int n) noexcept;
        float semisDe (int nota) const noexcept;
        std::uint32_t hash (std::uint32_t a, std::uint32_t b, std::uint32_t c) const noexcept;
    };
}
