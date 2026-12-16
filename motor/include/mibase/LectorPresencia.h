#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/** 1.97: el mapa de qui toca a cada compàs d'una cançó (veu, guitarra, piano, la resta, baix i bateria), tret dels
    instruments separats. A cada compàs es guarda com de fort sona cada instrument (0 calla .. 3 fort) i, de la veu, a
    quines setzenes canta (per saber si entra abans de l'u d'una part, com quan la veu «s'avança» a la tornada).
    Amb el separador de 4 instruments (la targeta gràfica), la guitarra i el piano no se separen: van a «la resta».
    Sense JUCE ni Windows: es prova sol. */
namespace mibase::lector
{
    enum FontPresencia { PBateria = 0, PBaix, PVeu, PGuitarra, PPiano, PResta, numFontsPresencia };
    constexpr uint8_t presenciaDesconeguda = 255;

    struct CompasPresencia
    {
        std::array<uint8_t, numFontsPresencia> nivell;   // 0 calla .. 3 fort; 255 = no se sap (no s'ha separat)
        uint16_t veu = 0;                                 // les setzenes on canta la veu (bit 0 = la primera)
        bool valid = false;                               // el compàs s'ha separat de debò
        char paper = 0;                                   // 1.104: què fa l'acompanyament (LectorAltres.h); 0 = no se sap
        CompasPresencia() { nivell.fill (presenciaDesconeguda); }
        bool sap (int font) const { return valid && nivell[(size_t) font] != presenciaDesconeguda; }
        /** Toca (nivell 2 o més; la veu, 1 o més amb 3 setzenes cantades). */
        bool toca (int font) const;
        /** L'acompanyament (guitarra, piano o la resta): el més fort dels tres; -1 si no se sap. */
        int acompanyament() const;
    };

    /** El nivell de so de cada setzena (des del primer temps de «temps»), en dB codificats: 0 = −80 dB o menys, +3 per dB. */
    std::vector<uint8_t> nivellPerSetzenes (const float* x, size_t n, double fs, const std::vector<double>& temps);

    /** El mapa per compassos a partir dels nivells de cada instrument per setzenes (buit = no se sap) i de quins temps
        s'han separat de debò. Cada instrument es mesura respecte del que és fort en aquella cançó. */
    std::vector<CompasPresencia> presenciaPerCompas (const std::array<std::vector<uint8_t>, numFontsPresencia>& nivells,
                                                     const std::vector<uint8_t>& validPerTemps, int t0, size_t numCompassos, int tempsPerCompas = 4);

    /** Un compàs en text (per desar-lo a la biblioteca): «x» si no s'ha separat; si no, 6 xifres (0..3, o «-») i, si la
        veu canta, «:» i les setzenes en 4 xifres hexadecimals. 1.104: si se sap el paper de l'acompanyament, «/» i la lletra. */
    std::string codificaPresencia (const CompasPresencia& c);
    bool descodificaPresencia (const std::string& t, CompasPresencia& c);

    /** Si la veu entra abans de l'u del compàs «despres» (al final del compàs «abans»): la setzena on comença (8..14) o 0. */
    int anticipacioVeu (const CompasPresencia& abans, const CompasPresencia& despres);
}
