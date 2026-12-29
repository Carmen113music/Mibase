#include "mibase/TempoTap.h"
#include "mibase/DadesCanco.h"
#include "mibase/FFT.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mibase::tap
{
    namespace
    {
        double mediana (std::vector<double> v)
        {
            if (v.empty()) return 0.0;
            std::nth_element (v.begin(), v.begin() + (long) (v.size() / 2), v.end());
            return v[v.size() / 2];
        }

        /** t = a + b·i, amb mínims quadrats. */
        std::pair<double, double> recta (const Nodes& n)
        {
            double st = 0, si = 0, sii = 0, sti = 0;
            for (auto& [t, i] : n) { st += t; si += i; sii += i * i; sti += t * i; }
            const double N = (double) n.size(), den = N * sii - si * si;
            const double b = den > 1e-12 ? (N * sti - si * st) / den : 0.0;
            return { (st - b * si) / N, b };
        }

        /** Els tocs, numerats: fora els dobles; si se n'ha escapat un, el següent en compta dos. */
        Nodes numera (std::vector<double> t)
        {
            std::sort (t.begin(), t.end());
            std::vector<double> d;
            for (size_t k = 1; k < t.size(); ++k) d.push_back (t[k] - t[k - 1]);
            const double p = mediana (d);
            Nodes n;
            if (p < 0.1) return n;
            for (double x : t)
            {
                if (n.empty()) { n.push_back ({ x, 0.0 }); continue; }
                const double q = (x - n.back().first) / p;
                if (q < 0.45) continue;
                n.push_back ({ x, n.back().second + std::max (1.0, std::round (q)) });
            }
            if (n.size() < 4) return n;
            // un toc molt desviat no compta
            const auto [a, b] = recta (n);
            Nodes m;
            for (auto& x : n) if (std::abs (x.first - a - b * x.second) < 0.25 * b) m.push_back (x);
            return m.size() >= 4 ? m : n;
        }

        float a (const Atacs& x, double t)
        {
            const double k = t / x.salt;
            if (k < 0.0 || k + 1.0 >= (double) x.v.size()) return 0.0f;
            const auto i = (size_t) k;
            const auto f = (float) (k - (double) i);
            return x.v[i] * (1.0f - f) + x.v[i + 1] * f;
        }
        /** Mitjana d'atac als temps de «t0» cada «p», de «i0» a «i1» (inclosos). */
        double punts (const Atacs& x, double t0, double p, double i0, double i1)
        {
            double s = 0.0;
            int n = 0;
            for (double i = i0; i <= i1; i += 1.0, ++n) s += a (x, t0 + i * p);
            return n > 0 ? s / n : 0.0;
        }
    }

    Atacs atacs (const float* x, size_t nm, double fs)
    {
        Atacs r;
        const int N = fs > 50000.0 ? 2048 : 1024, hop = std::max (16, (int) std::lround (fs * 0.005));
        r.salt = hop / fs;
        const long long davant = N / 2, n = (long long) nm / hop + 1;
        if (nm < (size_t) fs) return r;
        const int b0 = std::max (1, (int) (40.0 * N / fs)), b1 = std::min (N / 2 - 1, (int) (10000.0 * N / fs));
        const fft::FFT f (N);
        std::vector<fft::C> z ((size_t) N);
        std::vector<float> w ((size_t) N);
        for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
        float pic = 1.0e-6f;
        for (size_t i = 0; i < nm; ++i) pic = std::max (pic, std::abs (x[i]));
        const float gan = 300.0f / (pic * (float) N);
        std::vector<std::vector<float>> esp (3, std::vector<float> ((size_t) (b1 - b0 + 1), 0.0f));
        std::vector<double> fl ((size_t) n, 0.0);
        for (long long k = 0; k < n; ++k)
        {
            for (int i = 0; i < N; ++i)
            {
                const long long j = k * hop - davant + i;
                z[(size_t) i] = { j >= 0 && j < (long long) nm ? x[j] * w[(size_t) i] : 0.0f, 0.0f };
            }
            f.fa (z.data(), false);
            auto& ara = esp[(size_t) (k % 3)];
            const auto& abans = esp[(size_t) ((k + 1) % 3)];
            double s = 0.0;
            for (int b = b0; b <= b1; ++b)
            {
                const float m = std::log1p (gan * std::hypot (z[(size_t) b].r, z[(size_t) b].i));
                ara[(size_t) (b - b0)] = m;
                // els greus (bombo, baix) són pocs punts de l'espectre: pesen més
                if (k >= 2) s += std::max (0.0f, m - abans[(size_t) (b - b0)]) * (b * fs / N < 200.0 ? 6.0 : 1.0);
            }
            fl[(size_t) k] = s;
        }
        // respecte del que hi ha al voltant: les parts fluixes també compten, sense que un cop fort tot sol mani
        std::vector<double> ac ((size_t) n + 1, 0.0), ac2 = ac;
        for (long long k = 0; k < n; ++k) ac[(size_t) k + 1] = ac[(size_t) k] + fl[(size_t) k];
        const double tot = ac.back() / (double) n;
        auto mitja = [&] (const std::vector<double>& c, long long k, double seg)
        {
            const long long m = std::llround (seg / r.salt), p = std::max (0LL, k - m), q = std::min (n, k + m + 1);
            return (c[(size_t) q] - c[(size_t) p]) / (double) (q - p);
        };
        std::vector<double> e ((size_t) n);
        for (long long k = 0; k < n; ++k)
        {
            e[(size_t) k] = std::max (0.0, fl[(size_t) k] - 1.2 * mitja (ac, k, 0.4));
            ac2[(size_t) k + 1] = ac2[(size_t) k] + e[(size_t) k] * e[(size_t) k];
        }
        std::vector<double> q ((size_t) n);
        for (long long k = 0; k < n; ++k) q[(size_t) k] = std::min (3.0, e[(size_t) k] / (std::sqrt (mitja (ac2, k, 4.0)) + 0.2 * tot + 1e-9));
        r.v.assign ((size_t) n, 0.0f);
        static const double g[] = { 1.0, 0.85, 0.52, 0.23 };
        for (long long k = 0; k < n; ++k)
        {
            double s = 0.0;
            for (long long j = -3; j <= 3; ++j) if (k + j >= 0 && k + j < n) s += q[(size_t) (k + j)] * g[std::abs (j)];
            r.v[(size_t) k] = (float) (s / 4.2);
        }
        return r;
    }

    double bpmDeTocs (const std::vector<double>& tocs)
    {
        if (tocs.size() < 3) return 0.0;
        const auto n = numera (tocs);
        if (n.size() < 3) return 0.0;
        const double p = recta (n).second;
        return p > 0.1 ? 60.0 / p : 0.0;
    }

    Resultat tempo (const std::vector<double>& tocs, const Atacs& x, double durada, double de0)
    {
        Resultat r;
        const auto n = numera (tocs);
        if (n.size() < 6) return r;
        const auto [t0, p0] = recta (n);
        if (p0 < 0.15 || p0 > 3.0) return r;
        const double m = n.back().second;
        r.bo = true;
        auto fix = [&] (double t, double p) { r.fix = true; r.bpm = 60.0 / p; r.u = t; r.nodes = { { t, 0.0 }, { t + p * m, m } }; };
        fix (t0, p0);
        r.bpm = std::round (r.bpm * 100.0) / 100.0;
        r.nodes[1].first = t0 + 60.0 / r.bpm * m;
        if (x.v.empty()) return r;

        // 1. al tros picat: el so arriba una mica més tard del que marca el rellotge i el dit s'avança; els cops ho corregeixen
        double bt = t0, bp = p0, millor = -1.0;
        const double df = std::min (0.11, 0.24 * p0), dp = std::min (0.03 * p0, 0.12 / m);
        for (double p = p0 - dp; p <= p0 + dp; p += std::max (1e-5, 0.006 / m))
            for (double f = -df; f <= df; f += 0.005)
            {
                const double mig = t0 + 0.5 * m * p0 + f, t = mig - 0.5 * m * p, q = f / 0.11;
                const double s = punts (x, t, p, 0.0, m) * (1.0 - 0.25 * q * q);
                if (s > millor) { millor = s; bt = t; bp = p; }
            }
        double fons = 0.0;   // el que faria una graella qualsevol
        for (int k = 0; k < 16; ++k) fons += punts (x, bt + bp * k / 16.0, bp, 0.0, m) / 16.0;
        if (millor < 0.12 || millor < 1.5 * fons) return r;
        r.enganxat = true;

        // 2. cap a les dues puntes, de 4 en 4 temps, mirant-ne 8: el tempo pot anar canviant a poc a poc
        Nodes seguits { { bt, 0.0 } };
        for (double i = 4.0; i <= m; i += 4.0) seguits.push_back ({ bt + bp * i, i });
        for (int dir : { 1, -1 })
        {
            double t = dir > 0 ? seguits.back().first : seguits.front().first, i = dir > 0 ? seguits.back().second : 0.0, p = bp;
            while (dir > 0 ? t + 4.0 * p < durada : t - 4.0 * p > de0)
            {
                double mp = p, ms = -1e9;
                for (int k = -12; k <= 12; ++k)
                {
                    const double q = p * (1.0 + 0.0025 * k);
                    double s = 0.0;
                    for (int j = 1; j <= 8; ++j) s += a (x, t + dir * j * q);
                    s = s / 8.0 - 0.10 * (k / 6.0) * (k / 6.0);
                    if (s > ms) { ms = s; mp = q; }
                }
                t += dir * 4.0 * mp;
                i += dir * 4.0;
                p += 0.35 * (mp - p);
                seguits.push_back ({ t, i });
            }
            std::sort (seguits.begin(), seguits.end());
        }
        const double i0 = seguits.front().second, i1 = seguits.back().second;
        double ps = 0.0;
        for (double i = i0; i <= i1; i += 1.0) ps += a (x, tempsA (seguits, i));
        ps /= i1 - i0 + 1.0;

        // 3. tota la cançó amb un sol tempo? A partir del tros picat, i del que s'ha seguit, eixamplant la finestra
        auto cerca = [&] (double t, double p, double marge, double de, double fins)
        {
            // «t»: el temps del mig de la finestra; torna {punts, t, p}
            std::array<double, 3> b { -1.0, t, p };
            const double mig = std::round (0.5 * (de + fins)), llarg = std::max (4.0, 0.5 * (fins - de));
            for (double q = p - marge; q <= p + marge + 1e-12; q += 0.005 / llarg)
                for (double f = -0.04; f <= 0.0401; f += 0.005)
                    if (const double s = punts (x, t + f - q * mig, q, de, fins); s > b[0]) b = { s, t + f, q };
            return b;
        };
        std::array<double, 3> c { -1.0, 0.0, 0.0 };
        const double migT = std::round (0.5 * (i0 + i1));
        {
            const auto [ra, rb] = recta (seguits);
            c = cerca (ra + rb * migT, rb, 0.08 / (0.5 * (i1 - i0)), i0, i1);
            double t = bt, p = bp, de = 0.0, fins = m;
            while (de > i0 || fins < i1)
            {
                const double creix = std::max (8.0, 0.5 * (fins - de));
                de = std::max (i0, de - creix); fins = std::min (i1, fins + creix);
                const auto q = cerca (t + p * std::round (0.5 * (de + fins)), p, 0.06 / (0.5 * (fins - de)), de, fins);
                p = q[2]; t = q[1] - p * std::round (0.5 * (de + fins));
            }
            if (const double s = punts (x, t, p, i0, i1); s > c[0]) c = { s, t + p * migT, p };
        }
        if (c[0] >= 0.85 * ps)
        {
            // un tempo rodó, si quadra igual de bé (gairebé sempre es grava amb clic)
            double bpm = std::round (6000.0 / c[2]) / 100.0;
            auto mira = [&] (double b) { return cerca (c[1], 60.0 / b, 0.0, i0, i1); };
            auto q = mira (bpm);
            if (const double rodo = std::round (bpm); rodo != bpm && std::abs (rodo - bpm) < 0.06)
                if (const auto z = mira (rodo); z[0] >= 0.97 * q[0]) { q = z; bpm = rodo; }
            fix (q[1] - q[2] * migT, q[2]);
            r.bpm = bpm;
            return r;
        }
        r.fix = false;
        r.nodes = seguits;
        r.u = tempsA (seguits, 0.0);
        r.bpm = std::round (6000.0 * (i1 - i0) / (seguits.back().first - seguits.front().first)) / 100.0;
        return r;
    }

    double afinaTrams (const Atacs& x, double bpm, std::vector<double>& inicis, double durada)
    {
        if (x.v.empty() || bpm <= 0.0 || inicis.empty()) return 0.0;
        double llarg = 0.0;
        for (size_t s = 0; s < inicis.size(); ++s) llarg = std::max (llarg, (s + 1 < inicis.size() ? inicis[s + 1] : durada) - (s == 0 ? 0.0 : inicis[s]));
        auto mira = [&] (double b, std::vector<double>* nous)
        {
            const double p = 60.0 / b;
            double tot = 0.0, n = 0.0;
            for (size_t s = 0; s < inicis.size(); ++s)
            {
                const double fi = s + 1 < inicis.size() ? inicis[s + 1] : durada;
                const double i0 = s == 0 ? -std::floor (inicis[0] / p) : 0.0, i1 = std::floor ((fi - inicis[s] - 0.3 * p) / p);
                if (i1 < i0) continue;
                double m = -1.0, mf = 0.0;
                for (double f = -0.035; f <= 0.0351; f += 0.005)
                    if (const double q = punts (x, inicis[s] + f, p, i0, i1) * (1.0 - 60.0 * f * f); q > m) { m = q; mf = f; }
                tot += m * (i1 - i0 + 1.0);
                n += i1 - i0 + 1.0;
                if (nous != nullptr && i1 - i0 >= 7.0) (*nous)[s] += mf;   // un tram molt curt es queda on és
            }
            return n > 0.0 ? tot / n : 0.0;
        };
        const double pas = std::max (0.002, 0.005 / llarg * bpm);
        double millor = -1.0, mb = bpm;
        for (double b = bpm * 0.99; b <= bpm * 1.01; b += pas) if (const double q = mira (b, nullptr); q > millor) { millor = q; mb = b; }
        if (millor < 0.12) return 0.0;
        mb = std::round (mb * 100.0) / 100.0;
        if (const double r = std::round (mb); std::abs (r - mb) < 0.06 && mira (r, nullptr) >= 0.97 * millor) mb = r;
        auto nous = inicis;
        mira (mb, &nous);
        inicis = nous;
        return mb;
    }

    double tempsA (const Nodes& n, double i)
    {
        if (n.size() < 2) return n.empty() ? 0.0 : n[0].first;
        size_t k = 1;
        while (k + 1 < n.size() && n[k].second < i) ++k;
        const auto& [ta, ia] = n[k - 1];
        const auto& [tb, ib] = n[k];
        return ta + (i - ia) * (tb - ta) / std::max (1e-9, ib - ia);
    }

    std::vector<double> tempsEntre (const Nodes& n, double de, double fins)
    {
        std::vector<double> r;
        if (n.size() < 2 || n.back().first <= n.front().first || n.back().second <= n.front().second) return r;
        double i = std::ceil (n.front().second);
        for (int v = 0; v < 20000 && tempsA (n, i - 1.0) >= de; ++v) i -= 1.0;
        for (int v = 0; v < 20000; ++v, i += 1.0)
        {
            const double t = tempsA (n, i);
            if (t > fins) break;
            if (t >= de) r.push_back (t);
        }
        return r;
    }

    void posaTemps (lector::DadesCanco& d, const Nodes& n)
    {
        const auto T = d.escoltat.temps;
        if (n.size() < 2 || T.size() < 9) return;
        const double p = (n.back().first - n.front().first) / std::max (1e-9, n.back().second - n.front().second);
        // el mateix tros de cançó que ja hi havia (i, com a mínim, des del primer toc)
        const auto U = tempsEntre (n, std::max (0.0, std::min (T.front() - 0.5 * p, tempsA (n, 0.0) - 1e-6)), T.back() + 0.5 * p);
        if (U.size() < 9) return;
        auto r = lector::ambTempsNous (d, T, U);
        r.escoltat.bpm = 60.0 / p;
        r.escoltat.bpmAlternatiu = r.escoltat.bpm >= 100.0 ? r.escoltat.bpm / 2.0 : r.escoltat.bpm * 2.0;
        r.escoltat.fase = lector::faseDelsAcords (r.escoltat);
        r.escoltat.faseN = -1;
        d = std::move (r);
    }
}
