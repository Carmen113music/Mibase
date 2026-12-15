#include "mibase/EditaEstructura.h"

#include <algorithm>
#include <cmath>

namespace mibase::estructura
{
    char lletraPer (const Parts& s, const std::string& nom, int excepte)
    {
        char nova = 'A';
        for (int k = 0; k < (int) s.size(); ++k)
        {
            if (k == excepte) continue;
            if (s[(size_t) k].nom == nom) return s[(size_t) k].lletra;
            nova = std::max (nova, (char) (s[(size_t) k].lletra + 1));
        }
        return nova;
    }

    void esborra (Parts& s, int i)
    {
        if (i < 0 || i >= (int) s.size() || s.size() < 2) return;
        if (i > 0) s[(size_t) i - 1].compasFi = s[(size_t) i].compasFi;
        else s[1].compasIni = s[0].compasIni;
        s.erase (s.begin() + i);
    }

    int crea (Parts& s, int ini, int fi, const std::string& nom)
    {
        if (fi <= ini) return -1;
        Parts r;
        for (auto& x : s)
        {
            if (x.compasFi <= ini || x.compasIni >= fi) { r.push_back (x); continue; }
            if (x.compasIni < ini) { auto a = x; a.compasFi = ini; r.push_back (a); }
            if (x.compasFi > fi) { auto b = x; b.compasIni = fi; r.push_back (b); }
        }
        lector::Seccio n;
        n.nom = nom;
        n.compasIni = ini;
        n.compasFi = fi;
        n.lletra = lletraPer (r, nom);
        r.push_back (n);
        std::sort (r.begin(), r.end(), [] (const lector::Seccio& a, const lector::Seccio& b) { return a.compasIni < b.compasIni; });
        s = std::move (r);
        for (int k = 0; k < (int) s.size(); ++k) if (s[(size_t) k].compasIni == ini && s[(size_t) k].nom == nom) return k;
        return -1;
    }

    void mouLimit (Parts& s, int i, int c)
    {
        if (i < 0 || i + 1 >= (int) s.size()) return;
        auto& a = s[(size_t) i];
        auto& b = s[(size_t) i + 1];
        const bool junts = a.compasFi == b.compasIni;
        const int nou = std::clamp (c, a.compasIni + 1, b.compasFi - 1);
        a.compasFi = nou;
        if (junts) b.compasIni = nou;
    }

    void reanomena (Parts& s, int i, const std::string& nom)
    {
        if (i < 0 || i >= (int) s.size()) return;
        s[(size_t) i].nom = nom;
        s[(size_t) i].lletra = lletraPer (s, nom, i);
    }

    int partDe (const Parts& s, int c)
    {
        for (int k = 0; k < (int) s.size(); ++k) if (c >= s[(size_t) k].compasIni && c < s[(size_t) k].compasFi) return k;
        return -1;
    }

    std::vector<double> compassosDe (const lector::DadesCanco& d, int desplacament, const std::vector<lector::AjustU>& ajustos)
    {
        // com reconstrueix(): els temps (amb els ajustos) i, a partir de l'u, de 4 en 4
        const auto r = lector::ambAjustos (d, desplacament, ajustos);
        const auto& T = r.escoltat.temps;
        std::vector<double> c;
        if (T.size() < 2) return c;
        const int fase = r.escoltat.fase;
        const size_t N = (size_t) std::clamp (d.escoltat.tempsPerCompas, 2, 4);   // 1.99
        for (size_t i = (size_t) fase; i < T.size(); i += N) c.push_back (T[i]);
        if (c.empty() || c.back() < T.back() - 1e-6) c.push_back (T.back());
        return c;
    }

    namespace
    {
        double distancia (const std::vector<double>& c, double t)
        {
            double m = 1e9;
            for (double x : c) m = std::min (m, std::abs (x - t));
            return m;
        }
    }

