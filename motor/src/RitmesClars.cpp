#include "mibase/RitmesClars.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>

namespace mibase::lector
{
    namespace
    {
        using Fila = std::array<double, 16>;

        /** Els cops d'una fila (bit 0 = la primera setzena), o 0 si no hi ha un salt clar entre els cops i la resta. */
        uint16_t copsNets (const Fila& v, double& tall, double minim, double& salt)
        {
            auto o = v;
            std::sort (o.begin(), o.end());
            salt = 0.0;
            for (size_t i = 0; i + 1 < 16; ++i)
            {
                const double mig = 0.5 * (o[i] + o[i + 1]);
                if (mig < 0.15 || mig > 0.85) continue;
                if (o[i + 1] - o[i] > salt) { salt = o[i + 1] - o[i]; tall = mig; }
            }
            if (salt < minim) return 0;
            uint16_t m = 0;
            for (size_t i = 0; i < 16; ++i) if (v[i] > tall) m |= (uint16_t) (1u << i);
            return m;
        }

        double semblanca (const Fila& a, const Fila& b)
        {
            double ma = 0.0, mb = 0.0, ab = 0.0, aa = 0.0, bb = 0.0;
            for (size_t i = 0; i < 16; ++i) { ma += a[i] / 16.0; mb += b[i] / 16.0; }
            for (size_t i = 0; i < 16; ++i) { ab += (a[i] - ma) * (b[i] - mb); aa += (a[i] - ma) * (a[i] - ma); bb += (b[i] - mb) * (b[i] - mb); }
            return aa > 1.0e-9 && bb > 1.0e-9 ? ab / std::sqrt (aa * bb) : 0.0;
        }

        /** Quin instrument sona sol en aquest compàs: 'g', 'p', '?' (separador de 4) o 0 (més d'un, la resta sola o cap). */
        char solista (const Reconstruccio& r, size_t k, double dbMes)
        {
            if (k >= r.dbAltres.size()) return 0;
            const auto& db = r.dbAltres[k];
            if (db[0] <= -900.0f && db[1] <= -900.0f) return db[2] > -55.0f ? '?' : 0;
            const auto quin = (size_t) (std::max_element (db.begin(), db.end()) - db.begin());
            if (db[quin] < -50.0f) return 0;
            for (size_t i = 0; i < 3; ++i) if (i != quin && db[i] > db[quin] - (float) dbMes) return 0;
            return quin == 0 ? 'g' : quin == 1 ? 'p' : 0;
        }

        /** Tots els cops surten del mateix lloc? Un teclat als contratemps d'una guitarra greu té un altre registre. */
        bool mateixRegistre (const DadesCanco& d, const Analisi& a, const std::vector<int>& compassos, uint16_t cops, double& ample)
        {
            if (d.altres.buida()) return false;
            const int t0 = temps1 (a);
            std::vector<double> mitjanes;
            for (int i = 0; i < 16; ++i)
            {
                if (! (cops >> i & 1)) continue;
                std::vector<double> m;
                for (int k : compassos)
                {
                    const size_t tp = (size_t) (t0 + k * 4 + i / 4);
                    if (tp + 1 >= a.temps.size()) continue;
                    const double t = a.temps[tp] + (a.temps[tp + 1] - a.temps[tp]) * (i % 4) / 4.0;
                    for (size_t f = (size_t) ((t + 0.05) / tramaAltres); f < d.altres.trames.size() && (double) f * tramaAltres < t + 0.13; ++f)
                        if (d.altres.trames[f].midi >= 0) m.push_back (d.altres.trames[f].midi);
                }
                if (m.empty()) continue;
                std::nth_element (m.begin(), m.begin() + (long) (m.size() / 2), m.end());
                mitjanes.push_back (m[m.size() / 2]);
            }
            if (mitjanes.empty()) return false;
            const auto [x, y] = std::minmax_element (mitjanes.begin(), mitjanes.end());
            ample = *y - *x;
            return ample <= 12.0;   // un amunt pot sonar una octava més amunt que un avall
        }
    }

