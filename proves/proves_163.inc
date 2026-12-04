// 1.63: l'ambient de les cançons (MusiCNN + classificadors d'Essentia), portat a C++: ha de donar el mateix que l'original.
#include "mibase/XarxaAmbient.h"
#include <fstream>
#include <iterator>

namespace
{
    void proves163()
    {
        using namespace mibase;
        prova ("1.63 Ambient: el mateix que Essentia (TensorFlow)", []
        {
            std::ifstream fit (MIBASE_PESOS_AMBIENT, std::ios::binary);
            const std::vector<char> p ((std::istreambuf_iterator<char> (fit)), std::istreambuf_iterator<char>());
            lector::XarxaAmbient x;
            comprova (p.size() > 3000000 && x.carrega (p.data(), p.size()) && x.llesta(), "pesos carregats");
            lector::XarxaAmbient y;
            comprova (! y.carrega (p.data(), p.size() - 8), "un fitxer tallat no es carrega");
            if (! x.llesta()) return;
            const size_t n = 16000 * 4;
            std::vector<float> s (n);
            for (size_t i = 0; i < n; ++i)
                s[i] = (float) (0.3 * std::sin (2.0 * 3.14159265358979323846 * 220.0 * (double) i / 16000.0)
                              + 0.2 * std::sin (2.0 * 3.14159265358979323846 * 330.0 * (double) i / 16000.0) * ((i % 8000) < 4000 ? 1.0 : 0.0)
                              + 0.15 * std::sin (2.0 * 3.14159265358979323846 * 55.0 * (double) i / 16000.0) * ((i % 4000) < 800 ? 1.0 : 0.0));
            int trames = 0;
            const auto m = lector::XarxaAmbient::mel (s.data(), n, trames);
            comprova (trames == 251, "trames centrades com Essentia");
            comprova (std::abs (m[10 * 96 + 20] - 0.0086283f) < 1e-5f, "l'espectrograma mel");
            std::array<float, 200> r {};
            std::array<float, 50> e {};
            x.endavant (m.data(), r.data(), e.data());
            const float repr[6] = { -6.33158f, -4.69096f, -4.80006f, -8.00511f, -2.66755f, 3.20126f };
            float dr = 0.0f;
            for (int i = 0; i < 6; ++i) dr = std::max (dr, std::abs (r[(size_t) i] - repr[i]));
            comprova (dr < 2e-3f, "la representació (200) com l'original");
            const float et[50] = { 0.01195f, 0.00801f, 0.03181f, 0.10099f, 0.66079f, 0.02394f, 0.02661f, 0.01913f, 0.00318f, 0.00147f, 0.01985f, 0.00120f, 0.05370f, 0.00096f, 0.00013f, 0.00026f, 0.01605f, 0.01040f, 0.18876f, 0.00025f, 0.00586f, 0.00050f, 0.01494f, 0.02233f, 0.00051f, 0.00002f, 0.00041f, 0.00016f, 0.16889f, 0.00571f, 0.14095f, 0.00164f, 0.00238f, 0.00074f, 0.00004f, 0.00350f, 0.00003f, 0.00065f, 0.00322f, 0.00121f, 0.00037f, 0.19827f, 0.00012f, 0.00113f, 0.00003f, 0.00013f, 0.01099f, 0.00219f, 0.03172f, 0.00091f };
            float de = 0.0f;
            for (int i = 0; i < 50; ++i) de = std::max (de, std::abs (e[(size_t) i] - et[i]));
            comprova (de < 1e-3f, "les 50 etiquetes com l'original");
            const float cp[9] = { 0.01505f, 0.00005f, 0.00039f, 0.99466f, 0.01204f, 0.00000f, 1.00000f, 1.00000f, 0.00588f };
            float dc = 0.0f;
            for (int k = 0; k < 9; ++k) dc = std::max (dc, std::abs (x.cap (k, r.data()) - cp[k]));
            comprova (dc < 1e-3f, "els 9 ambients com l'original");
            // la cançó sencera: un sol tros de 3 s, i a 44,1 kHz també surt (es passa a 16 kHz)
            const auto a = x.escolta (s.data(), n, 16000.0);
            comprova (a.trossos == 1 && std::abs (a.caps[6] - 1.0f) < 1e-3f, "escolta: un tros");
            std::vector<float> s44 ((size_t) (4.0 * 44100.0));
            for (size_t i = 0; i < s44.size(); ++i) s44[i] = (float) (0.3 * std::sin (2.0 * 3.14159265358979323846 * 220.0 * (double) i / 44100.0));
            const auto x16 = lector::XarxaAmbient::a16k (s44.data(), s44.size(), 44100.0);
            comprova (std::abs ((double) x16.size() - 64000.0) < 2.0, "44,1 → 16 kHz");
            double pot = 0.0;
            for (size_t i = 1000; i < 63000; ++i) pot += (double) x16[i] * x16[i];
            comprova (std::abs (pot / 62000.0 - 0.045) < 0.002, "la mateixa potència (un La de 220 Hz)");
        });

        prova ("1.63 Ambient: les etiquetes en català", []
        {
            lector::Ambient a;
            a.trossos = 4;
            a.caps = { 0.95f, 0.1f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.9f };
            a.etiquetes[11] = 0.36f;   // metal
            a.etiquetes[42] = 0.26f;   // heavy metal
            a.etiquetes[0] = 0.12f;    // rock: massa poc
            const auto e = lector::etiquetesAmbient (a);
            comprova (e.size() == 4 && e[0] == "agressiva" && e[1] == "trista", "els ambients clars primer");
            comprova (std::find (e.begin(), e.end(), "heavy metal") != e.end() && std::find (e.begin(), e.end(), "rock") == e.end(), "les etiquetes que destaquen");
            a.caps[8] = 0.1f;
            const auto f = lector::etiquetesAmbient (a);
            comprova (std::find (f.begin(), f.end(), "instrumental") != f.end(), "sense veu: instrumental");
            comprova (lector::etiquetesAmbient (lector::Ambient {}).empty(), "sense escoltar, res");
        });
    }
}
