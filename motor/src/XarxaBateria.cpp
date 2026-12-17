#include "mibase/XarxaBateria.h"
#include "mibase/LectorBaix.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

namespace mibase::lector
{
    namespace
    {
        constexpr double sr = 44100.0;
        constexpr int nFft = 2048, salt = 441, radi = 4;   // radi: quantes trames de context fan servir les convolucions
        constexpr double pi = 3.14159265358979323846;

        // FFT real senzilla (radix 2) per a 2048 punts
        void fft (std::vector<std::complex<double>>& a)
        {
            const size_t n = a.size();
            for (size_t i = 1, j = 0; i < n; ++i)
            {
                size_t bit = n >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
                if (i < j) std::swap (a[i], a[j]);
            }
            for (size_t len = 2; len <= n; len <<= 1)
            {
                const double ang = -2.0 * pi / (double) len;
                const std::complex<double> wl (std::cos (ang), std::sin (ang));
                for (size_t i = 0; i < n; i += len)
                {
                    std::complex<double> w (1.0);
                    for (size_t k = 0; k < len / 2; ++k)
                    {
                        const auto u = a[i + k], v = a[i + k + len / 2] * w;
                        a[i + k] = u + v;
                        a[i + k + len / 2] = u - v;
                        w *= wl;
                    }
                }
            }
        }

        // El banc de filtres logarítmic (12 per octava, 20 Hz - 20 kHz), igual que madmom
        std::vector<std::vector<std::pair<int, float>>> bancDeFiltres()
        {
            std::vector<double> fr;
            for (double f = 20.0; f <= 20000.0 * (1.0 + 1e-12); f *= std::pow (2.0, 1.0 / 12.0)) fr.push_back (f);
            std::vector<int> bins;
            for (double f : fr)
            {
                int millor = 0;
                double d = 1e18;
                for (int k = 0; k < nFft / 2; ++k)
                    if (const double dk = std::abs (k * sr / nFft - f); dk < d) { d = dk; millor = k; }
                if (bins.empty() || millor > bins.back()) bins.push_back (millor);
            }
            std::vector<std::vector<std::pair<int, float>>> fb;
            for (size_t i = 0; i + 2 < bins.size(); ++i)
            {
                const int l = bins[i], c = bins[i + 1], r = bins[i + 2];
                std::vector<std::pair<int, float>> f;
                if (r - l < 2) f.push_back ({ l, 1.0f });
                else
                {
                    for (int b = l; b < c; ++b) f.push_back ({ b, (float) (b - l) / (float) (c - l) });
                    f.push_back ({ c, 1.0f });
                    for (int b = c + 1; b < std::min (r, nFft / 2); ++b) f.push_back ({ b, (float) (r - b) / (float) (r - c) });
                }
                float s = 0.0f;
                for (auto& [b, v] : f) s += v;
                if (s > 0.0f) for (auto& [b, v] : f) v /= s;
                fb.push_back (std::move (f));
            }
            return fb;   // 84 filtres
        }

        inline float sigm (float x) { return 1.0f / (1.0f + std::exp (-x)); }

        // conv 3x3 (farciment 1) + ReLU + BatchNorm. Dades [canal][temps][freq]
        void convolucio (const float* in, int C, int T, int F, const float* w, const float* b, int O,
                         const float* g, const float* bb, const float* m, const float* v, float* out)
        {
            const size_t TF = (size_t) T * F;
            for (int o = 0; o < O; ++o)
            {
                float* y = out + (size_t) o * TF;
                std::fill (y, y + TF, b[o]);
                for (int c = 0; c < C; ++c)
                {
                    const float* x = in + (size_t) c * TF;
                    for (int dt = 0; dt < 3; ++dt)
                        for (int df = 0; df < 3; ++df)
                        {
                            const float k = w[(((size_t) o * C + c) * 3 + dt) * 3 + df];
                            for (int t = 0; t < T; ++t)
                            {
                                const int ts = t + dt - 1;
                                if (ts < 0 || ts >= T) continue;
                                const float* xs = x + (size_t) ts * F;
                                float* ys = y + (size_t) t * F;
                                const int f0 = std::max (0, 1 - df), f1 = std::min (F, F + 1 - df);
                                for (int f = f0; f < f1; ++f) ys[f] += k * xs[f + df - 1];
                            }
                        }
                }
                const float esc = g[o] / std::sqrt (v[o] + 1e-3f), des = bb[o] - m[o] * esc;
                for (size_t i = 0; i < TF; ++i) y[i] = std::max (0.0f, y[i]) * esc + des;
            }
        }

