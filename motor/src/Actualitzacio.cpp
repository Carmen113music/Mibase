// 1.98: l'actualització automàtica (vegeu Actualitzacio.h).

#include "mibase/Actualitzacio.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <tuple>

namespace mibase::actualitzacio
{
    std::string urlUltimaVersio() { return "https://api.github.com/repos/Carmen113music/Mibase/releases/latest"; }
    std::string paginaVersions() { return "https://github.com/Carmen113music/Mibase/releases"; }

    bool llegeixVersio (const std::string& text, int& a, int& b, int& c)
    {
        std::string t = text;
        while (! t.empty() && (t[0] == 'v' || t[0] == 'V' || t[0] == ' ')) t.erase (0, 1);
        a = b = c = 0;
        int n = 0;
        char resta = 0;
        if (std::sscanf (t.c_str(), "%d.%d.%d%c", &a, &b, &c, &resta) >= 3) n = 3;
        else if (std::sscanf (t.c_str(), "%d.%d%c", &a, &b, &resta) >= 2) { c = 0; n = 2; }
        return n >= 2 && a >= 0 && b >= 0 && c >= 0;
    }

    bool esMesNova (const std::string& nova, const std::string& actual)
    {
        int a1, b1, c1, a2, b2, c2;
        if (! llegeixVersio (nova, a1, b1, c1) || ! llegeixVersio (actual, a2, b2, c2)) return false;
        return std::tie (a1, b1, c1) > std::tie (a2, b2, c2);
    }

    std::string senseMarques (const std::string& t)
    {
        std::string r;
        for (size_t i = 0; i < t.size(); ++i)
        {
            if (t[i] == '*' || t[i] == '`') continue;
            if (t[i] == '\r') continue;
            r += t[i];
        }
        return r;
    }

    std::optional<Versio> llegeixVersioGitHub (const std::string& json)
    {
        try
        {
            const auto j = nlohmann::json::parse (json);
            if (! j.is_object() || ! j.contains ("tag_name") || ! j["tag_name"].is_string()) return std::nullopt;
            Versio v;
            int a, b, c;
            if (! llegeixVersio (j["tag_name"].get<std::string>(), a, b, c)) return std::nullopt;
            v.versio = std::to_string (a) + "." + std::to_string (b) + "." + std::to_string (c);
            if (j.contains ("body") && j["body"].is_string()) v.notes = senseMarques (j["body"].get<std::string>());
            if (j.contains ("assets") && j["assets"].is_array())
                for (auto& as : j["assets"])
                {
                    if (! as.is_object() || ! as.contains ("name") || ! as.contains ("browser_download_url")) continue;
                    const auto nom = as["name"].get<std::string>();
                    if (nom.size() > 4 && nom.compare (nom.size() - 4, 4, ".exe") == 0 && nom.find ("instalador") != std::string::npos)
                        v.urlInstalador = as["browser_download_url"].get<std::string>();
                }
            if (v.urlInstalador.empty()) return std::nullopt;
            return v;
        }
        catch (...) { return std::nullopt; }
    }

    bool contrasenyaCorrecta (const std::string& c)
    {
        // FNV-1a de 64 bits (no és seguretat de debò: és una barrera per a curiosos)
        uint64_t h = 14695981039346656037ull;
        for (unsigned char ch : c) { h ^= ch; h *= 1099511628211ull; }
        return h == 0x456c3a18181fa7ecull;
    }
}
