// 1.49: «Escolta» al Song Creator: la bateria i el baix sintetitzats al lloc de cada compàs.
#include "mibase/EscoltaPart.h"

namespace
{
    void proves149()
    {
        using namespace mibase;
        prova ("Escolta (1.49): inicis dels compassos desats i llegits", []
        {
            lector::Analisi a;
            a.correcte = true; a.bpm = 120.0; a.iniciCompas = 0.25;
            for (int i = 0; i < 18; ++i) a.temps.push_back (0.25 + 0.5 * i);   // 4 compassos i mig
            a.energiaCompas.assign (5, 0.5f);
            cancons::Fitxa f;
            f.fitxer = "C:/M/a.mp3";
            cancons::aplicaAnalisi (f, a);
            comprova (f.compassos.size() == 6, "n + 1 inicis");
            comprova (std::abs (f.compassos[1] - 2.25) < 1e-9 && std::abs (f.compassos[5] - 10.25) < 1e-9, "a cada 4 temps (i el final, pel tempo)");
            cancons::Biblioteca b;
            b.cancons.push_back (f);
            auto r = cancons::llegeix (cancons::desa (b));
            comprova (r && r->cancons[0].compassos.size() == 6 && std::abs (r->cancons[0].compassos[2] - 4.25) < 1e-6, "es desen i es llegeixen");
            cancons::Fitxa vella;
            vella.bpm = 100.0;
            comprova (std::abs (cancons::segonsCompas (vella, 3) - 7.2) < 1e-9, "sense inicis desats: pel tempo");
        });

        prova ("Escolta (1.49): la bateria i el baix sonen on toca", []
        {
            cancons::Fitxa f;
            f.bpm = 120.0;
            f.compassos = { 1.0, 3.0, 5.0, 7.0 };
            f.bateria.resize (3);
            for (auto& g : f.bateria) for (auto& c : g) c.fill (0);
            f.bateria[1][lector::Bombo][0] = 120;
            f.bateria[1][lector::Caixa][4] = 100;
            f.baix.resize (3);
            f.baix[1].nota[8] = 40; f.baix[1].atac[8] = 1;
            for (int p = 9; p < 16; ++p) f.baix[1].nota[(size_t) p] = 40;   // s'allarga fins al final del compàs
            const double fs = 22050.0;
            auto energia = [&] (const bateria::Mostra& m, double a, double b)
            {
                double e = 0;
                for (auto i = (size_t) (a * fs); i < (size_t) (b * fs) && i < m.L.size(); ++i) e += m.L[i] * m.L[i];
                return e;
            };
            auto m = cancons::sonaPart (f, 1, 2, fs, true, false);
            comprova (m != nullptr && std::abs ((double) m->L.size() / fs - 3.5) < 0.01, "dura el compàs (i una cua)");
            comprova (energia (*m, 0.0, 0.05) > 1.0, "el bombo al primer temps del compàs");
            comprova (energia (*m, 0.40, 0.48) < 0.25 * energia (*m, 0.5, 0.58), "abans de la caixa, molt menys (només la cua del bombo)");
            comprova (energia (*m, 0.5, 0.6) > 0.5, "la caixa al segon temps");
            auto mb = cancons::sonaPart (f, 1, 2, fs, false, true);
            comprova (mb != nullptr && energia (*mb, 0.0, 0.95) < 1e-6, "el baix no sona abans de la seva nota");
            comprova (energia (*mb, 1.0, 1.9) > 1.0, "el baix sona a la meitat del compàs i s'allarga");
            // la freqüència del baix: E2 (nota 40) = 82,4 Hz (passos pel zero)
            int zeros = 0;
            for (auto i = (size_t) (1.2 * fs); i < (size_t) (1.7 * fs); ++i) if (mb->L[i - 1] < 0 && mb->L[i] >= 0) ++zeros;
            comprova (std::abs (zeros / 0.5 - 82.4) < 3.0, "el baix sona a la nota bona (" + std::to_string (zeros * 2) + " Hz)");
            comprova (cancons::sonaPart (f, 1, 2, fs, false, false) == nullptr, "sense res triat, res");
            for (float v : m->L) if (! std::isfinite (v) || std::abs (v) > 4.0f) { comprova (false, "valors raonables"); break; }
        });
    }
}
