#include "mibase/Bump.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

// 1.90: els presets de fàbrica del BUMP (corbes fetes amb punts i nanses) i la biblioteca de l'usuari (com la del Limitador).
namespace mibase::bump
{
    const std::vector<std::string>& categories()
    {
        static const std::vector<std::string> c { "Bombeig", "Trèmolo", "Gate", "Moviment" };
        return c;
    }

    namespace
    {
        using V = std::vector<Punt>;
        /** Un patró de passos ('x' sona, '.' calla) amb rampes curtes (en fracció d'un pas). */
        V patro (const char* p, double rampa)
        {
            const int n = (int) std::char_traits<char>::length (p);
            V v;
            for (int i = 0; i < n; ++i)
            {
                const double a = (double) i / n;
                const bool on = p[i] == 'x', ant = p[(i + n - 1) % n] == 'x';
                if (on == ant && i > 0) continue;
                v.push_back ({ a, ant ? 1.0 : 0.0, 0, 0, 0, 0 });
                v.push_back ({ a + rampa / n, on ? 1.0 : 0.0, 0, 0, 0, 0 });
            }
            return v;
        }
        struct P { const char* cat; const char* nom; const char* desc; const char* div; float mx, mn, q, suau, lr; V punts; };
        std::vector<P> taula()
        {
            const double s = 0.18;   // nansa d'una corba suau (fracció del cicle)
            return {
                { "Trèmolo", "Classic Tremolo", "El trèmolo de sempre: una onada suau a corxeres.", "1/8", 0.0f, -12.0f, 100, 1.0f, 0,
                  { { 0.0, 1.0, -s, 0, s, 0 }, { 0.5, 0.0, -s, 0, s, 0 } } },
                { "Trèmolo", "Trèmolo ràpid", "Onada a semicorxeres, per a guitarres i pianos elèctrics.", "1/16", 0.0f, -14.0f, 100, 1.0f, 0,
                  { { 0.0, 1.0, -s, 0, s, 0 }, { 0.5, 0.0, -s, 0, s, 0 } } },
                { "Trèmolo", "Trèmolo de tresets", "Onada a corxeres de treset: balanceja.", "1/8T", 0.0f, -12.0f, 100, 1.0f, 0,
                  { { 0.0, 1.0, -s, 0, s, 0 }, { 0.5, 0.0, -s, 0, s, 0 } } },
                { "Bombeig", "Soft Pump", "Un bombeig lleuger a cada temps: el so respira sense que es noti massa.", "1/4", 0.0f, -9.0f, 100, 1.5f, 0,
                  { { 0.0, 1.0, 0, 0, 0, 0 }, { 0.05, 0.0, 0, 0, 0.2, 0 }, { 0.6, 1.0, -0.2, 0, 0, 0 } } },
                { "Bombeig", "Deep Pump", "Bombeig profund a cada temps: cau molt i torna a pujar a poc a poc.", "1/4", 0.0f, -30.0f, 100, 1.5f, 0,
                  { { 0.0, 1.0, 0, 0, 0, 0 }, { 0.04, 0.0, 0, 0, 0.35, 0 }, { 0.85, 1.0, -0.15, 0, 0, 0 } } },
                { "Bombeig", "Sidechain Style", "Com un compressor amb el bombo al sidechain: caiguda gairebé vertical i pujada corbada.", "1/4", 0.0f, -40.0f, 100, 1.0f, 0,
                  { { 0.0, 1.0, 0, 0, 0, 0 }, { 0.02, 0.0, 0, 0, 0.08, 0.6 }, { 0.7, 1.0, -0.3, 0, 0, 0 } } },
                { "Bombeig", "Pump a corxeres", "Bombeig ràpid de música de ball.", "1/8", 0.0f, -18.0f, 100, 1.0f, 0,
                  { { 0.0, 1.0, 0, 0, 0, 0 }, { 0.05, 0.0, 0, 0, 0.25, 0 }, { 0.75, 1.0, -0.2, 0, 0, 0 } } },
                { "Gate", "Trance Gate", "Talls rítmics a semicorxeres: el so s'encén i s'apaga seguint un patró.", "1/2", 0.0f, silenciDb, 100, 1.5f, 0,
                  patro ("xx.xx.x.", 0.08) },
                { "Gate", "Hard Gate", "Tall sec a corxeres: mig sona, mig calla.", "1/8", 0.0f, silenciDb, 100, 0.5f, 0,
                  { { 0.0, 1.0, 0, 0, 0, 0 }, { 0.5, 1.0, 0, 0, 0, 0 }, { 0.5, 0.0, 0, 0, 0, 0 }, { 1.0, 0.0, 0, 0, 0, 0 } } },
                { "Gate", "Gate de tresets", "Talls en tresets per a un ritme trencat.", "1/2", 0.0f, silenciDb, 100, 1.0f, 0,
                  patro ("x.xx.x", 0.1) },
                { "Moviment", "Triangle", "Puja i baixa en línia recta: un moviment regular.", "1/4", 0.0f, -18.0f, 100, 1.0f, 0,
                  { { 0.0, 0.0, 0, 0, 0, 0 }, { 0.5, 1.0, 0, 0, 0, 0 } } },
                { "Moviment", "Slow Swell", "Una onada lenta de dos compassos: el so creix a poc a poc i torna a començar.", "2/1", 0.0f, -30.0f, 100, 3.0f, 0,
                  { { 0.0, 0.0, 0, 0, 0.45, 0 }, { 0.92, 1.0, -0.1, 0, 0, 0 }, { 1.0, 1.0, 0, 0, 0, 0 } } },
                { "Moviment", "Autopan suau", "El so va d'un costat a l'altre (desfase L/R al 50 %).", "1/2", 0.0f, -12.0f, 100, 1.0f, 50,
                  { { 0.0, 1.0, -s, 0, s, 0 }, { 0.5, 0.0, -s, 0, s, 0 } } },
                { "Moviment", "Autopan ràpid", "Autopan a corxeres, per donar moviment a un pad o a uns cors.", "1/8", 0.0f, -18.0f, 100, 1.0f, 50,
                  { { 0.0, 1.0, -s, 0, s, 0 }, { 0.5, 0.0, -s, 0, s, 0 } } },
            };
        }
    }

