// 1.111: MiB OneKnobs: la base comuna i el processament de cadascun dels vuit efectes.
#include "mibase/OneKnobs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace mibase::oneknob
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        inline float dB (float x) noexcept { return std::pow (10.0f, x * 0.05f); }
        inline float aDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1e-9f)); }
        inline float coef (double ms, double fs) noexcept { return ms <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * fs))); }
        inline double fraccio (double x) noexcept { return x - std::floor (x); }
        inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
        inline float satura (float x) noexcept   // seguretat final: lineal fins a 0,9; després, corba suau fins a ±1,2
        {
            const float a = std::fabs (x);
            if (a <= 0.9f) return x;
            const float y = 0.9f + 0.3f * std::tanh ((a - 0.9f) / 0.3f);
            return x < 0.0f ? -y : y;
        }

        /** Biquad (RBJ) en forma transposada II. Els coeficients es calculen en double. */
        struct Bq
        {
            float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            inline float tick (float x) noexcept { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
            void reset() noexcept { z1 = z2 = 0.0f; }
            void flush() noexcept { if (std::fabs (z1) < 1e-20f) z1 = 0.0f; if (std::fabs (z2) < 1e-20f) z2 = 0.0f; }
            void posa (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
            {
                b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
            }
            static double w (double fs, double f) { return 2.0 * pi * std::clamp (f, 5.0, fs * 0.49) / fs; }
            void lp (double fs, double f, double q) { const double w0 = w (fs, f), c = std::cos (w0), al = std::sin (w0) / (2 * q); posa ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); }
            void hp (double fs, double f, double q) { const double w0 = w (fs, f), c = std::cos (w0), al = std::sin (w0) / (2 * q); posa ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); }
            void bp (double fs, double f, double q) { const double w0 = w (fs, f), c = std::cos (w0), al = std::sin (w0) / (2 * q); posa (al, 0, -al, 1 + al, -2 * c, 1 - al); }
            void pic (double fs, double f, double q, double g)
            {
                const double A = std::pow (10.0, g / 40.0), w0 = w (fs, f), c = std::cos (w0), al = std::sin (w0) / (2 * q);
                posa (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
            }
            void prestatge (double fs, double f, double g, bool alt)
            {
                const double A = std::pow (10.0, g / 40.0), w0 = w (fs, f), c = std::cos (w0), s = std::sin (w0);
                const double al = s / 2 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
                if (! alt) posa (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                                 (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
                else posa (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                           (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
            }
        };

        /** Filtre d'estat variable (TPT, Zavalishin/Cytomic): estable encara que el tall es mogui a cada mostra. */
        struct Svf
        {
            float ic1 = 0, ic2 = 0;
            inline void tick (float x, float g, float k, float& lp, float& hp) noexcept
            {
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0f * v1 - ic1;
                ic2 = 2.0f * v2 - ic2;
                lp = v2;
                hp = x - k * v1 - v2;
            }
            void reset() noexcept { ic1 = ic2 = 0.0f; }
            void flush() noexcept { if (std::fabs (ic1) < 1e-20f) ic1 = 0.0f; if (std::fabs (ic2) < 1e-20f) ic2 = 0.0f; }
        };

        /** Compressor amb el llindar relatiu al nivell del material (el fan servir COMPRESS i LOUD). */
        struct Compressor
        {
            double fs = 48000.0;
            float ms = 0.0f, grR = 0.0f, grL = 0.0f, nivell = -20.0f, mitjaGr = 0.0f, makeup = 0.0f;
            void prepara (double f) { fs = f; buida(); }
            void buida() { ms = 0.0f; grR = grL = 0.0f; nivell = -20.0f; mitjaGr = 0.0f; makeup = 0.0f; }
            /** Llindar = nivell del material + thrRel (dB). rmsW: 0 = pic, 1 = RMS. Torna la reducció màxima del tros (dB). */
            float processa (float* L, float* R, int n, float thrRel, float ratio, float genoll, float atacMs, float relMs, float rmsW, float fMakeup) noexcept
            {
                const float cRms = coef (10.0, fs), cA = coef (atacMs, fs), cRf = coef (relMs, fs);
                const float cAl = coef (atacMs * 3.0, fs), cRl = coef (relMs * 2.0, fs);
                const float cNivA = coef (300.0, fs), cNivR = coef (5000.0, fs), cMitja = coef (1500.0, fs), cMk = coef (250.0, fs);
                const float pend = 1.0f / std::max (1.0f, ratio) - 1.0f;
                // makeup: la reducció que tindria un so al nivell de referència (no es mou amb la música: no torna la dinàmica)
                const float sobreRef = -thrRel;
                float grRef = 0.0f;
                if (2.0f * sobreRef > genoll) grRef = -pend * sobreRef;
                else if (2.0f * sobreRef > -genoll) { const float t = sobreRef + genoll * 0.5f; grRef = -pend * t * t / (2.0f * genoll); }
                const float makeupObj = std::min (15.0f, fMakeup * grRef);
                float maxGr = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float pk = std::max (std::fabs (L[i]), std::fabs (R[i]));
                    ms += cRms * (0.5f * (L[i] * L[i] + R[i] * R[i]) - ms);
                    const float dPk = aDb (pk), dRms = 10.0f * std::log10 (std::max (ms, 1e-12f)) + 3.0f;   // +3: un sinus fa el mateix en pic i RMS
                    const float det = lerp (dPk, dRms, rmsW);
                    const bool soroll = dRms > -60.0f;
                    // el nivell de referència segueix les parts fortes (puja en 0,3 s, baixa en 3 s)
                    if (soroll) { const float obj = std::clamp (dRms, -45.0f, -3.0f); nivell += (obj > nivell ? cNivA : cNivR) * (obj - nivell); }
                    const float sobre = det - (nivell + thrRel);
                    float gr = 0.0f;
                    if (2.0f * sobre > genoll) gr = -pend * sobre;
                    else if (2.0f * sobre > -genoll) { const float t = sobre + genoll * 0.5f; gr = -pend * t * t / (2.0f * genoll); }
                    // dues envolupants: la ràpida per als cops, la lenta per al que dura (release automàtic)
                    grR += (gr > grR ? cA : cRf) * (gr - grR);
                    grL += (gr > grL ? cAl : cRl) * (gr - grL);
                    const float g = std::max (grR, grL);
                    if (soroll) mitjaGr += cMitja * (g - mitjaGr);
                    makeup += cMk * (makeupObj - makeup);
                    const float lin = dB (makeup - g);
                    L[i] *= lin;
                    R[i] *= lin;
                    maxGr = std::max (maxGr, g);
                }
                return maxGr;
            }
        };
    }

    //==================================================================================================================
    struct OneKnob::Nucli
    {
        virtual ~Nucli() = default;
        virtual void prepara (double fs) = 0;
        virtual void buida() noexcept = 0;
        /** Transforma L i R (el so mullat). */
        virtual void processa (OneKnob& o, float* L, float* R, int n, const Temps& t) noexcept = 0;
        virtual int latencia() const noexcept { return 0; }
        virtual bool mixIntern() const noexcept { return false; }   // el DRIVE barreja per dins (amb oversampling)
        virtual bool cua() const noexcept { return false; }         // l'SPACE: en OFF, la cua continua
        /** Quanta part mullada (0..1) amb el Mix i el pom suavitzat (l'SPACE la fa créixer amb el pom). */
        virtual float mixEfectiu (float mix, float) const noexcept { return mix; }
        virtual void posaTempo (const std::atomic<double>*) noexcept {}
        virtual std::string resum (const OneKnob& o) const = 0;
        virtual int factorOs() const noexcept { return 1; }
    };

    namespace
    {
        using Nucli = OneKnob::Nucli;
        using Temps = OneKnob::Temps;
        std::string num (double x, int d)
        {
            char b[32];
            std::snprintf (b, sizeof b, "%.*f", d, x);
            std::string s = b;
            for (auto& c : s) if (c == '.') c = ',';
            return s;
        }
        std::string hz (double f) { return f >= 1000.0 ? num (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : num (f, 0) + " Hz"; }
        std::string db (double d) { return (d > 0.05 ? "+" : "") + num (d, 1) + " dB"; }
        int sel (const OneKnob& o, int p) { return (int) std::lround (o.valor (p)); }

        //==============================================================================================================
        // MiB PUMP
        struct NPump : Nucli
        {
            double fs = 48000.0;
            float g = 1.0f, kS = 0.5f;
            void prepara (double f) override { fs = f; buida(); }
            void buida() noexcept override { g = 1.0f; }
            static double negresDiv (int d) { static const double v[] = { 4.0, 2.0, 1.0, 0.5 }; return v[std::clamp (d, 0, 3)]; }
            /** Quant baixa (0..1) a la fase ph del cicle. a = fracció d'atac; r = fracció de retorn. */
            static float forma (int f, double ph, double a, double r) noexcept
            {
                if (ph < a) { const double s = std::sin (0.5 * pi * ph / a); return (float) (s * s); }
                const double u = (ph - a) / std::max (1e-6, (f == 1 ? 1.0 - a : r));
                if (u >= 1.0) return 0.0f;
                switch (f)
                {
                    case 1:  return (float) (0.5 * (1.0 + std::cos (pi * u)));                       // Suau
                    case 2:  return u < 0.45 ? 1.0f : (float) (0.5 * (1.0 + std::cos (pi * (u - 0.45) / 0.55)));   // Dur
                    case 3:  return (float) std::pow (1.0 - u, 3.2);                                 // Rebot
                    default: return (float) std::pow (1.0 - u, 2.0);                                 // Clàssic
                }
            }
            void temps (int div, int f, double bpm, double& a, double& r, double& cicle) const
            {
                cicle = negresDiv (div) * 60.0 / std::max (20.0, bpm);
                static const double atac[] = { 0.012, 0.009, 0.006, 0.004 };
                static const double retorn[] = { 0.65, 0.65, 0.38, 0.30 };
                a = std::min (0.25, atac[std::clamp (div, 0, 3)] / cicle);
                r = std::clamp (retorn[std::clamp (f, 0, 3)] / cicle, 0.18, f == 3 ? 0.6 : 0.85);
                if (f == 2) r = std::clamp (r, 0.35, 0.8);
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps& t) noexcept override
            {
                const int div = sel (o, numComuns), f = sel (o, numComuns + 1);
                const float cK = coef (40.0, fs), cG = coef (0.6, fs);
                double a, r, cicle;
                temps (div, f, t.bpm, a, r, cicle);
                const double len = negresDiv (div);
                float maxRed = 0.0f;
                double ph = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    kS += cK * (o.valor (Knob) * 0.01f - kS);
                    const float red = 30.0f * std::pow (std::max (0.0f, kS), 1.3f);
                    ph = fraccio ((t.negres - t.inici + i * t.pas) / len);
                    const float s = forma (f, ph, a, r);
                    const float gt = dB (-red * s);
                    g += cG * (gt - g);
                    L[i] *= g;
                    R[i] *= g;
                    maxRed = std::max (maxRed, -aDb (g));
                }
                auto& m = o.mesures();
                m.fase.store ((float) ph, std::memory_order_relaxed);
                m.reduccio.store (maxRed, std::memory_order_relaxed);
                m.activitat.store (1.0f - g, std::memory_order_relaxed);
                m.dada[0].store (30.0f * std::pow (kS, 1.3f), std::memory_order_relaxed);
                m.dada[1].store ((float) (a * cicle * 1000.0), std::memory_order_relaxed);
                m.dada[2].store ((float) ((f == 1 ? 1.0 - a : r) * cicle * 1000.0), std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                return "Bombeig fins a -" + num (m.dada[0].load(), 1) + " dB · atac " + num (m.dada[1].load(), 0) + " ms · retorn "
                       + num (m.dada[2].load(), 0) + " ms · al tempo de la cançó";
            }
        };

        //==============================================================================================================
        // MiB FILTER
        struct NFilter : Nucli
        {
            double fs = 48000.0;
            Svf lp[2][2], hp[2][2];   // [canal][etapa]
            float lpLog = 0, hpLog = 0, qS = 0.707f, obert = 0.0f, envE = 0.0f, envS = 0.0f, gProt = 1.0f;
            void prepara (double f) override { fs = f; buida(); lpLog = std::log2 (fMax()); hpLog = std::log2 (10.0f); }
            void buida() noexcept override { for (auto& c : lp) for (auto& s : c) s.reset(); for (auto& c : hp) for (auto& s : c) s.reset(); }
            float fMax() const { return (float) std::min (20000.0, fs * 0.45); }
            /** Les freqüències i la Q que demana el pom (sense suavitzar). «tancat»: 0 = filtre obert, 1 = del tot. */
            void objectiu (const OneKnob& o, float& fl, float& fh, float& q, float& tancat) const
            {
                const int mode = sel (o, numComuns), car = sel (o, numComuns + 2);
                const float k = std::clamp (o.valor (Knob) * 0.01f, 0.0f, 1.0f);
                float kl = 0.0f, kh = 0.0f;
                if (mode == 0) kl = k;
                else if (mode == 1) kh = k;
                else { const float d = k - 0.5f; if (d < -0.02f) kl = (-d - 0.02f) / 0.48f; else if (d > 0.02f) kh = (d - 0.02f) / 0.48f; }
                fl = fMax() * std::pow (110.0f / fMax(), std::pow (kl, 0.85f));
                fh = 10.0f * std::pow (7000.0f / 10.0f, std::pow (kh, 0.8f));
                if (kh > 0.0f) fh = std::max (fh, 18.0f);
                tancat = std::max (kl, kh);
                static const float qMax[] = { 0.95f, 2.0f, 4.6f };
                const float u = std::clamp ((tancat - 0.03f) / 0.5f, 0.0f, 1.0f);
                q = 0.707f + (qMax[std::clamp (car, 0, 2)] - 0.707f) * u * u * (3.0f - 2.0f * u);
                // protecció: als greus, la ressonància baixa (no retrunyi)
                const float fRes = kl >= kh ? fl : fh;
                q = 0.707f + (q - 0.707f) * std::clamp ((fRes - 60.0f) / 140.0f, 0.15f, 1.0f);
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const bool dos = sel (o, numComuns + 1) == 1;
                float fl, fh, q, tancat;
                objectiu (o, fl, fh, q, tancat);
                const float tL = std::log2 (fl), tH = std::log2 (fh);
                const float c = coef (35.0, fs), cq = coef (60.0, fs);
                const float cEa = coef (0.5, fs), cEr = coef (80.0, fs), cPa = coef (1.0, fs), cPr = coef (150.0, fs);
                const float piFs = (float) (pi / fs);
                for (int i = 0; i < n; ++i)
                {
                    lpLog += c * (tL - lpLog);
                    hpLog += c * (tH - hpLog);
                    qS += cq * (q - qS);
                    obert += c * ((tancat > 0.0f ? 1.0f : 0.0f) - obert);
                    const float gL = std::tan (piFs * std::min (std::exp2 (lpLog), fMax()));
                    const float gH = std::tan (piFs * std::exp2 (hpLog));
                    const float kRes = 1.0f / qS, kBw = 1.0f / 0.7071f;
                    float y2[2], e = 0.0f, o = 0.0f;
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const float sec = ch == 0 ? L[i] : R[i];
                        float y = sec, a, b;
                        if (dos) { lp[ch][0].tick (y, gL, kBw, a, b); y = a; }
                        lp[ch][1].tick (y, gL, kRes, a, b); y = a;
                        if (dos) { hp[ch][0].tick (y, gH, kBw, a, b); y = b; }
                        hp[ch][1].tick (y, gH, kRes, a, b); y = b;
                        y2[ch] = y;
                        e = std::max (e, std::fabs (sec));
                        o = std::max (o, std::fabs (y));
                    }
                    // protecció de la ressonància: la sortida no pot passar més de 6 dB per sobre de l'entrada
                    envE += (e > envE ? cEa : cEr) * (e - envE);
                    envS += (o > envS ? cEa : cEr) * (o - envS);
                    const float gT = envS > 2.0f * envE && envS > 1e-6f ? 2.0f * envE / envS : 1.0f;
                    gProt += (gT < gProt ? cPa : cPr) * (gT - gProt);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float* x = ch == 0 ? L : R;
                        const float sec = x[i];
                        const float y = satura (y2[ch] * gProt);
                        x[i] = sec + (y - sec) * std::min (1.0f, obert);
                    }
                }
                for (auto& cc : lp) for (auto& s : cc) s.flush();
                for (auto& cc : hp) for (auto& s : cc) s.flush();
                auto& m = o.mesures();
                m.activitat.store (tancat, std::memory_order_relaxed);
                m.dada[0].store (std::exp2 (lpLog), std::memory_order_relaxed);
                m.dada[1].store (std::exp2 (hpLog), std::memory_order_relaxed);
                m.dada[2].store (qS, std::memory_order_relaxed);
                m.reduccio.store (-aDb (gProt), std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                const int mode = sel (o, numComuns);
                const float fl = m.dada[0].load(), fh = m.dada[1].load();
                std::string s;
                if (fl < fMax() * 0.98f) s += "Passa-baix a " + hz (fl);
                if (fh > 19.0f) s += (s.empty() ? "" : " · ") + std::string ("Passa-alt a ") + hz (fh);
                if (s.empty()) s = mode == 2 ? "Al mig: el filtre no fa res" : "Filtre obert: no fa res";
                return s + " · ressonància " + num (m.dada[2].load(), 1);
            }
        };

        //==============================================================================================================
        // MiB COMPRESS
        struct Caracter { float rmsW, atacPoc, atacMolt, rel, ratioMax, genoll, rang; };
        const Caracter caracters[] = {
            { 0.85f, 30.0f, 14.0f, 260.0f, 3.5f, 12.0f, 22.0f },   // Suau
            { 0.40f, 9.0f, 3.0f, 120.0f, 5.0f, 8.0f, 26.0f },      // Veu
            { 0.25f, 40.0f, 20.0f, 90.0f, 6.0f, 6.0f, 24.0f },     // Punch
            { 0.90f, 30.0f, 10.0f, 300.0f, 2.5f, 10.0f, 16.0f },   // Glue
            { 0.30f, 10.0f, 1.5f, 70.0f, 10.0f, 6.0f, 32.0f },     // Contundent
        };
        struct NCompress : Nucli
        {
            double fs = 48000.0;
            Compressor c;
            float kS = 0.45f;
            void prepara (double f) override { fs = f; c.prepara (f); }
            void buida() noexcept override { c.buida(); }
            void valors (int car, float k, float& thr, float& ratio, float& atac, float& rel) const
            {
                const auto& x = caracters[std::clamp (car, 0, 4)];
                thr = 4.0f - x.rang * std::pow (k, 0.9f);
                ratio = 1.2f + (x.ratioMax - 1.2f) * std::pow (k, 1.1f);
                atac = lerp (x.atacPoc, x.atacMolt, k);
                rel = x.rel * (1.2f - 0.4f * k);
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const int car = sel (o, numComuns);
                kS += std::min (1.0f, (float) n * coef (60.0, fs)) * (o.valor (Knob) * 0.01f - kS);
                float thr, ratio, atac, rel;
                valors (car, kS, thr, ratio, atac, rel);
                const float gr = c.processa (L, R, n, thr, ratio, caracters[std::clamp (car, 0, 4)].genoll, atac, rel,
                                             caracters[std::clamp (car, 0, 4)].rmsW, 0.9f);
                auto& m = o.mesures();
                m.reduccio.store (gr, std::memory_order_relaxed);
                m.activitat.store (std::min (1.0f, gr / 12.0f), std::memory_order_relaxed);
                m.dada[0].store (ratio, std::memory_order_relaxed);
                m.dada[1].store (c.nivell + thr, std::memory_order_relaxed);
                m.dada[2].store (atac, std::memory_order_relaxed);
                m.dada[3].store (c.makeup, std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                return "Ratio " + num (m.dada[0].load(), 1) + ":1 · llindar " + num (m.dada[1].load(), 0) + " dB · atac " + num (m.dada[2].load(), 0)
                       + " ms · makeup " + db (m.dada[3].load());
            }
        };

        //==============================================================================================================
        // MiB SPACE (la Reverb de Mibase per dins)
        struct NSpace : Nucli
        {
            double fs = 48000.0;
            reverb::Reverb rv;
            float kS = -1.0f;
            int alg = -1;
            NSpace()
            {
                rv.posa (reverb::Mix, 100.0f);
                rv.posa (reverb::Qualitat, 2.0f);
                rv.posa (reverb::GreusMono, 1.0f);
                rv.posa (reverb::PreSync, 0.0f);
            }
            void prepara (double f) override { fs = f; rv.prepara (f, OneKnob::midaBloc); }
            void buida() noexcept override { rv.buida(); }
            void posaTempo (const std::atomic<double>* t) noexcept override { rv.posaTempo (t); }
            bool cua() const noexcept override { return true; }
            float mixEfectiu (float mix, float k) const noexcept override
            {
                return mix * (0.14f + 0.34f * k) * std::min (1.0f, k / 0.04f);
            }
            static int algDe (int e) { static const int a[] = { reverb::Hall, reverb::Plate, reverb::Chamber, reverb::Ambient }; return a[std::clamp (e, 0, 3)]; }
            void aplica (const OneKnob& o, float k) noexcept
            {
                const int e = sel (o, numComuns), to = sel (o, numComuns + 1);
                if (algDe (e) != alg)
                {
                    alg = algDe (e);
                    rv.posa (reverb::Alg, (float) alg);
                    // la mida va amb l'espai: moure-la mentre sona fa petits clics (les reflexions salten de mostra)
                    static const float mida[] = { 62.0f, 50.0f, 38.0f, 88.0f };
                    rv.posa (reverb::Size, mida[std::clamp (e, 0, 3)]);
                }
                static const float fDec[] = { 1.0f, 0.9f, 0.8f, 1.45f };
                static const float tall[] = { 7000.0f, 11500.0f, 16500.0f };
                static const float damp[] = { 14.0f, 0.0f, -14.0f };
                rv.posa (reverb::Decay, 0.3f * std::pow (25.0f, k) * fDec[std::clamp (e, 0, 3)]);
                rv.posa (reverb::PreDelay, 3.0f + 37.0f * k);
                rv.posa (reverb::Damping, std::clamp (52.0f - 22.0f * k + damp[std::clamp (to, 0, 2)], 0.0f, 100.0f));
                rv.posa (reverb::Diffusion, 62.0f + 33.0f * k);
                rv.posa (reverb::EarlyLate, 72.0f - 47.0f * k);
                rv.posa (reverb::Width, 85.0f + 30.0f * k);
                rv.posa (reverb::LowCut, 110.0f + 130.0f * k);
                rv.posa (reverb::HighCut, tall[std::clamp (to, 0, 2)] - 2500.0f * k);
                rv.posa (reverb::DecGreus, 0.85f - 0.3f * k);
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const float k = std::clamp (o.valor (Knob) * 0.01f, 0.0f, 1.0f);
                if (kS < 0.0f) kS = k;
                kS += std::min (1.0f, (float) n * coef (80.0, fs)) * (k - kS);
                aplica (o, kS);
                rv.processa (L, R, n);
                auto& m = o.mesures();
                m.activitat.store (kS, std::memory_order_relaxed);
                m.dada[0].store (rv.valor (reverb::Decay), std::memory_order_relaxed);
                m.dada[1].store (rv.valor (reverb::Size), std::memory_order_relaxed);
                m.dada[2].store (rv.valor (reverb::PreDelay), std::memory_order_relaxed);
                m.dada[3].store (rv.valor (reverb::LowCut), std::memory_order_relaxed);
                m.reduccio.store (0.0f, std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                return "Decay " + num (m.dada[0].load(), 1) + " s · mida " + num (m.dada[1].load(), 0) + " % · pre-delay " + num (m.dada[2].load(), 0)
                       + " ms · greus tallats a " + hz (m.dada[3].load());
            }
        };

        //==============================================================================================================
        // MiB FAT
        struct NFat : Nucli
        {
            double fs = 48000.0;
            Bq greu[2], cos[2], fang[2], harmLp[2];
            float dc[2] {}, dcX[2] {};
            float kS = 0.45f, gDin = 1.0f, adapt = 1.0f, envAdd = 0.0f, envTot = 0.0f, envGreu = 0.0f;
            int focus = -1;
            void prepara (double f) override { fs = f; focus = -1; buida(); }
            void buida() noexcept override
            {
                for (int c = 0; c < 2; ++c) { greu[c].reset(); cos[c].reset(); fang[c].reset(); harmLp[c].reset(); dc[c] = dcX[c] = 0.0f; }
                gDin = 1.0f; envAdd = envTot = envGreu = 0.0f;
            }
            struct Focus { float f0, cos, fang; };
            static const Focus& dades (int i)
            {
                static const Focus v[] = { { 70, 180, 380 }, { 58, 120, 420 }, { 120, 240, 500 }, { 150, 280, 520 }, { 90, 220, 450 } };
                return v[std::clamp (i, 0, 4)];
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const int fo = sel (o, numComuns);
                if (fo != focus)
                {
                    focus = fo;
                    const auto& d = dades (fo);
                    for (int c = 0; c < 2; ++c)
                    {
                        greu[c].lp (fs, d.f0 * 1.8, 0.707);
                        cos[c].bp (fs, d.cos, 0.9);
                        fang[c].bp (fs, d.fang, 1.2);
                        harmLp[c].lp (fs, 1400.0, 0.707);
                    }
                }
                const float cK = coef (40.0, fs), cEnvR = coef (20.0, fs), cTot = coef (300.0, fs);
                const float cA = coef (8.0, fs), cR = coef (150.0, fs), cAd = coef (400.0, fs);
                const float cDc = (float) std::exp (-2.0 * pi * 15.0 / fs);
                float maxRed = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    kS += cK * (o.valor (Knob) * 0.01f - kS);
                    const float aGreu = (dB (8.0f * kS) - 1.0f) * adapt, aCos = 0.55f * kS, aH = 0.6f * kS, aFang = 1.0f - dB (-2.5f * kS);
                    float add[2], x[2] = { L[i], R[i] }, greus[2];
                    for (int c = 0; c < 2; ++c)
                    {
                        const float lo = greu[c].tick (x[c]);
                        greus[c] = lo;
                        const float bo = cos[c].tick (x[c]);
                        // harmònics dels greus (asimètric: parells i senars), sense continu i sense aguts
                        const float v = 2.2f * lo;
                        float h = (std::tanh (v + 0.25f) - std::tanh (0.25f)) / 2.2f - lo * 0.94f;
                        const float hd = h - dcX[c] + cDc * dc[c];
                        dcX[c] = h; dc[c] = hd;
                        h = harmLp[c].tick (hd);
                        add[c] = aGreu * lo + aCos * bo + aH * 4.0f * h;
                        x[c] -= aFang * fang[c].tick (x[c]);
                    }
                    // control dinàmic: el que s'afegeix no pot passar del nivell del so sencer (no s'acumulen greus)
                    const float a2 = 0.5f * (add[0] * add[0] + add[1] * add[1]);
                    const float t2 = 0.5f * (L[i] * L[i] + R[i] * R[i]);
                    envAdd += cEnvR * (a2 - envAdd);
                    envTot += cTot * (t2 - envTot);
                    envGreu += cTot * (0.5f * (greus[0] * greus[0] + greus[1] * greus[1]) - envGreu);
                    const float lim = 1.6f * envTot;
                    const float gT = envAdd > lim && envAdd > 1e-12f ? std::pow (lim / envAdd, 0.35f) : 1.0f;
                    gDin += (gT < gDin ? cA : cR) * (gT - gDin);
                    // segons el material: si ja és molt greu (un baix), puja menys els greus
                    const float quota = envTot > 1e-10f ? envGreu / envTot : 0.0f;
                    adapt += cAd * (std::clamp ((1.15f - quota) / 0.45f, 0.6f, 1.0f) - adapt);
                    L[i] = x[0] + gDin * add[0];
                    R[i] = x[1] + gDin * add[1];
                    maxRed = std::max (maxRed, -aDb (gDin));
                }
                for (int c = 0; c < 2; ++c) { greu[c].flush(); cos[c].flush(); fang[c].flush(); harmLp[c].flush(); }
                auto& m = o.mesures();
                m.reduccio.store (maxRed, std::memory_order_relaxed);
                m.activitat.store (kS * gDin, std::memory_order_relaxed);
                m.dada[0].store (aDb (1.0f + (dB (8.0f * kS) - 1.0f) * adapt * gDin), std::memory_order_relaxed);
                m.dada[1].store (maxRed, std::memory_order_relaxed);
                m.dada[2].store (60.0f * kS, std::memory_order_relaxed);
                m.dada[3].store (dades (focus).f0, std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                return "Greus " + db (m.dada[0].load()) + " al voltant de " + hz (m.dada[3].load()) + " · harmònics " + num (m.dada[2].load(), 0)
                       + " % · control dinàmic -" + num (m.dada[1].load(), 1) + " dB";
            }
        };

        //==============================================================================================================
        // MiB BRIGHT
        struct NBright : Nucli
        {
            double fs = 48000.0;
            Bq pres[2], aire[2], sib[2], agut[2], exc1[2], exc2[2], veu[2];
            float kS = 0.45f, des = 1.0f, adapt = 1.0f, envSib = 0.0f, envTot = 0.0f, envAgut = 0.0f, envTotL = 0.0f, envVeu = 0.0f;
            int focus = -1;
            void prepara (double f) override { fs = f; focus = -1; buida(); }
            void buida() noexcept override
            {
                for (int c = 0; c < 2; ++c) { pres[c].reset(); aire[c].reset(); sib[c].reset(); agut[c].reset(); exc1[c].reset(); exc2[c].reset(); veu[c].reset(); }
                des = 1.0f; envSib = envTot = envAgut = envTotL = envVeu = 0.0f;
            }
            struct Focus { float pres, q, aire, sib, escala; };
            static const Focus& dades (int i)
            {
                static const Focus v[] = { { 4500, 0.9f, 11000, 7000, 1.0f }, { 3000, 0.8f, 9000, 6000, 1.0f },
                                           { 3500, 0.8f, 10500, 7000, 1.0f }, { 2500, 0.7f, 8000, 6500, 0.7f } };
                return v[std::clamp (i, 0, 3)];
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const int fo = sel (o, numComuns);
                if (fo != focus)
                {
                    focus = fo;
                    const auto& d = dades (fo);
                    for (int c = 0; c < 2; ++c)
                    {
                        pres[c].bp (fs, d.pres, d.q);
                        aire[c].hp (fs, d.aire, 0.707);
                        sib[c].bp (fs, d.sib, 2.0);
                        agut[c].hp (fs, 5000.0, 0.707);
                        exc1[c].hp (fs, 2800.0, 0.707);
                        exc2[c].hp (fs, 2800.0, 0.707);
                        veu[c].lp (fs, 2500.0, 0.707);
                    }
                }
                const float esc = dades (focus).escala;
                const float cK = coef (40.0, fs), cSibA = coef (2.0, fs), cSibR = coef (60.0, fs), cTot = coef (50.0, fs), cL = coef (400.0, fs);
                const float cDa = coef (3.0, fs), cDr = coef (90.0, fs);
                float maxDes = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    kS += cK * (o.valor (Knob) * 0.01f - kS);
                    float p[2], a[2], e[2], s2 = 0.0f, hf2 = 0.0f, v2 = 0.0f;
                    for (int c = 0; c < 2; ++c)
                    {
                        const float x = c == 0 ? L[i] : R[i];
                        p[c] = pres[c].tick (x);
                        a[c] = aire[c].tick (x);
                        const float s = sib[c].tick (x);
                        const float h = agut[c].tick (x);
                        const float vb = veu[c].tick (x);
                        v2 += 0.5f * vb * vb;
                        s2 += 0.5f * s * s;
                        hf2 += 0.5f * h * h;
                        const float ex = exc1[c].tick (x);
                        e[c] = exc2[c].tick (std::tanh (3.0f * ex) / 3.0f - ex * 0.9f);
                    }
                    const float t2 = 0.5f * (L[i] * L[i] + R[i] * R[i]);
                    envSib += (s2 > envSib ? cSibA : cSibR) * (s2 - envSib);
                    envTot += cTot * (t2 - envTot);
                    envVeu += cTot * (v2 - envVeu);
                    envAgut += cL * (hf2 - envAgut);
                    envTotL += cL * (t2 - envTotL);
                    // EQ dinàmica: quan hi ha una sibilant, el realç s'aparta
                    // la banda de les «s» comparada amb la del cos de la veu (per sota de 2,5 kHz)
                    const float rSib = std::sqrt (envSib / std::max (envVeu, 1e-10f));
                    const float dT = envSib < 1e-9f ? 1.0f : std::clamp (1.0f - (rSib - 0.18f) * 3.5f, 0.1f, 1.0f);
                    des += (dT < des ? cDa : cDr) * (dT - des);
                    // segons el material: un so apagat rep més; un de brillant, menys
                    const float rAgut = envTotL > 1e-10f ? std::sqrt (envAgut / envTotL) : 0.1f;
                    adapt += cL * (std::clamp (1.25f - (rAgut - 0.08f) * 3.2f, 0.5f, 1.25f) - adapt);
                    const float am = kS * adapt * esc;
                    const float gP = (dB (6.0f * am * (0.25f + 0.75f * des)) - 1.0f), gA = (dB (8.0f * am * des) - 1.0f), gE = 0.35f * am * des;
                    L[i] += gP * p[0] + gA * a[0] + gE * e[0];
                    R[i] += gP * p[1] + gA * a[1] + gE * e[1];
                    maxDes = std::max (maxDes, -aDb (des));
                }
                for (int c = 0; c < 2; ++c) { pres[c].flush(); aire[c].flush(); sib[c].flush(); agut[c].flush(); exc1[c].flush(); exc2[c].flush(); veu[c].flush(); }
                auto& m = o.mesures();
                m.reduccio.store (maxDes, std::memory_order_relaxed);
                m.activitat.store (kS * des, std::memory_order_relaxed);
                m.dada[0].store (6.0f * kS * adapt * esc, std::memory_order_relaxed);
                m.dada[1].store (8.0f * kS * adapt * esc, std::memory_order_relaxed);
                m.dada[2].store (maxDes, std::memory_order_relaxed);
                m.dada[3].store (adapt, std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                return "Presència " + db (m.dada[0].load()) + " · aire " + db (m.dada[1].load()) + " · s'aparta de les sibilàncies -"
                       + num (m.dada[2].load(), 1) + " dB";
            }
        };

        //==============================================================================================================
        // MiB DRIVE: oversampling x2 o x4 (el tria sol), el Mix es fa a la freqüència alta (sense fases estranyes).
        struct NDrive : Nucli
        {
            double fs = 48000.0;
            struct Cami
            {
                int N = 2;
                Bq up[2][4], dn[2][4], toG[2], toA[2];
                float dc[2] {}, dcX[2] {};
                float color = 999.0f;
                void prepara (double fs, int n)
                {
                    N = n;
                    static const double qs[] = { 0.5098, 0.6013, 0.9000, 2.5629 };   // Butterworth d'ordre 8
                    const double fsN = fs * N, tall = std::min (fs * 0.45, 20000.0);
                    for (int c = 0; c < 2; ++c)
                        for (int k = 0; k < 4; ++k) { up[c][k].lp (fsN, tall, qs[k]); dn[c][k].lp (fsN, tall, qs[k]); }
                    color = 999.0f;
                    buida();
                }
                void buida()
                {
                    for (int c = 0; c < 2; ++c)
                    {
                        for (auto& b : up[c]) b.reset();
                        for (auto& b : dn[c]) b.reset();
                        toG[c].reset(); toA[c].reset(); dc[c] = dcX[c] = 0.0f;
                    }
                }
                void posaColor (double fs, float col)
                {
                    if (std::fabs (col - color) < 0.5f) return;
                    color = col;
                    const double c = col / 100.0;
                    for (int k = 0; k < 2; ++k) { toG[k].prestatge (fs * N, 300.0, -4.5 * c, false); toA[k].prestatge (fs * N, 2500.0, 5.5 * c, true); }
                }
                void flush() { for (int c = 0; c < 2; ++c) { for (auto& b : up[c]) b.flush(); for (auto& b : dn[c]) b.flush(); toG[c].flush(); toA[c].flush(); } }
            };
            Cami camins[2];   // [0] = x2, [1] = x4
            Bq pre[2], mig[2];
            int actiu = 0, cap = -1, fosa = 0, llargFosa = 1, model = -1;
            float kS = 0.4f, mS = 1.0f, comp = 1.0f, adapt = 1.0f, drvAnt = -1.0f, bAnt = 0.0f;
            double sumaU = 0.0, sumaW = 0.0;
            void prepara (double f) override
            {
                fs = f;
                camins[0].prepara (f, 2);
                camins[1].prepara (f, 4);
                llargFosa = std::max (1, (int) (0.02 * f));
                model = -1;
                buida();
            }
            void buida() noexcept override
            {
                camins[0].buida(); camins[1].buida();
                for (int c = 0; c < 2; ++c) { pre[c].reset(); mig[c].reset(); }
                cap = -1; fosa = 0; adapt = 1.0f; drvAnt = -1.0f;
            }
            bool mixIntern() const noexcept override { return true; }
            int factorOs() const noexcept override { return camins[actiu].N; }
            static float maxDb (int m) { static const float v[] = { 24.0f, 30.0f, 30.0f, 38.0f, 46.0f }; return v[std::clamp (m, 0, 4)]; }
            static float corba (int m, float v, float b) noexcept
            {
                switch (m)
                {
                    case 0: return std::tanh (v);
                    case 1: return std::tanh (v + b) - std::tanh (b);
                    case 2: { auto f = [] (float z) { return z / (1.0f + std::fabs (z)); }; return 1.6f * (f (v + b) - f (b)); }
                    case 3: { auto f = [] (float z) { return z / std::pow (1.0f + std::pow (std::fabs (z), 3.0f), 1.0f / 3.0f); }; return f (v + b) - f (b); }
                    default:
                    {
                        const float s = std::tanh (1.6f * v + b) - std::tanh (b);
                        const float z = 2.5f * s;
                        return z / std::pow (1.0f + std::pow (std::fabs (z), 5.0f), 0.2f);
                    }
                }
            }
            /** El guany que torna un sinus de -18 dBFS al seu volum (la compensació, abans d'adaptar-la al material). */
            static float compEstatic (int m, float drv, float b) noexcept
            {
                const float A = 0.126f;
                double s2 = 0.0, w2 = 0.0, mitja = 0.0;
                float ws[24];
                for (int i = 0; i < 24; ++i)
                {
                    const float x = A * std::sin ((float) (2.0 * pi * (i + 0.5) / 24.0));
                    ws[i] = corba (m, x * drv, b);
                    mitja += ws[i] / 24.0;
                    s2 += x * x;
                }
                for (float w : ws) w2 += (w - mitja) * (w - mitja);
                return w2 > 1e-12 ? (float) std::sqrt (s2 / w2) : 1.0f;
            }
            inline float corre (Cami& c, int ch, float x, float drv, float b, float cmp, float m) noexcept
            {
                float y = 0.0f;
                const float cDc = 1.0f - (float) (2.0 * pi * 12.0 / (fs * c.N));
                for (int j = 0; j < c.N; ++j)
                {
                    float u = j == 0 ? x * (float) c.N : 0.0f;
                    for (auto& f : c.up[ch]) u = f.tick (u);
                    float w = corba (model, u * drv, b);
                    const float wd = w - c.dcX[ch] + cDc * c.dc[ch];
                    c.dcX[ch] = w; c.dc[ch] = wd;
                    w = c.toA[ch].tick (c.toG[ch].tick (wd));
                    sumaU += (double) u * u;
                    sumaW += (double) w * w;
                    float v = u + (w * cmp - u) * m;
                    for (auto& f : c.dn[ch]) v = f.tick (v);
                    y = v;
                }
                return y;
            }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const int md = sel (o, numComuns);
                if (md != model)
                {
                    model = md;
                    for (int c = 0; c < 2; ++c)
                    {
                        pre[c].hp (fs, 25.0, 0.707);
                        if (md >= 3) mig[c].pic (fs, 900.0, 0.7, md == 4 ? 7.0 : 4.0); else mig[c].pic (fs, 900.0, 0.7, 0.0);
                    }
                }
                kS += std::min (1.0f, (float) n * coef (50.0, fs)) * (o.valor (Knob) * 0.01f - kS);
                const float drvDb = kS * maxDb (md);
                const float drv = 0.5f * dB (drvDb);
                const float b = (o.valor (numComuns + 2) * 0.01f) * 0.6f + (md == 1 ? 0.15f : 0.0f);
                const float cmpT = compEstatic (md, drv, b) * adapt;
                const float mT = std::clamp (o.valor (Mix) * 0.01f, 0.0f, 1.0f) * std::min (1.0f, kS / 0.04f);
                camins[0].posaColor (fs, o.valor (numComuns + 1));
                camins[1].posaColor (fs, o.valor (numComuns + 1));
                // oversampling automàtic: x4 quan el drive és fort o el model és dur (amb histèresi i fosa)
                const bool vol4 = md >= 3 || kS > (actiu == 1 ? 0.35f : 0.45f);
                if (cap < 0 && (vol4 ? 1 : 0) != actiu) { cap = vol4 ? 1 : 0; camins[cap].buida(); fosa = 0; }
                const float cM = coef (30.0, fs);
                sumaU = sumaW = 0.0;
                if (drvAnt < 0.0f) { drvAnt = drv; bAnt = b; }
                const float d0 = drvAnt, b0 = bAnt;
                for (int i = 0; i < n; ++i)
                {
                    comp += cM * (cmpT - comp);
                    mS += cM * (mT - mS);
                    const float u = (float) (i + 1) / (float) n;   // el drive i la simetria es mouen mostra a mostra (cap salt entre trossos)
                    const float drvI = d0 + (drv - d0) * u, bI = b0 + (b - b0) * u;
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float* x = ch == 0 ? L : R;
                        const float in = mig[ch].tick (pre[ch].tick (x[i]));
                        float y = corre (camins[actiu], ch, in, drvI, bI, comp, mS);
                        if (cap >= 0)
                        {
                            const float y2 = corre (camins[cap], ch, in, drvI, bI, comp, mS);
                            const float a = (float) fosa / (float) llargFosa;
                            y = y + (y2 - y) * a;
                        }
                        x[i] = y;
                    }
                    if (cap >= 0 && ++fosa >= llargFosa) { actiu = cap; cap = -1; }
                }
                drvAnt = drv; bAnt = b;
                // adapta la compensació al material real (lent i limitat a ±6 dB)
                if (sumaU > 1e-6 * n && sumaW > 1e-12)
                {
                    const float real = (float) std::sqrt (sumaU / sumaW);
                    const float objectiu = std::clamp (real / std::max (1e-6f, compEstatic (md, drv, b)), 0.5f, 2.0f);
                    adapt += std::min (1.0f, (float) n * coef (800.0, fs)) * (objectiu - adapt);
                }
                camins[0].flush(); camins[1].flush();
                for (int c = 0; c < 2; ++c) { pre[c].flush(); mig[c].flush(); }
                auto& m = o.mesures();
                m.activitat.store (kS, std::memory_order_relaxed);
                m.dada[0].store (drvDb, std::memory_order_relaxed);
                m.dada[1].store ((float) camins[actiu].N, std::memory_order_relaxed);
                m.dada[2].store (aDb (comp), std::memory_order_relaxed);
                m.reduccio.store (0.0f, std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                return "Drive +" + num (m.dada[0].load(), 1) + " dB · oversampling x" + num (m.dada[1].load(), 0) + " · volum compensat "
                       + db (m.dada[2].load() + 6.0f);
            }
        };

        //==============================================================================================================
        // MiB LOUD: compressor suau + el Limitador de Mibase
        struct NLoud : Nucli
        {
            double fs = 48000.0;
            Compressor c;
            limitador::Limitador lim;
            float kS = -1.0f;
            NLoud()
            {
                lim.posa (limitador::TruePeak, 1.0f);
                lim.posa (limitador::Link, 100.0f);
                lim.posa (limitador::AutoRel, 1.0f);
                lim.posa (limitador::Igualat, 0.0f);
            }
            void prepara (double f) override { fs = f; c.prepara (f); lim.prepara (f, OneKnob::midaBloc); }
            void buida() noexcept override { c.buida(); lim.buida(); }
            int latencia() const noexcept override { return lim.latencia(); }
            void processa (OneKnob& o, float* L, float* R, int n, const Temps&) noexcept override
            {
                const int e = sel (o, numComuns);
                const float k = std::clamp (o.valor (Knob) * 0.01f, 0.0f, 1.0f);
                if (kS < 0.0f) kS = k;
                kS += std::min (1.0f, (float) n * coef (60.0, fs)) * (k - kS);
                static const float guanyMax[] = { 10.0f, 12.0f, 14.0f, 17.0f };
                static const float quantComp[] = { 0.3f, 0.5f, 0.8f, 1.0f };
                static const int estilLim[] = { limitador::Transparent, limitador::Punch, limitador::Modern, limitador::Agressiu };
                const float q = kS * quantComp[std::clamp (e, 0, 3)];
                const float gr = c.processa (L, R, n, 4.0f - 10.0f * q, 1.3f + 1.4f * q, 10.0f, e == 1 ? 25.0f : 12.0f, 160.0f, 0.8f, 0.7f);
                lim.posa (limitador::EstilP, (float) estilLim[std::clamp (e, 0, 3)]);
                lim.posa (limitador::Gain, guanyMax[std::clamp (e, 0, 3)] * kS);
                lim.posa (limitador::Ceiling, o.valor (numComuns + 1));
                lim.processa (L, R, n);
                const float rl = lim.mesures().reduccio.load (std::memory_order_relaxed);
                auto& m = o.mesures();
                m.reduccio.store (gr + rl, std::memory_order_relaxed);
                m.activitat.store (std::min (1.0f, (gr + rl) / 10.0f), std::memory_order_relaxed);
                m.dada[0].store (lim.valor (limitador::Gain), std::memory_order_relaxed);
                m.dada[1].store (gr, std::memory_order_relaxed);
                m.dada[2].store (rl, std::memory_order_relaxed);
                m.dada[3].store (lim.mesures().lufsCurt.load (std::memory_order_relaxed), std::memory_order_relaxed);
            }
            std::string resum (const OneKnob& o) const override
            {
                const auto& m = o.mesures();
                std::string s = "Guany +" + num (m.dada[0].load(), 1) + " dB · compressor -" + num (m.dada[1].load(), 1) + " dB · limitador -"
                                + num (m.dada[2].load(), 1) + " dB · sostre " + num (o.valor (numComuns + 1), 1) + " dB TP";
                if (m.dada[3].load() > -70.0f) s += " · " + num (m.dada[3].load(), 1) + " LUFS (3 s)";
                return s;
            }
        };

        std::unique_ptr<Nucli> creaNucli (int t)
        {
            switch (t)
            {
                case Pump: return std::make_unique<NPump>();
                case Filter: return std::make_unique<NFilter>();
                case Compress: return std::make_unique<NCompress>();
                case Space: return std::make_unique<NSpace>();
                case Fat: return std::make_unique<NFat>();
                case Bright: return std::make_unique<NBright>();
                case Drive: return std::make_unique<NDrive>();
                default: return std::make_unique<NLoud>();
            }
        }
    }

    //==================================================================================================================
    OneKnob::OneKnob (int t) : tip (std::clamp (t, 0, numTipus - 1)), nucli (creaNucli (tip))
    {
        const auto& ps = params (tip);
        for (size_t i = 0; i < par.size(); ++i) par[i].store (i < ps.size() ? ps[i].def : 0.0f);
        ctx = &ContextMusical::global();
        knobS = ps[Knob].def * 0.01f;
    }
    OneKnob::~OneKnob() = default;

    std::shared_ptr<OneKnob> crea (const std::string& id)
    {
        const int t = tipusPerId (id);
        return t >= 0 ? std::make_shared<OneKnob> (t) : nullptr;
    }

    void OneKnob::posaTempo (const std::atomic<double>* t) noexcept { tempo = t; nucli->posaTempo (t); }
    int OneKnob::oversamplingAra() const noexcept { return nucli->factorOs(); }

    void OneKnob::prepara (double f, int)
    {
        fs = f > 1000.0 ? f : 48000.0;
        nucli->prepara (fs);
        latInterna = std::max (0, nucli->latencia());
        secL.assign ((size_t) midaBloc, 0.0f);
        secR.assign ((size_t) midaBloc, 0.0f);
        int mida = 1;
        while (mida < latInterna + 1) mida <<= 1;
        retL.assign ((size_t) mida, 0.0f);
        retR.assign ((size_t) mida, 0.0f);
        posRet = 0;
        onS = on1 = valor (On) > 0.5f ? 1.0f : 0.0f;
        mixS = mix1 = teMix (tip) ? valor (Mix) * 0.01f : 1.0f;
        sortS = teSortida (tip) ? dB (valor (Sortida)) : 1.0f;
        knobS = valor (Knob) * 0.01f;
        rmsAcum = 0.0f;
        preparat = true;
    }

    void OneKnob::processa (float* L, float* R, int n) noexcept
    {
        if (! preparat || n <= 0) return;
        if (demanaBuidar.exchange (false))
        {
            nucli->buida();
            std::fill (retL.begin(), retL.end(), 0.0f);
            std::fill (retR.begin(), retR.end(), 0.0f);
        }
        // on és la cançó (com al BUMP: es calcula a cada bloc, no se suma; aturat, va lliure)
        Temps t;
        t.bpm = tempo != nullptr ? std::max (20.0, tempo->load (std::memory_order_relaxed)) : 120.0;
        double negres = negresLliure;
        t.sonant = ctx != nullptr && ctx->sonant.load (std::memory_order_relaxed);
        if (t.sonant)
        {
            const double s = ctx->segons.load (std::memory_order_relaxed);
            ContextMusical::TramTempo tr;
            if (ctx->tempoA (s, tr) && tr.tempo > 1.0)
            {
                t.bpm = tr.tempo;
                t.inici = tr.negres;
                negres = tr.negres + (s - tr.segons) * t.bpm / 60.0;
            }
            else negres = s * t.bpm / 60.0;
        }
        t.pas = t.bpm / 60.0 / fs;
        float pe = 0.0f;
        for (int i = 0; i < n; ++i) pe = std::max (pe, std::max (std::fabs (L[i]), std::fabs (R[i])));
        for (int a = 0; a < n; a += midaBloc)
        {
            const int m = std::min (midaBloc, n - a);
            Temps tt = t;
            tt.negres = negres + a * t.pas;
            processaTros (L + a, R + a, m, tt);
        }
        negresLliure = negres + n * t.pas;
        float ps = 0.0f;
        for (int i = 0; i < n; ++i) ps = std::max (ps, std::max (std::fabs (L[i]), std::fabs (R[i])));
        mes.entrada.store (std::max (pe, mes.entrada.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
        mes.sortida.store (std::max (ps, mes.sortida.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
        mes.rmsSortida.store (std::sqrt (rmsAcum), std::memory_order_relaxed);
        mes.on.store (onS, std::memory_order_relaxed);
        mes.blocs.fetch_add (1, std::memory_order_relaxed);
    }

    void OneKnob::processaTros (float* L, float* R, int n, const Temps& t) noexcept
    {
        // el so sec (retardat la latència de l'efecte, si en té)
        const int lat = latInterna;
        if (lat > 0)
        {
            const int mask = (int) retL.size() - 1;
            for (int i = 0; i < n; ++i)
            {
                retL[(size_t) posRet] = L[i];
                retR[(size_t) posRet] = R[i];
                const int r = (posRet - lat) & mask;
                secL[(size_t) i] = retL[(size_t) r];
                secR[(size_t) i] = retR[(size_t) r];
                posRet = (posRet + 1) & mask;
            }
        }
        else
        {
            std::copy (L, L + n, secL.begin());
            std::copy (R, R + n, secR.begin());
        }
        const float cOn = coef (7.0, fs), cMix = coef (15.0, fs), cK = coef (60.0, fs);
        const float onT = valor (On) > 0.5f ? 1.0f : 0.0f;
        const float mixT = teMix (tip) ? std::clamp (valor (Mix) * 0.01f, 0.0f, 1.0f) : 1.0f;
        const float sortT = teSortida (tip) ? dB (valor (Sortida)) : 1.0f;
        const float kT = std::clamp (valor (Knob) * 0.01f, 0.0f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            on1 += cOn * (onT - on1);
            onS += cOn * (on1 - onS);
            mix1 += cMix * (mixT - mix1);
            mixS += cMix * (mix1 - mixS);
            knobS += cK * (kT - knobS);
            onArr[(size_t) i] = onS;
            mixArr[(size_t) i] = nucli->mixEfectiu (mixS, knobS);
        }
        const bool cua = nucli->cua(), intern = nucli->mixIntern();
        if (cua)   // en OFF, a la reverb hi entra silenci, però la cua continua sonant
            for (int i = 0; i < n; ++i) { L[i] *= onArr[(size_t) i]; R[i] *= onArr[(size_t) i]; }
        nucli->processa (*this, L, R, n, t);
        const float cS = cMix;
        for (int i = 0; i < n; ++i)
        {
            sortS += cS * (sortT - sortS);
            const float on = onArr[(size_t) i], m = mixArr[(size_t) i];
            const float sL = secL[(size_t) i], sR = secR[(size_t) i];
            float yL, yR;
            if (cua)
            {
                const float gs = 1.0f - 0.35f * m * on;
                yL = sL * gs + L[i] * m;
                yR = sR * gs + R[i] * m;
            }
            else
            {
                const float w = intern ? on : m * on;
                yL = sL + (L[i] - sL) * w;
                yR = sR + (R[i] - sR) * w;
            }
            const float g = 1.0f + (sortS - 1.0f) * on;
            yL *= g;
            yR *= g;
            L[i] = std::isfinite (yL) ? yL : 0.0f;
            R[i] = std::isfinite (yR) ? yR : 0.0f;
            rmsAcum += 0.0005f * (0.5f * (L[i] * L[i] + R[i] * R[i]) - rmsAcum);
        }
        if (! std::isfinite (rmsAcum)) rmsAcum = 0.0f;
    }

    //==================================================================================================================
    float OneKnob::normal (int p, float v) const noexcept
    {
        const auto& ps = params (tip);
        if (p < 0 || p >= (int) ps.size()) return 0.0f;
        const auto& i = ps[(size_t) p];
        return i.mx > i.mn ? std::clamp ((v - i.mn) / (i.mx - i.mn), 0.0f, 1.0f) : 0.0f;
    }
    float OneKnob::deNormal (int p, float v01) const noexcept
    {
        const auto& ps = params (tip);
        if (p < 0 || p >= (int) ps.size()) return 0.0f;
        const auto& i = ps[(size_t) p];
        float v = i.mn + std::clamp (v01, 0.0f, 1.0f) * (i.mx - i.mn);
        if (i.enter) v = (float) std::lround (v);
        return v;
    }
    void OneKnob::posa (int p, float v) noexcept
    {
        const auto& ps = params (tip);
        if (p < 0 || p >= (int) ps.size() || ! std::isfinite (v)) return;
        const auto& i = ps[(size_t) p];
        v = std::clamp (v, i.mn, i.mx);
        if (i.enter) v = (float) std::lround (v);
        par[(size_t) p].store (v, std::memory_order_relaxed);
    }
    float OneKnob::valor (int p) const noexcept { return p >= 0 && p < maxParams ? par[(size_t) p].load (std::memory_order_relaxed) : 0.0f; }

    InfoParametre OneKnob::infoParametre (int i) const
    {
        const auto& ps = params (tip);
        if (i < 0 || i >= (int) ps.size()) return {};
        InfoParametre r;
        r.id = ps[(size_t) i].clau;
        r.nom = i == Knob ? std::string (etiquetaPom (tip)) : std::string (ps[(size_t) i].nom);
        r.automatitzable = (i != Mix || teMix (tip)) && (i != Sortida || teSortida (tip));
        if (! ps[(size_t) i].opcions.empty()) r.passos = (int) ps[(size_t) i].opcions.size();
        else if (ps[(size_t) i].enter) r.passos = (int) (ps[(size_t) i].mx - ps[(size_t) i].mn) + 1;
        return r;
    }
    void OneKnob::posaParametre (int i, float v01) noexcept { posa (i, deNormal (i, v01)); }
    float OneKnob::parametre (int i) const noexcept { return normal (i, valor (i)); }
    std::string OneKnob::textParametre (int i, float v01) const { return textValor (i, deNormal (i, v01)); }

    std::string OneKnob::textValor (int p, float v) const
    {
        const auto& ps = params (tip);
        if (p < 0 || p >= (int) ps.size()) return {};
        const auto& i = ps[(size_t) p];
        if (! i.opcions.empty()) return i.opcions[(size_t) std::clamp ((int) std::lround (v), 0, (int) i.opcions.size() - 1)];
        if (p == On) return v > 0.5f ? "ON" : "OFF";
        if (p == Sortida || std::string (i.clau) == "sostre") return db (v);
        if (std::string (i.clau) == "color") return (v > 0.5f ? "+" : "") + num (v, 0);
        return num (v, 0) + " %";
    }

    std::string OneKnob::resumViu() const
    {
        if (valor (On) < 0.5f) return "Apagat (OFF): el so passa sense l'efecte";
        if (mes.blocs.load (std::memory_order_relaxed) == 0) return "Quan hi passi so, aquí es veurà què fa el pom";
        return nucli->resum (*this);
    }

    std::string OneKnob::estat() const
    {
        const auto& ps = params (tip);
        std::string s = std::string ("mibase-oneknob=") + nomCurt (tip);
        char b[64];
        for (size_t i = 0; i < ps.size(); ++i) { std::snprintf (b, sizeof b, ";%s=%.6g", ps[i].clau, (double) valor ((int) i)); s += b; }
        return s;
    }

    void OneKnob::posaEstat (const std::string& s)
    {
        const std::string pre = std::string ("mibase-oneknob=") + nomCurt (tip);
        if (s.rfind (pre, 0) != 0 || (s.size() > pre.size() && s[pre.size()] != ';')) return;
        const auto& ps = params (tip);
        for (size_t i = 0; i < ps.size(); ++i) posa ((int) i, ps[i].def);
        size_t a = pre.size();
        while (a < s.size())
        {
            size_t b = s.find (';', a);
            if (b == std::string::npos) b = s.size();
            const auto parell = s.substr (a, b - a);
            const auto eq = parell.find ('=');
            if (eq != std::string::npos)
            {
                const auto clau = parell.substr (0, eq), val = parell.substr (eq + 1);
                for (size_t i = 0; i < ps.size(); ++i)
                    if (clau == ps[i].clau) posa ((int) i, (float) std::strtod (val.c_str(), nullptr));
            }
            a = b + 1;
        }
    }
}
