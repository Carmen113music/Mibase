// 1.117: la sessió del Song Creator (la frase, la petició i la proposta) en JSON, per desar-la amb el projecte.
// Quan s'obre el projecte, el Creador torna a ser com el vas deixar.

#include "mibase/Creador.h"

#include <nlohmann/json.hpp>

namespace mibase::creador
{
    namespace
    {
        using json = nlohmann::json;

        template <typename T>
        void llegeix (const json& j, const char* k, T& v)
        {
            if (! j.is_object() || ! j.contains (k)) return;
            try { T x = v; j.at (k).get_to (x); v = std::move (x); } catch (...) {}
        }

        json aJson (const PeticioPart& p)
        {
            return { { "intensitat", p.intensitat }, { "instruments", p.instruments }, { "sense", p.sense },
                     { "nomes", p.nomes }, { "entren", p.entren }, { "com", p.com } };
        }
        void deJson (const json& j, PeticioPart& p)
        {
            llegeix (j, "intensitat", p.intensitat); llegeix (j, "instruments", p.instruments); llegeix (j, "sense", p.sense);
            llegeix (j, "nomes", p.nomes); llegeix (j, "entren", p.entren); llegeix (j, "com", p.com);
        }

        json aJson (const SoPaper& s)
        {
            return { { "instrument", s.instrument }, { "estat", s.estat }, { "kit", s.kit }, { "nom", s.nom } };
        }
        void deJson (const json& j, SoPaper& s)
        {
            llegeix (j, "instrument", s.instrument); llegeix (j, "estat", s.estat); llegeix (j, "kit", s.kit); llegeix (j, "nom", s.nom);
        }

        json aJson (const lector::EstadistiquesVeu& e)
        {
            return { { "notes", e.notes }, { "intervals", e.intervals }, { "graus", e.graus }, { "posicio", e.posicio },
                     { "registre", e.registre }, { "frases", e.frases }, { "setzenesFrases", e.setzenesFrases },
                     { "compassos", e.compassos }, { "notaMin", e.notaMin }, { "notaMax", e.notaMax } };
        }
        void deJson (const json& j, lector::EstadistiquesVeu& e)
        {
            llegeix (j, "notes", e.notes); llegeix (j, "intervals", e.intervals); llegeix (j, "graus", e.graus);
            llegeix (j, "posicio", e.posicio); llegeix (j, "registre", e.registre); llegeix (j, "frases", e.frases);
            llegeix (j, "setzenesFrases", e.setzenesFrases); llegeix (j, "compassos", e.compassos);
            llegeix (j, "notaMin", e.notaMin); llegeix (j, "notaMax", e.notaMax);
        }

        json aJson (const lector::EstadistiquesAcomp& e)
        {
            return { { "compassos", e.compassos }, { "ambSo", e.ambSo }, { "atac", e.atac }, { "sostingut", e.sostingut }, { "nivell", e.nivell } };
        }
        void deJson (const json& j, lector::EstadistiquesAcomp& e)
        {
            llegeix (j, "compassos", e.compassos); llegeix (j, "ambSo", e.ambSo); llegeix (j, "atac", e.atac);
            llegeix (j, "sostingut", e.sostingut); llegeix (j, "nivell", e.nivell);
        }

