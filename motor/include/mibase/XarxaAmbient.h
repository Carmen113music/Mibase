#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

/** 1.63: com sona una cançó (agressiva, trista, ballable…) i quines etiquetes li posaria la gent (rock, suau, veu
    femenina…), escoltant-la. És MusiCNN (entrenat amb el Million Song Dataset) i els seus classificadors d'ambient,
    d'Essentia (MTG - Universitat Pompeu Fabra, llicència CC BY-NC-SA 4.0: ús personal, no comercial).
    Portat a C++ sense res de fora: espectrograma mel (16 kHz, 96 bandes) → xarxa per trossos de 3 s → mitjana. */
namespace mibase::lector
{
    struct Ambient
    {
        std::array<float, 50> etiquetes {};   // MusiCNN: 0..1 cadascuna (mitjana dels trossos)
        std::array<float, 9> caps {};         // probabilitat de cada ambient (vegeu nomCap)
        int trossos = 0;                      // 0 = no s'ha pogut escoltar
    };

    class XarxaAmbient
    {
    public:
        bool carrega (const void* dades, size_t mida);
        bool llesta() const { return ! tensors.empty(); }

        /** Escolta la cançó (mono a fs): fins a «maxTrossos» trossos de 3 s repartits per tota la cançó. */
        Ambient escolta (const float* mono, size_t n, double fs, int maxTrossos = 16, const std::function<bool (float)>& progres = {}) const;

        // Per a les proves (i per entendre-ho):
        static std::vector<float> a16k (const float* x, size_t n, double fs);
        /** L'espectrograma com el d'Essentia: trames de 512 centrades, salt de 256, 96 bandes (n trames × 96). */
        static std::vector<float> mel (const float* x16, size_t n, int& trames);
        /** Un tros de 187 trames × 96 → la representació (200) i les 50 etiquetes. */
        void endavant (const float* mel187, float* repr200, float* etiq50) const;
        /** La probabilitat de l'ambient «k» a partir de la representació. */
        float cap (int k, const float* repr200) const;

        static const char* nomEtiqueta (int i);   // en anglès, com al model («rock», «Mellow»…)
        static const char* nomCap (int k);        // «mood_aggressive»…

    private:
        struct Tensor { std::vector<int> mides; std::vector<float> v; };
        std::map<std::string, Tensor> tensors;
        const float* t (const std::string& nom) const;
    };

    /** Les etiquetes en català (paraules normals: «agressiva», «suau», «veu femenina», «anys 90»…), les més clares primer. */
    std::vector<std::string> etiquetesAmbient (const Ambient& a, size_t maxim = 6);
}
