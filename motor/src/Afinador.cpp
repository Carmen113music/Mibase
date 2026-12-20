// 1.113: l'afinador (YIN en dues passades).
#include "mibase/Afinador.h"

#include <algorithm>
#include <cmath>

namespace mibase::afinador
{
    const std::vector<Afinacio>& afinacions()
    {
        static const std::vector<Afinacio> v = {
            { "Estàndard (E A D G B E)", { 40, 45, 50, 55, 59, 64 } },
            { "Drop D (D A D G B E)", { 38, 45, 50, 55, 59, 64 } },
            { "Mig to avall (D# G# C# F# A# D#)", { 39, 44, 49, 54, 58, 63 } },
            { "Re obert (D A D F# A D)", { 38, 45, 50, 54, 57, 62 } },
            { "Baix 4 cordes (E A D G)", { 28, 33, 38, 43 } },
            { "Cromàtic (qualsevol nota)", {} },
        };
        return v;
    }

    std::string nomNota (int midi)
    {
        static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int c = ((midi % 12) + 12) % 12;
        return std::string (n[c]) + std::to_string (midi / 12 - 1);
    }

    double notaDe (double hz, double la) { return hz > 0.0 ? 69.0 + 12.0 * std::log2 (hz / la) : 0.0; }

    Proper mesProper (const Afinacio& a, double nota)
    {
        Proper p;
        if (a.notes.empty())
        {
            p.nota = (int) std::lround (nota);
            p.cents = (nota - p.nota) * 100.0;
            return p;
        }
        double millor = 1e9;
        for (size_t i = 0; i < a.notes.size(); ++i)
        {
            const double d = std::abs (nota - a.notes[i]);
            if (d < millor) { millor = d; p.corda = (int) i; p.nota = a.notes[i]; }
        }
        p.cents = (nota - p.nota) * 100.0;
        return p;
    }

    namespace
    {
        /** YIN: la diferència normalitzada acumulada (d'), de tau = 0 a maxTau, sobre una finestra de w mostres. */
        void yin (const float* x, int w, int maxTau, std::vector<float>& d)
        {
            d.assign ((size_t) maxTau + 1, 1.0f);
            double acum = 0.0;
            for (int t = 1; t <= maxTau; ++t)
            {
                double s = 0.0;
                for (int i = 0; i < w; ++i) { const double e = (double) x[i] - x[i + t]; s += e * e; }
                acum += s;
                d[(size_t) t] = acum > 0.0 ? (float) (s * t / acum) : 1.0f;
            }
        }
        /** La diferència (sense normalitzar) a un sol tau, a la resolució sencera. */
        double difA (const float* x, int w, int t)
        {
            double s = 0.0;
            for (int i = 0; i < w; ++i) { const double e = (double) x[i] - x[i + t]; s += e * e; }
            return s;
        }
    }

