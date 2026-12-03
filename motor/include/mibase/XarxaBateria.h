#pragma once

#include "mibase/LectorBateria.h"

#include <array>
#include <functional>
#include <optional>
#include <vector>

/** 1.52: la bateria amb una xarxa entrenada (ADTOF, de Zehren, Alunno i Bientinesi; port a PyTorch de X. Riley).
    Llegeix la cançó sencera i diu, 100 vegades per segon, la probabilitat de cop de bombo, caixa, toms, charles i plats.
    Els pesos (motor/dades/adtof_bateria.bin) tenen llicència CC BY-NC-SA 4.0: ús personal, no comercial.
    Sense dependències: la xarxa (2 blocs de convolució + 3 GRU bidireccionals) està escrita aquí. */
namespace mibase::lector
{
    enum ClasseXarxa { XBombo = 0, XCaixa, XToms, XCharles, XPlats, numClassesXarxa };
    using Activacio = std::array<float, numClassesXarxa>;

    class XarxaBateria
    {
    public:
        /** Els pesos en el format de Mibase («MBAD», versió 1, floats). */
        bool carrega (const void* dades, size_t mida);
        bool llesta() const { return ! pesos.empty(); }

        /** La cançó (mono, qualsevol fs) → una activació cada 10 ms. «progres» rep 0..1; si torna false, s'atura (buit). */
        std::vector<Activacio> activacions (const float* x, size_t n, double fs, const std::function<bool (float)>& progres = {}) const;

    private:
        std::vector<float> pesos;
        struct Conv { const float *w, *b, *g, *bb, *m, *v; int entrades, sortides; };
        struct Gru { const float *wi, *wh, *bi, *bh; int entrades; };
        Conv convs[4] {};
        Gru grus[3][2] {};
        const float *wo = nullptr, *bo = nullptr;
    };

    /** Els cops de cada classe (segons), amb la mateixa tria de pics que l'original (llindars per classe). */
    std::array<std::vector<std::pair<double, float>>, numClassesXarxa> copsXarxa (const std::vector<Activacio>& a);

    /** 1.54: els temps i el primer temps de cada compàs a partir de la bateria (el tempo pot anar canviant: una cançó que
        accelera). Bombo a l'1, caixa al 2 i al 4. nullopt si no hi ha prou bateria (llavors, la graella del Lector). */
    std::optional<GraellaExterna> graellaDeLaBateria (const std::vector<Activacio>& a);

    /** Els cops posats a la graella de setzenes dels compassos de l'anàlisi. */
    std::vector<Graella> graellaDeCops (const std::array<std::vector<std::pair<double, float>>, numClassesXarxa>& cops, const Analisi& a);
}
