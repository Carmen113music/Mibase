#pragma once

#include "mibase/LectorCancons.h"

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

/** 1.113: el Mode assaig. Una cançó (mp3, wav…) per tocar-hi al damunt: els acords i les parts sobre l'ona, el BPM, els
    instruments separats (bateria, baix, veu i la resta) per silenciar-los o deixar-los sols, bucles per compassos, la
    velocitat (50-100 %, sense canviar el to) i el transport (± semitons).

    - Dades: el que en treu el Lector, en segons (es desen en JSON per no tornar a analitzar).
    - Reproductor: sona pel fil d'àudio, a part del transport de Mibase (com la Font d'inspiració).
    - Versio: els sons a una velocitat i un transport concrets. A 100 % i 0 semitons són els originals; si no, es fan
      fora del fil d'àudio amb l'Elastic Audio (el temps) i, en reproduir, es llegeixen més de pressa o més a poc a poc (el
      to). En canviar de versió, la cançó continua al mateix lloc. */
namespace mibase::assaig
{
    // ---- les dades de la cançó ----
    struct AcordA { double ini = 0, fi = 0; std::string nom; };
    struct PartA { double ini = 0, fi = 0; std::string nom; char lletra = 'A'; };
    struct Dades
    {
        double durada = 0.0, bpm = 0.0;
        std::string compas = "4/4", tonalitat;
        int tempsPerCompas = 4;
        std::vector<double> compassos;   // on comença cada compàs (segons) i, al final, on acaba l'últim
        std::vector<AcordA> acords;
        std::vector<PartA> parts;
        bool correcte = false;
    };
    /** A partir de l'anàlisi del Lector (els noms dels acords i la tonalitat, amb sostinguts). */
    Dades deAnalisi (const lector::Analisi& a);
    std::string aJson (const Dades& d);
    bool deJson (const std::string& s, Dades& d);
    /** «Bb» → «A#», «Ebm/G» → «D#m/G»; i transportat «semitons». */
    std::string ambSostinguts (const std::string& nom, int semitons = 0);
    /** El compàs (0..) que conté el segon «t», o -1. */
    int compasA (const Dades& d, double t);

    // ---- els sons ----
    enum Font : int { Mescla, Bateria, Baix, Veu, Resta, numFonts };
    const char* nomFont (int f);   // «Bateria», «Baix», «Veu», «La resta»

    struct So
    {
        double fs = 44100.0;
        std::vector<float> L, R;   // R buit = mono
        size_t mida() const noexcept { return L.size(); }
    };
    struct Versio
    {
        std::array<std::shared_ptr<const So>, numFonts> so;
        double velocitat = 1.0;   // 0,5..1
        int semitons = 0;
        double escala = 1.0;      // segons del so per cada segon de la cançó (= ritme / velocitat)
        double ritme = 1.0;       // 2^(semitons/12): com de de pressa es llegeix el so
    };
    /** Fa la versió (fora del fil d'àudio). Els originals són els de la versió a 100 % i 0 semitons. «progres» (0..1) pot
        tornar false per parar (llavors torna nullptr). */
    std::shared_ptr<const Versio> fesVersio (const Versio& originals, double velocitat, int semitons,
                                             const std::function<bool (float)>& progres = {});

    class Reproductor
    {
    public:
        /** Interfície (o amb l'àudio aturat). */
        void prepara (double fs);
        /** Interfície: la versió que sona (la cançó continua on era; amb una fosa curta). nullptr = res. */
        void posaVersio (std::shared_ptr<const Versio> v);
        /** Suma el so a L i R (poden ser nullptr). Fil d'àudio: no demana memòria ni s'espera. */
        void processa (float* L, float* R, int n) noexcept;

        void toca() noexcept { sona.store (true); }
        void para() noexcept { sona.store (false); }
        bool sonant() const noexcept { return sona.load (std::memory_order_relaxed); }
        /** Salta a un lloc (segons de la cançó). */
        void vesA (double s) noexcept { salt.store (s); demanaSalt.store (true); }
        double posicio() const noexcept { return posAra.load (std::memory_order_relaxed); }
        /** El bucle (segons de la cançó). fi <= ini: sense bucle. */
        void posaBucle (double ini, double fi) noexcept { bucleIni.store (ini); bucleFi.store (fi); }
        double iniciBucle() const noexcept { return bucleIni.load(); }
        double finalBucle() const noexcept { return bucleFi.load(); }
        /** Guany de cada instrument (0 = silenciat, 1 = normal). Si tots són 1 sona la mescla original (millor so). */
        std::array<std::atomic<float>, numFonts> guany;
        std::atomic<float> volum { 0.8f };
        std::atomic<float> picL { 0.0f }, picR { 0.0f };

        Reproductor();

    private:
        std::mutex mutex;   // mai al fil d'àudio
        std::array<std::shared_ptr<const Versio>, 6> vives;
        int iViva = 0;
        std::atomic<const Versio*> nova { nullptr };
        std::atomic<bool> sona { false }, demanaSalt { false };
        std::atomic<double> salt { 0.0 }, posAra { 0.0 }, bucleIni { 0.0 }, bucleFi { 0.0 };
        std::atomic<double> fsSortida { 48000.0 };
        // fil d'àudio
        const Versio* v = nullptr;
        const Versio* vAnt = nullptr;   // la que s'apaga (fosa en canviar de versió)
        double t = 0.0, tAnt = 0.0;     // segons de la cançó
        float fosa = 1.0f;              // 0..1: la nova entra
        bool ambFosa = false;
        std::array<float, numFonts> gS {};
        float stemsS = 0.0f, volS = 0.8f, sonaS = 0.0f;
        void llegeix (const Versio& ve, double tc, float g, float& oL, float& oR) const noexcept;
    };
}
