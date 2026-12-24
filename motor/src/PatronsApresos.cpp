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
            // 1.127: el patró sempre comença a l'u (si el cop més fort cau una mica després, el de l'u fa d'ancoratge):
            // si no, en posar-lo a la pista sembla que comenci tard i el primer temps queda en silenci
            if (c.on.front() != 0) { c.on.insert (c.on.begin(), 0); c.forca[0] = std::max (c.forca[0], 0.6); }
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

    namespace
    {
        // La part del Lector a quin botó de variació va (Original = cap)
        std::optional<PartCanco> partDe (const std::string& nom)
        {
            std::string n;
            for (unsigned char ch : nom) if (ch != '-' && ch != ' ') n += (char) std::tolower (ch);
            if (n.rfind ("estrofa", 0) == 0) return PartCanco::Estrofa;
            if (n.rfind ("pretornada", 0) == 0 || n.rfind ("pretorn", 0) == 0) return PartCanco::PreTornada;
            if (n.rfind ("tornada", 0) == 0) return PartCanco::Tornada;
            if (n.rfind ("pont", 0) == 0) return PartCanco::PreTornada;   // 1.133: el «Pont» del Lector és la d'abans de la tornada (anava a la C)
            if (n.size() == 1 && n[0] >= 'c' && n[0] <= 'f') return PartCanco::Pont;
            return std::nullopt;
        }

        std::string clauDe (const guitarra::Patro& g) { return guitarra::textPassos (g.passos) + "/" + std::to_string (g.pasTicks); }
    }

    Patrons dela (const cancons::Biblioteca& b)
    {
        struct Variacio { PartCanco part; guitarra::Patro g; std::optional<piano::Patro> pi; };
        struct Una { std::string titol, carpeta; guitarra::Patro g; std::optional<piano::Patro> pi; std::vector<Variacio> vars; bool dePiano = false; };
        std::vector<Una> totes;
        // 1.135: només dels ritmes clars d'un sol instrument (Fitxa::clars), i només per a aquell instrument
        for (const auto& f : b.cancons)
        for (const bool dePiano : { false, true })
        {
            if (! f.analitzada || f.clars.empty() || f.tempsPerCompas != 4) continue;
            // amb el separador de 4 no se sap quin instrument és: ho diuen les etiquetes de la cançó; si no diuen res, guitarra
            bool diuPiano = false, diuGuitarra = false;
            for (const auto& x : f.etiquetes)
            {
                std::string n;
                for (unsigned char ch : x) n += (char) std::tolower (ch);
                diuPiano = diuPiano || n.find ("piano") != std::string::npos || n.find ("teclat") != std::string::npos;
                diuGuitarra = diuGuitarra || n.find ("guitarr") != std::string::npos;
            }
            auto val = [&] (const lector::RitmeClar& r)
            {
                if (r.instrument == '?') return diuPiano && diuGuitarra ? false : diuPiano == dePiano;
                return (r.instrument == 'p') == dePiano;
            };
            const auto titol = titolDe (f);
            // l'original: l'estrofa (o la tornada, o la primera part amb prou cops)
            const lector::EstadistiquesAcomp* base = nullptr;
            for (const char* pref : { "estrofa", "tornada", "" })
            {
                for (const auto& [part, r] : f.clars)
                {
                    std::string n;
                    for (unsigned char ch : part) n += (char) std::tolower (ch);
                    if (n.rfind (pref, 0) == 0 && val (r) && cops (r.e)) { base = &r.e; break; }
                }
                if (base != nullptr) break;
            }
            if (base == nullptr) continue;
            const auto id = idDe (f.fitxer, "");
            auto g = rasgueig (*base, id, titol);
            if (! g) continue;
            Una u { titol, {}, *g, dePiano ? basePiano (*base, id + "p", titol) : std::nullopt, {}, dePiano };
            u.carpeta = std::string (grup) + ": " + (g->pasTicks == 480 ? "corxeres" : "semicorxeres") + (base->sostingutMig() >= 0.35 ? ", obert" : ", tallat");
            for (const auto& [part, r] : f.clars)
            {
                const auto pc = partDe (part);
                if (! pc || ! val (r) || std::any_of (u.vars.begin(), u.vars.end(), [&] (const Variacio& v) { return v.part == *pc; })) continue;
                const std::string suf = std::string ("~") + sufixPart (*pc);
                auto gv = rasgueig (r.e, id + suf, titol + " · " + nomPart (*pc));
                if (! gv) continue;
                u.vars.push_back ({ *pc, *gv, dePiano ? basePiano (r.e, id + "p" + suf, titol + " · " + nomPart (*pc)) : std::nullopt });
            }
            totes.push_back (std::move (u));
        }
        auto minuscula = [] (std::string s) { for (auto& ch : s) ch = (char) std::tolower ((unsigned char) ch); return s; };
        std::stable_sort (totes.begin(), totes.end(), [&] (const Una& x, const Una& y) { return minuscula (x.titol) < minuscula (y.titol); });

        // els repetits (el mateix rasgueig de base) només un cop: es queda el de la primera cançó per ordre de títol
        std::vector<std::string> vistes;
        std::vector<Una> unes;
        for (auto& u : totes)
        {
            const auto k = clauDe (u.g) + (u.dePiano ? "/p" : "/g");
            if (std::find (vistes.begin(), vistes.end(), k) != vistes.end()) continue;
            vistes.push_back (k);
            unes.push_back (std::move (u));
        }

        // per carpetes de ritme («corxeres, obert»...) i, si en una n'hi ha més de 40, per lletres
        std::stable_sort (unes.begin(), unes.end(), [] (const Una& x, const Una& y) { return std::pair (x.dePiano, x.carpeta) < std::pair (y.dePiano, y.carpeta); });
        constexpr size_t perCarpeta = 40;
        auto inicial = [] (const std::string& t) -> std::string
        {
            if (t.empty()) return "?";
            const auto c = (unsigned char) t[0];
            if (c < 0x80) return std::string (1, (char) std::toupper (c));
            size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;   // la primera lletra sencera (UTF-8)
            return t.substr (0, std::min (n, t.size()));
        };
        Patrons res;
        for (size_t a = 0; a < unes.size();)
        {
            size_t z = a;
            while (z < unes.size() && unes[z].carpeta == unes[a].carpeta && unes[z].dePiano == unes[a].dePiano) ++z;
            for (size_t k = a; k < z; k += perCarpeta)
            {
                const size_t fi = std::min (z, k + perCarpeta);
                std::string g = unes[a].carpeta;
                if (z - a > perCarpeta) g += " (" + inicial (unes[k].titol) + "–" + inicial (unes[fi - 1].titol) + ")";
                for (size_t i = k; i < fi; ++i)
                {
                    auto& u = unes[i];
                    u.g.grup = g;
                    if (! u.dePiano) res.guitarra.push_back (u.g);
                    if (u.pi) { u.pi->grup = g; res.piano.push_back (*u.pi); }
                    for (auto& v : u.vars)
                    {
                        v.g.grup = g;
                        if (! u.dePiano) res.variacionsGuitarra.push_back (v.g);
                        if (v.pi && u.pi) { v.pi->grup = g; res.variacionsPiano.push_back (*v.pi); }
                    }
                }
            }
            a = z;
        }
        return res;
    }

    void posa (const Patrons& p)
    {
        piano::posaApresos (p.piano);
        guitarra::posaApresos (p.guitarra, p.variacionsGuitarra, p.variacionsPiano);
    }
}
