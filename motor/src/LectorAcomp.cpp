#include "mibase/LectorAcomp.h"

#include <algorithm>
#include <cmath>

namespace mibase::lector
{
    std::vector<std::pair<double, float>> copsInstrument (const float* x, size_t n, double fs)
    {
        std::vector<std::pair<double, float>> r;
        if (x == nullptr || n == 0 || fs <= 0.0) return r;
        // la mateixa «novetat» que acompPerSetzenes (finestres de 128 mostres, sense greus i amb els aguts reforçats)
        const int salt = 128;
        const size_t nf = n / (size_t) salt;
        std::vector<float> rms (nf, 0.0f), nov (nf, 0.0f);
        constexpr double pi = 3.14159265358979323846;
        const double a1 = std::exp (-2.0 * pi * 120.0 / fs), a2 = std::exp (-2.0 * pi * 1500.0 / fs);
        double lp1 = 0.0, lp2 = 0.0, antL = 0.0, antH = 0.0;
        for (size_t f = 0; f < nf; ++f)
        {
            double eL = 0.0, eH = 0.0;
            for (int i = 0; i < salt; ++i)
            {
                const double v = x[f * (size_t) salt + (size_t) i];
                lp1 = a1 * lp1 + (1.0 - a1) * v;
                lp2 = a2 * lp2 + (1.0 - a2) * v;
                eL += (v - lp1) * (v - lp1);
                eH += (v - lp2) * (v - lp2);
            }
            eL /= salt; eH /= salt;
            rms[f] = (float) std::sqrt (eL);
            const double lL = std::log (eL + 1e-9), lH = std::log (eH + 1e-9);
            nov[f] = (float) (std::max (0.0, lL - antL) * std::sqrt (eL) + 1.5 * std::max (0.0, lH - antH) * std::sqrt (eH));
            antL = lL; antH = lH;
        }
        auto p95 = [] (std::vector<float> v)
        {
            v.erase (std::remove_if (v.begin(), v.end(), [] (float q) { return q <= 0.0f; }), v.end());
            if (v.empty()) return 0.0f;
            const size_t k = (size_t) (0.95 * (double) (v.size() - 1));
            std::nth_element (v.begin(), v.begin() + (long) k, v.end());
            return v[k];
        };
        // un cop: el màxim de la novetat en ±30 ms, prou fort i amb so (no en silenci)
        const float ref = p95 (nov), refR = p95 (rms);
        if (ref <= 0.0f) return r;
        const long long ample = std::max (1LL, (long long) std::lround (0.030 * fs / salt));
        double darrer = -1.0;
        for (long long f = 0; f < (long long) nf; ++f)
        {
            const float v = nov[(size_t) f];
            if (v < 0.25f * ref || rms[(size_t) std::min ((long long) nf - 1, f + 2)] < 0.05f * refR) continue;
            bool maxim = true;
            for (long long g = std::max (0LL, f - ample); g <= std::min ((long long) nf - 1, f + ample) && maxim; ++g)
                if (nov[(size_t) g] > v || (nov[(size_t) g] == v && g < f)) maxim = false;
            if (! maxim) continue;
            const double t = (double) f * salt / fs;
            if (t - darrer < 0.05) continue;
            r.push_back ({ t, std::min (2.0f, v / ref) });
            darrer = t;
        }
        return r;
    }

