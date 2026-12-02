#include "mibase/Creador.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <set>

namespace mibase::creador
{
    namespace
    {
        // ---- Text: minúscules i sense accents (UTF-8), només lletres, xifres i espais ----
        std::string normalitza (const std::string& s)
        {
            static const std::pair<const char*, char> accents[] = {
                { "\xC3\xA0", 'a' }, { "\xC3\xA1", 'a' }, { "\xC3\xA2", 'a' }, { "\xC3\xA4", 'a' }, { "\xC3\x80", 'a' }, { "\xC3\x81", 'a' },
                { "\xC3\xA8", 'e' }, { "\xC3\xA9", 'e' }, { "\xC3\xAA", 'e' }, { "\xC3\xAB", 'e' }, { "\xC3\x88", 'e' }, { "\xC3\x89", 'e' },
                { "\xC3\xAC", 'i' }, { "\xC3\xAD", 'i' }, { "\xC3\xAF", 'i' }, { "\xC3\x8D", 'i' }, { "\xC3\x8F", 'i' },
                { "\xC3\xB2", 'o' }, { "\xC3\xB3", 'o' }, { "\xC3\xB4", 'o' }, { "\xC3\xB6", 'o' }, { "\xC3\x92", 'o' }, { "\xC3\x93", 'o' },
                { "\xC3\xB9", 'u' }, { "\xC3\xBA", 'u' }, { "\xC3\xBC", 'u' }, { "\xC3\x9A", 'u' }, { "\xC3\x9C", 'u' },
                { "\xC3\xA7", 'c' }, { "\xC3\x87", 'c' }, { "\xC3\xB1", 'n' }, { "\xC3\x91", 'n' }, { "\xC2\xB7", ' ' } };
            std::string r;
            for (size_t i = 0; i < s.size();)
            {
                bool fet = false;
                for (auto& [u, c] : accents)
                {
                    const size_t n = std::char_traits<char>::length (u);
                    if (s.compare (i, n, u) == 0) { r.push_back (c); i += n; fet = true; break; }
                }
                if (fet) continue;
                const unsigned char c = (unsigned char) s[i++];
                if (std::isalnum (c)) r.push_back ((char) std::tolower (c));
                else if (c < 0x80) r.push_back (' ');
            }
            std::string net;
            for (char c : r) if (! (c == ' ' && (net.empty() || net.back() == ' '))) net.push_back (c);
            while (! net.empty() && net.back() == ' ') net.pop_back();
            return net;
        }

        std::vector<std::string> paraules (const std::string& s)
        {
            std::vector<std::string> v;
            size_t a = 0;
            while (a < s.size())
            {
                size_t e = s.find (' ', a);
                if (e == std::string::npos) e = s.size();
                if (e > a) v.push_back (s.substr (a, e - a));
                a = e + 1;
            }
            return v;
        }

        // Una frase normalitzada conté una expressió (de 1 o més paraules) a partir de la paraula i?
        bool coincideix (const std::vector<std::string>& w, size_t i, const std::vector<std::string>& e)
        {
            if (i + e.size() > w.size()) return false;
            for (size_t k = 0; k < e.size(); ++k) if (w[i + k] != e[k]) return false;
            return true;
        }