        // MaxPool sobre la freqüència (3, pas 3, farciment «same» amb zeros)
        std::vector<float> agrupa (const std::vector<float>& x, int C, int T, int F, int& Fo)
        {
            Fo = (F + 2) / 3;
            const int pad = std::max (0, (Fo - 1) * 3 + 3 - F), pl = pad / 2;
            std::vector<float> y ((size_t) C * T * Fo);
            for (int c = 0; c < C; ++c)
                for (int t = 0; t < T; ++t)
                    for (int fo = 0; fo < Fo; ++fo)
                    {
                        float mx = -1e30f;
                        for (int k = 0; k < 3; ++k)
                        {
                            const int f = fo * 3 + k - pl;
                            mx = std::max (mx, (f < 0 || f >= F) ? 0.0f : x[((size_t) c * T + t) * F + f]);
                        }
                        y[((size_t) c * T + t) * Fo + fo] = mx;
                    }
            return y;
        }
    }

    bool XarxaBateria::carrega (const void* dades, size_t mida)
    {
        pesos.clear();
        if (dades == nullptr || mida < 12 || std::memcmp (dades, "MBAD", 4) != 0) return false;
        uint32_t ver = 0, n = 0;
        std::memcpy (&ver, (const char*) dades + 4, 4);
        std::memcpy (&n, (const char*) dades + 8, 4);
        if (ver != 1 || mida != 12 + (size_t) n * 4) return false;
        pesos.resize (n);
        std::memcpy (pesos.data(), (const char*) dades + 12, (size_t) n * 4);
        const float* p = pesos.data();
        auto pren = [&] (size_t k) { const float* r = p; p += k; return r; };
        const int canals[5] = { 1, 32, 32, 64, 64 };
        for (int i = 0; i < 4; ++i)
        {
            auto& c = convs[i];
            c.entrades = canals[i];
            c.sortides = canals[i + 1];
            c.w = pren ((size_t) c.sortides * c.entrades * 9);
            c.b = pren ((size_t) c.sortides);
            c.g = pren ((size_t) c.sortides); c.bb = pren ((size_t) c.sortides); c.m = pren ((size_t) c.sortides); c.v = pren ((size_t) c.sortides);
        }
        for (int l = 0; l < 3; ++l)
            for (int d = 0; d < 2; ++d)
            {
                auto& g = grus[l][d];
                g.entrades = l == 0 ? 640 : 120;
                g.wi = pren ((size_t) 180 * g.entrades);
                g.wh = pren ((size_t) 180 * 60);
                g.bi = pren (180);
                g.bh = pren (180);
            }
        wo = pren ((size_t) 5 * 120);
        bo = pren (5);
        if (p != pesos.data() + pesos.size()) { pesos.clear(); return false; }
        return true;
    }

