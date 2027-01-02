#include "mibase/AprenRitme.h"
#include "mibase/Edicio.h"
#include "mibase/FFT.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <set>

namespace mibase::guitarra
{
    namespace
    {
        struct CopSentit { double t = 0.0, db = -120.0, forca = 0.0; };

        double quantil (std::vector<double> v, double q)
        {
            if (v.empty()) return 0.0;
            const auto i = (size_t) (q * (double) (v.size() - 1));
            std::nth_element (v.begin(), v.begin() + (long) i, v.end());
            return v[i];
        }

        /** Els cops d'un tros de so: on l'espectre creix de cop (també amb distorsió, quan el volum gairebé no es mou). */
        std::vector<CopSentit> escoltaCops (const std::vector<float>& x, double fs, std::vector<double>& nivell, double& salt,
                                            const std::function<bool (double)>& progres)
        {
            const int N = fs > 50000.0 ? 2048 : fs < 30000.0 ? 512 : 1024;
            const int hop = std::max (32, (int) std::lround (fs * 0.005));
            salt = hop / fs;
            const long long n = ((long long) x.size() - N) / hop + 1;
            nivell.clear();
            std::vector<CopSentit> r;
            if (n < 20) return r;
            const int b0 = std::max (1, (int) (80.0 * N / fs)), b1 = std::min (N / 2 - 1, (int) (9000.0 * N / fs));
            const fft::FFT f (N);
            std::vector<fft::C> z ((size_t) N);
            std::vector<float> w ((size_t) N);
            for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
            float pic = 1.0e-6f;
            for (float v : x) pic = std::max (pic, std::abs (v));
            const float gan = 400.0f / (pic * (float) N);
            std::vector<std::vector<float>> esp (3, std::vector<float> ((size_t) (b1 - b0 + 1), 0.0f));
            std::vector<double> flux ((size_t) n, 0.0), puja ((size_t) n, 0.0);   // puja (1.148): l'energia nova per sobre d'1 kHz
            const int bAgut = (int) (1000.0 * N / fs);
            std::array<double, 3> aguts {};
            nivell.resize ((size_t) n);
            for (long long k = 0; k < n; ++k)
            {
                if (k % 400 == 0 && progres && ! progres ((double) k / (double) n)) return {};
                const float* s = x.data() + k * hop;
                double e = 0.0;
                for (int i = 0; i < N; ++i) { z[(size_t) i] = { s[i] * w[(size_t) i], 0.0f }; e += (double) s[i] * s[i]; }
                nivell[(size_t) k] = 10.0 * std::log10 (e / N + 1.0e-12);
                f.fa (z.data(), false);
                auto& ara = esp[(size_t) (k % 3)];
                const auto& abans = esp[(size_t) ((k + 1) % 3)];   // dues trames enrere
                double fl = 0.0, agut = 0.0;
                for (int b = b0; b <= b1; ++b)
                {
                    const float sense = std::hypot (z[(size_t) b].r, z[(size_t) b].i);
                    if (b >= bAgut) agut += (double) sense * sense;
                    const float m = std::log1p (gan * sense);
                    ara[(size_t) (b - b0)] = m;
                    if (k >= 2) fl += std::max (0.0f, m - abans[(size_t) (b - b0)]);
                }
                flux[(size_t) k] = fl / (b1 - b0 + 1);
                if (k >= 2) puja[(size_t) k] = std::max (0.0, agut - aguts[(size_t) ((k + 1) % 3)]);
                aguts[(size_t) (k % 3)] = agut;
            }
            const double terra = 10.0 * std::log10 ((double) pic * pic + 1.0e-12) - 45.0;
            // pics: el màxim de ±35 ms, per sobre del que hi ha al voltant
            const long long prop = std::llround (0.035 / salt), voltant = std::llround (0.15 / salt);
            std::vector<std::pair<long long, double>> pics;
            for (long long k = 1; k + 1 < n; ++k)
            {
                bool mx = flux[(size_t) k] > 0.0;
                for (long long j = std::max (0LL, k - prop); mx && j <= std::min (n - 1, k + prop); ++j)
                    if (flux[(size_t) j] > flux[(size_t) k] || (flux[(size_t) j] == flux[(size_t) k] && j < k)) mx = false;
                if (! mx) continue;
                const long long a = std::max (0LL, k - voltant), b = std::min (n, k + voltant + 1);
                const double base = quantil ({ flux.begin() + a, flux.begin() + b }, 0.5);
                pics.push_back ({ k, flux[(size_t) k] - base });
            }
            std::vector<double> alts;
            for (auto& q : pics) alts.push_back (q.second);
            const double fort = quantil (alts, 0.95);
            for (auto& [k, h] : pics)
            {
                if (h < 0.18 * fort) continue;
                double db = -120.0;
                for (long long j = k; j < std::min (n, k + std::llround (0.07 / salt)); ++j) db = std::max (db, nivell[(size_t) j]);
                if (db < terra) continue;
                r.push_back ({ ((double) k * hop + 0.5 * N) / fs, db, puja[(size_t) k] });
            }
            return r;
        }

