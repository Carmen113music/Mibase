#include "mibase/DadesCanco.h"

#include <algorithm>
#include <cstring>

namespace mibase::lector
{
    namespace
    {
        struct Escriptor
        {
            std::string s;
            template <typename T> void v (const T& x) { s.append ((const char*) &x, sizeof (T)); }
            void n (size_t k) { v ((uint32_t) k); }
        };
        struct Lector
        {
            const std::string& s;
            size_t p = 0;
            bool bo = true;
            template <typename T> T v() { T x {}; if (p + sizeof (T) > s.size()) { bo = false; return x; } std::memcpy (&x, s.data() + p, sizeof (T)); p += sizeof (T); return x; }
            size_t n (size_t maxim = 2000000) { const auto k = (size_t) v<uint32_t>(); if (k > maxim) bo = false; return bo ? k : 0; }
        };
    }

    namespace
    {
        uint16_t a16 (float x)
        {
            uint32_t b;
            std::memcpy (&b, &x, 4);
            if ((b & 0x7f800000u) == 0x7f800000u) return (uint16_t) (b >> 16);   // infinit o NaN
            b += 0x7fffu + ((b >> 16) & 1u);
            return (uint16_t) (b >> 16);
        }
        float de16 (uint16_t h) { const uint32_t b = (uint32_t) h << 16; float x; std::memcpy (&x, &b, 4); return x; }
    }

    float arrodoneix16 (float x) { return de16 (a16 (x)); }

    void arrodoneix (Escoltat& e)
    {
        for (auto& p : e.perTemps)
        {
            for (auto& x : p.croma) x = arrodoneix16 (x);
            for (auto& x : p.baix) x = arrodoneix16 (x);
            p.e = arrodoneix16 (p.e); p.eb = arrodoneix16 (p.eb); p.em = arrodoneix16 (p.em); p.ea = arrodoneix16 (p.ea);
            p.atacBaix = arrodoneix16 (p.atacBaix);
            for (auto& x : p.timbre) x = arrodoneix16 (x);
        }
    }

    void arrodoneix (DadesCanco& d)
    {
        arrodoneix (d.escoltat);
        for (auto& c : d.acomp) for (auto& x : c) x = arrodoneix16 (x);
        for (auto& c : d.cops) for (auto& p : c) { p.first = (double) (float) p.first; p.second = arrodoneix16 (p.second); }
        for (auto& nv : d.veu) { nv.ini = (double) (float) nv.ini; nv.fi = (double) (float) nv.fi; }
    }

    void compassosASetzenes (const std::vector<CompasBaix>& c, int t0, size_t numTemps, std::vector<int8_t>& nota, std::vector<uint8_t>& atac)
    {
        nota.assign (numTemps * 4, -1);
        atac.assign (numTemps * 4, 0);
        for (size_t k = 0; k < c.size(); ++k)
            for (size_t j = 0; j < 16; ++j)
            {
                const size_t i = (size_t) t0 * 4 + k * 16 + j;
                if (i < nota.size()) { nota[i] = c[k].nota[j]; atac[i] = c[k].atac[j]; }
            }
    }

    void compassosASetzenes (const std::vector<Graella>& c, int t0, size_t numTemps, std::vector<std::array<uint8_t, numCarrils>>& s)
    {
        s.assign (numTemps * 4, {});
        for (size_t k = 0; k < c.size(); ++k)
            for (size_t j = 0; j < 16; ++j)
            {
                const size_t i = (size_t) t0 * 4 + k * 16 + j;
                if (i < s.size()) for (int q = 0; q < numCarrils; ++q) s[i][(size_t) q] = c[k][(size_t) q][j];
            }
    }

    Reconstruccio reconstrueix (const DadesCanco& d, int desplacament)
    {
        Reconstruccio r;
        r.analisi = reagrupa (d.escoltat, desplacament);
        auto& a = r.analisi;
        if (! a.correcte) return r;
        const size_t t0 = (size_t) temps1 (a), nComp = (size_t) a.numCompassos();
        // la bateria: amb els cops de la xarxa (com la primera vegada) o, si no n'hi havia, tornant a tallar les setzenes
        bool hiHaCops = false;
        for (auto& c : d.cops) hiHaCops = hiHaCops || ! c.empty();
        if (hiHaCops) r.bateria = graellaDeCops (d.cops, a);
        else if (! d.bateria16.empty())
        {
            r.bateria.assign (nComp, Graella {});
            for (size_t k = 0; k < nComp; ++k)
                for (size_t j = 0; j < 16; ++j)
                {
                    const size_t i = t0 * 4 + k * 16 + j;
                    if (i < d.bateria16.size()) for (int q = 0; q < numCarrils; ++q) r.bateria[k][(size_t) q][j] = d.bateria16[i][(size_t) q];
                }
        }
        // els acords, amb l'acompanyament separat
        if (! d.acomp.empty()) milloraAmbHarmonia (a, d.acomp, d.acompValid);
        // el baix: les setzenes tornades a tallar en compassos; per als acords, només el separat de debò
        if (! d.baixNota.empty())
        {
            r.baix.assign (nComp, CompasBaix {});
            std::vector<uint8_t> valid (nComp * 2, 1);
            for (size_t k = 0; k < nComp; ++k)
                for (size_t j = 0; j < 16; ++j)
                {
                    const size_t i = t0 * 4 + k * 16 + j;
                    const bool hi = i < d.baixNota.size();
                    r.baix[k].nota[j] = hi ? d.baixNota[i] : (int8_t) -1;
                    r.baix[k].atac[j] = hi ? d.baixAtac[i] : (uint8_t) 0;
                    if (! hi || i >= d.baixValid.size() || ! d.baixValid[i]) valid[k * 2 + j / 8] = 0;
                }
            auto mig = baixPerMig (r.baix);
            for (size_t m = 0; m < mig.size(); ++m) if (m >= valid.size() || ! valid[m]) mig[m] = -1;
            milloraAmbBaix (a, mig);
        }
        if (! d.veu.empty()) r.veu = estadistiquesVeu (d.veu, a);
        return r;
    }