        // ---- Sinònims de les etiquetes: la primera és el nom que es proposa si a la biblioteca no n'hi ha cap ----
        const std::vector<std::vector<std::string>>& grupsSinonims()
        {
            static const std::vector<std::vector<std::string>> g = {
                { "canyera", "canyer", "canyero", "canera", "canero", "potent", "potente", "contundent", "contundente", "energica", "energic", "energetica", "enganxosa", "tralla", "rabiosa", "rabios" },
                { "intima", "intim", "intimo", "intimista", "tranquila", "tranquil", "tranquilo", "suau", "suave", "delicada", "delicat", "calmada" },
                { "himne", "himno", "anthem" },
                { "estadi", "estadio", "stadium", "multitudinaria" },
                { "corejable", "corejar", "coreable", "coreables", "singalong" },
                { "epica", "epic", "epico", "grandiosa", "grandios", "grandioso" },
                { "balada", "ballad", "baladas" },
                { "melancolica", "melancolic", "melancolico", "trista", "trist", "triste", "nostalgica", "nostalgic", "nostalgico" },
                { "ballable", "bailable", "festiva", "festiu", "festivo", "dance" },
                { "fosca", "fosc", "oscura", "oscuro", "dark" },
                { "alegre", "felic", "feliz", "happy", "optimista" },
                { "acustica", "acustic", "acustico", "acoustic", "desendollada", "unplugged" },
                { "emocional", "emotiva", "emotiu", "emotivo", "emocionant" },
                { "crescendo", "creixent", "va de menys a mes" },
                { "rockera", "rocker", "rockero", "rockeira" },
            };
            return g;
        }

        struct Modificador { std::vector<std::string> e; double v; };
        const std::vector<Modificador>& modificadors()
        {
            static const std::vector<Modificador> m = {
                { { "molt" }, 1.0 }, { { "forca" }, 0.9 }, { { "super" }, 1.0 }, { { "bastant" }, 0.8 }, { { "muy" }, 1.0 }, { { "bastante" }, 0.8 }, { { "very" }, 1.0 },
                { { "una", "mica" }, 0.4 }, { { "un", "poc" }, 0.4 }, { { "poc" }, 0.3 }, { { "algo" }, 0.4 }, { { "un", "poco" }, 0.4 }, { { "lleugerament" }, 0.4 }, { { "una", "pizca" }, 0.3 },
                { { "gens" }, -0.8 }, { { "no" }, -0.8 }, { { "sense" }, -0.8 }, { { "nada" }, -0.8 }, { { "sin" }, -0.8 }, { { "res", "de" }, -0.8 }, { { "ni" }, -0.8 } };
            return m;
        }

        struct NomPart { std::vector<std::string> e; const char* part; };
        const std::vector<NomPart>& nomsPart()
        {
            static const std::vector<NomPart> n = {
                { { "intro" }, "Intro" }, { { "introduccio" }, "Intro" }, { { "introduccion" }, "Intro" },
                { { "estrofa" }, "Estrofa" }, { { "estrofes" }, "Estrofa" }, { { "estrofas" }, "Estrofa" }, { { "verse" }, "Estrofa" }, { { "verso" }, "Estrofa" },
                { { "pretornada" }, "Pont" }, { { "pont" }, "Pont" }, { { "puente" }, "Pont" }, { { "prechorus" }, "Pont" }, { { "pre", "chorus" }, "Pont" }, { { "preestribillo" }, "Pont" },
                { { "tornada" }, "Tornada" }, { { "tornades" }, "Tornada" }, { { "estribillo" }, "Tornada" }, { { "chorus" }, "Tornada" },
                { { "part", "c" }, "C" }, { { "parte", "c" }, "C" }, { { "bridge" }, "C" },
                { { "final" }, "Final" }, { { "outro" }, "Final" }, { { "coda" }, "Final" } };
            return n;
        }

        struct Instrument { std::vector<std::string> e; const char* nom; };
        const std::vector<Instrument>& instruments()
        {
            static const std::vector<Instrument> v = {
                { { "piano" }, "piano" }, { { "pianos" }, "piano" }, { { "teclat" }, "teclats" }, { { "teclats" }, "teclats" }, { { "teclados" }, "teclats" },
                { { "veu" }, "veus" }, { { "veus" }, "veus" }, { { "voz" }, "veus" }, { { "voces" }, "veus" }, { { "cors" }, "veus" }, { { "coros" }, "veus" },
                { { "guitarra", "acustica" }, "guitarra ac\xC3\xBAstica" }, { { "acustica" }, "guitarra ac\xC3\xBAstica" },
                { { "guitarra", "electrica" }, "guitarra el\xC3\xA8" "ctrica" }, { { "guitarres" }, "guitarres" }, { { "guitarra" }, "guitarres" }, { { "guitarras" }, "guitarres" },
                { { "sinte" }, "sintes" }, { { "sintes" }, "sintes" }, { { "sintetitzador" }, "sintes" }, { { "synth" }, "sintes" }, { { "sintetizador" }, "sintes" },
                { { "bateria" }, "bateria" }, { { "drums" }, "bateria" }, { { "baix" }, "baix" }, { { "bajo" }, "baix" },
                { { "cordes" }, "cordes" }, { { "cuerdas" }, "cordes" }, { { "strings" }, "cordes" } };
            return v;
        }

