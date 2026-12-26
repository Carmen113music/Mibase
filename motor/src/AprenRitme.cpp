#include "mibase/AprenRitme.h"
#include "mibase/Edicio.h"
#include "mibase/FFT.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <map>

namespace mibase::guitarra
{
    namespace
    {
        struct CopSentit { double t = 0.0, db = -120.0; };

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
            const int N = fs > 50000.0 ? 2048 : 1024;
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
            std::vector<double> flux ((size_t) n, 0.0);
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
                double fl = 0.0;
                for (int b = b0; b <= b1; ++b)
                {
                    const float m = std::log1p (gan * std::hypot (z[(size_t) b].r, z[(size_t) b].i));
                    ara[(size_t) (b - b0)] = m;
                    if (k >= 2) fl += std::max (0.0f, m - abans[(size_t) (b - b0)]);
                }
                flux[(size_t) k] = fl / (b1 - b0 + 1);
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
                r.push_back ({ ((double) k * hop + 0.5 * N) / fs, db });
            }
            return r;
        }

        struct Compas { uint32_t cops = 0; std::array<double, 16> db {}; std::array<bool, 16> callat {}; };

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
                        d += std::popcount (cs.at (s + q).cops ^ cs.at (k + q).cops);
                        cops += std::popcount (cs.at (s + q).cops);
                    }
                    if (d <= std::max (1, cops / 5)) { g.push_back (k); dif += d; }
                }
                if (g.size() > millor.size() || (g.size() == millor.size() && dif < millorDif)) { millor = g; millorDif = dif; }
            }
            return millor;
        }
    }

    RitmeApres aprenRitme (const Projecte& p, const Clip& c, const AudioPresa& a, double de, double fins, const std::function<bool (double)>& progres)
    {
        RitmeApres r;
        auto no = [&] (const char* t) { r.perQue = t; return r; };
        de = std::max (de, c.iniciVisible());
        fins = std::min (fins, c.fiVisible());
        if (a.fs <= 0.0 || a.longitud <= 0 || fins - de < 0.5) return no ("El tros és massa curt.");

        // 0,1 s de més a cada banda (si el clip en té): un cop una mica avançat al primer temps també compta
        const double marge = 0.1;
        const long long i0 = std::clamp ((long long) std::llround ((std::max (de - marge, c.iniciVisible()) - c.pos) * a.fs), 0LL, a.longitud);
        const long long i1 = std::clamp ((long long) std::llround ((std::min (fins + marge, c.fiVisible()) - c.pos) * a.fs), i0, a.longitud);
        // una mica de silenci davant, perquè un cop just a l'inici també sigui una pujada
        const long long davant = std::llround (0.1 * a.fs);
        std::vector<float> x ((size_t) (davant + i1 - i0), 0.0f);
        for (int ch = 0; ch < a.canals; ++ch)
            for (long long i = i0; i < i1; ++i) x[(size_t) (davant + i - i0)] += a.dades[ch][(size_t) i] / (float) std::max (1, a.canals);
        const double t0 = c.pos + (double) (i0 - davant) / a.fs;
        std::vector<double> nivell;
        double salt = 0.005;
        const auto cops = escoltaCops (x, a.fs, nivell, salt, progres);
        if (cops.size() < 3) return no ("No s'hi senten prou cops.");

        // On cau cada cop, en setzenes des del començament del seu compàs
        const auto tr0 = edicio::tramA (p, 0.5 * (de + fins));
        const int passos = tr0.den > 0 ? tr0.num * 16 / tr0.den : 16;
        if (passos < 4 || passos > 16) return no ("Aquest compàs encara no es pot aprendre.");
        struct Lloc { double u = 0.0; double db = 0.0; };   // u: setzenes des del compàs 0
        std::vector<Lloc> llocs;
        for (auto& k : cops)
        {
            const auto tr = edicio::tramA (p, t0 + k.t);
            if (tr.num != tr0.num || tr.den != tr0.den) continue;
            llocs.push_back ({ edicio::compasDeSegons (p, t0 + k.t) * passos, k.db });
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
            if (! (q.cops >> i & 1u) || l.db > q.db[(size_t) i]) q.db[(size_t) i] = l.db;
            q.cops |= 1u << i;
        }
        // només els compassos sencers
        std::erase_if (cs, [&] (const auto& q)
        {
            const double ini = edicio::segonsDeCompas (p, q.first), fi = edicio::segonsDeCompas (p, q.first + 1), m = 0.1 * (fi - ini);
            return ini < de - m || fi > fins + m || std::popcount (q.second.cops) < 2;
        });
        r.compassos = (int) cs.size();
        if (cs.empty()) return no ("Cal com a mínim un compàs sencer amb el ritme (millor quatre o més).");
        // on la guitarra ha callat del tot (22 dB per sota del cop, fins al cop següent)
        for (auto& [k, q] : cs)
        {
            auto db = [&] (double pas)
            {
                const double t = edicio::segonsDeCompas (p, k + (pas + retard) / passos) - t0;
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
                sona = true;
            }
            else if (sona && callat[j]) { s.cop = Cop::Silenci; sona = false; }
            v.push_back (s);
        }
        r.patro = fesPropi ("Ritme de guitarra", std::to_string (tr0.num) + "/" + std::to_string (tr0.den), ambSetzenes ? 240 : 480, v, Forma::Oberts, {});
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