    std::vector<Activacio> XarxaBateria::activacions (const float* x, size_t n, double fs, const std::function<bool (float)>& progres) const
    {
        std::vector<Activacio> r;
        if (! llesta() || x == nullptr || n == 0 || fs <= 0.0) return r;
        // ---- a 44 100 Hz (interpolació lineal si cal) ----
        std::vector<float> y;
        const float* s = x;
        size_t ns = n;
        if (std::abs (fs - sr) > 1.0)
        {
            ns = (size_t) ((double) n * sr / fs);
            y.resize (ns);
            for (size_t i = 0; i < ns; ++i)
            {
                const double t = (double) i * fs / sr;
                const size_t k = (size_t) t;
                const double fr = t - (double) k;
                y[i] = (float) ((1.0 - fr) * x[std::min (k, n - 1)] + fr * x[std::min (k + 1, n - 1)]);
            }
            s = y.data();
        }
        // ---- espectrograma logarítmic (84 bandes per trama) ----
        const int T = (int) (ns / salt) + 1;
        static const auto fb = bancDeFiltres();
        const int B = (int) fb.size();
        std::vector<float> espec ((size_t) T * B);
        {
            std::vector<double> fin (nFft);
            for (int i = 0; i < nFft; ++i) fin[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * pi * i / (nFft - 1));   // np.hanning
            std::vector<std::complex<double>> buf (nFft);
            std::vector<float> mag (nFft / 2);
            for (int t = 0; t < T; ++t)
            {
                const long long ini = (long long) t * salt - nFft / 2;
                for (int i = 0; i < nFft; ++i)
                {
                    const long long k = ini + i;
                    buf[(size_t) i] = { (k >= 0 && (size_t) k < ns) ? s[k] * fin[(size_t) i] : 0.0, 0.0 };
                }
                fft (buf);
                for (int k = 0; k < nFft / 2; ++k) mag[(size_t) k] = (float) std::abs (buf[(size_t) k]);
                for (int b = 0; b < B; ++b)
                {
                    float e = 0.0f;
                    for (auto& [k, v] : fb[(size_t) b]) e += v * mag[(size_t) k];
                    espec[(size_t) t * B + b] = std::log10 (1.0f + e);
                }
                if (progres && t % 2000 == 0 && ! progres (0.15f * (float) t / (float) T)) return {};
            }
        }
        // ---- convolucions, per trossos de temps; de seguida a l'entrada de la primera GRU ----
        std::vector<float> xi[2] = { std::vector<float> ((size_t) T * 180), std::vector<float> ((size_t) T * 180) };
        const int tros = 512;
        for (int t0 = 0; t0 < T; t0 += tros)
        {
            const int t1 = std::min (T, t0 + tros), a = std::max (0, t0 - radi), b = std::min (T, t1 + radi), L = b - a;
            std::vector<float> cur ((size_t) L * B);
            for (int t = 0; t < L; ++t) std::copy_n (&espec[(size_t) (a + t) * B], B, &cur[(size_t) t * B]);
            int F = B, C = 1;
            for (int blk = 0; blk < 2; ++blk)
            {
                for (int k = 0; k < 2; ++k)
                {
                    const auto& c = convs[blk * 2 + k];
                    std::vector<float> o ((size_t) c.sortides * L * F);
                    convolucio (cur.data(), C, L, F, c.w, c.b, c.sortides, c.g, c.bb, c.m, c.v, o.data());
                    cur.swap (o);
                    C = c.sortides;
                }
                int Fo = 0;
                cur = agrupa (cur, C, L, F, Fo);
                F = Fo;
            }
            // característiques de cada trama: f * 64 + c  →  W_ih · x + b_ih (endavant i enrere)
            std::vector<float> fet ((size_t) C * F);
            for (int t = t0; t < t1; ++t)
            {
                const int tl = t - a;
                for (int f = 0; f < F; ++f)
                    for (int c = 0; c < C; ++c) fet[(size_t) f * C + c] = cur[((size_t) c * L + tl) * F + f];
                for (int d = 0; d < 2; ++d)
                {
                    const auto& g = grus[0][d];
                    float* o = &xi[d][(size_t) t * 180];
                    for (int j = 0; j < 180; ++j)
                    {
                        const float* w = g.wi + (size_t) j * g.entrades;
                        float acc = g.bi[j];
                        for (int k = 0; k < g.entrades; ++k) acc += w[k] * fet[(size_t) k];
                        o[j] = acc;
                    }
                }
            }
            if (progres && ! progres (0.15f + 0.7f * (float) t1 / (float) T)) return {};
        }
        // ---- 3 GRU bidireccionals (60 + 60) ----
        std::vector<float> h ((size_t) T * 120);
        for (int l = 0; l < 3; ++l)
        {
            if (l > 0)
                for (int d = 0; d < 2; ++d)
                {
                    const auto& g = grus[l][d];
                    for (int t = 0; t < T; ++t)
                        for (int j = 0; j < 180; ++j)
                        {
                            const float* w = g.wi + (size_t) j * 120;
                            const float* hv = &h[(size_t) t * 120];
                            float acc = g.bi[j];
                            for (int k = 0; k < 120; ++k) acc += w[k] * hv[k];
                            xi[d][(size_t) t * 180 + (size_t) j] = acc;
                        }
                }
            std::vector<float> nou ((size_t) T * 120);
            for (int d = 0; d < 2; ++d)
            {
                const auto& g = grus[l][d];
                float hp[60] = {}, gh[180];
                for (int k = 0; k < T; ++k)
                {
                    const int t = d == 0 ? k : T - 1 - k;
                    for (int j = 0; j < 180; ++j)
                    {
                        const float* w = g.wh + (size_t) j * 60;
                        float acc = g.bh[j];
                        for (int q = 0; q < 60; ++q) acc += w[q] * hp[q];
                        gh[j] = acc;
                    }
                    const float* X = &xi[d][(size_t) t * 180];
                    for (int j = 0; j < 60; ++j)
                    {
                        const float rr = sigm (X[j] + gh[j]), z = sigm (X[60 + j] + gh[60 + j]);
                        const float nn = std::tanh (X[120 + j] + rr * gh[120 + j]);
                        hp[j] = (1.0f - z) * nn + z * hp[j];
                    }
                    std::copy_n (hp, 60, &nou[(size_t) t * 120 + (size_t) d * 60]);
                }
            }
            h.swap (nou);
            if (progres && ! progres (0.85f + 0.05f * (float) (l + 1))) return {};
        }
        r.resize ((size_t) T);
        for (int t = 0; t < T; ++t)
            for (int c = 0; c < numClassesXarxa; ++c)
            {
                float acc = bo[c];
                for (int k = 0; k < 120; ++k) acc += wo[(size_t) c * 120 + (size_t) k] * h[(size_t) t * 120 + (size_t) k];
                r[(size_t) t][(size_t) c] = sigm (acc);
            }
        return r;
    }

