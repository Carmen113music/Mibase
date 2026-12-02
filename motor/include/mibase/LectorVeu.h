#pragma once

#include "mibase/LectorCancons.h"

#include <array>
#include <map>
#include <string>
#include <vector>

/** 1.43: com canta la veu (no la melodia). A partir de la veu separada (Demucs) es treuen les notes (YIN, una nota
    alhora) i, de cada part, només se'n guarden estadístiques: intervals, notes de l'escala, registre, on comencen les
    notes dins el compàs i frases. Serveixen per al Creator («una melodia més Billie Eilish»); la melodia concreta no
    es guarda mai. */
namespace mibase::lector
{
    struct NotaVeu
    {
        double ini = 0.0, fi = 0.0;   // segons
        int midi = 60;
    };

    /** Les notes de la veu sola (mono, a «fs» Hz). Només on hi ha so: els trossos no separats són silenci. */
    std::vector<NotaVeu> transcriuVeu (const float* veu, size_t n, double fs, const Analisi& a);

    /** Les estadístiques de la veu en una part (o en tota una cançó o un estil, sumant-les). */
    struct EstadistiquesVeu
    {
        int notes = 0;
        std::array<int, 25> intervals {};   // d'una nota a la següent dins la frase: -12..+12 semitons (els salts més grans, a les puntes)
        std::array<int, 12> graus {};       // quantes setzenes sona cada nota, respecte de la tònica (0 = la tònica)
        std::array<int, 16> posicio {};     // on comencen les notes dins el compàs (setzenes)
        std::array<int, 25> registre {};    // quantes setzenes sona cada nota respecte de la mitjana de la cançó (-12..+12)
        int frases = 0, setzenesFrases = 0; // frases (separades per un silenci d'un temps o més) i la seva llargada total
        int compassos = 0;                  // compassos amb veu
        int notaMin = 127, notaMax = 0;     // MIDI

        bool buida() const { return notes == 0; }
        void suma (const EstadistiquesVeu& o);

        // Lectures (0..1 o valors)
        double repetides() const;           // proporció d'intervals 0
        double graus12() const;             // proporció d'intervals de 1 o 2 semitons
        double salts() const;               // proporció d'intervals de 5 semitons o més
        double contratemps() const;         // proporció de notes que no comencen a un temps (a la corxera o setzena del mig)
        double notesPerFrase() const;
        double notesPerCompas() const;
        int amplada() const;                // el registre on hi ha el 80 % del que canta (semitons)
        double alcadaMitja() const;         // semitons respecte de la mitjana de la cançó
    };

    /** Les estadístiques de cada part (pel nom: «Estrofa», «Tornada»…). Les notes que cauen en compassos sense part
        compten a «*». La tònica és la de l'anàlisi. */
    std::map<std::string, EstadistiquesVeu> estadistiquesVeu (const std::vector<NotaVeu>& notes, const Analisi& a);

    /** Una línia de text: «registre 9 st, +3 sobre la mitjana · repetides 25 %, graus 50 %, salts 10 % · contratemps 40 % ·
        6 notes per frase · reposa a 1 5 3». Buit si no hi ha notes. */
    std::string textVeu (const EstadistiquesVeu& e, bool tonMenor);
}