        json aJson (const Part& p)
        {
            json v = json::object();
            for (auto& [k, x] : p.variant) v[std::to_string (k)] = x;
            json m = json::object();
            for (auto& [k, x] : p.musicPart) m[std::to_string (k)] = x;
            return { { "nom", p.nom }, { "compassos", p.compassos }, { "graus", p.graus }, { "acords", p.acords },
                     { "cadenat", p.cadenat }, { "intensitat", p.intensitat }, { "intensitatTriada", p.intensitatTriada },
                     { "calla", p.calla }, { "pads", p.pads }, { "musicAcords", p.musicAcords }, { "variant", v },
                     { "musicPart", m }, { "filtreBateria", p.filtreBateria }, { "musicAcords2", p.musicAcords2 },
                     { "intensitatPaper", p.intensitatPaper },
                     { "arr", { { "entra", p.arr.entra }, { "surt", p.arr.surt }, { "paro", p.arr.paro }, { "pujada", p.arr.pujada },
                                { "anticipa", p.arr.anticipa }, { "cancons", p.arr.cancons } } },
                     { "intensitatApresa", p.intensitatApresa } };
        }
        void deJson (const json& j, Part& p)
        {
            llegeix (j, "nom", p.nom); llegeix (j, "compassos", p.compassos); llegeix (j, "graus", p.graus);
            llegeix (j, "acords", p.acords); llegeix (j, "cadenat", p.cadenat); llegeix (j, "intensitat", p.intensitat);
            llegeix (j, "intensitatTriada", p.intensitatTriada); llegeix (j, "calla", p.calla); llegeix (j, "pads", p.pads);
            llegeix (j, "musicAcords", p.musicAcords); llegeix (j, "filtreBateria", p.filtreBateria);
            llegeix (j, "musicAcords2", p.musicAcords2); llegeix (j, "intensitatPaper", p.intensitatPaper);
            llegeix (j, "intensitatApresa", p.intensitatApresa);
            auto mapaInt = [&] (const char* k, auto& desti)
            {
                if (! j.contains (k) || ! j[k].is_object()) return;
                for (auto& [c, x] : j[k].items())
                    try { desti[std::stoi (c)] = x.get<typename std::decay_t<decltype (desti)>::mapped_type>(); } catch (...) {}
            };
            mapaInt ("variant", p.variant);
            mapaInt ("musicPart", p.musicPart);
            if (j.contains ("arr"))
            {
                const auto& a = j["arr"];
                llegeix (a, "entra", p.arr.entra); llegeix (a, "surt", p.arr.surt); llegeix (a, "paro", p.arr.paro);
                llegeix (a, "pujada", p.arr.pujada); llegeix (a, "anticipa", p.arr.anticipa); llegeix (a, "cancons", p.arr.cancons);
            }
        }
    }

    std::string sessioAText (const std::string& frase, const Peticio& pt, const Proposta& r)
    {
        json pet = { { "estils", pt.estils }, { "etiquetes", pt.etiquetes }, { "tempo", pt.tempo }, { "global", aJson (pt.global) },
                     { "nomes", pt.nomes }, { "tempoDemanat", pt.tempoDemanat },
                     { "referencies", pt.referencies }, { "nomsReferencia", pt.nomsReferencia }, { "noTrobades", pt.noTrobades },
                     { "fidelitat", pt.fidelitat } };   // 1.128
        pet["parts"] = json::object();
        for (auto& [k, x] : pt.parts) pet["parts"][k] = aJson (x);

        json pr = { { "bpm", r.bpm }, { "bpmMin", r.bpmMin }, { "bpmMax", r.bpmMax }, { "to", r.to }, { "menor", r.menor },
                    { "cadenatTempo", r.cadenatTempo }, { "cadenatTon", r.cadenatTon }, { "cadenatEstructura", r.cadenatEstructura },
                    { "banda", r.banda }, { "senseBanda", r.senseBanda }, { "fonts", r.fonts }, { "callaPerFrase", r.callaPerFrase },
                    { "acords2PerFrase", r.acords2PerFrase }, { "musicsBanda", r.musicsBanda }, { "canconsAcomp", r.canconsAcomp },
                    { "paraules", r.paraules }, { "cancons", r.cancons }, { "avis", r.avis } };
        pr["groove"] = { { "hiHa", r.groove.hiHa }, { "bateria", r.groove.bateria }, { "baix", r.groove.baix },
                         { "atacBaix", r.groove.atacBaix }, { "origen", r.groove.origen }, { "cadenat", r.groove.cadenat } };
        pr["parts"] = json::array();
        for (auto& p : r.parts) pr["parts"].push_back (aJson (p));
        pr["sons"] = json::array();
        for (auto& s : r.sons) pr["sons"].push_back (aJson (s));
        pr["extres"] = json::array();
        for (auto& e : r.extres)
            pr["extres"].push_back ({ { "nom", e.nom }, { "demanat", e.demanat }, { "rol", e.rol }, { "font", e.font }, { "music", e.music },
                                      { "so", aJson (e.so) }, { "parts", e.parts }, { "greu", e.greu }, { "perFrase", e.perFrase }, { "autom", e.autom } });
        pr["baixosApresos"] = json::array();
        for (auto& b : r.baixosApresos)
            pr["baixosApresos"].push_back ({ { "nota", b.nota }, { "atac", b.atac }, { "menor", b.menor }, { "pes", b.pes }, { "origen", b.origen } });
        json veuMaj = json::object(), veuMen = json::object();
        for (auto& [k, x] : r.veu.major) veuMaj[k] = aJson (x);
        for (auto& [k, x] : r.veu.menor) veuMen[k] = aJson (x);
        pr["veu"] = { { "major", veuMaj }, { "menor", veuMen }, { "cancons", r.veu.cancons }, { "biblioteca", r.veu.biblioteca } };
        pr["acomp"] = json::object();
        for (auto& [k, x] : r.acomp) pr["acomp"][k] = aJson (x);
        if (! r.guitarresApreses.empty()) pr["guitarresApreses"] = r.guitarresApreses;   // 1.148
        if (r.canconsSols > 0)   // 1.147
        {
            pr["canconsSols"] = r.canconsSols;
            pr["sols"] = json::array();
            for (auto& s : r.sols)
            {
                json ac = json::object();
                for (auto& [k, x] : s.acomp) ac[k] = aJson (x);
                const auto& q = s.papers;
                pr["sols"].push_back ({ { "cancons", s.cancons }, { "acomp", ac },
                                        { "papers", { q.compassos, q.calla, q.rasgueig, q.sostingut, q.arpegi, q.riff, q.power, q.lead } } });
            }
        }
        pr["guitarres"] = json::object();
        for (auto& [k, x] : r.guitarres) pr["guitarres"][k] = { { "patro", x.patro }, { "soAuto", x.soAuto } };

        json j = { { "versio", 1 }, { "frase", frase }, { "peticio", pet }, { "proposta", pr } };
        return j.dump();
    }

