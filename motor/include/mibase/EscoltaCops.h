#pragma once
#include <cstdint>
#include <vector>

/** 1.148: el que se sent d'una guitarra sola: els cops, les notes que comencen a cada cop i el volum. Ocupa pocs kB, es desa
    amb les dades de la cançó i serveix per aprendre'n els ritmes i els arpegis sense tornar a separar res. */
namespace mibase::guitarra
{
    struct CopEscoltat
    {
        double t = 0.0;              // segons
        double db = -120.0;
        double forca = 0.0;          // quant de so nou hi entra (només mentre s'escolta: no es desa)
        int quantes = 0;             // notes que hi comencen, comptant les fluixes (per distingir un arpegi d'un rasgueig)
        std::vector<int> notes;      // MIDI
    };
    struct EscoltaCops
    {
        std::vector<CopEscoltat> cops;
        std::vector<double> nivell;  // dB, un cada «salt» segons des de «t0»
        double t0 = 0.0, salt = 0.02;
        bool buida() const { return cops.empty(); }
    };
}
