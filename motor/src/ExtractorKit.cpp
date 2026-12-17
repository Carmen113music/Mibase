#include "mibase/ExtractorKit.h"

#include <algorithm>
#include <cmath>

namespace mibase::extractor
{
    namespace
    {
        constexpr const char* noms[numPeces] = { "Bombo", "Caixa", "Rimshot", "Palmes", "Hihat tancat", "Hihat obert", "Hihat pedal",
                                                 "Tom 1", "Tom 2", "Tom 3", "Ride", "Crash" };
        constexpr const char* tipus[numPeces] = { "kick", "snare", "rim", "clap", "hihat", "hihat-obert", "hihat-pedal",
                                                  "tom-agut", "tom-mig", "tom-greu", "ride", "crash" };
        // Llargada màxima (fins on es talla si no ve res) i mínima (per sota, el so queda massa curt) de cada peça, en segons.
        constexpr double llargMax[numPeces] = { 0.8, 0.8, 0.5, 0.6, 0.4, 1.0, 0.4, 1.2, 1.2, 1.4, 1.5, 2.5 };
        constexpr double llargMin[numPeces] = { 0.2, 0.2, 0.08, 0.1, 0.06, 0.2, 0.06, 0.35, 0.35, 0.4, 0.5, 0.8 };

        // Separació de les peces
        constexpr double hihatObert = 0.12;   // s fins a −20 dB: més = obert
        constexpr double rideSeguit = 0.6;    // s: un plat amb un altre tan a prop és ride
        constexpr double rideCurt = 0.5;      // s fins a −20 dB: menys = ride
        constexpr double tomsSeparats = 0.15; // octaves entre dos toms diferents (uns 2 semitons)

        struct Atac { int grup; size_t mostra; };

        struct Cop
        {
            int grup = 0, peca = 0, junts = 0;
            size_t on = 0, disponible = 0, seguent = 0;
            float decau = 0.0f, to = 0.0f, pic = 0.0f;
            double vei = 1e9;   // s fins al cop més proper del mateix grup
        };