    bool sessioDeText (const std::string& text, std::string& frase, Peticio& pt, Proposta& r)
    {
        json j;
        try { j = json::parse (text); } catch (...) { return false; }
        if (! j.is_object()) return false;
        frase.clear();
        pt = {};
        r = {};
        llegeix (j, "frase", frase);
        if (j.contains ("peticio"))
        {
            const auto& p = j["peticio"];
            llegeix (p, "estils", pt.estils); llegeix (p, "etiquetes", pt.etiquetes); llegeix (p, "tempo", pt.tempo);
            llegeix (p, "nomes", pt.nomes); llegeix (p, "tempoDemanat", pt.tempoDemanat);
            llegeix (p, "referencies", pt.referencies); llegeix (p, "nomsReferencia", pt.nomsReferencia);   // 1.128
            llegeix (p, "noTrobades", pt.noTrobades); llegeix (p, "fidelitat", pt.fidelitat);
            if (p.contains ("global")) deJson (p["global"], pt.global);
            if (p.contains ("parts") && p["parts"].is_object())
                for (auto& [k, x] : p["parts"].items()) deJson (x, pt.parts[k]);
        }
        if (j.contains ("proposta"))
        {
            const auto& p = j["proposta"];
            llegeix (p, "bpm", r.bpm); llegeix (p, "bpmMin", r.bpmMin); llegeix (p, "bpmMax", r.bpmMax); llegeix (p, "to", r.to);
            llegeix (p, "menor", r.menor); llegeix (p, "cadenatTempo", r.cadenatTempo); llegeix (p, "cadenatTon", r.cadenatTon);
            llegeix (p, "cadenatEstructura", r.cadenatEstructura); llegeix (p, "banda", r.banda); llegeix (p, "senseBanda", r.senseBanda);
            llegeix (p, "fonts", r.fonts); llegeix (p, "callaPerFrase", r.callaPerFrase); llegeix (p, "acords2PerFrase", r.acords2PerFrase);
            llegeix (p, "musicsBanda", r.musicsBanda); llegeix (p, "canconsAcomp", r.canconsAcomp); llegeix (p, "paraules", r.paraules);
            llegeix (p, "cancons", r.cancons); llegeix (p, "avis", r.avis);
            if (p.contains ("groove"))
            {
                const auto& g = p["groove"];
                llegeix (g, "hiHa", r.groove.hiHa); llegeix (g, "bateria", r.groove.bateria); llegeix (g, "baix", r.groove.baix);
                llegeix (g, "atacBaix", r.groove.atacBaix); llegeix (g, "origen", r.groove.origen); llegeix (g, "cadenat", r.groove.cadenat);
            }
            if (p.contains ("parts") && p["parts"].is_array())
                for (auto& x : p["parts"]) { Part q; deJson (x, q); r.parts.push_back (std::move (q)); }
            if (p.contains ("sons") && p["sons"].is_array())
                for (size_t i = 0; i < r.sons.size() && i < p["sons"].size(); ++i) deJson (p["sons"][i], r.sons[i]);
            if (p.contains ("extres") && p["extres"].is_array())
                for (auto& x : p["extres"])
                {
                    Extra e;
                    llegeix (x, "nom", e.nom); llegeix (x, "demanat", e.demanat); llegeix (x, "rol", e.rol); llegeix (x, "font", e.font);
                    llegeix (x, "music", e.music); llegeix (x, "parts", e.parts); llegeix (x, "greu", e.greu); llegeix (x, "perFrase", e.perFrase); llegeix (x, "autom", e.autom);
                    if (x.contains ("so")) deJson (x["so"], e.so);
                    r.extres.push_back (std::move (e));
                }
            if (p.contains ("baixosApresos") && p["baixosApresos"].is_array())
                for (auto& x : p["baixosApresos"])
                {
                    Proposta::BaixApres b;
                    llegeix (x, "nota", b.nota); llegeix (x, "atac", b.atac); llegeix (x, "menor", b.menor);
                    llegeix (x, "pes", b.pes); llegeix (x, "origen", b.origen);
                    r.baixosApresos.push_back (b);
                }
            if (p.contains ("veu"))
            {
                const auto& v = p["veu"];
                llegeix (v, "cancons", r.veu.cancons); llegeix (v, "biblioteca", r.veu.biblioteca);
                if (v.contains ("major") && v["major"].is_object()) for (auto& [k, x] : v["major"].items()) deJson (x, r.veu.major[k]);
                if (v.contains ("menor") && v["menor"].is_object()) for (auto& [k, x] : v["menor"].items()) deJson (x, r.veu.menor[k]);
            }
            if (p.contains ("acomp") && p["acomp"].is_object())
                for (auto& [k, x] : p["acomp"].items()) deJson (x, r.acomp[k]);
            llegeix (p, "guitarresApreses", r.guitarresApreses);   // 1.148
            if (p.contains ("sols") && p["sols"].is_array())   // 1.147
            {
                llegeix (p, "canconsSols", r.canconsSols);
                for (size_t i = 0; i < r.sols.size() && i < p["sols"].size(); ++i)
                {
                    const auto& s = p["sols"][i];
                    llegeix (s, "cancons", r.sols[i].cancons);
                    if (s.contains ("acomp") && s["acomp"].is_object())
                        for (auto& [k, x] : s["acomp"].items()) deJson (x, r.sols[i].acomp[k]);
                    std::vector<int> v;
                    llegeix (s, "papers", v);
                    auto& q = r.sols[i].papers;
                    int* camps[8] = { &q.compassos, &q.calla, &q.rasgueig, &q.sostingut, &q.arpegi, &q.riff, &q.power, &q.lead };
                    for (size_t j = 0; j < 8 && j < v.size(); ++j) *camps[j] = v[j];
                }
            }
            if (p.contains ("guitarres") && p["guitarres"].is_object())
                for (auto& [k, x] : p["guitarres"].items())
                {
                    auto& g = r.guitarres[k];
                    llegeix (x, "patro", g.patro); llegeix (x, "soAuto", g.soAuto);
                }
        }
        return true;
    }
}
