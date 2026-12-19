// 1.113: el Mode assaig (dades de la cançó, versions a una altra velocitat i el reproductor).
#include "mibase/Assaig.h"

#include "mibase/Elastic.h"
#include "mibase/LectorBaix.h"
#include "mibase/MotorEstudi.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace mibase::assaig
{
    namespace
    {
        const char* notesSost[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        /** Llegeix una nota al principi de «s» (C, C#, Db…) a partir de «i»; torna la classe de to o -1. */
        int llegeixNota (const std::string& s, size_t& i)
        {
            if (i >= s.size()) return -1;
            static const int base[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
            const char c = s[i];
            if (c < 'A' || c > 'G') return -1;
            int n = base[c - 'A'];
            ++i;
            if (i < s.size() && s[i] == '#') { ++n; ++i; }
            else if (i < s.size() && s[i] == 'b') { --n; ++i; }
            return (n + 12) % 12;
        }
        double tempsDeCompas (const Dades& d, double c)
        {
            if (d.compassos.size() < 2) return 0.0;
            const int k = (int) std::floor (c);
            if (k < 0) return d.compassos.front();
            if (k + 1 >= (int) d.compassos.size()) return d.compassos.back();
            return d.compassos[(size_t) k] + (c - k) * (d.compassos[(size_t) k + 1] - d.compassos[(size_t) k]);
        }
    }

    std::string ambSostinguts (const std::string& nom, int semitons)
    {
        std::string r;
        size_t i = 0;
        const int a = llegeixNota (nom, i);
        if (a < 0) return nom;
        r = notesSost[((a + semitons) % 12 + 12) % 12];
        const auto barra = nom.find ('/', i);
        r += nom.substr (i, barra == std::string::npos ? std::string::npos : barra - i);
        if (barra != std::string::npos)
        {
            size_t j = barra + 1;
            const int b = llegeixNota (nom, j);
            r += "/";
            r += b < 0 ? nom.substr (barra + 1) : std::string (notesSost[((b + semitons) % 12 + 12) % 12]) + nom.substr (j);
        }
        return r;
    }

    Dades deAnalisi (const lector::Analisi& a)
    {
        Dades d;
        if (! a.correcte) return d;
        d.correcte = true;
        d.durada = a.durada;
        d.bpm = a.bpm;
        d.compas = a.nomCompas;
        d.tempsPerCompas = a.tempsPerCompas;
        d.tonalitat = std::string (notesSost[((a.to % 12) + 12) % 12]) + (a.menor ? "m" : "");
        const int nc = a.numCompassos();
        for (int k = 0; k <= nc; ++k) d.compassos.push_back (lector::iniciDeCompas (a, k));
        for (const auto& x : a.acords)
            d.acords.push_back ({ tempsDeCompas (d, x.compas), tempsDeCompas (d, x.compas + x.durada), ambSostinguts (x.nom) });
        for (const auto& s : a.seccions)
            d.parts.push_back ({ tempsDeCompas (d, s.compasIni), tempsDeCompas (d, s.compasFi), s.nom, s.lletra });
        return d;
    }

    std::string aJson (const Dades& d)
    {
        nlohmann::json j;
        j["versio"] = 1;
        j["durada"] = d.durada; j["bpm"] = d.bpm; j["compas"] = d.compas; j["tempsPerCompas"] = d.tempsPerCompas;
        j["tonalitat"] = d.tonalitat; j["compassos"] = d.compassos;
        for (const auto& a : d.acords) j["acords"].push_back ({ a.ini, a.fi, a.nom });
        for (const auto& p : d.parts) j["parts"].push_back ({ p.ini, p.fi, p.nom, std::string (1, p.lletra) });
        return j.dump();
    }

    bool deJson (const std::string& s, Dades& d)
    {
        try
        {
            const auto j = nlohmann::json::parse (s);
            Dades x;
            x.durada = j.value ("durada", 0.0); x.bpm = j.value ("bpm", 0.0); x.compas = j.value ("compas", std::string ("4/4"));
            x.tempsPerCompas = j.value ("tempsPerCompas", 4); x.tonalitat = j.value ("tonalitat", std::string());
            x.compassos = j.value ("compassos", std::vector<double>());
            for (const auto& a : j.value ("acords", nlohmann::json::array())) x.acords.push_back ({ a[0].get<double>(), a[1].get<double>(), a[2].get<std::string>() });
            for (const auto& p : j.value ("parts", nlohmann::json::array()))
            {
                const auto l = p[3].get<std::string>();
                x.parts.push_back ({ p[0].get<double>(), p[1].get<double>(), p[2].get<std::string>(), l.empty() ? 'A' : l[0] });
            }
            x.correcte = x.durada > 0.0;
            d = std::move (x);
            return d.correcte;
        }
        catch (...) { return false; }
    }

    int compasA (const Dades& d, double t)
    {
        if (d.compassos.size() < 2 || t < d.compassos.front() || t >= d.compassos.back()) return -1;
        auto it = std::upper_bound (d.compassos.begin(), d.compassos.end(), t);
        return (int) (it - d.compassos.begin()) - 1;
    }

    const char* nomFont (int f)
    {
        static const char* n[] = { "Mescla", "Bateria", "Baix", "Veu", "La resta" };
        return n[std::clamp (f, 0, numFonts - 1)];
    }

    std::shared_ptr<const Versio> fesVersio (const Versio& o, double velocitat, int semitons, const std::function<bool (float)>& progres)
    {
        auto v = std::make_shared<Versio>();
        v->velocitat = std::clamp (velocitat, 0.25, 1.5);
        v->semitons = std::clamp (semitons, -12, 12);
        v->ritme = std::pow (2.0, v->semitons / 12.0);
        v->escala = v->ritme / v->velocitat;
        if (std::abs (v->escala - 1.0) < 1e-6)   // el mateix temps: els originals
        {
            v->so = o.so;
            return v;
        }
        int quants = 0, fets = 0;
        for (const auto& s : o.so) if (s != nullptr) ++quants;
        for (int f = 0; f < numFonts; ++f)
        {
            const auto& s = o.so[(size_t) f];
            if (s == nullptr || s->mida() < 16) continue;
            AudioPresa a;
            a.fs = s->fs;
            a.canals = s->R.empty() ? 1 : 2;
            a.longitud = (long long) s->mida();
            a.dades[0] = s->L;
            if (a.canals == 2) a.dades[1] = s->R;
            const double dur = a.durada();
            const std::vector<PuntWarp> w { { 0.0, 0.0 }, { dur, dur * v->escala } };
            const int mode = f == Bateria ? elastic::Ritme : (f == Veu ? elastic::Veu : elastic::General);
            const int base = fets;
            auto r = elastic::renderitza (a, w, mode, [&] (float p) { return ! progres || progres (((float) base + p) / (float) std::max (1, quants)); });
            if (r == nullptr) return nullptr;
            auto n = std::make_shared<So>();
            n->fs = r->fs;
            n->L = std::move (r->dades[0]);
            if (r->canals > 1) n->R = std::move (r->dades[1]);
            v->so[(size_t) f] = std::move (n);
            ++fets;
        }
        return v;
    }

    //==================================================================================================================
    Reproductor::Reproductor()
    {
        for (auto& g : guany) g.store (1.0f);
        gS.fill (1.0f);
    }

    void Reproductor::prepara (double fs) { fsSortida.store (fs > 1000.0 ? fs : 48000.0); }

    void Reproductor::posaVersio (std::shared_ptr<const Versio> ve)
    {
        const std::lock_guard<std::mutex> l (mutex);
        nova.store (ve.get(), std::memory_order_release);
        iViva = (iViva + 1) % (int) vives.size();   // les últimes es guarden vives: el fil d'àudio encara pot llegir-les
        vives[(size_t) iViva] = std::move (ve);
    }

    void Reproductor::llegeix (const Versio& ve, double tc, float g, float& oL, float& oR) const noexcept
    {
        if (g <= 0.0f) return;
        for (int f = 0; f < numFonts; ++f)
        {
            const auto* s = ve.so[(size_t) f].get();
            if (s == nullptr) continue;
            const bool hiHaStems = ve.so[Bateria] != nullptr;
            float w;
            if (f == Mescla) w = hiHaStems ? 1.0f - stemsS : 1.0f;
            else w = stemsS * gS[(size_t) f];
            if (w <= 1e-5f) continue;
            const double pos = tc * ve.escala * s->fs;
            const long long i = (long long) std::floor (pos);
            const long long n = (long long) s->mida();
            if (i < 1 || i + 2 >= n) continue;
            const float fr = (float) (pos - (double) i);
            auto cub = [&] (const std::vector<float>& x)   // Hermite de 4 punts
            {
                const float y0 = x[(size_t) i - 1], y1 = x[(size_t) i], y2 = x[(size_t) i + 1], y3 = x[(size_t) i + 2];
                const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                return ((c3 * fr + c2) * fr + c1) * fr + y1;
            };
            const float l = cub (s->L), r = s->R.empty() ? l : cub (s->R);
            oL += l * w * g;
            oR += r * w * g;
        }
    }

    void Reproductor::processa (float* L, float* R, int n) noexcept
    {
        if (const auto* nv = nova.exchange (nullptr, std::memory_order_acq_rel); nv != nullptr)
        {
            if (v != nullptr) { vAnt = v; tAnt = t; fosa = 0.0f; ambFosa = true; }
            v = nv;
        }
        if (v == nullptr) return;
        const double fsO = fsSortida.load (std::memory_order_relaxed);
        const bool vol = sona.load (std::memory_order_relaxed);
        if (demanaSalt.exchange (false))
        {
            if (vol && sonaS > 0.01f) { vAnt = v; tAnt = t; fosa = 0.0f; ambFosa = true; }
            t = std::max (0.0, salt.load());
        }
        if (! vol && sonaS < 1e-4f) { posAra.store (t, std::memory_order_relaxed); return; }
        // els instruments: si n'hi ha cap de tocat (i estan separats), sonen ells; si no, la mescla original
        bool tocats = false;
        for (int f = Bateria; f < numFonts; ++f) tocats = tocats || std::abs (guany[(size_t) f].load (std::memory_order_relaxed) - 1.0f) > 1e-3f;
        const float stemsT = (v->so[Bateria] != nullptr && tocats) ? 1.0f : 0.0f;
        const float c = 1.0f - std::exp (-1.0f / (0.02f * (float) fsO));      // 20 ms
        const float cF = 1.0f / (0.015f * (float) fsO);                         // fosa de 15 ms
        const double b0 = bucleIni.load (std::memory_order_relaxed), b1 = bucleFi.load (std::memory_order_relaxed);
        const bool bucle = b1 > b0 + 0.05;
        const float volT = volum.load (std::memory_order_relaxed);
        std::array<float, numFonts> gT;
        for (int f = 0; f < numFonts; ++f) gT[(size_t) f] = guany[(size_t) f].load (std::memory_order_relaxed);
        double durada = 0.0;
        if (const auto* m = v->so[Mescla].get(); m != nullptr && v->escala > 0.0) durada = (double) m->mida() / (m->fs * v->escala);
        float pl = 0.0f, pr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            sonaS += c * ((vol ? 1.0f : 0.0f) - sonaS);
            stemsS += c * (stemsT - stemsS);
            volS += c * (volT - volS);
            for (int f = 0; f < numFonts; ++f) gS[(size_t) f] += c * (gT[(size_t) f] - gS[(size_t) f]);
            float oL = 0.0f, oR = 0.0f;
            const float gNova = ambFosa ? fosa : 1.0f;
            llegeix (*v, t, gNova, oL, oR);
            if (ambFosa && vAnt != nullptr)
            {
                llegeix (*vAnt, tAnt, 1.0f - fosa, oL, oR);
                tAnt += vAnt->velocitat / fsO;
                fosa += cF;
                if (fosa >= 1.0f) { fosa = 1.0f; ambFosa = false; vAnt = nullptr; }
            }
            const float g = volS * sonaS;
            oL *= g; oR *= g;
            if (L != nullptr) L[i] += oL;
            if (R != nullptr) R[i] += oR;
            pl = std::max (pl, std::fabs (oL));
            pr = std::max (pr, std::fabs (oR));
            if (vol || sonaS > 1e-4f) t += v->velocitat / fsO;
            if (bucle && vol && t >= b1 && t - v->velocitat / fsO < b1)   // el bucle: torna a l'inici amb una fosa
            {
                vAnt = v; tAnt = t; fosa = 0.0f; ambFosa = true;
                t = b0;
            }
            if (durada > 0.0 && t >= durada && vol) { sona.store (false, std::memory_order_relaxed); }
        }
        if (durada > 0.0 && t > durada) t = durada;
        posAra.store (t, std::memory_order_relaxed);
        picL.store (std::max (pl, picL.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
        picR.store (std::max (pr, picR.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    }
}
