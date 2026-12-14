// 1.96: el Creador fa servir l'arranjament après de les teves cançons: la intensitat de cada part, si la bateria o el
// baix hi entren més tard o en surten abans, els parons i les pujades cap a la part següent (vegeu Arranjament.h).

#include "mibase/Creador.h"
#include "mibase/Arranjament.h"

#include <algorithm>
#include <cmath>

namespace mibase::creador
{
    namespace
    {
        // la frase ja diu alguna cosa d'aquest instrument en aquesta part (o a tota la cançó): mana la frase
        bool esmenta (const Peticio& p, const std::string& nom, const std::string& ins)
        {
            auto te = [&] (const PeticioPart& pp)
            {
                auto dins = [&] (const std::vector<std::string>& v) { for (auto& x : v) if (x.find (ins) != std::string::npos) return true; return false; };
                return dins (pp.instruments) || dins (pp.sense) || dins (pp.entren) || pp.com.count (ins) > 0 || pp.nomes;
            };
            if (p.nomes || te (p.global)) return true;
            if (auto it = p.parts.find (nom); it != p.parts.end() && te (it->second)) return true;
            return false;
        }

        // el que fan les cançons en aquesta part: la mateixa vegada (primera, última...) i, si n'hi ha poques, totes
        const arranjament::Estadistica* estadistica (const std::map<std::string, arranjament::Estadistica>& st,
                                                     const std::string& nom, int ordre, bool ultima)
        {
            if (auto it = st.find (arranjament::clau (nom, ordre, ultima)); it != st.end() && it->second.num >= 3) return &it->second;
            if (auto it = st.find (arranjament::clau (nom, 0, false)); it != st.end() && it->second.num >= 3) return &it->second;
            return nullptr;
        }
    }

    bool tocaAlCompas (const Part& pt, int instrument, int k)
    {
        if (instrument < 0 || instrument > 3) return true;
        const int n = std::max (1, pt.compassos);
        return k >= pt.arr.entra[(size_t) instrument] && k < n - pt.arr.surt[(size_t) instrument];
    }

    void dauArranjament (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        const auto st = arranjament::apren (b, pesos (b, p));
        std::map<std::string, int> total, vistes;
        for (auto& pt : r.parts) ++total[pt.nom];
        std::uniform_real_distribution<double> u (0.0, 1.0);
        for (size_t i = 0; i < r.parts.size(); ++i)
        {
            auto& pt = r.parts[i];
            pt.arr = {};
            const int ordre = ++vistes[pt.nom];
            const bool ultima = total[pt.nom] >= 2 && ordre == total[pt.nom];
            const auto* e = estadistica (st, pt.nom, ordre, ultima);
            if (pt.intensitatApresa && ! pt.intensitatTriada)   // la d'abans era apresa: es torna a calcular
            {
                pt.intensitatApresa = false;
                pt.intensitat = intensitatPerDefecte (pt.nom, p, false);
            }
            if (e == nullptr) continue;
            pt.arr.cancons = e->num;
            const int n = std::max (1, pt.compassos);

            // la intensitat: la que tenen les teves cançons en aquesta part (si en Roger no l'ha triada ni demanada)
            if (! pt.intensitatTriada && e->pesNivell > 0.0)
            {
                const auto it = p.parts.find (pt.nom);
                const bool demanada = it != p.parts.end() && std::abs (it->second.intensitat) > 0.01;
                if (! demanada)
                {
                    int nivell = (int) std::lround (e->nivell / e->pesNivell);
                    if (p.global.intensitat < -0.3) nivell -= 1;
                    else if (p.global.intensitat > 0.3) nivell += 1;
                    pt.intensitat = std::clamp (nivell, 0, 3);
                    pt.intensitatApresa = true;
                }
            }

            // la bateria, el baix, la veu i els acords (1.97): si hi entren més tard, si no hi toquen o si en surten abans d'acabar
            for (int ins = 0; ins < 4; ++ins)
            {
                if (ins == 0 && esmenta (p, pt.nom, "bateria")) continue;
                if (ins == 1 && esmenta (p, pt.nom, "baix")) continue;
                if (ins == 2 && (esmenta (p, pt.nom, "veu") || pt.nom == "Intro" || pt.nom == "Final")) continue;   // la veu ja sap on canta
                if (ins == 3 && (esmenta (p, pt.nom, "guitar") || esmenta (p, pt.nom, "piano") || esmenta (p, pt.nom, "acord") || esmenta (p, pt.nom, "pad"))) continue;
                const double pd = e->pesDades[(size_t) ins];
                if (pd <= 0.0) continue;
                const double pCalla = e->pesCalla[(size_t) ins] / pd, pEntra = e->pesEntra[(size_t) ins] / pd, pSurt = e->pesSurt[(size_t) ins] / pd;
                const double a = pCalla >= 0.2 ? pCalla : 0.0, bb = pEntra >= 0.2 ? pEntra : 0.0;   // el que passa poc, no
                const double x = u (atzar);
                if (x < a) pt.arr.entra[(size_t) ins] = n;
                else if (x < a + bb) pt.arr.entra[(size_t) ins] = arranjament::aCompassos (arranjament::mediana (e->fraccEntra[(size_t) ins]), n);
                if (pt.arr.entra[(size_t) ins] < n && pSurt >= 0.2 && u (atzar) < pSurt)
                {
                    const int z = arranjament::aCompassos (arranjament::mediana (e->fraccSurt[(size_t) ins]), n);
                    if (n - pt.arr.entra[(size_t) ins] - z >= 2) pt.arr.surt[(size_t) ins] = z;
                }
            }

            // 1.97: la veu s'avança a la part (comença al final del compàs d'abans)
            if (i > 0 && e->pesPotAnticipa > 0.0 && ! esmenta (p, pt.nom, "veu") && pt.arr.entra[2] == 0)
            {
                const double pa = e->pesAnticipa / e->pesPotAnticipa;
                if (pa >= 0.2 && u (atzar) < pa)
                {
                    double millor = -1.0;
                    for (auto& [pas, w] : e->anticipaPas) if (w > millor) { millor = w; pt.arr.anticipa = pas; }
                }
            }

            // el final de la part (no a l'última): un paró o una pujada
            if (i + 1 < r.parts.size())
            {
                if (e->pesPotParo > 0.0)
                {
                    const double pp = e->pesParo / e->pesPotParo;
                    if (pp >= 0.2 && u (atzar) < pp)
                    {
                        double millor = -1.0;
                        for (auto& [pas, w] : e->paroPas) if (w > millor) { millor = w; pt.arr.paro = pas; }
                    }
                }
                if (pt.arr.paro == 0 && e->pesPotPujada > 0.0 && tocaAlCompas (pt, 0, n - 1))
                {
                    const double pu = e->pesPujada / e->pesPotPujada;
                    if (pu >= 0.2 && u (atzar) < pu) pt.arr.pujada = true;
                }
            }
        }
    }

