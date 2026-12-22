// 1.119: rasgueigs i bases de piano apresos de les cançons de la biblioteca.

#include "mibase/PatronsApresos.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace mibase::apres
{
    namespace
    {
        struct Cops
        {
            std::vector<int> on;            // les setzenes amb cop (0..15)
            std::array<double, 16> forca {}; // 0..1 (1 = el més fort)
            bool corxeres = false;          // tots els cops cauen a corxera
            double sostingut = 0.0;
        };

        std::optional<Cops> cops (const lector::EstadistiquesAcomp& e)
        {
            if (e.ambSo < 2) return std::nullopt;
            const auto r = e.ritme();
            const double mx = *std::max_element (r.begin(), r.end());
            if (mx <= 0.0) return std::nullopt;
            Cops c;
            c.sostingut = e.sostingutMig();
            for (int i = 0; i < 16; ++i)
            {
                c.forca[(size_t) i] = r[(size_t) i] / mx;
                if (c.forca[(size_t) i] >= 0.3) c.on.push_back (i);
            }
            if (c.on.size() < 2) return std::nullopt;
            c.corxeres = std::all_of (c.on.begin(), c.on.end(), [] (int i) { return i % 2 == 0; });
            return c;
        }

        bool hiEs (const Cops& c, int i) { return std::find (c.on.begin(), c.on.end(), i) != c.on.end(); }

        std::string titolDe (const cancons::Fitxa& f)
        {
            if (! f.meta.titol.empty()) return f.meta.titol;
            auto nom = std::filesystem::path (std::u8string (f.fitxer.begin(), f.fitxer.end())).stem().u8string();
            return std::string (nom.begin(), nom.end());
        }

        std::string idDe (const std::string& fitxer, const std::string& part)
        {
            std::uint64_t h = 1469598103934665603ULL;
            for (unsigned char ch : fitxer + "|" + part) { h ^= ch; h *= 1099511628211ULL; }
            static const char* xifres = "0123456789abcdef";
            std::string s;
            for (int k = 0; k < 12; ++k) { s += xifres[h & 15]; h >>= 4; }
            return "apres:" + s;
        }
    }

    std::optional<guitarra::Patro> rasgueig (const lector::EstadistiquesAcomp& e, const std::string& id, const std::string& nom)
    {
        const auto c = cops (e);
        if (! c) return std::nullopt;
        const int pas = c->corxeres ? 2 : 1;
        const bool tallat = c->sostingut < 0.25;
        const bool deixa = c->sostingut >= 0.45;
        const bool totsForts = std::all_of (c->on.begin(), c->on.end(), [&] (int i) { return c->forca[(size_t) i] >= 0.85; });
        std::string text;
        for (int i = 0; i < 16; i += pas)
        {
            if (! text.empty()) text += ' ';
            if (! hiEs (*c, i)) { text += deixa ? "." : "_"; continue; }
            const bool avall = (i / pas) % 2 == 0;   // avall als cops forts del moviment, amunt als de contratemps
            const double f = c->forca[(size_t) i];
            text += f < 0.5 ? (avall ? "d" : "u") : (avall ? "D" : "U");
            if (f >= 0.85 && ! totsForts) text += '>';
            if (tallat) text += '!';
        }
        guitarra::Patro p = guitarra::fesPropi (nom, "4/4", pas == 2 ? 480 : 240, guitarra::llegeixPassos (text));
        p.id = id;
        p.grup = grup;
        return p;
    }

    std::optional<piano::Patro> basePiano (const lector::EstadistiquesAcomp& e, const std::string& id, const std::string& nom)
    {
        const auto c = cops (e);
        if (! c) return std::nullopt;
        const int pas = c->corxeres ? 2 : 1;
        piano::Patro p;
        p.id = id;
        p.nom = nom;
        p.grup = grup;
        p.compas = "4/4";
        for (int i = 0; i < 16; i += pas)
        {
            if (! p.dreta.empty()) p.dreta += ' ';
            p.dreta += hiEs (*c, i) ? "C" : ".";
        }
        p.pasDreta = pas == 2 ? 480 : 240;
        p.esquerra = "R . R .";
        p.pasEsquerra = 960;
        p.gate = c->sostingut < 0.25 ? 0.45 : (c->sostingut < 0.45 ? 0.7 : 0.95);
        p.pedal = c->sostingut >= 0.6 ? 1 : 0;
        p.vel = (int) std::clamp (60.0 + 40.0 * (e.ambSo > 0 ? e.nivell / e.ambSo : 0.5), 55.0, 100.0);
        return p;
    }

    Patrons dela (const cancons::Biblioteca& b)
    {
        struct Un { std::string titol, part; guitarra::Patro g; std::optional<piano::Patro> pi; };
        std::vector<Un> tots;
        for (const auto& f : b.cancons)
        {
            if (! f.analitzada || f.acomp.empty() || f.tempsPerCompas != 4) continue;
            const auto titol = titolDe (f);
            std::vector<std::string> fets;   // els rasgueigs (text) que ja hi són d'aquesta cançó
            for (const auto& [part, e] : f.acomp)
            {
                const auto id = idDe (f.fitxer, part);
                const auto nom = titol + " · " + part;
                auto g = rasgueig (e, id, nom);
                if (! g) continue;
                const auto clau = guitarra::textPassos (g->passos) + "/" + std::to_string (g->pasTicks);
                if (std::find (fets.begin(), fets.end(), clau) != fets.end()) continue;
                fets.push_back (clau);
                tots.push_back ({ titol, part, *g, basePiano (e, id + "p", nom) });
            }
        }
        auto minuscula = [] (std::string s) { for (auto& ch : s) ch = (char) std::tolower ((unsigned char) ch); return s; };
        std::stable_sort (tots.begin(), tots.end(), [&] (const Un& x, const Un& y)
        {
            const auto a = minuscula (x.titol), c = minuscula (y.titol);
            return a != c ? a < c : x.part < y.part;
        });
        // carpetes de 40 com a molt (els menús llargs no es poden fer servir)
        constexpr size_t perCarpeta = 40;
        Patrons r;
        for (size_t k = 0; k < tots.size(); k += perCarpeta)
        {
            const size_t fi = std::min (tots.size(), k + perCarpeta);
            std::string g = grup;
            if (tots.size() > perCarpeta)
            {
                auto inicial = [] (const std::string& t) -> std::string
                {
                    if (t.empty()) return "?";
                    const auto c = (unsigned char) t[0];
                    if (c < 0x80) return std::string (1, (char) std::toupper (c));
                    size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;   // la primera lletra sencera (UTF-8)
                    return t.substr (0, std::min (n, t.size()));
                };
                g += " (" + inicial (tots[k].titol) + "–" + inicial (tots[fi - 1].titol) + ")";
            }
            for (size_t i = k; i < fi; ++i)
            {
                tots[i].g.grup = g;
                r.guitarra.push_back (tots[i].g);
                if (tots[i].pi) { tots[i].pi->grup = g; r.piano.push_back (*tots[i].pi); }
            }
        }
        return r;
    }

    void posa (const Patrons& p)
    {
        guitarra::posaApresos (p.guitarra);
        piano::posaApresos (p.piano);
    }
}
