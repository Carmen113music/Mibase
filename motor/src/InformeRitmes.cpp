#include "mibase/RitmesClars.h"
#include <algorithm>
#include <cstdio>

/** 1.139: l'informe de per què no s'aprenen els ritmes. No canvia res: només compta. */
namespace mibase::lector
{
    namespace
    {
        struct Prova { const char* nom; CriterisRitme c; };
        /** Una condició afluixada (0 = cap; les altres com a CriterisRitme). */
        void afluixa (CriterisRitme& c, int quina)
        {
            switch (quina)
            {
                case 0: c.nomesAcords = false; break;
                case 1: c.dbMes = 6.0; break;
                case 2: c.semblanca = 0.6; break;
                case 3: c.salt = 0.1; break;
                case 4: c.dolents = 3; break;
                case 5: c.repetit = c.repetitCurt = 0.25; break;
                case 6: c.registre = false; break;
                case 7: c.plens = true; break;
                default: break;
            }
        }
        constexpr int numCondicions = 8;
        const char* const condicions[numCondicions] = { "qualsevol paper", "domini 6 dB", "semblanca 0,6", "salt 0,1", "3 cops dolents",
                                                        "repetit 25 %", "sense registre", "graelles plenes" };
        /** «Una mica»: tot a mig camí, sense obrir la porta a cap condició del tot. */
        CriterisRitme mig()
        {
            CriterisRitme c;
            c.dbMes = 8.0; c.semblanca = 0.7; c.salt = 0.14; c.dolents = 2; c.repetit = 0.3; c.repetitCurt = 0.4;
            return c;
        }
        std::vector<CriterisRitme> lesProves()
        {
            std::vector<CriterisRitme> v { CriterisRitme {}, mig() };
            CriterisRitme tot;
            for (int i = 0; i < numCondicions; ++i) afluixa (tot, i);
            v.push_back (tot);
            for (int i = 0; i < numCondicions; ++i) { CriterisRitme c; afluixa (c, i); v.push_back (c); }           // només aquesta
            for (int i = 0; i < numCondicions; ++i)                                                               // totes menys aquesta
            {
                CriterisRitme c;
                for (int j = 0; j < numCondicions; ++j) if (j != i) afluixa (c, j);
                v.push_back (c);
            }
            return v;
        }
        std::string dibuix (uint16_t m)
        {
            std::string s;
            for (int i = 0; i < 16; ++i) { if (i > 0 && i % 4 == 0) s += ' '; s += (m >> i & 1) ? 'x' : '.'; }
            return s;
        }
        std::string num (double v, int dec = 2) { char b[32]; std::snprintf (b, sizeof b, "%.*f", dec, v); return b; }
        std::string quantils (std::vector<double> v, int dec = 2)
        {
            if (v.empty()) return "cap";
            std::sort (v.begin(), v.end());
            std::string s;
            for (double q : { 0.1, 0.25, 0.5, 0.75, 0.9 }) s += (s.empty() ? "" : " / ") + num (v[(size_t) (q * (double) (v.size() - 1))], dec);
            return s + "  (" + std::to_string (v.size()) + ")";
        }
        const char* const etapes[] = { "calla", "no son acords picats", "mes d'un instrument", "no es repeteix", "cops poc nets",
                                       "es repeteix poc", "graella plena o menys de 3 cops", "registres diferents", "S'APREN" };
    }

