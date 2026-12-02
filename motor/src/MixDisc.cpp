#include "mibase/MixAssistant.h"

#include <fstream>
#include <nlohmann/json.hpp>

/** 1.29: els resultats del Mix Assistant, en un fitxer al costat del projecte («<cançó>.mixassistant.json»).
    No van dins del projecte: així no engreixen el fitxer ni el Desfés, i si es perden només cal tornar a analitzar. */
namespace mibase::mix
{
    namespace
    {
        using json = nlohmann::json;

        json aJson (const Identificacio& i)
        {
            return { { "instrument", clauInstrument (i.instrument) }, { "confianca", (int) i.confianca }, { "perque", i.perque }, { "triatPerTu", i.triatPerTu } };
        }
        Identificacio identDe (const json& j)
        {
            Identificacio i;
            i.instrument = instrumentDeClau (j.value ("instrument", std::string()));
            i.confianca = (Confianca) std::clamp (j.value ("confianca", 2), 0, 2);
            i.perque = j.value ("perque", std::string());
            i.triatPerTu = j.value ("triatPerTu", false);
            return i;
        }
        json aJson (const Incidencia& i)
        {
            const auto& p = i.proposta;
            return { { "id", i.id }, { "pista", i.pista }, { "prioritat", (int) i.prioritat }, { "confianca", (int) i.confianca },
                     { "titol", i.titol }, { "queVeig", i.queVeig }, { "perque", i.perque }, { "solucio", i.solucio }, { "detalls", i.detalls },
                     { "on", i.on }, { "gravetat", i.gravetat }, { "altres", i.altres }, { "pistes", i.pistes }, { "origen", i.origen },
                     { "deMescla", i.deMescla },
                     { "proposta", { { "tipus", (int) p.tipus }, { "freq", p.freq }, { "guany", p.guany }, { "q", p.q }, { "ratio", p.ratio },
                                     { "reduccioDb", p.reduccioDb }, { "atacMs", p.atacMs }, { "alliberamentMs", p.alliberamentMs },
                                     { "abans", p.abans }, { "despres", p.despres }, { "pendent", p.pendent }, { "eina", p.eina } } } };
        }
        Incidencia incidenciaDe (const json& j)
        {
            Incidencia i;
            i.id = j.value ("id", std::string());
            i.pista = j.value ("pista", std::string());
            i.prioritat = (Prioritat) std::clamp (j.value ("prioritat", 1), 0, 2);
            i.confianca = (Confianca) std::clamp (j.value ("confianca", 1), 0, 2);
            i.titol = j.value ("titol", std::string());
            i.queVeig = j.value ("queVeig", std::string());
            i.perque = j.value ("perque", std::string());
            i.solucio = j.value ("solucio", std::string());
            i.detalls = j.value ("detalls", std::string());
            i.on = j.value ("on", std::string());
            i.gravetat = j.value ("gravetat", 0.0f);
            i.altres = j.value ("altres", std::vector<std::string>());
            i.pistes = j.value ("pistes", std::vector<std::string>());
            i.origen = j.value ("origen", false);
            i.deMescla = j.value ("deMescla", false);
            if (j.contains ("proposta") && j["proposta"].is_object())
            {
                const auto& q = j["proposta"];
                auto& p = i.proposta;
                p.tipus = (Proposta::Tipus) std::clamp (q.value ("tipus", 0), 0, (int) Proposta::Panorama);
                p.freq = q.value ("freq", 0.0f); p.guany = q.value ("guany", 0.0f); p.q = q.value ("q", 0.7f);
                p.ratio = q.value ("ratio", 0.0f); p.reduccioDb = q.value ("reduccioDb", 0.0f);
                p.atacMs = q.value ("atacMs", 0.0f); p.alliberamentMs = q.value ("alliberamentMs", 0.0f);
                p.abans = q.value ("abans", 0.0f); p.despres = q.value ("despres", 0.0f);
                p.pendent = q.value ("pendent", 1); p.eina = q.value ("eina", std::string());
            }
            return i;
        }
        json llista (const std::vector<Incidencia>& v) { json a = json::array(); for (const auto& i : v) a.push_back (aJson (i)); return a; }
        std::vector<Incidencia> llistaDe (const json& j, const char* clau)
        {
            std::vector<Incidencia> v;
            if (j.contains (clau) && j[clau].is_array()) for (const auto& e : j[clau]) if (e.is_object()) v.push_back (incidenciaDe (e));
            return v;
        }
    }

