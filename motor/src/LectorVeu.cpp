#include "mibase/LectorVeu.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mibase::lector
{
    namespace
    {
        // YIN (com al baix, amb el llindar de la veu)
        double yin (const float* x, int w, double fs, double fMin, double fMax, double& claredat)
        {
            claredat = 1.0;
            const int tMin = std::max (2, (int) std::floor (fs / fMax)), tMax = std::min (w / 2, (int) std::ceil (fs / fMin));
            if (tMax <= tMin + 2) return 0.0;
            std::vector<double> d ((size_t) tMax + 2, 0.0);
            for (int tau = 1; tau <= tMax + 1; ++tau)
            {
                double s = 0.0;
                for (int i = 0; i < w - tMax - 1; ++i) { const double e = x[i] - x[i + tau]; s += e * e; }
                d[(size_t) tau] = s;
            }
            std::vector<double> dn ((size_t) tMax + 2, 1.0);
            double acum = 0.0;
            for (int tau = 1; tau <= tMax + 1; ++tau)
            {
                acum += d[(size_t) tau];
                dn[(size_t) tau] = acum > 0.0 ? d[(size_t) tau] * tau / acum : 1.0;
            }
            int t = -1;
            for (int tau = tMin; tau <= tMax; ++tau)
                if (dn[(size_t) tau] < 0.2)
                {
                    while (tau + 1 <= tMax && dn[(size_t) tau + 1] < dn[(size_t) tau]) ++tau;
                    t = tau;
                    break;
                }
            if (t < 0) return 0.0;
            claredat = dn[(size_t) t];
            double tf = t;
            if (t > 1 && t < tMax)
            {
                const double y0 = dn[(size_t) t - 1], y1 = dn[(size_t) t], y2 = dn[(size_t) t + 1];
                const double den = y0 - 2.0 * y1 + y2;
                if (std::abs (den) > 1e-12) tf = t + std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5);
            }
            return fs / tf;
        }

        size_t primerTemps (const Analisi& a)
        {
            size_t f = 0;
            while (f < a.temps.size() && a.temps[f] < a.iniciCompas - 1e-6) ++f;
            return f;
        }

        // On cau un instant: compàs i setzena (−1 si és fora dels compassos)
        bool posicioDe (const Analisi& a, size_t fase, double t, int& compas, int& setzena)
        {
            const auto& tp = a.temps;
            if (tp.size() < fase + 2 || t < tp[fase]) return false;
            const auto it = std::upper_bound (tp.begin() + (long) fase, tp.end(), t);
            const size_t i = (size_t) (it - tp.begin()) - 1;
            if (i + 1 >= tp.size()) return false;
            const double frac = (t - tp[i]) / std::max (1e-6, tp[i + 1] - tp[i]);
            const size_t temps = i - fase;
            const size_t N = (size_t) std::clamp (a.tempsPerCompas, 2, 4);   // 1.99
            compas = (int) (temps / N);
            setzena = (int) (temps % N) * 4 + std::clamp ((int) std::lround (frac * 4.0), 0, 4);
            if (setzena >= (int) N * 4) { setzena -= (int) N * 4; ++compas; }
            return compas < a.numCompassos();
        }

        double setzenaSegons (const Analisi& a)
        {
            return a.bpm > 0.0 ? 60.0 / a.bpm / 4.0 : 0.125;
        }
    }

    std::vector<NotaVeu> transcriuVeu (const float* x, size_t n, double fs, const Analisi& a)
    {
        std::vector<NotaVeu> r;
        if (x == nullptr || n == 0 || fs < 8000.0 || ! a.correcte) return r;
        double fsN = fs;
        const auto y = redueix (x, n, fs, fsN);   // ~11 kHz: n'hi ha prou per a la veu (fins a ~1 kHz de fonamental)
        const int w = std::max (64, (int) std::lround (0.04 * fsN));
        const int hop = std::max (1, (int) std::lround (0.01 * fsN));
        const int numF = (int) (y.size() / (size_t) hop);
        std::vector<float> niv ((size_t) numF, -200.0f);
        float mx = -200.0f;
        for (int f = 0; f < numF; ++f)
        {
            double s = 0.0;
            const int i0 = f * hop, i1 = std::min ((int) y.size(), i0 + w);
            for (int i = i0; i < i1; ++i) s += (double) y[(size_t) i] * y[(size_t) i];
            niv[(size_t) f] = (float) (10.0 * std::log10 (s / std::max (1, i1 - i0) + 1e-14));
            mx = std::max (mx, niv[(size_t) f]);
        }
        const float silenci = mx - 35.0f;
        // to (MIDI amb decimals) cada 10 ms; −1 si no n'hi ha
        std::vector<double> to ((size_t) numF, -1.0);
        for (int f = 0; f < numF; ++f)
        {
            if (niv[(size_t) f] < silenci || (size_t) (f * hop + w) >= y.size()) continue;
            double cl = 1.0;
            const double f0 = yin (&y[(size_t) f * hop], w, fsN, 75.0, 1000.0, cl);
            if (f0 <= 0.0) continue;
            const double m = 69.0 + 12.0 * std::log2 (f0 / 440.0);
            if (m >= 38.0 && m <= 86.0) to[(size_t) f] = m;
        }
        // mediana de 5 trames (treu els salts d'octava solts)
        std::vector<double> suau = to;
        for (int f = 2; f + 2 < numF; ++f)
        {
            std::vector<double> v;
            for (int k = -2; k <= 2; ++k) if (to[(size_t) (f + k)] >= 0.0) v.push_back (to[(size_t) (f + k)]);
            if (to[(size_t) f] < 0.0 || v.size() < 3) continue;
            std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
            suau[(size_t) f] = v[v.size() / 2];
        }
        // notes: trames seguides amb to, partides quan el to es mou més de 0,7 semitons de la nota que sona
        const double durMin = 0.07;
        int f = 0;
        while (f < numF)
        {
            if (suau[(size_t) f] < 0.0) { ++f; continue; }
            int g = f;
            std::vector<double> v { suau[(size_t) f] };
            double ref = suau[(size_t) f];
            while (g + 1 < numF && suau[(size_t) g + 1] >= 0.0 && std::abs (suau[(size_t) g + 1] - ref) < 0.7)
            {
                ++g;
                v.push_back (suau[(size_t) g]);
                std::vector<double> c = v;
                std::nth_element (c.begin(), c.begin() + (long) c.size() / 2, c.end());
                ref = c[c.size() / 2];
            }
            const double ini = (double) f * hop / fsN, fi = (double) (g + 1) * hop / fsN;
            if (fi - ini >= durMin)
            {
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                r.push_back ({ ini, fi, (int) std::lround (v[v.size() / 2]) });
            }
            f = g + 1;
        }
        // dues notes iguals separades per un forat molt curt (< 50 ms) són la mateixa
        std::vector<NotaVeu> j;
        for (auto& nt : r)
        {
            if (! j.empty() && j.back().midi == nt.midi && nt.ini - j.back().fi < 0.05) j.back().fi = nt.fi;
            else j.push_back (nt);
        }
        return j;
    }

    void EstadistiquesVeu::suma (const EstadistiquesVeu& o)
    {
        notes += o.notes;
        for (size_t i = 0; i < intervals.size(); ++i) intervals[i] += o.intervals[i];
        for (size_t i = 0; i < graus.size(); ++i) graus[i] += o.graus[i];
        for (size_t i = 0; i < posicio.size(); ++i) posicio[i] += o.posicio[i];
        for (size_t i = 0; i < registre.size(); ++i) registre[i] += o.registre[i];
        frases += o.frases;
        setzenesFrases += o.setzenesFrases;
        compassos += o.compassos;
        if (! o.buida()) { notaMin = std::min (notaMin, o.notaMin); notaMax = std::max (notaMax, o.notaMax); }
    }

    namespace
    {
        int total (const std::array<int, 25>& a) { int s = 0; for (int v : a) s += v; return s; }
    }

    double EstadistiquesVeu::repetides() const { const int t = total (intervals); return t > 0 ? (double) intervals[12] / t : 0.0; }
    double EstadistiquesVeu::graus12() const
    {
        const int t = total (intervals);
        return t > 0 ? (double) (intervals[10] + intervals[11] + intervals[13] + intervals[14]) / t : 0.0;
    }
    double EstadistiquesVeu::salts() const
    {
        const int t = total (intervals);
        int s = 0;
        for (int i = 0; i < 25; ++i) if (std::abs (i - 12) >= 5) s += intervals[(size_t) i];
        return t > 0 ? (double) s / t : 0.0;
    }
    double EstadistiquesVeu::contratemps() const
    {
        int t = 0, c = 0;
        for (int i = 0; i < 16; ++i) { t += posicio[(size_t) i]; if (i % 4) c += posicio[(size_t) i]; }
        return t > 0 ? (double) c / t : 0.0;
    }
    double EstadistiquesVeu::notesPerFrase() const { return frases > 0 ? (double) notes / frases : 0.0; }
    double EstadistiquesVeu::notesPerCompas() const { return compassos > 0 ? (double) notes / compassos : 0.0; }
    int EstadistiquesVeu::amplada() const
    {
        const int t = total (registre);
        if (t == 0) return 0;
        int a = 0, s = 0;
        while (a < 25 && s + registre[(size_t) a] <= t / 10) s += registre[(size_t) a++];
        int b = 24;
        s = 0;
        while (b > 0 && s + registre[(size_t) b] <= t / 10) s += registre[(size_t) b--];
        return std::max (0, b - a);
    }
    double EstadistiquesVeu::alcadaMitja() const
    {
        const int t = total (registre);
        if (t == 0) return 0.0;
        double s = 0.0;
        for (int i = 0; i < 25; ++i) s += (double) (i - 12) * registre[(size_t) i];
        return s / t;
    }

    std::map<std::string, EstadistiquesVeu> estadistiquesVeu (const std::vector<NotaVeu>& notes, const Analisi& a)
    {
        std::map<std::string, EstadistiquesVeu> r;
        if (notes.empty() || ! a.correcte) return r;
        const size_t fase = primerTemps (a);
        const double s16 = setzenaSegons (a);
        // la nota mitjana de la cançó (pesada per la durada): el registre de cada part va respecte d'aquesta
        double sp = 0.0, sd = 0.0;
        for (auto& nt : notes) { sp += nt.midi * (nt.fi - nt.ini); sd += nt.fi - nt.ini; }
        const int mitja = sd > 0.0 ? (int) std::lround (sp / sd) : 60;
        auto partDe = [&] (int compas) -> std::string
        {
            for (auto& s : a.seccions) if (compas >= s.compasIni && compas < s.compasFi) return s.nom;
            return "*";
        };
        std::map<std::string, std::vector<int>> compassosAmbVeu;
        const NotaVeu* anterior = nullptr;
        std::string partAnterior;
        for (auto& nt : notes)
        {
            int compas = 0, setz = 0;
            if (! posicioDe (a, fase, nt.ini, compas, setz)) { anterior = nullptr; continue; }
            const auto part = partDe (compas);
            auto& e = r[part];
            ++e.notes;
            e.notaMin = std::min (e.notaMin, nt.midi);
            e.notaMax = std::max (e.notaMax, nt.midi);
            ++e.posicio[(size_t) setz];
            const int dur16 = std::max (1, (int) std::lround ((nt.fi - nt.ini) / s16));
            e.graus[(size_t) (((nt.midi - a.to) % 12 + 12) % 12)] += dur16;
            e.registre[(size_t) std::clamp (nt.midi - mitja + 12, 0, 24)] += dur16;
            compassosAmbVeu[part].push_back (compas);
            // frases: un silenci d'un temps o més en comença una de nova
            const bool novaFrase = anterior == nullptr || nt.ini - anterior->fi >= 4.0 * s16 || part != partAnterior;
            if (novaFrase) ++e.frases;
            else ++e.intervals[(size_t) std::clamp (nt.midi - anterior->midi + 12, 0, 24)];
            e.setzenesFrases += dur16 + (novaFrase || anterior == nullptr ? 0 : std::max (0, (int) std::lround ((nt.ini - anterior->fi) / s16)));
            anterior = &nt;
            partAnterior = part;
        }
        for (auto& [part, v] : compassosAmbVeu)
        {
            std::sort (v.begin(), v.end());
            v.erase (std::unique (v.begin(), v.end()), v.end());
            r[part].compassos = (int) v.size();
        }
        return r;
    }

    std::string textVeu (const EstadistiquesVeu& e, bool tonMenor)
    {
        if (e.buida()) return {};
        // les tres notes de l'escala on més sona (en graus: 1, b3, 5…)
        static const char* majors[12] = { "1", "b2", "2", "b3", "3", "4", "#4", "5", "b6", "6", "b7", "7" };
        (void) tonMenor;
        std::vector<int> ordre (12);
        for (int i = 0; i < 12; ++i) ordre[(size_t) i] = i;
        std::stable_sort (ordre.begin(), ordre.end(), [&] (int x, int y) { return e.graus[(size_t) x] > e.graus[(size_t) y]; });
        std::string g;
        for (int i = 0; i < 3; ++i) if (e.graus[(size_t) ordre[(size_t) i]] > 0) g += std::string (g.empty() ? "" : " ") + majors[ordre[(size_t) i]];
        char t[300];
        std::snprintf (t, sizeof (t), "registre %d st (%+.0f) \xC2\xB7 repetides %.0f %%, 1-2 st %.0f %%, salts %.0f %% \xC2\xB7 contratemps %.0f %% \xC2\xB7 %.1f notes per frase \xC2\xB7 sona sobre %s",
                       e.amplada(), e.alcadaMitja(), 100.0 * e.repetides(), 100.0 * e.graus12(), 100.0 * e.salts(), 100.0 * e.contratemps(),
                       e.notesPerFrase(), g.c_str());
        return t;
    }
}