    Lectura analitzaBloc (const float* x, int n, double fs, double la)
    {
        Lectura r;
        if (n < 256 || fs <= 0.0) return r;
        double e = 0.0;
        for (int i = 0; i < n; ++i) e += (double) x[i] * x[i];
        r.nivell = (float) std::sqrt (e / n);
        if (r.nivell < 0.003f) return r;   // ~ -50 dBFS: silenci

        // 1) a poca resolució (uns 11 kHz): ràpid i sense confondre octaves
        const int D = std::max (1, (int) std::lround (fs / 11025.0));
        const double fsD = fs / D;
        // abans de reduir, un passa-baix (dos pols a ~1,2 kHz): els harmònics aguts no deixen veure el període
        std::vector<float> y ((size_t) (n / D));
        {
            const float c = 1.0f - (float) std::exp (-2.0 * 3.14159265358979 * 1200.0 / fs);
            float p1 = 0.0f, p2 = 0.0f, s = 0.0f;
            for (int i = 0; i < 64 && i < n; ++i) { p1 += c * (x[i] - p1); p2 += c * (p1 - p2); }   // arrencada
            p1 = p2 = x[0];
            int j = 0;
            size_t k = 0;
            for (int i = 0; i < n && k < y.size(); ++i)
            {
                p1 += c * (x[i] - p1);
                p2 += c * (p1 - p2);
                s += p2;
                if (++j == D) { y[k++] = s / (float) D; s = 0.0f; j = 0; }
            }
        }
        const int minTau = std::max (2, (int) (fsD / 1400.0)), maxTau = std::min ((int) y.size() / 2 - 1, (int) (fsD / 25.0));
        const int w = (int) y.size() - maxTau - 1;
        if (maxTau <= minTau + 2 || w < 64) return r;
        std::vector<float> d;
        yin (y.data(), w, maxTau, d);
        // el primer mínim prou baix: si no n'hi ha cap per sota del llindar, el primer que s'acosta al millor
        // (el millor sovint és el doble del període, una octava avall: no el volem)
        int m = minTau;
        for (int t = minTau; t < maxTau; ++t) if (d[(size_t) t] < d[(size_t) m]) m = t;
        if (d[(size_t) m] > 0.35f) return r;
        const float llindar = std::max (0.15f, d[(size_t) m] + 0.08f);
        int tau = m;
        for (int t = minTau; t < maxTau; ++t)
            if (d[(size_t) t] < llindar)
            {
                while (t + 1 < maxTau && d[(size_t) t + 1] < d[(size_t) t]) ++t;
                tau = t;
                break;
            }
        // si a la meitat (o al terç) del període també hi ha un mínim bo, aquell és el de debò (una octava amunt)
        for (int k : { 3, 2 })
        {
            const int c = (int) std::lround ((double) tau / k);
            if (c - 1 < minTau) continue;
            float mn = 1.0f;
            int on = c;
            for (int t = c - 1; t <= c + 1; ++t) if (d[(size_t) t] < mn) { mn = d[(size_t) t]; on = t; }
            if (mn < std::max (0.2f, d[(size_t) tau] + 0.1f)) { tau = on; break; }
        }
        r.claredat = std::clamp (1.0f - d[(size_t) tau], 0.0f, 1.0f);

        // 2) a la resolució sencera, al voltant de tau·D; el mínim, interpolat amb una paràbola
        const int tC = tau * D, marge = D + 2;
        const int tMax = tC + marge + 1;
        const int wf = std::min (n - tMax - 1, std::max (2 * tC, 1024));
        if (wf < 64) return r;
        int millor = tC;
        double dMillor = 1e300;
        for (int t = std::max (2, tC - marge); t <= tC + marge; ++t)
        {
            const double v = difA (x, wf, t);
            if (v < dMillor) { dMillor = v; millor = t; }
        }
        const double a = difA (x, wf, millor - 1), b = dMillor, c = difA (x, wf, millor + 1);
        const double den = a - 2.0 * b + c;
        const double per = millor + (den > 1e-12 ? 0.5 * (a - c) / den : 0.0);
        r.hz = fs / per;
        r.nota = notaDe (r.hz, la);
        r.to = r.hz >= 24.0 && r.hz <= 1500.0;
        return r;
    }

    Afinador::Afinador() { prepara (48000.0); }

    void Afinador::prepara (double f)
    {
        fsAra.store (f > 1000.0 ? f : 48000.0);
        anell.assign ((size_t) midaAnell, 0.0f);
        escrit.store (0);
    }

    void Afinador::alimenta (const float* x, int n) noexcept
    {
        if (x == nullptr || ! actiu.load (std::memory_order_relaxed) || anell.empty()) return;
        unsigned w = escrit.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) anell[(size_t) ((w + (unsigned) i) & (midaAnell - 1))] = x[i];
        escrit.store (w + (unsigned) n, std::memory_order_release);
    }

    Lectura Afinador::analitza()
    {
        const double f = fsAra.load();
        // ~90 ms (el Mi greu del baix necessita uns 2 períodes i mig), com a molt mig anell
        const int n = std::min (midaAnell / 2, std::max (2048, (int) (0.09 * f)));
        finestra.resize ((size_t) n);
        const unsigned w = escrit.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) finestra[(size_t) i] = anell[(size_t) ((w - (unsigned) n + (unsigned) i) & (midaAnell - 1))];
        return analitzaBloc (finestra.data(), n, f, la.load());
    }
}