        /** L'altura d'un tom: autocorrelació del so filtrat (greus), de 15 a 150 ms després de l'atac. 0 si no és clara. */
        float altura (const float* x, size_t n, size_t on, size_t fi, double fs)
        {
            const size_t a = std::min (n, on + (size_t) (0.015 * fs)), b = std::min ({ n, fi, on + (size_t) (0.15 * fs) });
            const size_t lmin = (size_t) (fs / 500.0), lmax = (size_t) (fs / 50.0);
            if (b <= a || b - a < lmax + (size_t) (0.01 * fs)) return 0.0f;
            std::vector<float> y (b - a);
            const float k = (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * 600.0 / fs));
            float z = 0.0f;
            for (size_t i = 0; i < y.size(); ++i) { z += k * (x[a + i] - z); y[i] = z; }
            std::vector<double> rs;
            double millor = 0.0;
            for (size_t l = lmin; l <= lmax && l < y.size() / 2; ++l)
            {
                double s = 0.0, e0 = 0.0, e1 = 0.0;
                for (size_t i = 0; i + l < y.size(); ++i) { s += (double) y[i] * y[i + l]; e0 += (double) y[i] * y[i]; e1 += (double) y[i + l] * y[i + l]; }
                rs.push_back (e0 > 0.0 && e1 > 0.0 ? s / std::sqrt (e0 * e1) : 0.0);
                millor = std::max (millor, rs.back());
            }
            if (millor <= 0.4) return 0.0f;
            // el primer pic que arriba gairebé al màxim (els múltiples del període també donen pics alts: serien una octava avall)
            for (size_t i = 1; i + 1 < rs.size(); ++i)
                if (rs[i] >= 0.9 * millor && rs[i] >= rs[i - 1] && rs[i] >= rs[i + 1]) return (float) (fs / (double) (lmin + i));
            return 0.0f;
        }
    }

    const char* nomPeca (int p) { return p >= 0 && p < numPeces ? noms[p] : ""; }
    const char* tipusPeca (int p) { return p >= 0 && p < numPeces ? tipus[p] : ""; }

    std::array<std::vector<double>, numGrups> tempsDeXarxa (const std::array<std::vector<std::pair<double, float>>, lector::numClassesXarxa>& cops)
    {
        std::array<std::vector<double>, numGrups> r;
        auto posa = [&] (int g, int c) { for (auto& x : cops[(size_t) c]) r[(size_t) g].push_back (x.first); };
        posa (GBombo, lector::XBombo);
        posa (GCaixa, lector::XCaixa);
        posa (GHihat, lector::XCharles);
        posa (GPlats, lector::XPlats);
        posa (GToms, lector::XToms);
        return r;
    }

    std::array<std::vector<Candidat>, numPeces> candidats (const float* x, size_t n, double fs,
                                                           const std::array<std::vector<double>, numGrups>& temps, int maxim)
    {
        std::array<std::vector<Candidat>, numPeces> r;
        if (x == nullptr || n < 16 || fs <= 0.0) return r;
        auto ms = [fs] (double m) { return (size_t) std::llround (m * 0.001 * fs); };

        // L'envolupant: el valor eficaç d'1 ms al voltant de cada mostra (amb sumes acumulades)
        std::vector<double> acum (n + 1, 0.0);
        for (size_t i = 0; i < n; ++i) acum[i + 1] = acum[i] + (double) x[i] * x[i];
        const size_t mig = std::max<size_t> (1, ms (0.5));
        auto rms = [&] (size_t a, size_t b)   // [a, b)
        {
            a = std::min (a, n); b = std::min (std::max (b, a + 1), n);
            return b > a ? std::sqrt ((acum[b] - acum[a]) / (double) (b - a)) : 0.0;
        };
        auto env = [&] (size_t i) { return rms (i >= mig ? i - mig : 0, i + mig); };
        // 1.110: la mateixa envolupant dels aguts (diferència entre mostres): com s'apaguen el hihat i els plats sense la
        // cua del bombo que hi pugui sonar a sota
        std::vector<double> acumA (n + 1, 0.0);
        for (size_t i = 0; i < n; ++i) { const double d = i > 0 ? (double) x[i] - x[i - 1] : 0.0; acumA[i + 1] = acumA[i] + d * d; }
        auto envAguts = [&] (size_t i)
        {
            const size_t a = std::min (i >= mig ? i - mig : 0, n), b = std::min (i + mig, n);
            return b > a ? std::sqrt ((acumA[b] - acumA[a]) / (double) (b - a)) : 0.0;
        };

        // 1. L'atac exacte de cada cop: el pic de l'envolupant a ±40 ms del temps de la xarxa i, cap enrere, on comença a pujar
        std::vector<Atac> atacs;
        std::vector<Cop> cops;
        const size_t finestra = ms (40.0), pas = std::max<size_t> (1, ms (0.25));
        for (int g = 0; g < numGrups; ++g)
        {
            std::vector<size_t> v;
            for (double t : temps[(size_t) g])
            {
                const auto c = (size_t) std::max<long long> (0, std::llround (t * fs));
                if (c >= n) continue;
                const size_t a = c > finestra ? c - finestra : 0, b = std::min (n, c + finestra);
                size_t pk = a;
                double pe = 0.0;
                for (size_t i = a; i < b; i += pas)
                    if (const double e = env (i); e > pe) { pe = e; pk = i; }
                if (pe <= 1e-6) continue;
                // cap enrere fins que l'envolupant baixa a prop del terra (la cua del cop d'abans, si n'hi ha)
                const size_t limit = pk > finestra ? pk - finestra : 0;
                double terra = pe;
                for (size_t i = limit; i < pk; i += pas) terra = std::min (terra, env (i));
                const double llindar = terra + 0.1 * (pe - terra);
                size_t on = pk;
                while (on > limit && env (on > pas ? on - pas : 0) > llindar) on = on > pas ? on - pas : 0;
                if (! v.empty() && on < v.back() + ms (30.0)) continue;   // el mateix cop dos cops
                v.push_back (on);
            }
            for (auto on : v) { atacs.push_back ({ g, on }); Cop c; c.grup = g; c.on = on; cops.push_back (c); }
        }
        std::sort (atacs.begin(), atacs.end(), [] (const Atac& a, const Atac& b) { return a.mostra < b.mostra; });

        // 2. De cada cop: què hi sona a sobre, fins on sona sol, com s'apaga i, si és un plat, si n'hi ha un altre a prop
        for (auto& c : cops)
        {
            c.seguent = n;
            for (auto& a : atacs)
            {
                if (a.grup == c.grup && a.mostra == c.on) continue;
                const auto d = a.mostra > c.on ? a.mostra - c.on : c.on - a.mostra;
                if (a.grup == c.grup) c.vei = std::min (c.vei, (double) d / fs);
                if (d <= ms (25.0)) { if (a.grup != c.grup) ++c.junts; continue; }
                if (a.mostra > c.on) c.seguent = std::min (c.seguent, a.mostra);
            }
            c.disponible = std::min ({ c.seguent < n ? c.seguent : n, c.on + (size_t) (2.5 * fs), n });
            const bool metall = c.grup == GHihat || c.grup == GPlats;
            auto e = [&] (size_t i) { return metall ? envAguts (i) : env (i); };
            double pic = 0.0;
            size_t ip = c.on;
            for (size_t i = c.on; i < std::min (c.disponible, c.on + ms (30.0)); i += pas)
                if (const double v = e (i); v > pic) { pic = v; ip = i; }
            double t20 = -1.0;
            const size_t pas2 = std::max<size_t> (1, ms (2.0));
            for (size_t i = ip; i < c.disponible; i += pas2)
                if (e (i) < 0.1 * pic) { t20 = (double) (i - c.on) / fs; break; }
            if (t20 < 0.0 && c.disponible > ip + ms (5.0) && pic > 0.0)
            {
                // no arriba a −20 dB abans del cop següent: a partir del que ha baixat fins aquí
                double ara = 0.0;
                for (size_t i = c.disponible - ms (5.0); i < c.disponible; i += pas) ara = std::max (ara, e (i));
                const double baixat = 20.0 * std::log10 (pic / std::max (ara, 1e-9));
                t20 = (double) (c.disponible - c.on) / fs * 20.0 / std::max (baixat, 1.0);
            }
            c.decau = (float) std::clamp (t20 < 0.0 ? 0.0 : t20, 0.0, 5.0);
            for (size_t i = c.on; i < std::min (c.disponible, c.on + ms (30.0)); ++i) c.pic = std::max (c.pic, std::abs (x[i]));

            switch (c.grup)
            {
                case GBombo: c.peca = Bombo; break;
                case GCaixa: c.peca = Caixa; break;
                case GHihat: c.peca = c.decau > (c.junts > 0 ? 2.0 * hihatObert : hihatObert) ? HihatObert : HihatTancat; break;   // amb un altre cop a sobre, més exigent
                case GPlats: c.peca = Ride; break;   // es decideix a sota, amb tots els plats
                default:     c.peca = Tom2; c.to = altura (x, n, c.on, c.disponible, fs); break;
            }
        }

        // Els plats: ride si es toca seguit (un altre plat a menys de 0,6 s) o s'apaga aviat; crash si sona sol i llarg, o
        // si és un accent (molt més fort que la majoria: el crash a l'u enmig d'un ritme de ride)
        {
            std::vector<float> fp;
            for (auto& c : cops) if (c.grup == GPlats) fp.push_back (c.pic);
            std::sort (fp.begin(), fp.end());
            const float mitjana = fp.empty() ? 0.0f : fp[fp.size() / 2];
            for (auto& c : cops)
                if (c.grup == GPlats)
                {
                    const bool accent = fp.size() >= 3 && c.pic > 1.4f * mitjana;
                    c.peca = ! accent && (c.vei < rideSeguit || c.decau < rideCurt) ? Ride : Crash;
                }
        }

        // 3. Els toms per altura: es fan grups (dos toms són diferents si hi ha uns 2 semitons entre ells), com a molt tres
        {
            std::vector<Cop*> ts;
            for (auto& c : cops) if (c.grup == GToms && c.to > 0.0f) ts.push_back (&c);
            std::sort (ts.begin(), ts.end(), [] (const Cop* a, const Cop* b) { return a->to > b->to; });   // de l'agut al greu
            std::vector<std::vector<Cop*>> grups;
            for (auto* c : ts)
            {
                if (grups.empty() || std::log2 (grups.back().back()->to / c->to) > tomsSeparats) grups.push_back ({});
                grups.back().push_back (c);
            }
            auto mitjana = [] (const std::vector<Cop*>& g) { double s = 0.0; for (auto* c : g) s += std::log2 (c->to); return s / (double) g.size(); };
            while (grups.size() > 3)
            {
                size_t k = 0;
                double dmin = 1e9;
                for (size_t i = 0; i + 1 < grups.size(); ++i)
                    if (const double d = mitjana (grups[i]) - mitjana (grups[i + 1]); d < dmin) { dmin = d; k = i; }
                grups[k].insert (grups[k].end(), grups[k + 1].begin(), grups[k + 1].end());
                grups.erase (grups.begin() + (long) k + 1);
            }
            if (grups.size() == 3) for (int i = 0; i < 3; ++i) for (auto* c : grups[(size_t) i]) c->peca = Tom1 + i;
            else if (grups.size() == 2) { for (auto* c : grups[0]) c->peca = Tom1; for (auto* c : grups[1]) c->peca = Tom3; }
            else if (grups.size() == 1)
            {
                const double hz = std::exp2 (mitjana (grups[0]));
                for (auto* c : grups[0]) c->peca = hz > 150.0 ? Tom1 : (hz > 100.0 ? Tom2 : Tom3);
            }
        }

        // 4. Fins on es talla cada cop i com és de net
        std::array<float, numPeces> forcaMax {};
        for (auto& k : cops)
        {
            const int p = k.peca;
            Candidat c;
            c.inici = k.on > ms (1.0) ? k.on - ms (1.0) : 0;
            c.decau = k.decau;
            c.to = k.to;
            const size_t sostre = c.inici + (size_t) (llargMax[p] * fs);
            const size_t tall = k.seguent < n ? (k.seguent > ms (1.0) ? k.seguent - ms (1.0) : k.seguent) : n;
            c.fi = std::min ({ sostre, tall, n });
            c.tallat = tall < std::min (sostre, n);
            // treu el silenci del final (per sota de −60 dB respecte del cop)
            const double post = rms (k.on, k.on + ms (30.0));
            while (c.fi > c.inici + ms (10.0) && env (c.fi - 1) < 0.001 * post) c.fi = c.fi > pas ? c.fi - pas : c.inici;
            if (c.fi <= c.inici + ms (5.0)) continue;

            for (size_t i = c.inici; i < std::min (n, c.inici + ms (30.0)); ++i) c.forca = std::max (c.forca, std::abs (x[i]));
            const double pre = rms (c.inici > ms (15.0) ? c.inici - ms (15.0) : 0, c.inici);
            const double cua = post > 0.0 ? pre / post : 1.0;
            const double fCua = 1.0 - 0.8 * std::clamp ((cua - 0.05) / 0.4, 0.0, 1.0);
            const double fJunts = std::pow (0.2, k.junts);
            const double fLlarg = std::clamp ((double) (c.fi - c.inici) / (llargMin[p] * fs), 0.2, 1.0);
            c.netedat = (float) (fCua * fJunts * fLlarg);
            forcaMax[(size_t) p] = std::max (forcaMax[(size_t) p], c.forca);
            r[(size_t) p].push_back (c);
        }
        for (int p = 0; p < numPeces; ++p)
        {
            auto& v = r[(size_t) p];
            const float fm = forcaMax[(size_t) p];
            for (auto& c : v) c.nota = c.netedat * (0.6f + 0.4f * (fm > 0.0f ? c.forca / fm : 0.0f));
            std::stable_sort (v.begin(), v.end(), [] (const Candidat& a, const Candidat& b) { return a.nota > b.nota; });
            if ((int) v.size() > maxim) v.resize ((size_t) std::max (0, maxim));
        }
        return r;
    }

    Candidat soSolt (const float* x, size_t n, double fs)
    {
        Candidat c;
        if (x == nullptr || n == 0) return c;
        float pic = 0.0f;
        for (size_t i = 0; i < n; ++i) pic = std::max (pic, std::abs (x[i]));
        if (pic <= 1e-6f) return c;
        size_t a = 0, b = n;
        while (a < n && std::abs (x[a]) < 0.02f * pic) ++a;             // −34 dB: on comença
        while (b > a + 1 && std::abs (x[b - 1]) < 0.001f * pic) --b;     // −60 dB: on s'acaba
        const auto marge = (size_t) (0.001 * fs);
        c.inici = a > marge ? a - marge : 0;
        c.fi = b;
        c.forca = pic;
        c.netedat = 1.0f;
        c.nota = 1.0f;
        return c;
    }

    void talla (const std::vector<float>& L, const std::vector<float>& R, const Candidat& c, double fs,
                std::vector<float>& oL, std::vector<float>& oR)
    {
        oL.clear(); oR.clear();
        const size_t fi = std::min (c.fi, L.size());
        if (c.inici >= fi) return;
        const size_t len = fi - c.inici;
        oL.assign (L.begin() + (long) c.inici, L.begin() + (long) fi);
        const bool estereo = R.size() >= fi;
        if (estereo) oR.assign (R.begin() + (long) c.inici, R.begin() + (long) fi);
        const size_t entra = std::min (len / 4, (size_t) std::max (1.0, 0.0005 * fs));
        const size_t surt = std::min (len / 4, (size_t) std::max (1.0, (c.tallat ? 0.008 : 0.03) * fs));
        auto fosa = [&] (std::vector<float>& v)
        {
            for (size_t i = 0; i < entra; ++i) v[i] *= (float) i / (float) entra;
            for (size_t i = 0; i < surt; ++i)
            {
                const double g = 0.5 * (1.0 + std::cos (3.14159265358979 * (double) (i + 1) / (double) surt));
                v[len - surt + i] *= (float) g;
            }
        };
        fosa (oL);
        if (estereo) fosa (oR);
    }
}