    void deBanderetes (const lector::DadesCanco& d, std::vector<double> b, int& desplacament, std::vector<lector::AjustU>& ajustos)
    {
        ajustos.clear();
        if (b.empty()) return;
        std::sort (b.begin(), b.end());
        // la primera: l'u de tota la cançó
        double millor = 1e9;
        const int N = std::clamp (d.escoltat.tempsPerCompas, 2, 4);   // 1.99
        for (int k = 0; k < N; ++k)
            if (const double dd = distancia (compassosDe (d, k, {}), b[0]); dd < millor - 1e-9) { millor = dd; desplacament = k; }
        // les altres: on no hi cau un u, es mou a partir d'aquí
        const double temps = d.escoltat.bpm > 0.0 ? 60.0 / d.escoltat.bpm : 0.5;
        for (size_t j = 1; j < b.size(); ++j)
        {
            const auto ara = compassosDe (d, desplacament, ajustos);
            if (distancia (ara, b[j]) < 0.35 * temps) continue;
            int triat = 0;
            double mm = 1e9;
            for (int dl : { -1, 1, 2 })
            {
                if (dl > N / 2 || -dl > (N - 1) / 2) continue;
                auto prova = ajustos;
                prova.push_back ({ b[j], dl });
                if (const double dd = distancia (compassosDe (d, desplacament, prova), b[j]); dd < mm) { mm = dd; triat = dl; }
            }
            ajustos.push_back ({ b[j], triat });
        }
        // 1.88: i cada bandereta, una àncora: l'u més proper hi queda exactament a sobre
        const auto c = compassosDe (d, desplacament, ajustos);
        for (double t : b)
        {
            if (c.empty()) break;
            double m = c.front();
            for (double x : c) if (std::abs (x - t) < std::abs (m - t)) m = x;
            lector::AjustU a;
            a.segons = m;
            a.cap = t;
            ajustos.push_back (a);
        }
    }

    void ambTempoFix (const lector::DadesCanco& d, int desplacament, std::vector<lector::AjustU>& ajustos, double bpm, double ref)
    {
        if (bpm < 20.0 || bpm > 400.0) return;
        ajustos.erase (std::remove_if (ajustos.begin(), ajustos.end(), [] (const lector::AjustU& a) { return a.cap >= 0.0; }), ajustos.end());
        const auto c = compassosDe (d, desplacament, ajustos);
        if (c.size() < 2) return;
        size_t kref = 0;
        for (size_t k = 1; k < c.size(); ++k) if (std::abs (c[k] - ref) < std::abs (c[kref] - ref)) kref = k;
        const double dur = 60.0 * std::clamp (d.escoltat.tempsPerCompas, 2, 4) / bpm;   // 1.99: de 4, 3 o 2 temps
        for (size_t k = 0; k < c.size(); ++k)
        {
            const double cap = ref + ((double) k - (double) kref) * dur;
            if (cap < 0.0) continue;
            lector::AjustU a;
            a.segons = c[k];
            a.cap = cap;
            ajustos.push_back (a);
        }
    }

    double bpmDeBanderetes (std::vector<double> b, double bpmAprox, int tempsPerCompas)
    {
        if (b.size() < 2 || bpmAprox <= 0.0) return 0.0;
        std::sort (b.begin(), b.end());
        const double dt = b.back() - b.front(), tc = 60.0 * std::clamp (tempsPerCompas, 2, 4);   // 1.99
        const int n = (int) std::lround (dt / (tc / bpmAprox));
        return n >= 1 && dt > 0.0 ? tc * n / dt : 0.0;
    }

    double bpmDeCompassos (const std::vector<double>& c, int tempsPerCompas)
    {
        const double tc = 60.0 * std::clamp (tempsPerCompas, 2, 4);   // 1.99
        return c.size() >= 2 && c.back() > c.front() ? tc * (double) (c.size() - 1) / (c.back() - c.front()) : 0.0;
    }

    Parts reubica (const Parts& s, const std::vector<double>& de, const std::vector<double>& a)
    {
        if (de.size() < 2 || a.size() < 2 || de == a) return s;
        auto aCompas = [&] (int k)
        {
            const double t = k < (int) de.size() ? de[(size_t) std::max (0, k)] : de.back();
            int m = 0;
            for (int j = 1; j < (int) a.size(); ++j) if (std::abs (a[(size_t) j] - t) < std::abs (a[(size_t) m] - t)) m = j;
            return m;
        };
        Parts r = s;
        for (auto& x : r) { x.compasIni = aCompas (x.compasIni); x.compasFi = aCompas (x.compasFi); }
        r.erase (std::remove_if (r.begin(), r.end(), [] (const lector::Seccio& x) { return x.compasFi <= x.compasIni; }), r.end());
        return r;
    }
}