        struct Compas
        {
            uint32_t cops = 0;
            std::array<double, 16> db {};
            std::array<bool, 16> callat {};
            std::array<std::vector<int>, 16> notes;   // 1.141: les que comencen a sonar a cada cop
            std::array<int, 16> quantes {};           // 1.141: comptant també les fluixes (per distingir-ho d'un rasgueig)
            std::array<Pas, 16> dits;                 // 1.141: amb quin dit (només als arpegis)
            bool arpegi = false;
        };

        // ---- 1.141: arpegis ----

        /** Les notes que comencen a sonar en un cop: el que hi ha de nou a l'espectre respecte de just abans (les cordes que ja
            sonaven no compten). «abans» i «despres»: segons fins al cop anterior i fins al següent. */
        std::vector<int> notesNoves (const std::vector<float>& x, double fs, double t, double abans, double despres, int& quantes)
        {
            constexpr int N = 16384;
            static const fft::FFT f (N);
            const double llarg = std::clamp (std::min (abans, despres) - 0.015, 0.06, 0.2);
            const int L = std::min (N, (int) (llarg * fs));
            auto espectre = [&] (double ini)
            {
                std::vector<fft::C> z ((size_t) N);
                const long long i0 = std::llround (ini * fs);
                for (int i = 0; i < L; ++i)
                {
                    const long long j = i0 + i;
                    if (j >= 0 && j < (long long) x.size()) z[(size_t) i] = { x[(size_t) j] * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) L)), 0.0f };
                }
                f.fa (z.data(), false);
                std::vector<float> m ((size_t) N / 2);
                for (size_t b = 0; b < m.size(); ++b) m[b] = std::hypot (z[b].r, z[b].i);
                return m;
            };
            auto d = espectre (t + 0.008);
            const auto v = espectre (t - 0.012 - llarg);
            const auto sencer = d;   // la fonamental pot coincidir amb un harmònic d'una corda que ja sonava
            for (size_t b = 0; b < d.size(); ++b) d[b] = std::max (0.0f, d[b] - v[b]);
            auto pic = [&] (const std::vector<float>& d, double hz, double cents)
            {
                const double k = std::pow (2.0, cents / 1200.0);
                const auto a = (size_t) std::max (1.0, std::floor (hz / k * N / fs)), b = std::min (d.size() - 1, (size_t) std::ceil (hz * k * N / fs));
                float m = 0.0f;
                for (size_t i = a; i <= b; ++i) m = std::max (m, d[i]);
                return (double) m;
            };
            std::vector<int> r;
            double primera = 0.0;
            for (int volta = 0; volta < 6; ++volta)
            {
                int millor = -1;
                double punts = 0.0;
                for (int n = 38; n <= 86; ++n)
                {
                    const double hz = 440.0 * std::pow (2.0, (n - 69) / 12.0);
                    double p = 0.0, fort = 0.0;
                    const double un = pic (d, hz, 30.0), base = pic (sencer, hz, 30.0);
                    for (int h = 1; h <= 8 && hz * h < 5000.0; ++h)
                    {
                        const double a = h == 1 ? un : pic (d, hz * h, 30.0);
                        p += a * (hz + 27.0) / (hz * h + 320.0);
                        if (h <= 3) fort = std::max (fort, a);
                    }
                    if (base < 0.15 * fort) continue;   // sense fonamental: és l'octava de sota d'una altra
                    if (p > punts) { punts = p; millor = n; }
                }
                if (millor < 0 || (volta > 0 && punts < 0.2 * primera)) break;
                if (volta == 0) primera = punts;
                quantes = volta + 1;
                if (volta == 0 || (punts >= 0.45 * primera && (int) r.size() == volta)) r.push_back (millor);
                // fora la nota i els seus harmònics (amb l'ample de la finestra)
                const double hz = 440.0 * std::pow (2.0, (millor - 69) / 12.0);
                for (int h = 1; h <= 20 && hz * h < 0.45 * fs; ++h)
                {
                    const double ample = std::max (2.2 / llarg, hz * h * 0.02);
                    const auto a = (size_t) std::max (0.0, (hz * h - ample) * N / fs), b = std::min (d.size() - 1, (size_t) ((hz * h + ample) * N / fs));
                    for (size_t i = a; i <= b; ++i) d[i] *= 0.05f;
                }
            }
            std::sort (r.begin(), r.end());
            return r;
        }

        /** Totes les posicions que es fan servir per saber de quina corda ve cada nota. */
        struct PosicioProva { std::vector<int> notes; double prior = 0.0; };
        const std::vector<PosicioProva>& posicionsProva()
        {
            static const auto v = []
            {
                std::vector<PosicioProva> r;
                static const char* const arrels[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                static const std::pair<const char*, double> tipus[] = { { "", 0.3 }, { "m", 0.3 }, { "7", 0.15 }, { "m7", 0.15 }, { "maj7", 0.15 },
                                                                        { "sus4", 0.1 }, { "sus2", 0.1 }, { "add9", 0.1 } };
                for (auto* a : arrels)
                    for (auto& [t, pes] : tipus)
                    {
                        const auto ac = harmonia::llegeixAcord (std::string (a) + t);
                        const auto sempre = notes (ac, Forma::Oberts);
                        if (sempre.size() >= 4) r.push_back ({ sempre, pes + 0.4 });
                        for (auto& q : posicionsCaged (ac))
                            if (const auto n = q.pos.notes(); n.size() >= 4 && n != sempre) r.push_back ({ n, pes });
                    }
                return r;
            }();
            return v;
        }

        /** Quin dit toca les cordes que sonen alhora en un cop. */
        Pas ditDe (const std::vector<int>& tocades, const std::vector<int>& pos)
        {
            const int n = (int) pos.size();
            uint32_t cordes = 0;
            for (int t : tocades)
            {
                int c = 0;
                for (int s = 1; s < n; ++s) if (std::abs (pos[(size_t) s] - t) < std::abs (pos[(size_t) c] - t)) c = s;
                cordes |= 1u << c;
            }
            Pas p;
            p.cop = Cop::Avall;
            const int quantes = std::popcount (cordes);
            if (quantes >= 4) return p;   // un rasgueig enmig de l'arpegi
            if (quantes >= 2) { p.dit = (cordes & 1u) ? Dit::PolzeAcord : Dit::Pluck; return p; }
            const int c = std::countr_zero (cordes), dalt = n - 1 - c;
            p.dit = c == 0 ? Dit::P : dalt == 0 ? Dit::A : dalt == 1 ? Dit::M : dalt == 2 ? Dit::I : Dit::P2;
            return p;
        }

        /** Una lectura possible d'un tros de compàs: els dits i quantes notes explica l'acord. */
        struct Lectura { std::array<Pas, 16> dits; double punts = 0.0; int explica = 0; };

        /** Les lectures d'un tros de compàs, de la millor a la pitjor (només les que hi queden a prop). */
        std::vector<Lectura> lectures (const Compas& q, int de, int fins)
        {
            std::vector<int> totes;
            for (int i = de; i < fins; ++i) if (q.cops >> i & 1u) totes.insert (totes.end(), q.notes[(size_t) i].begin(), q.notes[(size_t) i].end());
            std::vector<Lectura> r;
            if (totes.empty()) { r.push_back ({ q.dits }); return r; }
            const int greu = *std::min_element (totes.begin(), totes.end());
            const int agut = *std::max_element (totes.begin(), totes.end());
            std::vector<std::pair<double, const PosicioProva*>> v;
            for (auto& p : posicionsProva())
            {
                int k = 0;
                for (int t : totes) k += std::find (p.notes.begin(), p.notes.end(), t) != p.notes.end();
                v.push_back ({ k + p.prior + (p.notes.front() == greu ? 0.8 : 0.0) + (p.notes.back() == agut ? 0.3 : 0.0), &p });
            }
            std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first > b.first; });
            for (auto& [x, p] : v)
            {
                if (x < v.front().first - 1.6 || r.size() >= 24) break;
                Lectura l { q.dits, x, 0 };
                for (int t : totes) l.explica += std::find (p->notes.begin(), p->notes.end(), t) != p->notes.end();
                for (int i = de; i < fins; ++i)
                    if ((q.cops >> i & 1u) && ! q.notes[(size_t) i].empty()) l.dits[(size_t) i] = ditDe (q.notes[(size_t) i], p->notes);
                if (std::none_of (r.begin(), r.end(), [&] (const Lectura& y) { return y.dits == l.dits; })) r.push_back (l);
            }
            return r;
        }

        /** Quants cops fan el mateix dit en dues lectures. */
        int coincideixen (uint32_t ca, const Lectura& a, uint32_t cb, const Lectura& b)
        {
            int n = 0;
            for (int i = 0; i < 16; ++i) n += (ca >> i & cb >> i & 1u) && a.dits[(size_t) i].dit == b.dits[(size_t) i].dit;
            return n;
        }

        /** Mitges diferències entre dos compassos. */
        int diferencia (const Compas& a, const Compas& b)
        {
            int d = 2 * std::popcount (a.cops ^ b.cops);
            if (a.arpegi && b.arpegi)
                for (int i = 0; i < 16; ++i) 
                {
                    // un pessic que a l'altre compàs surt com una sola nota només compta la meitat
                    const auto x = a.dits[(size_t) i].dit, y = b.dits[(size_t) i].dit;
                    auto pessic = [] (Dit q) { return q == Dit::Pluck || q == Dit::PolzeAcord; };
                    if ((a.cops >> i & b.cops >> i & 1u) && x != y) d += pessic (x) || pessic (y) ? 1 : 2;
                }
            return d;
        }

        /** El grup més gran de fragments de «per» compassos que fan (gairebé) el mateix. Torna els inicis. */
        std::vector<int> grupMesGran (const std::map<int, Compas>& cs, int per, int parell)
        {
            std::vector<int> inicis;
            for (auto& [k, c] : cs)
            {
                if (per == 2 && (((k % 2) + 2) % 2 != parell || ! cs.contains (k + 1))) continue;
                inicis.push_back (k);
            }
            std::vector<int> millor;
            int millorDif = 1 << 20;
            for (int s : inicis)
            {
                std::vector<int> g;
                int dif = 0;
                for (int k : inicis)
                {
                    int d = 0, cops = 0;
                    for (int q = 0; q < per; ++q)
                    {
                        d += diferencia (cs.at (s + q), cs.at (k + q));
                        cops += std::popcount (cs.at (s + q).cops);
                    }
                    if (d <= (cs.at (s).arpegi ? std::max (2, cops / 2) : 2 * std::max (1, cops / 5))) { g.push_back (k); dif += d; }
                }
                if (g.size() > millor.size() || (g.size() == millor.size() && dif < millorDif)) { millor = g; millorDif = dif; }
            }
            return millor;
        }
    }

    GraellaRitme graellaDeCompassos (std::vector<double> inicis, int num, int den)
    {
        GraellaRitme g;
        g.num = num; g.den = den;
        if (inicis.size() < 2) inicis = { 0.0, 2.0 };
        auto v = std::make_shared<const std::vector<double>> (std::move (inicis));
        g.compasDe = [v] (double t)
        {
            // fora dels compassos que se saben, com el primer o l'últim
            const auto it = std::upper_bound (v->begin(), v->end(), t);
            const size_t k = (size_t) std::clamp<long long> ((it - v->begin()) - 1, 0, (long long) v->size() - 2);
            return (double) k + (t - (*v)[k]) / std::max (1e-6, (*v)[k + 1] - (*v)[k]);
        };
        g.segonsDe = [v] (double c)
        {
            const size_t k = (size_t) std::clamp<long long> ((long long) std::floor (c), 0, (long long) v->size() - 2);
            return (*v)[k] + (c - (double) k) * ((*v)[k + 1] - (*v)[k]);
        };
        return g;
    }

    RitmeApres aprenRitme (const Projecte& p, const Clip& c, const AudioPresa& a, double de, double fins, const std::function<bool (double)>& progres)
    {
        RitmeApres r;
        de = std::max (de, c.iniciVisible());
        fins = std::min (fins, c.fiVisible());
        if (a.fs <= 0.0 || a.longitud <= 0 || fins - de < 0.5) { r.perQue = "El tros és massa curt."; return r; }
        // 0,1 s de més a cada banda (si el clip en té): un cop una mica avançat al primer temps també compta
        const double marge = 0.1;
        const long long i0 = std::clamp ((long long) std::llround ((std::max (de - marge, c.iniciVisible()) - c.pos) * a.fs), 0LL, a.longitud);
        const long long i1 = std::clamp ((long long) std::llround ((std::min (fins + marge, c.fiVisible()) - c.pos) * a.fs), i0, a.longitud);
        std::vector<float> x ((size_t) (i1 - i0), 0.0f);
        for (int ch = 0; ch < a.canals; ++ch)
            for (long long i = i0; i < i1; ++i) x[(size_t) (i - i0)] += a.dades[ch][(size_t) i] / (float) std::max (1, a.canals);
        const auto tr0 = edicio::tramA (p, 0.5 * (de + fins));
        GraellaRitme g;
        g.num = tr0.num; g.den = tr0.den;
        g.compasDe = [&] (double t)
        {
            const auto tr = edicio::tramA (p, t);   // un tros amb un altre compàs no compta
            return tr.num != tr0.num || tr.den != tr0.den ? std::numeric_limits<double>::quiet_NaN() : edicio::compasDeSegons (p, t);
        };
        g.segonsDe = [&] (double k) { return edicio::segonsDeCompas (p, k); };
        return aprenRitme (x, a.fs, c.pos + (double) i0 / a.fs, de, fins, g, progres);
    }

    EscoltaCops escoltaGuitarra (const std::vector<float>& so, double fs, double inici, const std::function<bool (double)>& progres)
    {
        EscoltaCops e;
        if (fs <= 0.0 || so.empty()) return e;
        // una mica de silenci davant, perquè un cop just a l'inici també sigui una pujada
        const long long davant = std::llround (0.1 * fs);
        std::vector<float> x ((size_t) davant, 0.0f);
        x.insert (x.end(), so.begin(), so.end());
        e.t0 = inici - (double) davant / fs;
        const auto cops = escoltaCops (x, fs, e.nivell, e.salt, progres);
        for (size_t k = 0; k < cops.size(); ++k)
        {
            CopEscoltat c;
            const double t = cops[k].t;
            c.t = e.t0 + t;
            c.db = cops[k].db;
            c.forca = cops[k].forca;
            c.notes = notesNoves (x, fs, t, k > 0 ? t - cops[k - 1].t : 1.0, k + 1 < cops.size() ? cops[k + 1].t - t : 1.0, c.quantes);
            e.cops.push_back (std::move (c));
        }
        return e;
    }

    EscoltaCops escoltaCanco (const float* x, size_t n, double fs, const std::function<bool (double)>& progres)
    {
        EscoltaCops e;
        float pic = 0.0f;
        for (size_t i = 0; i < n; ++i) pic = std::max (pic, std::abs (x[i]));
        if (fs <= 0.0 || pic < 1.0e-3f) return e;
        const double durada = (double) n / fs, tros = 12.0, marge = 0.6;
        e.nivell.assign ((size_t) (durada / e.salt) + 1, -120.0);
        for (double a = 0.0; a < durada; a += tros)
        {
            if (progres && ! progres (a / durada)) return {};
            const double ini = std::max (0.0, a - marge), fi = std::min (durada, a + tros + marge);
            const std::vector<float> v (x + (size_t) (ini * fs), x + std::min (n, (size_t) (fi * fs)));
            float p = 0.0f;
            for (float y : v) p = std::max (p, std::abs (y));
            if (p < 0.02f * pic) continue;   // aquí la guitarra calla (només hi ha restes)
            const auto q = escoltaGuitarra (v, fs, ini);
            // un charles o una caixa que ha quedat a la pista de la guitarra es nota molt a l'espectre, però gairebé no hi suma so
            std::vector<double> forces;
            for (auto& c : q.cops) forces.push_back (c.forca);
            const double minima = 0.15 * quantil (forces, 0.6);
            for (auto& c : q.cops)
                if (c.forca >= minima && c.t >= a && c.t < a + tros) { e.cops.push_back (c); e.cops.back().t = (double) (float) c.t; e.cops.back().db = (double) (float) c.db; }
            for (auto i = (size_t) std::ceil (a / e.salt); i < e.nivell.size() && (double) i * e.salt < a + tros; ++i)
                if (const auto j = std::llround (((double) i * e.salt - q.t0) / q.salt); j >= 0 && j < (long long) q.nivell.size())
                    e.nivell[i] = std::round (2.0 * std::max (-120.0, q.nivell[(size_t) j])) / 2.0;
        }
        return e;
    }

    RitmeApres aprenRitme (const std::vector<float>& so, double fs, double inici, double de, double fins, const GraellaRitme& g0, const std::function<bool (double)>& progres)
    {
        RitmeApres r;
        if (fs <= 0.0 || so.empty() || fins - de < 0.5) { r.perQue = "El tros és massa curt."; return r; }
        return aprenRitme (escoltaGuitarra (so, fs, inici, progres), de, fins, g0);
    }

    RitmeApres aprenRitme (const EscoltaCops& e, double de, double fins, const GraellaRitme& g0)
    {
        RitmeApres r;
        auto no = [&] (const char* t) { r.perQue = t; return r; };
        if (fins - de < 0.5) return no ("El tros és massa curt.");
        std::vector<CopEscoltat> cops;
        for (auto& c : e.cops) if (c.t > de - 0.15 && c.t < fins + 0.15) cops.push_back (c);
        const auto& nivell = e.nivell;
        const double salt = e.salt, t0 = e.t0;
        if (cops.size() < 3) return no ("No s'hi senten prou cops.");

        // On cau cada cop, en setzenes des del començament del seu compàs
        const auto& tr0 = g0;
        const int passos = tr0.den > 0 ? tr0.num * 16 / tr0.den : 16;
        if (passos < 4 || passos > 16) return no ("Aquest compàs encara no es pot aprendre.");
        struct Lloc { double u = 0.0; double db = 0.0; size_t cop = 0; };   // u: setzenes des del compàs 0
        std::vector<Lloc> llocs;
        for (size_t kc = 0; kc < cops.size(); ++kc)
        {
            const auto& k = cops[kc];
            const double compas = g0.compasDe (k.t);
            if (! std::isfinite (compas)) continue;
            llocs.push_back ({ compas * passos, k.db, kc });
        }
        if (llocs.size() < 3) return no ("No s'hi senten prou cops.");
        auto fase = [&] (double pas, double& llarg)
        {
            double sx = 0.0, sy = 0.0;
            for (auto& l : llocs) { sx += std::cos (6.283185307 * l.u / pas); sy += std::sin (6.283185307 * l.u / pas); }
            llarg = std::hypot (sx, sy) / (double) llocs.size();
            return std::atan2 (sy, sx) / 6.283185307 * pas;
        };
        double r8 = 0.0, r16 = 0.0;
        const double f8 = fase (2.0, r8), f16 = fase (1.0, r16);
        const bool corxeres = passos % 2 == 0 && r8 >= 0.8;
        r.precisio = corxeres ? r8 : r16;
        if (! corxeres && r16 < 0.45) return no ("Els cops no quadren amb el tempo del projecte. Cal que estigui tocat amb el clic (i de moment, sense tresets).");
        const double retard = corxeres ? f8 : f16;

        std::map<int, Compas> cs;
        for (auto& l : llocs)
        {
            const long long s = corxeres ? 2 * std::llround ((l.u - retard) / 2.0) : std::llround (l.u - retard);
            const int k = (int) std::floor ((double) s / passos), i = (int) (s - (long long) k * passos);
            auto& q = cs[k];
            if (! (q.cops >> i & 1u) || l.db > q.db[(size_t) i])
            {
                q.db[(size_t) i] = l.db;
                q.notes[(size_t) i] = cops[l.cop].notes;
                q.quantes[(size_t) i] = cops[l.cop].quantes;
            }
            q.cops |= 1u << i;
        }
        // només els compassos sencers
        std::erase_if (cs, [&] (const auto& q)
        {
            const double ini = g0.segonsDe (q.first), fi = g0.segonsDe (q.first + 1), m = 0.1 * (fi - ini);
            return ini < de - m || fi > fins + m || std::popcount (q.second.cops) < 2;
        });
        r.compassos = (int) cs.size();
        if (cs.empty()) return no ("Cal com a mínim un compàs sencer amb el ritme (millor quatre o més).");
        // on la guitarra ha callat del tot (22 dB per sota del cop, fins al cop següent)
        for (auto& [k, q] : cs)
        {
            auto db = [&] (double pas)
            {
                const double t = g0.segonsDe (k + (pas + retard) / passos) - t0;
                const auto j = std::llround (t / salt);
                return j >= 0 && j < (long long) nivell.size() ? nivell[(size_t) j] : -120.0;
            };
            double ref = 0.0;
            bool hiHa = false;
            for (int i = 0; i < passos; ++i)
            {
                if (q.cops >> i & 1u) { ref = q.db[(size_t) i]; hiHa = true; }
                else if (hiHa) q.callat[(size_t) i] = db (i + 0.4) < ref - 22.0;
            }
        }

        // 1.141: un arpegi? Gairebé tots els cops són d'una o dues notes, n'hi ha de diferents i lliguen amb un acord
        {
            int solts = 0, tots = 0;
            double notesTotes = 0.0, explicades = 0.0, variades = 0.0;
            auto prova = cs;
            std::map<int, std::vector<Lectura>> possibles;
            for (auto& [k, q] : prova)
            {
                std::set<int> dif;
                for (int i = 0; i < passos; ++i)
                {
                    if (! (q.cops >> i & 1u)) continue;
                    const auto& n = q.notes[(size_t) i];
                    ++tots;
                    solts += ! n.empty() && q.quantes[(size_t) i] <= 2;
                    notesTotes += (double) n.size();
                    dif.insert (n.begin(), n.end());
                }
                variades += dif.size() >= 3;
                q.arpegi = true;
                auto un = lectures (q, 0, passos), a1 = lectures (q, 0, passos / 2), b1 = lectures (q, passos / 2, passos);
                if (a1[0].explica + b1[0].explica >= un[0].explica + 2)   // canvia d'acord a mig compàs
                {
                    un.clear();
                    for (auto& m : a1) for (auto& n : b1)
                    {
                        Lectura l = m;
                        std::copy (n.dits.begin() + passos / 2, n.dits.end(), l.dits.begin() + passos / 2);
                        l.punts += n.punts;
                        l.explica += n.explica;
                        un.push_back (l);
                    }
                    std::stable_sort (un.begin(), un.end(), [] (auto& x1, auto& y1) { return x1.punts > y1.punts; });
                    if (un.size() > 24) un.resize (24);
                }
                explicades += un[0].explica;
                possibles[k] = std::move (un);
            }
            // de les lectures possibles de cada compàs, la que més es repeteix als altres
            auto tria = [&] (int k, const Lectura& ref, uint32_t cops) -> std::pair<double, const Lectura*>
            {
                std::pair<double, const Lectura*> m { -1.0, nullptr };
                for (auto& l : possibles[k])
                    if (const double x2 = l.punts + 0.5 * coincideixen (prova[k].cops, l, cops, ref); x2 > m.first) m = { x2, &l };
                return m;
            };
            const Lectura* model = nullptr;
            uint32_t copsModel = 0;
            double suma = -1.0;
            for (auto& [k, v] : possibles)
                for (auto& l : v)
                {
                    double x2 = 0.0;
                    for (auto& [z, w] : possibles) x2 += tria (z, l, prova[k].cops).first;
                    if (x2 > suma) { suma = x2; model = &l; copsModel = prova[k].cops; }
                }
            for (auto& [k, q] : prova) if (const auto* l = tria (k, *model, copsModel).second) q.dits = l->dits;
            r.solts = tots > 0 ? (double) solts / tots : 0.0;
            r.lliga = notesTotes > 0.0 ? explicades / notesTotes : 0.0;
            r.arpegi = r.solts >= 0.65 && r.lliga >= 0.6 && variades >= 0.6 * (double) cs.size();
            if (r.arpegi) cs = std::move (prova);
        }

        const auto g1 = grupMesGran (cs, 1, 0);
        auto g2 = grupMesGran (cs, 2, 0);
        if (const auto h = grupMesGran (cs, 2, 1); h.size() > g2.size()) g2 = h;
        const double nb = (double) cs.size();
        const bool dos = (g1.size() < 2 && nb <= 3 && ! g2.empty())
                      || (g2.size() >= 2 && 2.0 * (double) g2.size() / nb > (double) g1.size() / nb + 0.25);
        const auto& g = dos ? g2 : g1;
        const int per = dos ? 2 : 1;
        if (nb >= 4 && (g.size() < 2 || per * (double) g.size() / nb < 0.3))
            return no ("Els compassos són massa diferents entre ells. Tria només un tros on es repeteixi el mateix ritme.");
        r.iguals = per * (int) g.size();

        std::vector<bool> cop ((size_t) (per * passos)), callat ((size_t) (per * passos));
        std::vector<double> db ((size_t) (per * passos), -120.0), forces;
        std::vector<Pas> dits ((size_t) (per * passos));
        for (int q = 0; q < per; ++q)
            for (int i = 0; i < passos; ++i)
            {
                std::vector<double> v;
                size_t mut = 0;
                for (int k : g)
                {
                    const auto& m = cs.at (k + q);
                    if (m.cops >> i & 1u) v.push_back (m.db[(size_t) i]);
                    mut += m.callat[(size_t) i];
                }
                const auto j = (size_t) (q * passos + i);
                cop[j] = 2 * v.size() > g.size() || (g.size() == 2 && v.size() == 1 && g[0] == g.front() && (cs.at (g.front() + q).cops >> i & 1u));
                callat[j] = 2 * mut > g.size();
                if (cop[j]) { db[j] = quantil (v, 0.5); forces.push_back (db[j]); }
                if (! r.arpegi || ! cop[j]) continue;
                std::map<Dit, int> vots;   // el dit que surt més vegades en aquest lloc
                for (int k : g) if (const auto& m = cs.at (k + q); m.cops >> i & 1u) ++vots[m.dits[(size_t) i].dit];
                dits[j].dit = std::max_element (vots.begin(), vots.end(), [] (auto& a1, auto& b1) { return a1.second < b1.second; })->first;
            }
        if (forces.size() < 2) return no ("El ritme no surt prou clar.");

        bool ambSetzenes = passos % 2 != 0;
        for (size_t j = 1; j < cop.size(); j += 2) ambSetzenes = ambSetzenes || cop[j];
        const double mig = quantil (forces, 0.5);
        const int pas = ambSetzenes ? 1 : 2;
        std::vector<Pas> v;
        bool sona = false;
        for (size_t j = 0; j < cop.size(); j += (size_t) pas)
        {
            Pas s;
            if (cop[j])
            {
                s.cop = (j / (size_t) pas) % 2 == 0 ? Cop::Avall : Cop::Amunt;
                s.accent = db[j] > mig + 4.0;
                s.suau = db[j] < mig - 6.0;
                if (r.arpegi)   // els baixos ja sonen més forts: només compta el que destaca entre els del seu costat
                {
                    auto baix = [] (Dit d) { return d == Dit::P || d == Dit::P2 || d == Dit::PolzeAcord; };
                    std::vector<double> costat;
                    for (size_t z = 0; z < cop.size(); ++z) if (cop[z] && baix (dits[z].dit) == baix (dits[j].dit)) costat.push_back (db[z]);
                    const double m = quantil (costat, 0.5);
                    s.cop = Cop::Avall;
                    s.dit = dits[j].dit;
                    s.accent = db[j] > m + 5.0;
                    s.suau = db[j] < m - 8.0;
                }
                sona = true;
            }
            else if (sona && callat[j]) { s.cop = Cop::Silenci; sona = false; }
            v.push_back (s);
        }
        r.patro = fesPropi (r.arpegi ? "Arpegi de guitarra" : "Ritme de guitarra", std::to_string (tr0.num) + "/" + std::to_string (tr0.den), ambSetzenes ? 240 : 480, v, Forma::Oberts, {});
        r.patro.id.clear();   // encara no és cap patró desat
        r.bo = true;
        return r;
    }

    std::shared_ptr<bateria::Mostra> sonaCordes (const std::vector<Nota>& notes, double tempo, double fs)
    {
        auto m = std::make_shared<bateria::Mostra>();
        m->fs = fs;
        const double st = 60.0 / std::max (20.0, tempo) / (double) ticksPerNegra;
        double fi = 0.0;
        for (auto& n : notes) fi = std::max (fi, (double) (n.ini + n.dur) * st);
        m->L.assign ((size_t) ((fi + 0.25) * fs), 0.0f);
        unsigned at = 1;
        for (auto& n : notes)
        {
            std::vector<float> l ((size_t) std::max (8.0, fs / (440.0 * std::pow (2.0, (n.to - 69) / 12.0))));
            float abans = 0.0f;
            for (auto& v : l) { at = at * 1664525u + 1013904223u; abans = 0.5f * abans + 0.5f * ((float) (at >> 8 & 0xffff) / 32768.0f - 1.0f); v = abans * 0.0035f * (float) n.vel; }
            const auto i0 = (size_t) ((double) n.ini * st * fs), dur = (size_t) ((double) n.dur * st * fs), cua = (size_t) (0.03 * fs);
            size_t q = 0;
            for (size_t i = 0; i < dur + cua && i0 + i < m->L.size(); ++i, q = (q + 1) % l.size())
            {
                m->L[i0 + i] += l[q] * (i < dur ? 1.0f : 1.0f - (float) (i - dur) / (float) cua);
                l[q] = 0.498f * (l[q] + l[(q + 1) % l.size()]);
            }
        }
        m->R = m->L;
        return m;
    }
}
