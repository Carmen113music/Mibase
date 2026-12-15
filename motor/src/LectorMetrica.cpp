#include "mibase/LectorMetrica.h"

#include <algorithm>
#include <cmath>

namespace mibase::lector
{
    namespace
    {
        void normalitza (std::vector<double>& v)   // a puntuació z (mitjana 0, desviació 1)
        {
            if (v.empty()) return;
            double m = 0.0, s = 0.0;
            for (double x : v) m += x;
            m /= (double) v.size();
            for (double x : v) s += (x - m) * (x - m);
            s = std::sqrt (s / (double) v.size());
            for (auto& x : v) x = s > 1e-9 ? (x - m) / s : 0.0;
        }

        // Com de bé encaixa un compàs de N temps: la mitjana més alta dels «candidats a u» d'una de les N fases
        double encaix (const std::vector<double>& u, int N, int& fase)
        {
            double millor = -1e9;
            fase = 0;
            for (int p = 0; p < N; ++p)
            {
                double s = 0.0;
                int n = 0;
                for (size_t i = (size_t) p; i < u.size(); i += (size_t) N) { s += u[i]; ++n; }
                if (n > 0 && s / n > millor) { millor = s / n; fase = p; }
            }
            return millor;
        }
    }

    Metrica detectaMetrica (const DadesCanco& d)
    {
        Metrica m;
        const auto& e = d.escoltat;
        const auto& T = e.temps;
        const int numT = (int) e.perTemps.size();
        if (numT < 24 || T.size() != e.perTemps.size() + 1) return m;

        // ---- els cops de la bateria, a cada temps (bombo, caixa i charles a cada quart del temps) ----
        bool hiHaBateria = false;
        for (int c : { XBombo, XCaixa, XCharles }) hiHaBateria = hiHaBateria || d.cops[(size_t) c].size() >= 16;
        std::vector<std::array<double, 12>> patro ((size_t) numT, std::array<double, 12> {});
        std::vector<double> bombo ((size_t) numT, 0.0), caixa ((size_t) numT, 0.0);
        int nTern = 0, nBin = 0;
        if (hiHaBateria)
        {
            const int classes[3] = { XBombo, XCaixa, XCharles };
            for (int q = 0; q < 3; ++q)
                for (auto& [t, f] : d.cops[(size_t) classes[q]])
                {
                    if (f < 0.25f) continue;
                    const auto it = std::upper_bound (T.begin(), T.end(), t);
                    if (it == T.begin() || it == T.end()) continue;
                    const int i = (int) (it - T.begin()) - 1;
                    if (i >= numT) continue;
                    const double frac = (t - T[(size_t) i]) / std::max (1e-6, T[(size_t) i + 1] - T[(size_t) i]);
                    // on cau dins del temps: a l'u del temps, a un quart, a la meitat, o a un terç
                    const double distT = std::min (std::abs (frac - 1.0 / 3.0), std::abs (frac - 2.0 / 3.0));
                    const double distB = std::min ({ std::abs (frac - 0.25), std::abs (frac - 0.5), std::abs (frac - 0.75) });
                    if (distT < 0.05 && distB > 0.06) ++nTern;
                    else if (distB < 0.05 && distT > 0.06) ++nBin;
                    const int quart = (int) std::lround (frac * 4.0);
                    if (quart == 4) { if (i + 1 < numT) patro[(size_t) i + 1][(size_t) q * 4] += f; }
                    else patro[(size_t) i][(size_t) (q * 4 + quart)] += f;
                }
            for (int i = 0; i < numT; ++i) { bombo[(size_t) i] = patro[(size_t) i][0]; caixa[(size_t) i] = patro[(size_t) i][4]; }
        }
        m.proporcioTernaria = nTern + nBin > 0 ? (double) nTern / (nTern + nBin) : 0.0;
        m.ternari = nTern + nBin >= 30 && m.proporcioTernaria > 0.6;

        // ---- on sembla que comença el compàs: canvi d'acord, atac del baix, bombo (i no caixa) ----
        std::vector<double> canvi ((size_t) numT, 0.0), atac ((size_t) numT, 0.0), greus ((size_t) numT, 0.0);
        auto norma = [] (const std::array<float, 12>& c)
        {
            std::array<double, 12> r {};
            const double mn = *std::min_element (c.begin(), c.end());
            double n = 0.0;
            for (int k = 0; k < 12; ++k) { r[(size_t) k] = c[(size_t) k] - mn; n += r[(size_t) k] * r[(size_t) k]; }
            n = std::sqrt (n);
            if (n > 0.0) for (auto& x : r) x /= n;
            return r;
        };
        for (int i = 1; i < numT; ++i)
        {
            const auto a = norma (e.perTemps[(size_t) i - 1].croma), b = norma (e.perTemps[(size_t) i].croma);
            double dot = 0.0;
            for (int k = 0; k < 12; ++k) dot += a[(size_t) k] * b[(size_t) k];
            canvi[(size_t) i] = 1.0 - dot;
            atac[(size_t) i] = e.perTemps[(size_t) i].atacBaix;
            greus[(size_t) i] = std::log (e.perTemps[(size_t) i].eb + 1e-9) - 0.5 * (std::log (e.perTemps[(size_t) i - 1].eb + 1e-9)
                                + std::log (e.perTemps[(size_t) std::min (numT - 1, i + 1)].eb + 1e-9));
        }
        normalitza (canvi); normalitza (atac); normalitza (greus);
        if (hiHaBateria) { normalitza (bombo); normalitza (caixa); }
        std::vector<double> u ((size_t) numT, 0.0);
        for (int i = 1; i < numT; ++i)
            u[(size_t) i] = canvi[(size_t) i] + 0.5 * atac[(size_t) i] + 0.3 * greus[(size_t) i]
                          + (hiHaBateria ? 0.8 * bombo[(size_t) i] - 0.4 * caixa[(size_t) i] : 0.0);
        u[0] = 0.0;
        int f2 = 0, f3 = 0, f4 = 0;
        const double c2 = encaix (u, 2, f2), c3 = encaix (u, 3, f3), c4 = encaix (u, 4, f4);
        m.fase2 = f2; m.fase3 = f3;

        // ---- el patró de la bateria es repeteix cada 3 temps o cada 4? ----
        auto repeticio = [&] (int L)
        {
            double s = 0.0;
            int n = 0;
            for (int i = 0; i + L < numT; ++i)
            {
                const auto& a = patro[(size_t) i];
                const auto& b = patro[(size_t) i + (size_t) L];
                double ab = 0.0, aa = 0.0, bb = 0.0;
                for (int k = 0; k < 12; ++k) { ab += a[(size_t) k] * b[(size_t) k]; aa += a[(size_t) k] * a[(size_t) k]; bb += b[(size_t) k] * b[(size_t) k]; }
                if (aa > 0.0 && bb > 0.0) { s += ab / std::sqrt (aa * bb); ++n; }
            }
            return n > 0 ? s / n : 0.0;
        };
        const double r3 = hiHaBateria ? repeticio (3) : 0.0, r4 = hiHaBateria ? repeticio (4) : 0.0;
        m.punts2 = c2;
        m.punts3 = c3 + 1.5 * r3;
        m.punts4 = c4 + 1.5 * r4;

        // ---- la decisió (en cas de dubte, 4/4, que és com ho feia el Lector fins ara) ----
        const double dif = m.punts3 - m.punts4;
        if (dif > 0.2 && c3 > 0.15)
        {
            m.nom = "3/4";
            m.fase = f3;
            m.seguretat = (float) std::clamp (dif / 0.8, 0.0, 1.0);
        }
        else if (m.ternari && e.bpm > 0.0 && e.bpm < 90.0 && c2 >= 0.85 * c4)
        {
            // temps lents dividits en 3 i els acords canvien cada 2 temps: 6/8 (el temps és la negra amb punt)
            m.nom = "6/8";
            m.fase = f2;
            m.seguretat = (float) std::clamp (0.3 + (m.proporcioTernaria - 0.6) * 1.5, 0.0, 1.0);
        }
        else
        {
            m.nom = m.ternari ? "12/8" : "4/4";
            m.fase = -1;
            m.seguretat = (float) std::clamp (-dif / 0.8, 0.0, 1.0);
        }
        return m;
    }

    Metrica posaMetrica (DadesCanco& d, const std::string& forcat)
    {
        auto m = detectaMetrica (d);
        if (! forcat.empty() && forcat != m.nom) { m.nom = forcat; m.seguretat = 1.0f; }
        const int N = tempsDelCompas (m.nom, m.ternari, d.escoltat.bpm);
        m.fase = N == 3 ? m.fase3 : N == 2 ? m.fase2 : -1;
        posaCompas (d.escoltat, m.nom, m.ternari, m.seguretat, m.fase);
        return m;
    }
}
