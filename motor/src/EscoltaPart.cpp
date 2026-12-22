#include "mibase/EscoltaPart.h"

#include <algorithm>
#include <cmath>

namespace mibase::cancons
{
    double segonsCompas (const Fitxa& f, int k)
    {
        const int n = (int) f.compassos.size();
        if (n >= 2)
        {
            if (k < n) return f.compassos[(size_t) std::max (0, k)];
            const double ultim = f.compassos[(size_t) n - 1] - f.compassos[(size_t) n - 2];
            return f.compassos.back() + (double) (k - n + 1) * ultim;
        }
        return (double) std::max (0, k) * 240.0 / std::max (1.0, f.bpm);
    }

    namespace
    {
        void suma (bateria::Mostra& m, const bateria::Mostra& s, double t, float guany, float pan)
        {
            const auto i0 = (long long) std::llround (t * m.fs);
            const float gl = guany * (pan <= 0.0f ? 1.0f : 1.0f - pan), gr = guany * (pan >= 0.0f ? 1.0f : 1.0f + pan);
            const auto& sR = s.R.empty() ? s.L : s.R;
            for (size_t j = 0; j < s.L.size(); ++j)
            {
                const long long i = i0 + (long long) j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                m.L[(size_t) i] += gl * s.L[j];
                m.R[(size_t) i] += gr * sR[j];
            }
        }

        // Un so de baix senzill: fonamental + harmònics, una mica saturat, amb envolvent
        void notaBaix (bateria::Mostra& m, int nota, double t0, double t1, float guany)
        {
            const double fr = 440.0 * std::pow (2.0, (nota - 69) / 12.0);
            const double atac = 0.004, caiguda = 0.03;
            const auto i0 = (long long) std::llround (t0 * m.fs);
            const auto n = (long long) std::llround ((t1 - t0 + caiguda) * m.fs);
            double fase = 0.0;
            const double pas = 2.0 * 3.14159265358979 * fr / m.fs;
            for (long long j = 0; j < n; ++j)
            {
                const long long i = i0 + j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                const double t = (double) j / m.fs;
                double env = t < atac ? t / atac : std::exp (-(t - atac) * 1.6);
                if (t > t1 - t0) env *= std::max (0.0, 1.0 - (t - (t1 - t0)) / caiguda);
                const double s = std::sin (fase) + 0.35 * std::sin (2.0 * fase) + 0.15 * std::sin (3.0 * fase);
                const float v = (float) (guany * env * std::tanh (1.4 * s) / std::tanh (1.4));
                m.L[(size_t) i] += v;
                m.R[(size_t) i] += v;
                fase += pas;
            }
        }
    }

    std::shared_ptr<bateria::Mostra> sonaPart (const Fitxa& fOriginal, int ini, int fi, double fs, bool ambBateria, bool ambBaix, bool neteja)
    {
        // 1.93: la bateria sense el shaker pres per caixa i el baix a temps amb la bateria (les dades no es toquen)
        Fitxa f = fOriginal;
        if (neteja)
        {
            f.bateria = lector::bateriaNeta (fOriginal.bateria);
            f.baix = lector::baixQuadrat (fOriginal.baix, f.bateria);
        }
        if (fi <= ini || fs <= 0.0) return nullptr;
        const bool hiHaBat = ambBateria && ini < (int) f.bateria.size();
        const bool hiHaBaix = ambBaix && ini < (int) f.baix.size();
        if (! hiHaBat && ! hiHaBaix) return nullptr;
        const double t0 = segonsCompas (f, ini);
        const double llarg = segonsCompas (f, fi) - t0;
        if (llarg <= 0.0 || llarg > 600.0) return nullptr;
        auto m = std::make_shared<bateria::Mostra>();
        m->fs = fs;
        m->L.assign ((size_t) std::ceil ((llarg + 1.5) * fs), 0.0f);
        m->R = m->L;

        static const char* sons[lector::numCarrils] = { "intern:kick", "intern:snare", "intern:hihat", "intern:crash", "intern:tom-mig", "intern:tom-greu", "intern:tom-greu" };
        static const float pans[lector::numCarrils] = { 0.0f, 0.0f, 0.25f, -0.3f, -0.15f, 0.1f, 0.25f };
        // 1.51: el charles, curt i fluix (que no ho tapi tot). 1.52: toms; els plats, fluixos
        static const float guanys[lector::numCarrils] = { 0.85f, 0.7f, 0.22f, 0.15f, 0.6f, 0.6f, 0.65f };
        std::shared_ptr<const bateria::Mostra> mostres[lector::numCarrils];
        if (hiHaBat)
            for (int c = 0; c < lector::numCarrils; ++c) mostres[c] = bateria::mostraInterna (sons[c], fs);
        if (mostres[lector::Charles] != nullptr)
        {
            auto curt = std::make_shared<bateria::Mostra> (*mostres[lector::Charles]);
            const size_t llarg = std::min (curt->L.size(), (size_t) (0.06 * fs)), fosa = (size_t) (0.02 * fs);
            curt->L.resize (llarg);
            if (! curt->R.empty()) curt->R.resize (llarg);
            for (size_t j = 0; j < llarg; ++j)
            {
                const float k = j + fosa >= llarg ? (float) (llarg - j) / (float) fosa : 1.0f;
                curt->L[j] *= k;
                if (! curt->R.empty()) curt->R[j] *= k;
            }
            mostres[lector::Charles] = curt;
        }

        for (int k = ini; k < fi; ++k)
        {
            const double a = segonsCompas (f, k) - t0, b = segonsCompas (f, k + 1) - t0;
            const int S = casellesRitme (f);   // 1.108 (abans sempre 16: els compassos de 3 temps sonaven malament)
            auto temps = [&] (int pas) { return a + (b - a) * pas / (double) S; };
            if (hiHaBat && k < (int) f.bateria.size())
                for (int c = 0; c < lector::numCarrils; ++c)
                    for (int pas = 0; pas < S; ++pas)
                        if (const int v = f.bateria[(size_t) k][(size_t) c][(size_t) pas]; v > 0 && mostres[c] != nullptr)
                            suma (*m, *mostres[c], temps (pas), guanys[c] * (0.35f + 0.65f * (float) v / 127.0f), pans[c]);
            if (hiHaBaix && k < (int) f.baix.size())
            {
                const auto& cb = f.baix[(size_t) k];
                for (int pas = 0; pas < S; ++pas)
                {
                    if (cb.nota[(size_t) pas] < 0 || cb.atac[(size_t) pas] == 0) continue;
                    // s'allarga mentre la nota segueix sense tornar-se a tocar (també al compàs següent)
                    int fiPas = pas + 1, kk = k;
                    for (;;)
                    {
                        if (fiPas == S) { if (kk + 1 >= fi || kk + 1 >= (int) f.baix.size()) break; ++kk; fiPas = 0; }
                        const auto& c2 = f.baix[(size_t) kk];
                        if (c2.atac[(size_t) fiPas] != 0 || c2.nota[(size_t) fiPas] != cb.nota[(size_t) pas]) break;
                        ++fiPas;
                    }
                    const double fiT = segonsCompas (f, kk) - t0 + (segonsCompas (f, kk + 1) - segonsCompas (f, kk)) * fiPas / (double) S;
                    notaBaix (*m, cb.nota[(size_t) pas], temps (pas), std::max (temps (pas) + 0.05, fiT), 0.45f);
                }
            }
        }
        return m;
    }
}
