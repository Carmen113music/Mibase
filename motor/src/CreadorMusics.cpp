// 1.75: el Creador amb els músics importats de Jammer (Musics.h). Tria una banda que encaixi amb l'estil i el tempo,
// li fa tocar cada part (Intro, Groove 1 o 2 segons la intensitat, Ending...) amb els redobles al final de cada frase,
// i en fa el so per escoltar la proposta.

#include "mibase/VocalMelody.h"
#include "mibase/Creador.h"
#include "mibase/Atmos.h"
#include "mibase/Guitarra.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <set>

namespace mibase::creador
{
    namespace
    {
        std::string minuscules (std::string s)
        {
            for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
            return s;
        }
        bool conte (const std::string& s, const char* q) { return s.find (q) != std::string::npos; }

        // Quins estils de Jammer encaixen amb els estils i les etiquetes de la petició (pes 1 = el principal)
        std::map<std::string, double> estilsJammer (const Peticio& p)
        {
            std::map<std::string, double> r;
            auto posa = [&] (std::initializer_list<const char*> l, double w) { for (auto* e : l) r[e] = std::max (r[e], w); };
            std::string tot;
            for (auto& e : p.estils) tot += " " + minuscules (e);
            for (auto& [e, v] : p.etiquetes) if (v > 0.05) tot += " " + minuscules (e);
            if (conte (tot, "blues")) posa ({ "blues", "slow shufflin' blues", "route 66 shuffle", "shuffle" }, 1.0);
            if (conte (tot, "funk")) posa ({ "funk" }, 1.0);
            if (conte (tot, "soul") || conte (tot, "r&b") || conte (tot, "rnb")) posa ({ "r&b", "funk" }, 1.0);
            if (conte (tot, "reggae") || conte (tot, "ska")) posa ({ "reggae" }, 1.0);
            if (conte (tot, "country") || conte (tot, "folk") || conte (tot, "americana")) posa ({ "country", "country swing", "bluegrass" }, 1.0);
            if (conte (tot, "bluegrass")) posa ({ "bluegrass" }, 1.0);
            if (conte (tot, "jazz") || conte (tot, "swing")) posa ({ "jazz", "jazz swing", "jazz swing ballad" }, 1.0);
            if (conte (tot, "latin") || conte (tot, "rumba") || conte (tot, "salsa") || conte (tot, "bossa") || conte (tot, "flamen")) posa ({ "latin", "tex-mex" }, 1.0);
            if (conte (tot, "dance") || conte (tot, "electr") || conte (tot, "house") || conte (tot, "techno") || conte (tot, "disco")) posa ({ "dance", "house" }, 1.0);
            if (conte (tot, "hip") || conte (tot, "rap") || conte (tot, "trap")) posa ({ "hip hop" }, 1.0);
            if (conte (tot, "gospel") || conte (tot, "inspira")) posa ({ "inspirational" }, 1.0);
            if (conte (tot, "rock") || conte (tot, "indie") || conte (tot, "punk") || conte (tot, "grunge") || conte (tot, "metal")
                || conte (tot, "estadi") || conte (tot, "canyer")) posa ({ "rock" }, 1.0);
            if (conte (tot, "pop") || conte (tot, "mainstream") || conte (tot, "indie")) posa ({ "pop" }, 1.0);
            if (r.empty()) posa ({ "rock", "pop" }, 1.0);   // per defecte (en Roger toca en una banda d'indie)
            else { if (! r.count ("rock")) r["rock"] = 0.15; if (! r.count ("pop")) r["pop"] = 0.15; }
            return r;
        }

        // El nom de la variant diu el caràcter: lenta (Ballad, Slow) o ràpida (Upbeat, Fast)
        double pesTempo (const std::string& variant, double bpm)
        {
            const auto v = minuscules (variant);
            const bool lenta = conte (v, "ballad") || conte (v, "slow") || conte (v, "serene");
            const bool rapida = conte (v, "upbeat") || conte (v, "fast") || conte (v, "quick") || conte (v, "double");
            if (lenta) return bpm < 95.0 ? 2.0 : bpm < 115.0 ? 0.6 : 0.15;
            if (rapida) return bpm > 125.0 ? 2.0 : bpm > 105.0 ? 0.8 : 0.2;
            return 1.0;
        }


        // ---- per tocar una banda ----
        struct Toca
        {
            const musics::Biblioteca& bib;
            musics::Banda banda;
            std::map<musics::Rol, std::pair<std::string, int>> preferit;   // instrument i número triats per a la cançó

            const musics::Music* busca (musics::Rol rol, const std::string& part, const std::string& instrument) const
            {
                const musics::Music* millor = nullptr;
                int puntsMillor = -1;
                const auto& pref = preferit.count (rol) ? preferit.at (rol) : std::pair<std::string, int> {};
                for (auto i : banda.musics)
                {
                    const auto& m = bib.musics[i];
                    if (m.rol != rol || m.part != part || m.patrons.empty()) continue;
                    if (! instrument.empty() && m.instrument != instrument) continue;
                    int punts = 0;
                    if (m.instrument == pref.first) punts += 10;
                    if (m.numero == pref.second) punts += 5;
                    punts -= std::min (m.numero, 4);
                    if (punts > puntsMillor) { puntsMillor = punts; millor = &m; }
                }
                return millor;
            }
            bool hiHa (musics::Rol rol, const std::string& part) const { return busca (rol, part, {}) != nullptr; }
            // les peces de bateria d'una part (una per instrument: bombo, caixa, charles...)
            std::vector<const musics::Music*> peces (const std::string& part) const
            {
                std::map<std::string, const musics::Music*> m;
                for (auto i : banda.musics)
                {
                    const auto& x = bib.musics[i];
                    if (x.rol != musics::Rol::Peca || x.part != part || x.patrons.empty()) continue;
                    auto& a = m[x.instrument];
                    if (a == nullptr || x.numero < a->numero) a = &x;
                }
                std::vector<const musics::Music*> v;
                for (auto& [k, x] : m) v.push_back (x);
                return v;
            }
        };

        musics::Rol rolBateria (const Toca& t)
        {
            return t.banda.te (t.bib, musics::Rol::Bateria) ? musics::Rol::Bateria : musics::Rol::Peca;
        }

        std::vector<std::string> grooves (int niv)
        {
            if (niv >= 2) return { "Groove 2", "Groove", "Groove 1", "Groove 1_2 Time" };
            return { "Groove 1", "Groove", "Groove 2", "Groove 1_2 Time" };
        }
        std::vector<std::string> fillsDe (const std::string& groove)
        {
            if (groove == "Groove 2") return { "Fill 2", "Fill 1", "Fill", "End of Section", "End of Verse Fill", "Break" };
            return { "Fill 1", "Fill 2", "Fill", "End of Section", "End of Verse Fill", "Break" };
        }

        // La part de Jammer que toca un músic (rol) a una part de la cançó; buit si no en té cap
        std::string partDe (const Toca& t, musics::Rol rol, const std::vector<std::string>& candidats)
        {
            for (auto& c : candidats)
            {
                if (rol == musics::Rol::Peca ? ! t.peces (c).empty() : t.hiHa (rol, c)) return c;
            }
            return {};
        }
    }

    int numMusics (const Proposta& r) { return numPapers + (int) r.extres.size(); }

    const SoPaper& soDe (const Proposta& r, int paper)
    {
        static const SoPaper buit;
        if (paper >= numPapers && paper < numMusics (r)) return r.extres[(size_t) (paper - numPapers)].so;
        if (paper < 0 || paper >= numPapers) return buit;
        return r.sons[(size_t) paper];
    }
    SoPaper& soDe (Proposta& r, int paper)
    {
        if (paper >= numPapers && paper < numMusics (r)) return r.extres[(size_t) (paper - numPapers)].so;
        return r.sons[(size_t) std::clamp (paper, 0, numPapers - 1)];
    }

    std::string nomInstrument (const std::string& music)
    {
        // 1.82: el nom en català de l'instrument d'un músic de Jammer («Acoustic Guitar Strum» → «Guitarra rasguejada»)
        const auto m = minuscules (music);
        auto hi = [&] (const char* x) { return m.find (x) != std::string::npos; };
        if (m.empty()) return {};
        if (hi ("guitar"))
        {
            if (hi ("picking") || hi ("arpeg") || hi ("fingerpick")) return "Guitarra arpegiada";
            if (hi ("strum")) return "Guitarra rasguejada";
            if (hi ("distort") || hi ("overdrive") || hi ("lead")) return "Guitarra distorsionada";
            if (hi ("acoustic") || hi ("nylon") || hi ("steel")) return "Guitarra ac\xC3\xBAstica";
            if (hi ("electric") || hi ("clean") || hi ("jazz")) return "Guitarra el\xC3\xA8" "ctrica";
            return "Guitarra";
        }
        if (hi ("electric piano") || hi ("rhodes") || hi ("wurl") || hi ("e.piano") || hi ("epiano")) return "Piano el\xC3\xA8" "ctric";
        if (hi ("piano")) return "Piano";
        if (hi ("organ")) return "Orgue";
        if (hi ("clav")) return "Clavinet";
        if (hi ("string")) return "Cordes";
        if (hi ("pad")) return "Pad";
        if (hi ("synth")) return "Sinte";
        if (hi ("brass") || hi ("horn") || hi ("trumpet") || hi ("sax")) return "Metalls";
        if (hi ("banjo")) return "Banjo";
        if (hi ("accordion")) return "Acordi\xC3\xB3";
        if (hi ("mandolin")) return "Mandol\xC3\xADna";
        if (hi ("vibra") || hi ("marimba")) return "Vibr\xC3\xA0" "fon";
        return {};
    }