        // Paraules que diuen la força d'una part: -1 (íntima) .. +1 (canyera)
        double intensitatDeParaula (const std::string& w)
        {
            for (auto& x : grupsSinonims()[1]) if (w == x) return -1.0;     // íntima
            for (auto& x : grupsSinonims()[0]) if (w == x) return 1.0;      // canyera
            if (w == "fluixa" || w == "fluix" || w == "lenta" || w == "lent" || w == "despullada" || w == "minimalista") return -0.7;
            if (w == "forta" || w == "fort" || w == "explosiva" || w == "explosiu" || w == "brutal" || w == "epica" || w == "fuerte") return 0.8;
            return 0.0;
        }

        // ---- Pesos ----
        bool te (const std::vector<std::string>& v, const std::string& x) { return std::find (v.begin(), v.end(), x) != v.end(); }

        int preferencia (const cancons::Biblioteca& b, const Peticio& p, const std::string& clau)
        {
            int r = 0;
            for (auto& e : p.estils)
                if (auto it = b.preferencies.find (e); it != b.preferencies.end())
                    if (auto j = it->second.find (clau); j != it->second.end())
                    {
                        if (j->second < 0) return -1;
                        r = 1;
                    }
            return r;
        }

        double factorPref (int pref) { return pref > 0 ? 3.0 : (pref < 0 ? 0.0 : 1.0); }

        template <typename T>
        const T* triaAmbPes (const std::vector<std::pair<T, double>>& v, std::mt19937& atzar)
        {
            double t = 0.0;
            for (auto& [x, w] : v) t += std::max (0.0, w);
            if (t <= 0.0) return nullptr;
            double r = std::uniform_real_distribution<double> (0.0, t) (atzar);
            for (auto& [x, w] : v)
            {
                r -= std::max (0.0, w);
                if (r <= 0.0) return &x;
            }
            return &v.back().first;
        }

        // L'estructura d'una cançó, sense els trossets de 2 compassos o menys i ajuntant les parts seguides amb el mateix nom
        std::vector<std::pair<std::string, int>> estructuraNeta (const cancons::Fitxa& f)
        {
            std::vector<std::pair<std::string, int>> r;
            for (auto& s : f.seccions)
            {
                const int n = s.compasFi - s.compasIni;
                if (n <= 2) continue;
                if (! r.empty() && r.back().first == s.nom) r.back().second += n;
                else r.push_back ({ s.nom, n });
            }
            return r;
        }

        std::string textEstructura (const std::vector<std::pair<std::string, int>>& e)
        {
            std::string s;
            for (auto& [n, c] : e) { if (! s.empty()) s += " \xC2\xB7 "; s += n; }
            return s;
        }

        int arrodoneix (int c) { return std::max (4, (int) std::lround (c / 2.0) * 2); }
    }

