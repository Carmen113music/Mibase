#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

/** 1.92: el que s'aprèn de la pista «altres instruments» del separador (guitarres, sintes i teclats junts).
    No en surten notes: en surt el ritme i el caràcter de l'acompanyament de cada part.
    - On cauen els cops dins del compàs (16 setzenes): corxeres seguides, contratemps, semicorxeres o notes llargues.
    - Si sona sostingut (arpegis, pads, acords que es deixen sonar) o tallat (apagats, palm mute, cops secs).
    - Si sona o calla a cada part, i com de fort (on entra l'acompanyament). */
namespace mibase::lector
{
    /** Per setzenes (4 per temps, des del primer temps de «temps»): la força del cop que comença a cada setzena i el nivell
        de so (0..255; 200 = el que és fort en aquella cançó). */
    /** 1.100: els cops (atacs) d'un instrument separat, en segons, amb la força (1 = el que hi és fort): per tornar a fer
        els ritmes amb qualsevol graella (setzenes o tresets) sense tornar a analitzar. */
    std::vector<std::pair<double, float>> copsInstrument (const float* x, size_t n, double fs);

    void acompPerSetzenes (const float* x, size_t n, double fs, const std::vector<double>& temps,
                           std::vector<uint8_t>& atac, std::vector<uint8_t>& nivell);

    /** Un compàs de l'acompanyament (setzenes 0..15). «valid»: separat de debò (no copiat d'una altra part). */
    struct CompasAcomp
    {
        std::array<uint8_t, 16> atac {}, nivell {};
        bool valid = false;
    };

    /** Com és l'acompanyament d'una part (sumat compàs a compàs; es pot sumar entre cançons). */
    struct EstadistiquesAcomp
    {
        int compassos = 0;                 // compassos separats de debò de la part
        int ambSo = 0;                     // dels quals, on l'acompanyament sona
        std::array<double, 16> atac {};    // força dels cops a cada setzena (sumada als compassos amb so)
        double sostingut = 0.0;            // 0 (tallat) .. 1 (sostingut), sumat als compassos amb so
        double nivell = 0.0;               // nivell mitjà (0..1), sumat als compassos amb so
        bool buida() const { return compassos <= 0; }
        void suma (const EstadistiquesAcomp& e);
        /** De cada 10 compassos de la part, quants té l'acompanyament sonant (0..1). */
        double presencia() const { return compassos > 0 ? (double) ambSo / compassos : 0.0; }
        double sostingutMig() const { return ambSo > 0 ? sostingut / ambSo : 0.0; }
        /** El ritme (16 valors que sumen 1), o tot zeros si no n'hi ha. */
        std::array<double, 16> ritme() const;
    };

    /** Agrupa els compassos per part («seccions»: nom, compàs d'inici i de final, en compassos de l'anàlisi). */
    std::map<std::string, EstadistiquesAcomp> estadistiquesAcomp (const std::vector<CompasAcomp>& c,
                                                                  const std::vector<std::pair<std::string, std::pair<int, int>>>& seccions);
}