    void InformeRitmes::afegeix (const std::string& titol, const DadesCanco& d, const Reconstruccio& r, const Seccions& seccions)
    {
        ++cancons;
        if (proves.empty()) proves.assign (3 + 2 * numCondicions, 0);
        if (r.acomp.empty()) { ++noAcomp; return; }
        if (r.analisi.tempsPerCompas != 4 || r.analisi.ternari) { ++noQuatre; return; }
        if (d.altres.buida()) { ++noPapers; return; }
        const bool sis = std::any_of (r.dbAltres.begin(), r.dbAltres.end(), [] (auto& x) { return x[0] > -900.0f; });
        ++(sis ? de6 : de4);
        std::vector<MiradaPart> v, w;
        ritmesClars (d, r, seccions, {}, &v);
        int millor = 0;
        for (auto& p : v)
        {
            ++etapaPart[(int) p.etapa];
            millor = std::max (millor, (int) p.etapa);
            for (auto& [c, n] : p.papers) papers[c] += n;
            semblances.insert (semblances.end(), p.semblances.begin(), p.semblances.end());
            if (p.salt >= 0.0) salts.push_back (p.salt);
            if (p.repetit >= 0.0) repetits.push_back (p.repetit);
            if (p.registre >= 0.0) registres.push_back (p.registre);
        }
        ++etapaCanco[millor];
        static const auto quines = lesProves();
        for (size_t i = 0; i < quines.size(); ++i)
        {
            std::vector<MiradaPart> x;
            const bool n = ! ritmesClars (d, r, seccions, quines[i], i == 1 || i == 2 ? &x : nullptr).empty();
            if (n) ++proves[i];
            if (i != 1 && i != 2) continue;
            for (auto& p : x) if (p.etapa == EtapaRitme::Bo) ++(i == 1 ? ritmesMig : ritmesTot)[(uint16_t) (p.cops | 1)];
            if (i == 2) w = std::move (x);
        }
        // exemples escampats per tota la biblioteca: una cançó de cada 25
        if (cancons % 25 == 1 && exemples.size() < 40)
            for (size_t i = 0; i < v.size() && i < w.size(); ++i)
            {
                const auto& p = v[i];
                if (p.sonen < 4) continue;
                auto s = p.semblances;
                std::sort (s.begin(), s.end());
                std::string pp;
                for (auto& [c, n] : p.papers) pp += (pp.empty() ? "" : " ") + std::string (1, c == 0 ? '-' : c) + std::to_string (n);
                exemples.push_back (titol + " | " + p.part + " | " + etapes[(int) p.etapa] + " | sonen " + std::to_string (p.sonen) + " (" + pp + "), sols "
                                    + std::to_string (p.sols) + ", semblanca " + (s.empty() ? "-" : num (s[s.size() / 2])) + ", salt " + (p.salt < 0 ? "-" : num (p.salt))
                                    + " | " + (w[i].cops != 0 ? dibuix (w[i].cops) : std::string ("-")));
                break;
            }
    }

    std::string InformeRitmes::text() const
    {
        std::string t = "INFORME DELS RITMES (1.139)\nCancons: " + std::to_string (cancons) + "\n";
        auto l = [&] (const std::string& a, int n) { t += "  " + a + ": " + std::to_string (n) + "\n"; };
        l ("sense dades desades", noDades);
        l ("sense separar", noAcomp);
        l ("no son de 4/4", noQuatre);
        l ("analitzades abans de la 1.104", noPapers);
        l ("mirades, separador de 4", de4);
        l ("mirades, separador de 6", de6);
        t += "\nOn s'atura cada canco (la part que arriba mes lluny) / cada part\n";
        for (int i = 0; i < (int) std::size (etapes); ++i)
        {
            const auto a = etapaCanco.find (i), b = etapaPart.find (i);
            t += "  " + std::string (etapes[i]) + ": " + std::to_string (a == etapaCanco.end() ? 0 : a->second) + " / " + std::to_string (b == etapaPart.end() ? 0 : b->second) + "\n";
        }
        t += "\nQue fa l'acompanyament (compassos)\n ";
        for (auto& [c, n] : papers) t += " " + std::string (c == 0 ? "no se sap" : nomPaper (c)) + " " + std::to_string (n) + ";";
        t += "\n\nMesures (10 / 25 / 50 / 75 / 90 %)\n";
        t += "  semblanca (cal 0.80): " + quantils (semblances) + "\n";
        t += "  salt (cal 0.20): " + quantils (salts) + "\n";
        t += "  repetit (cal 0.40-0.50): " + quantils (repetits) + "\n";
        t += "  registre, semitons (cal 12 o menys): " + quantils (registres, 0) + "\n";
        if (! proves.empty())
        {
            t += "\nCancons que en tindrien\n";
            l ("ara", proves[0]); l ("tot una mica mes fluix", proves[1]); l ("tot molt mes fluix", proves[2]);
            t += "  condicio: afluixant nomes aquesta / afluixant totes menys aquesta\n";
            for (int i = 0; i < numCondicions; ++i)
                t += "    " + std::string (condicions[i]) + ": " + std::to_string (proves[(size_t) (3 + i)]) + " / " + std::to_string (proves[(size_t) (3 + numCondicions + i)]) + "\n";
        }
        auto ritmes = [&] (const char* nom, const std::map<uint16_t, int>& m)
        {
            std::vector<std::pair<int, uint16_t>> v;
            for (auto& [r, n] : m) v.push_back ({ n, r });
            std::sort (v.rbegin(), v.rend());
            t += "\nRitmes que sortirien, " + std::string (nom) + " (" + std::to_string (v.size()) + " de diferents)\n";
            for (size_t i = 0; i < v.size() && i < 20; ++i) t += "  " + dibuix (v[i].second) + "  " + std::to_string (v[i].first) + "\n";
        };
        ritmes ("una mica mes fluix", ritmesMig);
        ritmes ("molt mes fluix", ritmesTot);
        t += "\nExemples\n";
        for (auto& e : exemples) t += "  " + e + "\n";
        return t;
    }
}