    std::string nomMusic (const Proposta& r, int paper)
    {
        static const char* noms[4] = { "Bateria", "Baix", "Acords", "Acords 2" };
        if (paper == PaperAcords && esGuitarraMibase (r, paper))   // 1.92
        {
            bool repetit = false;
            for (auto& e : r.extres) repetit = repetit || e.nom == "Guitarra";
            return repetit ? "Guitarra (la resta)" : "Guitarra";
        }
        if (paper == PaperAcords || paper == PaperAcords2)
        {
            // 1.82: «Acords» porta el nom de l'instrument que toca (Guitarra, Piano, Orgue...), perquè es vegi quin so cal
            auto nom = nomInstrument (musicDe (r, paper));
            if (nom.empty()) return noms[paper];
            const auto altre = paper == PaperAcords2 && fontDe (r, PaperAcords).size() ? nomInstrument (musicDe (r, PaperAcords)) : std::string();
            bool repetit = nom == altre;
            for (auto& e : r.extres) repetit = repetit || e.nom == nom;
            return repetit ? nom + (paper == PaperAcords ? " (la resta)" : " 2") : nom;
        }
        if (paper >= 0 && paper < numPapers) return noms[paper];
        if (paper < numMusics (r)) return r.extres[(size_t) (paper - numPapers)].nom;
        return {};
    }

    bool tocaALaPart (const Proposta& r, int paper, const Part& pt)
    {
        if (paper >= 0 && paper < numPapers) return ! pt.calla[(size_t) paper];
        if (paper >= numMusics (r)) return false;
        if (r.extres[(size_t) (paper - numPapers)].rol == 2 && r.extres[(size_t) (paper - numPapers)].font == "x") return false;   // 1.91: la veu no canta
        const auto& v = r.extres[(size_t) (paper - numPapers)].parts;
        return v.empty() || std::find (v.begin(), v.end(), pt.nom) != v.end();
    }

    std::string fontDe (const Proposta& r, int paper)
    {
        if (paper >= numPapers && paper < numMusics (r))   // 1.81: els extres
        {
            const auto& ex = r.extres[(size_t) (paper - numPapers)];
            if (ex.rol == 1 || ex.rol == 2 || ex.font == "-" || ex.font == "x" || ex.font == "g") return {};   // 1.91: la veu no és de cap banda (1.92: ni la guitarra de Mibase)
            return ex.font.empty() || ex.font == "=" ? r.banda : ex.font;
        }
        if (paper < 0 || paper >= numPapers) return {};
        const auto& f = r.fonts[(size_t) paper];
        if (f == "-" || f == "x" || f == "g") return {};
        if (paper == PaperAcords2) return f == "=" ? r.banda : f;   // 1.78: buit = cap segon instrument d'acords
        return f.empty() || f == "=" ? r.banda : f;
    }

    bool calla (const Proposta& r, int paper)
    {
        return paper >= 0 && paper < numPapers && r.fonts[(size_t) paper] == "x";
    }

    void aplicaInstruments (Proposta& r, const Peticio& p)
    {
        const auto& ins = p.global.instruments;
        const auto& sense = p.global.sense;
        auto demana = [&] (std::initializer_list<const char*> l) { for (auto* x : l) if (std::find (ins.begin(), ins.end(), x) != ins.end()) return true; return false; };
        auto treu = [&] (const char* x) { return std::find (sense.begin(), sense.end(), x) != sense.end(); };
        // el que havia fet callar una frase d'abans torna a tocar (el que en Roger ha triat al menú, no)
        for (int k = 0; k < numPapers; ++k)
            if (r.callaPerFrase[(size_t) k]) { if (r.fonts[(size_t) k] == "x") r.fonts[(size_t) k].clear(); r.callaPerFrase[(size_t) k] = false; }
        auto callat = [&] (int k) { r.fonts[(size_t) k] = "x"; r.callaPerFrase[(size_t) k] = true; };
        (void) demana;
        if (treu ("bateria") || (p.nomes && ! demana ({ "bateria" }))) callat (PaperBateria);
        if (treu ("baix") || (p.nomes && ! demana ({ "baix" }))) callat (PaperBaix);
        // 1.82: els instruments d'acords i els pads són músics amb el seu nom (aplicaPerParts); «només...»: l'Acords genèric calla
        if ((p.nomes && ! demana ({ "acords" })) || treu ("acords")) callat (PaperAcords);
        if (p.nomes) r.fonts[PaperAcords2] = "";
        aplicaPerParts (r, p);
        triaGuitarres (r);   // 1.92: les guitarres de Mibase, amb el seu patró i so
    }

    namespace
    {
        bool esAcords (const std::string& d) { return d != "bateria" && d != "baix" && d != "veus" && d != "pads" && d != "sinte lead"; }
        std::string nomBonic (const std::string& d)
        {
            if (d.empty()) return d;
            if (d == "guitarres") return "Guitarra";   // 1.85: «amb guitarra» (el parser diu «guitarres»)
            std::string n = d;
            n[0] = (char) std::toupper ((unsigned char) n[0]);
            return n;
        }
    }

