#include "mibase/Internet.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <sstream>

namespace mibase::internet
{
    using json = nlohmann::json;

    namespace
    {
        std::string minuscules (std::string s)
        {
            for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
            return s;
        }
        std::string retalla (const std::string& s)
        {
            const auto a = s.find_first_not_of (" \t\r\n"), b = s.find_last_not_of (" \t\r\n");
            return a == std::string::npos ? std::string() : s.substr (a, b - a + 1);
        }
        std::string escapaLucene (const std::string& s)
        {
            std::string r;
            for (char c : s) { if (c == '"' || c == '\\') r.push_back ('\\'); r.push_back (c); }
            return r;
        }
    }

    std::string agentUsuari (const std::string& versio) { return "Mibase/" + versio + " ( https://github.com/Carmen113music/Mibase )"; }

    std::string codificaUrl (const std::string& text)
    {
        static const char* hex = "0123456789ABCDEF";
        std::string r;
        for (unsigned char c : text)
        {
            if (std::isalnum (c) || c == '-' || c == '_' || c == '.' || c == '~') r.push_back ((char) c);
            else { r.push_back ('%'); r.push_back (hex[c >> 4]); r.push_back (hex[c & 15]); }
        }
        return r;
    }

    std::string urlCercaDisc (const std::string& grup, const std::string& disc)
    {
        const auto q = "releasegroup:\"" + escapaLucene (disc) + "\" AND artist:\"" + escapaLucene (grup) + "\"";
        return "https://musicbrainz.org/ws/2/release-group/?query=" + codificaUrl (q) + "&fmt=json&limit=3";
    }
    std::string urlGeneresDisc (const std::string& id) { return "https://musicbrainz.org/ws/2/release-group/" + codificaUrl (id) + "?inc=genres+tags&fmt=json"; }
    std::string urlCercaGrup (const std::string& grup)
    {
        return "https://musicbrainz.org/ws/2/artist/?query=" + codificaUrl ("artist:\"" + escapaLucene (grup) + "\"") + "&fmt=json&limit=1";
    }
    std::string urlCercaCanco (const std::string& grup, const std::string& titol)
    {
        const auto q = "recording:\"" + escapaLucene (titol) + "\" AND artist:\"" + escapaLucene (grup) + "\"";
        return "https://musicbrainz.org/ws/2/recording/?query=" + codificaUrl (q) + "&fmt=json&limit=5";
    }
    std::string urlEtiquetesCanco (const std::string& id) { return "https://musicbrainz.org/ws/2/recording/" + codificaUrl (id) + "?inc=genres+tags&fmt=json"; }
    std::string urlEtiquetesLastfm (const std::string& grup, const std::string& titol, const std::string& clau)
    {
        return "https://ws.audioscrobbler.com/2.0/?method=track.gettoptags&autocorrect=1&format=json&artist=" + codificaUrl (grup)
             + "&track=" + codificaUrl (titol) + "&api_key=" + codificaUrl (clau);
    }

    std::string idDelDisc (const std::string& text)
    {
        try
        {
            const auto j = json::parse (text);
            if (! j.contains ("release-groups") || ! j["release-groups"].is_array()) return {};
            for (auto& rg : j["release-groups"])
                if (rg.value ("score", 0) >= 80 && rg.contains ("id") && rg["id"].is_string()) return rg["id"].get<std::string>();
        }
        catch (...) {}
        return {};
    }

    std::string idDeLaCanco (const std::string& text)
    {
        try
        {
            const auto j = json::parse (text);
            if (! j.contains ("recordings") || ! j["recordings"].is_array()) return {};
            for (auto& r : j["recordings"])
                if (r.value ("score", 0) >= 80 && r.contains ("id") && r["id"].is_string()) return r["id"].get<std::string>();
        }
        catch (...) {}
        return {};
    }

    std::vector<std::pair<std::string, int>> etiquetesMusicBrainz (const std::string& text)
    {
        std::vector<std::pair<std::string, int>> r;
        try
        {
            const auto j = json::parse (text);
            for (const char* clau : { "genres", "tags" })
                if (j.contains (clau) && j[clau].is_array())
                    for (auto& g : j[clau])
                        if (g.contains ("name") && g["name"].is_string())
                        {
                            const auto n = minuscules (g["name"].get<std::string>());
                            const int c = g.value ("count", 1);
                            auto it = std::find_if (r.begin(), r.end(), [&] (auto& p) { return p.first == n; });
                            if (it == r.end()) r.push_back ({ n, c }); else it->second = std::max (it->second, c);
                        }
        }
        catch (...) {}
        std::stable_sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        return r;
    }

