#include "mibase/LectorCancons.h"
#include "mibase/DadesCanco.h"
#include "mibase/FFT.h"
#include "mibase/Harmonia.h"
#include "mibase/LectorEstructura.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <cstdlib>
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

        /** 1.71: les arrels que sonen sense tercera (fonamental i quinta, i gairebé res de la tercera): un power chord.
            Per a aquestes, major i menor queden igualats (decidirà el context) i es marquen al bit de la màscara. */
        uint16_t igualaSenseTercera (const Croma& cn, double* punts24)
        {
            uint16_t mascara = 0;
            for (int r = 0; r < 12; ++r)
            {
                const double base = std::min (cn[(size_t) r], cn[(size_t) ((r + 7) % 12)]);
                const double tercera = std::max (cn[(size_t) ((r + 3) % 12)], cn[(size_t) ((r + 4) % 12)]);
                if (base > 0.25 && tercera < 0.4 * base)
                {
                    const double v = std::max (punts24[r], punts24[12 + r]);
                    punts24[r] = punts24[12 + r] = v;
                    mascara = (uint16_t) (mascara | (1u << r));
                }
            }
            return mascara;
        }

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

        Croma aCroma (const std::array<float, 12>& c) { Croma r {}; for (int k = 0; k < 12; ++k) r[(size_t) k] = c[(size_t) k]; return r; }

        /** 1.66: el primer temps del compàs (pas 5): on canvien més els acords i on pica més el baix. */
        int faseDe (const Escoltat& esc, int N = 4)
        {
            const auto& perTemps = esc.perTemps;
            const int numT = (int) perTemps.size();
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
                N = std::clamp (N, 2, 4);
                for (int i = 1; i < numT; ++i)
                {
                    const auto c0 = cromaNorm (aCroma (perTemps[(size_t) i - 1].croma)), c1 = cromaNorm (aCroma (perTemps[(size_t) i].croma));
                    double dot = 0.0;
                    for (int k = 0; k < 12; ++k) dot += c0[(size_t) k] * c1[(size_t) k];
                    punts[(size_t) (i % N)] += (1.0 - dot) * 2.0 + 0.3 * perTemps[(size_t) i].atacBaix;
                    ++quants[(size_t) (i % N)];
                }
                for (int f = 1; f < N; ++f)
                    if (quants[(size_t) f] > 0 && punts[(size_t) f] / quants[(size_t) f] > punts[(size_t) fase] / std::max (1, quants[(size_t) fase])) fase = f;
            }

            return fase;
        }

        /** 1.64: l'afinació de la cançó (semitons respecte de La 440, −0,5..0,5): on cauen els pics de l'espectre
            dins de cada semitò, de mitjana (circular, pesada per la força del pic). */
        double estimaAfinacio (const float* x, size_t n, double fs)
        {
            const int nC = potencia2 (0.36 * fs);
            Espectre e (nC);
            const int kMin = std::max (2, (int) std::floor (80.0 * nC / fs));
            const int kMax = std::min (nC / 2 - 2, (int) std::ceil (std::min (2000.0, fs * 0.45) * nC / fs));
            const int quantes = 240;
            double sx = 0.0, sy = 0.0;
            for (int q = 0; q < quantes; ++q)
            {
                const long long ini = (long long) ((double) q / quantes * (double) n);
                if (ini + nC > (long long) n) break;
                e.fes (x, n, ini);
                float mx = 0.0f;
                for (int k = kMin; k <= kMax; ++k) mx = std::max (mx, e.mag[(size_t) k]);
                if (mx <= 0.0f) continue;
                for (int k = kMin; k <= kMax; ++k)
                {
                    const float m = e.mag[(size_t) k];
                    if (m < 0.1f * mx || m < e.mag[(size_t) k - 1] || m < e.mag[(size_t) k + 1]) continue;
                    // el pic exacte (paràbola sobre el logaritme)
                    const double a0 = std::log (e.mag[(size_t) k - 1] + 1e-12), a1 = std::log (m + 1e-12), a2 = std::log (e.mag[(size_t) k + 1] + 1e-12);
                    const double den = a0 - 2.0 * a1 + a2;
                    const double d = std::abs (den) > 1e-12 ? 0.5 * (a0 - a2) / den : 0.0;
                    const double f = (k + std::clamp (d, -0.5, 0.5)) * fs / nC;
                    const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
                    const double ang = 2.0 * pi * (midi - std::round (midi));
                    sx += m * std::cos (ang);
                    sy += m * std::sin (ang);
                }
            }
            if (sx == 0.0 && sy == 0.0) return 0.0;
            return std::atan2 (sy, sx) / (2.0 * pi);
        }

        std::vector<int> viterbiAcords (const std::vector<std::array<float, 24>>& punt, const std::function<double (int, int)>& extra)
        {
            const int numM = (int) punt.size();
            std::vector<int> cami ((size_t) numM);
            if (numM == 0) return cami;
            const double canvi = 0.05;   // 1.36: abans 0,06 (ajuntava acords curts amb el del costat)
            std::vector<std::array<double, 24>> v ((size_t) numM);
            std::vector<std::array<int, 24>> d ((size_t) numM);
            for (int q = 0; q < 24; ++q) v[0][(size_t) q] = punt[0][(size_t) q] + extra (0, q);
            for (int m = 1; m < numM; ++m)
            {
                int qMillor = 0;
                for (int q = 1; q < 24; ++q) if (v[(size_t) m - 1][(size_t) q] > v[(size_t) m - 1][(size_t) qMillor]) qMillor = q;
                for (int q = 0; q < 24; ++q)
                {
                    // 1.62: a mig compàs costa més canviar (els acords solen canviar a l'u)
                    const double queda = v[(size_t) m - 1][(size_t) q], salta = v[(size_t) m - 1][(size_t) qMillor] - (m % 2 == 1 ? canvi * 2.2 : canvi);   // 1.73: abans ×1,6
                    v[(size_t) m][(size_t) q] = std::max (queda, salta) + punt[(size_t) m][(size_t) q] + extra (m, q);
                    d[(size_t) m][(size_t) q] = queda >= salta ? q : qMillor;
                }
            }
            int q = 0;
            for (int k = 1; k < 24; ++k) if (v[(size_t) numM - 1][(size_t) k] > v[(size_t) numM - 1][(size_t) q]) q = k;
            for (int m = numM - 1; m >= 0; --m) { cami[(size_t) m] = q; q = d[(size_t) m][(size_t) q]; }
            // 1.73: les «illes» (un mig compàs diferent entre dos d'iguals: C C G C) només es queden si estan molt clares
            for (int m = 1; m + 1 < numM; ++m)
            {
                const int x = cami[(size_t) m - 1];
                if (cami[(size_t) m + 1] == x && cami[(size_t) m] != x
                    && punt[(size_t) m][(size_t) cami[(size_t) m]] - punt[(size_t) m][(size_t) x] < 0.2f) cami[(size_t) m] = x;
            }
            return cami;
        }

        /** 1.73: preferència pels acords que caben a la tonalitat: els diatònics, i una mica els manllevats habituals
            (bVII, bVI, bIII, iv en major; V i IV majors en menor). Els altres han de sonar clars per sortir. */
        double bonusTon (int q, const Analisi& a)
        {
            if (diatonic (q % 12, q >= 12, a.to, a.menor)) return 0.03;
            const int g = ((q % 12 - a.to) % 12 + 12) % 12;
            const bool m = q >= 12;
            if (! a.menor) return (! m && (g == 10 || g == 8 || g == 3)) || (m && g == 5) ? 0.012 : 0.0;
            return (! m && (g == 7 || g == 5)) ? 0.012 : 0.0;
        }

        /** 1.73: les parts que es repeteixen (la mateixa lletra) fan els mateixos acords: cada mig compàs es reforça amb
            la mitjana dels mateixos llocs de les altres vegades (el soroll d'una vegada es perd, el que hi és sempre queda). */
        void reforcaRepeticions (Analisi& a)
        {
            if (a.seccions.size() < 2 || a.puntsMig.empty()) return;
            std::map<char, std::vector<const Seccio*>> grups;
            for (auto& sc : a.seccions) grups[sc.lletra].push_back (&sc);
            const auto orig = a.puntsMig;
            const size_t n = orig.size();
            for (auto& [ll, g] : grups)
            {
                if (g.size() < 2) continue;
                int L = 1 << 30;
                for (auto* sc : g) L = std::min (L, sc->compasFi - sc->compasIni);
                for (int off = 0; off < 2 * L; ++off)
                {
                    std::array<double, 24> mitjana {};
                    double pes = 0.0;
                    for (auto* sc : g)
                    {
                        const size_t m = (size_t) (sc->compasIni * 2 + off);
                        if (m >= n) continue;
                        const double e = m < a.energiaMig.size() ? std::sqrt (std::max (0.0f, a.energiaMig[m])) : 1.0;
                        for (int q = 0; q < 24; ++q) mitjana[(size_t) q] += e * orig[m][(size_t) q];
                        pes += e;
                    }
                    if (pes <= 0.0) continue;
                    for (auto* sc : g)
                    {
                        const size_t m = (size_t) (sc->compasIni * 2 + off);
                        if (m >= n) continue;
                        for (int q = 0; q < 24; ++q) a.puntsMig[m][(size_t) q] = (float) (0.35 * orig[m][(size_t) q] + 0.65 * mitjana[(size_t) q] / pes);
                    }
                }
            }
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
        (void) t;   // 1.64: sempre amb sostinguts (C#, F#, G#...), que en Roger troba més clars
        return harmonia::nomTo (((arrel % 12) + 12) % 12) + (menorAcord ? "m" : "");
    }

    std::string nomTonalitat (int to, bool menor)
    {
        Tonalitat t;
        t.to = ((to % 12) + 12) % 12;
        t.escala = menor ? 1 : 0;
        return harmonia::nomTo (t.to) + (menor ? " menor" : " major");   // 1.64: sostinguts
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
                    ac.nom += "/" + harmonia::nomTo (ac.baix);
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
                // 1.74: l'acord que ve de la part d'abans i només s'allarga una mica (menys d'un compàs) no és el primer
                // d'aquesta part: es treu del començament
                if (s.compasIni > 0 && perMig.size() > 2)
                {
                    int qAbans = -1;
                    for (auto& ac : a.acords)
                        if ((s.compasIni * 2 - 1) * 0.5 >= ac.compas - 1e-6 && (s.compasIni * 2 - 1) * 0.5 < ac.compas + ac.durada - 1e-6) qAbans = ac.arrel + (ac.menor ? 12 : 0);
                    size_t k = 0;
                    while (k < perMig.size() && perMig[k] == qAbans && qAbans >= 0) ++k;
                    if (k > 0 && k < 2 && k < perMig.size()) perMig.erase (perMig.begin(), perMig.begin() + (long) k);
                }
                const int len = (int) perMig.size();
                const int periode = periodeProgressio (perMig);   // 1.107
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

    void triaTonalitat (Analisi& a, const std::vector<int>& cami, const std::vector<int>* baix)
    {
        const size_t numM = std::min (cami.size(), a.energiaMig.size());
        if (numM == 0) return;
        float eMax = 0.0f;
        for (size_t m = 0; m < numM; ++m) eMax = std::max (eMax, a.energiaMig[m]);
        auto sona = [&] (size_t m) { return a.energiaMig[m] > eMax * 0.01f && cami[m] >= 0; };
        // 1.71: els power chords (sense tercera) valen per l'arrel: 100 + arrel (ni major ni menor)
        auto sensa = [&] (size_t m, int q) { return m < a.senseTercera.size() && ((a.senseTercera[m] >> (q % 12)) & 1u); };
        std::vector<int> ac (numM);
        for (size_t m = 0; m < numM; ++m) ac[m] = cami[m] >= 0 && sensa (m, cami[m]) ? 100 + cami[m] % 12 : cami[m];
        // els acords seguits (per a les cadències) i els que tanquen frase (cada 4 compassos = 8 mitjos) o la cançó
        std::vector<int> seguits;
        for (size_t m = 0; m < numM; ++m) if (sona (m) && (seguits.empty() || seguits.back() != ac[m])) seguits.push_back (ac[m]);
        std::vector<int> finsFrase;
        for (size_t m = 7; m < numM; m += 8) if (sona (m)) finsFrase.push_back (ac[m]);
        int ultim = -1, primer = -1;
        for (size_t m = numM; m-- > 0;) if (sona (m)) { ultim = ac[m]; break; }
        // 1.71: si la cançó s'esvaeix a mitja progressió (el volum baixa mentre els acords continuen canviant), l'últim
        // acord no és el de repòs: no compta
        {
            std::vector<float> es (a.energiaMig.begin(), a.energiaMig.begin() + (long) numM);
            std::nth_element (es.begin(), es.begin() + (long) es.size() / 2, es.end());
            const float mitjana = es[es.size() / 2];
            size_t fi = numM;
            while (fi > 0 && ! sona (fi - 1)) --fi;
            if (fi >= 12)
            {
                const float eFi = a.energiaMig[fi - 1], eAbans = a.energiaMig[fi - 9];
                int canvis = 0;
                for (size_t m = fi - 8; m < fi; ++m) canvis += cami[m] != cami[m - 1];
                if (eFi < 0.4f * mitjana && eFi < 0.7f * eAbans && canvis >= 2) ultim = -1;
            }
        }
        for (size_t m = 0; m < numM; ++m) if (sona (m)) { primer = ac[m]; break; }
        double gl[12];
        double gs = 0.0;
        for (int j = 0; j < 12; ++j) { gl[j] = a.perfilNotes[(size_t) j]; gs += gl[j]; }

        // com hi cap cada acord (grau respecte de la tònica, major o menor): 1 diatònic, menys si és manllevat, negatiu si és de fora
        auto encaix = [] (int grau, bool acordMenor, bool tonMenor)
        {
            if (! tonMenor)
            {
                if (! acordMenor) switch (grau) { case 0: case 5: case 7: return 1.0; case 10: return 0.6; case 2: return 0.45; case 8: case 3: return 0.4; case 4: case 9: return 0.3; default: return -0.7; }
                switch (grau) { case 2: case 4: case 9: return 1.0; case 5: return 0.4; case 0: return 0.05; case 7: return 0.3; default: return -0.7; }
            }
            if (acordMenor) switch (grau) { case 0: case 5: return 1.0; case 7: return 0.6; case 2: return 0.4; case 9: return 0.2; default: return -0.7; }
            switch (grau) { case 3: case 8: case 10: return 1.0; case 7: return 0.9; case 5: return 0.45; case 1: return 0.3; case 0: return 0.25; default: return -0.7; }
        };
        struct Cand { int to; bool menor; double p; };
        std::vector<Cand> cands;
        for (int menor = 0; menor < 2; ++menor)
            for (int to = 0; to < 12; ++to)
            {
                const int tonica = (menor ? 12 : 0) + to;
                auto grauDe = [&] (int q) { return (((q >= 100 ? q - 100 : q % 12) - to) % 12 + 12) % 12; };
                auto esTonica = [&] (int q) { return q >= 100 ? q - 100 == to : q == tonica; };
                double fit = 0.0, dur = 0.0, temps = 0.0;
                for (size_t m = 0; m < numM; ++m)
                {
                    if (! sona (m)) continue;
                    const int g = grauDe (cami[m]);
                    if (sensa (m, cami[m]))   // power chord: no diu si és major o menor
                    {
                        fit += std::max (encaix (g, false, menor != 0), encaix (g, true, menor != 0));
                        if (cami[m] % 12 == to) temps += 1.0;
                    }
                    else
                    {
                        fit += encaix (g, cami[m] >= 12, menor != 0);
                        if (cami[m] == tonica) temps += 1.0;
                    }
                    dur += 1.0;
                }
                if (dur <= 0.0) continue;
                double p = 1.5 * fit / dur;                      // quins acords hi caben (el més important)
                p += 0.6 * temps / dur;                          // quanta estona hi és, la tònica
                if (! finsFrase.empty())                         // on reposa: els finals de frase (n'hi ha que acaben al V)
                {
                    int n = 0;
                    for (int q : finsFrase) n += esTonica (q);
                    p += 0.2 * n / (double) finsFrase.size();
                }
                // cadències cap a la tònica: la forta (V→I, V→i) i les suaus (IV→I, bVII→I, iv→i)
                int forta = 0, suau = 0;
                for (size_t k = 1; k < seguits.size(); ++k)
                {
                    if (! esTonica (seguits[k])) continue;
                    const int g = grauDe (seguits[k - 1]);
                    const bool m2 = seguits[k - 1] >= 12 && seguits[k - 1] < 100;
                    if (g == 7 && ! m2) ++forta;
                    else if (g == 5 || (g == 10 && ! m2)) ++suau;
                }
                p += 0.3 * std::min (1.0, forta / 3.0) + 0.12 * std::min (1.0, suau / 4.0);
                if (baix != nullptr && ! baix->empty())   // 1.71: el baix als finals de frase (quan és clar)
                {
                    int n = 0, total = 0;
                    for (size_t m = 7; m < numM && m < baix->size(); m += 8)
                        if ((*baix)[m] >= 0) { ++total; n += (*baix)[m] == to; }
                    if (total > 0) p += 0.15 * n / (double) total;
                }
                if (ultim >= 0 && esTonica (ultim)) p += 0.12;                  // la cançó s'acaba a casa (si el final no s'esvaeix)
                if (primer >= 0 && esTonica (primer)) p += 0.02;                 // començar-hi compta poc (moltes comencen pel vi o el IV)
                if (gs > 0.0)
                {
                    double prof[12];
                    for (int j = 0; j < 12; ++j) prof[j] = (menor ? perfilMenor : perfilMajor)[((j - to) % 12 + 12) % 12];
                    p += 0.4 * correlacio (gl, prof, 12);        // i les notes que sonen (una nota de fora la delata)
                }
                cands.push_back ({ to, menor != 0, p });
            }
        if (cands.size() < 2) return;
        std::sort (cands.begin(), cands.end(), [] (const Cand& x, const Cand& y) { return x.p > y.p; });
        a.to = cands[0].to;
        a.menor = cands[0].menor;
        a.toAlternatiu = cands[1].to;
        a.menorAlternatiu = cands[1].menor;
        // la seguretat: per la distància amb la segona (mai el 100 %: sempre hi pot haver dubte)
        a.seguretatTon = (float) std::clamp ((cands[0].p - cands[1].p) * 2.5 + 0.25, 0.05, 0.95);
    }

    void milloraAmbBaix (Analisi& a, const std::vector<int>& baixPerMig)
    {
        if (! a.correcte || a.puntsMig.empty()) return;
        auto cami = viterbiAcords (a.puntsMig, [&] (int m, int q)
        {
            double e = bonusTon (q, a);
            if ((size_t) m < baixPerMig.size() && baixPerMig[(size_t) m] >= 0)
            {
                const int rel = ((baixPerMig[(size_t) m] - q % 12) % 12 + 12) % 12;
                // 1.62: el baix només ajuda (abans +0,12): si dibuixa una línia, no s'inventa acords
                if (rel == 0) e += 0.05;                                  // el baix toca l'arrel: és l'acord
                else if (rel == (q >= 12 ? 3 : 4) || rel == 7) e += 0.02; // una nota de l'acord: inversió possible
                else e -= 0.02;                                           // el baix no és de l'acord
            }
            return e;
        });
        triaTonalitat (a, cami, &baixPerMig);   // 1.70: amb els acords millorats (i 1.71: el baix)
        construeixAcords (a, cami, &baixPerMig);
        grausSeccions (a);
    }

    void calculaGrausSeccions (Analisi& a) { grausSeccions (a); }

    int temps1 (const Analisi& a)
    {
        size_t f0 = 0;
        for (size_t i = 0; i < a.temps.size(); ++i)
            if (std::abs (a.temps[i] - a.iniciCompas) < std::abs (a.temps[f0] - a.iniciCompas)) f0 = i;
        return (int) f0;
    }

    std::vector<std::array<float, 13>> cromaPerTemps (const float* x, size_t n, double fs, const std::vector<double>& temps, double afinacio)
    {
        std::vector<std::array<float, 13>> r (temps.size() > 0 ? temps.size() - 1 : 0);
        if (x == nullptr || n == 0 || fs <= 0.0 || r.empty()) return r;
        const int nC = potencia2 (0.36 * fs);
        const int hop = std::max (1, (int) std::lround (fs * 0.046));
        Espectre e (nC);
        const int kMin = std::max (1, (int) std::floor (80.0 * nC / fs));
        const int kMax = std::min (nC / 2 - 1, (int) std::ceil (std::min (2200.0, fs * 0.45) * nC / fs));
        std::vector<int> pc ((size_t) nC / 2, -1);
        std::vector<float> pes ((size_t) nC / 2, 0.0f);
        for (int k = kMin; k <= kMax; ++k)
        {
            const double f = k * fs / nC;
            const double midi = 69.0 + 12.0 * std::log2 (f / 440.0) - afinacio;   // 1.64
            pc[(size_t) k] = (((int) std::lround (midi)) % 12 + 12) % 12;
            pes[(size_t) k] = (float) std::max (0.0, 1.0 - 2.0 * std::abs (midi - std::round (midi)));
            if (f > 450.0) pes[(size_t) k] *= (float) std::max (0.35, 1.0 - 0.65 * std::log2 (f / 450.0) / 2.0);
        }
        for (size_t i = 0; i < r.size(); ++i)
        {
            auto& c = r[i];
            double energia = 0.0;
            std::array<double, 12> cr {};
            for (long long ini = (long long) (temps[i] * fs); ini < (long long) (temps[i + 1] * fs); ini += hop)
            {
                if (ini >= (long long) n) break;
                e.fes (x, n, ini - nC / 2);
                for (int k = kMin; k <= kMax; ++k)
                {
                    cr[(size_t) pc[(size_t) k]] += std::sqrt ((double) e.mag[(size_t) k]) * pes[(size_t) k];
                    energia += (double) e.mag[(size_t) k] * e.mag[(size_t) k];
                }
            }
            for (int k = 0; k < 12; ++k) c[(size_t) k] = (float) cr[(size_t) k];
            c[12] = (float) energia;
        }
        return r;
    }

    void milloraAmbHarmonia (Analisi& a, const float* x, size_t n, double fs, const std::vector<bool>& valids)
    {
        if (! a.correcte || x == nullptr || n == 0 || a.temps.size() < 3) return;
        const int f0 = temps1 (a);
        std::vector<uint8_t> v (a.temps.size() - 1, 0);
        for (size_t c = 0; c < valids.size(); ++c)
            for (int j = 0; j < a.tempsPerCompas; ++j)
                if (valids[c] && (size_t) f0 + c * (size_t) a.tempsPerCompas + (size_t) j < v.size()) v[(size_t) f0 + c * (size_t) a.tempsPerCompas + (size_t) j] = 1;
        milloraAmbHarmonia (a, cromaPerTemps (x, n, fs, a.temps, a.afinacio), v);
    }

    void milloraAmbHarmonia (Analisi& a, const std::vector<std::array<float, 13>>& perTemps, const std::vector<uint8_t>& valids)
    {
        if (! a.correcte || a.puntsMig.empty() || perTemps.empty()) return;
        const size_t f0 = (size_t) temps1 (a);
        const auto pl = plantilles();
        if (a.senseTercera.size() < a.puntsMig.size()) a.senseTercera.resize (a.puntsMig.size(), 0);
        for (size_t m = 0; m < a.puntsMig.size(); ++m)
        {
            // 1.99: el mig compàs fa 2 temps (de 4), 2 o 1 (de 3) o 1 (de 2)
            const size_t N = (size_t) std::clamp (a.tempsPerCompas, 2, 4), pm = (N + 1) / 2;
            const size_t i0 = f0 + (m / 2) * N + (m % 2 ? pm : 0), nt = m % 2 ? N - pm : pm;
            if (i0 + nt > perTemps.size() || i0 + nt > valids.size()) break;
            bool totsValids = true;
            for (size_t j = 0; j < nt; ++j) totsValids = totsValids && valids[i0 + j];
            if (! totsValids) continue;   // els compassos copiats no es toquen
            Croma c {};
            double en = 0.0;
            for (size_t j = 0; j < nt; ++j)
            {
                for (int k = 0; k < 12; ++k) c[(size_t) k] += (double) perTemps[i0 + j][(size_t) k];
                en += (double) perTemps[i0 + j][12];
            }
            if (en < 1e-6) continue;   // l'acompanyament calla
            const double mn = *std::min_element (c.begin(), c.end());
            for (auto& v : c) v -= mn;
            const double nn = norma (c);
            if (nn <= 0.0) continue;
            for (auto& v : c) v /= nn;
            double nous[24];
            for (int q = 0; q < 24; ++q)
            {
                double dot = 0.0;
                for (int j = 0; j < 12; ++j) dot += c[(size_t) j] * pl[(size_t) q][(size_t) j];
                nous[q] = 0.75 * dot + 0.25 * a.puntsMig[m][(size_t) q];
            }
            // 1.71: les guitarres sense tercera (power chords): major i menor igualats, decideix el context
            const auto mascara = igualaSenseTercera (c, nous);
            if (m < a.senseTercera.size()) a.senseTercera[m] = mascara;
            for (int q = 0; q < 24; ++q) a.puntsMig[m][(size_t) q] = (float) nous[q];
        }
        reforcaRepeticions (a);   // 1.73
        // primer la tonalitat (amb els power chords neutres), després els acords amb la tonalitat, i la tonalitat un altre cop
        auto cami = viterbiAcords (a.puntsMig, [&] (int, int q) { return bonusTon (q, a); });
        triaTonalitat (a, cami);
        cami = viterbiAcords (a.puntsMig, [&] (int, int q) { return bonusTon (q, a); });
        triaTonalitat (a, cami);   // 1.70
        construeixAcords (a, cami);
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
    Analisi analitza (const float* x, size_t n, double fs, const std::function<bool (float)>& progres, const GraellaExterna* graella)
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
        // 1.41: el timbre de cada trama per a l'estructura: MFCC 1–8, flux espectral, energia aguda i total
        constexpr int bandesMel = 26;
        std::vector<std::array<double, 11>> timbreTrama ((size_t) numO);
        {
            Espectre e (nO);
            std::vector<std::vector<std::pair<int, float>>> filtresMel (bandesMel);
            {
                auto mel = [] (double f) { return 2595.0 * std::log10 (1.0 + f / 700.0); };
                auto hz = [] (double m) { return 700.0 * (std::pow (10.0, m / 2595.0) - 1.0); };
                const double m0 = mel (30.0), m1 = mel (std::min (5000.0, fs * 0.45));
                for (int b = 0; b < bandesMel; ++b)
                {
                    const double l = hz (m0 + (m1 - m0) * b / (bandesMel + 1)), c = hz (m0 + (m1 - m0) * (b + 1) / (bandesMel + 1)),
                                 r = hz (m0 + (m1 - m0) * (b + 2) / (bandesMel + 1));
                    for (int k = 1; k < nO / 2; ++k)
                    {
                        const double f = k * fs / nO;
                        const double w = std::min ((f - l) / (c - l), (r - f) / (r - c));
                        if (w > 0.0) filtresMel[(size_t) b].push_back ({ k, (float) w });
                    }
                }
            }
            const int kFlux = std::min (nO / 2, (int) (5000.0 * nO / fs)), kAgut = (int) (2500.0 * nO / fs);
            std::vector<float> abansFlux ((size_t) nO / 2, 0.0f);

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
                {
                    auto& tt = timbreTrama[(size_t) t];
                    std::array<double, bandesMel> lm {};
                    for (int b = 0; b < bandesMel; ++b)
                    {
                        double s = 0.0;
                        for (auto& [k, w] : filtresMel[(size_t) b]) s += w * (double) e.mag[(size_t) k] * e.mag[(size_t) k];
                        lm[(size_t) b] = std::log (s + 1e-9);
                    }
                    for (int j = 1; j <= 8; ++j)
                    {
                        double c = 0.0;
                        for (int b = 0; b < bandesMel; ++b) c += lm[(size_t) b] * std::cos (pi / bandesMel * (b + 0.5) * j);
                        tt[(size_t) j - 1] = c;
                    }
                    double fx = 0.0, ag = 0.0, to = 0.0;
                    for (int k = 1; k < nO / 2; ++k)
                    {
                        const double m2 = (double) e.mag[(size_t) k] * e.mag[(size_t) k];
                        to += m2;
                        if (k >= kAgut) ag += m2;
                        if (k < kFlux)
                        {
                            const float v = std::log1p (e.mag[(size_t) k]);
                            if (t > 0) fx += std::max (0.0f, v - abansFlux[(size_t) k]);
                            abansFlux[(size_t) k] = v;
                        }
                    }
                    tt[8] = fx; tt[9] = ag; tt[10] = to;
                }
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
        if (graella != nullptr && graella->temps.size() >= 16)
        {
            // 1.54: els temps de la bateria
            temps.clear();
            for (double t : graella->temps) if (t >= 0.0 && t < a.durada) temps.push_back (t);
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
            a.afinacio = estimaAfinacio (x, n, fs);   // 1.64: les cançons no sempre són a La 440
            for (int k = kMin; k <= kMax; ++k)
            {
                const double f = k * fs / nC;
                const double midi = 69.0 + 12.0 * std::log2 (f / 440.0) - a.afinacio;
                pc[(size_t) k] = (((int) std::lround (midi)) % 12 + 12) % 12;
                pes[(size_t) k] = (float) std::max (0.0, 1.0 - 2.0 * std::abs (midi - std::round (midi)));
                // 1.36: la veu (melodia) sol anar per sobre dels acords: els aguts compten menys
                if (f > 450.0) pes[(size_t) k] *= (float) std::max (0.35, 1.0 - 0.65 * std::log2 (f / 450.0) / 2.0);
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

        // 1.66: el que s'ha sentit a cada temps, guardat (en float) per poder tornar a fer els compassos més tard
        auto esc = std::make_shared<Escoltat>();
        esc->durada = a.durada; esc->bpm = a.bpm; esc->bpmAlternatiu = a.bpmAlternatiu; esc->seguretatBpm = a.seguretatBpm;
        esc->afinacio = a.afinacio; esc->temps = temps;
        esc->perTemps.resize ((size_t) numT);
        for (int i = 0; i < numT; ++i)
        {
            const auto& pt = perTemps[(size_t) i];
            auto& d = esc->perTemps[(size_t) i];
            for (int k = 0; k < 12; ++k) { d.croma[(size_t) k] = (float) pt.croma[(size_t) k]; d.baix[(size_t) k] = (float) pt.baix[(size_t) k]; }
            d.e = (float) pt.e; d.eb = (float) pt.eb; d.em = (float) pt.em; d.ea = (float) pt.ea;
            d.atacBaix = (float) atacBaix[(size_t) i];
            const int c0 = std::max (0, (int) std::ceil (temps[(size_t) i] * fs / hopO)), c1 = std::min (numO, (int) std::ceil (temps[(size_t) i + 1] * fs / hopO));
            for (int c = c0; c < c1; ++c)
                for (int q = 0; q < 11; ++q) d.timbre[(size_t) q] += (float) timbreTrama[(size_t) c][(size_t) q];
            d.tramesTimbre = (float) std::max (0, c1 - c0);
        }
        arrodoneix (*esc);   // com es desarà (16 bits): així moure l'u després dona exactament el mateix
        esc->fase = faseDe (*esc);
        if (graella != nullptr && graella->temps.size() >= 16) esc->fase = std::clamp (graella->fase, 0, 3);
        auto r = reagrupa (*esc, graella != nullptr ? graella->desplacament : 0, progres);
        r.escoltat = esc;
        return r;
    }

    Analisi reagrupa (const Escoltat& esc, int desplacament, const std::function<bool (float)>& progres)
    {
        Analisi a;
        auto avanca = [&] (float p) { return ! progres || progres (p); };
        a.durada = esc.durada; a.bpm = esc.bpm; a.bpmAlternatiu = esc.bpmAlternatiu; a.seguretatBpm = esc.seguretatBpm;
        a.afinacio = esc.afinacio; a.temps = esc.temps;
        const auto& temps = esc.temps;
        const auto& perTemps = esc.perTemps;
        const int numT = (int) perTemps.size();
        if (numT < 16 || temps.size() != perTemps.size() + 1) { a.error = "No s'hi troben prou compassos"; return a; }
        auto cromaNorm = [] (Croma c)
        {
            const double mn = *std::min_element (c.begin(), c.end());
            for (auto& v : c) v -= mn;
            const double nn = norma (c);
            if (nn > 0.0) for (auto& v : c) v /= nn;
            return c;
        };
        const int N = std::clamp (esc.tempsPerCompas, 2, 4);   // 1.99: temps per compàs
        const int fase = ((faseDeCompas (esc) + desplacament) % N + N) % N;
        const int numCompassos = (numT - fase) / N;
        if (numCompassos < 4) { a.error = "No s'hi troben prou compassos"; return a; }
        a.iniciCompas = temps[(size_t) fase];
        a.tempsPerCompas = N; a.ternari = esc.ternari; a.seguretatCompas = esc.seguretatCompas; a.nomCompas = esc.nomCompas;
        // els mitjos compassos: de 4, 2 + 2; de 3, 2 + 1; de 2, 1 + 1
        const int primeraMeitat = (N + 1) / 2;
        auto iniciMig = [&] (int m) { return fase + (m / 2) * N + (m % 2 ? primeraMeitat : 0); };
        auto tempsMig = [&] (int m) { return m % 2 ? N - primeraMeitat : primeraMeitat; };

        // ---- 6. Acords per mitjos compassos (Viterbi sobre majors i menors) ----
        const auto pl = plantilles();
        const int numM = numCompassos * 2;
        std::vector<std::array<double, 24>> punt ((size_t) numM);
        std::vector<uint16_t> sensa ((size_t) numM, 0);
        std::vector<double> energiaM ((size_t) numM, 0.0);
        Croma global {};
        for (int m = 0; m < numM; ++m)
        {
            Croma c {}, b {};
            double e = 0.0;
            for (int k = 0; k < tempsMig (m); ++k)
            {
                const auto& pt = perTemps[(size_t) (iniciMig (m) + k)];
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
                if (bMax > 0.0) dot += 0.06 * b[(size_t) (q % 12)] / bMax;   // 1.62: el baix ajuda però no mana (abans 0,12)
                punt[(size_t) m][(size_t) q] = dot;
            }
            sensa[(size_t) m] = igualaSenseTercera (cn, punt[(size_t) m].data());   // 1.71
        }
        const double eMaxM = *std::max_element (energiaM.begin(), energiaM.end());
        a.senseTercera = sensa;
        a.puntsMig.resize ((size_t) numM);
        a.energiaMig.resize ((size_t) numM);
        for (int m = 0; m < numM; ++m)
        {
            for (int q = 0; q < 24; ++q) a.puntsMig[(size_t) m][(size_t) q] = (float) punt[(size_t) m][(size_t) q];
            a.energiaMig[(size_t) m] = (float) energiaM[(size_t) m];
        }
        auto cami = viterbiAcords (a.puntsMig, [] (int, int) { return 0.0; });
        if (! avanca (0.85f)) return a;

        // ---- 7. Tonalitat (1.70: a partir dels acords, com un músic; vegeu triaTonalitat) ----
        for (int j = 0; j < 12; ++j) a.perfilNotes[(size_t) j] = (float) global[(size_t) j];
        triaTonalitat (a, cami);
        // Es repeteix el Viterbi amb una mica de preferència pels acords de la tonalitat.
        cami = viterbiAcords (a.puntsMig, [&] (int, int q) { return bonusTon (q, a); });

        // ---- 8. Acords (ajuntant els iguals seguits; els mitjos compassos en silenci no en tenen) ----
        construeixAcords (a, cami);

        // ---- 9. Per compàs: energia, cromagrama i timbre ----
        std::vector<double> eDb ((size_t) numCompassos);
        std::vector<std::array<double, 16>> carac ((size_t) numCompassos);
        {
            double eMax = -1e9;
            for (int k = 0; k < numCompassos; ++k)
            {
                struct { Croma croma {}; double e = 0.0, eb = 0.0, em = 0.0, ea = 0.0; } s;
                for (int j = 0; j < N; ++j)
                {
                    const auto& pt = perTemps[(size_t) (fase + k * N + j)];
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

        // ---- 10. Estructura pel timbre (1.41; vegeu LectorEstructura.cpp) ----
        {
            std::vector<std::array<double, estructura::numTrets>> trets ((size_t) numCompassos);
            for (int k = 0; k < numCompassos; ++k)
            {
                // 1.66: de les sumes de cada temps (les trames dels 4 temps són les mateixes que les del compàs)
                auto& x = trets[(size_t) k];
                double sm[11] = {}, nT = 0.0;
                for (int j = 0; j < N; ++j)
                {
                    const auto& pt = perTemps[(size_t) (fase + k * N + j)];
                    for (int q = 0; q < 11; ++q) sm[q] += pt.timbre[(size_t) q];
                    nT += pt.tramesTimbre;
                }
                nT = std::max (1.0, nT);
                for (int j = 0; j < 8; ++j) x[(size_t) j] = sm[j] / nT;
                x[8] = std::log (sm[8] / nT + 1.0) * 2.0;
                x[9] = std::log ((sm[9] + 1e-12) / (sm[10] + 1e-12));
                x[10] = std::log (sm[10] / nT + 1e-12);
            }
            a.tretsCompas = trets;
            const auto parts = estructura::calcula (trets);
            std::map<std::string, char> lletra;
            for (auto& pt : parts)
            {
                if (! lletra.count (pt.nom)) lletra[pt.nom] = (char) ('A' + (int) lletra.size());
                Seccio sc;
                sc.lletra = lletra[pt.nom];
                sc.nom = pt.nom;
                sc.compasIni = pt.compasIni;
                sc.compasFi = pt.compasFi;
                for (int k = pt.compasIni; k < pt.compasFi; ++k) sc.energia += a.energiaCompas[(size_t) k];
                sc.energia /= (float) std::max (1, pt.compasFi - pt.compasIni);
                a.seccions.push_back (sc);
            }
        }

        // ---- 11. La progressió de cada part (1.73: abans, les parts repetides es reforcen entre elles) ----
        if (a.seccions.size() >= 2)
        {
            reforcaRepeticions (a);
            cami = viterbiAcords (a.puntsMig, [&] (int, int q) { return bonusTon (q, a); });
            construeixAcords (a, cami);
        }
        grausSeccions (a);

        avanca (1.0f);
        a.correcte = true;
        return a;
    }

    // ---- 1.99: el compàs ----------------------------------------------------------------------------------------------
    int faseDelsAcords (const Escoltat& e) { return faseDe (e, 4); }

    int faseDeCompas (const Escoltat& e)
    {
        const int N = std::clamp (e.tempsPerCompas, 2, 4);
        if (N == 4) return ((e.fase % 4) + 4) % 4;
        if (e.faseN >= 0) return e.faseN % N;
        return faseDe (e, N);
    }

    int tempsDelCompas (const std::string& nom, bool ternari, double bpm)
    {
        if (nom == "3/4") return 3;
        if (nom == "6/8") return ternari || bpm < 85.0 ? 2 : 3;
        if (nom == "2/4") return 2;
        return 4;   // 4/4, 12/8
    }

    void posaCompas (Escoltat& e, const std::string& nom, bool ternari, float seguretat, int fase)
    {
        e.nomCompas = nom;
        e.ternari = ternari || nom == "6/8" || nom == "12/8";
        e.seguretatCompas = seguretat;
        e.tempsPerCompas = tempsDelCompas (nom, ternari, e.bpm);
        e.faseN = e.tempsPerCompas == 4 ? -1 : fase;
    }

    // 1.107: el cicle d'acords que es repeteix a una part (en mitjos compassos). Abans n'hi havia prou que el 75 % es
    // repetís cada compàs: en una part llarga amb un acord que dura molt, el cicle quedava d'un sol acord («i») tot i que
    // n'hi havia d'altres. Ara el cicle ha de tenir tots els acords que sonen prou estona a la part (el 10 %).
    int periodeProgressio (const std::vector<int>& v)
    {
        const int len = (int) v.size();
        std::map<int, int> compte;
        for (int q : v) if (q >= 0) ++compte[q];
        std::vector<int> importants;
        for (auto& [q, n] : compte) if (n >= std::max (2, (int) std::ceil (0.1 * len))) importants.push_back (q);
        for (int p : { 2, 4, 8, 16 })
        {
            if (p >= len) break;
            int iguals = 0, total = 0;
            for (int i = p; i < len; ++i) { ++total; if (v[(size_t) i] == v[(size_t) (i - p)]) ++iguals; }
            if (total == 0 || iguals < 0.75 * total) continue;
            bool hiSon = true;
            for (int q : importants) hiSon = hiSon && std::find (v.begin(), v.begin() + p, q) != v.begin() + p;
            if (hiSon) return p;
        }
        return len;
    }
}
