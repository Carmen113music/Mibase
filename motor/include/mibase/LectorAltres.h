#pragma once

#include "mibase/LectorBaix.h"
#include "mibase/LectorPresencia.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

/** 1.104: què fa la pista «altres instruments» del separador (guitarres, sintes i teclats junts) a cada compàs.
    No és el nom de l'instrument (això no es pot saber de manera fiable), sinó el seu paper:
      - calla, rasgueig (acords picats), sostingut (pad o acord que es deixa sonar), arpegi (notes de l'acord d'una en una),
        riff d'una nota, riff de powerchords (fonamental i quinta) o lead (melodia aguda d'un sol instrument).
    Cada 25 ms s'hi busquen les notes que sonen (quantes notes diferents, si són una quinta, quina mana i com de fort),
    i de la línia d'una sola nota se'n guarden les notes (en segons, com el baix de la 1.100). Tot es desa a les dades
    de la cançó: el paper de cada compàs es torna a calcular sense tornar a escoltar res (si es mou l'u o el tempo).
    Sense JUCE ni Windows: es prova sol. */
namespace mibase::lector
{
    constexpr double tramaAltres = 0.025;   // segons entre trames

    struct TramaAltres
    {
        uint8_t notes = 0;     // quantes notes diferents (sense comptar octaves) hi sonen: 0 = silenci, 1..6
        bool quinta = false;   // dues notes a una quinta (powerchord)
        int8_t midi = -1;      // la nota que mana (la fonamental, si és una quinta); -1 = cap
        uint8_t nivell = 0;    // el nivell en dB codificats com nivellPerSetzenes: 0 = −80 dB, +3 per dB
    };

    /** Una nota de la línia d'un sol instrument (riff o lead), en segons. «forca»: com de clara és (0..255). */
    struct NotaAltres { double ini = 0.0, fi = 0.0; int midi = 60; uint8_t forca = 0; };

    struct EscoltaAltres
    {
        std::vector<TramaAltres> trames;   // la trama i és al moment i · tramaAltres
        std::vector<NotaAltres> notes;
        bool buida() const { return trames.empty(); }
    };

    /** Escolta l'acompanyament separat (mono). «afinacio»: el La de la cançó en Hz. */
    EscoltaAltres escoltaAltres (const float* x, size_t n, double fs, double afinacio = 440.0);

    // els papers (una lletra, la que es desa al mapa; 0 = no se sap)
    constexpr char paperCalla = 'c', paperRasgueig = 'r', paperSostingut = 's', paperArpegi = 'a',
                   paperRiff = 'f', paperPower = 'p', paperLead = 'l';
    const char* nomPaper (char p);   // «Rasgueig», «Riff de powerchords»...

    /** El paper d'un tros (normalment un compàs: de «ini» a «fi» segons, «temps» temps). «baix»: les notes del baix (per
        saber si el riff dobla el baix; pot ser buit). */
    char paperAltres (const EscoltaAltres& e, const std::vector<NotaBaix>& baix,
                      double ini, double fi, int temps);

    /** Posa el paper a cada compàs del mapa (només als separats de debò). «temps»: els temps de l'anàlisi; el compàs k
        comença al temps t0 + k · tempsPerCompas. */
    void posaPapers (std::vector<CompasPresencia>& mapa, const EscoltaAltres& e, const std::vector<NotaBaix>& baix, const std::vector<double>& temps, int t0, int tempsPerCompas);

    /** Les etiquetes que suggereix el que fa l'acompanyament a tota la cançó: «riff», «powerchords», «arpegis», «pads», «lead». */
    std::vector<std::string> etiquetesAltres (const std::vector<CompasPresencia>& mapa);

    /** Quants compassos de cada paper té una part (de «ini» a «fi», compassos de l'anàlisi), per aprendre'n. */
    struct PapersPart
    {
        int compassos = 0;   // compassos amb paper conegut
        int calla = 0, rasgueig = 0, sostingut = 0, arpegi = 0, riff = 0, power = 0, lead = 0;
        void afegeix (char p);
        void suma (const PapersPart& o);
        int de (char p) const;
    };
    PapersPart papersDe (const std::vector<CompasPresencia>& mapa, int ini, int fi);
}