    std::vector<std::string> generes (const std::string& text)
    {
        std::vector<std::pair<int, std::string>> v;
        try
        {
            auto j = json::parse (text);
            // una cerca d'artistes: el primer resultat
            if (j.contains ("artists") && j["artists"].is_array() && ! j["artists"].empty()) j = j["artists"][0];
            for (const char* clau : { "genres", "tags" })
            {
                if (! j.contains (clau) || ! j[clau].is_array()) continue;
                for (auto& g : j[clau])
                    if (g.contains ("name") && g["name"].is_string()) v.push_back ({ -g.value ("count", 0), g["name"].get<std::string>() });
                if (! v.empty()) break;   // els gèneres, si n'hi ha; si no, les etiquetes
            }
        }
        catch (...) {}
        std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        std::vector<std::string> r;
        for (auto& [c, n] : v) if (std::find (r.begin(), r.end(), n) == r.end()) r.push_back (n);
        return r;
    }

    std::vector<std::pair<std::string, int>> etiquetesLastfm (const std::string& text)
    {
        std::vector<std::pair<std::string, int>> r;
        try
        {
            const auto j = json::parse (text);
            if (! j.contains ("toptags") || ! j["toptags"].contains ("tag")) return r;
            auto t = j["toptags"]["tag"];
            if (t.is_object()) t = json::array ({ t });   // amb una sola etiqueta, Last.fm no posa llista
            for (auto& x : t)
            {
                if (! x.contains ("name")) continue;
                int c = 0;
                if (x.contains ("count")) c = x["count"].is_number() ? x["count"].get<int>() : std::atoi (x["count"].get<std::string>().c_str());
                r.push_back ({ minuscules (x["name"].get<std::string>()), c });
            }
        }
        catch (...) {}
        std::stable_sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        return r;
    }

    std::vector<std::pair<std::string, std::string>> taula (const std::string& text)
    {
        std::vector<std::pair<std::string, std::string>> r;
        std::istringstream is (text);
        std::string l;
        while (std::getline (is, l))
        {
            if (const auto c = l.find ('#'); c == 0) continue;
            const auto e = l.find ('=');
            if (e == std::string::npos) continue;
            auto a = minuscules (retalla (l.substr (0, e))), b = retalla (l.substr (e + 1));
            if (! b.empty() && b[0] == '#') b = b.substr (1);
            if (! a.empty() && ! b.empty()) r.push_back ({ a, cancons::netejaEtiqueta (b) });
        }
        return r;
    }

    std::string taulaPerDefecte()
    {
        return "# Etiquetes de Last.fm (en anglès) = etiqueta de Mibase. Una per línia; les línies amb # al començament no compten.\n"
               "energetic = canyera\nheavy = canyera\naggressive = canyera\nloud = canyera\npowerful = canyera\nhigh energy = canyera\n"
               "mellow = íntima\nchill = íntima\ncalm = íntima\nsoft = íntima\nballad = íntima\nquiet = íntima\nintimate = íntima\nslow = íntima\nacoustic = acústica\n"
               "anthem = himne\nepic = himne\nstadium rock = himne\n"
               "catchy = corejable\nsing-along = corejable\nsingalong = corejable\n"
               "sad = melancòlica\nmelancholic = melancòlica\nmelancholy = melancòlica\n"
               "happy = alegre\nupbeat = alegre\nfeel good = alegre\nfun = alegre\n"
               "dark = fosca\nmoody = fosca\n"
               "dance = ballable\ndanceable = ballable\ngroovy = ballable\nfunky = ballable\n"
               "love = romàntica\nromantic = romàntica\nlove songs = romàntica\n"
               "instrumental = instrumental\nlive = directe\n"
               "# També serveix per a les que proposa Mibase escoltant la cançó (en català). Per exemple:\n"
               "# agressiva = canyera\n";
    }

    std::vector<std::string> tradueix (const std::vector<std::pair<std::string, int>>& lastfm,
                                       const std::vector<std::pair<std::string, std::string>>& t, int pesMinim)
    {
        std::vector<std::string> r;
        for (auto& [nom, pes] : lastfm)
        {
            if (pes < pesMinim) continue;
            for (auto& [a, b] : t)
                if (a == nom && std::find (r.begin(), r.end(), b) == r.end()) r.push_back (b);
        }
        return r;
    }

    std::string estilSuggerit (const std::vector<std::string>& generes, const std::vector<std::string>& estils)
    {
        // 1.62: només si es diu igual (abans, «alternative rock» triava qualsevol estil amb «rock»)
        for (auto& g : generes)
            for (auto& e : estils)
                if (minuscules (e) == minuscules (g)) return e;
        if (generes.empty()) return {};
        auto r = generes.front();
        if (! r.empty()) r[0] = (char) std::toupper ((unsigned char) r[0]);
        return r;
    }
}
