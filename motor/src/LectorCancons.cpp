#include "mibase/LectorCancons.h"
#include "mibase/FFT.h"
#include "mibase/Harmonia.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <set>

namespace mibase::lector
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        using Croma = std::array<double, 12>;
        using fft::FFT;
        using fft::C;

        int potencia2 (double mostres)
        {
            int n = 64;
            while (n < mostres) n <<= 1;
            return n;
        }

        double norma (const Croma& x)
        {
            double s = 0.0;
            for (double v : x) s += v * v;
            return std::sqrt (s);
        }

        // ---------------------------------------------------------------------------------------------------------
        // Espectres (STFT) amb la finestra de Hann: es crida «fes» per a cada trama.
        struct Espectre
        {
            Espectre (int mida) : n (mida), t (mida), buf ((size_t) mida), fin ((size_t) mida), mag ((size_t) mida / 2)
            {
                for (int i = 0; i < n; ++i) fin[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / n));
            }
            void fes (const float* x, size_t total, long long ini)
            {
                for (int i = 0; i < n; ++i)
                {
                    const long long k = ini + i;
                    const float v = (k >= 0 && (size_t) k < total) ? x[k] : 0.0f;
                    buf[(size_t) i] = { v * fin[(size_t) i], 0.0f };
                }
                t.fa (buf.data(), false);
                for (int k = 0; k < n / 2; ++k)
                    mag[(size_t) k] = std::sqrt (buf[(size_t) k].r * buf[(size_t) k].r + buf[(size_t) k].i * buf[(size_t) k].i);
            }
            int n;
            FFT t;
            std::vector<C> buf;
            std::vector<float> fin, mag;
        };

        // ---------------------------------------------------------------------------------------------------------
        // Acords: majors i menors (amb els harmònics que fa cada nota real, com a DeteccioAcords).
        std::array<Croma, 24> plantilles()
        {
            std::array<Croma, 24> p {};
            for (int q = 0; q < 2; ++q)
                for (int r = 0; r < 12; ++r)
                {
                    Croma t {};
                    const int notes[3] = { 0, q == 0 ? 4 : 3, 7 };
                    const double pes[3] = { 1.0, 0.9, 0.8 };
                    for (int i = 0; i < 3; ++i)
                    {
                        const int n0 = r + notes[i];
                        t[(size_t) (n0 % 12)] += pes[i];
                        t[(size_t) ((n0 + 7) % 12)] += pes[i] * 0.33;
                        t[(size_t) ((n0 + 4) % 12)] += pes[i] * 0.15;
                    }
                    const double nt = norma (t);
                    for (auto& v : t) v /= nt;
                    p[(size_t) (q * 12 + r)] = t;
                }
            return p;
        }

        // Perfils de Krumhansl-Kessler (major i menor), des de la tònica.
        constexpr double perfilMajor[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        constexpr double perfilMenor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

        double correlacio (const double* a, const double* b, int n)
        {
            double ma = 0.0, mb = 0.0;
            for (int i = 0; i < n; ++i) { ma += a[i]; mb += b[i]; }
            ma /= n; mb /= n;
            double s = 0.0, sa = 0.0, sb = 0.0;
            for (int i = 0; i < n; ++i) { s += (a[i] - ma) * (b[i] - mb); sa += (a[i] - ma) * (a[i] - ma); sb += (b[i] - mb) * (b[i] - mb); }
            return sa > 0.0 && sb > 0.0 ? s / std::sqrt (sa * sb) : 0.0;
        }

        bool diatonic (int arrel, bool menorAcord, int to, bool tonMenor)
        {
            // Les tríades diatòniques de la major (o de la relativa menor, que és el mateix conjunt).
            const int casa = tonMenor ? (to + 3) % 12 : to;
            const int rel = ((arrel - casa) % 12 + 12) % 12;
            if (! menorAcord) return rel == 0 || rel == 5 || rel == 7;
            return rel == 2 || rel == 4 || rel == 9;
        }

        std::vector<int> viterbiAcords (const std::vector<std::array<float, 24>>& punt, const std::function<double (int, int)>& extra)
        {
            const int numM = (int) punt.size();
            std::vector<int> cami ((size_t) numM);
            if (numM == 0) return cami;
            const double canvi = 0.06;
            std::vector<std::array<double, 24>> v ((size_t) numM);
            std::vector<std::array<int, 24>> d ((size_t) numM);
            for (int q = 0; q < 24; ++q) v[0][(size_t) q] = punt[0][(size_t) q] + extra (0, q);
            for (int m = 1; m < numM; ++m)
            {
                int qMillor = 0;
                for (int q = 1; q < 24; ++q) if (v[(size_t) m - 1][(size_t) q] > v[(size_t) m - 1][(size_t) qMillor]) qMillor = q;
                for (int q = 0; q < 24; ++q)
                {
                    const double queda = v[(size_t) m - 1][(size_t) q], salta = v[(size_t) m - 1][(size_t) qMillor] - canvi;
                    v[(size_t) m][(size_t) q] = std::max (queda, salta) + punt[(size_t) m][(size_t) q] + extra (m, q);
                    d[(size_t) m][(size_t) q] = queda >= salta ? q : qMillor;
                }
            }
            int q = 0;
            for (int k = 1; k < 24; ++k) if (v[(size_t) numM - 1][(size_t) k] > v[(size_t) numM - 1][(size_t) q]) q = k;
            for (int m = numM - 1; m >= 0; --m) { cami[(size_t) m] = q; q = d[(size_t) m][(size_t) q]; }
            return cami;
        }
    }

    // =============================================================================================================
    std::string grau (int arrel, bool menorAcord, int tonica)
    {
        static const char* noms[12] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
        std::string g = noms[((arrel - tonica) % 12 + 12) % 12];
        if (menorAcord)
            for (auto& c : g) if (c == 'I' || c == 'V') c = (char) (c == 'I' ? 'i' : 'v');
        return g;
    }

    std::string nomAcord (int arrel, bool menorAcord, int tonica, bool tonMenor)
    {
        Tonalitat t;
        t.to = ((tonica % 12) + 12) % 12;
        t.escala = tonMenor ? 1 : 0;
        return harmonia::nomTo (((arrel % 12) + 12) % 12, t) + (menorAcord ? "m" : "");
    }

    std::string nomTonalitat (int to, bool menor)
    {
        Tonalitat t;
        t.to = ((to % 12) + 12) % 12;
        t.escala = menor ? 1 : 0;
        return harmonia::nomTo (t.to, t) + (menor ? " menor" : " major");
    }

    std::string textEstructura (const Analisi& a)
    {
        std::string s;
        for (auto& sc : a.seccions)
        {
            if (! s.empty()) s += " \xC2\xB7 ";
            s += sc.nom + " " + std::to_string (sc.compasFi - sc.compasIni);
        }
        return s;
    }

    // =============================================================================================================
    namespace
    {
        // Els acords del camí (un per mig compàs), ajuntant els iguals seguits; els mitjos compassos en silenci no en tenen.
        void construeixAcords (Analisi& a, const std::vector<int>& cami, const std::vector<int>* baixPerMig = nullptr)
        {
            a.acords.clear();
            const int numM = (int) a.puntsMig.size();
            if (numM == 0) return;
            const float eMaxM = *std::max_element (a.energiaMig.begin(), a.energiaMig.end());
            std::vector<int> mitjosDe;   // per a les inversions: els mitjos compassos de cada acord
            for (int m = 0; m < numM; ++m)
            {
                if (a.energiaMig[(size_t) m] < eMaxM * 1e-3f) continue;
                const int q = cami[(size_t) m];
                const int arrel = q % 12;
                const bool men = q >= 12;
                double segon = 0.0;
                for (int k = 0; k < 24; ++k) if (k != q) segon = std::max (segon, (double) a.puntsMig[(size_t) m][(size_t) k]);
                const double pq = a.puntsMig[(size_t) m][(size_t) q];
                const float seg = (float) std::clamp ((pq - 0.55) * 2.0 + (pq - segon) * 5.0, 0.0, 1.0);
                if (! a.acords.empty())
                {
                    auto& b = a.acords.back();
                    if (b.arrel == arrel && b.menor == men && std::abs (b.compas + b.durada - m * 0.5) < 1e-6)
                    {
                        b.seguretat = (float) ((b.seguretat * b.durada + seg * 0.5) / (b.durada + 0.5));
                        b.durada += 0.5;
                        continue;
                    }
                }
                Acord ac;
                ac.compas = m * 0.5;
                ac.durada = 0.5;
                ac.arrel = arrel;
                ac.menor = men;
                ac.seguretat = seg;
                a.acords.push_back (ac);
            }
            for (auto& ac : a.acords)
            {
                // Inversió: el baix toca la tercera o la quinta de l'acord en 3 de cada 4 mitjos compassos que se sap (i se'n sap almenys la meitat).
                if (baixPerMig != nullptr)
                {
                    std::map<int, int> notes;
                    int sabuts = 0;
                    for (double c = ac.compas; c < ac.compas + ac.durada - 1e-6; c += 0.5)
                    {
                        const size_t m = (size_t) std::lround (c * 2.0);
                        if (m < baixPerMig->size() && (*baixPerMig)[m] >= 0) { ++sabuts; ++notes[(*baixPerMig)[m]]; }
                    }
                    for (auto& [nota, n] : notes)
                    {
                        const int rel = ((nota - ac.arrel) % 12 + 12) % 12;
                        const int mitjos = (int) std::lround (ac.durada * 2.0);
                        if (sabuts > 0 && sabuts * 2 >= mitjos && n * 4 >= sabuts * 3 && (rel == (ac.menor ? 3 : 4) || rel == 7)) ac.baix = nota;
                    }
                }
                ac.nom = nomAcord (ac.arrel, ac.menor, a.to, a.menor);
                if (ac.baix >= 0)
                {
                    Tonalitat t;
                    t.to = a.to;
                    t.escala = a.menor ? 1 : 0;
                    ac.nom += "/" + harmonia::nomTo (ac.baix, t);
                }
                ac.grau = grau (ac.arrel, ac.menor, a.to);
            }
        }

        // La progressió de cada part (el tros que es repeteix: 1, 2, 4 o 8 compassos), en graus.
        void grausSeccions (Analisi& a)
        {
            for (auto& s : a.seccions)
            {
                s.graus.clear();
                std::vector<int> perMig;   // un acord per mig compàs (-1 si no n'hi ha)
                for (int m = s.compasIni * 2; m < s.compasFi * 2; ++m)
                {
                    int q = -1;
                    for (auto& ac : a.acords)
                        if (m * 0.5 >= ac.compas - 1e-6 && m * 0.5 < ac.compas + ac.durada - 1e-6) { q = ac.arrel + (ac.menor ? 12 : 0); break; }
                    perMig.push_back (q);
                }
                const int len = (int) perMig.size();
                int periode = len;
                for (int p : { 2, 4, 8, 16 })
                {
                    if (p >= len) break;
                    int iguals = 0, total = 0;
                    for (int i = p; i < len; ++i) { ++total; if (perMig[(size_t) i] == perMig[(size_t) (i - p)]) ++iguals; }
                    if (total > 0 && iguals >= 0.75 * total) { periode = p; break; }
                }
                int anterior = -2;
                for (int i = 0; i < std::min (periode, len); ++i)
                {
                    const int q = perMig[(size_t) i];
                    if (q == anterior || q < 0) { anterior = q; continue; }
                    s.graus.push_back (grau (q % 12, q >= 12, a.to));
                    anterior = q;
                }
            }
        }
    }

    void milloraAmbBaix (Analisi& a, const std::vector<int>& baixPerMig)
    {
        if (! a.correcte || a.puntsMig.empty()) return;
        auto cami = viterbiAcords (a.puntsMig, [&] (int m, int q)
        {
            double e = diatonic (q % 12, q >= 12, a.to, a.menor) ? 0.025 : 0.0;
            if ((size_t) m < baixPerMig.size() && baixPerMig[(size_t) m] >= 0)
            {
                const int rel = ((baixPerMig[(size_t) m] - q % 12) % 12 + 12) % 12;
                if (rel == 0) e += 0.12;                                  // el baix toca l'arrel: és l'acord
                else if (rel == (q >= 12 ? 3 : 4) || rel == 7) e += 0.03; // una nota de l'acord: inversió possible
                else e -= 0.03;                                           // el baix no és de l'acord
            }
            return e;
        });
        construeixAcords (a, cami, &baixPerMig);
        grausSeccions (a);
    }

    // =============================================================================================================
    std::vector<float> redueix (const float* mono, size_t n, double fs, double& fsNova)
    {
        const int d = std::max (1, (int) std::floor (fs / 11025.0 + 0.25));
        fsNova = fs / d;
        if (d == 1) return std::vector<float> (mono, mono + n);
        // Filtre passabaixos (sinc amb finestra de Blackman) tallant a ~0,45 de la freqüència nova.
        const int taps = 16 * d + 1, mig = taps / 2;
        const double tall = 0.45 / d;
        std::vector<float> h ((size_t) taps);
        double suma = 0.0;
        for (int i = 0; i < taps; ++i)
        {
            const double x = i - mig;
            const double sinc = x == 0.0 ? 2.0 * tall : std::sin (2.0 * pi * tall * x) / (pi * x);
            const double w = 0.42 - 0.5 * std::cos (2.0 * pi * i / (taps - 1)) + 0.08 * std::cos (4.0 * pi * i / (taps - 1));
            h[(size_t) i] = (float) (sinc * w);
            suma += sinc * w;
        }
        for (auto& v : h) v = (float) (v / suma);
        std::vector<float> r;
        r.reserve (n / (size_t) d + 1);
        for (size_t i = 0; i < n; i += (size_t) d)
        {
            double acc = 0.0;
            for (int k = 0; k < taps; ++k)
            {
                const long long j = (long long) i + k - mig;
                if (j >= 0 && (size_t) j < n) acc += (double) h[(size_t) k] * mono[j];
            }
            r.push_back ((float) acc);
        }
        return r;
    }

    // =============================================================================================================
    Analisi analitza (const float* x, size_t n, double fs, const std::function<bool (float)>& progres)
    {
        Analisi a;
        auto avanca = [&] (float p) { return ! progres || progres (p); };
        if (x == nullptr || n == 0 || fs < 4000.0) { a.error = "No hi ha so"; return a; }
        a.durada = (double) n / fs;
        if (a.durada < 20.0) { a.error = "La cançó és massa curta (menys de 20 segons)"; return a; }
        if (a.durada > 1200.0) { a.error = "La cançó és massa llarga (més de 20 minuts)"; return a; }

        // ---- 1. Envolupant d'atacs (flux espectral), ~11,6 ms per trama ----
        const int nO = potencia2 (0.09 * fs);
        const int hopO = std::max (1, (int) std::lround (fs * 0.0116));
        const double fpsO = fs / hopO;
        const int numO = (int) (n / (size_t) hopO) + 1;
        std::vector<double> onset ((size_t) numO, 0.0), onsetBaix ((size_t) numO, 0.0);
        {
            Espectre e (nO);
            std::vector<float> abans ((size_t) nO / 2, 0.0f);
            const int kBaix = std::max (1, (int) (150.0 * nO / fs));
            const int kMax = std::min (nO / 2, (int) (5000.0 * nO / fs));
            for (int t = 0; t < numO; ++t)
            {
                e.fes (x, n, (long long) t * hopO - nO / 2);
                double fl = 0.0, fb = 0.0;
                for (int k = 1; k < kMax; ++k)
                {
                    const float v = std::log1p (100.0f * e.mag[(size_t) k]);
                    const float d = v - abans[(size_t) k];
                    if (d > 0.0f) { fl += d; if (k < kBaix) fb += d; }
                    abans[(size_t) k] = v;
                }
                onset[(size_t) t] = fl;
                onsetBaix[(size_t) t] = fb;
                if (t % 2000 == 0 && ! avanca (0.35f * t / numO)) return a;
            }
            // Es treu la mitjana local (~0,5 s) i es normalitza.
            auto treuMitjana = [&] (std::vector<double>& o)
            {
                const int w = std::max (1, (int) (0.25 * fpsO));
                std::vector<double> acum ((size_t) numO + 1, 0.0);
                for (int i = 0; i < numO; ++i) acum[(size_t) i + 1] = acum[(size_t) i] + o[(size_t) i];
                std::vector<double> r ((size_t) numO);
                double sd = 0.0;
                for (int i = 0; i < numO; ++i)
                {
                    const int i0 = std::max (0, i - w), i1 = std::min (numO, i + w + 1);
                    r[(size_t) i] = std::max (0.0, o[(size_t) i] - (acum[(size_t) i1] - acum[(size_t) i0]) / (i1 - i0));
                    sd += r[(size_t) i] * r[(size_t) i];
                }
                sd = std::sqrt (sd / numO);
                if (sd > 0.0) for (auto& v : r) v /= sd;
                o.swap (r);
            };
            treuMitjana (onset);
            treuMitjana (onsetBaix);
        }

        // ---- 2. Tempo: autocorrelació de l'envolupant, amb preferència per 70–180 BPM ----
        auto lagDeBpm = [&] (double bpm) { return 60.0 * fpsO / bpm; };
        const int lagMin = (int) std::floor (lagDeBpm (240.0)), lagMax = (int) std::ceil (lagDeBpm (45.0));
        std::vector<double> ac ((size_t) (2 * lagMax + 2), 0.0);
        for (int lag = lagMin / 2; lag <= std::min (2 * lagMax + 1, numO - 1); ++lag)
        {
            double s = 0.0;
            for (int i = lag; i < numO; ++i) s += onset[(size_t) i] * onset[(size_t) (i - lag)];
            ac[(size_t) lag] = s / (numO - lag);
        }
        auto puntuaLag = [&] (double lag)
        {
            const int l = (int) std::lround (lag);
            if (l < 1 || l + 1 >= (int) ac.size()) return 0.0;
            double s = ac[(size_t) l];
            const int l2 = 2 * l;
            if (l2 + 1 < (int) ac.size()) s += 0.5 * std::max ({ ac[(size_t) l2 - 1], ac[(size_t) l2], ac[(size_t) l2 + 1] });
            const int lm = l / 2;   // el mig temps (les corxeres) també ajuda
            if (lm > 1) s += 0.25 * std::max ({ ac[(size_t) lm - 1], ac[(size_t) lm], ac[(size_t) lm + 1] });
            return s;
        };
        auto preferencia = [] (double bpm)
        {
            const double o = std::log2 (bpm / 118.0);
            return std::exp (-0.5 * (o / 0.75) * (o / 0.75));
        };
        double millorLag = 0.0, millorP = -1.0;
        std::vector<double> puntuacions;
        for (int lag = lagMin; lag <= lagMax; ++lag)
        {
            const double bpm = 60.0 * fpsO / lag;
            const double p = puntuaLag (lag) * preferencia (bpm);
            puntuacions.push_back (p);
            if (p > millorP) { millorP = p; millorLag = lag; }
        }
        if (millorP <= 0.0) { a.error = "No s'hi troba cap ritme"; return a; }
        {
            // Afinar amb una paràbola.
            const int l = (int) millorLag;
            const double y0 = puntuaLag (l - 1), y1 = puntuaLag (l), y2 = puntuaLag (l + 1);
            const double den = y0 - 2.0 * y1 + y2;
            if (std::abs (den) > 1e-12) millorLag = l + std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5);
            auto ordenades = puntuacions;
            std::sort (ordenades.begin(), ordenades.end());
            const double mediana = ordenades[ordenades.size() / 2];
            a.seguretatBpm = (float) std::clamp ((millorP / std::max (1e-9, mediana) - 1.5) / 4.0, 0.0, 1.0);
        }
        double periode = millorLag;   // trames per temps
        if (! avanca (0.4f)) return a;

        // ---- 3. Seguiment dels temps (Ellis 2007) ----
        std::vector<double> temps;
        auto segueix = [&]
        {
            temps.clear();
            std::vector<double> cum ((size_t) numO), o = onset;
            std::vector<int> ant ((size_t) numO, -1);
            const double tensio = 100.0;
            for (int t = 0; t < numO; ++t)
            {
                double millor = 0.0;
                int qui = -1;
                const int t0 = t - (int) std::round (2.0 * periode), t1 = t - (int) std::round (periode / 2.0);
                for (int tau = std::max (0, t0); tau <= t1; ++tau)
                {
                    const double l = std::log ((t - tau) / periode);
                    const double v = cum[(size_t) tau] - tensio * l * l;
                    if (qui < 0 || v > millor) { millor = v; qui = tau; }
                }
                cum[(size_t) t] = o[(size_t) t] + (qui >= 0 ? std::max (0.0, millor) : 0.0);
                ant[(size_t) t] = (qui >= 0 && millor > 0.0) ? qui : -1;
            }
            int t = numO - 1;
            double mx = -1.0;
            for (int i = std::max (0, numO - (int) std::ceil (periode)); i < numO; ++i)
                if (cum[(size_t) i] > mx) { mx = cum[(size_t) i]; t = i; }
            std::vector<int> cops;
            while (t >= 0) { cops.push_back (t); t = ant[(size_t) t]; }
            std::reverse (cops.begin(), cops.end());
            for (int c : cops) temps.push_back ((double) c / fpsO);
        };
        segueix();
        // Si a mig camí entre dos temps hi ha cops tan forts com als temps (la caixa d'un rock ràpid), el tempo és el doble.
        if (temps.size() > 16 && 60.0 * fpsO / (periode / 2.0) <= 210.0)
        {
            auto pic = [&] (const std::vector<double>& o, double t)
            {
                const int c = (int) std::lround (t * fpsO);
                double m = 0.0;
                for (int d = -1; d <= 1; ++d) if (c + d >= 0 && c + d < numO) m = std::max (m, o[(size_t) (c + d)]);
                return m;
            };
            // «Quant de greu» té cada cop (bombo = molt; caixa i xarles = poc).
            auto greu = [&] (double t) { const double b = pic (onsetBaix, t), g = pic (onset, t); return b / (b + g + 1e-9); };
            double entreTemps = 0.0, ambMig = 0.0;
            int q = 0;
            for (size_t i = 0; i + 1 < temps.size(); ++i)
            {
                const double g0 = greu (temps[i]), g1 = greu (temps[i + 1]), gm = greu (0.5 * (temps[i] + temps[i + 1]));
                entreTemps += std::abs (g0 - g1);
                ambMig += std::abs (g0 - gm);
                ++q;
            }
            entreTemps /= std::max (1, q);
            ambMig /= std::max (1, q);
            // Amb el tempo bo, el bombo i la caixa s'alternen d'un temps a l'altre; amb la meitat, s'alternen amb el mig.
            if (ambMig > 0.2 && ambMig > 1.5 * entreTemps)
            {
                periode /= 2.0;
                segueix();
            }
        }
        if (temps.size() < 16) { a.error = "No s'hi troben prou temps"; return a; }
        {
            std::vector<double> ibi;
            for (size_t i = 1; i < temps.size(); ++i) ibi.push_back (temps[i] - temps[i - 1]);
            std::sort (ibi.begin(), ibi.end());
            const double med = ibi[ibi.size() / 2];
            // Mitjana dels intervals propers a la mediana: més precís.
            double s = 0.0;
            int k = 0;
            for (double v : ibi) if (std::abs (v - med) < 0.08 * med) { s += v; ++k; }
            a.bpm = 60.0 / (k > 0 ? s / k : med);
            a.bpm = std::round (a.bpm * 10.0) / 10.0;
            const double doble = a.bpm * 2.0, meitat = a.bpm / 2.0;
            a.bpmAlternatiu = puntuaLag (lagDeBpm (doble)) * preferencia (doble) >= puntuaLag (lagDeBpm (meitat)) * preferencia (meitat)
                                ? doble : meitat;
            if (a.bpmAlternatiu > 240.0) a.bpmAlternatiu = meitat;
            if (a.bpmAlternatiu < 40.0) a.bpmAlternatiu = doble;
        }
        a.temps = temps;
        if (! avanca (0.45f)) return a;

        // ---- 4. Cromagrama, baix i bandes d'energia per trames (~46 ms) i per temps ----
        const int nC = potencia2 (0.36 * fs);
        const int hopC = std::max (1, (int) std::lround (fs * 0.046));
        const int numC = (int) (n / (size_t) hopC) + 1;
        struct Trama { Croma croma {}, baix {}; double e = 0.0, eb = 0.0, em = 0.0, ea = 0.0; };
        std::vector<Trama> trames ((size_t) numC);
        {
            Espectre e (nC);
            const int kMin = std::max (1, (int) std::floor (55.0 * nC / fs));
            const int kMax = std::min (nC / 2 - 1, (int) std::ceil (std::min (2200.0, fs * 0.45) * nC / fs));
            std::vector<int> pc ((size_t) nC / 2, -1);
            std::vector<float> pes ((size_t) nC / 2, 0.0f);
            for (int k = kMin; k <= kMax; ++k)
            {
                const double f = k * fs / nC;
                const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
                pc[(size_t) k] = (((int) std::lround (midi)) % 12 + 12) % 12;
                pes[(size_t) k] = (float) std::max (0.0, 1.0 - 2.0 * std::abs (midi - std::round (midi)));
            }
            const int kB = (int) (200.0 * nC / fs), kM = (int) (2000.0 * nC / fs);
            for (int t = 0; t < numC; ++t)
            {
                e.fes (x, n, (long long) t * hopC - nC / 2);
                auto& tr = trames[(size_t) t];
                for (int k = 1; k < nC / 2; ++k)
                {
                    const double m2 = (double) e.mag[(size_t) k] * e.mag[(size_t) k];
                    tr.e += m2;
                    if (k < kB) tr.eb += m2; else if (k < kM) tr.em += m2; else tr.ea += m2;
                    if (k >= kMin && k <= kMax && pc[(size_t) k] >= 0)
                    {
                        const double v = std::sqrt ((double) e.mag[(size_t) k]) * pes[(size_t) k];
                        tr.croma[(size_t) pc[(size_t) k]] += v;
                        if (k * fs / nC < 200.0) tr.baix[(size_t) pc[(size_t) k]] += v;
                    }
                }
                if (t % 500 == 0 && ! avanca (0.45f + 0.35f * t / numC)) return a;
            }
        }
        // Per temps: suma de les trames que cauen dins [temps i, temps i+1).
        const int numT = (int) temps.size() - 1;
        std::vector<Trama> perTemps ((size_t) numT);
        std::vector<double> atacBaix ((size_t) numT, 0.0);
        for (int i = 0; i < numT; ++i)
        {
            const int c0 = (int) std::floor (temps[(size_t) i] * fs / hopC), c1 = std::max (c0 + 1, (int) std::floor (temps[(size_t) i + 1] * fs / hopC));
            auto& pt = perTemps[(size_t) i];
            for (int c = std::max (0, c0); c < std::min (numC, c1); ++c)
            {
                const auto& tr = trames[(size_t) c];
                for (int k = 0; k < 12; ++k) { pt.croma[(size_t) k] += tr.croma[(size_t) k]; pt.baix[(size_t) k] += tr.baix[(size_t) k]; }
                pt.e += tr.e; pt.eb += tr.eb; pt.em += tr.em; pt.ea += tr.ea;
            }
            const int o = (int) std::lround (temps[(size_t) i] * fpsO);
            for (int d = -2; d <= 2; ++d)
                if (o + d >= 0 && o + d < numO) atacBaix[(size_t) i] = std::max (atacBaix[(size_t) i], onsetBaix[(size_t) (o + d)]);
        }

        // ---- 5. El primer temps del compàs (4 temps): on canvien més els acords i on pica més el baix ----
        auto cromaNorm = [] (Croma c)
        {
            const double mn = *std::min_element (c.begin(), c.end());
            for (auto& v : c) v -= mn;
            const double nn = norma (c);
            if (nn > 0.0) for (auto& v : c) v /= nn;
            return c;
        };
        int fase = 0;
        {
            std::array<double, 4> punts {};
            std::array<int, 4> quants {};
            for (int i = 1; i < numT; ++i)
            {
                const auto c0 = cromaNorm (perTemps[(size_t) i - 1].croma), c1 = cromaNorm (perTemps[(size_t) i].croma);
                double dot = 0.0;
                for (int k = 0; k < 12; ++k) dot += c0[(size_t) k] * c1[(size_t) k];
                punts[(size_t) (i % 4)] += (1.0 - dot) * 2.0 + 0.3 * atacBaix[(size_t) i];
                ++quants[(size_t) (i % 4)];
            }
            for (int f = 1; f < 4; ++f)
                if (quants[(size_t) f] > 0 && punts[(size_t) f] / quants[(size_t) f] > punts[(size_t) fase] / std::max (1, quants[(size_t) fase])) fase = f;
        }
        const int numCompassos = (numT - fase) / 4;
        if (numCompassos < 4) { a.error = "No s'hi troben prou compassos"; return a; }
        a.iniciCompas = temps[(size_t) fase];

        // ---- 6. Acords per mitjos compassos (Viterbi sobre majors i menors) ----
        const auto pl = plantilles();
        const int numM = numCompassos * 2;
        std::vector<std::array<double, 24>> punt ((size_t) numM);
        std::vector<double> energiaM ((size_t) numM, 0.0);
        Croma global {};
        for (int m = 0; m < numM; ++m)
        {
            Croma c {}, b {};
            double e = 0.0;
            for (int k = 0; k < 2; ++k)
            {
                const auto& pt = perTemps[(size_t) (fase + m * 2 + k)];
                for (int j = 0; j < 12; ++j) { c[(size_t) j] += pt.croma[(size_t) j]; b[(size_t) j] += pt.baix[(size_t) j]; }
                e += pt.e;
            }
            energiaM[(size_t) m] = e;
            const auto cn = cromaNorm (c);
            for (int j = 0; j < 12; ++j) global[(size_t) j] += cn[(size_t) j] * std::sqrt (e);
            const double bMax = *std::max_element (b.begin(), b.end());
            for (int q = 0; q < 24; ++q)
            {
                double dot = 0.0;
                for (int j = 0; j < 12; ++j) dot += cn[(size_t) j] * pl[(size_t) q][(size_t) j];
                if (bMax > 0.0) dot += 0.08 * b[(size_t) (q % 12)] / bMax;
                punt[(size_t) m][(size_t) q] = dot;
            }
        }
        const double eMaxM = *std::max_element (energiaM.begin(), energiaM.end());
        a.puntsMig.resize ((size_t) numM);
        a.energiaMig.resize ((size_t) numM);
        for (int m = 0; m < numM; ++m)
        {
            for (int q = 0; q < 24; ++q) a.puntsMig[(size_t) m][(size_t) q] = (float) punt[(size_t) m][(size_t) q];
            a.energiaMig[(size_t) m] = (float) energiaM[(size_t) m];
        }
        auto cami = viterbiAcords (a.puntsMig, [] (int, int) { return 0.0; });
        if (! avanca (0.85f)) return a;

        // ---- 7. Tonalitat: perfil de notes + quina tríada fa de casa ----
        {
            double gl[12];
            for (int j = 0; j < 12; ++j) gl[j] = global[(size_t) j];
            std::vector<double> durTriada (24, 0.0);
            double total = 0.0;
            for (int m = 0; m < numM; ++m)
            {
                const double w = eMaxM > 0.0 && energiaM[(size_t) m] > eMaxM * 1e-3 ? 1.0 : 0.0;
                durTriada[(size_t) cami[(size_t) m]] += w;
                total += w;
            }
            int ultim = -1;
            for (int m = numM - 1; m >= 0; --m) if (energiaM[(size_t) m] > eMaxM * 0.01) { ultim = cami[(size_t) m]; break; }
            int primer = -1;
            for (int m = 0; m < numM; ++m) if (energiaM[(size_t) m] > eMaxM * 0.01) { primer = cami[(size_t) m]; break; }
            struct Cand { int to; bool menor; double p; };
            std::vector<Cand> cands;
            for (int menor = 0; menor < 2; ++menor)
                for (int to = 0; to < 12; ++to)
                {
                    double prof[12];
                    for (int j = 0; j < 12; ++j) prof[j] = (menor ? perfilMenor : perfilMajor)[((j - to) % 12 + 12) % 12];
                    double p = correlacio (gl, prof, 12);
                    const int triada = (menor ? 12 : 0) + to;
                    if (total > 0.0) p += 0.45 * durTriada[(size_t) triada] / total;
                    if (ultim == triada) p += 0.08;
                    if (primer == triada) p += 0.05;
                    // la dominant major (V) també apunta a la tònica
                    if (total > 0.0) p += 0.1 * durTriada[(size_t) ((to + 7) % 12)] / total;
                    cands.push_back ({ to, menor != 0, p });
                }
            std::sort (cands.begin(), cands.end(), [] (const Cand& p, const Cand& q) { return p.p > q.p; });
            a.to = cands[0].to;
            a.menor = cands[0].menor;
            a.toAlternatiu = cands[1].to;
            a.menorAlternatiu = cands[1].menor;
            a.seguretatTon = (float) std::clamp ((cands[0].p - cands[1].p) * 6.0 + 0.3, 0.0, 1.0);
        }
        // Es repeteix el Viterbi amb una mica de preferència pels acords de la tonalitat.
        cami = viterbiAcords (a.puntsMig, [&] (int, int q) { return diatonic (q % 12, q >= 12, a.to, a.menor) ? 0.025 : 0.0; });

        // ---- 8. Acords (ajuntant els iguals seguits; els mitjos compassos en silenci no en tenen) ----
        construeixAcords (a, cami);

        // ---- 9. Per compàs: energia, cromagrama i timbre ----
        std::vector<double> eDb ((size_t) numCompassos);
        std::vector<std::array<double, 16>> carac ((size_t) numCompassos);
        {
            double eMax = -1e9;
            for (int k = 0; k < numCompassos; ++k)
            {
                Trama s;
                for (int j = 0; j < 4; ++j)
                {
                    const auto& pt = perTemps[(size_t) (fase + k * 4 + j)];
                    for (int i = 0; i < 12; ++i) s.croma[(size_t) i] += pt.croma[(size_t) i];
                    s.e += pt.e; s.eb += pt.eb; s.em += pt.em; s.ea += pt.ea;
                }
                eDb[(size_t) k] = 10.0 * std::log10 (s.e + 1e-12);
                eMax = std::max (eMax, eDb[(size_t) k]);
                const auto cn = cromaNorm (s.croma);
                for (int i = 0; i < 12; ++i) carac[(size_t) k][(size_t) i] = cn[(size_t) i];
                const double tot = s.eb + s.em + s.ea + 1e-12;
                carac[(size_t) k][12] = s.eb / tot;
                carac[(size_t) k][13] = s.em / tot;
                carac[(size_t) k][14] = s.ea / tot;
                carac[(size_t) k][15] = 0.0;   // energia (més avall)
            }
            a.energiaCompas.resize ((size_t) numCompassos);
            for (int k = 0; k < numCompassos; ++k)
            {
                const float en = (float) std::clamp ((eDb[(size_t) k] - (eMax - 24.0)) / 24.0, 0.0, 1.0);
                a.energiaCompas[(size_t) k] = en;
                carac[(size_t) k][15] = en;
            }
        }

        // ---- 10. Estructura: semblança entre compassos, canvis de part i parts iguals ----
        {
            const int N = numCompassos;
            auto sembla = [&] (int i, int j)
            {
                double dc = 0.0;
                for (int k = 0; k < 12; ++k) dc += carac[(size_t) i][(size_t) k] * carac[(size_t) j][(size_t) k];
                double dt = 0.0;
                for (int k = 12; k < 15; ++k) dt += std::abs (carac[(size_t) i][(size_t) k] - carac[(size_t) j][(size_t) k]);
                const double de = std::abs (carac[(size_t) i][15] - carac[(size_t) j][15]);
                return dc - 1.2 * dt - 1.0 * de;   // 1 = iguals
            };
            std::vector<std::vector<float>> S ((size_t) N, std::vector<float> ((size_t) N));
            for (int i = 0; i < N; ++i)
                for (int j = i; j < N; ++j)
                    S[(size_t) i][(size_t) j] = S[(size_t) j][(size_t) i] = (float) sembla (i, j);

            // Novetat amb un nucli de tauler d'escacs de 4+4 compassos.
            const int L = 4;
            std::vector<double> nov ((size_t) N + 1, 0.0);
            for (int b = 1; b < N; ++b)
            {
                double s = 0.0;
                int q = 0;
                for (int i = std::max (0, b - L); i < std::min (N, b + L); ++i)
                    for (int j = std::max (0, b - L); j < std::min (N, b + L); ++j)
                    {
                        if (i == j) continue;
                        const bool mateixCostat = (i < b) == (j < b);
                        s += mateixCostat ? S[(size_t) i][(size_t) j] : -S[(size_t) i][(size_t) j];
                        ++q;
                    }
                nov[(size_t) b] = q > 0 ? s / q : 0.0;
            }
            // Pics: màxims locals clars, separats almenys 4 compassos, preferint els múltiples de 4.
            std::vector<double> ordenat (nov.begin() + 1, nov.begin() + N);
            std::sort (ordenat.begin(), ordenat.end());
            const double llindar = std::max (0.05, ordenat[(size_t) (ordenat.size() * 3 / 4)]);
            std::vector<int> candidats;
            for (int b = 2; b <= N - 2; ++b)
                if (nov[(size_t) b] >= llindar && nov[(size_t) b] >= nov[(size_t) b - 1] && nov[(size_t) b] >= nov[(size_t) b + 1])
                    candidats.push_back (b);
            std::sort (candidats.begin(), candidats.end(), [&] (int p, int q)
            {
                const double bp = nov[(size_t) p] * (p % 4 == 0 ? 1.15 : 1.0), bq = nov[(size_t) q] * (q % 4 == 0 ? 1.15 : 1.0);
                return bp > bq;
            });
            std::vector<int> limits;
            for (int c : candidats)
            {
                bool lluny = c >= 2 && N - c >= 2;
                for (int l : limits) lluny = lluny && std::abs (l - c) >= 4;
                if (lluny) limits.push_back (c);
            }
            limits.push_back (0);
            limits.push_back (N);
            std::sort (limits.begin(), limits.end());
            limits.erase (std::unique (limits.begin(), limits.end()), limits.end());

            // Les parts iguals: es comparen compàs a compàs (alineades a l'inici) i es fa la mitjana.
            struct Tros { int ini, fi; int grup = -1; double energia = 0.0; };
            std::vector<Tros> trossos;
            for (size_t i = 0; i + 1 < limits.size(); ++i)
            {
                Tros t { limits[i], limits[i + 1] };
                for (int k = t.ini; k < t.fi; ++k) t.energia += a.energiaCompas[(size_t) k];
                t.energia /= (t.fi - t.ini);
                trossos.push_back (t);
            }
            auto semblaTros = [&] (const Tros& p, const Tros& q)
            {
                const int lp = p.fi - p.ini, lq = q.fi - q.ini;
                const int l = std::min (lp, lq);
                double s = 0.0;
                for (int k = 0; k < l; ++k) s += S[(size_t) (p.ini + k)][(size_t) (q.ini + k)];
                s /= l;
                const double proporcio = (double) l / std::max (lp, lq);
                return s - 0.25 * (1.0 - proporcio);
            };
            int grups = 0;
            std::vector<int> representant;
            for (auto& t : trossos)
            {
                int millor = -1;
                double ms = 0.0;
                for (int g = 0; g < grups; ++g)
                {
                    double s = 0.0;
                    int q = 0;
                    for (auto& u : trossos) if (u.grup == g) { s += semblaTros (t, u); ++q; }
                    s /= std::max (1, q);
                    if (s > ms) { ms = s; millor = g; }
                }
                if (millor >= 0 && ms > 0.62) t.grup = millor;
                else t.grup = grups++;
            }
            // Dos trossos seguits del mateix grup són una sola part (es tornen a ajuntar).
            std::vector<Tros> parts;
            for (auto& t : trossos)
            {
                if (! parts.empty() && parts.back().grup == t.grup)
                {
                    auto& p = parts.back();
                    p.energia = (p.energia * (p.fi - p.ini) + t.energia * (t.fi - t.ini)) / (t.fi - p.ini);
                    p.fi = t.fi;
                }
                else parts.push_back (t);
            }
            // Lletres en ordre d'aparició.
            std::map<int, char> lletra;
            for (auto& p : parts) if (! lletra.count (p.grup)) lletra[p.grup] = (char) ('A' + (int) lletra.size());

            // Noms suposats.
            std::map<int, int> vegades;
            std::map<int, double> energia;
            std::map<int, int> primeraVegada;
            for (size_t i = 0; i < parts.size(); ++i)
            {
                ++vegades[parts[i].grup];
                energia[parts[i].grup] += parts[i].energia;
                if (! primeraVegada.count (parts[i].grup)) primeraVegada[parts[i].grup] = (int) i;
            }
            for (auto& [g, e] : energia) e /= vegades[g];
            // Un grup que només surt al principi i al final és la intro i el final (s'assemblen sovint), no una estrofa.
            std::set<int> extrems;
            if (parts.size() > 2 && parts.front().grup == parts.back().grup && vegades[parts.front().grup] == 2) extrems.insert (parts.front().grup);
            int tornada = -1;
            for (auto& [g, v] : vegades)
            {
                if (v < 2 || extrems.count (g)) continue;
                const bool esIntro = primeraVegada[g] == 0 && parts.size() > 2;
                if (esIntro && vegades.size() > 2) continue;
                if (tornada < 0 || energia[g] > energia[tornada] + 0.02 || (std::abs (energia[g] - energia[tornada]) <= 0.02 && v > vegades[tornada]))
                    tornada = g;
            }
            int estrofa = -1;
            for (auto& [g, v] : vegades)
            {
                if (v < 2 || g == tornada || extrems.count (g)) continue;
                if (estrofa < 0 || primeraVegada[g] < primeraVegada[estrofa]) estrofa = g;
            }
            std::map<int, std::string> nomGrup;
            for (size_t i = 0; i < parts.size(); ++i)
            {
                const int g = parts[i].grup;
                std::string nom;
                if (g == tornada) nom = "Tornada";
                else if (g == estrofa) nom = "Estrofa";
                else if ((vegades[g] == 1 || extrems.count (g)) && i == 0) nom = "Intro";
                else if ((vegades[g] == 1 || extrems.count (g)) && i + 1 == parts.size()) nom = "Final";
                else if (vegades[g] >= 2 && i + 1 < parts.size() && parts[i + 1].grup == tornada && parts[i].fi - parts[i].ini <= 4)
                    nom = "Pre-tornada";
                else if (vegades[g] == 1) nom = "Pont";
                else
                {
                    if (! nomGrup.count (g)) nomGrup[g] = std::string ("Part ") + lletra[g];
                    nom = nomGrup[g];
                }
                Seccio s;
                s.lletra = lletra[g];
                s.nom = nom;
                s.compasIni = parts[i].ini;
                s.compasFi = parts[i].fi;
                s.energia = (float) parts[i].energia;
                a.seccions.push_back (s);
            }
        }

        // ---- 11. La progressió de cada part ----
        grausSeccions (a);

        avanca (1.0f);
        a.correcte = true;
        return a;
    }
}
