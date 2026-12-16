// 1.97: el mapa de qui toca a cada compàs (vegeu LectorPresencia.h).

#include "mibase/LectorPresencia.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mibase::lector
{
    namespace
    {
        constexpr int perDb = 3;                         // el codi: +3 per dB
        constexpr int codi (double db) { return (int) ((db + 80.0) * perDb); }
        int bits (uint16_t m) { int n = 0; for (int i = 0; i < 16; ++i) n += (m >> i) & 1; return n; }
    }

    bool CompasPresencia::toca (int font) const
    {
        if (! sap (font)) return false;
        if (font == PVeu) return nivell[(size_t) PVeu] >= 1 && bits (veu) >= 3;
        return nivell[(size_t) font] >= 1;
    }

    int CompasPresencia::acompanyament() const
    {
        int m = -1;
        for (int f : { PGuitarra, PPiano, PResta }) if (sap (f)) m = std::max (m, (int) nivell[(size_t) f]);
        return m;
    }

    std::vector<uint8_t> nivellPerSetzenes (const float* x, size_t n, double fs, const std::vector<double>& temps)
    {
        std::vector<uint8_t> r;
        if (x == nullptr || n == 0 || fs <= 0.0 || temps.size() < 2) return r;
        const size_t nT = temps.size() - 1;
        r.assign (nT * 4, 0);
        for (size_t i = 0; i < nT; ++i)
        {
            const double d = (temps[i + 1] - temps[i]) / 4.0;
            for (int k = 0; k < 4; ++k)
            {
                const long long a = (long long) std::floor ((temps[i] + k * d) * fs), b = (long long) std::floor ((temps[i] + (k + 1) * d) * fs);
                double s = 0.0;
                long long m = 0;
                for (long long j = std::max (0LL, a); j < b && j < (long long) n; ++j, ++m) s += (double) x[j] * x[j];
                if (m <= 0) continue;
                const double rms = std::sqrt (s / (double) m);
                const double db = 20.0 * std::log10 (rms + 1e-12);
                r[i * 4 + (size_t) k] = (uint8_t) std::clamp ((int) std::lround ((db + 80.0) * perDb), 0, 255);
            }
        }
        return r;
    }

    std::vector<CompasPresencia> presenciaPerCompas (const std::array<std::vector<uint8_t>, numFontsPresencia>& nivells,
                                                     const std::vector<uint8_t>& validPerTemps, int t0, size_t numCompassos, int tempsPerCompas)
    {
        std::vector<CompasPresencia> r (numCompassos);
        if (t0 < 0) return r;
        const int N = std::clamp (tempsPerCompas, 2, 4), S = N * 4;   // 1.99: temps i setzenes per compàs
        auto setzena = [&] (size_t k, int j) { return (size_t) t0 * 4 + k * (size_t) S + (size_t) j; };
        for (size_t k = 0; k < numCompassos; ++k)
        {
            bool v = ! validPerTemps.empty();
            for (int t = 0; t < N && v; ++t)
            {
                const size_t tp = (size_t) t0 + k * (size_t) N + (size_t) t;
                v = tp < validPerTemps.size() && validPerTemps[tp] != 0;
            }
            r[k].valid = v;
        }
        for (int f = 0; f < numFontsPresencia; ++f)
        {
            const auto& nv = nivells[(size_t) f];
            if (nv.empty()) continue;
            // el que és fort en aquesta cançó: el percentil 95 de les setzenes dels compassos separats
            std::vector<int> mostra;
            for (size_t k = 0; k < numCompassos; ++k)
                if (r[k].valid)
                    for (int j = 0; j < S; ++j)
                        if (const size_t i = setzena (k, j); i < nv.size()) mostra.push_back (nv[i]);
            if (mostra.empty()) continue;
            std::sort (mostra.begin(), mostra.end());
            const int ref = mostra[(size_t) ((mostra.size() - 1) * 95 / 100)];
            const bool callaSempre = ref < codi (-50.0);   // l'instrument (gairebé) no sona a la cançó
            const int llindar = std::max (codi (-55.0), ref - (f == PVeu ? 20 : 24) * perDb);
            for (size_t k = 0; k < numCompassos; ++k)
            {
                auto& c = r[k];
                if (! c.valid) continue;
                int n = 0, suma = 0;
                uint16_t mask = 0;
                for (int j = 0; j < S; ++j)
                {
                    const size_t i = setzena (k, j);
                    if (i >= nv.size() || callaSempre || nv[i] < llindar) continue;
                    ++n; suma += nv[i];
                    mask |= (uint16_t) (1u << j);
                }
                uint8_t nivell = 0;
                if (n >= (f == PVeu ? 2 : (N == 4 ? 3 : 2)))
                {
                    const double rel = ((double) suma / n - ref) / perDb;
                    nivell = rel > -6.0 ? 3 : rel > -12.0 ? 2 : 1;
                }
                c.nivell[(size_t) f] = nivell;
                if (f == PVeu) c.veu = nivell > 0 ? mask : 0;
            }
        }
        return r;
    }

    std::string codificaPresencia (const CompasPresencia& c)
    {
        if (! c.valid) return "x";
        std::string t;
        for (auto v : c.nivell) t += v == presenciaDesconeguda ? '-' : (char) ('0' + std::min<int> (v, 3));
        if (c.veu != 0)
        {
            char b[8];
            std::snprintf (b, sizeof (b), ":%04x", (unsigned) c.veu);
            t += b;
        }
        if (c.paper != 0) { t += '/'; t += c.paper; }   // 1.104
        return t;
    }

    bool descodificaPresencia (const std::string& t, CompasPresencia& c)
    {
        c = CompasPresencia {};
        if (t == "x") return true;
        if (t.size() < (size_t) numFontsPresencia) return false;
        for (int f = 0; f < numFontsPresencia; ++f)
        {
            const char ch = t[(size_t) f];
            if (ch == '-') continue;
            if (ch < '0' || ch > '3') return false;
            c.nivell[(size_t) f] = (uint8_t) (ch - '0');
        }
        c.valid = true;
        size_t p = (size_t) numFontsPresencia;
        if (p < t.size() && t[p] == ':')
        {
            if (t.size() < p + 5) return false;
            c.veu = (uint16_t) std::strtoul (t.substr (p + 1, 4).c_str(), nullptr, 16);
            p += 5;
        }
        if (p < t.size() && t[p] == '/' && t.size() == p + 2) { c.paper = t[p + 1]; p += 2; }   // 1.104
        return p == t.size();
    }

    int anticipacioVeu (const CompasPresencia& abans, const CompasPresencia& despres)
    {
        if (! abans.sap (PVeu) || ! despres.sap (PVeu)) return 0;
        if ((despres.veu & 0x000f) == 0 || ! despres.toca (PVeu)) return 0;   // a l'u de la part, la veu hi ha de ser
        if ((abans.veu & 0x8000) == 0) return 0;                             // i ha de cantar fins al final del compàs d'abans
        int s0 = 15;
        while (s0 > 0 && ((abans.veu >> (s0 - 1)) & 1)) --s0;              // on comença la frase que entra a la part
        if (s0 < 8 || s0 > 14) return 0;                                    // a la segona meitat (i més d'una setzena)
        if (s0 >= 2 && ((abans.veu >> (s0 - 2)) & 1)) return 0;            // just abans hi ha d'haver un respir
        return s0 & ~1;
    }
}