    void aplicaPerParts (Proposta& r, const Peticio& p)
    {
        // 1.82: cada instrument que es demana (guitarra arpegiada, piano, pad...) és un músic amb el seu nom i la seva
        // pista, que toca a les parts on s'ha demanat (si es demana per a tota la cançó, a totes). L'«Acords» de sempre
        // només toca a les parts on no s'ha demanat cap instrument d'acords.
        if (r.acords2PerFrase) { if (r.fonts[PaperAcords2] == "=") r.fonts[PaperAcords2].clear(); r.acords2PerFrase = false; }
        std::vector<Extra> abans;   // 1.83: el so, la banda o el músic triats a mà es conserven si el músic hi continua
        for (auto& e : r.extres) if (e.perFrase) abans.push_back (e);
        r.extres.erase (std::remove_if (r.extres.begin(), r.extres.end(), [] (const Extra& e) { return e.perFrase; }), r.extres.end());
        auto te = [] (const std::vector<std::string>& v, const char* x) { return std::find (v.begin(), v.end(), x) != v.end(); };
        auto extraPer = [&] (const std::string& demanat, int rol) -> Extra&
        {
            for (auto& e : r.extres) if (e.perFrase && e.rol == rol && e.demanat == demanat) return e;
            Extra e;
            e.nom = rol == 1 ? std::string ("Pad") : rol == 2 ? std::string ("Veu") : nomBonic (demanat);
            e.demanat = demanat;
            e.rol = rol;
            for (auto& a : abans)
                if (a.demanat == demanat && a.rol == rol) { e.so = a.so; e.font = a.font; e.music = a.music; }
            r.extres.push_back (e);
            return r.extres.back();
        };
        // per a tota la cançó
        std::vector<std::string> acordsGlobals;
        for (auto& d : p.global.instruments) if (esAcords (d) && d != "acords") acordsGlobals.push_back (d);
        const bool padsGlobals = te (p.global.instruments, "pads");
        for (auto& d : acordsGlobals) extraPer (d, 0);   // a totes les parts (parts buit)
        if (padsGlobals)
        {
            auto& e = extraPer ("pads", 1);
            if (p.global.com.count ("pads") && p.global.com.at ("pads") == "greu") e.greu = true;
        }
        for (auto& pt : r.parts)
        {
            pt.calla = {};
            pt.pads = false;
            pt.musicAcords.clear();
            pt.musicAcords2.clear();
            pt.intensitatPaper = { -1, -1, -1, -1 };
            pt.filtreBateria.clear();
            if (! acordsGlobals.empty()) pt.calla[PaperAcords] = true;
            const auto it = p.parts.find (pt.nom);
            if (it == p.parts.end()) continue;
            const auto& pp = it->second;
            std::vector<std::string> acords;
            for (auto& d : pp.instruments) if (esAcords (d) && d != "acords" && std::find (acords.begin(), acords.end(), d) == acords.end()) acords.push_back (d);
            if (te (pp.sense, "bateria") || (pp.nomes && ! te (pp.instruments, "bateria"))) pt.calla[PaperBateria] = true;
            if (te (pp.sense, "baix") || (pp.nomes && ! te (pp.instruments, "baix"))) pt.calla[PaperBaix] = true;
            bool senseAcords = false;
            for (auto& d : pp.sense) senseAcords = senseAcords || esAcords (d);
            // l'Acords genèric calla si la part diu quins instruments d'acords vol, o «només...», o «sense guitarra...»
            if (! acords.empty() || pp.nomes || senseAcords || te (pp.instruments, "pads")) pt.calla[PaperAcords] = true;
            if (te (pp.instruments, "acords") && ! te (pp.sense, "acords")) pt.calla[PaperAcords] = false;   // 1.83: encès a mà
            for (auto& d : acords)
            {
                auto& e = extraPer (d, 0);
                if (std::find (e.parts.begin(), e.parts.end(), pt.nom) == e.parts.end()) e.parts.push_back (pt.nom);
            }
            // com toca cada instrument: «la bateria suau»; «només el bombo»
            for (auto [ins, paper] : { std::pair<const char*, int> { "bateria", PaperBateria }, { "baix", PaperBaix } })
                if (auto c = pp.com.find (ins); c != pp.com.end())
                    pt.intensitatPaper[(size_t) paper] = c->second == "suau" ? 0 : c->second == "forta" ? 3 : -1;
            if (auto c = pp.com.find ("peces"); c != pp.com.end()) pt.filtreBateria = c->second;
            if (te (pp.instruments, "pads") && ! padsGlobals)
            {
                auto& e = extraPer ("pads", 1);
                e.parts.push_back (pt.nom);
                if (auto c = pp.com.find ("pads"); c != pp.com.end() && c->second == "greu") e.greu = true;
            }
        }
        // 1.83: el que es va demanar per a tota la cançó toca a totes les parts menys a les que l'han tret («He entès»)
        auto globalA = [&] (const std::string& d, int rol)
        {
            auto& e = extraPer (d, rol);
            for (auto& pt : r.parts)
            {
                const auto it = p.parts.find (pt.nom);
                if (it != p.parts.end() && te (it->second.sense, d.c_str())) continue;
                if (std::find (e.parts.begin(), e.parts.end(), pt.nom) == e.parts.end()) e.parts.push_back (pt.nom);
            }
            if (e.parts.empty()) e.parts.push_back ("-");   // no toca enlloc
        };
        for (auto& d : acordsGlobals) globalA (d, 0);
        if (padsGlobals) globalA ("pads", 1);
        // un músic de la frase que toca a totes les parts: «a totes» (parts buit)
        for (auto& e : r.extres)
            if (e.perFrase && ! e.parts.empty())
            {
                std::set<std::string> totes, seves (e.parts.begin(), e.parts.end());
                for (auto& pt : r.parts) totes.insert (pt.nom);
                if (seves == totes) e.parts.clear();
            }
        // «entra la bateria a l'estrofa»: abans no hi toca
        for (size_t i = 0; i < r.parts.size(); ++i)
        {
            const auto it = p.parts.find (r.parts[i].nom);
            if (it == p.parts.end()) continue;
            bool primera = true;
            for (size_t k = 0; k < i; ++k) if (r.parts[k].nom == r.parts[i].nom) primera = false;
            if (! primera) continue;
            for (auto& d : it->second.entren)
                for (size_t k = 0; k < i; ++k)
                {
                    if (d == "bateria") r.parts[k].calla[PaperBateria] = true;
                    else if (d == "baix") r.parts[k].calla[PaperBaix] = true;
                }
        }
        // si la banda no té el músic que es demana, se'l manlleva d'una altra banda (la més adient que el tingui)
        for (auto& e : r.extres)
        {
            if (! e.perFrase || e.rol != 0) continue;
            if (! r.banda.empty() && ! musicSemblant (musicsAcords (r.banda), e.demanat).empty()) continue;
            for (auto& [b, w] : bandesPer (p, r.bpm, PaperAcords))
                if (! musicSemblant (musicsAcords (b.clau()), e.demanat).empty()) { e.font = b.clau(); break; }
        }
        // 1.92: les guitarres demanades toquen amb els patrons de Mibase (les de Jammer ja no són a cap banda)
        for (auto& e : r.extres)
            if (e.rol == 0 && e.font != "x" && minuscules (e.demanat).find ("guitar") != std::string::npos) e.font = "g";
        // 1.91: la veu (la melodia): sempre hi és; canta a l'Estrofa, el Pont, la Tornada i la C, i on la frase la demana
        {
            const bool global = te (p.global.instruments, "veus");
            const bool senseGlobal = te (p.global.sense, "veus") || (p.nomes && ! global);
            auto& e = extraPer ("veus", 2);
            e.parts.clear();
            if (! senseGlobal)
                for (auto& pt : r.parts)
                {
                    const auto it = p.parts.find (pt.nom);
                    bool canta = cantaPerDefecte (pt.nom);
                    if (it != p.parts.end())
                    {
                        if (te (it->second.instruments, "veus")) canta = true;
                        if (te (it->second.sense, "veus") || (it->second.nomes && ! te (it->second.instruments, "veus"))) canta = false;
                    }
                    if (canta && std::find (e.parts.begin(), e.parts.end(), pt.nom) == e.parts.end()) e.parts.push_back (pt.nom);
                }
            if (e.parts.empty()) e.parts.push_back ("-");   // no canta enlloc
            else
            {
                std::set<std::string> totes;
                for (auto& pt : r.parts) totes.insert (pt.nom);
                if (std::set<std::string> (e.parts.begin(), e.parts.end()) == totes) e.parts.clear();
            }
            if (e.font.empty() || e.font == "=") e.font = "-";
            if (e.so.buit())
                for (auto& pr : vocal::presetsFabrica())
                    if (pr.nom == "Indie Vocal")
                    { e.so = { vocal::idInstrument, pr.estat + ";pnom=" + pr.nom, {}, "Vocal Melody \xC2\xB7 " + pr.nom }; break; }
        }
        // 1.129: els músics que ha triat el Creador sol: el que es demana a la frase per part («He entès») els toca a ells
        // (no un músic repetit), i on s'ha dit «sense», hi callen
        {
            std::vector<bool> treure (r.extres.size(), false);
            for (size_t ia = 0; ia < r.extres.size(); ++ia)
            {
                auto& au = r.extres[ia];
                if (! au.autom) continue;
                std::vector<std::string> on;
                auto posa = [&] (const std::string& x) { if (x != "-" && std::find (on.begin(), on.end(), x) == on.end()) on.push_back (x); };
                if (au.parts.empty()) for (auto& pt : r.parts) posa (pt.nom);
                else for (auto& x : au.parts) posa (x);
                for (size_t k = 0; k < r.extres.size(); ++k)
                {
                    const auto& d = r.extres[k];
                    if (k == ia || ! d.perFrase || d.demanat != au.demanat || d.rol != au.rol) continue;
                    if (d.parts.empty()) for (auto& pt : r.parts) posa (pt.nom);
                    else for (auto& x : d.parts) posa (x);
                    treure[k] = true;
                }
                on.erase (std::remove_if (on.begin(), on.end(), [&] (const std::string& nom)
                {
                    const auto it = p.parts.find (nom);
                    return it != p.parts.end() && std::find (it->second.sense.begin(), it->second.sense.end(), au.demanat) != it->second.sense.end();
                }), on.end());
                std::set<std::string> totes, seves (on.begin(), on.end());
                for (auto& pt : r.parts) totes.insert (pt.nom);
                au.parts = seves == totes ? std::vector<std::string> {} : on.empty() ? std::vector<std::string> { "-" } : on;
            }
            for (size_t k = r.extres.size(); k-- > 0;) if (treure[k]) r.extres.erase (r.extres.begin() + (std::ptrdiff_t) k);
        }
        // el so del pad, si no n'hi ha cap: un de l'ATMOS (fosc si és greu)
        for (auto& e : r.extres)
            if (e.perFrase && e.rol == 1 && e.so.buit())
                for (auto& pr : atmos::presetsFabrica())
                    if (pr.categoria == (e.greu ? "Dark Atmospheres" : "Warm Pads"))
                    { e.so = { atmos::idInstrument, pr.estat + ";pnom=" + pr.nom, {}, "ATMOS \xC2\xB7 " + pr.nom }; break; }
    }

    // =================================================================================================================
    // 1.129: els instruments que tria el Creador sol
    int tipusGuitarra (const Proposta& r, int paper)
    {
        if (! esGuitarraMibase (r, paper)) return -1;
        if (paper < numPapers) return 0;
        const auto d = minuscules (r.extres[(size_t) (paper - numPapers)].demanat);
        if (conte (d, "power") || conte (d, "distors")) return 2;
        if (conte (d, "arpeg") || conte (d, "puntej") || conte (d, "picking")) return 1;
        return 0;
    }