    std::array<std::vector<std::pair<double, float>>, numClassesXarxa> copsXarxa (const std::vector<Activacio>& a)
    {
        static const float llindars[numClassesXarxa] = { 0.22f, 0.24f, 0.32f, 0.22f, 0.30f };
        std::array<std::vector<std::pair<double, float>>, numClassesXarxa> r;
        const int T = (int) a.size();
        if (T == 0) return r;
        std::vector<float> proc ((size_t) T);
        for (int c = 0; c < numClassesXarxa; ++c)
        {
            auto v = [&] (int t) { return a[(size_t) std::clamp (t, 0, T - 1)][(size_t) c]; };
            for (int t = 0; t < T; ++t)
            {
                double m = 0.0;
                for (int k = t - 10; k <= t + 1; ++k) m += v (k);
                proc[(size_t) t] = std::max (0.0f, v (t) - (float) (m / 12.0));
            }
            auto p = [&] (int t) { return proc[(size_t) std::clamp (t, 0, T - 1)]; };
            std::vector<int> pics;
            for (int t = 0; t < T; ++t)
            {
                const float x = proc[(size_t) t];
                if (x < llindars[c]) continue;
                bool max = true;
                for (int k = t - 2; k <= t + 1 && max; ++k) max = x >= p (k);
                if (max) pics.push_back (t);
            }
            // els pics a 2 trames o menys es fusionen (es queda el més fort)
            for (size_t i = 0; i < pics.size();)
            {
                size_t j = i, millor = i;
                while (j + 1 < pics.size() && pics[j + 1] - pics[j] <= 2) { ++j; if (proc[(size_t) pics[j]] > proc[(size_t) pics[millor]]) millor = j; }
                r[(size_t) c].push_back ({ pics[millor] / 100.0, v (pics[millor]) });
                i = j + 1;
            }
        }
        return r;
    }