    std::string desa (const DadesCanco& d)
    {
        Escriptor w;
        w.s = "MBDC";
        w.v ((uint32_t) 2);   // 2: nombres de 16 bits
        const auto& e = d.escoltat;
        w.v (e.durada); w.v (e.bpm); w.v (e.bpmAlternatiu); w.v (e.afinacio); w.v (e.seguretatBpm); w.v ((int32_t) e.fase);
        w.n (e.temps.size());
        for (double t : e.temps) w.v (t);
        w.n (e.perTemps.size());
        for (auto& p : e.perTemps)
        {
            for (float x : p.croma) w.v (a16 (x));
            for (float x : p.baix) w.v (a16 (x));
            for (float x : { p.e, p.eb, p.em, p.ea, p.atacBaix }) w.v (a16 (x));
            for (float x : p.timbre) w.v (a16 (x));
            w.v ((uint16_t) std::min (65535.0f, p.tramesTimbre));
        }
        w.n (d.acomp.size());
        for (auto& c : d.acomp) for (float x : c) w.v (a16 (x));
        w.n (d.acompValid.size());
        for (auto x : d.acompValid) w.v (x);
        w.n (d.baixNota.size());
        for (size_t i = 0; i < d.baixNota.size(); ++i)
        {
            w.v (d.baixNota[i]);
            w.v (i < d.baixAtac.size() ? d.baixAtac[i] : (uint8_t) 0);
            w.v (i < d.baixValid.size() ? d.baixValid[i] : (uint8_t) 0);
        }
        w.n (d.bateria16.size());
        for (auto& b : d.bateria16) for (auto x : b) w.v (x);
        for (auto& c : d.cops) { w.n (c.size()); for (auto& [t, f] : c) { w.v ((float) t); w.v (a16 (f)); } }
        w.n (d.veu.size());
        for (auto& nv : d.veu) { w.v ((float) nv.ini); w.v ((float) nv.fi); w.v ((int8_t) nv.midi); }
        w.v ((uint8_t) d.graellaDeBateria); w.v ((uint8_t) d.separada);
        return w.s;
    }

    std::optional<DadesCanco> llegeixDades (const std::string& bytes)
    {
        if (bytes.size() < 8 || bytes.compare (0, 4, "MBDC") != 0) return std::nullopt;
        Lector l { bytes, 4 };
        if (l.v<uint32_t>() != 2) return std::nullopt;
        DadesCanco d;
        auto& e = d.escoltat;
        e.durada = l.v<double>(); e.bpm = l.v<double>(); e.bpmAlternatiu = l.v<double>(); e.afinacio = l.v<double>();
        e.seguretatBpm = l.v<float>(); e.fase = l.v<int32_t>();
        e.temps.resize (l.n());
        for (auto& t : e.temps) t = l.v<double>();
        e.perTemps.resize (l.n());
        for (auto& p : e.perTemps)
        {
            for (auto& x : p.croma) x = de16 (l.v<uint16_t>());
            for (auto& x : p.baix) x = de16 (l.v<uint16_t>());
            for (float* x : { &p.e, &p.eb, &p.em, &p.ea, &p.atacBaix }) *x = de16 (l.v<uint16_t>());
            for (auto& x : p.timbre) x = de16 (l.v<uint16_t>());
            p.tramesTimbre = (float) l.v<uint16_t>();
            if (! l.bo) return std::nullopt;
        }
        d.acomp.resize (l.n());
        for (auto& c : d.acomp) for (auto& x : c) x = de16 (l.v<uint16_t>());
        d.acompValid.resize (l.n());
        for (auto& x : d.acompValid) x = l.v<uint8_t>();
        const size_t nb = l.n();
        d.baixNota.resize (nb); d.baixAtac.resize (nb); d.baixValid.resize (nb);
        for (size_t i = 0; i < nb && l.bo; ++i) { d.baixNota[i] = l.v<int8_t>(); d.baixAtac[i] = l.v<uint8_t>(); d.baixValid[i] = l.v<uint8_t>(); }
        d.bateria16.resize (l.n());
        for (auto& b : d.bateria16) for (auto& x : b) x = l.v<uint8_t>();
        for (auto& c : d.cops) { c.resize (l.n()); for (auto& [t, f] : c) { t = (double) l.v<float>(); f = de16 (l.v<uint16_t>()); } }
        d.veu.resize (l.n());
        for (auto& nv : d.veu) { nv.ini = (double) l.v<float>(); nv.fi = (double) l.v<float>(); nv.midi = l.v<int8_t>(); }
        d.graellaDeBateria = l.v<uint8_t>() != 0;
        d.separada = l.v<uint8_t>() != 0;
        if (! l.bo || e.temps.size() != e.perTemps.size() + 1) return std::nullopt;
        return d;
    }
}
