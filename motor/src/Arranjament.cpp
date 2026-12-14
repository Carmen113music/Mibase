// 1.96: l'arranjament après de les teves cançons (vegeu Arranjament.h).

#include "mibase/Arranjament.h"
#include "mibase/LectorBaix.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace mibase::arranjament
{
    namespace
    {
        int copsBateria (const lector::Graella& g)
        {
            int n = 0;
            for (auto& c : g) for (auto v : c) n += v > 0;
            return n;
        }
        int notesBaix (const lector::CompasBaix& b)
        {
            int n = 0;
            for (auto v : b.nota) n += v >= 0;
            return n;
        }
        struct Tros { std::string nom; int ini = 0, fi = 0; };
    }

    std::string clau (const std::string& nom, int ordre, bool ultima)
    {
        if (ordre <= 0) return nom + "|*";
        if (ultima) return nom + "|U";
        return nom + (ordre == 1 ? "|1" : "|2");
    }

    std::vector<Seccio> analitza (const cancons::Fitxa& f)
    {
        std::vector<Seccio> res;
        if (! f.analitzada || f.seccions.empty()) return res;
        // les parts, sense els trossets i amb les seguides del mateix nom juntes (com l'estructura del Creador)
        std::vector<Tros> tr;
        for (auto& s : f.seccions)
        {
            if (s.compasFi - s.compasIni <= 2) continue;
            if (! tr.empty() && tr.back().nom == s.nom && s.compasIni - tr.back().fi <= 2) tr.back().fi = s.compasFi;
            else tr.push_back ({ s.nom, s.compasIni, s.compasFi });
        }
        if (tr.empty()) return res;
        const auto bat = f.bateria.empty() ? std::vector<lector::Graella>() : lector::bateriaNeta (f.bateria);
        const auto& baix = f.baix;
        auto batActiu = [&] (int k) { return k >= 0 && k < (int) bat.size() && copsBateria (bat[(size_t) k]) >= 3; };
        auto baixActiu = [&] (int k) { return k >= 0 && k < (int) baix.size() && notesBaix (baix[(size_t) k]) >= 3; };
        // 1.97: la veu i l'acompanyament, del mapa (només els compassos separats de debò)
        const auto& pr = f.presencia;
        auto sapMapa = [&] (int k) { return k >= 0 && k < (int) pr.size() && pr[(size_t) k].valid; };
        auto veuActiva = [&] (int k)
        {
            if (! sapMapa (k) || ! pr[(size_t) k].toca (lector::PVeu)) return false;
            // la veu que només s'avança a la part següent (les notes d'entrada) no canta en aquesta part
            if (sapMapa (k + 1))
                if (const int s0 = lector::anticipacioVeu (pr[(size_t) k], pr[(size_t) k + 1]); s0 > 0 && (pr[(size_t) k].veu & ((1u << s0) - 1u)) == 0)
                    return false;
            return true;
        };
        auto acordsActius = [&] (int k) { return sapMapa (k) && pr[(size_t) k].acompanyament() >= 1; };
        auto partAlMapa = [&] (int a, int b) { if (pr.empty()) return false; for (int k = a; k < b; ++k) if (! sapMapa (k)) return false; return true; };
        auto energia = [&] (int a, int b)   // mitjana de [a, b)
        {
            double s = 0.0; int n = 0;
            for (int k = std::max (0, a); k < b && k < (int) f.energia.size(); ++k) { s += f.energia[(size_t) k]; ++n; }
            return n > 0 ? s / n : -1.0;
        };
        auto caixes = [&] (int a, int b)
        {
            int n = 0;
            for (int k = std::max (0, a); k < b && k < (int) bat.size(); ++k) for (auto v : bat[(size_t) k][lector::Caixa]) n += v > 0;
            return n;
        };
        // quantes n'hi ha de cada nom (per saber quina és l'última)
        std::map<std::string, int> total, vistes;
        for (auto& t : tr) ++total[t.nom];
        // la força de cada part: l'energia (respecte de la resta de la cançó) i, si hi ha la bateria, quants cops toca
        std::vector<double> e (tr.size(), -1.0), d (tr.size(), -1.0);
        double eMin = 1e9, eMax = -1e9, dMax = 0.0;
        for (size_t i = 0; i < tr.size(); ++i)
        {
            e[i] = energia (tr[i].ini, tr[i].fi);
            if (e[i] >= 0.0) { eMin = std::min (eMin, e[i]); eMax = std::max (eMax, e[i]); }
            if (tr[i].fi <= (int) bat.size())
            {
                double s = 0.0;
                for (int k = tr[i].ini; k < tr[i].fi; ++k) s += copsBateria (bat[(size_t) k]);
                d[i] = s / std::max (1, tr[i].fi - tr[i].ini);
                dMax = std::max (dMax, d[i]);
            }
        }
        for (size_t i = 0; i < tr.size(); ++i)
        {
            const auto& t = tr[i];
            Seccio s;
            s.nom = t.nom;
            s.ordre = ++vistes[t.nom];
            s.ultima = total[t.nom] >= 2 && s.ordre == total[t.nom];
            s.compassos = t.fi - t.ini;
            const int n = s.compassos;
            if (e[i] >= 0.0)
            {
                double sc = eMax - eMin > 0.05 ? (e[i] - eMin) / (eMax - eMin) : 0.5;
                if (d[i] >= 0.0 && dMax > 0.0) sc = 0.65 * sc + 0.35 * (d[i] / dMax);
                s.nivell = sc < 0.25 ? 0 : sc < 0.5 ? 1 : sc < 0.8 ? 2 : 3;
            }
            s.dades[0] = t.fi <= (int) bat.size();
            s.dades[1] = t.fi <= (int) baix.size();
            s.dades[InsVeu] = s.dades[InsAcords] = partAlMapa (t.ini, t.fi);
            for (int ins = 0; ins < numIns; ++ins)
            {
                if (! s.dades[(size_t) ins]) continue;
                auto actiu = [&] (int k) { return ins == InsBateria ? batActiu (k) : ins == InsBaix ? baixActiu (k) : ins == InsVeu ? veuActiva (k) : acordsActius (k); };
                int a = 0;
                while (a < n && ! actiu (t.ini + a)) ++a;
                s.entra[(size_t) ins] = a;
                if (a < n)
                {
                    int z = 0;
                    while (z < n - a && ! actiu (t.fi - 1 - z)) ++z;
                    s.surt[(size_t) ins] = z >= 2 ? z : 0;   // un sol compàs buit al final és un paró, no una sortida
                }
            }
            // 1.97: la veu entra abans de l'u (s'avança a la part): canta al final del compàs d'abans i continua
            if (i > 0 && sapMapa (t.ini - 1) && sapMapa (t.ini) && veuActiva (t.ini))
            {
                s.potAnticipa = true;
                s.anticipa = lector::anticipacioVeu (pr[(size_t) (t.ini - 1)], pr[(size_t) t.ini]);
            }
            const bool hiHaDarrere = i + 1 < tr.size();
            // el paró: la bateria (i el baix) toquen el penúltim compàs i l'últim callen a partir d'un temps
            if (hiHaDarrere && s.dades[0] && s.dades[1] && n >= 2 && batActiu (t.fi - 2))
            {
                s.potParo = true;
                const auto& g = bat[(size_t) (t.fi - 1)];
                int L = -1, LB = -1;
                for (auto& c : g) for (int st = 0; st < 16; ++st) if (c[(size_t) st] > 0) L = std::max (L, st);
                for (int st = 0; st < 16; ++st) if (baix[(size_t) (t.fi - 1)].nota[(size_t) st] >= 0) LB = std::max (LB, st);
                const int para = std::max (L, LB - 1) + 1;   // el baix pot sonar una mica més (la cua)
                if (para <= 9) s.paro = para <= 5 ? 4 : 8;
            }
            // la pujada: els dos últims compassos tenen més energia que la resta (i la part següent no baixa)
            if (hiHaDarrere && n >= 4 && s.paro == 0)
            {
                s.potPujada = true;
                const double eFi = energia (t.fi - 2, t.fi), eResta = energia (t.ini, t.fi - 2), eDesp = energia (tr[i + 1].ini, tr[i + 1].ini + 2);
                bool puja = eFi >= 0.0 && eResta >= 0.0 && eFi - eResta >= 0.05 && eDesp >= eFi - 0.02;
                if (puja && s.dades[0])
                {
                    const double mitja = caixes (t.ini, t.fi - 2) / (double) std::max (1, n - 2) * 2.0;
                    puja = caixes (t.fi - 2, t.fi) >= mitja + 3.0;
                }
                s.pujada = puja;
            }
            res.push_back (s);
        }
        return res;
    }

    std::map<std::string, Estadistica> apren (const cancons::Biblioteca& b, const std::vector<double>& pesos)
    {
        std::map<std::string, Estadistica> res;
        for (size_t k = 0; k < b.cancons.size() && k < pesos.size(); ++k)
        {
            const double w = pesos[k];
            if (w <= 0.0) continue;
            const auto& f = b.cancons[k];
            const auto secs = analitza (f);
            if (secs.empty()) continue;
            std::set<std::string> comptades;
            const std::string exemple = (f.meta.titol.empty() ? std::string ("?") : f.meta.titol) + (f.meta.grup.empty() ? "" : " (" + f.meta.grup + ")");
            for (auto& s : secs)
            {
                for (const auto& c : { clau (s.nom, s.ordre, s.ultima), clau (s.nom, 0, false) })
                {
                    auto& e = res[c];
                    if (comptades.insert (c).second)
                    {
                        ++e.num;
                        if (e.exemples.size() < 3) e.exemples.push_back (exemple);
                    }
                    e.pes += w;
                    if (s.nivell >= 0) { e.nivell += w * s.nivell; e.pesNivell += w; }
                    for (int ins = 0; ins < numIns; ++ins)
                    {
                        if (! s.dades[(size_t) ins] || s.compassos <= 0) continue;
                        e.pesDades[(size_t) ins] += w;
                        const int a = s.entra[(size_t) ins], z = s.surt[(size_t) ins];
                        if (a >= s.compassos) { e.pesCalla[(size_t) ins] += w; continue; }
                        if (a > 0) { e.pesEntra[(size_t) ins] += w; e.fraccEntra[(size_t) ins].push_back ({ a / (double) s.compassos, w }); }
                        if (z > 0) { e.pesSurt[(size_t) ins] += w; e.fraccSurt[(size_t) ins].push_back ({ z / (double) s.compassos, w }); }
                    }
                    if (s.potParo)
                    {
                        e.pesPotParo += w;
                        if (s.paro > 0) { e.pesParo += w; e.paroPas[s.paro] += w; }
                    }
                    if (s.potPujada) { e.pesPotPujada += w; if (s.pujada) e.pesPujada += w; }
                    if (s.potAnticipa) { e.pesPotAnticipa += w; if (s.anticipa > 0) { e.pesAnticipa += w; e.anticipaPas[s.anticipa] += w; } }
                }
            }
        }
        return res;
    }

    double mediana (std::vector<std::pair<double, double>> v)
    {
        if (v.empty()) return 0.0;
        std::sort (v.begin(), v.end());
        double tot = 0.0;
        for (auto& x : v) tot += x.second;
        double s = 0.0;
        for (auto& x : v) { s += x.second; if (s >= tot * 0.5) return x.first; }
        return v.back().first;
    }

    int aCompassos (double fraccio, int compassos)
    {
        if (compassos <= 0) return 0;
        if (fraccio >= 0.95) return compassos;
        const int pas = compassos >= 8 ? 4 : 2;
        const int c = (int) std::lround (fraccio * compassos / pas) * pas;
        return std::clamp (c, 0, compassos);
    }
}