    bool desaResultats (const std::filesystem::path& f, const ResultatsDesats& r)
    {
        json j;
        j["versio"] = 1;
        j["quan"] = r.quan;
        j["numAnalisi"] = r.numAnalisi;
        json fs = json::array();
        for (const auto& x : r.files)
            fs.push_back ({ { "id", x.id }, { "ident", aJson (x.ident) }, { "analitzada", x.analitzada }, { "motiu", x.motiu },
                            { "resum", x.diag.resum }, { "mesures", x.diag.mesures }, { "nom", x.diag.nom }, { "incidencies", llista (x.diag.incidencies) } });
        j["files"] = fs;
        j["globals"] = llista (r.globals);
        json b = json::array();
        for (const auto& c : r.balanc)
            b.push_back ({ { "pista", c.pista }, { "nom", c.nom }, { "faderAbans", c.faderAbans }, { "fader", c.fader }, { "panAbans", c.panAbans }, { "pan", c.pan } });
        j["balanc"] = b;
        json sg = json::array();
        for (const auto& e : r.seguiment) sg.push_back ({ { "estat", (int) e.estat }, { "id", e.id }, { "pista", e.pista }, { "titol", e.titol } });
        j["seguiment"] = sg;
        json cs = json::array();
        for (const auto& c : r.correccions)
            cs.push_back ({ { "incidencia", c.incidencia }, { "pista", c.lloc.pista }, { "insert", c.lloc.insert }, { "banda", c.lloc.banda },
                            { "aplicada", c.aplicada }, { "analisi", c.analisi }, { "extres", c.extres } });
        j["correccions"] = cs;
        json cv = json::array();
        for (const auto& [meu, t] : r.conversa) cv.push_back ({ { "meu", meu }, { "text", t } });
        j["conversa"] = cv;
        std::error_code ec;
        const auto tmp = f.string() + ".tmp";
        {
            std::ofstream o (tmp, std::ios::binary);
            if (! o) return false;
            o << j.dump (1);
            if (! o) return false;
        }
        std::filesystem::rename (tmp, f, ec);
        return ! ec;
    }

    std::optional<ResultatsDesats> llegeixResultats (const std::filesystem::path& f)
    {
        std::ifstream i (f, std::ios::binary);
        if (! i) return std::nullopt;
        json j = json::parse (i, nullptr, false);
        if (j.is_discarded() || ! j.is_object()) return std::nullopt;
        ResultatsDesats r;
        r.quan = j.value ("quan", std::string());
        r.numAnalisi = j.value ("numAnalisi", 0);
        if (j.contains ("files") && j["files"].is_array())
            for (const auto& e : j["files"])
            {
                if (! e.is_object()) continue;
                ResultatsDesats::Fila x;
                x.id = e.value ("id", std::string());
                if (e.contains ("ident") && e["ident"].is_object()) x.ident = identDe (e["ident"]);
                x.analitzada = e.value ("analitzada", false);
                x.motiu = e.value ("motiu", std::string());
                x.diag.pista = x.id;
                x.diag.nom = e.value ("nom", std::string());
                x.diag.resum = e.value ("resum", std::string());
                x.diag.mesures = e.value ("mesures", std::string());
                x.diag.identificacio = x.ident;
                x.diag.incidencies = llistaDe (e, "incidencies");
                if (! x.id.empty()) r.files.push_back (std::move (x));
            }
        r.globals = llistaDe (j, "globals");
        if (j.contains ("balanc") && j["balanc"].is_array())
            for (const auto& e : j["balanc"])
                if (e.is_object())
                    r.balanc.push_back ({ e.value ("pista", std::string()), e.value ("nom", std::string()), e.value ("faderAbans", 0.0), e.value ("fader", 0.0),
                                          e.value ("panAbans", 0.0), e.value ("pan", 0.0) });
        if (j.contains ("seguiment") && j["seguiment"].is_array())
            for (const auto& e : j["seguiment"])
                if (e.is_object())
                    r.seguiment.push_back ({ (Evolucio::Estat) std::clamp (e.value ("estat", 2), 0, 4), e.value ("id", std::string()),
                                             e.value ("pista", std::string()), e.value ("titol", std::string()) });
        if (j.contains ("correccions") && j["correccions"].is_array())
            for (const auto& e : j["correccions"])
            {
                if (! e.is_object()) continue;
                ResultatsDesats::Corr c;
                c.incidencia = e.value ("incidencia", std::string());
                c.lloc.pista = e.value ("pista", std::string());
                c.lloc.insert = e.value ("insert", std::string());
                c.lloc.banda = e.value ("banda", -1);
                c.aplicada = e.value ("aplicada", false);
                c.analisi = e.value ("analisi", -1);
                c.extres = e.value ("extres", std::vector<int>());
                if (! c.incidencia.empty() && c.lloc.valid()) r.correccions.push_back (c);
            }
        if (j.contains ("conversa") && j["conversa"].is_array())
            for (const auto& e : j["conversa"])
                if (e.is_object()) r.conversa.push_back ({ e.value ("meu", false), e.value ("text", std::string()) });
        return r;
    }
}