    // =================================================================================================================
    Peticio interpreta (const std::string& frase, const cancons::Biblioteca& b)
    {
        Peticio p;
        const auto n = normalitza (frase);
        const auto w = paraules (n);

        // Estils: el nom sencer; si no n'hi ha cap, els que comparteixen una paraula llarga («indie»)
        for (auto& e : b.estils)
        {
            const auto ew = paraules (normalitza (e));
            if (ew.empty()) continue;
            for (size_t i = 0; i < w.size(); ++i) if (coincideix (w, i, ew)) { p.estils.push_back (e); break; }
        }
        if (p.estils.empty())
            for (auto& e : b.estils)
                for (auto& pe : paraules (normalitza (e)))
                    if (pe.size() >= 4 && te (w, pe)) { if (! te (p.estils, e)) p.estils.push_back (e); break; }

        // Les parts esmentades i el tros de frase que els toca (fins a la següent part o el final de la frase)
        std::vector<std::pair<size_t, std::string>> llocsPart;
        for (size_t i = 0; i < w.size(); ++i)
            for (auto& np : nomsPart())
                if (coincideix (w, i, np.e)) { llocsPart.push_back ({ i, np.part }); break; }
        std::vector<int> partDeParaula (w.size(), -1);
        // els separadors originals (comes, punts) tallen el tros d'una part
        std::vector<bool> tall (w.size(), false);
        {
            size_t k = 0;
            bool hiHaTall = false;
            for (size_t i = 0; i < frase.size(); ++i)
            {
                const char c = frase[i];
                if (c == ',' || c == '.' || c == ';' || c == ':') hiHaTall = true;
                else if (std::isalnum ((unsigned char) c) || (unsigned char) c >= 0x80)
                {
                    // inici d'una paraula
                    if (i == 0 || ! (std::isalnum ((unsigned char) frase[i - 1]) || (unsigned char) frase[i - 1] >= 0x80))
                    {
                        if (k < tall.size()) tall[k] = hiHaTall;
                        hiHaTall = false;
                        ++k;
                    }
                }
            }
        }
        for (size_t j = 0; j < llocsPart.size(); ++j)
        {
            const size_t ini = llocsPart[j].first;
            const size_t fi = j + 1 < llocsPart.size() ? llocsPart[j + 1].first : w.size();
            // abans del nom de la part, dues paraules («una intro», «intro íntima»): també poden ser seves
            for (size_t i = ini >= 2 ? ini - 2 : 0; i < ini; ++i) if (partDeParaula[i] < 0) partDeParaula[i] = (int) j;
            for (size_t i = ini; i < fi; ++i)
            {
                if (i > ini && tall[i]) break;
                partDeParaula[i] = (int) j;
            }
        }

        // Etiquetes: les de la biblioteca (també de sinònims) i les dels sinònims encara que no n'hi hagi cap
        std::set<std::string> etiqBib;
        for (auto& f : b.cancons) for (auto& t : f.etiquetes) etiqBib.insert (t);
        // el modificador més proper abans de la paraula («molt íntima, gens canyera»: «gens» és de canyera), sense passar d'una coma
        auto modificadorAbans = [&] (size_t i)
        {
            for (size_t d = 1; d <= 3 && d <= i; ++d)
            {
                if (tall[i - d + 1]) break;
                const size_t k = i - d;
                for (auto& m : modificadors())
                    if (coincideix (w, k, m.e) && k + m.e.size() <= i) return m.v;
            }
            return 0.7;
        };
        auto afegeixEtiq = [&] (const std::string& t, double v)
        {
            for (auto& [x, y] : p.etiquetes) if (x == t) { if (std::abs (v) > std::abs (y)) y = v; return; }
            p.etiquetes.push_back ({ t, v });
        };
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (partDeParaula[i] >= 0) continue;   // el que va amb una part és per a la part, no per a la cançó
            bool trobada = false;
            for (auto& t : etiqBib)
            {
                const auto tw = paraules (normalitza (t));
                if (! tw.empty() && coincideix (w, i, tw)) { afegeixEtiq (t, modificadorAbans (i)); trobada = true; }
            }
            if (trobada) continue;
            for (auto& g : grupsSinonims())
            {
                bool hi = false;
                for (auto& s : g) if (coincideix (w, i, paraules (s))) { hi = true; break; }
                if (! hi) continue;
                // l'etiqueta de la biblioteca d'aquest grup (si n'hi ha), o el primer nom
                std::string nom = g.front();
                for (auto& t : etiqBib)
                    for (auto& s : g) if (normalitza (t) == s) { nom = t; break; }
                afegeixEtiq (nom, modificadorAbans (i));
                break;
            }
        }

