#include "mibase/DadesCanco.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mibase::lector
{
    namespace
    {
        struct Escriptor
        {
            std::string s;
            template <typename T> void v (const T& x) { s.append ((const char*) &x, sizeof (T)); }
            void n (size_t k) { v ((uint32_t) k); }
        };
        struct Lector
        {
            const std::string& s;
            size_t p = 0;
            bool bo = true;
            template <typename T> T v() { T x {}; if (p + sizeof (T) > s.size()) { bo = false; return x; } std::memcpy (&x, s.data() + p, sizeof (T)); p += sizeof (T); return x; }
            size_t n (size_t maxim = 2000000) { const auto k = (size_t) v<uint32_t>(); if (k > maxim) bo = false; return bo ? k : 0; }
        };
    }

    namespace
    {
        uint16_t a16 (float x)
        {
            uint32_t b;
            std::memcpy (&b, &x, 4);
            if ((b & 0x7f800000u) == 0x7f800000u) return (uint16_t) (b >> 16);   // infinit o NaN
            b += 0x7fffu + ((b >> 16) & 1u);
            return (uint16_t) (b >> 16);
        }
        float de16 (uint16_t h) { const uint32_t b = (uint32_t) h << 16; float x; std::memcpy (&x, &b, 4); return x; }
    }

    float arrodoneix16 (float x) { return de16 (a16 (x)); }

    void arrodoneix (Escoltat& e)
    {
        for (auto& p : e.perTemps)
        {
            for (auto& x : p.croma) x = arrodoneix16 (x);
            for (auto& x : p.baix) x = arrodoneix16 (x);
            p.e = arrodoneix16 (p.e); p.eb = arrodoneix16 (p.eb); p.em = arrodoneix16 (p.em); p.ea = arrodoneix16 (p.ea);
            p.atacBaix = arrodoneix16 (p.atacBaix);
            for (auto& x : p.timbre) x = arrodoneix16 (x);
        }
    }

    void arrodoneix (DadesCanco& d)
    {
        arrodoneix (d.escoltat);
        for (auto& c : d.acomp) for (auto& x : c) x = arrodoneix16 (x);
        for (auto& c : d.cops) for (auto& p : c) { p.first = (double) (float) p.first; p.second = arrodoneix16 (p.second); }
        for (auto& nv : d.veu) { nv.ini = (double) (float) nv.ini; nv.fi = (double) (float) nv.fi; }
        for (auto& nb : d.baixNotes) { nb.ini = (double) (float) nb.ini; nb.fi = (double) (float) nb.fi; }   // 1.100
        for (auto& c : d.copsFont) for (auto& p : c) { p.first = (double) (float) p.first; p.second = arrodoneix16 (p.second); }
        for (auto& na : d.altres.notes) { na.ini = (double) (float) na.ini; na.fi = (double) (float) na.fi; }   // 1.104
        for (auto& s : d.sols) for (auto& na : s.escolta.notes) { na.ini = (double) (float) na.ini; na.fi = (double) (float) na.fi; }   // 1.147
    }

    void compassosASetzenes (const std::vector<CompasBaix>& c, int t0, size_t numTemps, std::vector<int8_t>& nota, std::vector<uint8_t>& atac,
                             int tempsPerCompas)
    {
        const size_t S = (size_t) std::clamp (tempsPerCompas, 2, 4) * 4;
        nota.assign (numTemps * 4, -1);
        atac.assign (numTemps * 4, 0);
        for (size_t k = 0; k < c.size(); ++k)
            for (size_t j = 0; j < S; ++j)
            {
                const size_t i = (size_t) t0 * 4 + k * S + j;
                if (i < nota.size()) { nota[i] = c[k].nota[j]; atac[i] = c[k].atac[j]; }
            }
    }

    void compassosASetzenes (const std::vector<Graella>& c, int t0, size_t numTemps, std::vector<std::array<uint8_t, numCarrilsXarxa>>& s,
                             int tempsPerCompas)
    {
        const size_t S = (size_t) std::clamp (tempsPerCompas, 2, 4) * 4;
        s.assign (numTemps * 4, {});
        for (size_t k = 0; k < c.size(); ++k)
            for (size_t j = 0; j < S; ++j)
            {
                const size_t i = (size_t) t0 * 4 + k * S + j;
                if (i < s.size()) for (int q = 0; q < numCarrilsXarxa; ++q) s[i][(size_t) q] = c[k][(size_t) q][j];
            }
    }

    // El que s'ha sentit als temps «T», repartit als temps nous «U» (1.67; 1.102: també per doblar o partir el tempo, i
    // el mapa de qui toca). «d» ja porta la fase i el compàs que toquen.
    DadesCanco ambTempsNous (const DadesCanco& dOrig, const std::vector<double>& T, const std::vector<double>& U)
    {
        const DadesCanco& d = dOrig;
        DadesCanco r = dOrig;
        // 2. el que s'ha sentit, repartit als temps nous (per la part de cada temps vell que cau a cada temps nou)
        const size_t nV = T.size() - 1, nN = U.size() - 1;
        auto vellDe = [&] (double t)   // el temps vell que conté «t»
        {
            const auto it = std::upper_bound (T.begin(), T.end(), t);
            return (size_t) std::clamp ((long long) (it - T.begin()) - 1, 0LL, (long long) nV - 1);
        };
        const auto& PV = d.escoltat.perTemps;
        auto& PN = r.escoltat.perTemps;
        PN.assign (nN, TempsSentit {});
        const bool teAcomp = d.acomp.size() >= nV;
        if (teAcomp) { r.acomp.assign (nN, {}); r.acompValid.assign (nN, 1); }
        for (size_t i = 0; i < nN; ++i)
        {
            const double u0 = U[i], u1 = U[i + 1];
            for (size_t j = vellDe (u0); j < nV && T[j] < u1; ++j)
            {
                const double sol = std::max (0.0, std::min (u1, T[j + 1]) - std::max (u0, T[j]));
                const double fr = sol / std::max (1e-9, T[j + 1] - T[j]);
                if (fr <= 0.0) continue;
                const auto& v = PV[j];
                auto& n = PN[i];
                for (int k = 0; k < 12; ++k) { n.croma[(size_t) k] += (float) (fr * v.croma[(size_t) k]); n.baix[(size_t) k] += (float) (fr * v.baix[(size_t) k]); }
                n.e += (float) (fr * v.e); n.eb += (float) (fr * v.eb); n.em += (float) (fr * v.em); n.ea += (float) (fr * v.ea);
                for (int k = 0; k < 11; ++k) n.timbre[(size_t) k] += (float) (fr * v.timbre[(size_t) k]);
                n.tramesTimbre += (float) (fr * v.tramesTimbre);
                if (teAcomp)
                {
                    for (int k = 0; k < 13; ++k) r.acomp[i][(size_t) k] += (float) (fr * d.acomp[j][(size_t) k]);
                    if (fr > 0.05 && (j >= d.acompValid.size() || ! d.acompValid[j])) r.acompValid[i] = 0;
                }
            }
            // l'atac del baix: el del temps vell que comença (gairebé) aquí
            const size_t j = vellDe (u0 + 1e-6);
            const size_t jj = j + 1 < nV && std::abs (T[j + 1] - u0) < std::abs (T[j] - u0) ? j + 1 : j;
            if (std::abs (T[jj] - u0) < 0.25 * (T[jj + 1] - T[jj])) PN[i].atacBaix = PV[jj].atacBaix;
        }
        // 3. les setzenes (baix i bateria): la setzena vella que cau a cada setzena nova
        auto setzenaVella = [&] (size_t s)
        {
            const size_t i = s / 4;
            const double t = U[i] + (U[i + 1] - U[i]) * (double) (s % 4) / 4.0;
            const size_t j = vellDe (t);
            const int k = (int) std::lround ((t - T[j]) / std::max (1e-9, T[j + 1] - T[j]) * 4.0);
            return std::min (j * 4 + (size_t) std::clamp (k, 0, 4), nV * 4 - 1);
        };
        if (! d.baixNota.empty())
        {
            r.baixNota.assign (nN * 4, -1); r.baixAtac.assign (nN * 4, 0); r.baixValid.assign (nN * 4, 0);
            for (size_t s2 = 0; s2 < nN * 4; ++s2)
            {
                const size_t v = setzenaVella (s2);
                if (v >= d.baixNota.size()) continue;
                r.baixNota[s2] = d.baixNota[v];
                r.baixAtac[s2] = v < d.baixAtac.size() ? d.baixAtac[v] : 0;
                r.baixValid[s2] = v < d.baixValid.size() ? d.baixValid[v] : 0;
            }
        }
        if (! d.acompAtac.empty())   // 1.92
        {
            r.acompAtac.assign (nN * 4, 0); r.acompNivell.assign (nN * 4, 0);
            for (size_t s2 = 0; s2 < nN * 4; ++s2)
            {
                const size_t v = setzenaVella (s2);
                if (v < d.acompAtac.size()) r.acompAtac[s2] = d.acompAtac[v];
                if (v < d.acompNivell.size()) r.acompNivell[s2] = d.acompNivell[v];
            }
        }
        for (size_t q = 0; q < numSols; ++q)   // 1.147
        {
            const auto& o = d.sols[q];
            if (o.buida()) continue;
            auto& n = r.sols[q];
            n.atac.assign (nN * 4, 0); n.nivell.assign (nN * 4, 0);
            for (size_t s2 = 0; s2 < nN * 4; ++s2)
            {
                const size_t v = setzenaVella (s2);
                if (v < o.atac.size()) n.atac[s2] = o.atac[v];
                if (v < o.nivell.size()) n.nivell[s2] = o.nivell[v];
            }
        }
        if (! d.bateria16.empty())
        {
            r.bateria16.assign (nN * 4, {});
            for (size_t s2 = 0; s2 < nN * 4; ++s2)
                if (const size_t v = setzenaVella (s2); v < d.bateria16.size()) r.bateria16[s2] = d.bateria16[v];
        }
        // 1.102: el mapa de qui toca (per setzenes) i quins temps s'han separat de debò
        for (int ff = 0; ff < numFontsPresencia; ++ff)
        {
            const auto& v = d.font16[(size_t) ff];
            if (v.empty()) continue;
            auto& n = r.font16[(size_t) ff];
            n.assign (nN * 4, 0);
            for (size_t s2 = 0; s2 < nN * 4; ++s2) if (const size_t q = setzenaVella (s2); q < v.size()) n[s2] = v[q];
        }
        if (! d.fontValid.empty())
        {
            r.fontValid.assign (nN, 1);
            for (size_t i = 0; i < nN; ++i)
                for (size_t j = vellDe (U[i]); j < nV && T[j] < U[i + 1]; ++j)
                    if (std::min (U[i + 1], T[j + 1]) - std::max (U[i], T[j]) > 0.05 * (T[j + 1] - T[j]) && (j >= d.fontValid.size() || ! d.fontValid[j])) r.fontValid[i] = 0;
        }
        r.escoltat.temps = U;
        return r;
    }

    namespace
    {
        // on cau l'u segons el que s'ha sentit: el baix que pica i els acords que canvien
        double forcaTemps (const Escoltat& e, size_t i)
        {
            if (i >= e.perTemps.size()) return 0.0;
            double s = e.perTemps[i].atacBaix;
            if (i > 0)
            {
                const auto& a = e.perTemps[i - 1].croma;
                const auto& b = e.perTemps[i].croma;
                double ab = 0.0, aa = 0.0, bb = 0.0;
                for (int k = 0; k < 12; ++k) { ab += a[(size_t) k] * b[(size_t) k]; aa += a[(size_t) k] * a[(size_t) k]; bb += b[(size_t) k] * b[(size_t) k]; }
                if (aa > 0.0 && bb > 0.0) s += 1.0 - ab / std::sqrt (aa * bb);
            }
            return s;
        }
    }

    void canviaTempo (DadesCanco& d, double factor)
    {
        // 1.102: «/2» agafa un temps de cada dos (els que cauen a l'u); «x2» posa un temps nou entre cada dos.
        // 1.106.2: també ×3/2 (el Lector ha comptat cada temps i mig: 96 en una cançó de 145) i ×2/3.
        for (int volta = 0; volta < 6; ++volta)
        {
            double pas = 0.0;
            if (factor > 1.9) pas = 2.0;
            else if (factor < 0.53) pas = 0.5;
            else if (std::abs (factor - 1.5) < 0.06) pas = 1.5;
            else if (std::abs (factor - 2.0 / 3.0) < 0.03) pas = 2.0 / 3.0;
            else break;
            auto& e = d.escoltat;
            const auto& T = e.temps;
            if (T.size() < 9) return;
            const double nV = (double) T.size() - 1.0, salt = 1.0 / pas;   // quants temps vells fa cada temps nou
            auto tempsA = [&] (double x)   // el temps vell «x» (amb decimals)
            {
                const size_t k = (size_t) std::min (std::floor (x), nV - 1.0);
                return T[k] + (x - (double) k) * (T[k + 1] - T[k]);
            };
            // on comença: a la meitat, a l'u; a ×3/2 i ×2/3, on hi ha més força (els temps vells que cauen sobre temps de debò)
            double inici = 0.0;
            if (pas == 0.5) inici = (double) (((e.fase % 2) + 2) % 2);
            else if (pas == 1.5 || pas == 2.0 / 3.0)
            {
                const int cada = pas == 1.5 ? 2 : 3;   // cada quants temps vells coincideix un de nou
                double millor = -1.0;
                for (int p = 0; p < cada; ++p)
                {
                    double sum = 0.0;
                    int n = 0;
                    for (size_t i = (size_t) p; i < e.perTemps.size(); i += (size_t) cada) { sum += forcaTemps (e, i); ++n; }
                    if (n > 0 && sum / n > millor) { millor = sum / n; inici = p; }
                }
                while (inici - salt >= -1e-9) inici -= salt;   // també els temps nous d'abans del primer
            }
            std::vector<double> U;
            for (double x = inici; x <= nV + 1e-9; x += salt) U.push_back (tempsA (x));
            if (U.size() < 9) return;
            auto r = ambTempsNous (d, T, U);
            r.escoltat.bpm = e.bpm * pas;
            r.escoltat.bpmAlternatiu = e.bpmAlternatiu * pas;
            r.escoltat.fase = faseDelsAcords (r.escoltat);
            r.escoltat.faseN = -1;
            d = std::move (r);
            factor /= pas;
        }
    }

    namespace
    {
        void reprenAlU (std::vector<double>& U, int fase, int N, double t, double fi)
        {
            const int n = (int) U.size();
            int i0 = -1;   // l'últim u abans de «t»
            for (int i = fase; i + N < n && U[(size_t) i] < t - 1e-6; i += N) i0 = i;
            if (i0 < 0 || t > U.back()) return;
            const double p = (U[(size_t) (i0 + N)] - U[(size_t) i0]) / N;
            // el tempo és fix a partir d'aquí? (tots els compassos iguals)
            double mn = 1e9, mx = 0.0;
            for (int i = i0; i + N < n; i += N) { const double c = U[(size_t) (i + N)] - U[(size_t) i]; mn = std::min (mn, c); mx = std::max (mx, c); }
            std::vector<double> cua { t };
            if (mx - mn < 0.004)
            {
                const double q = 0.5 * (mn + mx) / N;
                // fins a l'u que tanca la cançó (que no quedi un compàs escapçat); «fi» és sempre el mateix, hi hagi les marques que hi hagi
                const int m = N * std::max (1, (int) std::ceil ((fi - t) / (N * q) - 0.25));
                for (int j = 1; j <= m; ++j) cua.push_back (t + j * q);
            }
            else   // segueix els cops: el temps més proper es posa a la marca i, en dos compassos, torna al seu lloc
            {
                int k = i0;
                for (int i = i0; i < n; ++i) if (std::abs (U[(size_t) i] - t) < std::abs (U[(size_t) k] - t)) k = i;
                const double d = t - U[(size_t) k];
                for (int i = k + 1; i < n; ++i) cua.push_back (std::max (cua.back() + 1e-3, U[(size_t) i] + d * std::max (0.0, 1.0 - (i - k) / (2.0 * N))));
            }
            if ((int) cua.size() <= N) return;
            if (t - U[(size_t) i0] < 0.9 * p && i0 - N >= fase) i0 -= N;   // menys d'un temps: s'afegeix al compàs d'abans
            const double a = U[(size_t) i0];
            U.resize ((size_t) i0 + 1);
            for (int j = 1; j < N; ++j) U.push_back (a + (t - a) * j / N);
            U.insert (U.end(), cua.begin(), cua.end());
        }
    }

    DadesCanco ambAjustos (const DadesCanco& d, int desplacament, const std::vector<AjustU>& ajustos)
    {
        DadesCanco r = d;
        const int N = std::clamp (d.escoltat.tempsPerCompas, 2, 4);   // 1.99: temps per compàs
        const int fase = ((faseDeCompas (d.escoltat) + desplacament) % N + N) % N;
        r.escoltat.fase = fase;
        if (N != 4) r.escoltat.faseN = fase;
        const auto& T = d.escoltat.temps;
        if (ajustos.empty() || T.size() < 9) return r;
        // 1. els temps nous: a cada ajust, el compàs d'abans fa 4 + d temps (repartits en 4)
        std::vector<double> U = T;
        auto ordenats = ajustos;
        std::sort (ordenats.begin(), ordenats.end(), [] (const AjustU& x, const AjustU& y) { return x.segons < y.segons; });
        for (auto& aj : ordenats)
        {
            int dd = ((aj.temps % N) + N) % N;
            if (dd > N / 2) dd -= N;
            if (dd == 0) continue;
            int iT = 0;   // l'u més a prop del moment de l'ajust
            for (int i = 0; i + 1 < (int) U.size(); ++i)
                if ((i - fase) % N == 0 && std::abs (U[(size_t) i] - aj.segons) < std::abs (U[(size_t) iT] - aj.segons)) iT = i;
            if ((iT - fase) % N != 0) continue;
            const int p = iT - N, q = iT + dd;
            if (p < 0 || q <= p || q >= (int) U.size()) continue;
            std::vector<double> nou (U.begin(), U.begin() + p + 1);
            for (int j = 1; j < N; ++j) nou.push_back (U[(size_t) p] + (U[(size_t) q] - U[(size_t) p]) * j / (double) N);
            nou.insert (nou.end(), U.begin() + q, U.end());
            U = std::move (nou);
        }
        // 1.88: les àncores (banderetes): els temps es mouen perquè l'u caigui exactament on en Roger l'ha posat
        {
            std::vector<std::pair<double, double>> anc;
            for (auto& aj : ajustos) if (aj.cap >= 0.0) anc.push_back ({ aj.segons, aj.cap - aj.segons });
            std::sort (anc.begin(), anc.end());
            if (! anc.empty())
            {
                auto desfas = [&] (double t)
                {
                    if (t <= anc.front().first) return anc.front().second;
                    if (t >= anc.back().first) return anc.back().second;
                    for (size_t k = 0; k + 1 < anc.size(); ++k)
                        if (t <= anc[k + 1].first)
                        {
                            const double f = (t - anc[k].first) / std::max (1e-9, anc[k + 1].first - anc[k].first);
                            return anc[k].second + f * (anc[k + 1].second - anc[k].second);
                        }
                    return anc.back().second;
                };
                for (auto& t : U) t = std::max (0.0, t + desfas (t));
                for (size_t k = 1; k < U.size(); ++k) U[k] = std::max (U[k], U[k - 1] + 1e-3);
            }
        }
        // 1.146: on torna a començar l'u
        std::vector<double> talls;
        for (auto& aj : ajustos) if (aj.tall >= 0.0) talls.push_back (aj.tall);
        std::sort (talls.begin(), talls.end());
        for (double t : talls) reprenAlU (U, fase, N, t, T.back());
        if (U == T) return r;
        return ambTempsNous (r, T, U);
    }

    namespace
    {
        // 1.108: de setzenes a tresets (cançons ternàries): cada setzena va al treset més proper del seu temps
        int tresetDeSetzena (int j) { static const int t[4] = { 0, 1, 2, 2 }; return (j / 4) * 3 + t[j % 4]; }
        int setzenaDeTreset (int s) { static const int f[3] = { 0, 1, 3 }; return (s / 3) * 4 + f[s % 3]; }

        Graella bateriaATresets (const Graella& g, int N)
        {
            Graella r {};
            for (int c = 0; c < numCarrils; ++c)
                for (int j = 0; j < N * 4 && j < 16; ++j)
                    if (const auto v = g[(size_t) c][(size_t) j]; v > 0)
                    {
                        auto& x = r[(size_t) c][(size_t) tresetDeSetzena (j)];
                        x = std::max (x, v);
                    }
            return r;
        }

        CompasBaix baixATresets (const CompasBaix& b, int N)
        {
            CompasBaix r;
            for (int s = 0; s < N * 3; ++s) { r.nota[(size_t) s] = b.nota[(size_t) setzenaDeTreset (s)]; r.atac[(size_t) s] = 0; }
            for (int j = 0; j < N * 4 && j < 16; ++j)
                if (b.atac[(size_t) j]) { const int s = tresetDeSetzena (j); r.atac[(size_t) s] = 1; if (b.nota[(size_t) j] >= 0) r.nota[(size_t) s] = b.nota[(size_t) j]; }
            for (int s = N * 3; s < 16; ++s) { r.nota[(size_t) s] = -1; r.atac[(size_t) s] = 0; }
            return r;
        }

        // de les notes del baix (en segons, 1.100) a un compàs de S caselles
        CompasBaix baixDeNotes (const std::vector<NotaBaix>& notes, double t0, double t1, int S)
        {
            CompasBaix r;
            for (auto& x : r.nota) x = -1;
            for (auto& x : r.atac) x = 0;
            const double pas = (t1 - t0) / S;
            auto primera = std::lower_bound (notes.begin(), notes.end(), t0 - 4.0, [] (const NotaBaix& n, double t) { return n.ini < t; });
            for (int s = 0; s < S && s < 16; ++s)
            {
                const double ts = t0 + s * pas;
                for (auto it = primera; it != notes.end() && it->ini < ts + pas * 0.5; ++it)
                {
                    if (std::abs (it->ini - ts) < pas * 0.5) { r.atac[(size_t) s] = 1; r.nota[(size_t) s] = (int8_t) it->midi; }
                    else if (it->ini <= ts && it->fi > ts + 0.02 && r.atac[(size_t) s] == 0) r.nota[(size_t) s] = (int8_t) it->midi;
                }
            }
            return r;
        }
    }

    Reconstruccio reconstrueix (const DadesCanco& dOriginal, int desplacament, const std::vector<AjustU>& ajustos)
    {
        Reconstruccio r;
        // sense ajustos, exactament com sempre; amb ajustos, amb els temps refets (i la fase ja posada)
        const DadesCanco ambA = ajustos.empty() ? DadesCanco {} : ambAjustos (dOriginal, desplacament, ajustos);
        const DadesCanco& d = ajustos.empty() ? dOriginal : ambA;
        r.analisi = reagrupa (d.escoltat, ajustos.empty() ? desplacament : 0);
        auto& a = r.analisi;
        if (! a.correcte) return r;
        const size_t t0 = (size_t) temps1 (a), nComp = (size_t) a.numCompassos();
        const size_t S = (size_t) a.tempsPerCompas * 4;   // 1.99: setzenes per compàs (16, 12 o 8)
        // la bateria: amb els cops de la xarxa (com la primera vegada) o, si no n'hi havia, tornant a tallar les setzenes
        bool hiHaCops = false;
        for (auto& c : d.cops) hiHaCops = hiHaCops || ! c.empty();
        if (hiHaCops) r.bateria = graellaDeCops (d.cops, a);
        else if (! d.bateria16.empty())
        {
            r.bateria.assign (nComp, Graella {});
            for (size_t k = 0; k < nComp; ++k)
                for (size_t j = 0; j < S; ++j)
                {
                    const size_t i = t0 * 4 + k * S + j;
                    if (i < d.bateria16.size()) for (int q = 0; q < numCarrilsXarxa; ++q) r.bateria[k][(size_t) q][j] = d.bateria16[i][(size_t) q];
                }
        }
        // els acords, amb l'acompanyament separat
        if (! d.acomp.empty()) milloraAmbHarmonia (a, d.acomp, d.acompValid);
        // el baix: les setzenes tornades a tallar en compassos; per als acords, només el separat de debò
        if (! d.baixNota.empty())
        {
            r.baix.assign (nComp, CompasBaix {});
            std::vector<uint8_t> valid (nComp * 2, 1);
            for (size_t k = 0; k < nComp; ++k)
                for (size_t j = 0; j < S; ++j)
                {
                    const size_t i = t0 * 4 + k * S + j;
                    const bool hi = i < d.baixNota.size();
                    r.baix[k].nota[j] = hi ? d.baixNota[i] : (int8_t) -1;
                    r.baix[k].atac[j] = hi ? d.baixAtac[i] : (uint8_t) 0;
                    if (! hi || i >= d.baixValid.size() || ! d.baixValid[i]) valid[k * 2 + (j >= (size_t) ((a.tempsPerCompas + 1) / 2 * 4) ? 1 : 0)] = 0;
                }
            auto mig = baixPerMig (r.baix, a.tempsPerCompas);
            for (size_t m = 0; m < mig.size(); ++m) if (m >= valid.size() || ! valid[m]) mig[m] = -1;
            milloraAmbBaix (a, mig);
        }
        if (! d.veu.empty()) r.veu = estadistiquesVeu (d.veu, a);
        // 1.92: l'acompanyament, compàs a compàs (només els temps separats de debò)
        if (! d.acompAtac.empty())
        {
            r.acomp.assign (nComp, CompasAcomp {});
            for (size_t k = 0; k < nComp; ++k)
            {
                bool valid = true;
                for (size_t j = 0; j < S; ++j)
                {
                    const size_t i = t0 * 4 + k * S + j;
                    if (i >= d.acompAtac.size()) { valid = false; break; }
                    r.acomp[k].atac[j] = d.acompAtac[i];
                    r.acomp[k].nivell[j] = i < d.acompNivell.size() ? d.acompNivell[i] : (uint8_t) 0;
                    const size_t tp = i / 4;
                    if (! d.acompValid.empty() && (tp >= d.acompValid.size() || ! d.acompValid[tp])) valid = false;
                }
                r.acomp[k].valid = valid;
            }
        }
        if (! d.fontValid.empty()) r.presencia = presenciaPerCompas (d.font16, d.fontValid, (int) t0, nComp, a.tempsPerCompas);   // 1.97
        if (! d.fontValid.empty())   // 1.135
        {
            r.dbAltres.assign (nComp, { -999.0f, -999.0f, -999.0f });
            const int fonts[3] = { PGuitarra, PPiano, PResta };
            for (size_t f = 0; f < 3; ++f)
                if (const auto& nv = d.font16[(size_t) fonts[f]]; ! nv.empty())
                    for (size_t k = 0; k < nComp; ++k)
                    {
                        double s = 0.0;
                        for (size_t j = 0; j < S; ++j)
                            if (const size_t i = t0 * 4 + k * S + j; i < nv.size()) s += std::pow (10.0, ((double) nv[i] / 3.0 - 80.0) / 10.0);
                        r.dbAltres[k][f] = (float) (10.0 * std::log10 (s / (double) S + 1.0e-12));
                    }
        }
        // 1.147: la guitarra i el piano, cadascun pel seu compte
        for (size_t q = 0; q < numSols; ++q)
        {
            const auto& o = d.sols[q];
            if (o.buida()) continue;
            const int font = q == SolGuitarra ? PGuitarra : PPiano;
            auto db = [&] (int f, size_t k)   // el nivell d'un instrument en un compàs
            {
                const auto& nv = d.font16[(size_t) f];
                double s = 0.0;
                for (size_t j = 0; j < S; ++j)
                    if (const size_t i = t0 * 4 + k * S + j; i < nv.size()) s += std::pow (10.0, ((double) nv[i] / 3.0 - 80.0) / 10.0);
                return 10.0 * std::log10 (s / (double) S + 1.0e-12);
            };
            auto& v = r.sols[q];
            v.compassos.assign (nComp, CompasAcomp {});
            v.papers.assign (nComp, (char) 0);
            for (size_t k = 0; k < nComp; ++k)
            {
                auto& c = v.compassos[k];
                c.valid = k < r.presencia.size() && r.presencia[k].valid;
                if (! c.valid) continue;
                // no toca, o només hi ha quedat una resta dels altres instruments (30 dB per sota del més fort)
                double mx = -200.0;
                for (int f = 0; f < numFontsPresencia; ++f) mx = std::max (mx, db (f, k));
                if (r.presencia[k].nivell[(size_t) font] == 0 || db (font, k) < mx - 30.0) { v.papers[k] = paperCalla; continue; }
                for (size_t j = 0; j < S && j < 16; ++j)
                    if (const size_t i = t0 * 4 + k * S + j; i < o.atac.size())
                    {
                        c.atac[j] = o.atac[i];
                        c.nivell[j] = i < o.nivell.size() ? o.nivell[i] : (uint8_t) 0;
                    }
                v.papers[k] = paperAltres (o.escolta, d.baixNotes, iniciDeCompas (a, (int) k), iniciDeCompas (a, (int) k + 1), a.tempsPerCompas);
            }
        }
        // 1.108: les cançons ternàries (12/8, 6/8, shuffle): la bateria i el baix en tresets (la de la xarxa ja hi és)
        if (a.ternari)
        {
            const int N = std::clamp (a.tempsPerCompas, 2, 4);
            if (! hiHaCops) for (auto& g : r.bateria) g = bateriaATresets (g, N);
            if (! d.baixNotes.empty() && ! r.baix.empty())
            {
                auto notes = d.baixNotes;
                std::sort (notes.begin(), notes.end(), [] (const NotaBaix& x, const NotaBaix& y) { return x.ini < y.ini; });
                for (size_t k = 0; k < r.baix.size(); ++k)
                    r.baix[k] = baixDeNotes (notes, iniciDeCompas (a, (int) k), iniciDeCompas (a, (int) k + 1), N * 3);
            }
            else for (auto& b : r.baix) b = baixATresets (b, N);
        }
        if (! r.presencia.empty()) posaPapers (r.presencia, d.altres, d.baixNotes, a.temps, (int) t0, a.tempsPerCompas);   // 1.104
        return r;
    }

    std::string desa (const DadesCanco& d)
    {
        Escriptor w;
        w.s = "MBDC";
        w.v ((uint32_t) 2);   // 2: nombres de 16 bits
        const auto& e = d.escoltat;
        w.v (e.durada); w.v (e.bpm); w.v (e.bpmAlternatiu); w.v (e.afinacio); w.v (e.seguretatBpm); w.v ((int32_t) e.fase);
        w.n (e.temps.size());
        for (double t : e.temps) w.v (t);
        w.n (e.perTemps.size());
        for (auto& p : e.perTemps)
        {
            for (float x : p.croma) w.v (a16 (x));
            for (float x : p.baix) w.v (a16 (x));
            for (float x : { p.e, p.eb, p.em, p.ea, p.atacBaix }) w.v (a16 (x));
            for (float x : p.timbre) w.v (a16 (x));
            w.v ((uint16_t) std::min (65535.0f, p.tramesTimbre));
        }
        w.n (d.acomp.size());
        for (auto& c : d.acomp) for (float x : c) w.v (a16 (x));
        w.n (d.acompValid.size());
        for (auto x : d.acompValid) w.v (x);
        w.n (d.baixNota.size());
        for (size_t i = 0; i < d.baixNota.size(); ++i)
        {
            w.v (d.baixNota[i]);
            w.v (i < d.baixAtac.size() ? d.baixAtac[i] : (uint8_t) 0);
            w.v (i < d.baixValid.size() ? d.baixValid[i] : (uint8_t) 0);
        }
        w.n (d.bateria16.size());
        for (auto& b : d.bateria16) for (auto x : b) w.v (x);
        for (auto& c : d.cops) { w.n (c.size()); for (auto& [t, f] : c) { w.v ((float) t); w.v (a16 (f)); } }
        w.n (d.veu.size());
        for (auto& nv : d.veu) { w.v ((float) nv.ini); w.v ((float) nv.fi); w.v ((int8_t) nv.midi); }
        w.v ((uint8_t) d.graellaDeBateria); w.v ((uint8_t) d.separada);
        // 1.92: al final (els fitxers d'abans no ho tenen i es llegeixen igual)
        w.n (d.acompAtac.size());
        for (size_t i = 0; i < d.acompAtac.size(); ++i) { w.v (d.acompAtac[i]); w.v (i < d.acompNivell.size() ? d.acompNivell[i] : (uint8_t) 0); }
        // 1.97: el mapa de presència (al final: els fitxers d'abans no ho tenen)
        if (! d.fontValid.empty())
        {
            w.s += "PRES";
            w.n (d.fontValid.size());
            for (auto x : d.fontValid) w.v (x);
            for (auto& f : d.font16) { w.n (f.size()); for (auto x : f) w.v (x); }
        }
        // 1.100: les notes del baix i els cops dels instruments, en segons (al final: els fitxers d'abans no ho tenen)
        if (d.teEsdeveniments())
        {
            w.s += "ESDV";
            w.n (d.baixNotes.size());
            for (auto& nb : d.baixNotes) { w.v ((float) nb.ini); w.v ((float) nb.fi); w.v ((int8_t) nb.midi); }
            for (auto& c : d.copsFont) { w.n (c.size()); for (auto& [t, f] : c) { w.v ((float) t); w.v (a16 (f)); } }
        }
        // 1.104: el que fa l'acompanyament (al final: els fitxers d'abans no ho tenen)
        if (! d.altres.buida())
        {
            w.s += "ALTR";
            w.n (d.altres.trames.size());
            for (auto& t : d.altres.trames)
            {
                w.v ((uint8_t) ((t.notes & 7) | (t.quinta ? 8 : 0)));
                w.v (t.midi);
                w.v (t.nivell);
            }
            w.n (d.altres.notes.size());
            for (auto& na : d.altres.notes) { w.v ((float) na.ini); w.v ((float) na.fi); w.v ((int8_t) na.midi); w.v (na.forca); }
        }
        // 1.147: el separador, i la guitarra i el piano sols (al final: els fitxers d'abans no ho tenen)
        if (d.separador != SepDemucs)
        {
            w.s += "SOLS";
            w.v (d.separador);
            for (auto& s : d.sols)
            {
                w.n (s.atac.size());
                for (size_t i = 0; i < s.atac.size(); ++i) { w.v (s.atac[i]); w.v (i < s.nivell.size() ? s.nivell[i] : (uint8_t) 0); }
                w.n (s.escolta.trames.size());
                for (auto& t : s.escolta.trames) { w.v ((uint8_t) ((t.notes & 7) | (t.quinta ? 8 : 0))); w.v (t.midi); w.v (t.nivell); }
                w.n (s.escolta.notes.size());
                for (auto& na : s.escolta.notes) { w.v ((float) na.ini); w.v ((float) na.fi); w.v ((int8_t) na.midi); w.v (na.forca); }
            }
        }
        // 1.148: els cops i les notes de la guitarra
        if (! d.copsGuitarra.buida())
        {
            const auto& g = d.copsGuitarra;
            w.s += "COPG";
            w.v (g.t0); w.v (g.salt);
            w.n (g.cops.size());
            for (auto& c : g.cops)
            {
                w.v ((float) c.t); w.v ((float) c.db); w.v ((uint8_t) c.quantes); w.v ((uint8_t) c.notes.size());
                for (int n : c.notes) w.v ((int8_t) n);
            }
            w.n (g.nivell.size());
            for (double x : g.nivell) w.v ((uint8_t) std::clamp (std::lround ((x + 120.0) * 2.0), 0L, 255L));
        }
        return w.s;
    }

    std::optional<DadesCanco> llegeixDades (const std::string& bytes)
    {
        if (bytes.size() < 8 || bytes.compare (0, 4, "MBDC") != 0) return std::nullopt;
        Lector l { bytes, 4 };
        if (l.v<uint32_t>() != 2) return std::nullopt;
        DadesCanco d;
        auto& e = d.escoltat;
        e.durada = l.v<double>(); e.bpm = l.v<double>(); e.bpmAlternatiu = l.v<double>(); e.afinacio = l.v<double>();
        e.seguretatBpm = l.v<float>(); e.fase = l.v<int32_t>();
        e.temps.resize (l.n());
        for (auto& t : e.temps) t = l.v<double>();
        e.perTemps.resize (l.n());
        for (auto& p : e.perTemps)
        {
            for (auto& x : p.croma) x = de16 (l.v<uint16_t>());
            for (auto& x : p.baix) x = de16 (l.v<uint16_t>());
            for (float* x : { &p.e, &p.eb, &p.em, &p.ea, &p.atacBaix }) *x = de16 (l.v<uint16_t>());
            for (auto& x : p.timbre) x = de16 (l.v<uint16_t>());
            p.tramesTimbre = (float) l.v<uint16_t>();
            if (! l.bo) return std::nullopt;
        }
        d.acomp.resize (l.n());
        for (auto& c : d.acomp) for (auto& x : c) x = de16 (l.v<uint16_t>());
        d.acompValid.resize (l.n());
        for (auto& x : d.acompValid) x = l.v<uint8_t>();
        const size_t nb = l.n();
        d.baixNota.resize (nb); d.baixAtac.resize (nb); d.baixValid.resize (nb);
        for (size_t i = 0; i < nb && l.bo; ++i) { d.baixNota[i] = l.v<int8_t>(); d.baixAtac[i] = l.v<uint8_t>(); d.baixValid[i] = l.v<uint8_t>(); }
        d.bateria16.resize (l.n());
        for (auto& b : d.bateria16) for (auto& x : b) x = l.v<uint8_t>();
        for (auto& c : d.cops) { c.resize (l.n()); for (auto& [t, f] : c) { t = (double) l.v<float>(); f = de16 (l.v<uint16_t>()); } }
        d.veu.resize (l.n());
        for (auto& nv : d.veu) { nv.ini = (double) l.v<float>(); nv.fi = (double) l.v<float>(); nv.midi = l.v<int8_t>(); }
        d.graellaDeBateria = l.v<uint8_t>() != 0;
        d.separada = l.v<uint8_t>() != 0;
        if (! l.bo || e.temps.size() != e.perTemps.size() + 1) return std::nullopt;
        if (l.p < bytes.size())   // 1.92: l'acompanyament per setzenes (els fitxers d'abans s'acaben just aquí)
        {
            const size_t na = l.n();
            std::vector<uint8_t> at (na), nv (na);
            for (size_t i = 0; i < na && l.bo; ++i) { at[i] = l.v<uint8_t>(); nv[i] = l.v<uint8_t>(); }
            if (! l.bo) return std::nullopt;   // tallat
            d.acompAtac = std::move (at); d.acompNivell = std::move (nv);
        }
        if (l.p + 4 <= bytes.size() && bytes.compare (l.p, 4, "PRES") == 0)   // 1.97
        {
            l.p += 4;
            std::vector<uint8_t> v (l.n());
            for (auto& x : v) x = l.v<uint8_t>();
            std::array<std::vector<uint8_t>, numFontsPresencia> f;
            for (auto& c : f) { c.resize (l.n()); for (auto& x : c) x = l.v<uint8_t>(); if (! l.bo) break; }
            if (! l.bo) return std::nullopt;
            d.fontValid = std::move (v); d.font16 = std::move (f);
        }
        if (l.p + 4 <= bytes.size() && bytes.compare (l.p, 4, "ESDV") == 0)   // 1.100
        {
            l.p += 4;
            std::vector<NotaBaix> nb (l.n());
            for (auto& x : nb) { x.ini = (double) l.v<float>(); x.fi = (double) l.v<float>(); x.midi = l.v<int8_t>(); if (! l.bo) break; }
            std::array<std::vector<std::pair<double, float>>, numFontsPresencia> cf;
            for (auto& c : cf)
            {
                if (! l.bo) break;
                c.resize (l.n());
                for (auto& [t, f] : c) { t = (double) l.v<float>(); f = de16 (l.v<uint16_t>()); if (! l.bo) break; }
            }
            if (! l.bo) return std::nullopt;
            d.baixNotes = std::move (nb); d.copsFont = std::move (cf);
        }
        if (l.p + 4 <= bytes.size() && bytes.compare (l.p, 4, "ALTR") == 0)   // 1.104
        {
            l.p += 4;
            EscoltaAltres ea;
            ea.trames.resize (l.n());
            for (auto& t : ea.trames)
            {
                const auto b = l.v<uint8_t>();
                t.notes = (uint8_t) (b & 7); t.quinta = (b & 8) != 0;
                t.midi = l.v<int8_t>(); t.nivell = l.v<uint8_t>();
                if (! l.bo) break;
            }
            if (l.bo)
            {
                ea.notes.resize (l.n());
                for (auto& na : ea.notes) { na.ini = (double) l.v<float>(); na.fi = (double) l.v<float>(); na.midi = l.v<int8_t>(); na.forca = l.v<uint8_t>(); if (! l.bo) break; }
            }
            if (! l.bo) return std::nullopt;
            d.altres = std::move (ea);
        }
        if (l.p + 4 <= bytes.size() && bytes.compare (l.p, 4, "SOLS") == 0)   // 1.147
        {
            l.p += 4;
            d.separador = l.v<uint8_t>();
            for (auto& s : d.sols)
            {
                const size_t n = l.n();
                s.atac.resize (n); s.nivell.resize (n);
                for (size_t i = 0; i < n && l.bo; ++i) { s.atac[i] = l.v<uint8_t>(); s.nivell[i] = l.v<uint8_t>(); }
                s.escolta.trames.resize (l.n());
                for (auto& t : s.escolta.trames)
                {
                    const auto b = l.v<uint8_t>();
                    t.notes = (uint8_t) (b & 7); t.quinta = (b & 8) != 0;
                    t.midi = l.v<int8_t>(); t.nivell = l.v<uint8_t>();
                    if (! l.bo) break;
                }
                s.escolta.notes.resize (l.n());
                for (auto& na : s.escolta.notes) { na.ini = (double) l.v<float>(); na.fi = (double) l.v<float>(); na.midi = l.v<int8_t>(); na.forca = l.v<uint8_t>(); if (! l.bo) break; }
                if (! l.bo) return std::nullopt;
            }
        }
        if (l.p + 4 <= bytes.size() && bytes.compare (l.p, 4, "COPG") == 0)   // 1.148
        {
            l.p += 4;
            auto& g = d.copsGuitarra;
            g.t0 = l.v<double>(); g.salt = l.v<double>();
            g.cops.resize (l.n());
            for (auto& c : g.cops)
            {
                c.t = (double) l.v<float>(); c.db = (double) l.v<float>(); c.quantes = l.v<uint8_t>();
                c.notes.resize (l.v<uint8_t>());
                for (auto& n : c.notes) n = l.v<int8_t>();
                if (! l.bo) return std::nullopt;
            }
            g.nivell.resize (l.n());
            for (auto& x : g.nivell) x = l.v<uint8_t>() / 2.0 - 120.0;
            if (! l.bo || ! (g.salt > 0.0)) return std::nullopt;
        }
        return d;
    }

    bool DadesCanco::teEsdeveniments() const
    {
        if (! baixNotes.empty()) return true;
        for (auto& c : copsFont) if (! c.empty()) return true;
        return false;
    }
}
