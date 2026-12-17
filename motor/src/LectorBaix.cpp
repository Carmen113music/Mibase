#include "mibase/LectorBaix.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace mibase::lector
{
    // ================================================================================================================
    namespace
    {
        size_t primerTemps (const Analisi& a)
        {
            size_t f = 0;
            while (f < a.temps.size() && a.temps[f] < a.iniciCompas - 1e-6) ++f;
            return f;
        }
    }

    double iniciDeCompas (const Analisi& a, int compas)
    {
        if (a.temps.empty()) return 0.0;
        const size_t i = primerTemps (a) + (size_t) std::max (0, compas) * (size_t) std::clamp (a.tempsPerCompas, 2, 4);   // 1.99
        if (i < a.temps.size()) return a.temps[i];
        // més enllà de l'últim temps: s'allarga amb el tempo
        const double t = 60.0 / std::max (1.0, a.bpm);
        return a.temps.back() + (double) (i - (a.temps.size() - 1)) * t;
    }

    std::vector<Tros> trossosASeparar (const Analisi& a, int maxCompassos)
    {
        std::vector<Tros> t;
        const int n = a.numCompassos();
        if (n <= 0) return t;
        if (a.seccions.empty()) { t.push_back ({ 0, n }); return t; }
        std::vector<char> vistes;
        for (auto& s : a.seccions)
        {
            if (std::find (vistes.begin(), vistes.end(), s.lletra) != vistes.end()) continue;
            vistes.push_back (s.lletra);
            const int fi = std::min (s.compasFi, n);
            if (fi <= s.compasIni) continue;
            t.push_back ({ s.compasIni, std::min (fi, s.compasIni + maxCompassos) });
            if (fi - s.compasIni > maxCompassos) t.push_back ({ fi - 1, fi });   // l'últim compàs (el redoble)
        }
        std::sort (t.begin(), t.end(), [] (const Tros& p, const Tros& q) { return p.compasIni < q.compasIni; });
        std::vector<Tros> r;
        for (auto& x : t)
        {
            if (! r.empty() && x.compasIni <= r.back().compasFi) r.back().compasFi = std::max (r.back().compasFi, x.compasFi);
            else r.push_back (x);
        }
        return r;
    }

    std::vector<int> origenDeCompassos (const Analisi& a, const std::vector<Tros>& trossos)
    {
        const int n = a.numCompassos();
        std::vector<int> o ((size_t) std::max (0, n), -1);
        auto separat = [&] (int k) { for (auto& t : trossos) if (k >= t.compasIni && k < t.compasFi) return true; return false; };
        for (int k = 0; k < n; ++k) if (separat (k)) o[(size_t) k] = k;
        for (auto& s : a.seccions)
        {
            // la primera vegada d'aquesta part
            const Seccio* p = nullptr;
            for (auto& x : a.seccions) if (x.lletra == s.lletra) { p = &x; break; }
            if (p == nullptr) continue;
            int cobert = 0;   // quants compassos seguits de la primera vegada estan separats
            while (p->compasIni + cobert < p->compasFi && separat (p->compasIni + cobert)) ++cobert;
            for (int k = s.compasIni; k < std::min (s.compasFi, n); ++k)
            {
                if (o[(size_t) k] >= 0) continue;
                const int off = k - s.compasIni;
                if (k == s.compasFi - 1 && separat (p->compasFi - 1)) o[(size_t) k] = p->compasFi - 1;
                else if (off < cobert) o[(size_t) k] = p->compasIni + off;
                else if (cobert > 0)
                {
                    // més llarga que el tros separat: es repeteix el tros (sense l'últim compàs si n'era el redoble)
                    const int cicle = cobert == p->compasFi - p->compasIni ? std::max (1, cobert - 1) : cobert;
                    o[(size_t) k] = p->compasIni + off % cicle;
                }
            }
        }
        return o;
    }

    // ================================================================================================================
    namespace
    {
        // Baixa a ~2,7 kHz (el baix no passa de 400 Hz): passabaixos senzill i una de cada «d».
        std::vector<float> aBaix (const float* x, size_t n, double fs, double& fsN)
        {
            const int d = std::max (1, (int) std::floor (fs / 2756.0));
            fsN = fs / d;
            const int taps = 8 * d + 1, mig = taps / 2;
            const double tall = 0.45 / d;
            std::vector<float> h ((size_t) taps);
            double s = 0.0;
            for (int i = 0; i < taps; ++i)
            {
                const double k = i - mig;
                const double sinc = k == 0 ? 2.0 * tall : std::sin (2.0 * 3.14159265358979 * tall * k) / (3.14159265358979 * k);
                const double w = 0.54 - 0.46 * std::cos (2.0 * 3.14159265358979 * i / (taps - 1));
                h[(size_t) i] = (float) (sinc * w);
                s += sinc * w;
            }
            for (auto& v : h) v = (float) (v / s);
            std::vector<float> r;
            r.reserve (n / (size_t) d + 1);
            for (size_t i = 0; i < n; i += (size_t) d)
            {
                double acc = 0.0;
                for (int k = 0; k < taps; ++k)
                {
                    const long long j = (long long) i + k - mig;
                    if (j >= 0 && (size_t) j < n) acc += (double) h[(size_t) k] * x[j];
                }
                r.push_back ((float) acc);
            }
            return r;
        }

        // YIN: la freqüència fonamental d'un tros (0 si no n'hi ha una de clara).
        double yin (const float* x, int w, double fs, double fMin, double fMax)
        {
            const int tMin = std::max (2, (int) std::floor (fs / fMax)), tMax = std::min (w / 2, (int) std::ceil (fs / fMin));
            if (tMax <= tMin + 2) return 0.0;
            std::vector<double> d ((size_t) tMax + 2, 0.0);
            for (int tau = 1; tau <= tMax + 1; ++tau)
            {
                double s = 0.0;
                for (int i = 0; i < w - tMax - 1; ++i) { const double e = x[i] - x[i + tau]; s += e * e; }
                d[(size_t) tau] = s;
            }
            // diferència normalitzada amb la mitjana acumulada
            std::vector<double> dn ((size_t) tMax + 2, 1.0);
            double acum = 0.0;
            for (int tau = 1; tau <= tMax + 1; ++tau)
            {
                acum += d[(size_t) tau];
                dn[(size_t) tau] = acum > 0.0 ? d[(size_t) tau] * tau / acum : 1.0;
            }
            int t = -1;
            for (int tau = tMin; tau <= tMax; ++tau)
                if (dn[(size_t) tau] < 0.15)
                {
                    while (tau + 1 <= tMax && dn[(size_t) tau + 1] < dn[(size_t) tau]) ++tau;
                    t = tau;
                    break;
                }
            if (t < 0)
            {
                int mn = tMin;
                for (int tau = tMin; tau <= tMax; ++tau) if (dn[(size_t) tau] < dn[(size_t) mn]) mn = tau;
                if (dn[(size_t) mn] > 0.35) return 0.0;
                t = mn;
            }
            // paràbola
            double tf = t;
            if (t > 1 && t < tMax)
            {
                const double y0 = dn[(size_t) t - 1], y1 = dn[(size_t) t], y2 = dn[(size_t) t + 1];
                const double den = y0 - 2.0 * y1 + y2;
                if (std::abs (den) > 1e-12) tf = t + std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5);
            }
            return fs / tf;
        }
    }

    std::vector<CompasBaix> transcriuBaix (const float* x, size_t n, double fs, const Analisi& a)
    {
        std::vector<CompasBaix> r;
        if (x == nullptr || n == 0 || ! a.correcte || a.temps.size() < 8) return r;
        double fsN = fs;
        const auto y = aBaix (x, n, fs, fsN);
        const int w = std::max (64, (int) std::lround (0.075 * fsN));   // ~75 ms: tres períodes d'un Mi greu
        const int hop = std::max (1, (int) std::lround (0.005 * fsN));
        const int numT = (int) (y.size() / (size_t) hop) + 1;
        // nivell (dB) cada 5 ms
        std::vector<float> niv ((size_t) numT);
        float mx = -200.0f;
        for (int f = 0; f < numT; ++f)
        {
            double s = 0.0;
            const int i0 = f * hop, i1 = std::min ((int) y.size(), i0 + (int) (0.02 * fsN));
            for (int i = i0; i < i1; ++i) s += (double) y[(size_t) i] * y[(size_t) i];
            niv[(size_t) f] = (float) (10.0 * std::log10 (s / std::max (1, i1 - i0) + 1e-14));
            mx = std::max (mx, niv[(size_t) f]);
        }
        const float silenci = mx - 30.0f;
        auto nivA = [&] (double t) { const int f = (int) std::lround (t * fsN / hop); return f >= 0 && f < numT ? niv[(size_t) f] : -200.0f; };

        const size_t fase = primerTemps (a);
        const int numC = a.numCompassos();
        r.assign ((size_t) numC, CompasBaix {});
        int anterior = -1;
        for (int c = 0; c < numC; ++c)
            for (int tb = 0; tb < a.tempsPerCompas; ++tb)   // 1.99
            {
                const size_t ib = fase + (size_t) (c * a.tempsPerCompas + tb);
                if (ib + 1 >= a.temps.size()) break;
                const double t0 = a.temps[ib], t1 = a.temps[ib + 1], pas = (t1 - t0) / 4.0;
                for (int s = 0; s < 4; ++s)
                {
                    const double t = t0 + pas * s;
                    auto& cb = r[(size_t) c];
                    const int k = tb * 4 + s;
                    // la nota: una mica després del cop (l'atac no té to clar)
                    const double tn = t + std::min (0.02, pas * 0.3);
                    const long long i0 = (long long) std::lround (tn * fsN);
                    int nota = -1;
                    if (nivA (tn + 0.01) > silenci && i0 >= 0 && (size_t) (i0 + w) < y.size())
                    {
                        const double f0 = yin (&y[(size_t) i0], w, fsN, 35.0, 400.0);
                        if (f0 > 0.0)
                        {
                            const int m = (int) std::lround (69.0 + 12.0 * std::log2 (f0 / 440.0) - a.afinacio);   // 1.64: amb l'afinació de la cançó
                            if (m >= 23 && m <= 67) nota = m;
                        }
                    }
                    cb.nota[(size_t) k] = (int8_t) nota;
                    // atac: el nivell puja (respecte dels 40 ms d'abans) o la nota canvia
                    float abans = 200.0f;
                    for (double d = 0.01; d <= 0.04; d += 0.005) abans = std::min (abans, nivA (t - d));
                    float ara = -200.0f;
                    for (double d = -0.01; d <= 0.025; d += 0.005) ara = std::max (ara, nivA (t + d));
                    const bool puja = ara - abans > 4.0f;
                    cb.atac[(size_t) k] = (uint8_t) (nota >= 0 && (puja || nota != anterior) ? 1 : 0);
                    anterior = nota;
                }
            }
        return r;
    }

    std::vector<NotaBaix> notesBaix (const float* x, size_t n, double fs, const Analisi& a)
    {
        std::vector<NotaBaix> r;
        if (x == nullptr || n == 0 || ! a.correcte || a.temps.size() < 8) return r;
        double fsN = fs;
        const auto y = aBaix (x, n, fs, fsN);
        const int w = std::max (64, (int) std::lround (0.075 * fsN));
        const int hop = std::max (1, (int) std::lround (0.005 * fsN));
        const int numT = (int) (y.size() / (size_t) hop) + 1;
        std::vector<float> niv ((size_t) numT);
        float mx = -200.0f;
        for (int f = 0; f < numT; ++f)
        {
            double s = 0.0;
            const int i0 = f * hop, i1 = std::min ((int) y.size(), i0 + (int) (0.02 * fsN));
            for (int i = i0; i < i1; ++i) s += (double) y[(size_t) i] * y[(size_t) i];
            niv[(size_t) f] = (float) (10.0 * std::log10 (s / std::max (1, i1 - i0) + 1e-14));
            mx = std::max (mx, niv[(size_t) f]);
        }
        const float silenci = mx - 30.0f;
        auto nivA = [&] (double t) { const int f = (int) std::lround (t * fsN / hop); return f >= 0 && f < numT ? niv[(size_t) f] : -200.0f; };
        auto notaA = [&] (double tn)
        {
            const long long i0 = (long long) std::lround (tn * fsN);
            if (nivA (tn + 0.01) <= silenci || i0 < 0 || (size_t) (i0 + w) >= y.size()) return -1;
            const double f0 = yin (&y[(size_t) i0], w, fsN, 35.0, 400.0);
            if (f0 <= 0.0) return -1;
            const int m = (int) std::lround (69.0 + 12.0 * std::log2 (f0 / 440.0) - a.afinacio);
            return m >= 23 && m <= 67 ? m : -1;
        };
        auto puja = [&] (double t)
        {
            float abans = 200.0f;
            for (double d = 0.01; d <= 0.04; d += 0.005) abans = std::min (abans, nivA (t - d));
            float ara = -200.0f;
            for (double d = -0.01; d <= 0.025; d += 0.005) ara = std::max (ara, nivA (t + d));
            return ara - abans > 4.0f;
        };
        // cada temps, en 12 trossos (setzenes = cada 3, tresets de corxera = cada 4). Primer, la nota i si el so puja
        constexpr int parts = 12;
        std::vector<double> tt;
        std::vector<int> nt;
        std::vector<uint8_t> pj;
        for (size_t i = 0; i + 1 < a.temps.size(); ++i)
        {
            const double t0 = a.temps[i], t1 = a.temps[i + 1], pas = (t1 - t0) / parts;
            for (int s = 0; s < parts; ++s)
            {
                const double t = t0 + pas * s;
                tt.push_back (t);
                nt.push_back (notaA (t + std::min (0.02, (t1 - t0) / 4.0 * 0.3)));
                pj.push_back (puja (t) ? 1 : 0);
            }
        }
        // la finestra de la nota mira endavant: si la nota canvia just abans d'un cop, el canvi és al cop
        for (size_t k = 1; k < nt.size(); ++k)
            if (nt[k] != nt[k - 1] && ! pj[k])
                for (size_t q = k + 1; q < nt.size() && q <= k + 2 && tt[q] - tt[k] <= 0.09; ++q)
                    if (pj[q]) { nt[k] = nt[k - 1]; break; }
        NotaBaix ara;
        bool sona = false;
        int anterior = -1;
        double darrerAtac = -1.0;
        for (size_t k = 0; k < nt.size(); ++k)
        {
            const double t = tt[k];
            const int nota = nt[k];
            const bool atac = nota >= 0 && (pj[k] || nota != anterior) && t - darrerAtac > 0.06;
            if (sona && (nota < 0 || atac || nota != ara.midi))
            {
                ara.fi = t;
                if (ara.fi - ara.ini >= 0.05) r.push_back (ara);
                sona = false;
            }
            if (! sona && nota >= 0 && (atac || nota != anterior))
            {
                ara = NotaBaix { t, t, nota };
                sona = true;
                darrerAtac = t;
            }
            anterior = nota;
        }
        if (sona) { ara.fi = a.temps.back(); if (ara.fi - ara.ini >= 0.05) r.push_back (ara); }
        return r;
    }

    std::vector<int> baixPerMig (const std::vector<CompasBaix>& b, int tempsPerCompas)
    {
        std::vector<int> r (b.size() * 2, -1);
        const int N = std::clamp (tempsPerCompas, 2, 4), mig = (N + 1) / 2 * 4;   // 1.99: on comença la segona meitat
        for (size_t c = 0; c < b.size(); ++c)
            for (int m = 0; m < 2; ++m)
            {
                std::map<int, int> compte;
                int sabuts = 0;
                for (int k = m ? mig : 0; k < (m ? N * 4 : mig); ++k)
                    if (b[c].nota[(size_t) k] >= 0) { ++compte[b[c].nota[(size_t) k] % 12]; ++sabuts; }
                int millor = -1, quants = 0;
                for (auto& [pc, q] : compte) if (q > quants) { quants = q; millor = pc; }
                if (sabuts >= 3 || (sabuts >= 2 && N < 4)) r[c * 2 + (size_t) m] = millor;   // almenys 3 de les 8 setzenes amb nota (de 4 si el mig és d'un temps)
            }
        return r;
    }

    std::vector<int> arrelPerMig (const Analisi& a)
    {
        std::vector<int> r ((size_t) a.numCompassos() * 2, -1);
        for (auto& ac : a.acords)
            for (double c = ac.compas; c < ac.compas + ac.durada - 1e-6; c += 0.5)
            {
                const size_t m = (size_t) std::lround (c * 2.0);
                if (m < r.size()) r[m] = ac.arrel;
            }
        return r;
    }

    std::string patroBaix (const std::vector<CompasBaix>& b, const Analisi& a, int ini, int fi)
    {
        return patroBaix (b, arrelPerMig (a), ini, fi);
    }

    std::string patroBaix (const std::vector<CompasBaix>& b, const std::vector<int>& arrels, int ini, int fi, int temps, int perTemps)
    {
        ini = std::max (0, ini);
        fi = std::min ((int) b.size(), fi);
        if (fi <= ini) return {};
        // 1.108: les fitxes de corxera de cada compàs: de setzenes, una de cada dues; de tresets, totes
        temps = std::clamp (temps, 2, 4);
        const int S = temps * perTemps, pas = perTemps == 4 ? 2 : 1, E = S / pas, mig = (temps + 1) / 2 * perTemps / pas;
        // Cada compàs en fitxes de corxera respecte de l'acord
        auto fitxes = [&] (int c)
        {
            std::vector<std::string> f ((size_t) E);
            int greu = 200;
            for (int k = 0; k < S; ++k) if (b[(size_t) c].nota[(size_t) k] >= 0) greu = std::min (greu, (int) b[(size_t) c].nota[(size_t) k]);
            for (int e = 0; e < E; ++e)
            {
                const int k = e * pas;
                const int nota = b[(size_t) c].nota[(size_t) k];
                const int arrel = (size_t) (c * 2 + (e >= mig ? 1 : 0)) < arrels.size() ? arrels[(size_t) (c * 2 + (e >= mig ? 1 : 0))] : -1;
                if (nota < 0) { f[(size_t) e] = "."; continue; }
                // 1.44: al principi del compàs, la nota que ve d'abans es diu entre parèntesis («(R)»), no queda amagada
                if (! b[(size_t) c].atac[(size_t) k] && e > 0) { f[(size_t) e] = "-"; continue; }
                if (arrel < 0) { f[(size_t) e] = "?"; continue; }
                static const char* nom[12] = { "R", "b2", "2", "b3", "3", "4", "b5", "5", "b6", "6", "b7", "7" };
                const int rel = ((nota - arrel) % 12 + 12) % 12;
                const std::string t = (rel == 0 && nota - greu >= 12) ? "8" : nom[rel];
                f[(size_t) e] = b[(size_t) c].atac[(size_t) k] ? t : "(" + t + ")";
            }
            return f;
        };
        std::vector<std::vector<std::string>> tots;
        int ambNotes = 0;
        for (int c = ini; c < fi; ++c)
        {
            tots.push_back (fitxes (c));
            for (auto& x : tots.back()) if (x != ".") { ++ambNotes; break; }
        }
        if (ambNotes == 0) return {};
        const int len = (int) tots.size();
        const int cos = len >= 3 ? len - 1 : len;
        auto patro = [&] (int periode)
        {
            std::vector<std::vector<std::string>> p ((size_t) periode, std::vector<std::string> ((size_t) E));
            for (int o = 0; o < periode; ++o)
                for (int e = 0; e < E; ++e)
                {
                    std::map<std::string, int> vots;
                    for (int k = o; k < cos; k += periode) ++vots[tots[(size_t) k][(size_t) e]];
                    std::string millor = ".";
                    int q = -1;
                    for (auto& [t, v] : vots) if (v > q) { q = v; millor = t; }
                    p[(size_t) o][(size_t) e] = millor;
                }
            return p;
        };
        auto acord = [&] (const std::vector<std::vector<std::string>>& p)
        {
            int iguals = 0, total = 0;
            for (int k = 0; k < cos; ++k)
                for (int e = 0; e < E; ++e) { ++total; if (tots[(size_t) k][(size_t) e] == p[(size_t) (k % (int) p.size())][(size_t) e]) ++iguals; }
            return total > 0 ? (double) iguals / total : 1.0;
        };
        auto p = patro (1);
        if (cos >= 4)
        {
            auto p2 = patro (2);
            if (acord (p2) > acord (p) + 0.06 && p2[0] != p2[1]) p = p2;
        }
        std::string s;
        for (size_t k = 0; k < p.size(); ++k)
        {
            if (k > 0) s += " |";
            for (int e = 0; e < E; ++e) s += (s.empty() ? "" : " ") + p[k][(size_t) e];
        }
        return s;
    }
}