        // Per a cada part: força i instruments
        for (size_t j = 0; j < llocsPart.size(); ++j)
        {
            auto& pp = p.parts[llocsPart[j].second];
            bool sense = false;
            for (size_t i = 0; i < w.size(); ++i)
            {
                if (partDeParaula[i] != (int) j) continue;
                if (w[i] == "sense" || w[i] == "sin" || w[i] == "without") { sense = true; continue; }
                const double v = intensitatDeParaula (w[i]);
                if (v != 0.0) pp.intensitat = v;
                for (auto& ins : instruments())
                    if (coincideix (w, i, ins.e))
                    {
                        auto& dest = sense ? pp.sense : pp.instruments;
                        if (! te (dest, ins.nom)) dest.push_back (ins.nom);
                        sense = false;
                        break;
                    }
            }
        }

        // Tempo
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (partDeParaula[i] >= 0) continue;
            const auto& x = w[i];
            if (x == "rapida" || x == "rapid" || x == "rapido" || x == "accelerada" || x == "fast" || x == "frenetica") p.tempo = 0.85;
            else if (x == "lenta" || x == "lent" || x == "lento" || x == "pausada" || x == "slow") p.tempo = 0.15;
        }
        return p;
    }

    int quantesAmb (const cancons::Biblioteca& b, const std::string& etiqueta)
    {
        int n = 0;
        for (auto& f : b.cancons) if (f.analitzada && te (f.etiquetes, etiqueta)) ++n;
        return n;
    }

    std::vector<double> pesos (const cancons::Biblioteca& b, const Peticio& p)
    {
        std::vector<double> r (b.cancons.size(), 0.0);
        bool algunEstil = false;
        for (size_t i = 0; i < b.cancons.size(); ++i)
        {
            const auto& f = b.cancons[i];
            if (! f.analitzada || f.seccions.empty()) continue;
            bool estil = p.estils.empty();
            for (auto& e : p.estils) estil = estil || te (f.estils, e);
            algunEstil = algunEstil || (estil && ! p.estils.empty());
            double w = (f.revisada ? 1.0 : 0.5) * (f.referencia ? 2.0 : 1.0) * (estil ? 1.0 : 0.1);
            for (auto& [t, v] : p.etiquetes)
            {
                const bool hi = te (f.etiquetes, t);
                if (v > 0.0 && hi) w *= 1.0 + 4.0 * v;
                else if (v < 0.0 && hi) w *= std::max (0.0, 1.0 + v);
            }
            r[i] = w;
        }
        (void) algunEstil;
        return r;
    }

    // =================================================================================================================
    void tornaTempo (Proposta& r, const cancons::Biblioteca& b, const Peticio& p)
    {
        const auto w = pesos (b, p);
        std::vector<std::pair<double, double>> v;   // bpm, pes
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (w[i] <= 0.0) continue;
            const auto& f = b.cancons[i];
            const int d = (int) std::floor (f.bpm / 10.0) * 10;
            const double pf = factorPref (preferencia (b, p, "Tempo||" + std::to_string (d) + "\xE2\x80\x93" + std::to_string (d + 9)));
            if (pf > 0.0) v.push_back ({ f.bpm, w[i] * pf });
        }
        if (v.empty()) { r.bpmMin = 80; r.bpmMax = 160; r.bpm = 80 + 80 * p.tempo; return; }
        std::sort (v.begin(), v.end());
        double t = 0.0;
        for (auto& [x, y] : v) t += y;
        auto quantil = [&] (double q)
        {
            double a = 0.0;
            for (auto& [x, y] : v) { a += y; if (a >= q * t) return x; }
            return v.back().first;
        };
        r.bpmMin = std::round (quantil (0.1));
        r.bpmMax = std::round (quantil (0.9));
        if (r.bpmMax < r.bpmMin + 4) { r.bpmMin -= 4; r.bpmMax += 4; }
        r.bpm = std::round (r.bpmMin + (r.bpmMax - r.bpmMin) * std::clamp (p.tempo, 0.0, 1.0));
    }

    void dauTonalitat (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        const auto w = pesos (b, p);
        std::vector<std::pair<std::pair<int, bool>, double>> v;
        for (size_t i = 0; i < w.size(); ++i)
            if (w[i] > 0.0) v.push_back ({ { b.cancons[i].to, b.cancons[i].menor }, w[i] });
        if (auto* x = triaAmbPes (v, atzar)) { r.to = x->first; r.menor = x->second; }
        reescriuAcords (r);
    }

    void dauEstructura (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        const auto w = pesos (b, p);
        std::vector<std::pair<std::vector<std::pair<std::string, int>>, double>> v;
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (w[i] <= 0.0) continue;
            auto e = estructuraNeta (b.cancons[i]);
            if (e.size() < 2) continue;
            const double pf = factorPref (preferencia (b, p, "Estructura||" + textEstructura (e)));
            if (pf > 0.0) v.push_back ({ e, w[i] * pf });
        }
        std::vector<std::pair<std::string, int>> e;
        if (auto* x = triaAmbPes (v, atzar)) e = *x;
        else e = { { "Intro", 4 }, { "Estrofa", 16 }, { "Pont", 8 }, { "Tornada", 16 }, { "Estrofa", 16 }, { "Pont", 8 }, { "Tornada", 16 }, { "C", 8 }, { "Tornada", 16 }, { "Final", 4 } };
        // les parts amb cadenat es mantenen si n'hi ha una amb el mateix nom
        const auto abans = r.parts;
        r.parts.clear();
        for (auto& [nom, c] : e)
        {
            Part pt;
            pt.nom = nom;
            pt.compassos = arrodoneix (c);
            for (auto& a : abans) if (a.cadenat && a.nom == nom) { pt.graus = a.graus; pt.cadenat = true; break; }
            r.parts.push_back (pt);
        }
        // si demana coses per a una part que no hi és (una intro), s'hi afegeix
        for (auto& [nom, pp] : p.parts)
        {
            bool hi = false;
            for (auto& x : r.parts) hi = hi || x.nom == nom;
            if (hi) continue;
            Part pt;
            pt.nom = nom;
            pt.compassos = nom == "Intro" || nom == "Final" ? 4 : 8;
            if (nom == "Intro") r.parts.insert (r.parts.begin(), pt); else r.parts.push_back (pt);
        }
    }

    void dauAcords (Proposta& r, size_t part, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        if (part >= r.parts.size()) return;
        auto& pt = r.parts[part];
        const auto w = pesos (b, p);
        // les progressions d'aquesta part a les cançons del mateix mode (major / menor); si no n'hi ha, de qualsevol part
        for (int intent = 0; intent < 2; ++intent)
        {
            std::map<std::string, double> m;
            for (size_t i = 0; i < w.size(); ++i)
            {
                const auto& f = b.cancons[i];
                if (w[i] <= 0.0 || f.menor != r.menor) continue;
                std::set<std::string> vistes;
                for (auto& s : f.seccions)
                {
                    if (s.graus.empty() || (intent == 0 && s.nom != pt.nom)) continue;
                    std::string g;
                    for (auto& x : s.graus) { if (! g.empty()) g += " "; g += x; }
                    if (vistes.insert (g).second) m[g] += w[i];
                }
            }
            std::vector<std::pair<std::string, double>> v;
            for (auto& [g, x] : m)
            {
                const double pf = factorPref (preferencia (b, p, "Progressi\xC3\xB3|" + pt.nom + "|" + g));
                if (pf > 0.0) v.push_back ({ g, x * pf });
            }
            if (auto* x = triaAmbPes (v, atzar))
            {
                pt.graus.clear();
                size_t a = 0;
                while (a < x->size())
                {
                    size_t e = x->find (' ', a);
                    if (e == std::string::npos) e = x->size();
                    if (e > a) pt.graus.push_back (x->substr (a, e - a));
                    a = e + 1;
                }
                break;
            }
        }
        if (pt.graus.empty()) pt.graus = r.menor ? std::vector<std::string> { "i", "bVI", "bIII", "bVII" } : std::vector<std::string> { "I", "V", "vi", "IV" };
        reescriuAcords (r);
    }

    void reescriuAcords (Proposta& r)
    {
        for (auto& pt : r.parts)
        {
            pt.acords.clear();
            for (auto& g : pt.graus) pt.acords.push_back (acordDeGrau (g, r.to, r.menor));
        }
    }

    Proposta proposa (const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar, const Proposta* abans)
    {
        Proposta r;
        if (abans != nullptr) r = *abans;
        const auto w = pesos (b, p);
        r.cancons = 0;
        for (double x : w) if (x > 0.0) ++r.cancons;
        r.avis.clear();
        if (r.cancons == 0) r.avis = "Encara no hi ha cap can\xC3\xA7\xC3\xB3 analitzada: la proposta \xC3\xA9s gen\xC3\xA8rica.";
        else if (r.cancons < 5) r.avis = "Nom\xC3\xA9s hi ha " + std::to_string (r.cancons) + " can\xC3\xA7ons que hi encaixin: la proposta ser\xC3\xA0 poc variada.";
        if (! r.cadenatTempo) tornaTempo (r, b, p);
        if (! r.cadenatTon) dauTonalitat (r, b, p, atzar);
        if (! r.cadenatEstructura || r.parts.empty()) dauEstructura (r, b, p, atzar);
        // una progressió per nom de part (les parts amb el mateix nom fan els mateixos acords)
        std::map<std::string, std::vector<std::string>> fetes;
        for (size_t i = 0; i < r.parts.size(); ++i)
        {
            auto& pt = r.parts[i];
            if (pt.cadenat && ! pt.graus.empty()) { fetes.emplace (pt.nom, pt.graus); continue; }
            if (auto it = fetes.find (pt.nom); it != fetes.end()) { pt.graus = it->second; continue; }
            dauAcords (r, i, b, p, atzar);
            fetes[pt.nom] = r.parts[i].graus;
        }
        reescriuAcords (r);
        return r;
    }

    std::string acordDeGrau (const std::string& grau, int to, bool tonMenor)
    {
        size_t i = 0;
        int alt = 0;
        while (i < grau.size() && (grau[i] == 'b' || grau[i] == '#')) { alt += grau[i] == 'b' ? -1 : 1; ++i; }
        static const char* romans[7] = { "VII", "VI", "IV", "V", "III", "II", "I" };   // els llargs primer
        static const int index[7] = { 6, 5, 3, 4, 2, 1, 0 };
        static const int semitons[7] = { 0, 2, 4, 5, 7, 9, 11 };
        std::string resta = grau.substr (i), maj;
        for (char c : resta) maj.push_back ((char) std::toupper ((unsigned char) c));
        for (int k = 0; k < 7; ++k)
        {
            const std::string rm = romans[k];
            if (maj.compare (0, rm.size(), rm) != 0) continue;
            const bool menorAcord = std::islower ((unsigned char) resta[0]) != 0;
            const int arrel = ((to + semitons[index[k]] + alt) % 12 + 12) % 12;
            return lector::nomAcord (arrel, menorAcord, to, tonMenor);
        }
        return {};
    }

    const std::vector<std::string>& nomsDeParts()
    {
        static const std::vector<std::string> n = { "Intro", "Estrofa", "Pont", "Tornada", "C", "Solo", "Interludi", "Final" };
        return n;
    }
}