    const std::vector<Preset>& presetsFabrica()
    {
        static const std::vector<Preset> v = []
        {
            std::vector<Preset> r;
            for (const auto& x : taula())
            {
                Bump b;
                b.posa (Div, (float) std::max (0, divisioPerNom (x.div)));
                b.posa (Maxim, x.mx); b.posa (Minim, x.mn); b.posa (Quantitat, x.q); b.posa (Suavitat, x.suau); b.posa (DesfaseLR, x.lr);
                Corba c;
                c.punts = x.punts;
                b.posaCorba (c);
                r.push_back ({ x.nom, x.cat, x.desc, b.estat() });
            }
            return r;
        }();
        return v;
    }

    // ---- Presets de l'usuari (com els de la Reverb) ----
    bool BibliotecaPresets::carrega (const std::filesystem::path& fitxer)
    {
        usuari.clear();
        favorits.clear();
        std::error_code ec;
        if (! std::filesystem::exists (fitxer, ec)) return true;
        try
        {
            std::ifstream f (fitxer, std::ios::binary);
            const auto j = nlohmann::json::parse (f);
            for (const auto& x : j.value ("presets", nlohmann::json::array()))
            {
                Preset p { x.value ("nom", std::string()), x.value ("carpeta", std::string()), x.value ("descripcio", std::string()),
                           x.value ("estat", std::string()) };
                if (! p.nom.empty() && p.estat.rfind ("mibase-bump=", 0) == 0 && busca (p.nom) == nullptr) usuari.push_back (std::move (p));
            }
            for (const auto& x : j.value ("favorits", nlohmann::json::array()))
                if (x.is_string()) favorits.push_back (x.get<std::string>());
            return true;
        }
        catch (...) { return false; }
    }

    bool BibliotecaPresets::desa (const std::filesystem::path& fitxer) const
    {
        nlohmann::json j;
        j["versio"] = 1;
        j["presets"] = nlohmann::json::array();
        for (const auto& p : usuari)
            j["presets"].push_back ({ { "nom", p.nom }, { "carpeta", p.categoria }, { "descripcio", p.descripcio }, { "estat", p.estat } });
        j["favorits"] = favorits;
        std::error_code ec;
        std::filesystem::create_directories (fitxer.parent_path(), ec);
        auto tmp = fitxer;
        tmp += ".tmp";
        {
            std::ofstream f (tmp, std::ios::binary | std::ios::trunc);
            if (! f) return false;
            f << j.dump (1);
            if (! f) return false;
        }
        std::filesystem::rename (tmp, fitxer, ec);
        if (ec) { std::filesystem::remove (fitxer, ec); std::filesystem::rename (tmp, fitxer, ec); }
        return ! ec;
    }

    void BibliotecaPresets::desaPreset (const Preset& p)
    {
        for (auto& x : usuari) if (x.nom == p.nom) { x = p; return; }
        usuari.push_back (p);
    }
    bool BibliotecaPresets::esborra (const std::string& nom)
    {
        const auto it = std::find_if (usuari.begin(), usuari.end(), [&] (const Preset& p) { return p.nom == nom; });
        if (it == usuari.end()) return false;
        usuari.erase (it);
        favorits.erase (std::remove (favorits.begin(), favorits.end(), clauUsuari (nom)), favorits.end());
        return true;
    }
    bool BibliotecaPresets::reanomena (const std::string& nom, const std::string& nou)
    {
        if (nou.empty() || nou == nom || busca (nou) != nullptr) return false;
        for (auto& p : usuari)
            if (p.nom == nom)
            {
                p.nom = nou;
                for (auto& f : favorits) if (f == clauUsuari (nom)) f = clauUsuari (nou);
                return true;
            }
        return false;
    }
    bool BibliotecaPresets::mou (const std::string& nom, const std::string& carpeta)
    {
        for (auto& p : usuari) if (p.nom == nom) { p.categoria = carpeta; return true; }
        return false;
    }
    const Preset* BibliotecaPresets::busca (const std::string& nom) const
    {
        for (const auto& p : usuari) if (p.nom == nom) return &p;
        return nullptr;
    }
    std::vector<std::string> BibliotecaPresets::carpetes() const
    {
        std::vector<std::string> v;
        for (const auto& p : usuari) if (std::find (v.begin(), v.end(), p.categoria) == v.end()) v.push_back (p.categoria);
        std::sort (v.begin(), v.end());
        return v;
    }
    bool BibliotecaPresets::esFavorit (const std::string& clau) const { return std::find (favorits.begin(), favorits.end(), clau) != favorits.end(); }
    void BibliotecaPresets::commutaFavorit (const std::string& clau)
    {
        const auto it = std::find (favorits.begin(), favorits.end(), clau);
        if (it != favorits.end()) favorits.erase (it); else favorits.push_back (clau);
    }
    std::string BibliotecaPresets::nomLliure (const std::string& base) const
    {
        if (busca (base) == nullptr) return base;
        for (int i = 2;; ++i) { auto n = base + " " + std::to_string (i); if (busca (n) == nullptr) return n; }
    }
}
