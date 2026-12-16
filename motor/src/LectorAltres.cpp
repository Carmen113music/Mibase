#include "mibase/LectorAltres.h"
#include "mibase/FFT.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace mibase::lector
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        constexpr int mida = 2048;           // 93 ms a 22 050 Hz: prou per separar les notes greus de la guitarra
        constexpr int midiMin = 38, midiMax = 90;
        constexpr int maxNotes = 6;
        constexpr int harmonics = 8;

        struct Pic { double f = 0.0, a = 0.0; };

        uint8_t codiDb (double rms)
        {
            const double db = 20.0 * std::log10 (rms + 1e-9);
            return (uint8_t) std::clamp ((int) std::lround ((db + 80.0) * 3.0), 0, 255);
        }

        double percentil (std::vector<double> v, double q)
        {
            v.erase (std::remove_if (v.begin(), v.end(), [] (double x) { return x <= 0.0; }), v.end());
            if (v.empty()) return 0.0;
            const size_t k = (size_t) (q * (double) (v.size() - 1));
            std::nth_element (v.begin(), v.begin() + (long) k, v.end());
            return v[k];
        }

        /** Les notes d'una trama: la que mana primer i, una per una, les que encara expliquen els pics que queden. */
        struct NotaTrama { int midi; double s; };
        std::vector<NotaTrama> notesDe (std::vector<Pic>& pics, double afin)
        {
            std::vector<NotaTrama> r;
            double s1 = 0.0;
            for (int volta = 0; volta < maxNotes; ++volta)
            {
                int millor = -1; double sMillor = 0.0;
                for (int m = midiMin; m <= midiMax; ++m)
                {
                    const double f0 = afin * std::pow (2.0, (m - 69) / 12.0);
                    double s = 0.0; int trobats = 0; bool baixos = false;
                    for (int h = 1; h <= harmonics; ++h)
                    {
                        const double fh = f0 * h;
                        double a = 0.0;
                        for (auto& p : pics)
                            if (std::abs (p.f / fh - 1.0) < 0.023) a = std::max (a, p.a);
                        if (a > 0.0) { s += a / std::pow ((double) h, 0.7); ++trobats; if (h <= 2) baixos = true; }
                    }
                    if (trobats >= 2 && baixos && s > sMillor) { sMillor = s; millor = m; }
                }
                if (millor < 0) break;
                if (volta == 0) s1 = sMillor;
                else if (sMillor < 0.3 * s1) break;
                r.push_back ({ millor, sMillor });
                // els pics que explica aquesta nota ja no compten per a les altres
                const double f0 = afin * std::pow (2.0, (millor - 69) / 12.0);
                for (auto& p : pics)
                    for (int h = 1; h <= harmonics; ++h)
                        if (std::abs (p.f / (f0 * h) - 1.0) < 0.023) { p.a = 0.0; break; }
            }
            return r;
        }
    }

    EscoltaAltres escoltaAltres (const float* x, size_t n, double fs, double afinacio)
    {
        EscoltaAltres e;
        if (x == nullptr || n == 0 || fs <= 0.0) return e;
        const double afin = afinacio > 400.0 && afinacio < 480.0 ? afinacio : 440.0;
        const size_t nT = (size_t) ((double) n / fs / tramaAltres) + 1;
        std::vector<float> fin ((size_t) mida);
        for (int i = 0; i < mida; ++i) fin[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / (mida - 1)));
        // el nivell de cada trama i el de referència (el que és fort en aquesta cançó)
        std::vector<double> rms (nT, 0.0);
        auto inici = [&] (size_t t) { return (long long) std::llround ((double) t * tramaAltres * fs) - mida / 2; };
        for (size_t t = 0; t < nT; ++t)
        {
            const long long i0 = inici (t);
            double s = 0.0;
            for (int i = 0; i < mida; ++i)
            {
                const long long j = i0 + i;
                if (j >= 0 && (size_t) j < n) s += (double) x[j] * x[j];
            }
            rms[t] = std::sqrt (s / mida);
        }
        const double ref = percentil (rms, 0.95);
        e.trames.assign (nT, TramaAltres {});
        if (ref <= 1e-6) return e;
        fft::FFT f (mida);
        std::vector<fft::C> buf ((size_t) mida);
        std::vector<double> mag ((size_t) mida / 2);
        std::vector<double> domina (nT, 0.0);
        const int kLo = (int) std::ceil (60.0 * mida / fs), kHi = std::min (mida / 2 - 2, (int) (4000.0 * mida / fs));
        for (size_t t = 0; t < nT; ++t)
        {
            auto& tr = e.trames[t];
            tr.nivell = codiDb (rms[t]);
            if (rms[t] < 0.08 * ref) continue;   // −22 dB del que és fort: calla
            const long long i0 = inici (t);
            for (int i = 0; i < mida; ++i)
            {
                const long long j = i0 + i;
                buf[(size_t) i] = { (j >= 0 && (size_t) j < n) ? x[j] * fin[(size_t) i] : 0.0f, 0.0f };
            }
            f.fa (buf.data(), false);
            double mx = 0.0;
            for (int k = 0; k < mida / 2; ++k)
            {
                mag[(size_t) k] = std::sqrt ((double) buf[(size_t) k].r * buf[(size_t) k].r + (double) buf[(size_t) k].i * buf[(size_t) k].i);
                if (k >= kLo && k <= kHi) mx = std::max (mx, mag[(size_t) k]);
            }
            if (mx <= 0.0) continue;
            std::vector<Pic> pics;
            for (int k = std::max (1, kLo); k <= kHi; ++k)
            {
                const double a = mag[(size_t) k];
                if (a < 0.01 * mx || a < mag[(size_t) k - 1] || a < mag[(size_t) k + 1]) continue;
                const double l0 = std::log (mag[(size_t) k - 1] + 1e-12), l1 = std::log (a + 1e-12), l2 = std::log (mag[(size_t) k + 1] + 1e-12);
                const double den = l0 - 2.0 * l1 + l2;
                const double d = den != 0.0 ? std::clamp (0.5 * (l0 - l2) / den, -0.5, 0.5) : 0.0;
                pics.push_back ({ (k + d) * fs / mida, std::exp (l1 - 0.25 * (l0 - l2) * d) });
            }
            if (pics.size() > 60)
            {
                std::nth_element (pics.begin(), pics.begin() + 59, pics.end(), [] (const Pic& a, const Pic& b) { return a.a > b.a; });
                pics.resize (60);
            }
            const auto nt = notesDe (pics, afin);
            if (nt.empty()) continue;
            // la força de cada nota diferent (sense octaves)
            std::array<double, 12> forca {};
            for (auto& q : nt) forca[(size_t) (q.midi % 12)] = std::max (forca[(size_t) (q.midi % 12)], q.s);
            // un powerchord distorsionat fa sonar notes fantasma (la suma de la fonamental i la quinta cau a prop de la
            // tercera major): si hi ha una quinta, les notes molt més fluixes que totes dues no compten
            {
                double llindar = 0.0;
                for (int k = 0; k < 12; ++k)
                    if (forca[(size_t) k] > 0.0 && forca[(size_t) ((k + 7) % 12)] > 0.0)
                        llindar = std::max (llindar, 0.6 * std::min (forca[(size_t) k], forca[(size_t) ((k + 7) % 12)]));
                for (auto& v : forca) if (v < llindar) v = 0.0;
            }
            int pcs = 0; std::array<bool, 12> hi {};
            for (int k = 0; k < 12; ++k) if (forca[(size_t) k] > 0.0) { hi[(size_t) k] = true; ++pcs; }
            tr.notes = (uint8_t) std::min (pcs, maxNotes);
            tr.midi = (int8_t) nt[0].midi;
            if (pcs == 2)
            {
                // les dues notes diferents: si fan una quinta, mana la fonamental (la de sota de la quinta)
                int a = -1, b = -1;
                for (int k = 0; k < 12; ++k) if (hi[(size_t) k]) { if (a < 0) a = k; else b = k; }
                const int d = (b - a + 12) % 12;
                if (d == 7 || d == 5)
                {
                    tr.quinta = true;
                    const int arrel = d == 7 ? a : b;
                    int m = 127;
                    for (auto& q : nt) if (q.midi % 12 == arrel) m = std::min (m, q.midi);
                    tr.midi = (int8_t) m;
                }
            }
            domina[t] = nt.size() > 1 ? 1.0 - nt[1].s / nt[0].s : 1.0;
        }
        // la línia d'un sol instrument: trames d'una nota (o d'una quinta) seguides amb la mateixa nota; un cop nou
        // (el nivell puja 6 dB) comença una nota nova
        size_t t = 0;
        while (t < nT)
        {
            const auto& a = e.trames[t];
            if (a.notes == 0 || a.notes > 2 || a.midi < 0 || (a.notes == 2 && ! a.quinta)) { ++t; continue; }
            size_t u = t + 1;
            double dom = domina[t];
            while (u < nT)
            {
                const auto& b = e.trames[u];
                const bool igual = b.notes > 0 && b.notes <= 2 && b.midi == a.midi;
                const bool cop = (int) b.nivell >= (int) e.trames[u - 1].nivell + 18;
                if (! igual || cop) break;
                dom += domina[u];
                ++u;
            }
            if (u - t >= 2)
                e.notes.push_back ({ (double) t * tramaAltres, (double) u * tramaAltres, a.midi,
                                     (uint8_t) std::clamp ((int) std::lround (255.0 * dom / (double) (u - t)), 0, 255) });
            t = u;
        }
        return e;
    }

    const char* nomPaper (char p)
    {
        switch (p)
        {
            case paperCalla:     return "Calla";
            case paperRasgueig:  return "Rasgueig";
            case paperSostingut: return "Sostingut";
            case paperArpegi:    return "Arpegi";
            case paperRiff:      return "Riff";
            case paperPower:     return "Riff de powerchords";
            case paperLead:      return "Lead";
            default:             return "";
        }
    }

    char paperAltres (const EscoltaAltres& e, const std::vector<NotaBaix>& baix,
                      double ini, double fi, int temps)
    {
        if (e.buida() || fi <= ini || temps <= 0) return 0;
        const size_t a = (size_t) std::max (0.0, std::ceil (ini / tramaAltres)), b = std::min (e.trames.size(), (size_t) (fi / tramaAltres));
        if (b <= a + 4) return 0;
        int act = 0, mono = 0, quinta = 0;
        for (size_t t = a; t < b; ++t)
        {
            const auto& tr = e.trames[t];
            if (tr.notes == 0) continue;
            ++act;
            if (tr.notes == 1 || tr.quinta) ++mono;
            if (tr.quinta) ++quinta;
        }
        const double total = (double) (b - a);
        if (act < 0.3 * total) return paperCalla;
        const double escala = 4.0 / temps;   // tot es compta com si el compàs fos de 4 temps
        // com fluctua el nivell (dB per trama: un pad gairebé no es mou) i quantes vegades canvia la nota que mana
        // (només si la nova aguanta tres trames: en un arpegi canvia a cada nota; en un rasgueig, poc)
        double fluctua = 0.0; int nf = 0, canvis = 0, ant = -1, cand = -1, dur = 0;
        for (size_t t = a; t < b; ++t)
        {
            const auto& tr = e.trames[t];
            if (t > a && tr.notes > 0 && e.trames[t - 1].notes > 0) { fluctua += std::abs ((int) tr.nivell - (int) e.trames[t - 1].nivell) / 3.0; ++nf; }
            if (tr.midi < 0) continue;
            const int m = tr.midi % 12;
            if (m == cand) ++dur; else { cand = m; dur = 1; }
            if (dur == 3 && cand != ant) { if (ant >= 0) ++canvis; ant = cand; }
        }
        if (nf > 0) fluctua /= nf;
        if (mono >= 0.6 * act)
        {
            // una sola línia: riff (greu, repetit o doblant el baix), powerchords o lead (agut i cantat)
            std::vector<int> m;
            int dobla = 0;
            for (auto& nt : e.notes)
            {
                if (nt.fi <= ini || nt.ini >= fi) continue;
                m.push_back (nt.midi);
                const double mig = 0.5 * (nt.ini + nt.fi);
                for (auto& bx : baix) if (bx.ini <= mig && bx.fi > mig) { if ((bx.midi - nt.midi) % 12 == 0) ++dobla; break; }
            }
            if (quinta >= 0.35 * act) return paperPower;
            if (m.empty()) return fluctua < 0.3 ? paperSostingut : paperRasgueig;
            std::nth_element (m.begin(), m.begin() + (long) (m.size() / 2), m.end());
            const int mitjana = m[m.size() / 2];
            const double perCompas = (double) m.size() * escala;
            if (! baix.empty() && dobla >= (int) (0.5 * (double) m.size() + 0.5)) return paperRiff;
            if (mitjana < 60) return paperRiff;
            if (perCompas >= 6.0 && mitjana < 67) return paperRiff;
            return paperLead;
        }
        // acords
        if (fluctua < 0.3) return paperSostingut;
        if ((double) canvis * escala >= 4.0) return paperArpegi;
        return paperRasgueig;
    }

    void posaPapers (std::vector<CompasPresencia>& mapa, const EscoltaAltres& e, const std::vector<NotaBaix>& baix, const std::vector<double>& temps, int t0, int tempsPerCompas)
    {
        if (e.buida()) return;
        const int tpc = std::max (1, tempsPerCompas);
        for (size_t k = 0; k < mapa.size(); ++k)
        {
            auto& c = mapa[k];
            c.paper = 0;
            if (! c.valid) continue;
            const long long i = (long long) t0 + (long long) k * tpc, j = i + tpc;
            if (i < 0 || j >= (long long) temps.size()) continue;
            c.paper = paperAltres (e, baix, temps[(size_t) i], temps[(size_t) j], tpc);
            // si el mapa diu que l'acompanyament no hi toca, calla (el paper només val si se sent)
            const int ac = c.acompanyament();
            if (ac >= 0 && ac <= 1 && c.paper != 0) c.paper = paperCalla;
        }
    }

    void PapersPart::afegeix (char p)
    {
        switch (p)
        {
            case paperCalla:     ++calla; break;
            case paperRasgueig:  ++rasgueig; break;
            case paperSostingut: ++sostingut; break;
            case paperArpegi:    ++arpegi; break;
            case paperRiff:      ++riff; break;
            case paperPower:     ++power; break;
            case paperLead:      ++lead; break;
            default: return;
        }
        ++compassos;
    }
    void PapersPart::suma (const PapersPart& o)
    {
        compassos += o.compassos; calla += o.calla; rasgueig += o.rasgueig; sostingut += o.sostingut;
        arpegi += o.arpegi; riff += o.riff; power += o.power; lead += o.lead;
    }
    int PapersPart::de (char p) const
    {
        switch (p)
        {
            case paperCalla:     return calla;
            case paperRasgueig:  return rasgueig;
            case paperSostingut: return sostingut;
            case paperArpegi:    return arpegi;
            case paperRiff:      return riff;
            case paperPower:     return power;
            case paperLead:      return lead;
            default:             return 0;
        }
    }

    PapersPart papersDe (const std::vector<CompasPresencia>& mapa, int ini, int fi)
    {
        PapersPart r;
        for (int k = std::max (0, ini); k < fi && k < (int) mapa.size(); ++k)
            if (mapa[(size_t) k].valid) r.afegeix (mapa[(size_t) k].paper);
        return r;
    }

    std::vector<std::string> etiquetesAltres (const std::vector<CompasPresencia>& mapa)
    {
        const auto p = papersDe (mapa, 0, (int) mapa.size());
        const int sonen = p.compassos - p.calla;
        std::vector<std::string> r;
        if (sonen < 8) return r;
        auto part = [&] (int x) { return (double) x / sonen; };
        if (part (p.riff + p.power) >= 0.25) r.push_back ("riff");
        if (part (p.power) >= 0.2) r.push_back ("powerchords");
        if (part (p.arpegi) >= 0.25) r.push_back ("arpegis");
        if (part (p.sostingut) >= 0.35) r.push_back ("pads");
        if (part (p.lead) >= 0.2) r.push_back ("lead");
        return r;
    }
}