    void triaInstrumentsLliures (Proposta& r, const Peticio& p, std::mt19937& atzar)
    {
        std::vector<Extra> abans;
        for (auto& e : r.extres) if (e.autom) abans.push_back (e);
        r.extres.erase (std::remove_if (r.extres.begin(), r.extres.end(), [] (const Extra& e) { return e.autom; }), r.extres.end());
        if (p.nomes || r.parts.empty() || r.senseBanda) return;
        std::string w;
        for (auto& e : p.estils) w += " " + minuscules (e);
        for (auto& [e, v] : p.etiquetes) if (v > 0.05) w += " " + minuscules (e);
        const bool rock = conte (w, "rock") || conte (w, "punk") || conte (w, "canyer") || conte (w, "potent") || conte (w, "estadi") || conte (w, "grunge");
        const bool suau = conte (w, "balad") || conte (w, "intim") || conte (w, "suau") || conte (w, "trist") || conte (w, "relax") || conte (w, "melanc");
        const bool folk = conte (w, "folk") || conte (w, "acustic") || conte (w, "ac\xc3\xbastic") || conte (w, "country");
        const bool pop = conte (w, "pop") || conte (w, "indie");
        const bool ambient = conte (w, "ambient") || conte (w, "atmosf") || conte (w, "epic") || conte (w, "cinema") || conte (w, "somni");
        const bool electr = conte (w, "electr") || conte (w, "dance") || conte (w, "synth") || conte (w, "sinte");
        auto treu = [&] (const std::vector<std::string>& v, std::initializer_list<const char*> l)
        {
            for (auto* x : l) if (std::find (v.begin(), v.end(), x) != v.end()) return true;
            return false;
        };
        auto jaHiEs = [&] (const char* d)
        {
            for (auto& e : r.extres) if (conte (minuscules (e.demanat), d)) return true;
            return false;
        };
        const auto nomAcords = minuscules (nomMusic (r, PaperAcords));
        const bool acordsGuitarra = esGuitarraMibase (r, PaperAcords) && ! calla (r, PaperAcords);
        const bool acordsPiano = conte (nomAcords, "piano") && ! calla (r, PaperAcords);
        const bool senseGuitarres = treu (p.global.sense, { "guitarres", "guitarra", "acords" });
        struct Cand { const char* demanat; const char* nom; int rol; double prob; int tipus; };   // tipus: 0 rítm., 1 arp., 2 power, 3 piano, 4 pad
        std::vector<Cand> c {
            { "guitarra power", "Guitarra power", 0, rock ? 0.85 : pop ? 0.35 : suau || folk ? 0.03 : 0.2, 2 },
            { "guitarra arpegiada", "Guitarra arpegiada", 0, suau || ambient ? 0.6 : pop || folk ? 0.45 : rock ? 0.3 : 0.25, 1 },
            { "guitarra r\xc3\xadtmica", "Guitarra r\xc3\xadtmica", 0, acordsGuitarra ? 0.0 : folk || pop ? 0.5 : rock ? 0.4 : 0.25, 0 },
            { "piano", "Piano", 0, acordsPiano ? 0.0 : suau ? 0.6 : pop ? 0.35 : rock ? 0.12 : 0.25, 3 },
            { "pads", "Pad", 1, ambient || electr ? 0.75 : suau || pop ? 0.45 : rock ? 0.25 : 0.3, 4 } };
        // 1.147: el que fan les teves cançons d'aquest estil (si n'hi ha prou amb la guitarra i el piano separats) mana més
        // que la regla general: si hi ha piano, si la guitarra arpegia, fa powerchords o rasgueja
        if (r.canconsSols >= 5)
        {
            const double n = r.canconsSols;
            const auto& g = r.sols[lector::SolGuitarra];
            const double hiHaGuitarra = g.cancons / n, hiHaPiano = r.sols[lector::SolPiano].cancons / n;
            const double tot = std::max (1, g.papers.rasgueig + g.papers.sostingut + g.papers.arpegi + g.papers.power + g.papers.riff + g.papers.lead);
            for (auto& x : c)
            {
                if (x.prob <= 0.0 || x.tipus == 4) continue;
                const double quota = x.tipus == 1 ? g.papers.arpegi / tot : x.tipus == 2 ? g.papers.power / tot : (g.papers.rasgueig + g.papers.sostingut) / tot;
                const double apresa = x.tipus == 3 ? hiHaPiano : hiHaGuitarra * std::min (1.0, 2.0 * quota);
                x.prob = 0.35 * x.prob + 0.65 * std::min (0.9, apresa);
            }
        }
        std::uniform_real_distribution<double> u (0.0, 1.0);
        std::vector<const Cand*> triats;
        for (auto& x : c)
        {
            if (x.prob <= 0.0 || jaHiEs (x.tipus == 4 ? "pad" : x.tipus == 3 ? "piano" : x.demanat)) continue;
            if (x.tipus <= 2 && senseGuitarres) continue;
            if (x.tipus == 3 && treu (p.global.sense, { "piano", "teclats" })) continue;
            if (x.tipus == 4 && treu (p.global.sense, { "pads", "pad" })) continue;
            if (u (atzar) < x.prob) triats.push_back (&x);
        }
        std::shuffle (triats.begin(), triats.end(), atzar);
        if (triats.size() > 3) triats.resize (3);   // prou per a una cançó (la frase en pot demanar més)
        // on toca cada un: una regla per nom de part (les parts del mateix nom, igual)
        auto intensitatDe = [&] (const std::string& nom)
        {
            for (auto& pt : r.parts) if (pt.nom == nom) return pt.intensitat;   // la primera vegada que surt
            return 1;
        };
        const bool hiHaPower = std::any_of (triats.begin(), triats.end(), [] (const Cand* x) { return x->tipus == 2; });
        auto toca = [&] (int tipus, const std::string& nom)
        {
            const int in = intensitatDe (nom);
            const bool fort = in >= 2 || nom == "Tornada";
            const bool calma = in <= 1 && (nom == "Intro" || nom == "Estrofa" || nom == "Pont" || nom == "Interludi" || nom == "Final");
            switch (tipus)
            {
                case 2: return fort && nom != "Intro";                         // power chords: on la cançó empeny
                case 1: return hiHaPower ? calma || nom == "C" : nom != "Final" || in <= 1;   // arpegis: les parts tranquil·les
                case 0: return nom != "Intro" && nom != "Interludi";
                case 3: return nom != "Interludi" || in <= 1;
                case 4: return calma || nom == "C" || (in >= 2 && nom == "Tornada");   // el pad: el coixí de les parts obertes
                default: return false;
            }
        };
        for (auto* x : triats)
        {
            Extra e;
            e.nom = x->nom; e.demanat = x->demanat; e.rol = x->rol; e.perFrase = false; e.autom = true;
            e.font = x->tipus <= 2 ? "g" : "=";
            std::set<std::string> noms, on;
            int vegades = 0;
            bool principal = false;
            for (auto& pt : r.parts)
            {
                noms.insert (pt.nom);
                const auto it = p.parts.find (pt.nom);
                if (it != p.parts.end())
                {
                    const auto& pp = it->second;
                    if (pp.nomes || treu (pp.sense, { x->tipus <= 2 ? "guitarres" : x->tipus == 3 ? "piano" : "pads" })) continue;
                    if (std::find (pp.sense.begin(), pp.sense.end(), std::string (x->demanat)) != pp.sense.end()) continue;
                }
                if (! toca (x->tipus, pt.nom)) continue;
                on.insert (pt.nom);
                ++vegades;
                principal = principal || pt.nom == "Estrofa" || pt.nom == "Tornada";
            }
            if (vegades < 2 || ! principal) continue;   // un instrument que només surt un moment: fora (constància)
            if (on == noms) e.parts.clear();
            else e.parts.assign (on.begin(), on.end());
            for (auto& a : abans) if (a.demanat == e.demanat) { e.so = a.so; e.music = a.music; if (x->tipus > 2) e.font = a.font; }
            if (x->tipus == 3 && (e.font == "=" || e.font.empty()))
            {
                // el piano, del músic d'una banda que en tingui (la de dalt, si en té)
                if (r.banda.empty() || musicSemblant (musicsAcords (r.banda), "piano").empty())
                    for (auto& [b, pes] : bandesPer (p, r.bpm, PaperAcords))
                        if (! musicSemblant (musicsAcords (b.clau()), "piano").empty()) { e.font = b.clau(); break; }
                if ((e.font == "=" || e.font.empty()) && (r.banda.empty() || musicSemblant (musicsAcords (r.banda), "piano").empty())) continue;
            }
            if (x->tipus == 4 && e.so.buit())
                for (auto& pr : atmos::presetsFabrica())
                    if (pr.categoria == "Warm Pads")
                    { e.so = { atmos::idInstrument, pr.estat + ";pnom=" + pr.nom, {}, "ATMOS \xC2\xB7 " + pr.nom }; break; }
            r.extres.push_back (e);
        }
    }

    namespace
    {
        std::vector<int> partsDe (const Proposta& r, int part)
        {
            std::vector<int> v;
            for (int i = 0; i < (int) r.parts.size(); ++i)
                if (part < 0 || (part < (int) r.parts.size() && r.parts[(size_t) i].nom == r.parts[(size_t) part].nom)) v.push_back (i);
            return v;
        }
        musics::Rol rolDe (int paper) { return paper == PaperBateria ? musics::Rol::Bateria : paper == PaperBaix ? musics::Rol::Baix : musics::Rol::Ritme; }
        std::vector<std::string> musicsDeRol (const std::string& clau, musics::Rol rol);
    }

    void unAltrePatro (Proposta& r, int part, int paper)
    {
        if (esGuitarraMibase (r, paper)) { unAltrePatroGuitarra (r, paper); return; }   // 1.92: un sol patró per a tota la cançó
        for (int i : partsDe (r, part)) ++r.parts[(size_t) i].variant[paper];
    }

    std::string musicALaPart (const Proposta& r, int paper, const Part& pt)
    {
        if (const auto it = pt.musicPart.find (paper); it != pt.musicPart.end()) return it->second;
        if (paper == PaperBateria || paper == PaperBaix)
        {
            const auto v = musicsDeRol (fontDe (r, paper), rolDe (paper));
            return v.empty() ? std::string() : v.front();
        }
        if (paper == PaperAcords && ! pt.musicAcords.empty())
            if (const auto m = musicSemblant (musicsAcords (fontDe (r, paper)), pt.musicAcords); ! m.empty()) return m;
        return musicDe (r, paper);
    }

    std::string unAltreMusic (Proposta& r, int part, int paper)
    {
        const auto clau = fontDe (r, paper);
        const auto v = paper == PaperBateria || paper == PaperBaix ? musicsDeRol (clau, rolDe (paper)) : musicsAcords (clau);
        const auto ps = partsDe (r, part);
        if (v.size() < 2 || ps.empty()) return {};
        const auto ara = musicALaPart (r, paper, r.parts[(size_t) ps.front()]);
        auto it = std::find (v.begin(), v.end(), ara);
        const auto nou = it == v.end() || it + 1 == v.end() ? v.front() : *(it + 1);
        for (int i : ps) r.parts[(size_t) i].musicPart[paper] = nou;
        return nou;
    }