    std::vector<Graella> graellaDeCops (const std::array<std::vector<std::pair<double, float>>, numClassesXarxa>& cops, const Analisi& a)
    {
        std::vector<Graella> r;
        if (! a.correcte || a.temps.size() < 8) return r;
        const int numC = a.numCompassos();
        r.assign ((size_t) numC, Graella {});
        const int S = std::clamp (a.tempsPerCompas, 2, 4) * (a.ternari ? 3 : 4);   // 1.108: caselles per compàs
        static const int carril[numClassesXarxa] = { Bombo, Caixa, Toms, Charles, Plat };
        for (int c = 0; c < numClassesXarxa; ++c)
            for (auto& [t, act] : cops[(size_t) c])
            {
                // el compàs i la setzena més propers
                int k = std::clamp ((int) std::floor ((t - iniciDeCompas (a, 0)) / std::max (0.1, iniciDeCompas (a, 1) - iniciDeCompas (a, 0))), 0, numC - 1);
                while (k > 0 && iniciDeCompas (a, k) > t) --k;
                while (k + 1 < numC && iniciDeCompas (a, k + 1) <= t) ++k;
                for (int kk = k; kk <= k + 1 && kk < numC; ++kk)
                {
                    const double i0 = iniciDeCompas (a, kk), i1 = iniciDeCompas (a, kk + 1), d = (i1 - i0) / (double) S;   // 1.99; 1.108: de tresets si és ternària
                    const int pas = (int) std::lround ((t - i0) / d);
                    if (pas < 0 || pas >= S || std::abs (t - (i0 + pas * d)) > d / 2) continue;
                    auto& v = r[(size_t) kk][(size_t) carril[c]][(size_t) pas];
                    v = std::max<uint8_t> (v, (uint8_t) std::clamp ((int) std::lround (40.0 + 87.0 * std::min (1.0f, act / 0.8f)), 1, 127));
                    break;
                }
            }
        return r;
    }
}