    void acompPerSetzenes (const float* x, size_t n, double fs, const std::vector<double>& temps,
                           std::vector<uint8_t>& atac, std::vector<uint8_t>& nivell)
    {
        atac.clear();
        nivell.clear();
        if (x == nullptr || n == 0 || fs <= 0.0 || temps.size() < 2) return;
        // 1. L'energia en finestres curtes (128 mostres), en dues bandes: tot menys els greus (>120 Hz) i els aguts (>1,5 kHz),
        //    on es veuen millor els cops de pua. La «novetat» és el que puja l'energia d'una finestra a la següent.
        const int salt = 128;
        const size_t nf = n / (size_t) salt;
        std::vector<float> rms (nf, 0.0f), nov (nf, 0.0f);
        constexpr double pi = 3.14159265358979323846;
        const double a1 = std::exp (-2.0 * pi * 120.0 / fs), a2 = std::exp (-2.0 * pi * 1500.0 / fs);
        double lp1 = 0.0, lp2 = 0.0;
        double antL = 0.0, antH = 0.0;
        for (size_t f = 0; f < nf; ++f)
        {
            double eL = 0.0, eH = 0.0;
            for (int i = 0; i < salt; ++i)
            {
                const double v = x[f * (size_t) salt + (size_t) i];
                lp1 = a1 * lp1 + (1.0 - a1) * v;
                lp2 = a2 * lp2 + (1.0 - a2) * v;
                const double hp = v - lp1, hh = v - lp2;
                eL += hp * hp;
                eH += hh * hh;
            }
            eL /= salt; eH /= salt;
            rms[f] = (float) std::sqrt (eL);
            const double lL = std::log (eL + 1e-9), lH = std::log (eH + 1e-9);
            nov[f] = (float) (std::max (0.0, lL - antL) * std::sqrt (eL) + 1.5 * std::max (0.0, lH - antH) * std::sqrt (eH));
            antL = lL; antH = lH;
        }
        // 2. Per setzenes: el cop més fort al voltant de l'inici (−30 ms .. +40 ms) i el nivell mitjà de la setzena
        const size_t nT = temps.size() - 1;
        std::vector<float> va (nT * 4, 0.0f), vn (nT * 4, 0.0f);
        auto fr = [&] (double t) { return (long long) std::floor (t * fs / salt); };
        for (size_t i = 0; i < nT; ++i)
            for (int k = 0; k < 4; ++k)
            {
                const double d = (temps[i + 1] - temps[i]) / 4.0;
                const double t0 = temps[i] + k * d;
                const long long a = std::max (0LL, fr (t0 - 0.030)), b = std::min ((long long) nf, fr (t0 + std::min (0.040, d * 0.6)) + 1);
                float m = 0.0f;
                for (long long f = a; f < b; ++f) m = std::max (m, nov[(size_t) f]);
                const long long c = std::max (0LL, fr (t0)), e = std::min ((long long) nf, std::max (c + 1, fr (t0 + d)));
                double s = 0.0;
                for (long long f = c; f < e; ++f) s += rms[(size_t) f];
                va[i * 4 + (size_t) k] = m;
                vn[i * 4 + (size_t) k] = e > c ? (float) (s / (double) (e - c)) : 0.0f;
            }
        // 3. Cada cançó, respecte d'ella mateixa: 200 = el que hi és fort (el percentil 95)
        auto p95 = [] (std::vector<float> v)
        {
            v.erase (std::remove_if (v.begin(), v.end(), [] (float q) { return q <= 0.0f; }), v.end());
            if (v.empty()) return 0.0f;
            const size_t k = (size_t) (0.95 * (double) (v.size() - 1));
            std::nth_element (v.begin(), v.begin() + (long) k, v.end());
            return v[k];
        };
        const float ra = p95 (va), rn = p95 (vn);
        atac.resize (va.size());
        nivell.resize (vn.size());
        for (size_t i = 0; i < va.size(); ++i)
        {
            const float nv = rn > 0.0f ? vn[i] / rn : 0.0f;
            nivell[i] = (uint8_t) std::clamp ((int) std::lround (nv * 200.0f), 0, 255);
            const float at = ra > 0.0f && nv > 0.08f ? va[i] / ra : 0.0f;   // en silenci, cap cop
            atac[i] = (uint8_t) std::clamp ((int) std::lround (at * 200.0f), 0, 255);
        }
    }

    void EstadistiquesAcomp::suma (const EstadistiquesAcomp& e)
    {
        compassos += e.compassos;
        ambSo += e.ambSo;
        for (size_t i = 0; i < 16; ++i) atac[i] += e.atac[i];
        sostingut += e.sostingut;
        nivell += e.nivell;
    }

    std::array<double, 16> EstadistiquesAcomp::ritme() const
    {
        std::array<double, 16> r {};
        double s = 0.0;
        for (auto v : atac) s += v;
        if (s <= 0.0) return r;
        for (size_t i = 0; i < 16; ++i) r[i] = atac[i] / s;
        return r;
    }

    std::map<std::string, EstadistiquesAcomp> estadistiquesAcomp (const std::vector<CompasAcomp>& c,
                                                                  const std::vector<std::pair<std::string, std::pair<int, int>>>& seccions)
    {
        std::map<std::string, EstadistiquesAcomp> r;
        for (auto& [nom, rang] : seccions)
            for (int k = std::max (0, rang.first); k < rang.second && k < (int) c.size(); ++k)
            {
                const auto& cp = c[(size_t) k];
                if (! cp.valid) continue;
                auto& e = r[nom];
                ++e.compassos;
                double mig = 0.0, mx = 0.0;
                for (auto v : cp.nivell) { mig += v / 200.0; mx = std::max (mx, v / 200.0); }
                mig /= 16.0;
                if (mig < 0.15) continue;   // l'acompanyament calla (o gairebé)
                ++e.ambSo;
                e.nivell += std::min (1.5, mig);
                double sost = 0.0;
                for (auto v : cp.nivell) sost += mx > 0.0 ? std::min (1.0, v / 200.0 / mx) : 0.0;
                e.sostingut += sost / 16.0;
                for (size_t j = 0; j < 16; ++j) e.atac[j] += cp.atac[j] / 200.0;
            }
        return r;
    }
}
