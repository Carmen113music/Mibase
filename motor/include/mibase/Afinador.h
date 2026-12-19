#pragma once

#include <atomic>
#include <string>
#include <vector>

/** 1.113: l'afinador. El fil d'àudio només hi copia l'entrada (alimenta); la interfície, unes 30 vegades per segon, en
    treu la nota (analitza) amb YIN: primer a poca resolució (ràpid) i després, al voltant del període trobat, a la
    resolució sencera, amb interpolació (precisió de menys d'un cèntim). Funciona de 25 Hz (Si greu d'un baix de 5 cordes)
    a uns 1.400 Hz. */
namespace mibase::afinador
{
    struct Afinacio
    {
        const char* nom;
        std::vector<int> notes;   // MIDI, de la corda més greu a la més aguda (buit = cromàtic: qualsevol nota)
    };
    /** Estàndard, Drop D, Mig to avall, Re obert (DADF#AD), Baix de 4 cordes i Cromàtic. */
    const std::vector<Afinacio>& afinacions();

    /** «E2», «F#3»… (amb sostinguts). */
    std::string nomNota (int midi);
    /** La nota MIDI (amb decimals) d'una freqüència, amb el La de referència «la» (Hz). */
    double notaDe (double hz, double la = 440.0);

    struct Proper
    {
        int corda = -1;      // índex dins Afinacio::notes (-1 al cromàtic)
        int nota = 0;        // la nota a què s'ha d'arribar (MIDI)
        double cents = 0.0;  // quant se n'allunya (+ = massa agut)
    };
    /** La corda (o, al cromàtic, la nota) més propera a la nota sentida. */
    Proper mesProper (const Afinacio& a, double nota);

    struct Lectura
    {
        bool to = false;          // hi ha una nota clara
        double hz = 0.0;
        double nota = 0.0;        // MIDI amb decimals
        float nivell = 0.0f;      // RMS de l'entrada (lineal)
        float claredat = 0.0f;    // 0..1 (1 = periòdic del tot)
    };

    class Afinador
    {
    public:
        static constexpr int midaAnell = 16384;
        Afinador();
        /** Interfície (o amb l'àudio aturat). */
        void prepara (double fs);
        /** Fil d'àudio: copia l'entrada (mono). No demana memòria ni s'espera. */
        void alimenta (const float* x, int n) noexcept;
        /** Interfície: la nota del que ha sonat els últims ~90 ms. */
        Lectura analitza();
        double fs() const noexcept { return fsAra.load (std::memory_order_relaxed); }
        std::atomic<double> la { 440.0 };
        std::atomic<bool> actiu { false };   // si és fals, alimenta() no fa res

    private:
        std::vector<float> anell;
        std::atomic<unsigned> escrit { 0 };
        std::atomic<double> fsAra { 48000.0 };
        std::vector<float> finestra, delmada, dif;
    };

    /** Per a les proves (i per a qui tingui un tros ja gravat): la nota d'un bloc de mostres. */
    Lectura analitzaBloc (const float* x, int n, double fs, double la = 440.0);
}
