#include "mibase/Bump.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mibase::bump
{
    namespace
    {
        struct Dv { const char* nom; double negres; };
        // Les mateixes divisions que l'EVOLVE (de 1/1 a 1/32) i, a més, 2 i 4 compassos (per a cicles llargs).
        const Dv divs[] = {
            { "4/1", 16.0 }, { "2/1", 8.0 },
            { "1/1", 4.0 }, { "1/2.", 3.0 }, { "1/2", 2.0 }, { "1/4.", 1.5 }, { "1/2T", 4.0 / 3.0 }, { "1/4", 1.0 }, { "1/8.", 0.75 },
            { "1/4T", 2.0 / 3.0 }, { "1/8", 0.5 }, { "1/16.", 0.375 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 },
        };
        constexpr int nDivs = (int) (sizeof divs / sizeof divs[0]);
        constexpr int div14 = 7;   // «1/4»

        // clau, nom, min, max, defecte, enter, ajuda
        const InfoParam infos[numParams] = {
            { "div", "Divisió", 0, nDivs - 1, div14, true, "Quant dura un cicle de la corba: de 4 compassos a 1/32 (amb punts i tresets). Sempre al tempo de la cançó." },
            { "max", "Màxim", -24, 6, 0, false, "El volum de dalt de la corba (dB). 0 dB: el so tal com entra." },
            { "min", "Mínim", silenciDb, 0, -24, false, "El volum de baix de la corba (dB). Del tot a l'esquerra, silenci total." },
            { "quantitat", "Quantitat", 0, 100, 100, false, "Quant efecte: 0 % el so no canvia; 100 % fa la corba sencera." },
            { "suavitat", "Suavitat", 0, 10, 1, false, "Arrodoneix els salts de volum (ms) perquè no facin clic. A 0, els talls verticals són secs." },
            { "lr", "Desfase L/R", 0, 100, 0, false, "Retarda la corba del canal dret (en % del cicle). A 50 %, quan un costat puja l'altre baixa: autopan." },
        };
        inline double lim (double x, double a, double b) { return x < a ? a : (x > b ? b : x); }
        inline float limf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
        inline double fraccio (double x) { return x - std::floor (x); }
        std::string num (double x, int d)
        {
            char b[32];
            std::snprintf (b, sizeof b, "%.*f", d, x);
            std::string s = b;
            for (auto& c : s) if (c == '.') c = ',';
            return s;
        }
        inline float dB (float d) { return std::pow (10.0f, d / 20.0f); }

        /** Un tram Bézier: el valor a la posició x (x0 <= x <= x3). */
        double bezier (double x0, double y0, double x1, double y1, double x2, double y2, double x3, double y3, double x)
        {
            if (x3 - x0 < 1e-12) return y3;
            auto bx = [&] (double t) { const double u = 1.0 - t; return u * u * u * x0 + 3.0 * u * u * t * x1 + 3.0 * u * t * t * x2 + t * t * t * x3; };
            double a = 0.0, b = 1.0;
            for (int k = 0; k < 40; ++k)
            {
                const double m = 0.5 * (a + b);
                if (bx (m) < x) a = m; else b = m;
            }
            const double t = 0.5 * (a + b), u = 1.0 - t;
            return u * u * u * y0 + 3.0 * u * u * t * y1 + 3.0 * u * t * t * y2 + t * t * t * y3;
        }
    }

    int numDivisions() { return nDivs; }
    const char* nomDivisio (int i) { return divs[std::clamp (i, 0, nDivs - 1)].nom; }
    double divisioEnNegres (int i) { return divs[std::clamp (i, 0, nDivs - 1)].negres; }
    int divisioPerNom (const std::string& nom)
    {
        for (int i = 0; i < nDivs; ++i) if (nom == divs[i].nom) return i;
        return -1;
    }
    const InfoParam& info (int p) { return infos[std::clamp (p, 0, numParams - 1)]; }

    std::string textValor (int p, float v)
    {
        switch (p)
        {
            case Div: return nomDivisio ((int) std::lround (v));
            case Maxim: return (v > 0.05f ? "+" : "") + num (v, 1) + " dB";
            case Minim: return v <= silenciDb + 0.05f ? std::string ("Silenci") : num (v, 1) + " dB";
            case Suavitat: return num (v, 1) + " ms";
            default: return num (v, 0) + " %";
        }
    }

    // ---- La corba ----
    void Corba::normalitza()
    {
        for (auto& p : punts)
        {
            p.x = lim (std::isfinite (p.x) ? p.x : 0.0, 0.0, 1.0);
            p.y = lim (std::isfinite (p.y) ? p.y : 0.0, 0.0, 1.0);
            if (! std::isfinite (p.inX)) p.inX = 0.0;
            if (! std::isfinite (p.inY)) p.inY = 0.0;
            if (! std::isfinite (p.outX)) p.outX = 0.0;
            if (! std::isfinite (p.outY)) p.outY = 0.0;
        }
        std::stable_sort (punts.begin(), punts.end(), [] (const Punt& a, const Punt& b) { return a.x < b.x; });
        if (punts.size() < 2)
        {
            *this = perDefecte();
            return;
        }
        const size_t n = punts.size();
        for (size_t i = 0; i < n; ++i)
        {
            auto& p = punts[i];
            // el tram de sortida va fins al punt següent (l'últim, fins al primer del cicle següent)
            const double xSeg = i + 1 < n ? punts[i + 1].x : punts[0].x + 1.0;
            const double xAnt = i > 0 ? punts[i - 1].x : punts[n - 1].x - 1.0;
            p.outX = lim (p.outX, 0.0, std::max (0.0, xSeg - p.x));
            p.inX = lim (p.inX, -std::max (0.0, p.x - xAnt), 0.0);
            p.outY = lim (p.outY, -1.5, 1.5);
            p.inY = lim (p.inY, -1.5, 1.5);
        }
    }

    double Corba::valor (double x) const
    {
        const size_t n = punts.size();
        if (n == 0) return 1.0;
        if (n == 1) return punts[0].y;
        x = fraccio (x);
        // el tram: el darrer punt amb p.x <= x (si n'hi ha cap, el tram que torna del final)
        size_t i = n;
        for (size_t k = 0; k < n; ++k) if (punts[k].x <= x) i = k;
        const Punt* a;
        const Punt* b;
        double ax, bx;
        if (i == n)          { a = &punts[n - 1]; b = &punts[0]; ax = a->x - 1.0; bx = b->x; }
        else if (i + 1 < n)  { a = &punts[i]; b = &punts[i + 1]; ax = a->x; bx = b->x; }
        else                 { a = &punts[n - 1]; b = &punts[0]; ax = a->x; bx = b->x + 1.0; }
        const double v = bezier (ax, a->y, ax + a->outX, a->y + a->outY, bx + b->inX, b->y + b->inY, bx, b->y, x);
        return lim (v, 0.0, 1.0);
    }

    std::string Corba::text() const
    {
        std::string s;
        char b[160];
        for (size_t i = 0; i < punts.size(); ++i)
        {
            const auto& p = punts[i];
            std::snprintf (b, sizeof b, "%s%.5g,%.5g,%.5g,%.5g,%.5g,%.5g", i > 0 ? "|" : "", p.x, p.y, p.inX, p.inY, p.outX, p.outY);
            s += b;
        }
        return s;
    }

    bool Corba::llegeix (const std::string& s)
    {
        Corba c;
        size_t a = 0;
        while (a < s.size())
        {
            size_t b = s.find ('|', a);
            if (b == std::string::npos) b = s.size();
            const auto tros = s.substr (a, b - a);
            double v[6] {};
            int k = 0;
            const char* q = tros.c_str();
            while (k < 6 && *q != 0)
            {
                char* fi = nullptr;
                v[k++] = std::strtod (q, &fi);
                if (fi == q) break;
                q = fi;
                if (*q == ',') ++q;
            }
            if (k >= 2) c.punts.push_back ({ v[0], v[1], v[2], v[3], v[4], v[5] });
            a = b + 1;
        }
        if (c.punts.size() < 2) return false;
        c.normalitza();
        *this = std::move (c);
        return true;
    }

    Corba Corba::perDefecte()
    {
        // un bombeig: cau de cop al començar el temps i torna a pujar arrodonit
        Corba c;
        c.punts = { { 0.0, 1.0, 0.0, 0.0, 0.0, 0.0 },
                    { 0.04, 0.0, 0.0, 0.0, 0.18, 0.0 },
                    { 0.6, 1.0, -0.2, 0.0, 0.0, 0.0 } };
        c.normalitza();
        return c;
    }

    // ---- L'efecte ----
    float Bump::guanyDe (float y, float maxDb, float minDb) noexcept
    {
        const float gMax = dB (maxDb), gMin = minDb <= silenciDb + 0.01f ? 0.0f : dB (minDb);
        return gMin + limf (y, 0.0f, 1.0f) * (gMax - gMin);
    }

    Bump::Bump() : ctx (&ContextMusical::global())
    {
        for (int i = 0; i < numParams; ++i) par[(size_t) i].store (infos[i].def);
        for (auto& t : taules) t.assign ((size_t) midaTaula, 1.0f);
        corbaActual = Corba::perDefecte();
        publicaTaula();
    }

    void Bump::prepara (double f, int)
    {
        fs = f > 1000.0 ? f : 48000.0;
        gL = gR = 1.0f;
    }

    void Bump::posa (int p, float v) noexcept
    {
        if (p < 0 || p >= numParams || ! std::isfinite (v)) return;
        v = limf (v, infos[p].mn, infos[p].mx);
        if (infos[p].enter) v = (float) std::lround (v);
        par[(size_t) p].store (v, std::memory_order_relaxed);
    }
    float Bump::valor (int p) const noexcept { return p >= 0 && p < numParams ? par[(size_t) p].load (std::memory_order_relaxed) : 0.0f; }
    float Bump::normal (int p, float v) noexcept
    {
        const auto& f = info (p);
        return limf ((v - f.mn) / (f.mx - f.mn), 0.0f, 1.0f);
    }
    float Bump::deNormal (int p, float x) noexcept
    {
        const auto& f = info (p);
        return f.mn + (f.mx - f.mn) * limf (x, 0.0f, 1.0f);
    }
    InfoParametre Bump::infoParametre (int i) const
    {
        const auto& f = info (i);
        InfoParametre r;
        r.id = f.clau;
        r.nom = f.nom;
        r.passos = f.enter ? (int) (f.mx - f.mn) + 1 : 0;
        r.automatitzable = true;
        return r;
    }
    void Bump::posaParametre (int i, float v01) noexcept { posa (i, deNormal (i, v01)); }
    float Bump::parametre (int i) const noexcept { return normal (i, valor (i)); }
    std::string Bump::textParametre (int i, float v01) const
    {
        float v = deNormal (i, v01);
        if (info (i).enter) v = (float) std::lround (v);
        return textValor (i, v);
    }

    std::string Bump::estat() const
    {
        std::string s = "mibase-bump=1";
        char b[64];
        std::snprintf (b, sizeof b, ";div=%s", nomDivisio ((int) valor (Div)));
        s += b;
        for (int i = 1; i < numParams; ++i)
        {
            std::snprintf (b, sizeof b, ";%s=%.6g", infos[i].clau, (double) valor (i));
            s += b;
        }
        s += ";corba=" + corba().text();
        return s;
    }

    void Bump::posaEstat (const std::string& s)
    {
        if (s.rfind ("mibase-bump=", 0) != 0) return;
        for (int i = 0; i < numParams; ++i) posa (i, infos[i].def);
        Corba c = Corba::perDefecte();
        size_t a = 0;
        while (a < s.size())
        {
            size_t b = s.find (';', a);
            if (b == std::string::npos) b = s.size();
            const auto parell = s.substr (a, b - a);
            const auto eq = parell.find ('=');
            if (eq != std::string::npos)
            {
                const auto clau = parell.substr (0, eq), val = parell.substr (eq + 1);
                if (clau == "div") { const int d = divisioPerNom (val); if (d >= 0) posa (Div, (float) d); }
                else if (clau == "corba") c.llegeix (val);
                else
                    for (int i = 1; i < numParams; ++i)
                        if (clau == infos[i].clau) posa (i, (float) std::strtod (val.c_str(), nullptr));
            }
            a = b + 1;
        }
        posaCorba (c);
    }

    void Bump::posaCorba (const Corba& c)
    {
        {
            const std::lock_guard<std::mutex> l (mCorba);
            corbaActual = c;
            corbaActual.normalitza();
        }
        publicaTaula();
    }

    Corba Bump::corba() const
    {
        const std::lock_guard<std::mutex> l (mCorba);
        return corbaActual;
    }

    void Bump::publicaTaula()
    {
        // Tres taules: la que sona (activa), la que el fil d'àudio pot estar llegint, i una de lliure per escriure-hi.
        const int act = taulaActiva.load(), lleg = taulaLlegint.load();
        int w = 0;
        while (w == act || w == lleg) ++w;
        const Corba c = corba();
        auto& t = taules[w];
        for (int k = 0; k < midaTaula; ++k) t[(size_t) k] = (float) c.valor ((double) k / midaTaula);
        taulaActiva.store (w);
    }

    void Bump::processa (float* L, float* R, int n) noexcept
    {
        if (n <= 0) return;
        // la taula d'ara (sense bloqueig: marquem la que llegim i comprovem que encara és l'activa)
        int ti;
        do { ti = taulaActiva.load(); taulaLlegint.store (ti); } while (taulaActiva.load() != ti);
        const float* taula = taules[ti].data();

        const double bpmDef = tempo != nullptr ? std::max (20.0, tempo->load (std::memory_order_relaxed)) : 120.0;
        double negres = negresLliure, bpm = bpmDef, inici = 0.0;
        const bool son = ctx != nullptr && ctx->sonant.load (std::memory_order_relaxed);
        if (son)
        {
            const double s = ctx->segons.load (std::memory_order_relaxed);
            ContextMusical::TramTempo t;
            if (ctx->tempoA (s, t) && t.tempo > 1.0)
            {
                bpm = t.tempo;
                inici = t.negres;   // a cada canvi de tempo, el cicle torna a començar (els canvis cauen a l'inici d'un compàs)
                negres = t.negres + (s - t.segons) * bpm / 60.0;
            }
            else negres = s * bpm / 60.0;
        }
        if (demanaBuidar.exchange (false)) { gL = gR = 1.0f; }

        const double len = divisioEnNegres ((int) valor (Div));
        const double pas = bpm / 60.0 / fs;   // negres per mostra
        const float maxDb = valor (Maxim), minDb = valor (Minim);
        const float gMax = dB (maxDb), gMin = minDb <= silenciDb + 0.01f ? 0.0f : dB (minDb);
        const float q = valor (Quantitat) * 0.01f;
        const double lr = valor (DesfaseLR) * 0.01;
        const float suauMs = valor (Suavitat);
        const float k = suauMs <= 0.001f ? 1.0f : 1.0f - std::exp (-1.0f / (suauMs * 0.001f * (float) fs));

        float pe = 0.0f, ps = 0.0f;
        float picBin = 0.0f;
        int bin = -1;
        double fl = 0.0, fr = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double b = (negres - inici + i * pas) / len;
            fl = fraccio (b);
            fr = fraccio (b - lr);
            auto llegeix = [taula] (double f)
            {
                const double x = f * midaTaula;
                const int i0 = (int) x;
                const float u = (float) (x - i0);
                const float a = taula[i0 & (midaTaula - 1)], c = taula[(i0 + 1) & (midaTaula - 1)];
                return a + u * (c - a);
            };
            const float yl = llegeix (fl), yr = lr > 0.0 ? llegeix (fr) : yl;
            const float tl = 1.0f + q * ((gMin + yl * (gMax - gMin)) - 1.0f);
            const float tr = 1.0f + q * ((gMin + yr * (gMax - gMin)) - 1.0f);
            gL += k * (tl - gL);
            gR += k * (tr - gR);
            const float a = std::max (std::fabs (L[i]), std::fabs (R[i]));
            pe = std::max (pe, a);
            L[i] *= gL;
            R[i] *= gR;
            if (! std::isfinite (L[i])) L[i] = 0.0f;
            if (! std::isfinite (R[i])) R[i] = 0.0f;
            ps = std::max (ps, std::max (std::fabs (L[i]), std::fabs (R[i])));
            // l'ona de l'entrada dins del cicle (per a la finestra)
            const int bi = std::min (Mesures::numOna - 1, (int) (fl * Mesures::numOna));
            if (bi != bin)
            {
                if (bin >= 0) mes.ona[(size_t) bin].store (picBin, std::memory_order_relaxed);
                bin = bi;
                picBin = 0.0f;
            }
            picBin = std::max (picBin, a);
        }
        if (bin >= 0) mes.ona[(size_t) bin].store (std::max (picBin, mes.ona[(size_t) bin].load (std::memory_order_relaxed) * 0.5f), std::memory_order_relaxed);

        negresLliure = negres + n * pas;
        mes.fase.store ((float) fl, std::memory_order_relaxed);
        mes.faseR.store ((float) fr, std::memory_order_relaxed);
        mes.guany.store (gL, std::memory_order_relaxed);
        mes.sonant.store (son, std::memory_order_relaxed);
        mes.entrada.store (std::max (pe, mes.entrada.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
        mes.sortida.store (std::max (ps, mes.sortida.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
        taulaLlegint.store (-1);
    }
}
