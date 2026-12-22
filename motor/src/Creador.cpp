#include "mibase/Creador.h"
#include "mibase/EscoltaPart.h"
#include "mibase/LectorBaix.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <set>
#include <chrono>
#include <mutex>
#include <thread>

namespace mibase::creador
{
    namespace detall { void sonaNotes (bateria::Mostra& m, const std::vector<musics::NotaSona>& notes, double segTick); }   // CreadorMusics.cpp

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
                { "intima", "intim", "intimo", "intimista", "tranquila", "tranquil", "tranquilo", "suau", "suave", "delicada", "delicat", "calmada",
                  "relaxada", "relaxat", "relajada", "relajado", "relaxed", "chill", "calma", "serena", "sere", "serena" },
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
                // 1.81: el sinte que fa melodia (abans que «sinte» sol)
                { { "sinte", "lead" }, "sinte lead" }, { { "sintetitzador", "lead" }, "sinte lead" }, { { "synth", "lead" }, "sinte lead" }, { { "lead" }, "sinte lead" },
                // 1.80: com toca la guitarra (abans que «guitarra» sola)
                { { "guitarra", "arpegiada" }, "guitarra arpegiada" }, { { "guitarres", "arpegiades" }, "guitarra arpegiada" }, { { "arpegiada" }, "guitarra arpegiada" },
                { { "arpegis" }, "guitarra arpegiada" }, { { "arpegiat" }, "guitarra arpegiada" }, { { "punteig" }, "guitarra arpegiada" }, { { "fingerpicking" }, "guitarra arpegiada" },
                { { "guitarra", "distorsionada" }, "guitarra distorsionada" }, { { "guitarres", "distorsionades" }, "guitarra distorsionada" },
                { { "distorsionada" }, "guitarra distorsionada" }, { { "distorsionades" }, "guitarra distorsionada" }, { { "distorsio" }, "guitarra distorsionada" },
                { { "guitarra", "rasguejada" }, "guitarra rasguejada" }, { { "rasgueig" }, "guitarra rasguejada" }, { { "rasguejada" }, "guitarra rasguejada" },
                { { "orgue" }, "orgue" }, { { "organo" }, "orgue" }, { { "organ" }, "orgue" }, { { "piano", "electric" }, "piano el\xC3\xA8" "ctric" }, { { "rhodes" }, "piano el\xC3\xA8" "ctric" },
                { { "banjo" }, "banjo" }, { { "acordio" }, "acordi\xC3\xB3" }, { { "metalls" }, "metalls" }, { { "vents" }, "metalls" },
                { { "guitarra", "acustica" }, "guitarra ac\xC3\xBAstica" }, { { "acustica" }, "guitarra ac\xC3\xBAstica" },
                { { "guitarra", "electrica" }, "guitarra el\xC3\xA8" "ctrica" }, { { "guitarres" }, "guitarres" }, { { "guitarra" }, "guitarres" }, { { "guitarras" }, "guitarres" },
                { { "sinte" }, "sintes" }, { { "sintes" }, "sintes" }, { { "sintetitzador" }, "sintes" }, { { "synth" }, "sintes" }, { { "sintetizador" }, "sintes" },
                { { "bateria" }, "bateria" }, { { "drums" }, "bateria" }, { { "baix" }, "baix" }, { { "bajo" }, "baix" },
                { { "cordes" }, "cordes" }, { { "cuerdas" }, "cordes" }, { { "strings" }, "cordes" },
                { { "pads" }, "pads" }, { { "pad" }, "pads" }, { { "atmosferes" }, "pads" }, { { "atmosfera" }, "pads" }, { { "colchones" }, "pads" } };   // 1.79
            return v;
        }

        // Paraules que diuen la força d'una part: -1 (íntima) .. +1 (canyera)
        double intensitatDeParaula (const std::string& w)
        {
            for (auto& x : grupsSinonims()[1]) if (w == x) return -1.0;     // íntima
            for (auto& x : grupsSinonims()[0]) if (w == x) return 1.0;      // canyera
            if (w == "fluixa" || w == "fluix" || w == "lenta" || w == "lent" || w == "despullada" || w == "minimalista") return -0.7;
            if (w == "forta" || w == "fort" || w == "explosiva" || w == "explosiu" || w == "brutal" || w == "epica" || w == "fuerte") return 0.8;
            if (w == "anima" || w == "animada" || w == "animat" || w == "arrenca" || w == "explota" || w == "puja" || w == "anima" || w == "animado") return 0.7;   // 1.80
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

        int arrodoneix (int c) { return std::max (4, (int) std::lround (c / 4.0) * 4); }   // 1.60: frases de 4 compassos
    }

    // =================================================================================================================
    namespace
    {
        // 1.128: les cançons i els grups esmentats a la frase («a l'estil de Coldplay», «semblant a Clicks»)
        void referenciesDeFrase (Peticio& p, const std::vector<std::string>& w, const cancons::Biblioteca& b)
        {
            static const std::set<std::string> forts { "estil", "estilo", "style", "semblant", "semblants", "semblante", "parecido",
                "parecida", "similar", "like", "tipus", "tipo", "rotllo", "rollo", "inspirat", "inspirada", "inspirado", "referencia" };
            static const std::set<std::string> fluixos { "com", "como", "aire", "sona", "soni", "suena" };
            static const std::set<std::string> farciment { "a", "al", "als", "de", "del", "dels", "d", "l", "la", "el", "els", "les",
                "en", "to", "los", "las", "lo", "cancons", "canco", "cancion", "grup", "grupo" };
            static const std::set<std::string> atura { "i", "o", "y", "amb", "con", "pero", "que", "per", "para", "with", "but" };
            auto davantTrigger = [&] (size_t i)
            {
                for (size_t k = 1; k <= 4 && k <= i; ++k) if (forts.count (w[i - k]) || fluixos.count (w[i - k])) return true;
                return false;
            };
            std::vector<bool> cobert (w.size(), false);
            std::map<std::string, std::vector<size_t>> perNom;   // nom ensenyat → cançons
            std::vector<std::string> ordre;
            auto esEstil = [&] (const std::vector<std::string>& nw)
            {
                for (auto& e : b.estils) if (paraules (normalitza (e)) == nw) return true;
                return false;
            };
            for (int quin = 0; quin < 2; ++quin)   // 0 títols, 1 grups
            {
                std::map<std::string, std::vector<size_t>> noms;
                for (size_t i = 0; i < b.cancons.size(); ++i)
                {
                    const auto& f = b.cancons[i];
                    auto nom = quin == 0 ? f.meta.titol : f.meta.grup;
                    if (nom.empty()) { const auto m = cancons::deCami (f.fitxer); nom = quin == 0 ? m.titol : m.grup; }
                    if (! nom.empty()) noms[nom].push_back (i);
                }
                for (auto& [nom, cs] : noms)
                {
                    const auto nw = paraules (normalitza (nom));
                    if (nw.empty() || esEstil (nw)) continue;
                    size_t lletres = 0;
                    for (auto& x : nw) lletres += x.size();
                    for (size_t i = 0; i < w.size(); ++i)
                    {
                        if (cobert[i] || ! coincideix (w, i, nw)) continue;
                        if (! davantTrigger (i) && ! (nw.size() >= 2 && lletres >= 10)) continue;
                        for (size_t k = 0; k < nw.size(); ++k) cobert[i + k] = true;
                        if (! perNom.count (nom)) ordre.push_back (nom);
                        auto& v = perNom[nom];
                        for (auto c : cs) if (std::find (v.begin(), v.end(), c) == v.end()) v.push_back (c);
                        break;
                    }
                }
            }
            for (auto& nom : ordre)
            {
                int bones = 0;
                for (auto i : perNom[nom])
                {
                    const auto& f = b.cancons[i];
                    if (! f.analitzada || f.seccions.empty() || f.tempsPerCompas != 4 || f.ternari) continue;
                    ++bones;
                    if (! te (p.referencies, f.fitxer)) p.referencies.push_back (f.fitxer);
                }
                const auto n = perNom[nom].size();
                if (bones == 0) p.noTrobades.push_back (nom + (n == 1 ? " (no es pot fer servir: no és de 4/4 o no està analitzada)" : " (cap cançó de 4/4 analitzada)"));
                else p.nomsReferencia.push_back (n == 1 ? nom : nom + " (" + std::to_string (bones) + " cançons)");
            }
            // el que va després de «a l'estil de», «semblant a» i no és a la biblioteca
            std::set<std::string> sinonims;
            for (auto& g : grupsSinonims()) for (auto& x : g) sinonims.insert (x);
            static const std::set<std::string> generes { "indie", "rock", "pop", "folk", "punk", "jazz", "blues", "funk", "soul",
                "reggae", "rap", "trap", "electronica", "electronic", "balada", "rumba", "ska", "metal", "country", "latin", "latina",
                "flamenco", "hiphop", "hip", "disco", "house", "techno", "lofi", "lo", "grunge", "emo", "gospel", "bossa", "cumbia", "salsa" };
            static const std::set<std::string> articles { "un", "una", "uns", "unes", "algo", "alguna", "algun", "mes", "mas", "molt", "mucho" };
            static const std::set<std::string> llista { "i", "o", "y", "ni", "or", "and" };
            for (size_t t = 0; t < w.size(); ++t)
            {
                if (! forts.count (w[t])) continue;
                size_t pos = t + 1;
                for (int item = 0; item < 5 && pos < w.size(); ++item)   // «a l'estil de X, o Y i Z»
                {
                    while (pos < w.size() && farciment.count (w[pos])) ++pos;
                    if (pos >= w.size()) break;
                    if (cobert[pos]) { while (pos < w.size() && cobert[pos]) ++pos; }
                    else
                    {
                        const size_t s = pos;
                        std::string tros;
                        bool valid = ! articles.count (w[s]);
                        for (auto& np : nomsPart()) valid = valid && ! coincideix (w, s, np.e);
                        for (; pos < w.size() && pos < s + 5; ++pos)
                        {
                            if (llista.count (w[pos]) || atura.count (w[pos]) || forts.count (w[pos]) || fluixos.count (w[pos])) break;
                            if (cobert[pos] || sinonims.count (w[pos]) || generes.count (w[pos])) { valid = false; break; }
                            for (auto& e : p.estils) for (auto& x : paraules (normalitza (e))) valid = valid && x != w[pos];
                            tros += (tros.empty() ? "" : " ") + w[pos];
                        }
                        if (! valid) break;
                        if (! tros.empty() && ! te (p.noTrobades, tros)) p.noTrobades.push_back (tros);
                    }
                    if (pos < w.size() && llista.count (w[pos])) { ++pos; continue; }
                    break;
                }
            }
        }
    }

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
        std::vector<bool> tall (w.size(), false), tallFort (w.size(), false);   // 1.80: el punt acaba el tros d'una part; la coma, no
        {
            size_t k = 0;
            bool hiHaTall = false, hiHaFort = false;
            for (size_t i = 0; i < frase.size(); ++i)
            {
                const char c = frase[i];
                if (c == '.' || c == ';' || c == ':' || c == '!' || c == '?') hiHaFort = true;
                if (c == ',' || c == '.' || c == ';' || c == ':') hiHaTall = true;
                else if (std::isalnum ((unsigned char) c) || (unsigned char) c >= 0x80)
                {
                    // inici d'una paraula
                    if (i == 0 || ! (std::isalnum ((unsigned char) frase[i - 1]) || (unsigned char) frase[i - 1] >= 0x80))
                    {
                        if (k < tall.size()) { tall[k] = hiHaTall; tallFort[k] = hiHaFort; }
                        hiHaTall = false;
                        hiHaFort = false;
                        ++k;
                    }
                }
            }
        }
        // 1.82: «Comença suau amb...» o «Al principi...» a l'inici d'una frase és la intro; «Acaba...», el final
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (i > 0 && ! tallFort[i]) continue;
            const auto& x = w[i];
            const char* part = nullptr;
            if (x == "comenca" || x == "comencem" || x == "comencara" || x == "empieza" || x == "starts" || (x == "al" && i + 1 < w.size() && w[i + 1] == "principi")) part = "Intro";
            else if (x == "acaba" || x == "acabara" || x == "acabem" || x == "termina" || x == "ends") part = "Final";
            if (part == nullptr) continue;
            bool jaHi = false;
            for (auto& l : llocsPart) jaHi = jaHi || l.first == i;
            if (! jaHi) llocsPart.push_back ({ i, part });
        }
        std::sort (llocsPart.begin(), llocsPart.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        for (size_t j = 0; j < llocsPart.size(); ++j)
        {
            const size_t ini = llocsPart[j].first;
            const size_t fi = j + 1 < llocsPart.size() ? llocsPart[j + 1].first : w.size();
            // abans del nom de la part, dues paraules («una intro», «intro íntima»): també poden ser seves
            for (size_t i = ini >= 2 ? ini - 2 : 0; i < ini; ++i) if (partDeParaula[i] < 0) partDeParaula[i] = (int) j;
            for (size_t i = ini; i < fi; ++i)
            {
                if (i > ini && tallFort[i]) break;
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
            bool sense = false, entra = false;
            std::string ultim;          // 1.81: l'últim instrument dit (per a «la bateria suau», «un pad amb un so greu»)
            size_t onUltim = 0;
            for (size_t i = 0; i < w.size(); ++i)
            {
                if (partDeParaula[i] != (int) j) continue;
                if (tall[i]) { entra = false; ultim.clear(); }
                const auto& x = w[i];
                // 1.81: «no vull guitarra», «res de bateria», «sense baix»
                if (x == "sense" || x == "sin" || x == "without" || (x == "no" && i + 1 < w.size() && w[i + 1] != "pas")
                    || (x == "res" && i + 1 < w.size() && w[i + 1] == "de")) { sense = true; entra = false; continue; }
                if (x == "nomes" || x == "solament" || x == "unicament" || x == "solo" || x == "only" || x == "sols") { pp.nomes = true; sense = false; continue; }   // 1.80
                if (x == "amb" || x == "con" || x == "with") { sense = false; continue; }
                if (x == "entra" || x == "entren" || x == "entri" || x == "comenca" || x == "comencen" || x == "apareix" || x == "apareixen" || x == "afegeix" || x == "s afegeix")
                { entra = true; sense = false; continue; }
                // 1.82: «només el bombo (de la bateria)», «només bombo i caixa»: quines peces de la bateria
                if ((x == "bombo" || x == "bombos" || x == "kick" || x == "caixa" || x == "caja" || x == "snare") && pp.nomes)
                {
                    auto& pc = pp.com["peces"];
                    const std::string peca = (x == "caixa" || x == "caja" || x == "snare") ? "caixa" : "bombo";
                    if (pc.find (peca) == std::string::npos) pc += (pc.empty() ? "" : " ") + peca;
                    if (! te (pp.instruments, "bateria")) pp.instruments.push_back ("bateria");
                    continue;
                }
                // 1.81: «acords oberts» darrere d'una guitarra: rasguejada
                if (x == "acords" && i + 1 < w.size() && (w[i + 1] == "oberts" || w[i + 1] == "obert") && ultim.rfind ("guitarr", 0) == 0 && i - onUltim <= 3)
                {
                    std::replace (pp.instruments.begin(), pp.instruments.end(), ultim, std::string ("guitarra rasguejada"));
                    ultim = "guitarra rasguejada";
                    continue;
                }
                // 1.81: com sona (greu, brillant) o com toca (suau, fort) l'instrument que s'acaba de dir
                const bool aprop = ! ultim.empty() && i - onUltim <= 4;
                if (aprop && (x == "greu" || x == "greus" || x == "fosc" || x == "fosca" || x == "grave" || x == "profund" || x == "oscuro" || x == "dark")) { pp.com[ultim] = "greu"; continue; }
                if (aprop && (x == "brillant" || x == "brillante" || x == "bright" || x == "agut")) { pp.com[ultim] = "brillant"; continue; }
                const double v = intensitatDeParaula (x);
                if (v != 0.0)
                {
                    if (aprop) pp.com[ultim] = v < 0.0 ? "suau" : "forta";
                    else pp.intensitat = v;
                }
                for (auto& ins : instruments())
                    if (coincideix (w, i, ins.e))
                    {
                        auto& dest = sense ? pp.sense : pp.instruments;
                        if (! te (dest, ins.nom)) dest.push_back (ins.nom);
                        if (entra && ! sense && ! te (pp.entren, ins.nom)) pp.entren.push_back (ins.nom);
                        ultim = sense ? std::string() : ins.nom;
                        onUltim = i + ins.e.size() - 1;
                        i += ins.e.size() - 1;
                        sense = false;
                        break;
                    }
            }
        }

        // 1.79: el que no va amb cap part és per a tota la cançó: «sense bateria», «només amb pads», «íntima»
        {
            bool sense = false;
            for (size_t i = 0; i < w.size(); ++i)
            {
                if (partDeParaula[i] >= 0) continue;
                if (i > 0 && tall[i]) sense = false;
                const auto& x = w[i];
                if (x == "sense" || x == "sin" || x == "without" || x == "cap" || (x == "no" && i + 1 < w.size() && w[i + 1] != "pas")
                    || (x == "res" && i + 1 < w.size() && w[i + 1] == "de")) { sense = true; continue; }   // 1.81: «no vull»
                if (x == "amb" || x == "con" || x == "with") { sense = false; continue; }
                if (x == "nomes" || x == "solament" || x == "unicament" || x == "solo" || x == "only" || x == "sols") { p.nomes = true; sense = false; continue; }
                const double v = intensitatDeParaula (x);
                if (v != 0.0) p.global.intensitat = v;
                for (auto& ins : instruments())
                    if (coincideix (w, i, ins.e))
                    {
                        auto& dest = sense ? p.global.sense : p.global.instruments;
                        if (! te (dest, ins.nom)) dest.push_back (ins.nom);
                        break;
                    }
                if (x != "i" && x != "y" && x != "ni" && x != "and" && x != "amb" && x != "con" && x != "la" && x != "el" && x != "de")
                    if (std::none_of (instruments().begin(), instruments().end(), [&] (auto& ins) { return ins.e.size() == 1 && ins.e[0] == x; })) sense = false;
            }
            if (p.global.instruments.empty()) p.nomes = false;
        }

        // Tempo
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (partDeParaula[i] >= 0) continue;
            const auto& x = w[i];
            if (x == "rapida" || x == "rapid" || x == "rapido" || x == "accelerada" || x == "fast" || x == "frenetica") { p.tempo = 0.85; p.tempoDemanat = true; }
            else if (x == "lenta" || x == "lent" || x == "lento" || x == "pausada" || x == "slow") { p.tempo = 0.1; p.tempoDemanat = true; }
        }
        // 1.79: una cançó íntima o relaxada, sense dir el tempo: lenta
        if (! p.tempoDemanat && p.global.intensitat < -0.3) { p.tempo = 0.15; p.tempoDemanat = true; }
        referenciesDeFrase (p, w, b);   // 1.128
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
            if (f.tempsPerCompas != 4 || f.ternari) continue;   // 1.99; 1.107: ni les ternàries (12/8, shuffle): la graella de setzenes no hi va bé: de moment el Creador només aprèn de cançons de 4 temps (3/4 i 6/8, més endavant)
            bool estil = p.estils.empty();
            for (auto& e : p.estils) estil = estil || te (f.estils, e);
            algunEstil = algunEstil || (estil && ! p.estils.empty());
            double w = (f.revisada ? 1.0 : 0.5) * (f.referencia ? 2.0 : 1.0) * (estil ? 1.0 : 0.1);
            // 1.128: les cançons esmentades a la frase manen (més com més fidel); les altres, menys
            if (! p.referencies.empty())
            {
                const double fi = std::clamp (p.fidelitat, 0.0, 1.0);
                if (te (p.referencies, f.fitxer)) w = (f.referencia ? 2.0 : 1.0) * (3.0 + 97.0 * fi * fi);
                else w *= 1.0 - fi;
            }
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
        // 1.79: una cançó lenta en una biblioteca de cançons ràpides: a mig temps (o, si queda massa lenta, a 76)
        if (p.tempoDemanat && p.tempo <= 0.2 && r.bpm > 100.0)
        {
            r.bpm = r.bpm / 2.0 >= 64.0 ? std::round (r.bpm / 2.0) : 76.0;
            r.bpmMin = std::min (r.bpmMin, r.bpm);
        }
    }

    namespace
    {
        /** Una progressió per nom de part (les parts amb el mateix nom fan els mateixos acords), per ordre de paper (primer
            l'estrofa, després la tornada, el pont, la C i la resta). Les parts amb cadenat es queden els seus acords. */
        void triaAcordsDeTotes (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
        {
            std::vector<std::string> noms;
            for (auto& pt : r.parts) if (std::find (noms.begin(), noms.end(), pt.nom) == noms.end()) noms.push_back (pt.nom);
            auto ordre = [] (const std::string& n) { return n == "Estrofa" ? 0 : n == "Tornada" ? 1 : n == "Pont" ? 2 : n == "C" ? 3 : 4; };
            std::stable_sort (noms.begin(), noms.end(), [&] (const std::string& x, const std::string& y) { return ordre (x) < ordre (y); });
            for (auto& pt : r.parts) if (! (pt.cadenat && ! pt.graus.empty())) pt.graus.clear();   // es tornen a triar totes
            for (auto& n : noms)
            {
                size_t i = r.parts.size();
                for (size_t k = 0; k < r.parts.size(); ++k) if (r.parts[k].nom == n) { i = k; break; }
                if (i == r.parts.size()) continue;
                std::vector<std::string> g;
                for (auto& q : r.parts) if (q.nom == n && q.cadenat && ! q.graus.empty()) g = q.graus;
                if (g.empty()) { dauAcords (r, i, b, p, atzar); g = r.parts[i].graus; }
                for (auto& q : r.parts) if (q.nom == n) q.graus = g;
            }
            reescriuAcords (r);
        }
    }

    void dauTonalitat (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        // 1.91.1: els acords són graus d'un mode (major o menor). Si hi ha parts amb els acords amb cadenat, la tonalitat
        // nova és del mateix mode; si no, i el mode canvia, els acords es tornen a triar en el mode nou (abans es
        // quedaven els del mode d'abans: «Mi menor» amb acords de Mi major).
        bool fixos = false;
        for (auto& pt : r.parts) fixos = fixos || (pt.cadenat && ! pt.graus.empty());
        const auto w = pesos (b, p);
        std::vector<std::pair<std::pair<int, bool>, double>> v;
        for (size_t i = 0; i < w.size(); ++i)
            if (w[i] > 0.0 && (! fixos || b.cancons[i].menor == r.menor)) v.push_back ({ { b.cancons[i].to, b.cancons[i].menor }, w[i] });
        const bool menorAbans = r.menor;
        if (auto* x = triaAmbPes (v, atzar)) { r.to = x->first; r.menor = x->second; }
        if (r.menor != menorAbans && ! r.parts.empty()) triaAcordsDeTotes (r, b, p, atzar);
        else reescriuAcords (r);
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
            pt.compassos = std::min (arrodoneix (c), maximCompassos (nom));   // 1.79: una intro de 68 compassos, no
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
            // 1.80: al seu lloc (abans, una estrofa demanada podia quedar darrere del final)
            auto primera = [&] (std::initializer_list<const char*> noms) -> size_t
            {
                for (size_t k = 0; k < r.parts.size(); ++k) for (auto* x : noms) if (r.parts[k].nom == x) return k;
                return r.parts.size();
            };
            size_t on = r.parts.size();
            if (nom == "Intro") on = 0;
            else if (nom == "Final") on = r.parts.size();
            else if (nom == "Estrofa") on = std::min (primera ({ "Pont", "Tornada", "C", "Final" }), r.parts.size());
            else if (nom == "Pont") on = std::min (primera ({ "Tornada", "C", "Final" }), r.parts.size());
            else if (nom == "Tornada") { const auto f = primera ({ "C", "Final" }); on = f; }
            else on = primera ({ "Final" });
            if (on > r.parts.size()) on = r.parts.size();
            if (pt.nom == "Estrofa" || pt.nom == "Tornada") pt.compassos = 16;
            r.parts.insert (r.parts.begin() + (std::ptrdiff_t) on, pt);
        }
        regularitza (r);
        // 1.60: la intensitat de cada part (la que en Roger havia triat per a un nom, es queda)
        for (int i = 0; i < (int) r.parts.size(); ++i)
        {
            auto& pt = r.parts[(size_t) i];
            bool feta = false;
            for (auto& a : abans) if (a.intensitatTriada && a.nom == pt.nom) { pt.intensitat = a.intensitat; pt.intensitatTriada = true; feta = true; break; }
            if (! feta) pt.intensitat = intensitatPerDefecte (pt.nom, p, false);   // l'última tornada ja puja sola (nivellDe)
        }
        aplicaPerParts (r, p);   // 1.80
    }

    namespace
    {
        // 1.72: progressions conegudes (pop, rock, indie...), per graus. El Creador tria entre aquestes i les que ha après
        // de la biblioteca (només si són netes i surten a més d'una cançó), en comptes de copiar el que hagi llegit el Lector.
        const std::vector<std::string>& vocabulari (bool menor)
        {
            static const std::vector<std::string> mj = {
                "I V vi IV", "vi IV I V", "I vi IV V", "I IV V IV", "I IV vi V", "I V IV V", "I IV V", "I bVII IV I",
                "I IV I V", "IV I V vi", "IV V vi", "ii V I", "vi V IV V", "IV I V", "I V vi iii IV I IV V", "I bVII IV",
                "IV V", "vi IV", "ii IV V", "IV vi V", "I iii IV", "I V", "I IV", "vi ii V I", "I bVI bVII I", "IV V I vi",
                "vi IV V", "I V vi V", "IV I", "ii vi IV V" };
            static const std::vector<std::string> mn = {
                "i bVI bIII bVII", "i bVII bVI bVII", "i bVII bVI V", "i iv bVII bIII", "i bVI bVII", "i iv v", "i iv V",
                "i bIII bVII iv", "i bVII", "i iv", "bVI bVII i", "i bVI iv V", "iv bVI V", "bVI bIII bVII i", "i bVII iv i",
                "i v bVI bVII", "bIII bVII iv i", "bVI bVII", "iv V", "i bIII iv bVI", "bVI V", "iv bVII i", "i bVI bVII bVI" };
            return menor ? mn : mj;
        }

        std::vector<std::string> separaGraus (const std::string& t)
        {
            std::vector<std::string> v;
            size_t a = 0;
            while (a < t.size())
            {
                size_t e = t.find (' ', a);
                if (e == std::string::npos) e = t.size();
                if (e > a) v.push_back (t.substr (a, e - a));
                a = e + 1;
            }
            return v;
        }
        std::string uneixGraus (const std::vector<std::string>& v)
        {
            std::string g;
            for (auto& x : v) { if (! g.empty()) g += " "; g += x; }
            return g;
        }

        /** Grau en semitons (respecte de la tònica) i si és menor; -1 si no s'entén. */
        std::pair<int, bool> grauNum (const std::string& g)
        {
            int a = 0;
            bool m = false;
            if (! arrelDeGrau (g, 0, a, m)) return { -1, false };
            return { a, m };
        }

        /** Una progressió neta: de 2 a 8 acords que s'entenen, que caben a la tonalitat (diatònics o manllevats
            habituals) i sense el mateix acord en major i en menor. */
        bool neta (const std::vector<std::string>& v, bool menor)
        {
            if (v.size() < 2 || v.size() > 8) return false;
            static const std::set<std::pair<int, bool>> okMj = { { 0, false }, { 2, true }, { 4, true }, { 5, false }, { 7, false }, { 9, true },
                                                                { 10, false }, { 8, false }, { 3, false }, { 5, true } };
            static const std::set<std::pair<int, bool>> okMn = { { 0, true }, { 5, true }, { 7, true }, { 7, false }, { 3, false }, { 8, false },
                                                                { 10, false }, { 5, false } };
            std::map<int, bool> vist;
            bool diferents = false;
            for (auto& g : v)
            {
                const auto q = grauNum (g);
                if (q.first < 0 || ! (menor ? okMn : okMj).count (q)) return false;
                if (auto it = vist.find (q.first); it != vist.end() && it->second != q.second) return false;
                vist[q.first] = q.second;
                if (g != v[0]) diferents = true;
            }
            return diferents;
        }

        /** Els acords (grau, menor) que ja fan servir les altres parts de la cançó. */
        std::map<int, bool> acordsDeLaCanco (const Proposta& r, const std::string& excepte)
        {
            std::map<int, bool> m;
            for (auto& pt : r.parts)
                if (pt.nom != excepte)
                    for (auto& g : pt.graus) if (const auto q = grauNum (g); q.first >= 0) m.emplace (q.first, q.second);
            return m;
        }

        const std::vector<std::string>* grausDe (const Proposta& r, const std::string& nom)
        {
            for (auto& pt : r.parts) if (pt.nom == nom && ! pt.graus.empty()) return &pt.graus;
            return nullptr;
        }

        int comuns (const std::vector<std::string>& x, const std::vector<std::string>& y)
        {
            std::set<std::string> a (x.begin(), x.end());
            int n = 0;
            for (auto& g : std::set<std::string> (y.begin(), y.end())) n += (int) a.count (g);
            return n;
        }
    }

    void dauAcords (Proposta& r, size_t part, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        if (part >= r.parts.size()) return;
        auto& pt = r.parts[part];
        const auto w = pesos (b, p);
        const auto& nom = pt.nom;
        // Les parts que acompanyen (intro, final, interludi, solo): sovint fan els acords de l'estrofa o de la tornada
        if (nom == "Intro" || nom == "Final" || nom == "Interludi" || nom == "Solo")
        {
            const auto* font = grausDe (r, nom == "Intro" || nom == "Solo" ? "Estrofa" : "Tornada");
            if (font == nullptr) font = grausDe (r, nom == "Intro" || nom == "Solo" ? "Tornada" : "Estrofa");
            if (font != nullptr && font->back() == font->front()) font = nullptr;   // 1.74: s'enganxaria amb la part del costat
            if (font != nullptr && std::uniform_real_distribution<double> (0.0, 1.0) (atzar) < 0.7)
            {
                pt.graus = *font;
                reescriuAcords (r);
                return;
            }
        }
        // 1. el que ha après: els cicles nets de les parts de la biblioteca (del mateix mode), quantes cançons els fan
        std::map<std::string, double> apres;
        std::map<std::string, int> quantes;
        double totalApres = 0.0;
        for (size_t i = 0; i < w.size(); ++i)
        {
            const auto& f = b.cancons[i];
            if (w[i] <= 0.0 || f.menor != r.menor) continue;
            std::set<std::string> vistes;
            for (auto& s : f.seccions)
            {
                if (s.graus.empty()) continue;
                auto cicle = s.graus;
                cicle.resize (cancons::cicleAcords (s.graus).first);
                if (! neta (cicle, r.menor)) continue;
                const auto g = uneixGraus (cicle);
                if (! vistes.insert (g + "|" + s.nom).second) continue;
                const double x = w[i] * (s.nom == nom ? 1.0 : 0.3);
                apres[g] += x;
                totalApres += x;
                ++quantes[g];
            }
        }
        // 2. els candidats: el vocabulari i el que ha après (si surt a més d'una cançó)
        std::map<std::string, double> cands;
        for (auto& g : vocabulari (r.menor)) cands[g] = 1.0;
        for (auto& [g, x] : apres)
            if (cands.count (g) || quantes[g] >= 2) cands[g] += totalApres > 0.0 ? 8.0 * x / totalApres * (double) cands.size() / 10.0 : 0.0;
        // 3. el paper de cada part i la coherència amb la resta de la cançó
        const auto altres = acordsDeLaCanco (r, nom);
        const auto* estrofa = nom != "Estrofa" ? grausDe (r, "Estrofa") : nullptr;
        const auto* tornada = nom != "Tornada" ? grausDe (r, "Tornada") : nullptr;
        std::vector<std::pair<std::string, double>> v;
        std::vector<std::pair<std::string, double>> sensePaper;   // si cap no encaixa amb la resta
        for (auto& [g, x0] : cands)
        {
            const auto gs = separaGraus (g);
            if (! neta (gs, r.menor)) continue;
            double x = x0;
            bool xoca = false;   // el mateix acord en major i en menor que una altra part: no
            for (auto& gr : gs)
                if (const auto q = grauNum (gr); q.first >= 0)
                    if (auto it = altres.find (q.first); it != altres.end() && it->second != q.second) xoca = true;
            const bool tonica = grauNum (gs.front()).first == 0;
            const int darrer = grauNum (gs.back()).first;
            if (nom == "Estrofa") x *= tonica ? 1.6 : 1.0;
            else if (nom == "Tornada")
            {
                if (estrofa != nullptr) x *= comuns (gs, *estrofa) >= 2 ? (gs == *estrofa ? 0.3 : 2.0) : 0.5;
                const int g0 = grauNum (gs.front()).first;
                if (g0 == 0 || g0 == 5 || g0 == 9 || g0 == 8) x *= 1.3;
            }
            else if (nom == "Pont")   // prepara la tornada: acaba en tensió (V, IV, bVII, ii), no comença a la tònica
            {
                if (darrer == 7 || darrer == 5 || darrer == 10 || darrer == 2) x *= 2.0;
                if (tonica) x *= 0.5;
                if ((estrofa && gs == *estrofa) || (tornada && gs == *tornada)) x *= 0.2;
            }
            else if (nom == "C")      // contrasta: no comença a la tònica i comparteix poc amb la tornada
            {
                if (tonica) x *= 0.5;
                if (tornada != nullptr && comuns (gs, *tornada) <= 2) x *= 1.5;
                if ((estrofa && gs == *estrofa) || (tornada && gs == *tornada)) x *= 0.2;
            }
            // 1.74: que l'últim acord d'una part no sigui el mateix amb què comença la següent (i al revés)
            for (size_t k = 0; k < r.parts.size(); ++k)
            {
                if (r.parts[k].nom != nom) continue;
                if (k > 0 && r.parts[k - 1].nom != nom && ! r.parts[k - 1].graus.empty() && r.parts[k - 1].graus.back() == gs.front()) x *= 0.25;
                if (k + 1 < r.parts.size() && r.parts[k + 1].nom != nom && ! r.parts[k + 1].graus.empty() && r.parts[k + 1].graus.front() == gs.back()) x *= 0.25;
            }
            const double pf = factorPref (preferencia (b, p, "Progressi\xC3\xB3|" + nom + "|" + g));
            if (pf <= 0.0) continue;
            x *= pf;
            (xoca ? sensePaper : v).push_back ({ g, x });
        }
        if (v.empty()) v = sensePaper;
        if (auto* x = triaAmbPes (v, atzar)) pt.graus = separaGraus (*x);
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
        const bool estructuraNova = ! r.cadenatEstructura || r.parts.empty();
        if (estructuraNova) dauEstructura (r, b, p, atzar);
        // una progressió per nom de part. 1.72: per ordre de paper, perquè cada una es triï pensant en les altres
        triaAcordsDeTotes (r, b, p, atzar);
        // 1.60: un sol groove per a tota la cançó (amb cadenat, es queda) i la intensitat de cada part
        if (! r.groove.cadenat || ! r.groove.hiHa) dauGroove (r, b, p, atzar);
        if (! r.groove.cadenat) dauBanda (r, p, atzar);   // 1.75: els músics (amb cadenat, es queden)
        allargaMinim (r);           // 1.80: com a mínim 2:30 (les parts repetides porten els seus acords)
        retallaMaxim (r);           // 1.82: i com a màxim 4:30
        if (estructuraNova) dauArranjament (r, b, p, atzar);   // 1.96: intensitats, entrades, parons i pujades de les teves cançons
        omplBaixosApresos (r, b, p);   // 1.86
        omplVeuApresa (r, b, p);       // 1.91
        omplAcompApres (r, b, p);      // 1.92
        if (! r.groove.cadenat) triaInstrumentsLliures (r, p, atzar);   // 1.129
        aplicaInstruments (r, p);   // 1.79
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

// ---- 1.57: el ritme de cada part i la proposta sonant ------------------------------------------------------------------
namespace mibase::creador
{
    bool arrelDeGrau (const std::string& grau, int to, int& arrel, bool& menorAcord)
    {
        size_t i = 0;
        int alt = 0;
        while (i < grau.size() && (grau[i] == 'b' || grau[i] == '#')) { alt += grau[i] == 'b' ? -1 : 1; ++i; }
        static const char* romans[7] = { "VII", "VI", "IV", "V", "III", "II", "I" };
        static const int index[7] = { 6, 5, 3, 4, 2, 1, 0 };
        static const int semitons[7] = { 0, 2, 4, 5, 7, 9, 11 };
        const std::string resta = grau.substr (i);
        if (resta.empty()) return false;
        std::string maj;
        for (char c : resta) maj.push_back ((char) std::toupper ((unsigned char) c));
        for (int k = 0; k < 7; ++k)
        {
            const std::string rm = romans[k];
            if (maj.compare (0, rm.size(), rm) != 0) continue;
            menorAcord = std::islower ((unsigned char) resta[0]) != 0;
            arrel = ((to + semitons[index[k]] + alt) % 12 + 12) % 12;
            return true;
        }
        return false;
    }

    std::vector<std::string> grausPerTriar (bool tonMenor)
    {
        static const std::vector<std::string> major = { "I", "ii", "iii", "IV", "V", "vi", "bVII", "II", "III", "bIII", "iv", "bVI", "v", "VI" };
        static const std::vector<std::string> menor = { "i", "iv", "v", "bIII", "bVI", "bVII", "V", "IV", "ii", "I", "II", "bII", "III", "VI" };
        return tonMenor ? menor : major;
    }

    void regularitza (Proposta& r)
    {
        std::map<std::string, int> llarg;
        for (auto& pt : r.parts)
        {
            pt.compassos = arrodoneix (pt.compassos);
            auto it = llarg.find (pt.nom);
            if (it == llarg.end()) { llarg[pt.nom] = pt.compassos; continue; }
            const int L = it->second;
            // igual que la primera, o la meitat (una variació més curta)
            pt.compassos = (L >= 8 && std::abs (pt.compassos - L / 2) < std::abs (pt.compassos - L)) ? L / 2 : L;
        }
    }

    int intensitatPerDefecte (const std::string& nom, const Peticio& p, bool ultimaTornada)
    {
        if (auto it = p.parts.find (nom); it != p.parts.end() && std::abs (it->second.intensitat) > 0.01)
            return std::clamp ((int) std::lround (1.5 + 1.5 * it->second.intensitat), 0, 3);
        int n = 1;
        if (nom == "Intro" || nom == "Interludi") n = 0;
        else if (nom == "Tornada") n = ultimaTornada ? 3 : 2;
        else if (nom == "Pont" || nom == "Solo" || nom == "Final") n = 2;
        // 1.79: tota la cançó íntima (o canyera): un nivell menys (o més)
        if (p.global.intensitat < -0.3) n = std::max (0, n - (n >= 2 ? 2 : 1));
        else if (p.global.intensitat > 0.3) n = std::min (3, n + 1);
        return n;
    }

    int maximCompassos (const std::string& nom)
    {
        if (nom == "Intro" || nom == "Final") return 8;
        if (nom == "Pont") return 12;
        if (nom == "C" || nom == "Interludi" || nom == "Solo") return 16;
        return 24;
    }

    void retallaMaxim (Proposta& r)
    {
        // 1.82: una proposta de 7 minuts no: es treuen les repeticions del final cap enrere (no la intro, el final ni la
        // primera vegada de cada part); si encara és llarga, s'escurcen les parts més llargues
        for (int volta = 0; volta < 40 && duradaSegons (r) > duradaMaxima; ++volta)
        {
            int treu = -1;
            for (int k = (int) r.parts.size() - 1; k >= 0 && treu < 0; --k)
            {
                const auto& nom = r.parts[(size_t) k].nom;
                if (nom == "Intro" || nom == "Final" || r.parts[(size_t) k].cadenat) continue;
                for (int j = 0; j < k; ++j) if (r.parts[(size_t) j].nom == nom) { treu = k; break; }
            }
            if (treu >= 0) { r.parts.erase (r.parts.begin() + treu); continue; }
            auto mes = std::max_element (r.parts.begin(), r.parts.end(), [] (const Part& a, const Part& b) { return a.compassos < b.compassos; });
            if (mes == r.parts.end() || mes->compassos <= 8) break;
            mes->compassos -= 4;
        }
    }

    void allargaMinim (Proposta& r)
    {
        // 1.80: com a mínim 2:30: es repeteix el bloc estrofa (pont) tornada abans del final (o s'allarga la tornada)
        for (int volta = 0; volta < 8 && duradaSegons (r) < duradaMinima; ++volta)
        {
            std::vector<Part> bloc;
            for (auto& x : r.parts) if (x.nom == "Estrofa" || x.nom == "Pont" || x.nom == "Tornada") { bloc.push_back (x); if (x.nom == "Tornada") break; }
            if (bloc.empty() || bloc.back().nom != "Tornada")
            {
                Part t; t.nom = "Tornada"; t.compassos = 8;
                for (auto& x : r.parts) if (x.nom == "Tornada") t = x;
                bloc = { t };
            }
            size_t on = r.parts.size();
            for (size_t k = 0; k < r.parts.size(); ++k) if (r.parts[k].nom == "Final") { on = k; break; }
            r.parts.insert (r.parts.begin() + (std::ptrdiff_t) on, bloc.begin(), bloc.end());
        }
    }

    double duradaSegons (const Proposta& r)
    {
        int n = 0;
        for (auto& pt : r.parts) n += pt.compassos;
        return r.bpm > 0.0 ? n * 240.0 / r.bpm : 0.0;
    }

    void dauGroove (Proposta& r, const cancons::Biblioteca& b, const Peticio& p, std::mt19937& atzar)
    {
        if (r.groove.cadenat && r.groove.hiHa) return;
        const auto w = pesos (b, p);
        // Cada cançó aporta el seu compàs de bateria més repetit (el groove, no els redobles); els que coincideixen entre
        // cançons sumen pes: el més típic de l'estil surt més sovint.
        struct Cand { size_t canco; int compas; double pes; };
        std::map<std::string, Cand> grooves;
        for (size_t k = 0; k < b.cancons.size(); ++k)
        {
            const auto& f = b.cancons[k];
            if (w[k] <= 0.0 || f.bateria.size() < 8) continue;
            const auto bateriaF = lector::bateriaNeta (f.bateria);   // 1.93: sense el shaker pres per caixa
            double d = 1e9;
            for (double x : { f.bpm, f.bpm * 2.0, f.bpm / 2.0 }) d = std::min (d, std::abs (x - r.bpm));
            const double pesTempo = std::exp (-d / 15.0);
            std::map<std::string, std::pair<int, int>> vist;
            for (int m = 0; m < (int) bateriaF.size(); ++m)
            {
                const auto& g = bateriaF[(size_t) m];
                std::string clau;
                int cops = 0;
                for (int c = 0; c < lector::Plat; ++c) for (auto v : g[(size_t) c]) { clau.push_back (v > 0 ? 'x' : '.'); cops += v > 0; }
                if (cops < 4 || g[lector::Caixa][4] + g[lector::Caixa][12] == 0) continue;   // un groove de rock: caixa al 2 o al 4
                auto& e = vist[clau];
                if (e.first++ == 0) e.second = m;
            }
            int millor = -1, mx = 0;
            std::string clauMillor;
            for (auto& [cl, e] : vist) if (e.first > mx) { mx = e.first; millor = e.second; clauMillor = cl; }
            if (millor < 0) continue;
            auto& c = grooves[clauMillor];
            if (c.pes <= 0.0) { c.canco = k; c.compas = millor; }
            c.pes += w[k] * pesTempo;
        }
        Ritme rt;
        if (! grooves.empty())
        {
            std::vector<const Cand*> v;
            std::vector<double> pw;
            for (auto& [cl, c] : grooves) { v.push_back (&c); pw.push_back (c.pes * c.pes); }   // el típic, encara més
            const auto& tria = *v[std::discrete_distribution<size_t> (pw.begin(), pw.end()) (atzar)];
            const auto& f = b.cancons[tria.canco];
            rt.hiHa = true;
            const auto bateriaF = lector::bateriaNeta (f.bateria);          // 1.93
            const auto baixF = lector::baixQuadrat (f.baix, bateriaF);       // 1.93: el baix a temps amb la bateria
            rt.bateria = bateriaF[(size_t) tria.compas];
            for (auto& carril : { lector::Plat, lector::Toms, lector::Tom2, lector::Tom3 }) rt.bateria[(size_t) carril].fill (0);   // els plats i els toms els posa la intensitat
            if (tria.compas < (int) baixF.size())
            {
                const auto& cb = baixF[(size_t) tria.compas];
                int arrel = -1;
                for (auto& a : f.acords) if (tria.compas + 0.01 >= a.compas && tria.compas + 0.01 < a.compas + a.durada) { arrel = a.arrel; break; }
                int greu = 127;
                for (auto n : cb.nota) if (n >= 0) greu = std::min (greu, (int) n);
                if (greu < 127)
                {
                    if (arrel < 0) arrel = greu % 12;
                    const int base = greu - (((greu - arrel) % 12) + 12) % 12;
                    for (int st = 0; st < 16; ++st)
                        if (cb.nota[(size_t) st] >= 0)
                        {
                            rt.baix[(size_t) st] = (int8_t) std::clamp (cb.nota[(size_t) st] - base, -24, 36);
                            rt.atacBaix[(size_t) st] = cb.atac[(size_t) st];
                        }
                }
            }
            rt.origen = "com a «" + (f.meta.titol.empty() ? std::string ("?") : f.meta.titol) + "»" + (f.meta.grup.empty() ? "" : " (" + f.meta.grup + ")");
        }
        else
        {
            // sense biblioteca: un groove de rock bàsic
            rt.hiHa = true;
            for (int st : { 0, 8, 10 }) rt.bateria[lector::Bombo][(size_t) st] = 110;
            for (int st : { 4, 12 }) rt.bateria[lector::Caixa][(size_t) st] = 110;
            for (int st = 0; st < 16; st += 2) rt.bateria[lector::Charles][(size_t) st] = 80;
            rt.baix[0] = 0; rt.atacBaix[0] = 1; rt.baix[8] = 0; rt.atacBaix[8] = 1;
            rt.origen = "bàsic (no hi ha cap cançó que hi encaixi)";
        }
        rt.cadenat = r.groove.cadenat;
        r.groove = rt;
    }

    namespace
    {
        // 1.60: l'última tornada (si n'hi ha més d'una) puja un nivell
        int nivellDe (const Proposta& r, size_t part)
        {
            const auto& pt = r.parts[part];
            int niv = std::clamp (pt.intensitat, 0, 3);
            if (pt.nom == "Tornada")
            {
                int quantes = 0, ultima = -1;
                for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == "Tornada") { ++quantes; ultima = (int) i; }
                if (quantes >= 2 && (int) part == ultima && ! pt.intensitatApresa) niv = std::min (3, niv + 1);   // 1.96: l'apresa ja hi compta
            }
            return niv;
        }
    }

    std::vector<lector::Graella> bateriaDePart (const Proposta& r, size_t part)
    {
        std::vector<lector::Graella> res;
        if (part >= r.parts.size() || ! r.groove.hiHa) return res;
        const auto& pt = r.parts[part];
        const int niv = nivellDe (r, part);
        using namespace lector;
        // el compàs de la part, segons la intensitat
        Graella g = r.groove.bateria;
        auto& K = g[Bombo];
        auto& S = g[Caixa];
        auto& H = g[Charles];
        auto& P = g[Plat];
        auto escala = [] (std::array<uint8_t, 16>& c, float f) { for (auto& v : c) if (v > 0) v = (uint8_t) std::clamp ((int) std::lround (v * f), 1, 127); };
        if (niv == 0)
        {
            // suau: bombo només a l'1 (i al 3 si hi era), caixa fluixa, charles a negres
            for (int st = 0; st < 16; ++st) if (st != 0 && st != 8) K[(size_t) st] = 0;
            if (K[0] == 0) K[0] = 90;
            escala (S, 0.7f);
            for (int st = 0; st < 16; ++st) H[(size_t) st] = (st % 4 == 0) ? (uint8_t) 60 : (uint8_t) 0;
        }
        else if (niv >= 2)
        {
            // intensa: corxeres de charles com a mínim i un bombo més; màxima: el ride/plats a corxeres en lloc del charles
            for (int st = 0; st < 16; st += 2) if (H[(size_t) st] == 0) H[(size_t) st] = 85;
            escala (H, 1.15f);
            int cops = 0;
            for (auto v : K) cops += v > 0;
            for (int st : { 10, 6, 14 }) if (cops < 4 && K[(size_t) st] == 0 && S[(size_t) st] == 0) { K[(size_t) st] = 100; ++cops; }
            if (niv == 3)
            {
                for (int st = 0; st < 16; ++st) { if (H[(size_t) st] > 0) P[(size_t) st] = H[(size_t) st]; H[(size_t) st] = 0; }
                escala (S, 1.15f);
            }
        }
        for (int k = 0; k < pt.compassos; ++k)
        {
            Graella c = g;
            const bool iniciFrase = k % 4 == 0, finalFrase = k % 4 == 3, finalPart = k == pt.compassos - 1;
            // plat a l'inici de la part i de cada frase (a partir d'intensa)
            if (iniciFrase && (niv >= 2 || (k == 0 && niv >= 1))) { c[Plat][0] = 115; c[Charles][0] = 0; }
            // un element nou a la segona meitat d'una part de 8 o més: el charles s'obre (més fort) o un bombo més
            if (pt.compassos >= 8 && k >= pt.compassos / 2 && niv >= 1)
            {
                for (int st = 2; st < 16; st += 4) if (c[Charles][(size_t) st] > 0) c[Charles][(size_t) st] = (uint8_t) std::min (127, c[Charles][(size_t) st] + 25);
                if (c[Bombo][14] == 0 && c[Caixa][14] == 0 && niv >= 2) c[Bombo][14] = 90;
            }
            // redoble al final de cada frase: curt; al final de la part, més llarg (amb toms si és intensa)
            if (finalPart && niv >= 1)
            {
                for (int st = (niv >= 2 ? 8 : 12); st < 16; ++st) { c[Caixa][(size_t) st] = (uint8_t) (70 + 4 * st); c[Charles][(size_t) st] = 0; c[Plat][(size_t) st] = 0; }
                if (niv >= 2) for (int st : { 12, 13 }) { c[Toms][(size_t) st] = 110; c[Caixa][(size_t) st] = 0; }
                for (int st = 8; st < 16; ++st) if (st != 8) c[Bombo][(size_t) st] = 0;
            }
            else if (finalFrase && niv >= 1)
            {
                c[Caixa][14] = 90; c[Caixa][15] = 100; c[Charles][14] = 0; c[Charles][15] = 0;
            }
            res.push_back (c);
        }
        return res;
    }

    std::vector<std::pair<std::array<int8_t, 16>, std::array<uint8_t, 16>>> baixDePart (const Proposta& r, size_t part,
                                                                                         const std::vector<lector::Graella>* batFora)
    {
        // 1.69: el baix no copia la línia de la cançó de referència (no té sentit amb els acords nous): toca la nota de
        // l'acord seguint la bateria d'aquesta part. Suau: rodona. Base: amb cada bombo. Intensa: corxeres.
        // Màxima: corxeres amb l'octava als contratemps. Al final de cada frase de 4, la quinta per anar cap al següent.
        std::vector<std::pair<std::array<int8_t, 16>, std::array<uint8_t, 16>>> res;
        if (part >= r.parts.size()) return res;
        const auto& pt = r.parts[part];
        const int niv = nivellDe (r, part);
        const auto bat = batFora != nullptr ? *batFora : bateriaDePart (r, part);   // 1.76: o el bombo d'una banda
        for (int k = 0; k < pt.compassos; ++k)
        {
            std::array<int8_t, 16> n;
            std::array<uint8_t, 16> a {};
            n.fill (0);   // l'arrel, aguantada
            a[0] = 1;
            if (niv == 1)
            {
                // amb el bombo: cada cop, la nota (i s'aguanta fins al següent)
                if (k < (int) bat.size())
                    for (int st = 1; st < 16; ++st) if (bat[(size_t) k][lector::Bombo][(size_t) st] > 0) a[(size_t) st] = 1;
            }
            else if (niv >= 2)
            {
                for (int st = 0; st < 16; st += 2) a[(size_t) st] = 1;
                if (niv == 3) for (int st = 2; st < 16; st += 4) n[(size_t) st] = n[(size_t) st + 1] = 12;   // els contratemps, a l'octava
            }
            // final de frase (no a la suau): la quinta a l'última corxera, per anar cap al compàs següent
            if (niv >= 1 && k % 4 == 3 && k + 1 < pt.compassos)
            {
                n[14] = n[15] = 7;
                a[14] = 1;
            }
            res.push_back ({ n, a });
        }
        return res;
    }

    void omplBaixosApresos (Proposta& r, const cancons::Biblioteca& b, const Peticio& p)
    {
        // 1.86: de cada cançó, els compassos de baix amb notes i el seu acord: la línia en semitons sobre l'arrel. Els
        // iguals (de cançons diferents) sumen pes. Es queden els 80 més típics.
        r.baixosApresos.clear();
        const auto w = pesos (b, p);
        std::map<std::string, Proposta::BaixApres> totes;
        for (size_t k = 0; k < b.cancons.size(); ++k)
        {
            const auto& f = b.cancons[k];
            if (w[k] <= 0.0 || f.baix.empty() || f.acords.empty()) continue;
            const auto baixF = lector::baixQuadrat (f.baix, lector::bateriaNeta (f.bateria));   // 1.93: a temps amb la bateria
            for (int m = 0; m < (int) baixF.size(); ++m)
            {
                const auto& cb = baixF[(size_t) m];
                int arrel = -1; bool menor = false;
                for (auto& a : f.acords)
                    if (m + 0.01 >= a.compas && m + 0.01 < a.compas + a.durada) { arrel = a.arrel; menor = a.menor; break; }
                int greu = 127, atacs = 0;
                for (int st = 0; st < 16; ++st) if (cb.nota[(size_t) st] >= 0) { greu = std::min (greu, (int) cb.nota[(size_t) st]); atacs += cb.atac[(size_t) st] != 0; }
                if (arrel < 0 || greu == 127 || atacs == 0) continue;
                const int base = greu - (((greu - arrel) % 12) + 12) % 12;
                Proposta::BaixApres x;
                x.nota.fill (-128);
                std::string clau;
                for (int st = 0; st < 16; ++st)
                {
                    if (cb.nota[(size_t) st] >= 0) { x.nota[(size_t) st] = (int8_t) std::clamp (cb.nota[(size_t) st] - base, -24, 36); x.atac[(size_t) st] = cb.atac[(size_t) st]; }
                    clau += std::to_string (x.nota[(size_t) st]) + (x.atac[(size_t) st] ? "!" : ",");
                }
                x.menor = menor;
                auto& e = totes[clau + (menor ? "m" : "M")];
                if (e.pes <= 0.0) { e = x; e.origen = f.meta.titol; }
                e.pes += w[k];
            }
        }
        for (auto& [c, x] : totes) r.baixosApresos.push_back (x);
        std::stable_sort (r.baixosApresos.begin(), r.baixosApresos.end(), [] (const auto& a, const auto& b2) { return a.pes > b2.pes; });
        if (r.baixosApresos.size() > 80) r.baixosApresos.resize (80);
    }

    std::vector<std::pair<std::array<int8_t, 16>, std::array<uint8_t, 16>>> baixApresDePart (const Proposta& r, size_t part)
    {
        // 1.86: per a cada frase de 4 compassos, una línia apresa (segons la intensitat: suau, poques notes; intensa,
        // moltes), adaptada a l'acord de cada compàs: la tercera, menor o major; la setena, la de l'acord.
        std::vector<std::pair<std::array<int8_t, 16>, std::array<uint8_t, 16>>> res;
        if (part >= r.parts.size() || r.baixosApresos.empty()) return res;
        const auto& pt = r.parts[part];
        const int niv = nivellDe (r, part);
        const int variant = pt.variant.count (PaperBaix) ? pt.variant.at (PaperBaix) : 0;
        auto atacs = [] (const Proposta::BaixApres& x) { int n = 0; for (auto a : x.atac) n += a != 0; return n; };
        const int mn = niv == 0 ? 1 : niv == 1 ? 2 : niv == 2 ? 4 : 6, mx = niv == 0 ? 2 : niv == 1 ? 6 : niv == 2 ? 10 : 16;
        std::vector<const Proposta::BaixApres*> c;
        std::vector<double> pw;
        for (auto& x : r.baixosApresos) if (atacs (x) >= mn && atacs (x) <= mx) { c.push_back (&x); pw.push_back (x.pes); }
        if (c.empty()) for (auto& x : r.baixosApresos) { c.push_back (&x); pw.push_back (x.pes); }
        for (int k = 0; k < pt.compassos; ++k)
        {
            std::mt19937 at ((unsigned) (std::hash<std::string> {} (pt.nom) ^ (unsigned) (k / 4) * 7919u ^ (unsigned) variant * 104729u));
            const auto& x = *c[std::discrete_distribution<size_t> (pw.begin(), pw.end()) (at)];
            bool men = r.menor;
            int arrel = r.to;
            if (! pt.graus.empty()) arrelDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, arrel, men);
            std::array<int8_t, 16> n;
            for (int st = 0; st < 16; ++st)
            {
                int o = x.nota[(size_t) st];
                if (o != -128)
                {
                    const int i = ((o % 12) + 12) % 12, oct = o - i;
                    int j = i;
                    if (i == 3 || i == 4) j = men ? 3 : 4;
                    else if (i == 10 || i == 11) j = men ? 10 : (i == 11 && ! x.menor ? 11 : 10);
                    else if (i == 1) j = 0;
                    else if (i == 6) j = 7;
                    o = oct + j;
                }
                n[(size_t) st] = (int8_t) o;
            }
            res.push_back ({ n, x.atac });
        }
        return res;
    }

    namespace
    {
        void notaPad (bateria::Mostra& m, int nota, double t0, double t1, float guany)
        {
            const double fr = 440.0 * std::pow (2.0, (nota - 69) / 12.0), pas = 2.0 * 3.14159265358979 * fr / m.fs;
            const auto i0 = (long long) std::llround (t0 * m.fs), n = (long long) std::llround ((t1 - t0 + 0.15) * m.fs);
            double fase = 0.0;
            for (long long j = 0; j < n; ++j)
            {
                const long long i = i0 + j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                const double t = (double) j / m.fs, d = t1 - t0;
                double env = std::min (1.0, t / 0.04) * (t > d ? std::max (0.0, 1.0 - (t - d) / 0.15) : 1.0) * (0.75 + 0.25 * std::exp (-t * 3.0));
                const double s = std::sin (fase) + 0.25 * std::sin (2.0 * fase) + 0.1 * std::sin (3.0 * fase);
                const float v = (float) (guany * env * s);
                m.L[(size_t) i] += v;
                m.R[(size_t) i] += v;
                fase += pas;
            }
        }
    }

    int grauDeCompas (int n, int k)
    {
        // 1.60: la progressió s'encabeix en frases de 4 compassos (fins a 4 acords) o de 8 (fins a 8); si en té més, un per compàs
        if (n <= 0) return 0;
        if (n > 8) return k % n;
        const int cicle = n <= 4 ? 4 : 8;
        return std::min (n - 1, (k % cicle) * n / cicle);
    }

    int notaDeKit (int gm, const std::vector<int>& disp)
    {
        if (disp.empty() || std::find (disp.begin(), disp.end(), gm) != disp.end()) return gm;
        // les variants General MIDI, cap a les que solen tenir els kits
        std::vector<int> cand;
        switch (gm)
        {
            case 35: case 36: cand = { 36, 35 }; break;
            case 38: case 40: cand = { 38, 40, 37, 39 }; break;
            case 37: cand = { 37, 38 }; break;
            case 39: cand = { 39, 38 }; break;
            case 42: case 44: cand = { 42, 44, 46 }; break;
            case 46: cand = { 46, 42 }; break;
            case 41: case 43: cand = { 43, 41, 45, 47 }; break;
            case 45: case 47: cand = { 45, 47, 48, 43 }; break;
            case 48: case 50: cand = { 50, 48, 47 }; break;
            case 49: case 52: case 55: case 57: cand = { 49, 57, 52, 55, 51 }; break;
            case 51: case 53: case 59: cand = { 51, 59, 53, 42 }; break;
            default: cand = { 56, 54, 39, 37 }; break;   // percussió: cencerro, pandereta, palmes...
        }
        for (int c : cand) if (std::find (disp.begin(), disp.end(), c) != disp.end()) return c;
        return -1;
    }

    void sonaAmbInstrument (bateria::Mostra& m, mibase::Instrument& ins, const std::vector<musics::NotaSona>& notes, double segTick, float guany)
    {
        struct Ev { long long mostra; bool on; int nota, vel; };
        std::vector<Ev> ev;
        long long ultima = 0;
        for (auto& x : notes)
        {
            const long long a = (long long) std::llround (x.tick * segTick * m.fs);
            const long long b = std::max (a + 1, (long long) std::llround ((x.tick + std::max (1, x.durada)) * segTick * m.fs));
            ev.push_back ({ a, true, x.nota, x.vel });
            ev.push_back ({ b, false, x.nota, 0 });
            ultima = std::max (ultima, b);
        }
        std::stable_sort (ev.begin(), ev.end(), [] (const Ev& p, const Ev& q) { return p.mostra != q.mostra ? p.mostra < q.mostra : (! p.on && q.on); });
        const int bloc = 256;
        // 1.91: els instruments que miren endavant (el Vocal Melody, 80 ms) surten «lat» mostres tard: es compensa
        const long long lat = std::max (0, ins.latencia());
        const long long total = std::min ((long long) m.L.size() + lat, ultima + lat + (long long) (2.0 * m.fs));
        std::vector<float> L ((size_t) bloc), R ((size_t) bloc);
        std::vector<EventInstrument> eb;
        size_t k = 0;
        for (long long ini = 0; ini < total; ini += bloc)
        {
            const int n = (int) std::min<long long> (bloc, total - ini);
            eb.clear();
            while (k < ev.size() && ev[k].mostra < ini + n)
            {
                EventInstrument e;
                e.offset = (int) std::max<long long> (0, ev[k].mostra - ini);
                e.estat = (uint8_t) (ev[k].on ? 0x90 : 0x80);
                e.dada1 = (uint8_t) std::clamp (ev[k].nota, 0, 127);
                e.dada2 = (uint8_t) (ev[k].on ? std::clamp (ev[k].vel, 1, 127) : 0);
                eb.push_back (e);
                ++k;
            }
            ins.processa (eb.data(), (int) eb.size(), L.data(), R.data(), n);
            for (int j = 0; j < n; ++j)
            {
                const long long o = ini + j - lat;
                if (o < 0 || o >= (long long) m.L.size()) continue;
                m.L[(size_t) o] += guany * L[(size_t) j];
                m.R[(size_t) o] += guany * R[(size_t) j];
            }
        }
    }

    namespace
    {
        // 1.79: el que toca cada instrument d'una proposta (per escoltar-la i per passar-la a pistes)
        struct Muntatge
        {
            int part = -1;
            std::vector<bool> padCompas;   // 1.80: compassos on els acords són el pad (sense músic, o la part ho demana)
            /** 1.96: l'arranjament de cada compàs: si toquen la bateria i el baix, el paró (setzena) i la pujada. */
            struct Masc { std::array<bool, 4> toca { true, true, true, true }; int paro = 0; bool pujada = false;   // 1.97: + veu i acords
                          bool entrada = false; };   // 1.123: la bateria calla aquí i entra al compàs següent: un break per entrar
            std::vector<Masc> masc;
            cancons::Fitxa f;
            std::vector<std::pair<int, bool>> acordPerCompas;   // arrel, menor
            std::vector<musics::NotaSona> notesB;
            bool hiHaBat = false, hiHaBaix = false, hiHaAcords = false;
            int n = 0;
        };

        int paperDeNota (const musics::NotaSona& x)
        {
            if (x.grup >= 0) return x.grup;   // 1.78 (1.81: també els extres)
            return x.rol == musics::Rol::Baix ? 1 : (x.rol == musics::Rol::Ritme || x.rol == musics::Rol::Melodia) ? 2 : 0;
        }

        // 1.96: el compàs de pujada: bombo a l'1 i al 3 i la caixa a corxeres (setzenes a l'últim temps) cada cop més forta
        constexpr int velPujada (int st) { return st < 12 ? 55 + 5 * st : 105 + 5 * (st - 12); }
        lector::Graella compasPujada()
        {
            lector::Graella g {};
            g[lector::Bombo][0] = g[lector::Bombo][8] = 100;
            for (int st = 0; st < 16; ++st) if (st >= 12 || st % 2 == 0) g[lector::Caixa][(size_t) st] = (uint8_t) velPujada (st);
            return g;
        }

        // 1.123: el break d'entrada: la bateria, que callava, entra a la part següent amb un redoble als dos últims temps
        // (caixa a corxeres i toms a setzenes, cada cop més forts)
        lector::Graella compasEntrada()
        {
            lector::Graella g {};
            g[lector::Caixa][8] = 72; g[lector::Caixa][10] = 84; g[lector::Caixa][12] = 96;
            g[lector::Toms][13] = 100; g[lector::Tom2][14] = 106; g[lector::Tom3][15] = 114;   // 1.124: tom 1, 2 i el de terra
            return g;
        }

        bool esBateria (const musics::NotaSona& x)
        {
            return x.rol == musics::Rol::Bateria || x.rol == musics::Rol::Peca || x.rol == musics::Rol::Redobles;
        }

        /** 1.97: els músics que fan l'acompanyament (els acords): Acords, Acords 2 i els instruments de més que no són ni
            pad ni veu. Segueixen la columna «acords» de l'arranjament. */
        bool esAcompanyament (const Proposta& r, int pp)
        {
            if (pp == PaperAcords || pp == PaperAcords2) return true;
            return pp >= numPapers && pp < numMusics (r) && r.extres[(size_t) (pp - numPapers)].rol == 0;
        }

        /** 1.97: les notes d'entrada de la veu quan s'avança a una part: de «ini» fins a la primera nota de la part, a
            corxeres, pujant per l'escala fins a la primera nota (com «i ara...» abans de la tornada). */
        std::vector<musics::NotaSona> notesDEntrada (const Proposta& r, const musics::NotaSona& primera, int64_t ini, int64_t fi)
        {
            std::vector<musics::NotaSona> res;
            const int pas = musics::ticksCompas / 8;   // corxeres
            const int quantes = (int) std::clamp<int64_t> ((fi - ini) / pas, 1, 4);
            auto aEscala = [&] (int n)
            {
                static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, men[7] = { 0, 2, 3, 5, 7, 8, 10 };
                const int g = ((n - r.to) % 12 + 12) % 12;
                for (int i = 0; i < 7; ++i) if ((r.menor ? men : maj)[i] == g) return true;
                return false;
            };
            // les notes: graus de l'escala per sota de la primera, que hi pugen
            std::vector<int> notes;
            int n = primera.nota;
            for (int k = 0; k < quantes; ++k) { do --n; while (! aEscala (n) && n > primera.nota - 12); notes.insert (notes.begin(), n); }
            for (int k = 0; k < quantes; ++k)
            {
                musics::NotaSona x = primera;
                x.tick = ini + (int64_t) k * pas;
                if (x.tick >= fi) break;
                x.nota = notes[(size_t) k];
                x.vel = std::max (60, primera.vel - 12);
                x.durada = (int) std::max<int64_t> (20, std::min<int64_t> (pas, fi - x.tick) - 6);
                res.push_back (x);
            }
            return res;
        }

        /** 1.96: l'arranjament aplicat a unes notes («paper» -1: cada nota és del seu músic, com les de la banda). La
            bateria i el baix callen als compassos on no toquen; al paró, la banda calla (i les notes llargues es tallen),
            però la veu no; al compàs de pujada, la bateria toca la pujada. Es pot fer dues vegades: el resultat és igual. */
        void aplicaArranjament (std::vector<musics::NotaSona>& nn, const Proposta& r, const Muntatge& mu, int paper)
        {
            if (mu.masc.empty() || nn.empty()) return;
            const int64_t tc = musics::ticksCompas;
            const int nm = (int) mu.masc.size();
            auto esVeu = [&] (int pp) { return pp >= numPapers && pp < numMusics (r) && r.extres[(size_t) (pp - numPapers)].rol == 2; };
            bool hiHaBat = false;
            std::vector<musics::NotaSona> out;
            out.reserve (nn.size());
            for (auto x : nn)
            {
                const int pp = paper >= 0 ? paper : (esBateria (x) ? (int) PaperBateria : paperDeNota (x));
                if (pp == PaperBateria) hiHaBat = true;
                if (esVeu (pp)) { out.push_back (x); continue; }
                const int k = (int) (x.tick / tc);
                if (k >= 0 && k < nm)
                {
                    const auto& m = mu.masc[(size_t) k];
                    if (pp == PaperBateria && (! m.toca[0] || m.pujada)) continue;
                    if (pp == PaperBaix && ! m.toca[1]) continue;
                    if (! m.toca[3] && esAcompanyament (r, pp)) continue;   // 1.97: els acords entren més tard o surten abans
                    if (m.paro > 0 && x.tick >= k * tc + m.paro * tc / 16) continue;
                }
                for (int kk : { k, k + 1 })   // una nota que s'allarga fins dins del paró
                    if (kk >= 0 && kk < nm && mu.masc[(size_t) kk].paro > 0)
                    {
                        const int64_t tall = kk * tc + mu.masc[(size_t) kk].paro * tc / 16;
                        if (x.tick < tall && x.tick + x.durada > tall) x.durada = (int) std::max<int64_t> (1, tall - x.tick);
                    }
                out.push_back (x);
            }
            if (paper == PaperBateria || (paper < 0 && hiHaBat))
                for (int k = 0; k < nm; ++k)
                {
                    if (! mu.masc[(size_t) k].pujada && ! mu.masc[(size_t) k].entrada) continue;
                    const auto g = mu.masc[(size_t) k].pujada ? compasPujada() : compasEntrada();
                    for (int c = 0; c < lector::numCarrils; ++c)
                        for (int st = 0; st < 16; ++st)
                            if (const int v = g[(size_t) c][(size_t) st]; v > 0)
                                out.push_back ({ (int64_t) k * tc + st * (tc / 16), lector::notaGM[c], v, 30, musics::Rol::Bateria, PaperBateria });
                }
            std::stable_sort (out.begin(), out.end(), [] (const musics::NotaSona& a, const musics::NotaSona& b) { return a.tick < b.tick; });
            nn = std::move (out);
        }

        Muntatge munta (const Proposta& r, int part)
        {
            Muntatge mu;
            mu.part = part;
            const int p0 = part < 0 ? 0 : part, p1 = part < 0 ? (int) r.parts.size() : std::min (part + 1, (int) r.parts.size());
            auto& f = mu.f;
            auto& acordPerCompas = mu.acordPerCompas;
            // 1.75–1.76: els instruments que toquen els músics d'una banda (cadascun pot venir d'una banda diferent)
            mu.notesB = notesDeBanda (r, part);
            const auto& notesB = mu.notesB;
            bool& hiHaBat = mu.hiHaBat; bool& hiHaBaix = mu.hiHaBaix; bool& hiHaAcords = mu.hiHaAcords;
            for (auto& x : notesB)
            {
                hiHaBat = hiHaBat || x.rol == musics::Rol::Bateria || x.rol == musics::Rol::Peca || x.rol == musics::Rol::Redobles;
                hiHaBaix = hiHaBaix || x.rol == musics::Rol::Baix;
                hiHaAcords = hiHaAcords || x.grup == PaperAcords || (x.grup < 0 && (x.rol == musics::Rol::Ritme || x.rol == musics::Rol::Melodia));   // 1.78: els acords 2 no compten
            }
            // una «fitxa» de mentida amb els compassos de la proposta, per fer sonar bateria i baix com l'Escolta
            f.bpm = r.bpm;
            int compasGlobal = 0;
            for (int i = p0; i < p1; ++i)
            {
                const auto& pt = r.parts[(size_t) i];
                // 1.81: la intensitat d'un instrument («la bateria suau») mana sobre la de la part
                auto ambIntensitat = [&] (int paper) -> const Proposta&
                {
                    static thread_local Proposta copia;
                    if (pt.intensitatPaper[(size_t) paper] < 0) return r;
                    copia = r;
                    copia.parts[(size_t) i].intensitat = pt.intensitatPaper[(size_t) paper];
                    return copia;
                };
                const auto bat = bateriaDePart (ambIntensitat (PaperBateria), (size_t) i);   // 1.60: el groove de la cançó, variat per la intensitat
                std::vector<lector::Graella> bombos;
                if (hiHaBat && ! hiHaBaix)
                {
                    // 1.76: el baix de la biblioteca segueix el bombo de la bateria de la banda
                    bombos.assign ((size_t) std::max (1, pt.compassos), lector::Graella {});
                    for (auto& x : notesB)
                    {
                        if (x.nota != 35 && x.nota != 36) continue;
                        if (x.rol != musics::Rol::Bateria && x.rol != musics::Rol::Peca) continue;
                        const int k = (int) (x.tick / musics::ticksCompas) - compasGlobal;
                        if (k < 0 || k >= (int) bombos.size()) continue;
                        const int st = std::clamp ((int) std::lround ((double) (x.tick % musics::ticksCompas) * 16.0 / musics::ticksCompas), 0, 15);
                        bombos[(size_t) k][lector::Bombo][(size_t) st] = 100;
                    }
                }
                auto bx = bombos.empty() ? baixDePart (ambIntensitat (PaperBaix), (size_t) i) : baixDePart (ambIntensitat (PaperBaix), (size_t) i, &bombos);
                if (baixApres (r) && ! r.baixosApresos.empty()) bx = baixApresDePart (ambIntensitat (PaperBaix), (size_t) i);   // 1.86
                for (int k = 0; k < pt.compassos; ++k)
                {
                    int arrel = r.to;
                    bool men = r.menor;
                    if (! pt.graus.empty()) arrelDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, arrel, men);
                    acordPerCompas.push_back ({ arrel, men });
                    // 1.96: l'arranjament d'aquest compàs
                    Muntatge::Masc ms;
                    ms.toca = { tocaAlCompas (pt, 0, k), tocaAlCompas (pt, 1, k), tocaAlCompas (pt, 2, k), tocaAlCompas (pt, 3, k) };
                    if (k == pt.compassos - 1)
                    {
                        ms.paro = pt.arr.paro; ms.pujada = pt.arr.pujada && ms.toca[0];
                        // 1.123: si la bateria no toca aquí i entra a la part següent, un break per entrar
                        if (i + 1 < (int) r.parts.size() && ! calla (r, PaperBateria) && (pt.calla[PaperBateria] || ! ms.toca[0]))
                        {
                            const auto& seg = r.parts[(size_t) i + 1];
                            ms.entrada = ! seg.calla[PaperBateria] && tocaAlCompas (seg, 0, 0) && ms.paro == 0;
                        }
                    }
                    mu.masc.push_back (ms);
                    f.bateria.push_back (k < (int) bat.size() && ! pt.calla[PaperBateria] && ms.toca[0] ? bat[(size_t) k] : lector::Graella {});   // 1.80
                    if (ms.pujada && ! pt.calla[PaperBateria]) f.bateria.back() = compasPujada();
                    if (ms.paro > 0) for (auto& c : f.bateria.back()) for (int st = ms.paro; st < 16; ++st) c[(size_t) st] = 0;
                    if (! pt.filtreBateria.empty())   // 1.82: només algunes peces («només el bombo»)
                        for (int c = 0; c < lector::numCarrils; ++c)
                        {
                            const bool queda = (c == lector::Bombo && pt.filtreBateria.find ("bombo") != std::string::npos)
                                            || (c == lector::Caixa && pt.filtreBateria.find ("caixa") != std::string::npos);
                            if (! queda) f.bateria.back()[(size_t) c] = {};
                        }
                    lector::CompasBaix cb;
                    if (k < (int) bx.size() && ! pt.calla[PaperBaix] && ms.toca[1])
                    {
                        const int base = 28 + ((arrel - 4) % 12 + 12) % 12;   // l'arrel entre E1 i D#2
                        for (int s = 0; s < 16; ++s)
                            if (bx[(size_t) k].first[(size_t) s] != -128)
                            {
                                cb.nota[(size_t) s] = (int8_t) std::clamp (base + bx[(size_t) k].first[(size_t) s], 24, 60);
                                cb.atac[(size_t) s] = bx[(size_t) k].second[(size_t) s];
                            }
                    }
                    if (ms.paro > 0) for (int st = ms.paro; st < 16; ++st) { cb.nota[(size_t) st] = -1; cb.atac[(size_t) st] = 0; }
                    f.baix.push_back (cb);
                }
                // 1.80: el pad d'aquesta part (si els acords no són de cap músic aquí, o la part el demana)
                {
                    bool acordsBanda = false;
                    const int64_t a = (int64_t) compasGlobal * musics::ticksCompas, b = a + (int64_t) std::max (1, pt.compassos) * musics::ticksCompas;
                    for (auto& x : notesB) if (x.grup == PaperAcords && x.tick >= a && x.tick < b) { acordsBanda = true; break; }
                    const bool pad = ! calla (r, PaperAcords) && ! pt.calla[PaperAcords] && (pt.pads || ! acordsBanda);
                    for (int k = 0; k < std::max (1, pt.compassos); ++k) mu.padCompas.push_back (pad);
                }
                compasGlobal += std::max (1, pt.compassos);
            }
            const int n = mu.n = (int) acordPerCompas.size();
            const double compas = 240.0 / r.bpm;
            for (int k = 0; k <= n; ++k) f.compassos.push_back (k * compas);
            // 1.94: tot al seu lloc: el baix i les notes dels músics de la banda, revisats amb l'acord de cada compàs
            revisaHarmoniaBaix (f.baix, acordPerCompas, r.to, r.menor);
            {
                std::map<int, std::vector<musics::NotaSona>> perPaper;
                std::vector<musics::NotaSona> resta;
                for (auto& x : mu.notesB)
                {
                    const bool bat = x.rol == musics::Rol::Bateria || x.rol == musics::Rol::Peca || x.rol == musics::Rol::Redobles;
                    if (bat) resta.push_back (x); else perPaper[paperDeNota (x)].push_back (x);
                }
                for (auto& [paper, nn] : perPaper)
                {
                    ToleranciaHarmonia tol;
                    if (paper == PaperBaix) tol.pas = musics::ticksCompas / 16;
                    revisaHarmonia (nn, acordPerCompas, r.to, r.menor, tol);
                    resta.insert (resta.end(), nn.begin(), nn.end());
                }
                std::stable_sort (resta.begin(), resta.end(), [] (const musics::NotaSona& a, const musics::NotaSona& b) { return a.tick < b.tick; });
                mu.notesB = std::move (resta);
            }
            aplicaArranjament (mu.notesB, r, mu, -1);   // 1.96
            return mu;
        }

        // Les notes d'un instrument: les de la banda o, si no en toca cap, les de la biblioteca (Acords 2: només de banda)
        std::vector<musics::NotaSona> notesDeSenseRevisar (const Proposta& r, const Muntatge& mu, int p)
        {
            std::vector<musics::NotaSona> nn;
            if (calla (r, p)) return nn;   // 1.79: no toca
            if (esGuitarraMibase (r, p))   // 1.92: la guitarra amb els patrons de Mibase (un sol patró, la variació de cada part)
            {
                int k0 = 0;
                const int p0 = mu.part < 0 ? 0 : mu.part, p1 = mu.part < 0 ? (int) r.parts.size() : std::min (mu.part + 1, (int) r.parts.size());
                for (int ip = p0; ip < p1; ++ip)
                {
                    const auto& pt = r.parts[(size_t) ip];
                    const int c = std::max (1, pt.compassos);
                    // el músic d'acords no toca on, a les teves cançons d'aquest estil, l'acompanyament calla
                    const bool toca = tocaALaPart (r, p, pt) && ! (p == PaperAcords && acompCallaA (r, pt.nom));
                    if (toca)
                    {
                        std::vector<std::pair<int, bool>> ac;
                        for (int k = k0; k < k0 + c && k < mu.n; ++k) ac.push_back (mu.acordPerCompas[(size_t) k]);
                        auto g = guitarraDePart (r, p, (size_t) ip, (int64_t) k0 * musics::ticksCompas, ac);
                        nn.insert (nn.end(), g.begin(), g.end());
                    }
                    k0 += c;
                }
                return nn;
            }
            if (p >= numPapers)   // 1.81: un músic de més
            {
                const auto& ex = r.extres[(size_t) (p - numPapers)];
                if (ex.rol == 2)   // 1.91: la veu canta la melodia a les parts on toca
                {
                    if (ex.font == "x") return nn;
                    int k0 = 0;
                    const int p0 = mu.part < 0 ? 0 : mu.part, p1 = mu.part < 0 ? (int) r.parts.size() : std::min (mu.part + 1, (int) r.parts.size());
                    for (int ip = p0; ip < p1; ++ip)
                    {
                        const auto& pt = r.parts[(size_t) ip];
                        const int c = std::max (1, pt.compassos);
                        if (tocaALaPart (r, p, pt))
                        {
                            std::vector<std::pair<int, bool>> ac;
                            for (int k = k0; k < k0 + c && k < mu.n; ++k) ac.push_back (mu.acordPerCompas[(size_t) k]);
                            auto m = melodiaDePart (r, (size_t) ip, (int64_t) k0 * musics::ticksCompas, ac, p);
                            // 1.97: la veu entra més tard o calla abans d'acabar la part (com a les teves cançons)
                            m.erase (std::remove_if (m.begin(), m.end(), [&] (const musics::NotaSona& x)
                                     { return ! tocaAlCompas (pt, 2, (int) ((x.tick - (int64_t) k0 * musics::ticksCompas) / musics::ticksCompas)); }), m.end());
                            // 1.97: la veu s'avança: unes notes d'entrada al final del compàs d'abans, que porten a la primera
                            if (pt.arr.anticipa > 0 && ip > p0 && ! m.empty() && m.front().tick < (int64_t) k0 * musics::ticksCompas + musics::ticksTemps)
                            {
                                const int64_t ini = (int64_t) (k0 - 1) * musics::ticksCompas + pt.arr.anticipa * (musics::ticksCompas / 16);
                                const int64_t fiEntrada = m.front().tick;
                                // el que la veu cantava allà a la part d'abans, fora (i el que s'hi allarga, escurçat)
                                nn.erase (std::remove_if (nn.begin(), nn.end(), [&] (const musics::NotaSona& x) { return x.tick >= ini; }), nn.end());
                                for (auto& x : nn) if (x.tick + x.durada > ini - 4) x.durada = (int) std::max<int64_t> (10, ini - 4 - x.tick);
                                auto entrada = notesDEntrada (r, m.front(), ini, fiEntrada);
                                nn.insert (nn.end(), entrada.begin(), entrada.end());
                            }
                            nn.insert (nn.end(), m.begin(), m.end());
                        }
                        k0 += c;
                    }
                    return nn;
                }
                if (ex.rol == 1)
                {
                    // el pad: l'acord de cada compàs, llarg, a les parts on toca (una octava avall si és greu)
                    int k0 = 0;
                    const int p0 = mu.part < 0 ? 0 : mu.part, p1 = mu.part < 0 ? (int) r.parts.size() : std::min (mu.part + 1, (int) r.parts.size());
                    for (int ip = p0; ip < p1; ++ip)
                    {
                        const auto& pt = r.parts[(size_t) ip];
                        const int c = std::max (1, pt.compassos);
                        if (tocaALaPart (r, p, pt))
                            for (int k = k0; k < k0 + c && k < mu.n; ++k)
                            {
                                const auto [arrel, men] = mu.acordPerCompas[(size_t) k];
                                const int base = (ex.greu ? 40 : 52) + ((arrel - 4) % 12 + 12) % 12;
                                for (int iv : { 0, men ? 3 : 4, 7 })
                                    nn.push_back ({ (int64_t) k * musics::ticksCompas, base + iv, 70, musics::ticksCompas - 10, musics::Rol::Ritme, p });
                            }
                        k0 += c;
                    }
                    return nn;
                }
                for (auto& x : mu.notesB) if (paperDeNota (x) == p) nn.push_back (x);
                return nn;
            }
            bool deBanda = false;
            for (auto& x : mu.notesB) if (paperDeNota (x) == p) { nn.push_back (x); deBanda = true; }
            if (p == PaperAcords2 && ! deBanda) return nn;   // ningú no toca els acords 2
            if (deBanda) {}
            else if (p == 0)
            {
                for (int k = 0; k < mu.n; ++k)
                    for (int c = 0; c < lector::numCarrils; ++c)
                        for (int st = 0; st < 16; ++st)
                            if (const int v = mu.f.bateria[(size_t) k][(size_t) c][(size_t) st]; v > 0)
                                nn.push_back ({ (int64_t) k * musics::ticksCompas + st * (musics::ticksCompas / 16), lector::notaGM[c], std::clamp (v, 1, 127), 30, musics::Rol::Bateria });
            }
            else if (p == 1)
            {
                // el baix per setzenes: cada atac s'allarga mentre la nota no canvia ni es torna a tocar
                const int total = mu.n * 16;
                auto nota = [&] (int g) { return (int) mu.f.baix[(size_t) (g / 16)].nota[(size_t) (g % 16)]; };
                auto atac = [&] (int g) { return mu.f.baix[(size_t) (g / 16)].atac[(size_t) (g % 16)] != 0; };
                for (int g = 0; g < total; ++g)
                {
                    if (nota (g) < 0 || ! atac (g)) continue;
                    int fi = g + 1;
                    while (fi < total && ! atac (fi) && nota (fi) == nota (g)) ++fi;
                    nn.push_back ({ (int64_t) g * (musics::ticksCompas / 16), nota (g), 95, (fi - g) * (musics::ticksCompas / 16) - 4, musics::Rol::Baix });
                }
            }
            if (p == PaperAcords)   // 1.80: els compassos amb pad (tota la cançó si cap músic hi fa acords)
                for (int k = 0; k < mu.n; ++k)
                {
                    if (k >= (int) mu.padCompas.size() || ! mu.padCompas[(size_t) k]) continue;
                    const auto [arrel, men] = mu.acordPerCompas[(size_t) k];
                    const int base = 52 + ((arrel - 4) % 12 + 12) % 12;
                    for (int iv : { 0, men ? 3 : 4, 7 })
                        nn.push_back ({ (int64_t) k * musics::ticksCompas, base + iv, 72, musics::ticksCompas - 10, musics::Rol::Ritme });
                }
            return nn;
        }

        // 1.94: i revisades amb l'acord de cada compàs (cap nota que no hi encaixi). La bateria no es toca.
        std::vector<musics::NotaSona> notesDe (const Proposta& r, const Muntatge& mu, int p)
        {
            auto nn = notesDeSenseRevisar (r, mu, p);
            aplicaArranjament (nn, r, mu, p);   // 1.96: qui entra o surt, parons i pujades
            if (p == PaperBateria || nn.empty()) return nn;
            ToleranciaHarmonia tol;
            if (p == PaperBaix) tol.pas = musics::ticksCompas / 16;                                          // el baix: poca cosa
            else if (p >= numPapers && r.extres[(size_t) (p - numPapers)].rol == 2) tol.pas = musics::ticksTemps;   // la veu: notes de pas d'un temps
            revisaHarmonia (nn, mu.acordPerCompas, r.to, r.menor, tol);
            return nn;
        }
    }

    std::vector<std::vector<musics::NotaSona>> notesPerPaper (const Proposta& r, int part)
    {
        std::vector<std::vector<musics::NotaSona>> res ((size_t) numMusics (r));
        if (r.parts.empty()) return res;
        const auto mu = munta (r, part);
        for (int p = 0; p < numMusics (r); ++p)
        {
            res[(size_t) p] = notesDe (r, mu, p);
            for (auto& x : res[(size_t) p]) x.grup = p;
        }
        return res;
    }

    namespace
    {
        /** 1.91.2: el que cal per fer sonar la proposta: el so ràpid ja barrejat (la bateria i el baix de la biblioteca, els
            acords suaus, els sons de prova) i, a part, les notes de cada instrument de debò (que és el que triga). */
        struct Preparat
        {
            std::shared_ptr<bateria::Mostra> m;
            std::vector<std::pair<InstrumentPaper, std::vector<musics::NotaSona>>> ambInstrument;
            double segTick = 0.0;
        };
        Preparat preparaSo (const Proposta& r, int part, double fs, const CreaInstrument& crea)
        {
        if (r.parts.empty() || fs <= 0.0 || r.bpm <= 0.0) return {};
        const int p0 = part < 0 ? 0 : part, p1 = part < 0 ? (int) r.parts.size() : std::min (part + 1, (int) r.parts.size());
        if (p0 >= p1) return {};
        auto mu = munta (r, part);
        const auto& notesB = mu.notesB;
        const bool hiHaBat = mu.hiHaBat, hiHaBaix = mu.hiHaBaix;
        auto& f = mu.f;
        const auto& acordPerCompas = mu.acordPerCompas;
        const int n = mu.n;
        const double compas = 240.0 / r.bpm;

        // 1.77: els instruments amb un so triat sonen amb el seu instrument (les notes, de la banda o de la biblioteca)
        auto paperDe = [] (const musics::NotaSona& x) { return paperDeNota (x); };
        std::vector<char> fet ((size_t) numMusics (r), 0);
        std::vector<std::pair<InstrumentPaper, std::vector<musics::NotaSona>>> ambInstrument;
        if (crea)
            for (int p = 0; p < numMusics (r); ++p)
            {
                if (soDe (r, p).buit()) continue;
                auto ip = crea (p);
                if (ip.instrument == nullptr) continue;
                if (calla (r, p)) continue;   // 1.79: no toca
                std::vector<musics::NotaSona> nn = notesDe (r, mu, p);
                if ((p == PaperAcords2 || p >= numPapers) && nn.empty()) continue;
                if (p == 0)   // les notes que el kit no té, a la més semblant
                {
                    for (auto& x : nn) x.nota = notaDeKit (x.nota, ip.notesKit);
                    nn.erase (std::remove_if (nn.begin(), nn.end(), [] (const musics::NotaSona& x) { return x.nota < 0; }), nn.end());
                }
                fet[(size_t) p] = 1;
                ambInstrument.push_back ({ std::move (ip), std::move (nn) });
            }
        const bool batBib = ! hiHaBat && ! fet[0] && ! calla (r, PaperBateria), baixBib = ! hiHaBaix && ! fet[1] && ! calla (r, PaperBaix);
        std::shared_ptr<bateria::Mostra> m;
        if (batBib || baixBib) m = cancons::sonaPart (f, 0, n, fs, batBib, baixBib, false);   // 1.94: ja és a lloc (no es torna a quadrar)
        if (m == nullptr)
        {
            m = std::make_shared<bateria::Mostra>();
            m->fs = fs;
            m->L.assign ((size_t) std::ceil ((n * compas + 2.0) * fs), 0.0f);
            m->R = m->L;
        }
        // els acords: un so suau, a la zona del mig (si no els toca cap músic)
        if (! fet[2] && ! calla (r, PaperAcords))
            for (int k = 0; k < n; ++k)
            {
                if (k >= (int) mu.padCompas.size() || ! mu.padCompas[(size_t) k]) continue;   // 1.80
                const auto [arrel, men] = acordPerCompas[(size_t) k];
                const int base = 52 + ((arrel - 4) % 12 + 12) % 12;   // arrel entre E3 i D#4
                const double fiPad = k < (int) mu.masc.size() && mu.masc[(size_t) k].paro > 0 ? (k + mu.masc[(size_t) k].paro / 16.0) * compas : (k + 1) * compas - 0.02;   // 1.96
                for (int iv : { 0, men ? 3 : 4, 7 }) notaPad (*m, base + iv, k * compas, fiPad, 0.07f);
            }
        const double segTick = 60.0 / (r.bpm * musics::ticksTemps);
        std::vector<musics::NotaSona> deProva;
        for (auto& x : notesB) if (x.grup < (int) fet.size() && ! fet[(size_t) paperDe (x)]) deProva.push_back (x);
        // 1.81: els pads de més amb el so de prova: el so suau dels acords
        for (int p = numPapers; p < numMusics (r); ++p)
            if (! fet[(size_t) p] && r.extres[(size_t) (p - numPapers)].rol == 1)
                for (auto& x : notesDe (r, mu, p)) notaPad (*m, x.nota, x.tick * segTick, (x.tick + x.durada) * segTick, 0.06f);
        // 1.91: la veu amb el so de prova: un so suau a la melodia
        for (int p = numPapers; p < numMusics (r); ++p)
            if (! fet[(size_t) p] && r.extres[(size_t) (p - numPapers)].rol == 2)
                for (auto& x : notesDe (r, mu, p)) notaPad (*m, x.nota, x.tick * segTick, (x.tick + x.durada) * segTick, 0.12f);
        detall::sonaNotes (*m, deProva, segTick);
        Preparat pr;
        pr.m = m;
        pr.ambInstrument = std::move (ambInstrument);
        pr.segTick = segTick;
        return pr;
        }

        float limita (float x) { const float a = std::abs (x); return a <= 0.8f ? x : std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x); }
    }

    std::shared_ptr<bateria::Mostra> sonaProposta (const Proposta& r, int part, double fs, const CreaInstrument& crea)
    {
        auto pr = preparaSo (r, part, fs, crea);
        if (pr.m == nullptr) return nullptr;
        auto m = pr.m;
        for (auto& [ip, nn] : pr.ambInstrument)   // 1.77
        {
            const bool esBat = ! nn.empty() && (nn.front().rol == musics::Rol::Bateria || nn.front().rol == musics::Rol::Peca || nn.front().rol == musics::Rol::Redobles);
            sonaAmbInstrument (*m, *ip.instrument, nn, pr.segTick, esBat ? 0.9f : 0.75f);
        }
        float pic = 0.0f;
        for (size_t i = 0; i < m->L.size(); ++i) pic = std::max ({ pic, std::abs (m->L[i]), std::abs (m->R[i]) });
        if (pic > 0.95f) for (size_t i = 0; i < m->L.size(); ++i) { m->L[i] *= 0.95f / pic; m->R[i] *= 0.95f / pic; }
        return m;
    }

    void sonaPropostaViva (const Proposta& r, int part, double fs, const CreaInstrument& crea,
                           const std::function<void (std::shared_ptr<bateria::Mostra>)>& llest, const std::atomic<bool>* cancela,
                           int fils, double segonsAbans)
    {
        auto pr = preparaSo (r, part, fs, crea);
        if (pr.m == nullptr) { llest (nullptr); return; }
        auto m = pr.m;
        const size_t total = m->L.size();
        m->preparat = std::make_shared<std::atomic<size_t>> (0);
        auto cancel = [&] { return cancela != nullptr && cancela->load (std::memory_order_relaxed); };

        // cada instrument, el seu so a part (els esdeveniments ordenats); es fa a trossos, i un tros alhora per instrument
        struct Ev { long long mostra; bool on; int nota, vel; };
        struct Pista
        {
            std::shared_ptr<mibase::Instrument> ins;
            std::vector<Ev> ev;
            size_t k = 0;
            long long lat = 0, pos = 0;            // pos: fins on ha tocat l'instrument (en el seu temps)
            float guany = 0.75f;
            std::vector<float> L, R;
            std::atomic<size_t> fet { 0 };         // mostres de la sortida acabades
            bool ocupada = false, acabada = false;
        };
        std::vector<std::unique_ptr<Pista>> pistes;
        for (auto& [ip, nn] : pr.ambInstrument)
        {
            auto t = std::make_unique<Pista>();
            t->ins = ip.instrument;
            const bool esBat = ! nn.empty() && (nn.front().rol == musics::Rol::Bateria || nn.front().rol == musics::Rol::Peca || nn.front().rol == musics::Rol::Redobles);
            t->guany = esBat ? 0.9f : 0.75f;
            t->lat = std::max (0, t->ins->latencia());
            for (auto& x : nn)
            {
                const long long a = (long long) std::llround (x.tick * pr.segTick * fs);
                const long long b = std::max (a + 1, (long long) std::llround ((x.tick + std::max (1, x.durada)) * pr.segTick * fs));
                t->ev.push_back ({ a, true, x.nota, x.vel });
                t->ev.push_back ({ b, false, x.nota, 0 });
            }
            std::stable_sort (t->ev.begin(), t->ev.end(), [] (const Ev& p, const Ev& q) { return p.mostra != q.mostra ? p.mostra < q.mostra : (! p.on && q.on); });
            t->L.assign (total, 0.0f);
            t->R.assign (total, 0.0f);
            pistes.push_back (std::move (t));
        }

        // un tros d'una pista: ~0,25 s de so (blocs de 256 mostres, com sonaAmbInstrument)
        const long long tros = (long long) (0.25 * fs);
        auto fesTros = [&] (Pista& t)
        {
            const int bloc = 256;
            std::vector<float> L ((size_t) bloc), R ((size_t) bloc);
            std::vector<EventInstrument> eb;
            const long long fi = std::min ((long long) total + t.lat, t.pos + tros);
            for (long long ini = t.pos; ini < fi; ini += bloc)
            {
                const int n = (int) std::min<long long> (bloc, fi - ini);
                eb.clear();
                while (t.k < t.ev.size() && t.ev[t.k].mostra < ini + n)
                {
                    EventInstrument e;
                    e.offset = (int) std::max<long long> (0, t.ev[t.k].mostra - ini);
                    e.estat = (uint8_t) (t.ev[t.k].on ? 0x90 : 0x80);
                    e.dada1 = (uint8_t) std::clamp (t.ev[t.k].nota, 0, 127);
                    e.dada2 = (uint8_t) (t.ev[t.k].on ? std::clamp (t.ev[t.k].vel, 1, 127) : 0);
                    eb.push_back (e);
                    ++t.k;
                }
                t.ins->processa (eb.data(), (int) eb.size(), L.data(), R.data(), n);
                for (int j = 0; j < n; ++j)
                {
                    const long long o = ini + j - t.lat;
                    if (o < 0 || o >= (long long) total) continue;
                    t.L[(size_t) o] = t.guany * L[(size_t) j];
                    t.R[(size_t) o] = t.guany * R[(size_t) j];
                }
            }
            t.pos = fi;
            const long long fet = std::clamp<long long> (fi - t.lat, 0, (long long) total);
            t.fet.store ((size_t) fet, std::memory_order_release);
            if (fi >= (long long) total + t.lat) t.acabada = true;
        };

        // els treballadors: cada un agafa la pista que va més endarrerida (així totes avancen juntes i pot sonar aviat)
        std::mutex mx;
        std::atomic<bool> plega { false };
        auto treballa = [&]
        {
            for (;;)
            {
                Pista* t = nullptr;
                {
                    const std::lock_guard<std::mutex> l (mx);
                    for (auto& x : pistes)
                        if (! x->ocupada && ! x->acabada && (t == nullptr || x->fet.load() < t->fet.load())) t = x.get();
                    if (t != nullptr) t->ocupada = true;
                }
                if (t == nullptr || plega.load() || cancel()) return;
                fesTros (*t);
                const std::lock_guard<std::mutex> l (mx);
                t->ocupada = false;
            }
        };
        if (fils <= 0) fils = (int) std::max (1u, std::thread::hardware_concurrency() > 1 ? std::thread::hardware_concurrency() - 1 : 1u);
        fils = std::clamp (fils, 1, std::max (1, (int) pistes.size()));
        std::vector<std::thread> th;
        if (! pistes.empty()) for (int i = 0; i < fils; ++i) th.emplace_back (treballa);

        // la barreja: el que ja tenen totes les pistes se suma al so ràpid i es publica (el reproductor no passa d'aquí)
        bool avisat = false;
        size_t fet = 0;
        const size_t abans = (size_t) std::max (0.0, segonsAbans * fs);
        while (fet < total)
        {
            if (cancel()) break;
            size_t llest2 = total;
            for (auto& t : pistes) llest2 = std::min (llest2, t->fet.load (std::memory_order_acquire));
            if (llest2 > fet)
            {
                for (size_t i = fet; i < llest2; ++i)
                {
                    float l = m->L[i], rr = m->R[i];
                    for (auto& t : pistes) { l += t->L[i]; rr += t->R[i]; }
                    m->L[i] = limita (l);
                    m->R[i] = limita (rr);
                }
                fet = llest2;
                m->preparat->store (fet, std::memory_order_release);
            }
            if (! avisat && (fet >= total || fet >= abans)) { avisat = true; llest (m); }
            if (fet < total) std::this_thread::sleep_for (std::chrono::milliseconds (4));
        }
        plega.store (true);
        for (auto& x : th) x.join();
        if (! avisat && ! cancel()) llest (m);
    }
}
