#include <array>
#include "mibase/LectorBateria.h"
#include "mibase/FFT.h"

#include <algorithm>
#include <cmath>

namespace mibase::lector
{
    const char* nomCarril (int c)
    {
        static const char* n[numCarrils] = { "Bombo", "Caixa", "Charles", "Plats", "Tom 1", "Tom 2", "Tom 3" };
        return c >= 0 && c < numCarrils ? n[c] : "";
    }

    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        enum Banda { Greu = 0, Cos, Soroll, Agut, numBandes };

        double percentil (std::vector<double> v, double p)
        {
            if (v.empty()) return 0.0;
            const size_t k = std::min (v.size() - 1, (size_t) (p * (double) (v.size() - 1)));
            std::nth_element (v.begin(), v.begin() + (long) k, v.end());
            return v[k];
        }
    }

    std::vector<Graella> transcriuBateria (const float* x, size_t n, double fs, const Analisi& a)
    {
        std::vector<Graella> r;
        if (x == nullptr || n == 0 || ! a.correcte || a.temps.size() < 8) return r;

        // ---- Energia de 4 bandes per trames curtes (~23 ms, cada ~3 ms) ----
        int nF = 64;
        while (nF < 0.023 * fs) nF <<= 1;
        const int hop = std::max (1, (int) std::lround (fs * 0.0029));
        const double fps = fs / hop;
        const int numT = (int) (n / (size_t) hop) + 1;
        const double limits[numBandes][2] = { { 30, 150 }, { 150, 1200 }, { 1500, 5000 }, { 6500, std::min (10500.0, fs * 0.48) } };
        std::vector<std::array<float, numBandes>> nivell ((size_t) numT);
        {
            fft::FFT t (nF);
            std::vector<fft::C> buf ((size_t) nF);
            std::vector<float> fin ((size_t) nF);
            for (int i = 0; i < nF; ++i) fin[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / nF));
            int k0[numBandes], k1[numBandes];
            for (int b = 0; b < numBandes; ++b)
            {
                k0[b] = std::max (1, (int) std::floor (limits[b][0] * nF / fs));
                k1[b] = std::min (nF / 2 - 1, std::max (k0[b], (int) std::ceil (limits[b][1] * nF / fs)));
            }
            for (int f = 0; f < numT; ++f)
            {
                const long long ini = (long long) f * hop - nF / 2;
                for (int i = 0; i < nF; ++i)
                {
                    const long long k = ini + i;
                    buf[(size_t) i] = { (k >= 0 && (size_t) k < n) ? x[k] * fin[(size_t) i] : 0.0f, 0.0f };
                }
                t.fa (buf.data(), false);
                for (int b = 0; b < numBandes; ++b)
                {
                    double e = 0.0;
                    for (int k = k0[b]; k <= k1[b]; ++k) e += (double) buf[(size_t) k].r * buf[(size_t) k].r + (double) buf[(size_t) k].i * buf[(size_t) k].i;
                    nivell[(size_t) f][(size_t) b] = (float) (10.0 * std::log10 (e / (k1[b] - k0[b] + 1) + 1e-12));
                }
            }
        }
        // Terra: res per sota de 50 dB del màxim de la banda (el silenci digital faria pujades enormes).
        std::array<float, numBandes> maxNivell;
        maxNivell.fill (-1e9f);
        for (auto& v : nivell) for (int b = 0; b < numBandes; ++b) maxNivell[(size_t) b] = std::max (maxNivell[(size_t) b], v[(size_t) b]);
        for (auto& v : nivell) for (int b = 0; b < numBandes; ++b) v[(size_t) b] = std::max (v[(size_t) b], maxNivell[(size_t) b] - 50.0f);
        // Atac = quant puja el nivell respecte del mínim dels ~12 ms d'abans (en dB, només pujades).
        std::vector<std::array<float, numBandes>> atac ((size_t) numT);
        const int enrere = std::max (1, (int) std::lround (0.012 * fps));
        for (int f = 0; f < numT; ++f)
            for (int b = 0; b < numBandes; ++b)
            {
                float mn = nivell[(size_t) f][(size_t) b];
                for (int d = 1; d <= enrere && f - d >= 0; ++d) mn = std::min (mn, nivell[(size_t) (f - d)][(size_t) b]);
                atac[(size_t) f][(size_t) b] = std::max (0.0f, nivell[(size_t) f][(size_t) b] - mn);
            }

        // ---- Els passos (setzenes) de cada compàs, a partir dels temps ----
        size_t fase = 0;
        while (fase < a.temps.size() && a.temps[fase] < a.iniciCompas - 1e-6) ++fase;
        const int numC = a.numCompassos();
        struct Pas { int compas, pas; int trama; std::array<float, numBandes> v; std::array<float, numBandes> niv; float sosteniment, cosSoroll; };
        std::vector<Pas> passos;
        const int finestra = std::max (1, (int) std::lround (0.03 * fps));
        for (int c = 0; c < numC; ++c)
            for (int tb = 0; tb < a.tempsPerCompas; ++tb)   // 1.99
            {
                const size_t ib = fase + (size_t) (c * a.tempsPerCompas + tb);
                if (ib + 1 >= a.temps.size()) break;
                const double t0 = a.temps[ib], t1 = a.temps[ib + 1];
                for (int s = 0; s < 4; ++s)
                {
                    const double t = t0 + (t1 - t0) * s / 4.0;
                    const int fc = (int) std::lround (t * fps);
                    const int dmax = std::min (finestra, std::max (1, (int) ((t1 - t0) / 8.0 * fps)));   // mai més enllà de mitja setzena
                    Pas p { c, tb * 4 + s, fc, {}, {}, 0.0f, 0.0f };
                    for (int b = 0; b < numBandes; ++b)
                    {
                        float mx = 0.0f;
                        int fm = fc;
                        for (int d = -dmax; d <= dmax; ++d)
                        {
                            const int f = fc + d;
                            if (f >= 0 && f < numT && atac[(size_t) f][(size_t) b] > mx) { mx = atac[(size_t) f][(size_t) b]; fm = f; }
                        }
                        p.v[(size_t) b] = mx;
                        // el nivell, una mica després de l'atac (el cop ja sona)
                        const int fn = std::min (numT - 1, std::max (0, fm + (int) (0.008 * fps)));
                        p.niv[(size_t) b] = nivell[(size_t) fn][(size_t) b];
                        if (b == Soroll)
                        {
                            const int f30 = std::min (numT - 1, fm + (int) (0.03 * fps));
                            p.cosSoroll = nivell[(size_t) f30][(size_t) b] - nivell[(size_t) fn][(size_t) b];   // la caixa encara sona; un clic, no
                        }
                        if (b == Agut)
                        {
                            const int fs2 = std::min (numT - 1, fm + (int) (0.2 * fps));
                            p.sosteniment = nivell[(size_t) fs2][(size_t) b] - nivell[(size_t) fn][(size_t) b];   // 0 = es manté; molt negatiu = s'apaga
                        }
                    }
                    passos.push_back (p);
                }
            }
        if (passos.empty()) return r;

        // Referència de cada banda: els atacs forts (percentil 95).
        std::array<double, numBandes> ref {};
        for (int b = 0; b < numBandes; ++b)
        {
            std::vector<double> v;
            for (auto& p : passos) v.push_back (p.v[(size_t) b]);
            ref[(size_t) b] = std::max (3.0, percentil (v, 0.95));
        }
        auto norm = [&] (const Pas& p, int b) { return p.v[(size_t) b] / ref[(size_t) b]; };
        auto vel = [] (double v) { return (uint8_t) std::clamp ((int) std::lround (40.0 + 87.0 * std::min (1.0, v)), 1, 127); };

        r.assign ((size_t) numC, Graella {});
        for (auto& p : passos)
        {
            auto& g = r[(size_t) p.compas];
            const double bo = norm (p, Greu), so = norm (p, Soroll), ag = norm (p, Agut);
            auto prop = [&] (int b, float db) { return p.niv[(size_t) b] > maxNivell[(size_t) b] - db; };
            if (bo > 0.35 && prop (Greu, 12.0f)) g[Bombo][(size_t) p.pas] = vel (bo);
            // la caixa: soroll del mig fort (prop del màxim de la banda) que es manté uns 30 ms (un clic de bombo, no)
            const bool caixa = so > 0.3 && prop (Soroll, 6.0f) && p.cosSoroll > -8.0f;
            if (caixa) g[Caixa][(size_t) p.pas] = vel (so);
            if (ag > 0.3 && prop (Agut, 18.0f) && (! caixa || p.niv[Agut] > p.niv[Soroll] + 3.0f))
            {
                if (p.sosteniment > -8.0f) g[Plat][(size_t) p.pas] = vel (ag);
                else g[Charles][(size_t) p.pas] = vel (ag);
            }
        }
        // 1.51: centrat en bombo, caixa i charles. Els cops aguts que s'allarguen: si es repeteixen al compàs (3 o més) porten
        // el temps (ride, charles obert) i compten com a charles; si són pocs, són plats de remat (crash) i no s'apunten.
        for (auto& g : r)
        {
            int llargs = 0;
            for (int s = 0; s < 16; ++s) if (g[Plat][(size_t) s] > 0) ++llargs;
            for (int s = 0; s < 16; ++s)
            {
                if (llargs >= 3 && g[Plat][(size_t) s] > 0) g[Charles][(size_t) s] = std::max (g[Charles][(size_t) s], g[Plat][(size_t) s]);
                g[Plat][(size_t) s] = 0;
            }
        }
        // El charles regular: si toca gairebé totes les corxeres (o setzenes) i només falta on hi ha la caixa, s'hi posa.
        for (auto& g : r)
            for (int pas : { 2, 1 })
            {
                int hi = 0, total = 0, faltaAmbCaixa = 0;
                for (int s = 0; s < 16; s += pas)
                {
                    ++total;
                    if (g[Charles][(size_t) s] > 0) ++hi;
                    else if (g[Caixa][(size_t) s] > 0 && (s == 4 || s == 12)) ++faltaAmbCaixa;   // només la caixa del 2 i el 4 (en un redoble, el charles calla de debò)
                }
                if (hi >= total / 2 && hi + faltaAmbCaixa == total && faltaAmbCaixa > 0)
                {
                    int suma = 0;
                    for (int s = 0; s < 16; s += pas) suma += g[Charles][(size_t) s];
                    for (int s = 0; s < 16; s += pas) if (g[Charles][(size_t) s] == 0 && (s == 4 || s == 12)) g[Charles][(size_t) s] = (uint8_t) (suma / std::max (1, hi));
                    break;
                }
            }
        return r;
    }

    PatroBateria patroDeLaPart (const std::vector<Graella>& g, int ini, int fi, int caselles)
    {
        PatroBateria p;
        p.caselles = std::clamp (caselles, 1, 16);
        ini = std::max (0, ini);
        fi = std::min ((int) g.size(), fi);
        if (fi <= ini) return p;
        const int len = fi - ini;
        const int cos = len >= 3 ? len - 1 : len;   // l'últim pot ser un redoble
        auto fesPatro = [&] (int periode)
        {
            std::vector<Graella> pat ((size_t) periode, Graella {});
            for (int o = 0; o < periode; ++o)
                for (int c = 0; c < numCarrils; ++c)
                    for (int s = 0; s < 16; ++s)
                    {
                        std::vector<int> v;
                        int quants = 0;
                        for (int k = ini + o; k < ini + cos; k += periode) { ++quants; if (g[(size_t) k][(size_t) c][(size_t) s] > 0) v.push_back (g[(size_t) k][(size_t) c][(size_t) s]); }
                        if (quants > 0 && (int) v.size() * 2 >= quants && ! v.empty())
                        {
                            std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                            pat[(size_t) o][(size_t) c][(size_t) s] = (uint8_t) v[v.size() / 2];
                        }
                    }
            return pat;
        };
        auto acord = [&] (const std::vector<Graella>& pat)
        {
            int iguals = 0, total = 0;
            for (int k = ini; k < ini + cos; ++k)
                for (int c = 0; c < numCarrils; ++c)
                    for (int s = 0; s < 16; ++s)
                    {
                        ++total;
                        if ((g[(size_t) k][(size_t) c][(size_t) s] > 0) == (pat[(size_t) ((k - ini) % (int) pat.size())][(size_t) c][(size_t) s] > 0)) ++iguals;
                    }
            return total > 0 ? (double) iguals / total : 1.0;
        };
        auto p1 = fesPatro (1);
        p.compassos = p1;
        if (cos >= 4)
        {
            auto p2 = fesPatro (2);
            if (acord (p2) > acord (p1) + 1e-9 && p2[0] != p2[1]) p.compassos = p2;   // la diferència es repeteix a tots els compassos parells o senars
        }
        // El redoble: l'últim compàs, si és prou diferent del patró
        if (len >= 3)
        {
            const auto& ult = g[(size_t) fi - 1];
            const auto& pat = p.compassos[(size_t) ((len - 1) % (int) p.compassos.size())];
            int dif = 0;
            for (int c = 0; c < numCarrils; ++c)
                for (int s = 0; s < 16; ++s) if ((ult[(size_t) c][(size_t) s] > 0) != (pat[(size_t) c][(size_t) s] > 0)) ++dif;
            if (dif >= 4) { p.teRedoble = true; p.redoble = ult; }
        }
        int cops = 0;
        for (auto& c : p.compassos) for (auto& carril : c) for (auto v : carril) if (v > 0) ++cops;
        p.copsPerCompas = (float) cops / (float) p.compassos.size();
        return p;
    }

    std::string textPatro (const PatroBateria& p)
    {
        std::string s;
        for (int c = 0; c < numCarrils; ++c)
        {
            bool hi = false;
            for (auto& g : p.compassos) for (auto v : g[(size_t) c]) hi = hi || v > 0;
            if (! hi) continue;
            if (! s.empty()) s += "  ";
            s += std::string (nomCarril (c)) + " ";
            for (size_t k = 0; k < p.compassos.size(); ++k)
            {
                if (k > 0) s += "|";
                for (int i = 0; i < p.caselles; ++i) s += p.compassos[k][(size_t) c][(size_t) i] > 0 ? 'x' : '.';
            }
        }
        if (p.teRedoble) s += "  (+ redoble)";
        return s;
    }

    std::vector<int> corregeixPart (std::vector<Graella>& g, int ini, int fi, const PatroBateria& abans, const PatroBateria& despres, bool ambRedoble)
    {
        std::vector<int> canviats;
        ini = std::max (0, ini);
        fi = std::min ((int) g.size(), fi);
        if (fi <= ini || abans.compassos.empty() || despres.compassos.size() != abans.compassos.size()) return canviats;
        const int len = fi - ini;
        const int cos = len >= 3 ? len - 1 : len;
        const int n = (int) abans.compassos.size();
        // l'últim compàs segueix el patró si no és un redoble
        const int fins = abans.teRedoble ? ini + cos : fi;
        for (int k = ini; k < fins; ++k)
        {
            const auto& A = abans.compassos[(size_t) ((k - ini) % n)];
            const auto& D = despres.compassos[(size_t) ((k - ini) % n)];
            auto& G = g[(size_t) k];
            const auto vell = G;
            for (int s = 0; s < 16; ++s)
            {
                std::vector<int> tret, posat;
                for (int c = 0; c < numCarrils; ++c)
                {
                    const bool a = A[(size_t) c][(size_t) s] > 0, d = D[(size_t) c][(size_t) s] > 0;
                    if (a && ! d) tret.push_back (c);
                    if (! a && d) posat.push_back (c);
                }
                if (tret.empty() && posat.empty()) continue;
                int vmax = 0;
                for (int c : tret) { vmax = std::max (vmax, (int) G[(size_t) c][(size_t) s]); G[(size_t) c][(size_t) s] = 0; }
                for (int c : posat)
                {
                    auto& x = G[(size_t) c][(size_t) s];
                    if (! tret.empty()) { if (vmax > 0) x = (uint8_t) std::max ((int) x, vmax); }   // canvi de carril: on hi havia el cop
                    else if (x == 0) x = D[(size_t) c][(size_t) s];                                    // afegit
                }
            }
            if (G != vell) canviats.push_back (k);
        }
        if (ambRedoble && abans.teRedoble && despres.teRedoble && len >= 3 && g[(size_t) fi - 1] != despres.redoble)
        {
            g[(size_t) fi - 1] = despres.redoble;
            canviats.push_back (fi - 1);
        }
        return canviats;
    }

    namespace
    {
        void aplicaA (Graella& G, const CanviBateria& c)
        {
            auto valid = [] (int carril, int cas) { return carril >= 0 && carril < numCarrils && cas >= 0 && cas < 16; };
            switch (c.tipus)
            {
                case CanviBateria::Tipus::Esborra:
                    for (auto& x : c.cops) if (valid (x[0], x[1])) G[(size_t) x[0]][(size_t) x[1]] = 0;
                    break;
                case CanviBateria::Tipus::Afegeix:
                    for (auto& x : c.cops)
                        if (valid (x[0], x[1]) && G[(size_t) x[0]][(size_t) x[1]] == 0) G[(size_t) x[0]][(size_t) x[1]] = (uint8_t) std::clamp (x[2], 1, 127);
                    break;
                case CanviBateria::Tipus::Mou:
                {
                    // tots alhora: primer es treuen d'on són, després es posen on van
                    std::vector<std::pair<std::array<int, 2>, uint8_t>> posar;
                    for (auto& x : c.cops)
                    {
                        if (! valid (x[0], x[1]) || ! valid (x[2], x[3])) continue;
                        auto& v = G[(size_t) x[0]][(size_t) x[1]];
                        if (v == 0) continue;   // en aquest compàs no hi és
                        posar.push_back ({ { x[2], x[3] }, v });
                        v = 0;
                    }
                    for (auto& [on, v] : posar) { auto& d = G[(size_t) on[0]][(size_t) on[1]]; d = std::max (d, v); }
                    break;
                }
            }
        }
    }

    std::vector<int> aplicaCanvis (std::vector<Graella>& g, int ini, int fi, const PatroBateria& patro, const std::vector<CanviBateria>& canvis,
                                   bool ambRedoble, int periode)
    {
        std::vector<int> canviats;
        ini = std::max (0, ini);
        fi = std::min ((int) g.size(), fi);
        if (fi <= ini || patro.compassos.empty() || canvis.empty()) return canviats;
        const int len = fi - ini;
        const int n = periode > 0 ? periode : (int) patro.compassos.size();
        const int quadreRedoble = (int) patro.compassos.size();
        const bool redoble = patro.teRedoble && len >= 3;
        for (int k = ini; k < fi; ++k)
        {
            const bool esRedoble = redoble && k == fi - 1;
            if (esRedoble && ! ambRedoble) continue;
            const int q = esRedoble ? quadreRedoble : (k - ini) % n;
            auto& G = g[(size_t) k];
            const auto vell = G;
            for (auto& c : canvis) if (c.quadre == q) aplicaA (G, c);
            if (G != vell) canviats.push_back (k);
        }
        return canviats;
    }

    void aplicaCanvis (PatroBateria& p, const std::vector<CanviBateria>& canvis)
    {
        for (auto& c : canvis)
        {
            if (c.quadre < (int) p.compassos.size()) aplicaA (p.compassos[(size_t) c.quadre], c);
            else if (p.teRedoble && c.quadre == (int) p.compassos.size()) aplicaA (p.redoble, c);
        }
    }
}
