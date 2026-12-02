// Mibase 1.41: l'estructura d'una cançó (Intro, Estrofa, Pont, Tornada, C, Interludi, Final) pel timbre.
//
// Provat amb cançons marcades per en Roger (A.M.A.R.T.E., Lánzame hacia ti, Los Perros): l'energia per compàs és
// gairebé plana (màsters comprimits) i els acords es repeteixen entre parts; el que separa les parts és el so:
// el color (MFCC 1–8), els atacs (flux espectral), els aguts i el volum.
//  1. Unitats de 2 compassos. On canvia el so: novetat de Foote (nucli de 4 unitats per banda); els pics que
//     sobresurten (mitjana + 0,5 desviacions), separats 2 unitats com a mínim. Els trossos fluixos van a part.
//  2. Un tros llarg es parteix si les seves dues meitats no s'agruparien juntes.
//  3. Agrupament jeràrquic (mitjana dels trossos); els grups que sempre van seguits l'un de l'altre s'ajunten.
//  4. Noms pel paper de cada grup: Tornada (es repeteix i sona més plena), Pont (just abans de la tornada),
//     Estrofa (abans del pont), Intro (tot el d'abans de la primera estrofa), C (el que queda després de la
//     primera tornada), Final i Interludi (els trossos fluixos de la punta i del mig).
#include "mibase/LectorEstructura.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace mibase::lector::estructura
{
    namespace
    {
        constexpr int D = numTrets;

        using Vec = std::array<double, D>;

        double distancia (const Vec& a, const Vec& b)
        {
            double s = 0.0;
            for (int i = 0; i < D; ++i) s += (a[(size_t) i] - b[(size_t) i]) * (a[(size_t) i] - b[(size_t) i]);
            return std::sqrt (s);
        }

        Vec mitjana (const std::vector<Vec>& z, int a, int b)
        {
            Vec m {};
            for (int k = a; k < b; ++k) for (int i = 0; i < D; ++i) m[(size_t) i] += z[(size_t) k][(size_t) i];
            if (b > a) for (auto& v : m) v /= (b - a);
            return m;
        }

        double mediana (std::vector<double> v)
        {
            if (v.empty()) return 1.0;
            std::sort (v.begin(), v.end());
            const size_t n = v.size();
            return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
        }

        // La més freqüent; si empaten, la primera que ha sortit.
        int mesFrequent (const std::vector<int>& v)
        {
            std::map<int, int> q;
            for (int x : v) ++q[x];
            int millor = -1, n = 0;
            for (int x : v) if (q[x] > n) { n = q[x]; millor = x; }
            return millor;
        }
    }

    std::vector<Part> calcula (const std::vector<std::array<double, numTrets>>& trets, const Parametres& p0)
    {
        const Parametres& p = p0;
        const int n = (int) trets.size();
        std::vector<Part> res;
        if (n == 0) return res;

        // ---- Compassos que sonen; z-score de cada tret amb aquests ----
        std::vector<double> rms ((size_t) n);
        for (int k = 0; k < n; ++k) rms[(size_t) k] = trets[(size_t) k][D - 1];
        const double medRms = mediana (rms);
        std::vector<bool> sona ((size_t) n);
        int quantsSonen = 0;
        for (int k = 0; k < n; ++k) { sona[(size_t) k] = rms[(size_t) k] > medRms - 1.5; quantsSonen += sona[(size_t) k] ? 1 : 0; }
        std::vector<Vec> z ((size_t) n);
        {
            Vec mu {}, sd {};
            int q = 0;
            for (int k = 0; k < n; ++k)
                if (sona[(size_t) k] || quantsSonen == 0) { for (int i = 0; i < D; ++i) mu[(size_t) i] += trets[(size_t) k][(size_t) i]; ++q; }
            for (auto& v : mu) v /= std::max (1, q);
            for (int k = 0; k < n; ++k)
                if (sona[(size_t) k] || quantsSonen == 0)
                    for (int i = 0; i < D; ++i) { const double d = trets[(size_t) k][(size_t) i] - mu[(size_t) i]; sd[(size_t) i] += d * d; }
            // un mínim per a cada tret (un 40 % del que varien en cançons reals): si un tret gairebé no canvia en tota la
            // cançó, el soroll no s'ha d'inflar fins a semblar un canvi de part
            static constexpr double minim[D] = { 1.5, 1.2, 0.8, 0.7, 0.7, 0.6, 0.6, 0.5, 0.12, 0.2, 0.08 };
            for (int i = 0; i < D; ++i) sd[(size_t) i] = std::max (std::sqrt (sd[(size_t) i] / std::max (1, q)), minim[i]);
            for (int k = 0; k < n; ++k)
                for (int i = 0; i < D; ++i) z[(size_t) k][(size_t) i] = (trets[(size_t) k][(size_t) i] - mu[(size_t) i]) / sd[(size_t) i];
        }

        // ---- Unitats de 2 compassos ----
        std::vector<int> ini, fi;
        for (int k = 0; k < n; k += 2) { ini.push_back (k); fi.push_back (std::min (n, k + 2)); }
        const int m = (int) ini.size();
        std::vector<Vec> u ((size_t) m);
        std::vector<bool> us ((size_t) m);
        for (int i = 0; i < m; ++i)
        {
            u[(size_t) i] = mitjana (z, ini[(size_t) i], fi[(size_t) i]);
            int s = 0;
            for (int k = ini[(size_t) i]; k < fi[(size_t) i]; ++k) s += sona[(size_t) k] ? 1 : 0;
            us[(size_t) i] = s * 2 > fi[(size_t) i] - ini[(size_t) i];
        }

        // ---- 1. On canvia el so ----
        std::vector<std::vector<double>> S ((size_t) m, std::vector<double> ((size_t) m, 0.0));
        {
            std::vector<double> ds;
            for (int i = 0; i < m; ++i)
                for (int j = 0; j < m; ++j)
                {
                    S[(size_t) i][(size_t) j] = distancia (u[(size_t) i], u[(size_t) j]);
                    if (us[(size_t) i] && us[(size_t) j]) ds.push_back (S[(size_t) i][(size_t) j]);
                }
            double med = mediana (ds);
            if (med <= 0.0) med = 1.0;
            for (auto& fila : S) for (auto& v : fila) v = std::exp (-v / med);
        }
        auto blocMig = [&] (int a0, int a1, int b0, int b1)
        {
            double s = 0.0;
            for (int i = a0; i < a1; ++i) for (int j = b0; j < b1; ++j) s += S[(size_t) i][(size_t) j];
            return s / std::max (1, (a1 - a0) * (b1 - b0));
        };
        std::vector<double> nov ((size_t) m + 1, 0.0);
        for (int i = 1; i < m; ++i)
        {
            const int a0 = std::max (0, i - p.nucli), b1 = std::min (m, i + p.nucli);
            nov[(size_t) i] = 0.5 * (blocMig (a0, i, a0, i) + blocMig (i, b1, i, b1)) - blocMig (a0, i, i, b1);
        }
        auto aprop = [&] (int i) { return (i - 1 >= 0 && ! us[(size_t) i - 1]) || (i < m && ! us[(size_t) i]); };
        std::vector<int> limits;
        {
            std::vector<double> ref;
            for (int i = 1; i < m; ++i) if (! aprop (i)) ref.push_back (nov[(size_t) i]);
            if (! ref.empty())
            {
                const double mu = std::accumulate (ref.begin(), ref.end(), 0.0) / (double) ref.size();
                double sd = 0.0;
                for (double v : ref) sd += (v - mu) * (v - mu);
                sd = std::sqrt (sd / (double) ref.size());
                const double llindar = mu + p.llindarNovetat * sd;
                std::vector<int> cand;
                for (int i = 1; i < m; ++i) if (! aprop (i)) cand.push_back (i);
                std::stable_sort (cand.begin(), cand.end(), [&] (int x, int y) { return nov[(size_t) x] > nov[(size_t) y]; });
                for (int i : cand)
                {
                    if (nov[(size_t) i] < llindar) break;
                    bool lluny = true;
                    for (int j : limits) lluny = lluny && std::abs (i - j) >= p.distanciaMinima;
                    if (lluny) limits.push_back (i);
                }
            }
            // els trossos fluixos, a part
            for (int i = 0; i < m;)
            {
                if (us[(size_t) i]) { ++i; continue; }
                int j = i;
                while (j + 1 < m && ! us[(size_t) j + 1]) ++j;
                if (i > 0) limits.push_back (i);
                if (j < m - 1) limits.push_back (j + 1);
                i = j + 1;
            }
            std::sort (limits.begin(), limits.end());
            limits.erase (std::unique (limits.begin(), limits.end()), limits.end());
        }
        struct Tros { int a, b; bool fluix; };
        std::vector<Tros> trossos;   // en unitats
        {
            int a = 0;
            for (int l : limits) if (l > a && l < m) { trossos.push_back ({ a, l, false }); a = l; }
            trossos.push_back ({ a, m, false });
            for (auto& t : trossos)
            {
                int s = 0;
                for (int i = t.a; i < t.b; ++i) s += us[(size_t) i] ? 1 : 0;
                t.fluix = s * 2 <= t.b - t.a;
            }
        }

        // Els passos 2–4 depenen molt del llindar d'agrupar: es fan amb uns quants llindars al voltant del triat
        // i cada compàs es queda el nom que surt més vegades (més estable que un sol llindar).
        auto etiqueta = [&] (double agrupa)
        {
            auto tl = trossos;
            // ---- 2. Un tros llarg es parteix si les seves meitats no s'agruparien juntes ----
            auto dU = [&] (int a, int s, int b)
            {
                Vec x {}, y {};
                for (int i = a; i < s; ++i) for (int k = 0; k < D; ++k) x[(size_t) k] += u[(size_t) i][(size_t) k] / (s - a);
                for (int i = s; i < b; ++i) for (int k = 0; k < D; ++k) y[(size_t) k] += u[(size_t) i][(size_t) k] / (b - s);
                return distancia (x, y) / std::sqrt ((double) D);
            };
            for (size_t k = 0; k < tl.size();)
            {
                const auto t = tl[k];
                double millor = 0.0;
                int on = -1;
                if (! t.fluix && t.b - t.a >= 2 * p.partirMinim)
                    for (int s = t.a + p.partirMinim; s <= t.b - p.partirMinim; ++s)
                    {
                        const double d = dU (t.a, s, t.b);
                        if (d > millor) { millor = d; on = s; }
                    }
                if (on >= 0 && millor > agrupa)
                {
                    tl[k] = { t.a, on, false };
                    tl.insert (tl.begin() + (long) k + 1, Tros { on, t.b, false });
                }
                else ++k;
            }

            // En compassos
            struct Seg { int a, b; bool fluix; int grup = -1; };
            std::vector<Seg> segs;
            for (auto& t : tl) segs.push_back ({ ini[(size_t) t.a], fi[(size_t) t.b - 1], t.fluix });

            // ---- 3. Grups (jeràrquic, per mitjanes) ----
            {
                std::vector<Vec> mm (segs.size());
                for (size_t k = 0; k < segs.size(); ++k) mm[k] = mitjana (z, segs[k].a, segs[k].b);
                std::vector<std::vector<int>> cl;
                for (int k = 0; k < (int) segs.size(); ++k) if (! segs[(size_t) k].fluix) cl.push_back ({ k });
                auto d = [&] (int x, int y) { return distancia (mm[(size_t) x], mm[(size_t) y]) / std::sqrt ((double) D); };
                for (;;)
                {
                    double millor = 1e9;
                    int ca = -1, cb = -1;
                    for (int i = 0; i < (int) cl.size(); ++i)
                        for (int j = i + 1; j < (int) cl.size(); ++j)
                        {
                            double s = 0.0;
                            for (int x : cl[(size_t) i]) for (int y : cl[(size_t) j]) s += d (x, y);
                            s /= (double) (cl[(size_t) i].size() * cl[(size_t) j].size());
                            if (s < millor) { millor = s; ca = i; cb = j; }
                        }
                    if (ca < 0 || millor > agrupa) break;
                    cl[(size_t) ca].insert (cl[(size_t) ca].end(), cl[(size_t) cb].begin(), cl[(size_t) cb].end());
                    cl.erase (cl.begin() + cb);
                }
                std::sort (cl.begin(), cl.end(), [] (const auto& x, const auto& y) { return *std::min_element (x.begin(), x.end()) < *std::min_element (y.begin(), y.end()); });
                for (size_t c = 0; c < cl.size(); ++c) for (int k : cl[c]) segs[(size_t) k].grup = (int) c;
            }
            // Els seguits del mateix grup, junts; i els grups que sempre van seguits (X sempre seguit de Y i Y sempre després de X), junts.
            for (int volta = 0; volta < 6; ++volta)
            {
                std::vector<Seg> r;
                for (auto& s : segs)
                {
                    if (! r.empty() && r.back().grup == s.grup && s.grup >= 0) r.back().b = s.b;
                    else r.push_back (s);
                }
                segs.swap (r);
                for (auto& s : segs) s.fluix = s.grup < 0;
                std::vector<int> grups;
                for (auto& s : segs) if (s.grup >= 0) grups.push_back (s.grup);
                std::sort (grups.begin(), grups.end());
                grups.erase (std::unique (grups.begin(), grups.end()), grups.end());
                bool fet = false;
                for (int x : grups)
                {
                    std::vector<int> ox;
                    for (int k = 0; k < (int) segs.size(); ++k) if (segs[(size_t) k].grup == x) ox.push_back (k);
                    if (ox.size() < 2) continue;
                    int y = -100;
                    bool unic = true;
                    for (int k : ox)
                    {
                        const int seg = k + 1 < (int) segs.size() ? segs[(size_t) k + 1].grup : -99;
                        if (y == -100) y = seg; else if (y != seg) unic = false;
                    }
                    if (! unic || y < 0 || y == x) continue;
                    bool sempre = true;
                    for (int k = 0; k < (int) segs.size(); ++k)
                        if (segs[(size_t) k].grup == y && ! (k > 0 && segs[(size_t) k - 1].grup == x)) sempre = false;
                    if (! sempre) continue;
                    for (int i = (int) ox.size() - 1; i >= 0; --i)
                    {
                        const int k = ox[(size_t) i];
                        segs[(size_t) k].b = segs[(size_t) k + 1].b;
                        segs.erase (segs.begin() + k + 1);
                    }
                    fet = true;
                    break;
                }
                if (! fet) break;
            }

            // ---- 4. Noms ----
            const int np = (int) segs.size();
            std::vector<double> inten ((size_t) np, 0.0);
            for (int k = 0; k < np; ++k)
            {
                for (int b = segs[(size_t) k].a; b < segs[(size_t) k].b; ++b) inten[(size_t) k] += z[(size_t) b][8] + z[(size_t) b][9] + 0.5 * z[(size_t) b][10];
                inten[(size_t) k] /= std::max (1, segs[(size_t) k].b - segs[(size_t) k].a);
            }
            std::map<int, std::vector<int>> occ;
            for (int k = 0; k < np; ++k) if (segs[(size_t) k].grup >= 0) occ[segs[(size_t) k].grup].push_back (k);
            std::vector<std::string> nom ((size_t) np);
            int tornada = -1, pont = -1, estrofa = -1;
            if (! occ.empty())
            {
                std::vector<int> repetits;
                for (auto& [g, v] : occ)
                {
                    int q = 0;
                    for (int k : v) if (k > 0) ++q;
                    if (q >= 2) repetits.push_back (g);
                }
                if (repetits.empty()) for (auto& [g, v] : occ) repetits.push_back (g);
                double millor = -1e9;
                for (int g : repetits)
                {
                    double s = 0.0;
                    for (int k : occ[g]) s += inten[(size_t) k];
                    s /= (double) occ[g].size();
                    if (s > millor) { millor = s; tornada = g; }
                }
                // Una tornada en dues meitats que sonen diferent: el grup que va just abans de totes les tornades,
                // que gairebé sempre en va seguit i que sona igual de ple, també és tornada.
                {
                    auto mitjaI = [&] (int g) { double s = 0.0; for (int k : occ[g]) s += inten[(size_t) k]; return s / (double) occ[g].size(); };
                    int x = -2;
                    bool sempre = true;
                    for (int k : occ[tornada])
                    {
                        if (k == 0) continue;
                        const int g = segs[(size_t) k - 1].grup;
                        if (x == -2) x = g; else if (x != g) sempre = false;
                    }
                    if (sempre && x >= 0 && x != tornada && occ[x].size() >= 2 && std::abs (mitjaI (x) - mitjaI (tornada)) < 0.5)
                    {
                        int seguit = 0;
                        for (int k : occ[x]) if (k + 1 < np && segs[(size_t) k + 1].grup == tornada) ++seguit;
                        if (seguit * 3 >= (int) occ[x].size() * 2)
                        {
                            for (int k : occ[x]) if (k + 1 < np && segs[(size_t) k + 1].grup == tornada) { segs[(size_t) k].grup = tornada; occ[tornada].push_back (k); }
                            std::sort (occ[tornada].begin(), occ[tornada].end());
                            std::vector<int> resta;
                            for (int k : occ[x]) if (segs[(size_t) k].grup == x) resta.push_back (k);
                            if (resta.empty()) occ.erase (x); else occ[x] = resta;
                        }
                    }
                }
                for (int k : occ[tornada]) nom[(size_t) k] = "Tornada";
                std::vector<int> abans;
                for (int k = 1; k < np; ++k)
                    if (segs[(size_t) k].grup == tornada && segs[(size_t) k - 1].grup >= 0 && segs[(size_t) k - 1].grup != tornada) abans.push_back (segs[(size_t) k - 1].grup);
                if (! abans.empty())
                {
                    const int c = mesFrequent (abans);
                    if (occ[c].front() > 0) pont = c;
                }
                const int diana = pont >= 0 ? pont : tornada;
                std::vector<int> pre;
                for (int k : occ[diana])
                    if (k > 0 && segs[(size_t) k - 1].grup >= 0 && segs[(size_t) k - 1].grup != tornada && segs[(size_t) k - 1].grup != pont)
                        pre.push_back (segs[(size_t) k - 1].grup);
                if (! pre.empty()) estrofa = mesFrequent (pre);
            }
            int primeraTornada = np, ultimaTornada = -1;
            for (int k = 1; k < np; ++k)
                if (nom[(size_t) k] == "Tornada") { primeraTornada = std::min (primeraTornada, k); ultimaTornada = k; }
            for (int k = 0; k < np; ++k)
            {
                if (! nom[(size_t) k].empty()) continue;
                const int g = segs[(size_t) k].grup;
                if (g < 0) nom[(size_t) k] = k == 0 ? "Intro" : (k == np - 1 ? "Final" : "Interludi");
                else if (g == pont) nom[(size_t) k] = "Pont";
                else if (g == estrofa) nom[(size_t) k] = "Estrofa";
            }
            // el tros sense nom just abans d'un pont és una estrofa (la segona estrofa sovint sona diferent)
            for (int k = 2; k < np; ++k)
                if (nom[(size_t) k] == "Pont" && nom[(size_t) k - 1].empty()) nom[(size_t) k - 1] = "Estrofa";
            int primeraEstrofa = primeraTornada;
            for (int k = 0; k < np; ++k) if (nom[(size_t) k] == "Estrofa") { primeraEstrofa = k; break; }
            // Abans de la primera estrofa: el que sona com l'estrofa també ho és (hi ha cançons sense intro); el que queda
            // entre dues estrofes, pont; la resta, intro.
            double iEstrofa = 0.0;
            int qEstrofa = 0;
            for (int k = 0; k < np; ++k) if (nom[(size_t) k] == "Estrofa") { iEstrofa += inten[(size_t) k]; ++qEstrofa; }
            for (int k = 0; k < primeraEstrofa; ++k)
            {
                auto& x = nom[(size_t) k];
                if (qEstrofa > 0 && x.empty() && segs[(size_t) k].grup >= 0 && segs[(size_t) k].b - segs[(size_t) k].a >= 6
                    && std::abs (inten[(size_t) k] - iEstrofa / qEstrofa) < 2.0) x = "Estrofa";
            }
            for (int k = 1; k + 1 < primeraEstrofa + 1 && k + 1 < np; ++k)
                if (nom[(size_t) k].empty() && nom[(size_t) k - 1] == "Estrofa" && nom[(size_t) k + 1] == "Estrofa") nom[(size_t) k] = "Pont";
            for (int k = 0; k < np; ++k) if (nom[(size_t) k] == "Estrofa") { primeraEstrofa = k; break; }
            for (int k = 0; k < primeraEstrofa; ++k)
            {
                auto& x = nom[(size_t) k];
                if (x.empty() || x == "Tornada" || x == "Pont" || x == "Interludi") x = "Intro";
            }
            for (int k = 0; k < np; ++k)
                if (nom[(size_t) k].empty()) nom[(size_t) k] = k > primeraTornada ? "C" : "Intro";
            if (np > 1 && np - 1 > ultimaTornada && nom[(size_t) np - 1] == "C" && segs[(size_t) np - 1].b - segs[(size_t) np - 1].a <= 6)
                nom[(size_t) np - 1] = "Final";

            std::vector<std::string> perCompas ((size_t) n);
            for (int k = 0; k < np; ++k)
                for (int c = segs[(size_t) k].a; c < segs[(size_t) k].b; ++c) perCompas[(size_t) c] = nom[(size_t) k];
            return perCompas;
        };
        std::vector<std::map<std::string, int>> vots ((size_t) n);
        for (int i = -3; i <= 3; ++i)
        {
            const auto e = etiqueta (p.agrupar + 0.05 * i);
            for (int c = 0; c < n; ++c) ++vots[(size_t) c][e[(size_t) c]];
        }
        for (int c = 0; c < n; ++c)
        {
            std::string millor;
            int q = -1;
            for (auto& [nm, v] : vots[(size_t) c]) if (v > q) { q = v; millor = nm; }
            if (! res.empty() && res.back().nom == millor) res.back().compasFi = c + 1;
            else res.push_back ({ millor, c, c + 1 });
        }
        return res;
    }
}