    std::map<std::string, RitmeClar> ritmesClars (const DadesCanco& d, const Reconstruccio& r,
                                                  const std::vector<std::pair<std::string, std::pair<int, int>>>& seccions,
                                                  const CriterisRitme& cr, std::vector<MiradaPart>* mirades)
    {
        std::map<std::string, RitmeClar> res;
        if (r.analisi.tempsPerCompas != 4 || r.analisi.ternari || temps1 (r.analisi) < 0) return res;
        // les parts amb el mateix nom, juntes
        std::map<std::string, std::vector<int>> parts;
        for (auto& [nom, rang] : seccions)
            for (int k = std::max (0, rang.first); k < rang.second && k < (int) r.acomp.size(); ++k)
                if (r.acomp[(size_t) k].valid) parts[nom].push_back (k);
        for (auto& [nom, compassos] : parts)
        {
            MiradaPart mp;
            mp.part = nom;
            struct Alfinal { std::vector<MiradaPart>* v; MiradaPart& m; ~Alfinal() { if (v != nullptr) v->push_back (m); } } alFinal { mirades, mp };
            struct Compas { int k; Fila v; };
            std::map<char, std::vector<Compas>> perInstrument;
            int sonen = 0;
            for (int k : compassos)
            {
                const auto& c = r.acomp[(size_t) k];
                double mig = 0.0;
                for (auto v : c.nivell) mig += v / 200.0 / 16.0;
                if (mig < 0.15) continue;   // calla
                ++sonen;
                ++mp.sonen;
                // només acords picats: un arpegi, un lead o un pad no és un rasgueig (i si no se sap, no és clar)
                const char paper = (size_t) k < r.presencia.size() ? r.presencia[(size_t) k].paper : (char) 0;
                ++mp.papers[paper];
                if (cr.nomesAcords ? paper != paperRasgueig && paper != paperPower : paper == paperCalla) continue;
                ++mp.ambPaper;
                const char qui = solista (r, (size_t) k, cr.dbMes);
                const int mx = *std::max_element (c.atac.begin(), c.atac.end());
                if (qui == 0 || mx < 60) continue;   // 200 = el que és fort a la cançó
                Compas x { k, {} };
                // 1.137: respecte del tercer cop més fort (en calen tres), que un accent molt marcat no faci semblar fluixos els altres
                auto o = c.atac;
                std::nth_element (o.begin(), o.begin() + 2, o.end(), std::greater<>());
                const double ref = std::max (1.0, (double) o[2]);
                for (size_t i = 0; i < 16; ++i) x.v[i] = std::min (1.0, (double) c.atac[i] / ref);
                perInstrument[qui].push_back (x);
                ++mp.sols;
            }
            mp.etapa = mp.sonen == 0 ? EtapaRitme::Calla : mp.ambPaper < 2 ? EtapaRitme::NoAcords : mp.sols < 2 ? EtapaRitme::MesDUn : EtapaRitme::NoRepeteix;
            if (mirades != nullptr)
                for (auto& [q, v] : perInstrument)
                    for (size_t i = 0; i < v.size(); ++i)
                    {
                        double millor = -1.0;
                        for (size_t j = 0; j < v.size(); ++j) if (j != i) millor = std::max (millor, semblanca (v[i].v, v[j].v));
                        if (v.size() > 1) mp.semblances.push_back (millor);
                    }
            // el ritme que més es repeteix: els compassos que s'assemblen a un d'ells
            std::vector<Compas> grup;
            char qui = 0;
            for (auto& [q, v] : perInstrument)
                for (auto& llavor : v)
                {
                    std::vector<Compas> g;
                    for (auto& x : v) if (semblanca (llavor.v, x.v) >= cr.semblanca) g.push_back (x);
                    if (g.size() > grup.size()) { grup = std::move (g); qui = q; }
                }
            if (grup.size() < 2) continue;
            Fila tipic {};
            for (size_t i = 0; i < 16; ++i)
            {
                std::vector<double> m;
                for (auto& x : grup) m.push_back (x.v[i]);
                std::nth_element (m.begin(), m.begin() + (long) (m.size() / 2), m.end());
                const double alt = m[m.size() / 2];
                tipic[i] = m.size() % 2 != 0 ? alt : 0.5 * (alt + *std::max_element (m.begin(), m.begin() + (long) (m.size() / 2)));
            }
            double tall = 0.0;
            const uint16_t cops = copsNets (tipic, tall, cr.salt, mp.salt);
            mp.etapa = EtapaRitme::NoNet;
            if (cops == 0) continue;
            mp.cops = cops;
            // els que el fan de debò: com a molt, un cop que no quadra
            std::vector<int> els;
            for (auto& x : grup)
            {
                int dolents = 0;
                for (size_t i = 0; i < 16; ++i) dolents += (cops >> i & 1) ? x.v[i] < 0.7 * tall : x.v[i] > 1.3 * tall;
                if (dolents <= cr.dolents) els.push_back (x.k);
            }
            // prou repetit: quatre de cada deu dels que sonen (així hi cap un ritme de dos compassos). 1.137: n'hi ha prou amb dos
            // compassos si són la meitat de la part (en una de quatre, l'últim sovint canvia); abans en calien quatre
            mp.etapa = EtapaRitme::PocRepetit;
            mp.repetit = sonen > 0 ? (double) els.size() / sonen : 0.0;
            if (els.size() < 2 || (double) els.size() < (els.size() < 4 ? cr.repetitCurt : cr.repetit) * sonen) continue;
            // les graelles plenes no ensenyen res (ja són als patrons bàsics) i són el que surt quan es barregen instruments
            const uint16_t m = cops | 1;
            mp.etapa = EtapaRitme::Ple;
            if (std::popcount (m) < 3 || (! cr.plens && (m == 0x5555 || m == 0x1111 || m == 0xffff))) continue;
            mp.etapa = EtapaRitme::Registre;
            if (! mateixRegistre (d, r.analisi, els, cops, mp.registre) && cr.registre) continue;
            mp.etapa = EtapaRitme::Bo;
            std::vector<CompasAcomp> v;
            for (int k : els) v.push_back (r.acomp[(size_t) k]);
            auto e = estadistiquesAcomp (v, { { "x", { 0, (int) v.size() } } })["x"];
            const double mx = *std::max_element (e.atac.begin(), e.atac.end());
            for (size_t i = 0; i < 16; ++i) e.atac[i] = (cops >> i & 1) ? std::max (e.atac[i], 0.35 * mx) : 0.0;
            res[nom] = { e, qui };
        }
        return res;
    }
}