    std::vector<std::string> textArranjament (const Proposta& r)
    {
        std::vector<std::string> res;
        std::map<std::string, int> total, vistes;
        for (auto& pt : r.parts) ++total[pt.nom];
        static const char* ordinals[] = { "", "1a", "2a", "3a", "4a", "5a", "6a", "7a", "8a" };
        for (auto& pt : r.parts)
        {
            const int ordre = ++vistes[pt.nom];
            if (pt.arr.buit()) continue;
            const int n = std::max (1, pt.compassos);
            std::string t = "Arranjament \xC2\xB7 " + pt.nom;
            if (total[pt.nom] >= 2) t += std::string (" ") + (ordre < 9 ? ordinals[ordre] : "");
            t += ":";
            int quants = 0;
            auto afegeix = [&] (const std::string& x) { t += (quants++ ? " \xC2\xB7 " : " ") + x; };
            static const char* noms[4] = { "la bateria", "el baix", "la veu", "els acords" };
            static const char* sense[4] = { "sense bateria", "sense baix", "sense veu", "sense acords" };
            for (int ins = 0; ins < 4; ++ins)
            {
                const std::string nom = noms[ins];
                const int a = pt.arr.entra[(size_t) ins], z = pt.arr.surt[(size_t) ins];
                const std::string entra = ins == 3 ? " entren al comp\xC3\xA0s " : " entra al comp\xC3\xA0s ";
                const std::string calla = ins == 3 ? " callen els " : " calla els ";
                if (a >= n) afegeix (sense[ins]);
                else if (a > 0) afegeix (nom + entra + std::to_string (a + 1));
                if (a < n && z > 0) afegeix (nom + calla + std::to_string (z) + " \xC3\xBAltims compassos");
            }
            if (pt.arr.anticipa > 0)
                afegeix (std::string ("la veu s'avan\xC3\xA7" "a: comen\xC3\xA7" "a al temps ") + std::to_string (pt.arr.anticipa / 4 + 1)
                         + (pt.arr.anticipa % 4 ? " i mig" : "") + " del comp\xC3\xA0s d'abans");
            if (pt.arr.paro > 0) afegeix (std::string ("par\xC3\xB3 a l'\xC3\xBAltim comp\xC3\xA0s (al temps ") + (pt.arr.paro == 4 ? "2" : "3") + ")");
            if (pt.arr.pujada) afegeix ("pujada cap a la part seg\xC3\xBC" "ent");
            t += " (apr\xC3\xA8s de " + std::to_string (pt.arr.cancons) + " can\xC3\xA7ons)";
            res.push_back (t);
        }
        return res;
    }
}