namespace mibase::lector
{
    // ---- 1.54: la graella des de la bateria ----------------------------------------------------------------------------
    namespace
    {
    // «plega»: 2 = només octaves; 4 = també salts de 3/4 i 4/3 (un ritme que el seguiment confon amb el contratemps)
    std::optional<GraellaExterna> graellaAmbPlec (const std::vector<Activacio>& a, int plega, double& encaix)
    {
        const int T = (int) a.size();
        if (T < 3000) return std::nullopt;   // menys de 30 s
        const auto cops = copsXarxa (a);
        if ((double) (cops[XBombo].size() + cops[XCaixa].size()) < 0.5 * T / 100.0) return std::nullopt;   // poca bateria

        // L'envolupant: bombo i caixa sobretot (el charles a corxeres faria triar els contratemps)
        std::vector<float> e ((size_t) T);
        for (int t = 0; t < T; ++t)
        {
            const auto& v = a[(size_t) t];
            e[(size_t) t] = v[XBombo] + v[XCaixa] + 0.2f * v[XCharles] + 0.3f * v[XToms] + 0.3f * v[XPlats];
        }

        // El període (en trames de 10 ms) cada segon: autocorrelació de 8 s, amb els harmònics (60–200 bpm)
        const int salt = 100, fin = 800, lmin = 30, lmax = 100;
        std::vector<double> per;
        for (int c = 0; c < T; c += salt)
        {
            const int i0 = std::max (0, c - fin / 2), i1 = std::min (T, c + fin / 2), L = i1 - i0;
            if (L < 200) { per.push_back (-1.0); continue; }
            double m = 0.0;
            for (int i = i0; i < i1; ++i) m += e[(size_t) i];
            m /= L;
            std::vector<double> s ((size_t) L);
            double var = 0.0;
            for (int i = 0; i < L; ++i) { s[(size_t) i] = e[(size_t) (i0 + i)] - m; var += s[(size_t) i] * s[(size_t) i]; }
            if (std::sqrt (var / L) < 1e-3) { per.push_back (-1.0); continue; }
            auto ac = [&] (int l)
            {
                if (l >= L) l = L - 1;
                double r = 0.0;
                for (int i = 0; i + l < L; ++i) r += s[(size_t) i] * s[(size_t) (i + l)];
                return r / var;
            };
            int millor = lmin;
            double mx = -1e9;
            for (int l = lmin; l <= lmax; ++l)
                if (const double sc = ac (l) + 0.5 * ac (2 * l) + 0.25 * ac (4 * l); sc > mx) { mx = sc; millor = l; }
            per.push_back (millor);
        }
        {
            // forats: interpolació; una sola octava per a tota la cançó; mediana
            std::vector<int> bons;
            for (int i = 0; i < (int) per.size(); ++i) if (per[(size_t) i] > 0) bons.push_back (i);
            if (bons.size() < 10) return std::nullopt;
            for (int i = 0; i < (int) per.size(); ++i)
                if (per[(size_t) i] <= 0)
                {
                    auto it = std::lower_bound (bons.begin(), bons.end(), i);
                    if (it == bons.begin()) per[(size_t) i] = per[(size_t) *it];
                    else if (it == bons.end()) per[(size_t) i] = per[(size_t) bons.back()];
                    else
                    {
                        const int b = *it, aa = *(it - 1);
                        per[(size_t) i] = per[(size_t) aa] + (per[(size_t) b] - per[(size_t) aa]) * (i - aa) / (double) (b - aa);
                    }
                }
            auto v = per;
            std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
            const double g = v[v.size() / 2];
            for (auto& p : per)
            {
                if (plega == 2) { if (p > 1.45 * g) p /= 2.0; else if (p < 0.72 * g) p *= 2.0; continue; }
                if (std::abs (std::log (p / g)) <= std::log (1.2)) continue;
                double millor = p;
                for (double f : { 1.0, 0.5, 2.0, 0.75, 4.0 / 3.0, 2.0 / 3.0, 1.5 })
                    if (std::abs (std::log (p * f / g)) < std::abs (std::log (millor / g))) millor = p * f;
                p = millor;
            }
            // la caixa ha de caure cada 2 temps (2 i 4)
            std::vector<double> gaps;
            for (size_t i = 1; i < cops[XCaixa].size(); ++i)
                if (const double d = cops[XCaixa][i].first - cops[XCaixa][i - 1].first; d > 0.25 && d < 3.0) gaps.push_back (d * 100.0);
            if (gaps.size() >= 8)
            {
                std::nth_element (gaps.begin(), gaps.begin() + (long) gaps.size() / 2, gaps.end());
                const double ratio = gaps[gaps.size() / 2] / g;
                // 1.107: sense passar de ~180 bpm (una caixa a cada temps també pot ser un ritme lent o ternari, no el doble)
                if (ratio < 1.4 && g / 2.0 >= 33.0) for (auto& p : per) p /= 2.0;
                else if (ratio > 2.8) for (auto& p : per) p *= 2.0;
            }
            auto llis = per;
            for (int i = 0; i < (int) per.size(); ++i)
            {
                std::vector<double> w;
                for (int k = std::max (0, i - 5); k <= std::min ((int) per.size() - 1, i + 5); ++k) w.push_back (llis[(size_t) k]);
                std::nth_element (w.begin(), w.begin() + (long) w.size() / 2, w.end());
                per[(size_t) i] = w[w.size() / 2];
            }
        }
        auto periode = [&] (int t)
        {
            const double x = (double) t / salt;
            const int k = std::clamp ((int) x, 0, (int) per.size() - 1), k1 = std::min (k + 1, (int) per.size() - 1);
            return per[(size_t) k] + (per[(size_t) k1] - per[(size_t) k]) * (x - k);
        };

        // Els temps: programació dinàmica (Ellis 2007) amb el període local
        std::vector<double> punts (e.begin(), e.end());
        std::vector<int> enrere ((size_t) T, -1);
        for (int t = 0; t < T; ++t)
        {
            const double p = periode (t);
            const int lo = std::max (0, (int) (t - 2.0 * p)), hi = (int) (t - p / 2.0);
            double mx = -1e18;
            int arg = -1;
            for (int q = lo; q < hi; ++q)
            {
                const double l = std::log ((t - q) / p);
                if (const double v = punts[(size_t) q] - 100.0 * l * l; v > mx) { mx = v; arg = q; }
            }
            if (arg >= 0) { punts[(size_t) t] = e[(size_t) t] + mx; enrere[(size_t) t] = arg; }
        }
        std::vector<int> b;
        {
            const int ultim = (int) periode (T - 1);
            int t = T - 1;
            for (int q = std::max (0, T - ultim); q < T; ++q) if (punts[(size_t) q] > punts[(size_t) t]) t = q;
            for (; t >= 0; t = enrere[(size_t) t]) b.push_back (t);
            std::reverse (b.begin(), b.end());
        }
        const int n = (int) b.size();
        if (n < 32) return std::nullopt;

        // El primer temps del compàs: Viterbi (bombo a l'1, caixa al 2 i al 4; canviar de fase costa)
        auto maxProp = [&] (int c, int t)
        {
            float m = 0.0f;
            for (int k = std::max (0, t - 3); k <= std::min (T - 1, t + 3); ++k) m = std::max (m, a[(size_t) k][(size_t) c]);
            return (double) m;
        };
        std::vector<std::array<double, 4>> D ((size_t) n);
        std::vector<std::array<int, 4>> bk ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double K = maxProp (XBombo, b[(size_t) i]), S = maxProp (XCaixa, b[(size_t) i]);
            const double em[4] = { K - S, S - 0.5 * K, 0.5 * K - S, S - 0.3 * K };
            for (int p = 0; p < 4; ++p)
            {
                if (i == 0) { D[0][(size_t) p] = em[p]; continue; }
                int arg = (p + 3) % 4;
                double best = D[(size_t) i - 1][(size_t) arg];
                for (int q = 0; q < 4; ++q)
                    if (q != (p + 3) % 4 && D[(size_t) i - 1][(size_t) q] - 3.0 > best) { best = D[(size_t) i - 1][(size_t) q] - 3.0; arg = q; }
                D[(size_t) i][(size_t) p] = best + em[p];
                bk[(size_t) i][(size_t) p] = arg;
            }
        }
        std::vector<int> pos ((size_t) n);
        {
            int p = 0;
            for (int q = 1; q < 4; ++q) if (D[(size_t) n - 1][(size_t) q] > D[(size_t) n - 1][(size_t) p]) p = q;
            for (int i = n - 1; i >= 0; --i) { pos[(size_t) i] = p; if (i > 0) p = bk[(size_t) i][(size_t) p]; }
        }
        std::vector<int> db;
        for (int i = 0; i < n; ++i) if (pos[(size_t) i] == 0) db.push_back (i);
        if (db.size() < 8) return std::nullopt;

