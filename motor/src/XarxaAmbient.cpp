#include "mibase/XarxaAmbient.h"
#include "mibase/FFT.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace mibase::lector
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        constexpr int nFFT = 512, salt = 256, bandes = 96, tros = 187, saltTros = 93;

        const char* const etiquetesMsd[50] = {
            "rock", "pop", "alternative", "indie", "electronic", "female vocalists", "dance", "00s", "alternative rock", "jazz",
            "beautiful", "metal", "chillout", "male vocalists", "classic rock", "soul", "indie rock", "Mellow", "electronica", "80s",
            "folk", "90s", "chill", "instrumental", "punk", "oldies", "blues", "hard rock", "ambient", "acoustic",
            "experimental", "female vocalist", "guitar", "Hip-Hop", "70s", "party", "country", "easy listening", "sexy", "catchy",
            "funk", "electro", "heavy metal", "Progressive rock", "60s", "rnb", "indie pop", "sad", "House", "happy" };
        // en català (buit = no es proposa: ja surt d'un altre lloc o no diu res)
        const char* const etiquetesCa[50] = {
            "rock", "pop", "alternativa", "indie", "electrònica", "veu femenina", "ballable", "anys 2000", "rock alternatiu", "jazz",
            "bonica", "metal", "tranquil·la", "veu masculina", "rock clàssic", "soul", "indie rock", "suau", "electrònica", "anys 80",
            "folk", "anys 90", "tranquil·la", "instrumental", "punk", "antiga", "blues", "hard rock", "ambiental", "acústica",
            "experimental", "veu femenina", "guitarres", "hip-hop", "anys 70", "festiva", "country", "fàcil d'escoltar", "sensual", "enganxosa",
            "funk", "electro", "heavy metal", "rock progressiu", "anys 60", "r&b", "indie pop", "trista", "house", "animada" };
        const char* const caps[9] = { "mood_aggressive", "mood_happy", "mood_sad", "mood_relaxed", "mood_party",
                                      "mood_acoustic", "mood_electronic", "danceability", "voice_instrumental" };
        const char* const capsCa[9] = { "agressiva", "animada", "trista", "relaxada", "festiva", "acústica", "electrònica", "ballable", "amb veu" };

        double hzAMel (double f)   // Slaney
        {
            const double fLin = 200.0 / 3.0, minLog = 1000.0, melLog = minLog / fLin, pas = std::log (6.4) / 27.0;
            return f >= minLog ? melLog + std::log (f / minLog) / pas : f / fLin;
        }
        double melAHz (double m)
        {
            const double fLin = 200.0 / 3.0, minLog = 1000.0, melLog = minLog / fLin, pas = std::log (6.4) / 27.0;
            return m >= melLog ? minLog * std::exp (pas * (m - melLog)) : fLin * m;
        }

        // Filtres mel (96 × 257), com a Essentia («unit_tri», slaneyMel): àrea 1.
        const std::vector<float>& filtres()
        {
            static const std::vector<float> w = []
            {
                std::vector<float> r ((size_t) bandes * (nFFT / 2 + 1), 0.0f);
                const double m0 = hzAMel (0.0), m1 = hzAMel (8000.0);
                std::array<double, bandes + 2> vores {};
                for (int i = 0; i < bandes + 2; ++i) vores[(size_t) i] = melAHz (m0 + (m1 - m0) * i / (bandes + 1));
                for (int b = 0; b < bandes; ++b)
                {
                    const double lo = vores[(size_t) b], c = vores[(size_t) b + 1], hi = vores[(size_t) b + 2];
                    for (int k = 0; k <= nFFT / 2; ++k)
                    {
                        const double f = k * 16000.0 / nFFT;
                        const double v = std::max (0.0, std::min ((f - lo) / (c - lo), (hi - f) / (hi - c)));
                        r[(size_t) b * (nFFT / 2 + 1) + (size_t) k] = (float) (v * 2.0 / (hi - lo));
                    }
                }
                return r;
            }();
            return w;
        }
    }

    const char* XarxaAmbient::nomEtiqueta (int i) { return i >= 0 && i < 50 ? etiquetesMsd[i] : ""; }
    const char* XarxaAmbient::nomCap (int k) { return k >= 0 && k < 9 ? caps[k] : ""; }

    bool XarxaAmbient::carrega (const void* dades, size_t mida)
    {
        tensors.clear();
        const auto* p = (const uint8_t*) dades;
        const auto* fi = p + mida;
        auto llegeix = [&] (void* on, size_t n) { if ((size_t) (fi - p) < n) return false; std::memcpy (on, p, n); p += n; return true; };
        char magia[4];
        uint32_t versio = 0, quants = 0;
        if (dades == nullptr || ! llegeix (magia, 4) || std::memcmp (magia, "MBMN", 4) != 0 || ! llegeix (&versio, 4) || versio != 1 || ! llegeix (&quants, 4))
            return false;
        std::map<std::string, Tensor> r;
        for (uint32_t k = 0; k < quants; ++k)
        {
            uint16_t ln = 0;
            uint8_t nd = 0;
            if (! llegeix (&ln, 2)) return false;
            std::string nom (ln, ' ');
            if (! llegeix (nom.data(), ln) || ! llegeix (&nd, 1) || nd > 4) return false;
            Tensor t;
            size_t total = 1;
            for (int d = 0; d < nd; ++d) { uint32_t m = 0; if (! llegeix (&m, 4)) return false; t.mides.push_back ((int) m); total *= m; }
            t.v.resize (total);
            if (! llegeix (t.v.data(), total * 4)) return false;
            r[nom] = std::move (t);
        }
        // comprovació: hi ha d'haver el que fa servir
        for (const char* nom : { "conv2d/kernel", "conv2d_7/kernel", "dense/kernel", "dense_1/kernel", "batch_normalization_10/gamma" })
            if (r.find (nom) == r.end()) return false;
        if (r["conv2d/kernel"].v.size() != (size_t) 7 * 38 * 204 || r["dense/kernel"].v.size() != (size_t) 1506 * 200) return false;
        for (auto* c : caps) if (r.find (std::string (c) + "/dense/kernel") == r.end()) return false;
        tensors = std::move (r);
        return true;
    }

    const float* XarxaAmbient::t (const std::string& nom) const
    {
        auto it = tensors.find (nom);
        return it == tensors.end() ? nullptr : it->second.v.data();
    }

    std::vector<float> XarxaAmbient::a16k (const float* x, size_t n, double fs)
    {
        if (x == nullptr || n == 0 || fs <= 0.0) return {};
        if (std::abs (fs - 16000.0) < 1e-6) return { x, x + n };
        // sinc amb finestra (Blackman): filtre a ~7,6 kHz si es baixa
        const double rao = fs / 16000.0;
        const double tall = std::min (1.0, 1.0 / rao) * 0.95;   // fracció de la Nyquist d'entrada
        const int mig = (int) std::ceil (16.0 * std::max (1.0, rao));
        const size_t nOut = (size_t) std::floor ((double) n / rao);
        std::vector<float> y (nOut);
        for (size_t j = 0; j < nOut; ++j)
        {
            const double c = (double) j * rao;
            const long long k0 = (long long) std::floor (c) - mig + 1, k1 = (long long) std::floor (c) + mig;
            double s = 0.0, w = 0.0;
            for (long long k = std::max (0LL, k0); k <= std::min ((long long) n - 1, k1); ++k)
            {
                const double d = c - (double) k;
                const double a = pi * tall * d;
                const double sinc = std::abs (a) < 1e-9 ? 1.0 : std::sin (a) / a;
                const double u = (d + mig) / (2.0 * mig);
                const double fin = 0.42 - 0.5 * std::cos (2.0 * pi * u) + 0.08 * std::cos (4.0 * pi * u);
                const double h = sinc * std::max (0.0, fin);
                s += h * x[k];
                w += h;
            }
            y[j] = (float) (w > 0.0 ? s / w : 0.0);
        }
        return y;
    }

    std::vector<float> XarxaAmbient::mel (const float* x16, size_t n, int& trames)
    {
        trames = (int) (n / salt) + 1;
        std::vector<float> r ((size_t) trames * bandes);
        const auto& w = filtres();
        static const std::vector<float> fin = []
        {
            std::vector<float> h (nFFT);
            for (int i = 0; i < nFFT; ++i) h[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / (nFFT - 1)));
            return h;
        }();
        fft::FFT f (nFFT);
        std::vector<fft::C> buf (nFFT);
        std::vector<double> pot (nFFT / 2 + 1);
        for (int t = 0; t < trames; ++t)
        {
            const long long ini = (long long) t * salt - nFFT / 2;   // centrades (com el FrameCutter d'Essentia)
            for (int i = 0; i < nFFT; ++i)
            {
                const long long k = ini + i;
                buf[(size_t) i] = { (k >= 0 && (size_t) k < n ? x16[k] : 0.0f) * fin[(size_t) i], 0.0f };
            }
            f.fa (buf.data(), false);
            for (int k = 0; k <= nFFT / 2; ++k) pot[(size_t) k] = (double) buf[(size_t) k].r * buf[(size_t) k].r + (double) buf[(size_t) k].i * buf[(size_t) k].i;
            for (int b = 0; b < bandes; ++b)
            {
                const float* fw = w.data() + (size_t) b * (nFFT / 2 + 1);
                double s = 0.0;
                for (int k = 0; k <= nFFT / 2; ++k) s += fw[k] * pot[(size_t) k];
                r[(size_t) t * bandes + (size_t) b] = (float) std::log10 (s * 10000.0 + 1.0);
            }
        }
        return r;
    }

    void XarxaAmbient::endavant (const float* mel187, float* repr, float* etiq) const
    {
        auto bnNom = [] (int i) { return i == 0 ? std::string ("batch_normalization") : "batch_normalization_" + std::to_string (i); };
        // batch norm (inferència): (x - m) / sqrt(v + 0,001) * g + b → x * a + c
        auto bn = [&] (int i, int n, std::vector<float>& a, std::vector<float>& c)
        {
            const auto nom = bnNom (i);
            const float *g = t (nom + "/gamma"), *b = t (nom + "/beta"), *m = t (nom + "/moving_mean"), *v = t (nom + "/moving_variance");
            a.resize ((size_t) n); c.resize ((size_t) n);
            for (int k = 0; k < n; ++k) { a[(size_t) k] = g[k] / std::sqrt (v[k] + 1e-3f); c[(size_t) k] = b[k] - m[k] * a[(size_t) k]; }
        };
        std::vector<float> a, c;
        // entrada normalitzada (un sol canal)
        bn (0, 1, a, c);
        std::vector<float> x ((size_t) tros * bandes);
        for (size_t i = 0; i < x.size(); ++i) x[i] = mel187[i] * a[0] + c[0];

        constexpr int nFe = 561;
        std::vector<float> fe ((size_t) tros * nFe, 0.0f);   // [temps][561]
        int col = 0;
        // timbre: filtres (7 × 38) i (7 × 67), 204 cadascun, temps amb 3 de marge; després el màxim per freqüència
        for (int br = 0; br < 2; ++br)
        {
            const std::string nom = br == 0 ? "conv2d" : "conv2d_1";
            const int kf = br == 0 ? 38 : 67, co = 204, nf = bandes - kf + 1;
            const float *k = t (nom + "/kernel"), *b = t (nom + "/bias");
            bn (br + 1, co, a, c);
            std::vector<float> acc ((size_t) co);
            for (int tt = 0; tt < tros; ++tt)
            {
                float* sortida = fe.data() + (size_t) tt * nFe + col;
                for (int o = 0; o < co; ++o) sortida[o] = -1e30f;
                for (int f = 0; f < nf; ++f)
                {
                    for (int o = 0; o < co; ++o) acc[(size_t) o] = b[o];
                    for (int dt = 0; dt < 7; ++dt)
                    {
                        const int ti = tt + dt - 3;
                        if (ti < 0 || ti >= tros) continue;
                        const float* xr = x.data() + (size_t) ti * bandes + f;
                        const float* kr = k + (size_t) dt * kf * co;
                        for (int df = 0; df < kf; ++df)
                        {
                            const float xv = xr[df];
                            const float* kk = kr + (size_t) df * co;
                            for (int o = 0; o < co; ++o) acc[(size_t) o] += xv * kk[o];
                        }
                    }
                    for (int o = 0; o < co; ++o)
                    {
                        const float y = std::max (0.0f, acc[(size_t) o]) * a[(size_t) o] + c[(size_t) o];
                        sortida[o] = std::max (sortida[o], y);
                    }
                }
            }
            col += co;
        }
        // temps: filtres de 128, 64 i 32 temps (una sola freqüència, «SAME»), 51 cadascun; el màxim per freqüència
        for (int br = 0; br < 3; ++br)
        {
            const int kt = br == 0 ? 128 : br == 1 ? 64 : 32, co = 51, abans = (kt - 1) / 2;
            const std::string nom = "conv2d_" + std::to_string (br + 2);
            const float *k = t (nom + "/kernel"), *b = t (nom + "/bias");
            bn (br + 3, co, a, c);
            std::vector<float> acc ((size_t) co);
            for (int tt = 0; tt < tros; ++tt)
            {
                float* sortida = fe.data() + (size_t) tt * nFe + col;
                for (int o = 0; o < co; ++o) sortida[o] = -1e30f;
                for (int f = 0; f < bandes; ++f)
                {
                    for (int o = 0; o < co; ++o) acc[(size_t) o] = b[o];
                    for (int dt = 0; dt < kt; ++dt)
                    {
                        const int ti = tt + dt - abans;
                        if (ti < 0 || ti >= tros) continue;
                        const float xv = x[(size_t) ti * bandes + (size_t) f];
                        const float* kk = k + (size_t) dt * co;
                        for (int o = 0; o < co; ++o) acc[(size_t) o] += xv * kk[o];
                    }
                    for (int o = 0; o < co; ++o)
                    {
                        const float y = std::max (0.0f, acc[(size_t) o]) * a[(size_t) o] + c[(size_t) o];
                        sortida[o] = std::max (sortida[o], y);
                    }
                }
            }
            col += co;
        }
        // mig: tres capes de 7 temps × totes les entrades → 64, amb residus
        auto capa = [&] (const std::vector<float>& in, int nIn, int capaN, int bnI)
        {
            const std::string nom = "conv2d_" + std::to_string (capaN);
            const float *k = t (nom + "/kernel"), *b = t (nom + "/bias");
            bn (bnI, 64, a, c);
            std::vector<float> out ((size_t) tros * 64);
            for (int tt = 0; tt < tros; ++tt)
            {
                float acc[64];
                for (int o = 0; o < 64; ++o) acc[o] = b[o];
                for (int dt = 0; dt < 7; ++dt)
                {
                    const int ti = tt + dt - 3;
                    if (ti < 0 || ti >= tros) continue;
                    const float* xr = in.data() + (size_t) ti * nIn;
                    const float* kr = k + (size_t) dt * nIn * 64;
                    for (int ci = 0; ci < nIn; ++ci)
                    {
                        const float xv = xr[ci];
                        const float* kk = kr + (size_t) ci * 64;
                        for (int o = 0; o < 64; ++o) acc[o] += xv * kk[o];
                    }
                }
                for (int o = 0; o < 64; ++o) out[(size_t) tt * 64 + (size_t) o] = std::max (0.0f, acc[o]) * a[(size_t) o] + c[(size_t) o];
            }
            return out;
        };
        const auto r1 = capa (fe, nFe, 5, 6);
        auto r2 = capa (r1, 64, 6, 7);
        for (size_t i = 0; i < r2.size(); ++i) r2[i] += r1[i];
        auto r3 = capa (r2, 64, 7, 8);
        for (size_t i = 0; i < r3.size(); ++i) r3[i] += r2[i];
        // final: màxim i mitjana per temps de les 753 (561 + 64 × 3), intercalats
        constexpr int nC = nFe + 64 * 3;
        std::vector<float> feat ((size_t) nC * 2);
        for (int j = 0; j < nC; ++j)
        {
            float mx = -1e30f;
            double sm = 0.0;
            for (int tt = 0; tt < tros; ++tt)
            {
                const float v = j < nFe ? fe[(size_t) tt * nFe + (size_t) j]
                              : j < nFe + 64 ? r1[(size_t) tt * 64 + (size_t) (j - nFe)]
                              : j < nFe + 128 ? r2[(size_t) tt * 64 + (size_t) (j - nFe - 64)]
                              : r3[(size_t) tt * 64 + (size_t) (j - nFe - 128)];
                mx = std::max (mx, v);
                sm += v;
            }
            feat[(size_t) j * 2] = mx;
            feat[(size_t) j * 2 + 1] = (float) (sm / tros);
        }
        bn (9, nC * 2, a, c);
        for (size_t i = 0; i < feat.size(); ++i) feat[i] = feat[i] * a[i] + c[i];
        const float *k = t ("dense/kernel"), *b = t ("dense/bias");
        for (int o = 0; o < 200; ++o) repr[o] = b[o];
        for (int i = 0; i < nC * 2; ++i)
        {
            const float xv = feat[(size_t) i];
            const float* kk = k + (size_t) i * 200;
            for (int o = 0; o < 200; ++o) repr[o] += xv * kk[o];
        }
        bn (10, 200, a, c);
        std::array<float, 200> h {};
        for (int i = 0; i < 200; ++i) h[(size_t) i] = std::max (0.0f, repr[i]) * a[(size_t) i] + c[(size_t) i];
        const float *k1 = t ("dense_1/kernel"), *b1 = t ("dense_1/bias");
        for (int o = 0; o < 50; ++o)
        {
            double s = b1[o];
            for (int i = 0; i < 200; ++i) s += h[(size_t) i] * k1[(size_t) i * 50 + (size_t) o];
            etiq[o] = (float) (1.0 / (1.0 + std::exp (-s)));
        }
    }

    float XarxaAmbient::cap (int kc, const float* repr) const
    {
        if (kc < 0 || kc >= 9) return 0.0f;
        const std::string p = caps[kc];
        const float *k = t (p + "/dense/kernel"), *b = t (p + "/dense/bias"), *k1 = t (p + "/dense_1/kernel"), *b1 = t (p + "/dense_1/bias"), *pos = t (p + "/positiu");
        if (k == nullptr || k1 == nullptr) return 0.0f;
        std::array<float, 100> h {};
        for (int o = 0; o < 100; ++o)
        {
            double s = b[o];
            for (int i = 0; i < 200; ++i) s += repr[i] * k[(size_t) i * 100 + (size_t) o];
            h[(size_t) o] = (float) std::max (0.0, s);
        }
        double z[2];
        for (int o = 0; o < 2; ++o)
        {
            z[o] = b1[o];
            for (int i = 0; i < 100; ++i) z[o] += h[(size_t) i] * k1[(size_t) i * 2 + (size_t) o];
        }
        const double mx = std::max (z[0], z[1]);
        const double e0 = std::exp (z[0] - mx), e1 = std::exp (z[1] - mx);
        const int ip = pos != nullptr && *pos > 0.5f ? 1 : 0;
        return (float) ((ip == 0 ? e0 : e1) / (e0 + e1));
    }

    Ambient XarxaAmbient::escolta (const float* mono, size_t n, double fs, int maxTrossos, const std::function<bool (float)>& progres) const
    {
        Ambient r;
        if (! llesta()) return r;
        const auto x = a16k (mono, n, fs);
        int trames = 0;
        const auto m = mel (x.data(), x.size(), trames);
        if (trames < tros) return r;
        const int possibles = (trames - tros) / saltTros + 1;
        std::vector<int> inicis;
        const int quants = std::max (1, std::min (maxTrossos, possibles));
        for (int i = 0; i < quants; ++i)
            inicis.push_back ((quants == possibles ? i : (int) std::lround ((double) i * (possibles - 1) / std::max (1, quants - 1))) * saltTros);
        std::array<float, 200> repr {};
        std::array<float, 50> et {};
        for (size_t i = 0; i < inicis.size(); ++i)
        {
            endavant (m.data() + (size_t) inicis[i] * bandes, repr.data(), et.data());
            for (int k = 0; k < 50; ++k) r.etiquetes[(size_t) k] += et[(size_t) k];
            for (int k = 0; k < 9; ++k) r.caps[(size_t) k] += cap (k, repr.data());
            ++r.trossos;
            if (progres && ! progres ((float) (i + 1) / (float) inicis.size())) return Ambient {};
        }
        for (auto& v : r.etiquetes) v /= (float) r.trossos;
        for (auto& v : r.caps) v /= (float) r.trossos;
        return r;
    }

    std::vector<std::string> etiquetesAmbient (const Ambient& a, size_t maxim)
    {
        std::vector<std::pair<float, std::string>> v;
        if (a.trossos == 0) return {};
        // els ambients: si n'està prou segura (instrumental: si gairebé segur que no hi ha veu)
        for (int k = 0; k < 9; ++k)
        {
            const float p = a.caps[(size_t) k];
            if (k == 8) { if (p < 0.25f) v.push_back ({ 2.0f - p, "instrumental" }); continue; }
            if (p >= 0.65f) v.push_back ({ 1.0f + p, capsCa[k] });   // primer els ambients
        }
        // les etiquetes de la gent (tenen valors més baixos): les que destaquen
        float mx = 0.0f;
        for (float e : a.etiquetes) mx = std::max (mx, e);
        for (int i = 0; i < 50; ++i)
        {
            const float e = a.etiquetes[(size_t) i];
            if (e >= 0.15f && e >= 0.4f * mx) v.push_back ({ e, etiquetesCa[i] });   // per darrere dels ambients
        }
        std::stable_sort (v.begin(), v.end(), [] (auto& p, auto& q) { return p.first > q.first; });
        std::vector<std::string> r;
        for (auto& [p, e] : v)
            if (std::find (r.begin(), r.end(), e) == r.end() && r.size() < maxim) r.push_back (e);
        return r;
    }
}