    std::vector<FilaEntes> filesEntes (const Proposta& r, const Peticio& p)
    {
        // 1.83: «He entès» per tocar: a cada part, els instruments de sempre (Bateria, Baix, Pad, Piano, Guitarra,
        // Cordes), el músic d'acords de la banda (amb el nom del seu instrument) i els altres músics demanats
        std::vector<FilaEntes> v;
        auto te = [] (const std::vector<std::string>& w, const char* x) { return std::find (w.begin(), w.end(), x) != w.end(); };
        const auto nomAcords = nomMusic (r, PaperAcords);
        const bool hiHaAcords = ! fontDe (r, PaperAcords).empty();
        auto extraDe = [&] (const std::string& d) -> int
        { for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].demanat == d) return (int) k + numPapers; return -1; };
        std::set<std::string> fetes;
        for (auto& pt : r.parts)
        {
            if (! fetes.insert (pt.nom).second) continue;
            FilaEntes f;
            f.part = pt.nom;
            auto afegeix = [&] (const std::string& clau, const std::string& nom, int music)
            {
                for (auto& x : f.xips) if (x.clau == clau || x.nom == nom) return;
                XipEntes x;
                x.clau = clau;
                x.nom = nom;
                x.actiu = music >= 0 && tocaALaPart (r, music, pt);
                if (music == PaperBateria && x.actiu && ! pt.filtreBateria.empty())
                    x.nom += pt.filtreBateria == "bombo" ? " (bombo)" : pt.filtreBateria == "caixa" ? " (caixa)" : " (bombo i caixa)";
                f.xips.push_back (x);
            };
            afegeix ("bateria", "Bateria", PaperBateria);
            afegeix ("baix", "Baix", PaperBaix);
            // el músic d'acords de la banda; si es diu com un dels fixos, és aquell
            const std::pair<const char*, const char*> fixos[] = { { "pads", "Pad" }, { "piano", "Piano" }, { "guitarra", "Guitarra" }, { "cordes", "Cordes" } };
            if (hiHaAcords) afegeix ("acords", nomAcords, PaperAcords);
            for (auto [clau, nom] : fixos)
            {
                // 1.85: la guitarra que es va demanar a la frase és «guitarres»: el mateix xip
                if (std::string (clau) == "guitarra" && extraDe ("guitarres") >= 0) afegeix ("guitarres", nom, extraDe ("guitarres"));
                else afegeix (clau, nom, extraDe (clau));
            }
            for (auto& e : r.extres)
                if (! e.demanat.empty()) afegeix (e.demanat, e.nom, extraDe (e.demanat));
            v.push_back (f);
        }
        return v;
    }

    void commutaEntes (Peticio& p, const Proposta& r, const std::string& part, const std::string& clau, bool encen)
    {
        // 1.83: encendre o apagar un instrument en una part: es canvia la petició (com si s'hagués escrit a la frase)
        auto treu = [] (std::vector<std::string>& w, const std::string& x) { w.erase (std::remove (w.begin(), w.end(), x), w.end()); };
        auto posa = [] (std::vector<std::string>& w, const std::string& x) { if (std::find (w.begin(), w.end(), x) == w.end()) w.push_back (x); };
        auto te = [] (const std::vector<std::string>& w, const std::string& x) { return std::find (w.begin(), w.end(), x) != w.end(); };
        const bool fix = clau == "bateria" || clau == "baix" || clau == "acords";
        if (encen && (te (p.global.sense, clau) || (p.nomes && fix && ! te (p.global.instruments, clau))))
        {
            // la frase el treia de tota la cançó: ara només de les altres parts
            treu (p.global.sense, clau);
            if (p.nomes) posa (p.global.instruments, clau);
            for (auto& pt : r.parts) if (pt.nom != part) posa (p.parts[pt.nom].sense, clau);
        }
        auto& pp = p.parts[part];
        if (encen)
        {
            treu (pp.sense, clau);
            posa (pp.instruments, clau);
            if (clau == "bateria") pp.com.erase ("peces");   // «només el bombo» fora: tota la bateria
        }
        else
        {
            treu (pp.instruments, clau);
            posa (pp.sense, clau);
        }
    }

    std::vector<std::string> entes (const Proposta& r, const Peticio& p)
    {
        std::vector<std::string> res;
        if (p.global.intensitat < -0.3 || ! p.global.sense.empty() || p.nomes)
        {
            std::string t = "Tota la can\xC3\xA7\xC3\xB3:";
            if (p.global.intensitat < -0.3) t += " \xC3\xADntima i lenta;";
            for (auto& s : p.global.sense) t += " sense " + s + ";";
            if (p.nomes) { t += " nom\xC3\xA9s"; for (auto& i : p.global.instruments) t += " " + i; t += ";"; }
            res.push_back (t);
        }
        std::set<std::string> vistes;
        for (auto& pt : r.parts)
        {
            if (! vistes.insert (pt.nom).second) continue;
            std::string t = pt.nom + ":";
            int quants = 0;
            auto afegeix = [&] (const std::string& x) { t += (quants++ ? " \xC2\xB7 " : " ") + x; };
            for (int paper = 0; paper < numMusics (r); ++paper)
            {
                if (! tocaALaPart (r, paper, pt) || calla (r, paper)) continue;
                const auto font = fontDe (r, paper);
                if (paper == PaperAcords2 && font.empty()) continue;
                std::string x;
                if (paper == PaperBateria || paper == PaperBaix)
                {
                    x = paper == PaperBateria ? "bateria" : "baix";
                    const int ip = pt.intensitatPaper[(size_t) paper];
                    if (ip == 0) x += " suau"; else if (ip == 3) x += " forta";
                    if (paper == PaperBateria && ! pt.filtreBateria.empty())   // 1.82
                        x = pt.filtreBateria == "bombo" ? "nom\xC3\xA9s el bombo" : pt.filtreBateria == "caixa" ? "nom\xC3\xA9s la caixa" : "nom\xC3\xA9s bombo i caixa";
                }
                else if (paper >= numPapers && r.extres[(size_t) (paper - numPapers)].rol == 2)   // 1.91
                {
                    const auto& ex = r.extres[(size_t) (paper - numPapers)];
                    x = ex.font.rfind ("m:", 0) == 0 ? std::string ("veu (melodia de Jammer)") : std::string ("veu (apresa)");
                }
                else if (esGuitarraMibase (r, paper))   // 1.92
                {
                    const auto* gp = guitarra::patro (patroGuitarra (r, paper));
                    x = minuscules (nomMusic (r, paper)) + (gp != nullptr ? " (patr\xC3\xB3 " + gp->nom + ")" : std::string());
                }
                else if (paper >= numPapers && r.extres[(size_t) (paper - numPapers)].rol == 1)
                    x = std::string ("pad") + (r.extres[(size_t) (paper - numPapers)].greu ? " greu" : "");
                else
                {
                    const auto demanat = paper == PaperAcords ? pt.musicAcords : paper == PaperAcords2 ? pt.musicAcords2 : r.extres[(size_t) (paper - numPapers)].demanat;
                    if (font.empty()) x = "acords suaus";
                    else
                    {
                        // 1.82: si cap banda té un músic semblant, toca amb el patró d'un altre (i es diu)
                        const auto m = demanat.empty() ? musicDe (r, paper) : musicSemblant (musicsAcords (font), demanat);
                        const auto altre = musicDe (r, paper);
                        if (demanat.empty()) x = m.empty() ? std::string ("acords") : minuscules (m);
                        else if (! m.empty()) x = demanat + " (" + minuscules (m) + ")";
                        else x = demanat + (altre.empty() ? std::string (" (cap m\xC3\xBAsic)") : " (amb el patr\xC3\xB3 de " + minuscules (altre) + ")");
                    }
                }
                afegeix (x);
            }
            // el que encara no fa
            if (auto it = p.parts.find (pt.nom); it != p.parts.end())
                for (auto& d : it->second.instruments)
                    if (d == "sinte lead") afegeix ("sinte lead (aviat)");   // 1.91: la veu ja canta
            if (quants == 0) afegeix ("ning\xC3\xBA");
            res.push_back (t);
        }
        for (auto& l : textArranjament (r)) res.push_back (l);   // 1.96
        return res;
    }

    std::string musicSemblant (const std::vector<std::string>& musics, const std::string& demanat)
    {
        // per a cada instrument demanat: les paraules que el delaten al nom del músic de Jammer (per ordre de preferència)
        // i les que el descarten
        struct Regla { const char* demanat; std::vector<const char*> si, no; };
        static const std::vector<Regla> regles = {
            { "guitarra arpegiada", { "picking", "fills", "acoustic guitar", "guitar" }, { "strum", "pedal" } },
            { "guitarra distorsionada", { "guitar lead", "electric guitar", "guitar" }, { "acoustic", "jazz", "steel", "pedal", "picking", "clean", "fills" } },
            { "guitarra rasguejada", { "strum", "acoustic guitar", "guitar" }, { "picking", "pedal", "fills" } },
            { "guitarra ac\xC3\xBAstica", { "acoustic guitar", "strum", "picking" }, { "electric", "pedal" } },
            { "guitarra el\xC3\xA8" "ctrica", { "electric guitar", "guitar" }, { "acoustic", "steel", "pedal" } },
            { "guitarres", { "guitar" }, { "pedal" } },
            { "guitarra", { "guitar" }, { "pedal" } },   // 1.83: la «Guitarra» de «He entès»
            { "piano el\xC3\xA8" "ctric", { "electric piano", "rhodes", "piano" }, {} },
            { "piano", { "acoustic grand piano", "piano" }, { "electric" } },
            { "teclats", { "piano", "organ", "electric piano", "synth" }, {} },
            { "orgue", { "organ" }, {} },
            { "cordes", { "string" }, {} },
            { "sintes", { "synth" }, { "bass" } },
            { "banjo", { "banjo" }, {} },
            { "acordi\xC3\xB3", { "accordian", "accordion" }, {} },
            { "metalls", { "brass", "trumpet", "sax" }, {} } };
        for (auto& rg : regles)
        {
            if (demanat != rg.demanat) continue;
            for (auto* si : rg.si)
                for (auto& m : musics)
                {
                    const auto l = minuscules (m);
                    if (l.find (si) == std::string::npos) continue;
                    if (std::any_of (rg.no.begin(), rg.no.end(), [&] (const char* x) { return l.find (x) != std::string::npos; })) continue;
                    return m;
                }
        }
        return {};
    }

    namespace
    {
        /** 1.85: els músics (instruments) d'un rol a la banda, el que surt a més parts primer. */
        std::vector<std::string> musicsDeRol (const std::string& clau, musics::Rol rol)
        {
            std::vector<std::string> res;
            const auto bib = musics::actual();
            if (bib == nullptr || clau.empty()) return res;
            for (auto& b : musics::bandes (*bib))
            {
                if (b.clau() != clau) continue;
                std::map<std::string, int> punts;
                for (auto i : b.musics)
                    if (bib->musics[i].rol == rol) punts[bib->musics[i].instrument] += bib->musics[i].part.rfind ("Groove", 0) == 0 ? 10 : 1;
                for (auto& [k, v] : punts) res.push_back (k);
                std::stable_sort (res.begin(), res.end(), [&] (const std::string& x, const std::string& y) { return punts[x] > punts[y]; });
            }
            return res;
        }
    }

    std::vector<std::string> musicsAcords (const std::string& clau)
    {
        std::vector<std::string> res;
        const auto bib = musics::actual();
        if (bib == nullptr || clau.empty()) return res;
        for (auto& b : musics::bandes (*bib))
        {
            if (b.clau() != clau) continue;
            std::map<std::string, int> punts;
            for (auto i : b.musics)
            {
                const auto& m = bib->musics[i];
                if (m.rol != musics::Rol::Ritme) continue;
                const auto ins = minuscules (m.instrument);
                int p = 10;
                if (conte (ins, "guitar")) p += 6;
                if (conte (ins, "piano") || conte (ins, "organ")) p += 3;
                if (conte (ins, "string") || conte (ins, "pad") || conte (ins, "pedal")) p -= 4;
                // surt a més parts: més punts; els que no toquen cap groove (només el final, per exemple), al darrere
                punts[m.instrument] += m.part.rfind ("Groove", 0) == 0 ? p : 1;
            }
            for (auto& [k, v] : punts) res.push_back (k);
            std::stable_sort (res.begin(), res.end(), [&] (const std::string& x, const std::string& y) { return punts[x] > punts[y]; });
        }
        return res;
    }

    std::string musicDe (const Proposta& r, int paper)
    {
        if (paper != PaperAcords && paper != PaperAcords2 && paper < numPapers) return {};
        const auto clau = fontDe (r, paper);
        const auto llista = musicsAcords (clau);
        if (llista.empty()) return {};
        if (paper >= numPapers)   // 1.81: un extra: el triat a mà o el que s'assembla al que es va demanar
        {
            const auto& ex = r.extres[(size_t) (paper - numPapers)];
            if (! ex.music.empty() && std::find (llista.begin(), llista.end(), ex.music) != llista.end()) return ex.music;
            const auto m = musicSemblant (llista, ex.demanat);
            return m.empty() ? llista.front() : m;   // 1.82: cap de semblant: el patró del primer (amb el so triat per a aquest músic)
        }
        const auto& triat = r.musicsBanda[(size_t) paper];
        if (! triat.empty() && std::find (llista.begin(), llista.end(), triat) != llista.end()) return triat;
        if (paper == PaperAcords) return llista.front();
        // Acords 2 sense triar: un músic diferent del d'Acords 1 (si és la mateixa banda)
        const auto altre = fontDe (r, PaperAcords) == clau ? musicDe (r, PaperAcords) : std::string();
        for (auto& x : llista) if (x != altre) return x;
        return {};
    }

    namespace detall { void transicions (const Proposta& r, int part, const musics::Biblioteca& bib, std::vector<musics::NotaSona>& out); }

    std::vector<std::pair<musics::Banda, double>> bandesPer (const Peticio& p, double bpm, int paper)
    {
        std::vector<std::pair<musics::Banda, double>> res;
        const auto bib = musics::actual();
        if (bib == nullptr) return res;
        const auto estils = estilsJammer (p);
        for (auto& b : musics::bandes (*bib))
        {
            if (b.tempsPerCompas != 4) continue;
            const bool bat = b.te (*bib, musics::Rol::Bateria) || b.te (*bib, musics::Rol::Peca);
            const bool baix = b.te (*bib, musics::Rol::Baix);
            if (! bat && ! baix) continue;
            if (paper == PaperBateria && ! bat) continue;
            if (paper == PaperBaix && ! baix) continue;
            if (paper == PaperAcords && ! b.te (*bib, musics::Rol::Ritme)) continue;
            const auto it = estils.find (minuscules (b.estil));
            double w = it == estils.end() ? 0.0 : it->second;
            if (w <= 0.0) continue;
            w *= pesTempo (b.variant, bpm);
            if (! bat || ! baix) w *= 0.3;
            if (b.te (*bib, musics::Rol::Ritme)) w *= 1.3;
            res.push_back ({ b, w });
        }
        std::stable_sort (res.begin(), res.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        return res;
    }

    void dauBanda (Proposta& r, const Peticio& p, std::mt19937& atzar)
    {
        if (r.groove.cadenat && ! r.banda.empty()) return;
        if (r.senseBanda) { r.banda.clear(); return; }
        const auto v = bandesPer (p, r.bpm);
        if (v.empty()) { r.banda.clear(); return; }
        // 1.80: els instruments d'acords demanats (a tota la cançó o a una part)
        std::vector<std::string> demanats;
        for (auto& d : p.global.instruments) demanats.push_back (d);
        for (auto& [nom, pp] : p.parts) for (auto& d : pp.instruments) demanats.push_back (d);
        std::vector<double> w;
        for (auto& [b, x] : v)
        {
            double y = b.clau() == r.banda && v.size() > 1 ? 0.0 : x;   // una altra
            if (y > 0.0 && ! demanats.empty())
            {
                const auto llista = musicsAcords (b.clau());
                for (auto& d : demanats) if (! musicSemblant (llista, d).empty()) y *= 2.5;   // té el músic que es demana
            }
            w.push_back (y);
        }
        if (std::all_of (w.begin(), w.end(), [] (double x) { return x <= 0.0; })) w.assign (w.size(), 1.0);
        r.banda = v[std::discrete_distribution<size_t> (w.begin(), w.end()) (atzar)].first.clau();
    }

    std::string descripcioBanda (const Proposta& r)
    {
        const auto bib = musics::actual();
        const std::string f[4] = { fontDe (r, PaperBateria), fontDe (r, PaperBaix), fontDe (r, PaperAcords), fontDe (r, PaperAcords2) };
        const bool algunCalla = calla (r, PaperBateria) || calla (r, PaperBaix) || calla (r, PaperAcords);
        if (f[0].empty() && f[1].empty() && f[2].empty() && f[3].empty() && ! algunCalla) return {};
        auto nomDe = [&] (const std::string& clau) -> std::string
        {
            if (bib != nullptr) for (auto& b : musics::bandes (*bib)) if (b.clau() == clau) return b.nom();
            return clau;
        };
        const auto m2 = minuscules (musicDe (r, PaperAcords)), m3 = minuscules (musicDe (r, PaperAcords2));
        if (! algunCalla && f[0] == f[1] && f[1] == f[2] && (f[3].empty() || f[3] == f[0]) && bib != nullptr)
        {
            for (auto& b : musics::bandes (*bib))
            {
                if (b.clau() != f[0]) continue;
                std::string qui;
                if (b.te (*bib, musics::Rol::Bateria) || b.te (*bib, musics::Rol::Peca)) qui += "bateria";
                if (b.te (*bib, musics::Rol::Baix)) qui += std::string (qui.empty() ? "" : ", ") + "baix";
                if (! m2.empty()) qui += std::string (qui.empty() ? "" : ", ") + m2;
                if (! m3.empty()) qui += " + " + m3;
                return "M\xC3\xBAsics: " + b.nom() + " (" + qui + ")";
            }
        }
        // 1.76: barrejats: d'on ve cada instrument
        auto text = [&] (int paper, const char* buit) -> std::string
        {
            if (calla (r, paper)) return "cap";
            if (f[paper].empty()) return buit;
            return nomDe (f[paper]) + (paper == PaperAcords && ! m2.empty() ? " (" + m2 + ")" : std::string());
        };
        std::string t = "Bateria: " + text (PaperBateria, "biblioteca") + " \xC2\xB7 Baix: " + text (PaperBaix, "biblioteca")
                      + " \xC2\xB7 Acords: " + text (PaperAcords, "suaus");
        if (! f[3].empty() && ! m3.empty()) t += " \xC2\xB7 Acords 2: " + nomDe (f[3]) + " (" + m3 + ")";
        return t;
    }

    namespace
    {
    // Els papers «papers» (bateria, baix, acords) de la proposta, tocats per la banda «clau»
    void tocaBanda (const Proposta& r, int part, const std::string& clau, const std::set<int>& papers,
                    const std::shared_ptr<const musics::Biblioteca>& bib, std::vector<musics::NotaSona>& out)
    {
        Toca t { *bib, {}, {} };
        bool trobada = false;
        for (auto& b : musics::bandes (*bib)) if (b.clau() == clau) { t.banda = b; trobada = true; break; }
        if (! trobada) return;

        // un sol instrument (i número) per paper a tota la cançó: el que surt a més parts (la guitarra, si n'hi ha)
        for (auto rol : { musics::Rol::Bateria, musics::Rol::Baix, musics::Rol::Ritme })
        {
            std::map<std::pair<std::string, int>, int> compte;
            for (auto i : t.banda.musics)
            {
                const auto& m = bib->musics[i];
                if (m.rol != rol) continue;
                int punts = 10;
                const auto ins = minuscules (m.instrument);
                if (rol == musics::Rol::Ritme && conte (ins, "guitar")) punts += 6;
                if (rol == musics::Rol::Ritme && (conte (ins, "piano") || conte (ins, "organ"))) punts += 3;
                if (rol == musics::Rol::Ritme && (conte (ins, "string") || conte (ins, "pad") || conte (ins, "pedal"))) punts -= 4;
                compte[{ m.instrument, m.numero }] += punts - std::min (m.numero, 5);
            }
            int mx = -1000;
            for (auto& [k, v] : compte) if (v > mx) { mx = v; t.preferit[rol] = k; }
        }

        musics::Context ctx;
        ctx.to = r.to; ctx.tonMenor = r.menor; ctx.dominant = musics::esDominant (t.banda.estil);
        ctx.bib = bib.get();   // 1.76: les formes d'acord
        const int p0 = part < 0 ? 0 : part, p1 = part < 0 ? (int) r.parts.size() : std::min (part + 1, (int) r.parts.size());
        int64_t inici = 0;   // en ticks
        const auto rolBat = rolBateria (t);
        for (int ip = p0; ip < p1; ++ip)
        {
            const auto& pt = r.parts[(size_t) ip];
            const int n = std::max (1, pt.compassos);
            // l'acord de cada compàs
            std::vector<musics::AcordCompas> acords ((size_t) n);
            for (int k = 0; k < n; ++k)
            {
                int arrel = r.to; bool men = r.menor;
                if (! pt.graus.empty()) arrelDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, arrel, men);
                acords[(size_t) k] = { arrel, men };
            }
            const int64_t base = inici;
            auto acord = [&] (int64_t tick)
            {
                const int k = (int) std::clamp<int64_t> ((tick - base) / musics::ticksCompas, 0, n - 1);
                return acords[(size_t) k];
            };
            int nivPart = std::clamp (pt.intensitat, 0, 3);
            if (pt.nom == "Tornada")
            {
                int quantes = 0, ultima = -1;
                for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == "Tornada") { ++quantes; ultima = (int) i; }
                if (quantes >= 2 && ip == ultima) nivPart = std::min (3, nivPart + 1);
            }

            const bool final = pt.nom == "Final", intro = pt.nom == "Intro", interludi = pt.nom == "Interludi";
            const bool hiHaSeguent = ip + 1 < (int) r.parts.size();

            for (int paper = 0; paper < numMusics (r); ++paper)
            {
                if (! papers.count (paper)) continue;   // 1.76: aquest instrument ve d'un altre lloc
                const auto rol = paper == PaperBateria ? rolBat : paper == PaperBaix ? musics::Rol::Baix : musics::Rol::Ritme;
                // 1.81: la intensitat d'aquest instrument («la bateria suau») o la de la part
                const int niv = paper < numPapers && pt.intensitatPaper[(size_t) paper] >= 0 ? std::clamp (pt.intensitatPaper[(size_t) paper], 0, 3) : nivPart;
                const float guany = niv == 0 ? 0.78f : niv == 3 ? 1.1f : 1.0f;
                // 1.78: el músic d'acords triat (Acords 2 només toca amb el seu: no se'n busca un altre)
                auto music = rol == musics::Rol::Ritme ? musicDe (r, paper) : std::string();
                if (rol == musics::Rol::Ritme && music.empty()) continue;
                if (! tocaALaPart (r, paper, pt)) continue;   // 1.80: en aquesta part no toca
                // 1.80: el músic que s'ha demanat per a aquesta part («una intro amb una guitarra arpegiada»)
                if (paper == PaperAcords && ! pt.musicAcords.empty())
                    if (const auto m = musicSemblant (musicsAcords (clau), pt.musicAcords); ! m.empty()) music = m;
                if (paper == PaperAcords2 && ! pt.musicAcords2.empty())   // 1.81: el 2n instrument d'acords de la part
                    if (const auto m = musicSemblant (musicsAcords (clau), pt.musicAcords2); ! m.empty()) music = m;
                // 1.85: «un altre músic» en aquesta part
                std::string prefPart;
                if (const auto mp = pt.musicPart.find (paper); mp != pt.musicPart.end())
                {
                    if (rol == musics::Rol::Ritme) music = mp->second;
                    else prefPart = mp->second;
                }
                const int variant = pt.variant.count (paper) ? pt.variant.at (paper) : 0;
                const size_t abans = out.size();
                auto partDeMusic = [&] (const std::vector<std::string>& c) -> std::string
                {
                    if (rol != musics::Rol::Ritme) return partDe (t, rol, c);
                    for (auto& x : c) if (t.busca (rol, x, music) != nullptr) return x;
                    return paper == PaperAcords ? partDe (t, rol, c) : std::string();
                };
                // quina part de Jammer
                std::vector<std::string> cand;
                if (intro) cand.push_back ("Intro");
                if (interludi) for (auto* c : { "Break", "Groove 1_2 Time", "Groove 1_2 time" }) cand.push_back (c);
                for (auto& g : grooves (niv)) cand.push_back (g);
                const auto pj = partDeMusic (cand);
                if (pj.empty()) continue;
                std::string ending;
                if (final) ending = partDeMusic ({ "Ending", "Ending Stop", "Ending Hold", "Pre-ending" });
                const auto fill = (intro || final) ? std::string() : partDeMusic (fillsDe (pj));

                // els músics que toquen (la bateria per peces pot ser-ne uns quants)
                auto musicsDe = [&] (const std::string& pjx) -> std::vector<const musics::Music*>
                {
                    if (pjx.empty()) return {};
                    if (rol == musics::Rol::Peca) return t.peces (pjx);
                    const auto pref = rol == musics::Rol::Ritme ? music : ! prefPart.empty() ? prefPart : t.preferit.count (rol) ? t.preferit.at (rol).first : std::string();
                    const auto* m = t.busca (rol, pjx, pref);
                    if (m == nullptr && (rol != musics::Rol::Ritme || paper == PaperAcords)) m = t.busca (rol, pjx, {});
                    if (m == nullptr) return {};
                    return { m };
                };
                const auto mGroove = musicsDe (pj), mFill = musicsDe (fill), mEnding = musicsDe (ending);
                if (mGroove.empty()) continue;
                // el final: el groove i, als últims compassos, l'ending
                int compEnding = 0;
                std::vector<int> pEnding;
                for (auto* m : mEnding)
                {
                    std::mt19937 at ((unsigned) (std::hash<std::string> {} (clau + m->instrument) ^ (unsigned) ip * 7919u));
                    const int pe = musics::triaPatro (*m, at);
                    pEnding.push_back (pe);
                    if (pe >= 0) compEnding = std::max (compEnding, (m->patrons[(size_t) pe].llargada + musics::ticksCompas - 1) / musics::ticksCompas);
                }
                compEnding = std::min (compEnding, n);
                const int nGroove = n - compEnding;
                // frases de 4 compassos: un patró per frase; redoble a l'últim compàs (si n'hi ha i la part continua)
                for (int f = 0; f < nGroove; f += 4)
                {
                    const int fFi = std::min (f + 4, nGroove);
                    // redoble per passar a la part següent i, a les parts llargues, cada 8 compassos
                    const bool fiPart = fFi == nGroove;
                    const bool ambFill = ! mFill.empty() && fFi - f >= 2
                                         && (fiPart ? (hiHaSeguent && compEnding == 0) : fFi % 8 == 0);
                    for (size_t im = 0; im < mGroove.size(); ++im)
                    {
                        const auto* m = mGroove[im];
                        std::mt19937 at ((unsigned) (std::hash<std::string> {} (clau + m->instrument + pt.nom) ^ (unsigned) (f * 131 + 17) ^ (unsigned) variant * 104729u));
                        const int pg = musics::triaPatro (*m, at);
                        int64_t fiGroove = base + (int64_t) fFi * musics::ticksCompas;
                        // el redoble del mateix instrument (o el primer)
                        const musics::Music* mf = nullptr;
                        for (auto* x : mFill) if (x->instrument == m->instrument) mf = x;
                        if (mf == nullptr && ! mFill.empty() && im == 0) mf = mFill.front();
                        int pf = -1, desDe = 0;
                        int64_t iniFill = fiGroove;
                        if (ambFill && mf != nullptr)
                        {
                            pf = musics::triaPatro (*mf, at);
                            if (pf >= 0)
                            {
                                const int L = mf->patrons[(size_t) pf].llargada;
                                const int dura = std::min (L, musics::ticksCompas);
                                desDe = L - dura;
                                iniFill = fiGroove - dura;
                            }
                        }
                        const bool fillDeVeritat = pf >= 0;
                        musics::toca (*m, pg, base + (int64_t) f * musics::ticksCompas, fillDeVeritat ? iniFill : fiGroove,
                                      base + (int64_t) f * musics::ticksCompas, acord, ctx, guany, out);
                        if (fillDeVeritat) musics::toca (*mf, pf, iniFill, fiGroove, iniFill, acord, ctx, guany, out, desDe);
                    }
                    // amb bateria per peces i redobles a part: el redoble el fa el «Drum Fills» (si n'hi ha)
                }
                // l'ending
                for (size_t im = 0; im < mEnding.size(); ++im)
                {
                    const auto* m = mEnding[im];
                    const int pe = pEnding[im];
                    if (pe < 0) continue;
                    const int64_t a = base + (int64_t) nGroove * musics::ticksCompas, b = base + (int64_t) n * musics::ticksCompas;
                    musics::toca (*m, pe, a, b + musics::ticksCompas, a, acord, ctx, guany, out);   // el cop final pot passar una mica
                    // l'ending no es repeteix: treu el que hagi tornat a començar
                    const int L = m->patrons[(size_t) pe].llargada;
                    out.erase (std::remove_if (out.begin(), out.end(), [&] (const musics::NotaSona& x)
                                               { return x.grup < 0 && x.rol == m->rol && x.tick >= a + L && x.tick < b + musics::ticksCompas; }), out.end());
                }
                if (paper == PaperBateria && ! pt.filtreBateria.empty())   // 1.82: «només el bombo»
                {
                    const bool bombo = pt.filtreBateria.find ("bombo") != std::string::npos, caixa = pt.filtreBateria.find ("caixa") != std::string::npos;
                    out.erase (std::remove_if (out.begin() + (std::ptrdiff_t) abans, out.end(), [&] (const musics::NotaSona& x)
                    {
                        const bool esBombo = x.nota == 35 || x.nota == 36, esCaixa = x.nota == 37 || x.nota == 38 || x.nota == 40;
                        return ! ((bombo && esBombo) || (caixa && esCaixa));
                    }), out.end());
                }
                for (size_t i = abans; i < out.size(); ++i) out[i].grup = paper;   // 1.78
            }
            inici += (int64_t) n * musics::ticksCompas;
        }
    }
    }

    std::vector<musics::NotaSona> notesDeBanda (const Proposta& r, int part)
    {
        std::vector<musics::NotaSona> out;
        if (r.parts.empty()) return out;
        const auto bib = musics::actual();
        if (bib == nullptr) return out;
        // 1.76: cada instrument pot venir d'una banda diferent: s'agrupen per banda
        std::map<std::string, std::set<int>> perBanda;
        for (int paper = 0; paper < numMusics (r); ++paper)
            if (const auto clau = fontDe (r, paper); ! clau.empty()) perBanda[clau].insert (paper);
        for (auto& [clau, papers] : perBanda) tocaBanda (r, part, clau, papers, bib, out);
        if (! fontDe (r, PaperBaix).empty()) detall::transicions (r, part, *bib, out);
        std::stable_sort (out.begin(), out.end(), [] (const musics::NotaSona& a, const musics::NotaSona& b) { return a.tick < b.tick; });
        return out;
    }

    namespace
    {
        void suma (bateria::Mostra& m, const bateria::Mostra& s, double t, float guany, float pan)
        {
            const auto i0 = (long long) std::llround (t * m.fs);
            const float gl = guany * (pan <= 0.0f ? 1.0f : 1.0f - pan), gr = guany * (pan >= 0.0f ? 1.0f : 1.0f + pan);
            const auto& sR = s.R.empty() ? s.L : s.R;
            for (size_t j = 0; j < s.L.size(); ++j)
            {
                const long long i = i0 + (long long) j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                m.L[(size_t) i] += gl * s.L[j];
                m.R[(size_t) i] += gr * sR[j];
            }
        }
        // un so senzill: «decai» = com de ràpid s'apaga; harmònics segons «brill»
        void nota (bateria::Mostra& m, int n, double t0, double t1, float guany, double decai, double brill, float pan)
        {
            const double fr = 440.0 * std::pow (2.0, (n - 69) / 12.0), pas = 2.0 * 3.14159265358979 * fr / m.fs;
            const double cua = 0.06;
            const auto i0 = (long long) std::llround (t0 * m.fs), num = (long long) std::llround ((t1 - t0 + cua) * m.fs);
            const float gl = guany * (pan <= 0.0f ? 1.0f : 1.0f - pan), gr = guany * (pan >= 0.0f ? 1.0f : 1.0f + pan);
            double fase = 0.0;
            for (long long j = 0; j < num; ++j)
            {
                const long long i = i0 + j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                const double t = (double) j / m.fs, d = t1 - t0;
                double env = std::min (1.0, t / 0.004) * std::exp (-t * decai);
                if (t > d) env *= std::max (0.0, 1.0 - (t - d) / cua);
                const double s = std::sin (fase) + brill * 0.5 * std::sin (2.0 * fase) + brill * 0.3 * std::sin (3.0 * fase) + brill * 0.15 * std::sin (4.0 * fase);
                const float v = (float) (env * std::tanh (1.3 * s) / std::tanh (1.3));
                m.L[(size_t) i] += gl * v;
                m.R[(size_t) i] += gr * v;
                fase += pas;
            }
        }
        // la nota General MIDI de bateria → el so del kit intern, el guany i el panorama
        const char* soDe (int gm, float& g, float& pan)
        {
            g = 0.6f; pan = 0.0f;
            switch (gm)
            {
                case 35: case 36: g = 0.85f; return "intern:kick";
                case 38: case 40: g = 0.7f; return "intern:snare";
                case 37: g = 0.45f; return "intern:rim";
                case 39: g = 0.5f; return "intern:clap";
                case 42: g = 0.22f; pan = 0.25f; return "intern:hihat";
                case 44: g = 0.2f; pan = 0.25f; return "intern:hihat-pedal";
                case 46: g = 0.25f; pan = 0.25f; return "intern:hihat-obert";
                case 41: case 43: case 45: pan = 0.2f; return "intern:tom-greu";
                case 47: case 48: return "intern:tom-mig";
                case 50: pan = -0.2f; return "intern:tom-agut";
                case 49: case 52: case 55: case 57: g = 0.17f; pan = -0.3f; return "intern:crash";
                case 51: case 53: case 59: g = 0.18f; pan = -0.25f; return "intern:ride";
                default: g = 0.25f; pan = 0.35f; return "intern:perc";
            }
        }
    }

    namespace detall
    {
    void sonaNotes (bateria::Mostra& mm, const std::vector<musics::NotaSona>& notes, double segTick)
    {
        bateria::Mostra* m = &mm;
        const double fs = mm.fs;
        std::map<std::string, std::shared_ptr<const bateria::Mostra>> sons;
        for (auto& x : notes)
        {
            const double t0 = x.tick * segTick, t1 = (x.tick + x.durada) * segTick;
            const float v = 0.3f + 0.7f * (float) x.vel / 127.0f;
            switch (x.rol)
            {
                case musics::Rol::Bateria: case musics::Rol::Peca: case musics::Rol::Redobles:
                {
                    float g, pan;
                    const std::string so = soDe (x.nota, g, pan);
                    auto& s = sons[so];
                    if (s == nullptr) s = bateria::mostraInterna (so, fs);
                    if (s == nullptr) s = sons["intern:perc"] = bateria::mostraInterna ("intern:snare", fs);
                    if (s != nullptr)
                    {
                        if (so == "intern:hihat" && s->L.size() > (size_t) (0.07 * fs))
                        {
                            // el charles tancat, curt (com a l'escolta de les parts)
                            auto curt = std::make_shared<bateria::Mostra> (*s);
                            const size_t llarg = (size_t) (0.07 * fs), fosa = (size_t) (0.02 * fs);
                            curt->L.resize (llarg);
                            if (! curt->R.empty()) curt->R.resize (llarg);
                            for (size_t j = llarg - fosa; j < llarg; ++j)
                            {
                                const float k = (float) (llarg - j) / (float) fosa;
                                curt->L[j] *= k;
                                if (! curt->R.empty()) curt->R[j] *= k;
                            }
                            s = curt;
                        }
                        suma (*m, *s, t0, g * v, pan);
                    }
                    break;
                }
                case musics::Rol::Baix:
                    nota (*m, x.nota, t0, std::max (t1, t0 + 0.05), 0.42f * v, 1.4, 0.8, 0.0f);
                    break;
                default:
                    nota (*m, x.nota, t0, std::max (t1, t0 + 0.04), 0.075f * v, 2.6, 1.0, x.nota % 2 == 0 ? -0.2f : 0.2f);
                    break;
            }
        }
    }

    // 1.76: les transicions del baix de Jammer: abans d'un canvi d'acord, el baix «va a buscar» l'acord següent amb
    // unes quantes notes (el ritme és el de la transició; les notes, un camí per l'escala que acaba mig to per sota o
    // per sobre de l'arrel nova). Més sovint al final de cada frase de 4 compassos.
    void transicions (const Proposta& r, int part, const musics::Biblioteca& bib, std::vector<musics::NotaSona>& out)
    {
        const auto clau = fontDe (r, PaperBaix);
        std::string estil;
        for (auto& b : musics::bandes (bib)) if (b.clau() == clau) estil = b.estil;
        const bool swing = musics::esDominant (estil) && minuscules (estil).find ("funk") == std::string::npos;
        const std::string vel = r.bpm >= 135.0 ? "Fast" : r.bpm >= 92.0 ? "Medium" : "Slow";
        const musics::Music* tr = nullptr;
        for (auto& m : bib.musics)
            if (m.estil == "--" && m.part == "Transicio" && m.variant == vel && (m.instrument == "swing") == swing) tr = &m;
        if (tr == nullptr || tr->patrons.empty()) return;
        const int p0 = part < 0 ? 0 : part, p1 = part < 0 ? (int) r.parts.size() : std::min (part + 1, (int) r.parts.size());
        // l'acord de cada compàs (de tot el que es toca) i on comença cada part
        std::vector<musics::AcordCompas> acords;
        std::vector<bool> esFinal;
        for (int i = p0; i < p1; ++i)
        {
            const auto& pt = r.parts[(size_t) i];
            for (int k = 0; k < std::max (1, pt.compassos); ++k)
            {
                int arrel = r.to; bool men = r.menor;
                if (! pt.graus.empty()) arrelDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, arrel, men);
                acords.push_back ({ arrel, men });
                esFinal.push_back (pt.nom == "Final");   // al final no se'n fa
            }
        }
        std::mt19937 at ((unsigned) std::hash<std::string> {} (clau + std::to_string (part)));
        std::uniform_real_distribution<double> u (0.0, 1.0);
        auto alEscala = [&] (int pc)
        {
            static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, men[7] = { 0, 2, 3, 5, 7, 8, 10 };
            const int x = ((pc - r.to) % 12 + 12) % 12;
            for (int k = 0; k < 7; ++k) if ((r.menor ? men[k] : maj[k]) == x) return true;
            return false;
        };
        std::vector<musics::NotaSona> noves;
        for (int k = 0; k + 1 < (int) acords.size(); ++k)
        {
            if (acords[(size_t) k].arrel % 12 == acords[(size_t) k + 1].arrel % 12) continue;
            if (esFinal[(size_t) k] || esFinal[(size_t) k + 1]) continue;
            const bool fiFrase = k % 4 == 3;
            if (u (at) > (fiFrase ? 0.75 : 0.3)) continue;
            const int pi = musics::triaPatro (*tr, at);
            if (pi < 0) continue;
            const auto& pt = tr->patrons[(size_t) pi];
            const int L = std::min (pt.llargada, musics::ticksCompas / 2);
            const int64_t fi = (int64_t) (k + 1) * musics::ticksCompas, ini = fi - L;
            // la nota del baix que sonava abans (per quedar-se al mateix registre)
            int ancora = -1;
            for (auto& x : out) if (x.rol == musics::Rol::Baix && x.tick < ini && x.tick >= ini - musics::ticksCompas) ancora = x.nota;
            if (ancora < 0) continue;   // el baix no tocava: no hi ha res a lligar
            // es treu el que tocava el baix en aquest tros i s'escurça el que hi entrava
            out.erase (std::remove_if (out.begin(), out.end(), [&] (const musics::NotaSona& x)
                                       { return x.rol == musics::Rol::Baix && x.tick >= ini && x.tick < fi; }), out.end());
            for (auto& x : out) if (x.rol == musics::Rol::Baix && x.tick < ini && x.tick + x.durada > ini) x.durada = (int) std::max<int64_t> (10, ini - x.tick);
            // el camí: de l'arrel actual cap a mig to de l'arrel nova
            const int R = ancora + ((acords[(size_t) k].arrel - ancora + 6) % 12 + 12) % 12 - 6;   // l'arrel actual, a prop
            int T = R + ((acords[(size_t) k + 1].arrel - R) % 12 + 12) % 12;
            if (T - R > 6) T -= 12;
            const int aprop = T >= R ? T - 1 : T + 1;
            std::vector<int> cami;
            const int quantes = (int) std::count_if (pt.notes.begin(), pt.notes.end(), [&] (const musics::Nota& x) { return x.tick < L; });
            for (int q = 0; q < quantes; ++q)
            {
                if (q == quantes - 1) { cami.push_back (aprop); break; }
                // per l'escala, des de l'arrel en direcció a l'acord nou (sense passar-se)
                int nota = q == 0 ? R : cami.back() + (T >= R ? 1 : -1);
                while (! alEscala (nota) && nota != aprop) nota += (T >= R ? 1 : -1);
                if ((T >= R && nota >= aprop) || (T < R && nota <= aprop)) nota = q % 2 == 0 ? R : R + 7;   // no hi cap: arrel i quinta
                cami.push_back (nota);
            }
            int q = 0;
            for (auto& x : pt.notes)
            {
                if (x.tick >= L || q >= (int) cami.size()) continue;
                int nota = cami[(size_t) q++];
                while (nota < 28) nota += 12;
                while (nota > 64) nota -= 12;
                noves.push_back ({ ini + x.tick, nota, std::clamp ((int) x.vel, 1, 127), std::min<int> (x.durada, (int) (fi - ini - x.tick)), musics::Rol::Baix, PaperBaix });
            }
        }
        out.insert (out.end(), noves.begin(), noves.end());
    }
    }
}