        // Compassos sempre de 4 temps: un compàs més curt o més llarg (un canvi de fase) es reparteix en 4 temps iguals
        GraellaExterna r;
        auto seg = [&] (int i) { return b[(size_t) i] / 100.0; };
        for (int i = 0; i < db[0]; ++i) r.temps.push_back (seg (i));
        r.fase = db[0] % 4;   // els temps de davant (intro sense bateria) també fan compassos, de 4 en 4 cap enrere
        for (size_t k = 0; k + 1 < db.size(); ++k)
        {
            const int i0 = db[k], i1 = db[k + 1];
            if (i1 - i0 == 4) for (int i = i0; i < i1; ++i) r.temps.push_back (seg (i));
            else for (int j = 0; j < 4; ++j) r.temps.push_back (seg (i0) + (seg (i1) - seg (i0)) * j / 4.0);
        }
        for (int i = db.back(); i < n; ++i) r.temps.push_back (seg (i));
        if (r.temps.size() < 16) return std::nullopt;
        // com de bé encaixa: bombo a l'1, caixa al 2 i al 4 (i no a l'1 ni al 3), als compassos amb bateria
        double suma = 0.0;
        int quants = 0;
        for (size_t k = 0; k < db.size(); ++k)
        {
            const int d = db[k];
            if (d + 4 >= n) break;
            float mx = 0.0f;
            for (int t = b[(size_t) d]; t < b[(size_t) d + 4]; ++t) mx = std::max ({ mx, a[(size_t) t][XBombo], a[(size_t) t][XCaixa] });
            if (mx < 0.3f) continue;
            suma += maxProp (XBombo, b[(size_t) d]) + maxProp (XCaixa, b[(size_t) d + 1]) + maxProp (XCaixa, b[(size_t) d + 3])
                    - maxProp (XCaixa, b[(size_t) d]) - maxProp (XCaixa, b[(size_t) d + 2]);
            ++quants;
        }
        encaix = quants > 0 ? suma / quants : -1e9;
        return r;
    }
    }

    std::optional<GraellaExterna> graellaDeLaBateria (const std::vector<Activacio>& a)
    {
        double p2 = -1e9, p4 = -1e9;
        auto g2 = graellaAmbPlec (a, 2, p2);
        auto g4 = graellaAmbPlec (a, 4, p4);
        return p4 > p2 ? g4 : g2;
    }
}
