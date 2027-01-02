#include "mibase/BibliotecaCancons.h"

#include "mibase/AprenRitme.h"
#include "mibase/Harmonia.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <set>

namespace mibase::cancons
{
    namespace
    {
        void afegeixUtf8 (std::string& s, unsigned cp)
        {
            if (cp < 0x80) s += (char) cp;
            else if (cp < 0x800) { s += (char) (0xC0 | (cp >> 6)); s += (char) (0x80 | (cp & 0x3F)); }
            else if (cp < 0x10000) { s += (char) (0xE0 | (cp >> 12)); s += (char) (0x80 | ((cp >> 6) & 0x3F)); s += (char) (0x80 | (cp & 0x3F)); }
            else { s += (char) (0xF0 | (cp >> 18)); s += (char) (0x80 | ((cp >> 12) & 0x3F)); s += (char) (0x80 | ((cp >> 6) & 0x3F)); s += (char) (0x80 | (cp & 0x3F)); }
        }

        std::string retalla (std::string s)
        {
            while (! s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '\0')) s.pop_back();
            size_t i = 0;
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            return s.substr (i);
        }

        // El text d'un marc de text ID3 (el primer valor, si n'hi ha diversos separats per zeros).
        std::string textMarc (const unsigned char* d, size_t n)
        {
            if (n < 1) return {};
            const int codi = d[0];
            ++d; --n;
            std::string r;
            if (codi == 0)   // ISO-8859-1
            {
                for (size_t i = 0; i < n && d[i] != 0; ++i) afegeixUtf8 (r, d[i]);
            }
            else if (codi == 3)   // UTF-8
            {
                for (size_t i = 0; i < n && d[i] != 0; ++i) r += (char) d[i];
            }
            else   // UTF-16 (1: amb BOM; 2: big-endian)
            {
                bool be = codi == 2;
                size_t i = 0;
                if (codi == 1 && n >= 2)
                {
                    if (d[0] == 0xFE && d[1] == 0xFF) { be = true; i = 2; }
                    else if (d[0] == 0xFF && d[1] == 0xFE) { be = false; i = 2; }
                }
                for (; i + 1 < n; i += 2)
                {
                    unsigned u = be ? (unsigned) (d[i] << 8 | d[i + 1]) : (unsigned) (d[i + 1] << 8 | d[i]);
                    if (u == 0) break;
                    if (u >= 0xD800 && u < 0xDC00 && i + 3 < n)
                    {
                        const unsigned u2 = be ? (unsigned) (d[i + 2] << 8 | d[i + 3]) : (unsigned) (d[i + 3] << 8 | d[i + 2]);
                        u = 0x10000 + ((u - 0xD800) << 10) + (u2 - 0xDC00);
                        i += 2;
                    }
                    afegeixUtf8 (r, u);
                }
            }
            return retalla (r);
        }

        int primerNumero (const std::string& s)
        {
            int v = 0;
            bool hi = false;
            for (char c : s)
            {
                if (c >= '0' && c <= '9') { v = v * 10 + (c - '0'); hi = true; if (v > 100000) break; }
                else if (hi) break;
            }
            return v;
        }

        std::string minuscules (const std::string& s)
        {
            std::string r;
            for (size_t i = 0; i < s.size(); ++i)
            {
                const unsigned char c = (unsigned char) s[i];
                if (c >= 'A' && c <= 'Z') r += (char) (c + 32);
                else if (c == 0xC3 && i + 1 < s.size() && (unsigned char) s[i + 1] >= 0x80 && (unsigned char) s[i + 1] <= 0x9E
                         && (unsigned char) s[i + 1] != 0x97)
                {
                    r += (char) c;
                    r += (char) ((unsigned char) s[i + 1] + 0x20);
                    ++i;
                }
                else r += (char) c;
            }
            return r;
        }
    }

    // =============================================================================================================
    Metadades llegeixId3 (const unsigned char* d, size_t mida)
    {
        Metadades m;
        if (d == nullptr || mida < 10 || d[0] != 'I' || d[1] != 'D' || d[2] != '3') return m;
        const int versio = d[3];
        if (versio < 2 || versio > 4) return m;
        const int flags = d[5];
        size_t llarg = ((size_t) (d[6] & 0x7F) << 21) | ((size_t) (d[7] & 0x7F) << 14) | ((size_t) (d[8] & 0x7F) << 7) | (size_t) (d[9] & 0x7F);
        llarg = std::min (llarg, mida - 10);
        std::vector<unsigned char> cos (d + 10, d + 10 + llarg);
        if ((flags & 0x80) && versio < 4)   // desincronització de tota l'etiqueta: FF 00 → FF
        {
            std::vector<unsigned char> net;
            for (size_t i = 0; i < cos.size(); ++i)
            {
                net.push_back (cos[i]);
                if (cos[i] == 0xFF && i + 1 < cos.size() && cos[i + 1] == 0x00) ++i;
            }
            cos.swap (net);
        }
        size_t p = 0;
        if ((flags & 0x40) && versio >= 3 && cos.size() >= 4)   // capçalera ampliada: se salta
        {
            const size_t e = versio == 4 ? (((size_t) (cos[0] & 0x7F) << 21) | ((size_t) (cos[1] & 0x7F) << 14) | ((size_t) (cos[2] & 0x7F) << 7) | (cos[3] & 0x7F))
                                         : (((size_t) cos[0] << 24) | ((size_t) cos[1] << 16) | ((size_t) cos[2] << 8) | cos[3]) + 4;
            p = std::min (cos.size(), e);
        }
        std::string artista, artistaDisc;
        const size_t cap = versio == 2 ? 6 : 10;
        while (p + cap <= cos.size())
        {
            std::string id;
            size_t n = 0;
            if (versio == 2)
            {
                id.assign ((const char*) &cos[p], 3);
                n = ((size_t) cos[p + 3] << 16) | ((size_t) cos[p + 4] << 8) | cos[p + 5];
            }
            else
            {
                id.assign ((const char*) &cos[p], 4);
                n = versio == 4 ? (((size_t) (cos[p + 4] & 0x7F) << 21) | ((size_t) (cos[p + 5] & 0x7F) << 14) | ((size_t) (cos[p + 6] & 0x7F) << 7) | (cos[p + 7] & 0x7F))
                                : (((size_t) cos[p + 4] << 24) | ((size_t) cos[p + 5] << 16) | ((size_t) cos[p + 6] << 8) | cos[p + 7]);
            }
            if (id[0] == 0 || n == 0 || p + cap + n > cos.size()) break;   // farciment o marc trencat
            const unsigned char* v = &cos[p + cap];
            const bool comprimit = versio >= 3 && (versio == 4 ? (cos[p + 9] & 0x08) : (cos[p + 9] & 0x80));
            if (! comprimit && id[0] == 'T')
            {
                std::vector<unsigned char> buf (v, v + n);
                if (versio == 4 && (cos[p + 9] & 0x02))   // desincronització del marc
                {
                    std::vector<unsigned char> net;
                    for (size_t i = 0; i < buf.size(); ++i) { net.push_back (buf[i]); if (buf[i] == 0xFF && i + 1 < buf.size() && buf[i + 1] == 0) ++i; }
                    buf.swap (net);
                }
                const auto t = textMarc (buf.data(), buf.size());
                if (id == "TIT2" || id == "TT2") m.titol = t;
                else if (id == "TPE1" || id == "TP1") artista = t;
                else if (id == "TPE2" || id == "TP2") artistaDisc = t;
                else if (id == "TALB" || id == "TAL") m.disc = t;
                else if (id == "TRCK" || id == "TRK") m.pista = primerNumero (t);
                else if (id == "TYER" || id == "TYE" || id == "TDRC" || id == "TORY" || id == "TDOR")
                {
                    if (m.any == 0) { const int a = primerNumero (t); if (a > 1900 && a < 2200) m.any = a; }
                }
            }
            p += cap + n;
        }
        m.grup = ! artistaDisc.empty() ? artistaDisc : artista;
        return m;
    }

    Metadades deCami (const std::string& cami)
    {
        Metadades m;
        std::vector<std::string> trossos;
        std::string t;
        for (char c : cami)
        {
            if (c == '/' || c == '\\') { if (! t.empty()) trossos.push_back (t); t.clear(); }
            else t += c;
        }
        if (! t.empty()) trossos.push_back (t);
        if (trossos.empty()) return m;
        std::string nom = trossos.back();
        if (const auto punt = nom.find_last_of ('.'); punt != std::string::npos && punt > 0) nom = nom.substr (0, punt);
        if (trossos.size() >= 2) m.disc = trossos[trossos.size() - 2];
        if (trossos.size() >= 3) m.grup = trossos[trossos.size() - 3];

        // Any del disc: «2010 - Disc», «Disc (2010)», «[2010] Disc». Si n'hi ha un entre parèntesis, és aquest.
        size_t desde = 0;
        for (size_t i = 0; i + 6 <= m.disc.size(); ++i)
            if ((m.disc[i] == '(' || m.disc[i] == '[') && (m.disc[i + 5] == ')' || m.disc[i + 5] == ']')
                && std::all_of (m.disc.begin() + (long) i + 1, m.disc.begin() + (long) i + 5, [] (char c) { return c >= '0' && c <= '9'; }))
            { desde = i + 1; break; }
        for (size_t i = desde; i + 4 <= m.disc.size(); ++i)
        {
            const auto s = m.disc.substr (i, 4);
            if (std::all_of (s.begin(), s.end(), [] (char c) { return c >= '0' && c <= '9'; })
                && (i == 0 || ! std::isdigit ((unsigned char) m.disc[i - 1])) && (i + 4 == m.disc.size() || ! std::isdigit ((unsigned char) m.disc[i + 4])))
            {
                const int a = std::stoi (s);
                if (a > 1900 && a < 2200)
                {
                    m.any = a;
                    std::string net = m.disc.substr (0, i) + m.disc.substr (i + 4);
                    for (const char* x : { "()", "[]", "( )", "[ ]" }) if (auto k = net.find (x); k != std::string::npos) net.erase (k, std::string (x).size());
                    net = retalla (net);
                    while (! net.empty() && (net[0] == '-' || net[0] == '.' || net[0] == '_' || net[0] == ' ')) net.erase (0, 1);
                    while (! net.empty() && (net.back() == '-' || net.back() == ' ' || net.back() == '_')) net.pop_back();
                    if (! net.empty()) m.disc = net;
                }
                break;
            }
        }

        // Número de pista al principi: «01 - Títol», «01. Títol», «1-03 Títol», «01 Títol»
        size_t i = 0;
        while (i < nom.size() && std::isdigit ((unsigned char) nom[i])) ++i;
        if (i > 0 && i <= 3 && i < nom.size())
        {
            size_t j = i;
            if (nom[j] == '-' && j + 1 < nom.size() && std::isdigit ((unsigned char) nom[j + 1]))   // «1-03»: disc-pista
            {
                size_t k = j + 1;
                while (k < nom.size() && std::isdigit ((unsigned char) nom[k])) ++k;
                m.pista = std::stoi (nom.substr (j + 1, k - j - 1));
                j = k;
            }
            else m.pista = std::stoi (nom.substr (0, i));
            while (j < nom.size() && (nom[j] == ' ' || nom[j] == '-' || nom[j] == '.' || nom[j] == '_')) ++j;
            if (j < nom.size()) nom = nom.substr (j);
            else m.pista = 0;
        }
        // «Grup - Títol»: es treu el grup si hi surt
        if (! m.grup.empty() && minuscules (nom).rfind (minuscules (m.grup) + " - ", 0) == 0) nom = nom.substr (m.grup.size() + 3);
        m.titol = retalla (nom);
        return m;
    }

    Metadades combina (const Metadades& id3, const Metadades& cami)
    {
        Metadades m = id3;
        if (m.grup.empty()) m.grup = cami.grup;
        if (m.disc.empty()) m.disc = cami.disc;
        if (m.titol.empty()) m.titol = cami.titol;
        if (m.pista == 0) m.pista = cami.pista;
        if (m.any == 0) m.any = cami.any;
        return m;
    }

    // =============================================================================================================
    float Fitxa::seguretat() const
    {
        if (! analitzada) return 0.0f;
        double ac = 0.0, d = 0.0;
        for (auto& a : acords) { ac += a.seguretat * a.durada; d += a.durada; }
        const float sAc = d > 0.0 ? (float) (ac / d) : 0.0f;
        return (seguretatBpm + seguretatTon + sAc) / 3.0f;
    }

    Fitxa* Biblioteca::busca (const std::string& fitxer)
    {
        for (auto& f : cancons) if (f.fitxer == fitxer) return &f;
        return nullptr;
    }
    const Fitxa* Biblioteca::busca (const std::string& fitxer) const
    {
        for (auto& f : cancons) if (f.fitxer == fitxer) return &f;
        return nullptr;
    }

    std::vector<std::string> Biblioteca::etiquetes() const
    {
        std::set<std::string> s;
        for (auto& f : cancons) for (auto& e : f.etiquetes) s.insert (e);
        return { s.begin(), s.end() };
    }

    std::map<std::string, int> Biblioteca::comptaEstils() const
    {
        std::map<std::string, int> r;
        for (auto& e : estils) r[e] = 0;
        for (auto& f : cancons) for (auto& e : f.estils) ++r[e];
        return r;
    }

    std::vector<Biblioteca::Disc> Biblioteca::discs() const
    {
        std::vector<Disc> r;
        for (auto& f : cancons)
        {
            auto it = std::find_if (r.begin(), r.end(), [&] (const Disc& d) { return d.grup == f.meta.grup && d.disc == f.meta.disc; });
            if (it == r.end()) { r.push_back ({ f.meta.grup, f.meta.disc }); it = r.end() - 1; }
            ++it->cancons;
            if (f.revisada) ++it->revisades;
        }
        return r;
    }

    // =============================================================================================================
    namespace
    {
        void reescriuGraus (Fitxa& f)
        {
            for (auto& s : f.seccions)
            {
                // Es refà la progressió de la part amb els acords desats i la tonalitat actual.
                std::vector<int> perMig;
                for (int m = s.compasIni * 2; m < s.compasFi * 2; ++m)
                {
                    int q = -1;
                    for (auto& a : f.acords)
                        if (m * 0.5 >= a.compas - 1e-6 && m * 0.5 < a.compas + a.durada - 1e-6) { q = a.arrel + (a.menor ? 12 : 0); break; }
                    perMig.push_back (q);
                }
                const int len = (int) perMig.size();
                const int periode = lector::periodeProgressio (perMig);   // 1.107
                s.graus.clear();
                int anterior = -2;
                for (int i = 0; i < std::min (periode, len); ++i)
                {
                    const int q = perMig[(size_t) i];
                    if (q != anterior && q >= 0) s.graus.push_back (lector::grau (q % 12, q >= 12, f.to));
                    anterior = q;
                }
            }
        }
    }

    void aplicaAnalisi (Fitxa& f, const lector::Analisi& a)
    {
        f.analitzada = a.correcte;
        f.error = a.correcte ? std::string() : a.error;
        if (! a.correcte) return;
        f.durada = a.durada;
        // 1.99: el compàs amb què s'ha fet l'anàlisi (si en Roger l'havia corregit, és el seu)
        f.tempsPerCompas = std::clamp (a.tempsPerCompas, 2, 4);
        f.ternari = a.ternari;
        f.perTempsRitme = a.ternari ? 3 : 4;   // 1.108: la bateria i el baix d'una cançó ternària van en tresets
        if (! f.compasCorregit) { f.compas = a.nomCompas; f.seguretatCompas = a.seguretatCompas; }
        if (! f.bpmCorregit) { f.bpm = a.bpm; f.bpmAlternatiu = a.bpmAlternatiu; }
        f.seguretatBpm = a.seguretatBpm;
        if (! f.tonCorregida) { f.to = a.to; f.menor = a.menor; }
        f.seguretatTon = a.seguretatTon;
        f.toAlternatiu = a.toAlternatiu;
        f.menorAlternatiu = a.menorAlternatiu;
        f.energia = a.energiaCompas;
        if (f.acordsCorregits && f.compassos.size() >= 2 && ! a.temps.empty())
        {
            // 1.102: els acords corregits a mà es reubiquen pel temps (si els compassos han canviat: l'u, el tempo, el compàs)
            const auto nous = iniciCompassos (a);
            auto segons = [&] (double k)
            {
                const auto& v = f.compassos;
                const int k0 = std::clamp ((int) std::floor (k), 0, (int) v.size() - 2);
                return v[(size_t) k0] + (k - k0) * (v[(size_t) k0 + 1] - v[(size_t) k0]);
            };
            auto compasNou = [&] (double t)
            {
                if (nous.size() < 2) return 0.0;
                for (size_t j = 0; j + 1 < nous.size(); ++j)
                    if (t < nous[j + 1]) return (double) j + std::max (0.0, (t - nous[j]) / std::max (1e-6, nous[j + 1] - nous[j]));
                return (double) nous.size() - 1;
            };
            for (auto& ac : f.acords)
            {
                const double ini = compasNou (segons (ac.compas)), fi = compasNou (segons (ac.compas + ac.durada));
                ac.compas = std::round (ini * 8.0) / 8.0;
                ac.durada = std::max (0.125, std::round ((fi - ini) * 8.0) / 8.0);
            }
        }
        if (! f.acordsCorregits)
        {
            f.acords.clear();
            for (auto& c : a.acords) f.acords.push_back ({ c.compas, c.durada, c.arrel, c.menor, c.seguretat, c.baix });
        }
        if (! f.seccionsCorregides) f.seccions = a.seccions;
        else if (f.compassos.size() >= 2 && ! a.temps.empty())
        {
            // 1.54: les parts corregides a mà es reubiquen pel temps (si la graella nova té els compassos en altres llocs)
            const auto nous = iniciCompassos (a);
            auto aCompas = [&] (int k)
            {
                const double t = k < (int) f.compassos.size() ? f.compassos[(size_t) std::max (0, k)] : f.compassos.back();
                int millor = 0;
                for (int j = 1; j < (int) nous.size(); ++j) if (std::abs (nous[(size_t) j] - t) < std::abs (nous[(size_t) millor] - t)) millor = j;
                return millor;
            };
            for (auto& sc : f.seccions) { sc.compasIni = aCompas (sc.compasIni); sc.compasFi = aCompas (sc.compasFi); }
            f.seccions.erase (std::remove_if (f.seccions.begin(), f.seccions.end(), [] (const lector::Seccio& sc) { return sc.compasFi <= sc.compasIni; }),
                              f.seccions.end());
        }
        f.compassos = iniciCompassos (a);
        reescriuGraus (f);
    }

    int recuperaCorreccions (Biblioteca& actual, const Biblioteca& copia, bool nomesCompta)
    {
        int n = 0;
        for (auto& f : actual.cancons)
        {
            const auto* c = copia.busca (f.fitxer);
            if (c == nullptr || ! f.origen.empty()) continue;
            const bool seccions = c->seccionsCorregides && ! f.seccionsCorregides && ! c->seccions.empty();
            const bool bpm = c->bpmCorregit && ! f.bpmCorregit;
            const bool ton = c->tonCorregida && ! f.tonCorregida;
            const bool acords = c->acordsCorregits && ! f.acordsCorregits && ! c->acords.empty();
            if (! seccions && ! bpm && ! ton && ! acords) continue;
            ++n;
            if (nomesCompta) continue;
            // d'un compàs de la còpia al d'ara, pel temps (les graelles poden ser diferents); sense temps, igual
            auto aAra = [&] (double k) -> double
            {
                if (c->compassos.size() < 2 || f.compassos.size() < 2) return k;
                const int k0 = (int) std::floor (k);
                const double fr = k - k0;
                auto temps = [&] (int i) { return c->compassos[(size_t) std::clamp (i, 0, (int) c->compassos.size() - 1)]; };
                const double t = temps (k0) + fr * (temps (k0 + 1) - temps (k0));
                for (size_t j = 0; j + 1 < f.compassos.size(); ++j)
                    if (t < f.compassos[j + 1]) return (double) j + std::max (0.0, (t - f.compassos[j]) / std::max (1e-6, f.compassos[j + 1] - f.compassos[j]));
                return (double) f.compassos.size() - 1;
            };
            if (seccions)
            {
                f.seccions = c->seccions;
                if (f.analitzada)
                {
                    for (auto& sc : f.seccions) { sc.compasIni = (int) std::lround (aAra (sc.compasIni)); sc.compasFi = (int) std::lround (aAra (sc.compasFi)); }
                    f.seccions.erase (std::remove_if (f.seccions.begin(), f.seccions.end(), [] (const lector::Seccio& sc) { return sc.compasFi <= sc.compasIni; }),
                                      f.seccions.end());
                }
                else f.compassos = c->compassos;   // a la cua: l'anàlisi les reubicarà
                f.seccionsCorregides = true;
            }
            if (bpm) { f.bpm = c->bpm; f.bpmCorregit = true; }
            if (ton) { f.to = c->to; f.menor = c->menor; f.tonCorregida = true; }
            if (acords)
            {
                f.acords = c->acords;
                if (f.analitzada)
                    for (auto& a : f.acords) { const double ini = aAra (a.compas), fi = aAra (a.compas + a.durada); a.compas = ini; a.durada = std::max (0.125, fi - ini); }
                f.acordsCorregits = true;
            }
            f.revisada = f.revisada || c->revisada;
            if (f.analitzada) reescriuGraus (f);
        }
        return n;
    }

    // ---- 1.101: ajuntar la biblioteca d'un altre ordinador ------------------------------------------------------------
    namespace
    {
        std::string normal (const std::string& t)   // minúscules, només lletres i xifres (els accents UTF-8 es queden)
        {
            std::string r;
            for (unsigned char c : t)
                if (c >= 0x80 || std::isalnum (c)) r += (char) std::tolower (c);
            return r;
        }
        std::string nomFitxer (const std::string& cami)
        {
            const auto p = cami.find_last_of ("/\\");
            auto n = p == std::string::npos ? cami : cami.substr (p + 1);
            if (const auto q = n.find_last_of ('.'); q != std::string::npos && q > 0) n = n.substr (0, q);
            return n;
        }
        std::string clau (const Fitxa& f)
        {
            const auto t = normal (f.meta.titol);
            return t.empty() ? "f:" + normal (nomFitxer (f.fitxer)) : normal (f.meta.grup) + "|" + t;
        }
        int puntsCorreccions (const Fitxa& f)
        {
            return (f.seccionsCorregides ? 4 : 0) + (f.acordsCorregits ? 2 : 0) + (f.bpmCorregit ? 1 : 0) + (f.tonCorregida ? 1 : 0)
                 + (f.compasCorregit ? 1 : 0) + (f.revisada ? 1 : 0) + (f.desplacamentCompas != 0 ? 1 : 0)
                 + (! f.ajustosU.empty() || ! f.ancoresU.empty() ? 1 : 0);
        }
        std::vector<std::string> trossos (const std::string& cami)
        {
            std::vector<std::string> r;
            std::string ara;
            for (char c : cami) { if (c == '/' || c == '\\') { r.push_back (ara); ara.clear(); } else ara += c; }
            r.push_back (ara);
            return r;
        }
        // el canvi de carpeta entre dos camins de la mateixa cançó: (inici a l'altre, inici aquí)
        std::pair<std::string, std::string> canviDeCarpeta (const std::string& alla, const std::string& aqui)
        {
            const auto a = trossos (alla), b = trossos (aqui);
            size_t k = 0;
            while (k < a.size() && k < b.size() && normal (a[a.size() - 1 - k]) == normal (b[b.size() - 1 - k]) && ! a[a.size() - 1 - k].empty()) ++k;
            if (k == 0) return {};
            size_t llargA = 0, llargB = 0;   // quants caràcters fa la part de davant (amb la barra)
            for (size_t i = 0; i + k < a.size(); ++i) llargA += a[i].size() + 1;
            for (size_t i = 0; i + k < b.size(); ++i) llargB += b[i].size() + 1;
            return { alla.substr (0, llargA), aqui.substr (0, llargB) };
        }
    }

    ResultatAjunta ajunta (Biblioteca& local, const Biblioteca& remota, const std::function<bool (const std::string&)>& existeix)
    {
        ResultatAjunta r;
        std::map<std::string, std::vector<size_t>> perClau;
        for (size_t i = 0; i < local.cancons.size(); ++i)
            if (local.cancons[i].origen.empty()) perClau[clau (local.cancons[i])].push_back (i);
        auto trobaAqui = [&] (const Fitxa& f) -> Fitxa*
        {
            if (auto* x = local.busca (f.fitxer); x != nullptr && x->origen.empty()) return x;   // el mateix camí
            auto it = perClau.find (clau (f));
            if (it == perClau.end()) return nullptr;
            Fitxa* millor = nullptr;
            double dif = 1e9;
            for (size_t i : it->second)
            {
                auto& c = local.cancons[i];
                const double d = c.durada > 0.0 && f.durada > 0.0 ? std::abs (c.durada - f.durada) : 0.5;
                if (d < 2.0 && d < dif) { dif = d; millor = &c; }
            }
            return millor;
        };
        std::map<std::pair<std::string, std::string>, int> canvis;
        std::vector<const Fitxa*> noves;
        for (auto& f : remota.cancons)
        {
            if (! f.origen.empty() || ! f.analitzada) continue;   // les importades d'altres i les que no s'han analitzat, no
            Fitxa* aqui = trobaAqui (f);
            if (aqui == nullptr) { noves.push_back (&f); continue; }
            if (auto c = canviDeCarpeta (f.fitxer, aqui->fitxer); ! c.first.empty() || ! c.second.empty()) ++canvis[c];
            // quina es queda: més correccions; si no, l'anàlisi més nova; si no, la d'aquí
            const int pa = puntsCorreccions (*aqui), pr = puntsCorreccions (f);
            const bool remotaGuanya = aqui->analitzada ? (pr > pa || (pr == pa && f.analitzadaEl > aqui->analitzadaEl)) : true;
            Fitxa guanya = remotaGuanya ? f : *aqui;
            const Fitxa& perd = remotaGuanya ? *aqui : f;
            if (remotaGuanya)
            {
                guanya.fitxer = aqui->fitxer; guanya.mida = aqui->mida; guanya.data = aqui->data; guanya.meta = aqui->meta;
                r.dadesACopiar.push_back ({ f.fitxer, aqui->fitxer });
                ++r.dAlla;
            }
            else ++r.iguals;
            for (auto& e : perd.estils) if (std::find (guanya.estils.begin(), guanya.estils.end(), e) == guanya.estils.end()) guanya.estils.push_back (e);
            for (auto& e : perd.etiquetes) if (std::find (guanya.etiquetes.begin(), guanya.etiquetes.end(), e) == guanya.etiquetes.end()) guanya.etiquetes.push_back (e);
            guanya.revisada = guanya.revisada || perd.revisada;
            guanya.referencia = guanya.referencia || perd.referencia;
            if (perd.analitzada)
            {
                // les correccions de l'altra que aquesta no té (les parts, reubicades pel temps)
                Biblioteca bg, bp;
                bg.cancons.push_back (guanya);
                bp.cancons.push_back (perd);
                bp.cancons[0].fitxer = guanya.fitxer;
                bp.cancons[0].origen.clear();
                if (recuperaCorreccions (bg, bp) > 0) ++r.ambCorreccions;
                guanya = std::move (bg.cancons[0]);
            }
            *aqui = std::move (guanya);
        }
        // les noves: amb el canvi de carpeta més habitual (o el mateix camí, si hi és)
        std::pair<std::string, std::string> canvi;
        int vegades = 0;
        for (auto& [c, n] : canvis) if (n > vegades) { vegades = n; canvi = c; }
        for (auto* f : noves)
        {
            std::string cami;
            if (vegades > 0 && f->fitxer.compare (0, canvi.first.size(), canvi.first) == 0)
            {
                cami = canvi.second + f->fitxer.substr (canvi.first.size());
                const char bona = canvi.second.find ('\\') != std::string::npos ? '\\' : canvi.second.find ('/') != std::string::npos ? '/' : 0;
                if (bona != 0) for (size_t i = canvi.second.size(); i < cami.size(); ++i) if (cami[i] == '/' || cami[i] == '\\') cami[i] = bona;
            }
            if (cami.empty() || ! existeix (cami)) cami = existeix (f->fitxer) ? f->fitxer : std::string();
            if (cami.empty()) { ++r.noTrobades; continue; }
            if (auto* ja = local.busca (cami))   // ja hi és però sense analitzar (o amb un altre títol): es queda la d'allà
            {
                if (ja->analitzada || ! ja->origen.empty()) { ++r.iguals; continue; }
                Fitxa n = *f;
                n.fitxer = cami; n.mida = ja->mida; n.data = ja->data;
                *ja = std::move (n);
                r.dadesACopiar.push_back ({ f->fitxer, cami });
                ++r.dAlla;
                continue;
            }
            Fitxa n = *f;
            n.fitxer = cami;
            local.cancons.push_back (std::move (n));
            r.dadesACopiar.push_back ({ f->fitxer, cami });
            ++r.afegides;
        }
        for (auto& f : local.cancons)
            for (auto& e : f.estils)
                if (std::find (local.estils.begin(), local.estils.end(), e) == local.estils.end()) local.estils.push_back (e);
        return r;
    }

    std::vector<double> iniciCompassos (const lector::Analisi& a)
    {
        std::vector<double> r;
        if (a.temps.empty()) return r;
        for (int k = 0; k <= a.numCompassos(); ++k) r.push_back (lector::iniciDeCompas (a, k));
        return r;
    }

    void corregeixTonalitat (Fitxa& f, int to, bool menor)
    {
        f.to = ((to % 12) + 12) % 12;
        f.menor = menor;
        f.tonCorregida = true;
        reescriuGraus (f);
    }

    void recalculaProgressions (Fitxa& f) { reescriuGraus (f); }

    void aplicaBateria (Fitxa& f, std::vector<lector::Graella> g)
    {
        f.bateria = std::move (g);
        // 1.122: les correccions a mà manen (el que ha trobat ara el Lector queda com a «lector»)
        for (auto it = f.bateriaAMa.begin(); it != f.bateriaAMa.end();)
        {
            if (it->first < 0 || it->first >= (int) f.bateria.size()) { it = f.bateriaAMa.erase (it); continue; }
            it->second.lector = f.bateria[(size_t) it->first];
            f.bateria[(size_t) it->first] = it->second.aMa;
            ++it;
        }
    }

    int corregeixBateria (Fitxa& f, const lector::Seccio& s, const lector::PatroBateria& despres)
    {
        if (f.bateria.empty()) return 0;
        const auto abans = patroBateria (f, s);
        if (abans.buit()) return 0;
        const auto original = f.bateria;
        int quants = 0;
        for (const auto& t : f.seccions)
        {
            if (t.nom != s.nom) continue;
            // les altres parts amb el mateix nom: el mateix canvi sobre el seu patró (el redoble no: és d'aquesta)
            const bool aquesta = t.compasIni == s.compasIni && t.compasFi == s.compasFi;
            auto seva = aquesta ? abans : patroBateria (f, t);
            if (seva.buit() || seva.compassos.size() != abans.compassos.size()) seva = abans;   // un altre període: es fa servir el que s'ha vist
            auto nova = seva;
            // el que ha canviat al patró vist, posat sobre el d'aquesta part
            for (size_t o = 0; o < nova.compassos.size(); ++o)
                for (int c = 0; c < lector::numCarrils; ++c)
                    for (int x = 0; x < 16; ++x)
                    {
                        const bool a = abans.compassos[o][(size_t) c][(size_t) x] > 0, d = despres.compassos[o][(size_t) c][(size_t) x] > 0;
                        if (a && ! d) nova.compassos[o][(size_t) c][(size_t) x] = 0;
                        if (! a && d) nova.compassos[o][(size_t) c][(size_t) x] = despres.compassos[o][(size_t) c][(size_t) x];
                    }
            if (aquesta) { nova.teRedoble = despres.teRedoble; nova.redoble = despres.redoble; }
            for (int k : lector::corregeixPart (f.bateria, t.compasIni, t.compasFi, seva, nova, aquesta))
            {
                if (f.bateriaAMa.count (k) == 0) f.bateriaAMa[k].lector = original[(size_t) k];   // el del Lector, el primer cop
                f.bateriaAMa[k].aMa = f.bateria[(size_t) k];
                ++quants;
            }
        }
        return quants;
    }

    int corregeixBateria (Fitxa& f, const lector::Seccio& s, const std::vector<lector::CanviBateria>& canvis)
    {
        if (f.bateria.empty() || canvis.empty()) return 0;
        const auto vist = patroBateria (f, s);
        if (vist.buit()) return 0;
        const auto original = f.bateria;
        int quants = 0;
        for (const auto& t : f.seccions)
        {
            if (t.nom != s.nom) continue;
            const bool aquesta = t.compasIni == s.compasIni && t.compasFi == s.compasFi;
            const auto seva = aquesta ? vist : patroBateria (f, t);
            if (seva.buit()) continue;
            // els compassos parells i senars, com al patró que s'ha vist; el redoble, el d'aquesta part si en té
            auto p = seva;
            p.compassos.resize (vist.compassos.size());
            for (int k : lector::aplicaCanvis (f.bateria, t.compasIni, t.compasFi, p, canvis, aquesta, (int) vist.compassos.size()))
            {
                if (f.bateriaAMa.count (k) == 0) f.bateriaAMa[k].lector = original[(size_t) k];
                f.bateriaAMa[k].aMa = f.bateria[(size_t) k];
                ++quants;
            }
        }
        return quants;
    }

    int treuCorreccionsBateria (Fitxa& f, const std::string& nomPart)
    {
        int quants = 0;
        for (const auto& t : f.seccions)
        {
            if (t.nom != nomPart) continue;
            for (int k = t.compasIni; k < t.compasFi; ++k)
                if (auto it = f.bateriaAMa.find (k); it != f.bateriaAMa.end())
                {
                    if (k < (int) f.bateria.size()) f.bateria[(size_t) k] = it->second.lector;
                    f.bateriaAMa.erase (it);
                    ++quants;
                }
        }
        return quants;
    }

    bool bateriaCorregida (const Fitxa& f, const std::string& nomPart)
    {
        for (const auto& t : f.seccions)
            if (t.nom == nomPart)
                for (int k = t.compasIni; k < t.compasFi; ++k) if (f.bateriaAMa.count (k) > 0) return true;
        return false;
    }
    void aplicaBaix (Fitxa& f, std::vector<lector::CompasBaix> b) { f.baix = std::move (b); }
    void aplicaVeu (Fitxa& f, std::map<std::string, lector::EstadistiquesVeu> v) { f.veu = std::move (v); }
    void aplicaAcomp (Fitxa& f, const std::vector<lector::CompasAcomp>& c)
    {
        if (c.empty()) return;
        std::vector<std::pair<std::string, std::pair<int, int>>> sc;
        for (auto& s : f.seccions) sc.push_back ({ s.nom, { s.compasIni, s.compasFi } });
        f.acomp = lector::estadistiquesAcomp (c, sc);
    }

    void aplicaClars (Fitxa& f, const lector::DadesCanco& d, const lector::Reconstruccio& r)
    {
        std::vector<std::pair<std::string, std::pair<int, int>>> sc;
        for (auto& s : f.seccions) sc.push_back ({ s.nom, { s.compasIni, s.compasFi } });
        f.versioClars = lector::versioRitmesClars;
        f.clarsPiano.clear();
        if (d.separador != lector::SepRoformer) { f.clars = lector::ritmesClars (d, r, sc); return; }
        // 1.147: amb la guitarra i el piano separats de debò, cadascun es mira sol: no cal que l'altre calli
        f.clars.clear();
        for (size_t q = 0; q < lector::numSols; ++q)
        {
            const auto& s = r.sols[q];
            if (s.compassos.empty()) continue;
            lector::DadesCanco d1;
            d1.altres = d.sols[q].escolta;
            lector::Reconstruccio r1;
            r1.analisi = r.analisi;
            r1.acomp = s.compassos;
            r1.presencia = r.presencia;
            r1.dbAltres.assign (s.compassos.size(), { -200.0f, -200.0f, -200.0f });
            for (size_t k = 0; k < s.compassos.size(); ++k)
            {
                if (k < r1.presencia.size()) r1.presencia[k].paper = s.papers[k];
                if (k < r.dbAltres.size()) r1.dbAltres[k][q] = r.dbAltres[k][q];
            }
            (q == lector::SolGuitarra ? f.clars : f.clarsPiano) = lector::ritmesClars (d1, r1, sc);
        }
    }

    void aplicaSols (Fitxa& f, const lector::DadesCanco& d, const lector::Reconstruccio& r)
    {
        f.sols = {};
        f.separador = d.separador == lector::SepRoformer ? "bsroformer" : "";
        if (d.separador != lector::SepRoformer) return;
        std::vector<std::pair<std::string, std::pair<int, int>>> sc;
        for (auto& s : f.seccions) sc.push_back ({ s.nom, { s.compasIni, s.compasFi } });
        for (size_t q = 0; q < lector::numSols; ++q)
        {
            const auto& s = r.sols[q];
            if (s.compassos.empty()) continue;
            f.sols[q].acomp = lector::estadistiquesAcomp (s.compassos, sc);
            for (auto& [nom, rang] : sc)
                for (int k = std::max (0, rang.first); k < rang.second && k < (int) s.papers.size(); ++k)
                    f.sols[q].papers[nom].afegeix (s.papers[(size_t) k]);
        }
    }

    void aplicaGuitarra (Fitxa& f, const lector::DadesCanco& d, const lector::Reconstruccio& r)
    {
        using GA = Fitxa::GuitarraApresa;
        const auto& a = r.analisi;
        const auto& papers = r.sols[lector::SolGuitarra].papers;
        const int nC = (int) papers.size();
        const bool sap = d.separador == lector::SepRoformer && ! papers.empty() && ! d.sols[lector::SolGuitarra].buida();
        std::string clau;
        if (sap)
        {
            std::uint64_t h = 1469598103934665603ULL;
            auto barreja = [&] (long long x) { h ^= (std::uint64_t) x; h *= 1099511628211ULL; };
            for (auto& s : f.seccions) { for (unsigned char ch : s.nom) barreja (ch); barreja (s.compasIni); barreja (s.compasFi); }
            for (int k = 0; k <= nC; ++k) barreja (std::llround (lector::iniciDeCompas (a, k) * 1000.0));
            barreja ((long long) d.copsGuitarra.cops.size());
            for (auto& c : d.copsGuitarra.cops) barreja (std::llround (c.db * 10.0));
            clau = std::to_string (h);
        }
        // on el patró s'ha après clar, mana sobre el paper compàs a compàs (un arpegi que es deixa sonar sembla un acord sostingut)
        struct Papers
        {
            Fitxa& f;
            ~Papers()
            {
                for (auto& [nom, x] : f.guitarraApresa)
                    if (auto it = f.sols[lector::SolGuitarra].papers.find (nom); x.estat != GA::Treta && it != f.sols[lector::SolGuitarra].papers.end())
                    {
                        auto& q = it->second;
                        const int n = q.rasgueig + q.sostingut + q.arpegi + q.power + (x.arpegi ? q.riff : 0);
                        if (x.arpegi) q.riff = 0;
                        q.rasgueig = q.sostingut = q.arpegi = q.power = 0;
                        (x.arpegi ? q.arpegi : x.patro.forma == guitarra::Forma::Power ? q.power : q.rasgueig) = n;
                    }
            }
        } alFinal { f };
        if (sap && clau == f.clauGuitarra && f.versioGuitarra > 0) return;   // res no ha canviat
        f.clauGuitarra = clau;
        f.versioGuitarra = sap ? 1 : 0;
        std::erase_if (f.guitarraApresa, [] (const auto& x) { return x.second.estat == GA::Sol; });
        if (! sap || a.tempsPerCompas != 4 || a.ternari || d.copsGuitarra.buida()) return;
        std::vector<double> inicis;
        for (int k = 0; k <= nC; ++k) inicis.push_back (lector::iniciDeCompas (a, k));
        const auto g = guitarra::graellaDeCompassos (inicis, 4, 4);
        // fora els cops dels compassos on la guitarra calla (són restes d'altres instruments)
        auto e = d.copsGuitarra;
        std::erase_if (e.cops, [&] (const guitarra::CopEscoltat& c)
        {
            const double k = g.compasDe (c.t + 0.06);
            return k < 0.0 || k >= nC || papers[(size_t) k] == lector::paperCalla;
        });
        std::map<std::string, std::vector<std::pair<int, int>>> parts;
        for (auto& s : f.seccions) parts[s.nom].push_back ({ std::max (0, s.compasIni), std::min (nC, s.compasFi) });
        for (auto& [nom, rangs] : parts)
        {
            if (f.guitarraApresa.count (nom) > 0) continue;   // corregida o treta a mà
            GA millor;
            double punts = 0.0;
            auto prova = [&] (int ini, int fi)
            {
                if (fi - ini < 2) return false;
                int solista = 0, acords = 0, power = 0;
                for (int k = ini; k < fi; ++k)
                {
                    const char p = papers[(size_t) k];
                    solista += p == lector::paperRiff || p == lector::paperLead;
                    acords += p == lector::paperRasgueig || p == lector::paperArpegi || p == lector::paperSostingut || p == lector::paperPower;
                    power += p == lector::paperPower;
                }
                if (acords < 2 || solista > acords) return false;   // un riff o un solo no és un patró d'acords
                const auto x = guitarra::aprenRitme (e, inicis[(size_t) ini], inicis[(size_t) fi], g);
                // només si és clar: quadra, es repeteix i (si és un arpegi) les notes lliguen amb un acord
                if (! x.bo || x.precisio < 0.55 || x.iguals < 2 || 5 * x.iguals < 2 * (fi - ini)) return false;
                if (x.arpegi && (x.solts < 0.7 || x.lliga < 0.7)) return false;
                int cops = 0;
                std::uint32_t quins = 0;
                const int llarg = (int) (3840 / x.patro.pasTicks);
                for (size_t i = 0; i < x.patro.passos.size(); ++i)
                {
                    const auto c = x.patro.passos[i].cop;
                    if (c == guitarra::Cop::Res || c == guitarra::Cop::Silenci) continue;
                    ++cops;
                    quins |= 1u << (((int) i % llarg) * (16 / llarg));
                }
                if (cops < 3) return false;
                if (! x.arpegi && (quins == 0x5555u || quins == 0x1111u || quins == 0xffffu) && cops * (16 / llarg) >= (int) x.patro.passos.size()) return false;   // ja són als bàsics
                const double v = (double) x.iguals / x.compassos + 0.05 * std::min (8, x.iguals);
                if (v > punts)
                {
                    punts = v;
                    millor = { x.patro, x.arpegi, x.compassos, x.iguals, GA::Sol };
                    if (! x.arpegi && 2 * power > acords) millor.patro.forma = guitarra::Forma::Power;
                    // 1.127: els patrons comencen sempre a l'u
                    if (auto& p0 = millor.patro.passos.front(); p0.cop == guitarra::Cop::Res || p0.cop == guitarra::Cop::Silenci)
                    {
                        p0 = {};
                        p0.cop = guitarra::Cop::Avall;
                        if (x.arpegi) p0.dit = guitarra::Dit::P;
                        else p0.suau = true;
                    }
                    millor.patro = guitarra::fesPropi ({}, "4/4", millor.patro.pasTicks, millor.patro.passos, millor.patro.forma);
                }
                return true;
            };
            for (auto [ini, fi] : rangs)
                if (! prova (ini, fi) && fi - ini > 8)   // la part canvia pel mig: es busca a trossos de 8 compassos
                    for (int k = ini; k + 8 <= fi; k += 4) prova (k, k + 8);
            if (punts > 0.0) f.guitarraApresa[nom] = std::move (millor);
        }
    }

    std::string textSol (const Fitxa& f, int quin, const std::string& nomPart)
    {
        const auto& papers = f.sols[(size_t) quin].papers;
        const auto it = papers.find (nomPart);
        if (it == papers.end() || it->second.compassos <= 0) return {};
        const auto& p = it->second;
        if (p.calla == p.compassos) return "Calla";
        // els dos papers que més hi fa, amb quants compassos
        std::vector<std::pair<int, char>> v;
        for (char c : { lector::paperRasgueig, lector::paperArpegi, lector::paperSostingut, lector::paperPower, lector::paperRiff, lector::paperLead })
            if (p.de (c) > 0) v.push_back ({ p.de (c), c });
        std::stable_sort (v.begin(), v.end(), [] (auto& x, auto& y) { return x.first > y.first; });
        std::string t;
        for (size_t i = 0; i < v.size() && i < 2; ++i)
            t += (i > 0 ? " \xc2\xb7 " : "") + std::string (lector::nomPaper (v[i].second)) + " " + std::to_string (v[i].first) + "/" + std::to_string (p.compassos);
        return t;
    }

    void aplicaPresencia (Fitxa& f, std::vector<lector::CompasPresencia> p) { if (! p.empty()) f.presencia = std::move (p); }

    std::map<std::string, lector::EstadistiquesVeu> veuDelGrup (const Biblioteca& b, const std::string& grup)
    {
        std::map<std::string, lector::EstadistiquesVeu> r;
        for (auto& f : b.cancons)
            if (f.meta.grup == grup)
                for (auto& [part, e] : f.veu) r[part].suma (e);
        return r;
    }

    std::string patroBaix (const Fitxa& f, const lector::Seccio& s)
    {
        if (f.baix.empty()) return {};
        std::vector<int> arrels (f.baix.size() * 2, -1);
        for (auto& a : f.acords)
            for (double c = a.compas; c < a.compas + a.durada - 1e-6; c += 0.5)
            {
                const size_t m = (size_t) std::lround (c * 2.0);
                if (m < arrels.size()) arrels[m] = a.arrel;
            }
        return lector::patroBaix (f.baix, arrels, s.compasIni, s.compasFi, f.tempsPerCompas, f.perTempsRitme);   // 1.108
    }

    lector::PatroBateria patroBateria (const Fitxa& f, const lector::Seccio& s)
    {
        if (f.bateria.empty()) return {};
        return lector::patroDeLaPart (f.bateria, s.compasIni, s.compasFi, casellesRitme (f));   // 1.108
    }

    namespace
    {
        // Un compàs de bateria en text: 4 carrils × 16 passos × 2 xifres hexadecimals (la velocitat).
        std::string codifica (const lector::Graella& g)
        {
            static const char* hex = "0123456789abcdef";
            std::string s;
            // 1.124: els dos toms de més només si n'hi ha (així les fitxes sense es llegeixen amb les versions d'abans)
            bool toms = false;
            for (int c = lector::numCarrilsXarxa; c < lector::numCarrils; ++c) for (auto v : g[(size_t) c]) toms = toms || v > 0;
            const int n = toms ? lector::numCarrils : lector::numCarrilsXarxa;
            for (int c = 0; c < n; ++c) for (auto v : g[(size_t) c]) { s += hex[v >> 4]; s += hex[v & 15]; }
            return s;
        }
        // Un compàs de baix: 16 × (nota en 2 xifres hexadecimals, «ff» = silenci, i «1»/«0» si s'hi toca).
        std::string codificaBaix (const lector::CompasBaix& b)
        {
            static const char* hex = "0123456789abcdef";
            std::string s;
            for (int k = 0; k < 16; ++k)
            {
                const int n = b.nota[(size_t) k] < 0 ? 255 : b.nota[(size_t) k];
                s += hex[n >> 4]; s += hex[n & 15]; s += b.atac[(size_t) k] ? '1' : '0';
            }
            return s;
        }
        bool descodificaBaix (const std::string& s, lector::CompasBaix& b)
        {
            if (s.size() != 48) return false;
            auto val = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
            for (int k = 0; k < 16; ++k)
            {
                const int x = val (s[(size_t) k * 3]), y = val (s[(size_t) k * 3 + 1]);
                if (x < 0 || y < 0) return false;
                const int n = x * 16 + y;
                b.nota[(size_t) k] = (int8_t) (n == 255 ? -1 : std::min (127, n));
                b.atac[(size_t) k] = s[(size_t) k * 3 + 2] == '1' ? 1 : 0;
            }
            return true;
        }

        // 1.43: un compàs igual que un d'anterior es desa com «@n» (n = el primer igual): la majoria són còpies
        // (les parts que no se separen fan servir els compassos de la primera vegada), i el fitxer queda molt més petit.
        template <typename T, typename F>
        std::vector<std::string> ambReferencies (const std::vector<T>& v, F codi)
        {
            std::vector<std::string> r;
            std::map<std::string, size_t> vist;
            for (size_t i = 0; i < v.size(); ++i)
            {
                auto c = codi (v[i]);
                if (auto it = vist.find (c); it != vist.end()) r.push_back ("@" + std::to_string (it->second));
                else { vist[c] = i; r.push_back (std::move (c)); }
            }
            return r;
        }
        template <typename T, typename F>
        bool llegeixAmbReferencia (const std::string& t, const std::vector<T>& llegits, T& sortida, F descodi)
        {
            if (! t.empty() && t[0] == '@')
            {
                const size_t k = (size_t) std::strtoul (t.c_str() + 1, nullptr, 10);
                if (k >= llegits.size()) return false;
                sortida = llegits[k];
                return true;
            }
            return descodi (t, sortida);
        }
        bool descodifica (const std::string& s, lector::Graella& g)
        {
            // 1.52: 5 carrils (amb toms); les fitxes d'abans en tenen 4
            // 1.124: 7 carrils (tres toms); les d'abans en tenen 5 o 4
            if (s.size() != (size_t) lector::numCarrils * 32 && s.size() != (size_t) lector::numCarrilsXarxa * 32 && s.size() != (size_t) lector::Toms * 32) return false;
            auto val = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
            g = {};
            for (int c = 0; c < (int) (s.size() / 32); ++c)
                for (int i = 0; i < 16; ++i)
                {
                    const int a = val (s[(size_t) (c * 32 + i * 2)]), b = val (s[(size_t) (c * 32 + i * 2 + 1)]);
                    if (a < 0 || b < 0) return false;
                    g[(size_t) c][(size_t) i] = (uint8_t) std::min (127, a * 16 + b);
                }
            return true;
        }
    }

    void corregeixBpm (Fitxa& f, double bpm)
    {
        if (bpm < 20.0 || bpm > 400.0) return;
        f.bpm = std::round (bpm * 10.0) / 10.0;
        f.bpmAlternatiu = f.bpm >= 100.0 ? f.bpm / 2.0 : f.bpm * 2.0;
        f.bpmCorregit = true;
    }

    void ordenaEstils (std::vector<std::string>& estils)
    {
        auto clau = [] (const std::string& e)
        {
            // en minúscules, sense accents (les lletres accentuades del català), i guions/barres com a espais
            std::string r;
            for (size_t i = 0; i < e.size(); ++i)
            {
                const unsigned char c = (unsigned char) e[i];
                if (c == 0xC3 && i + 1 < e.size())
                {
                    const unsigned char d = (unsigned char) e[++i];
                    const char* bases = "aaaaaaaceeeeiiiidnooooo/ouuuuyby";   // à..ÿ (0xA0..0xBF) i À..ß (0x80..0x9F)
                    r += (char) bases[(d & 0x1F)];
                    continue;
                }
                if (c == '-' || c == '/' || c == '_') { r += ' '; continue; }
                r += (char) std::tolower (c);
            }
            return r;
        };
        std::stable_sort (estils.begin(), estils.end(), [&] (const std::string& x, const std::string& y) { return clau (x) < clau (y); });
    }

    std::pair<size_t, int> cicleAcords (const std::vector<std::string>& v)
    {
        const size_t n = v.size();
        for (size_t p = 1; p <= std::min<size_t> (8, n / 2); ++p)
        {
            size_t iguals = 0, total = 0;
            for (size_t i = p; i < n; ++i) { ++total; if (v[i] == v[i - p]) ++iguals; }
            if (total > 0 && (double) iguals >= 0.8 * (double) total)
                return { p, (int) std::lround ((double) n / (double) p) };
        }
        return { n, 1 };
    }

    std::string netejaEtiqueta (const std::string& t)
    {
        std::string s = retalla (t);
        while (! s.empty() && s[0] == '#') s.erase (0, 1);
        s = minuscules (retalla (s));
        std::string r;
        for (char c : s) if (! (c == ' ' && ! r.empty() && r.back() == ' ')) r += c;
        return r;
    }

    std::vector<std::string> etiquetesSuggerides (const Fitxa& f)
    {
        std::vector<std::string> r;
        if (! f.analitzada || f.energia.empty()) return r;
        double mitja = 0.0;
        for (float e : f.energia) mitja += e;
        mitja /= f.energia.size();
        if (f.bpm < 85.0) r.push_back ("lenta");
        if (f.bpm >= 140.0) r.push_back ("ràpida");
        if (mitja > 0.72 && f.bpm >= 105.0) r.push_back ("canyera");
        if (mitja < 0.55 && f.bpm < 100.0) r.push_back ("íntima");
        return r;
    }

    std::string nomAcord (const Fitxa& f, const AcordDesat& a)
    {
        auto n = lector::nomAcord (a.arrel, a.menor, f.to, f.menor);
        if (a.baix >= 0)
        {
            Tonalitat t;
            t.to = f.to;
            t.escala = f.menor ? 1 : 0;
            (void) t;
            n += "/" + harmonia::nomTo (a.baix);   // 1.64: sostinguts
        }
        return n;
    }

    std::string resum (const Fitxa& f)
    {
        std::string s = f.meta.grup + " \xE2\x80\x94 " + f.meta.disc + " \xE2\x80\x94 ";
        if (f.meta.pista > 0) { char b[16]; std::snprintf (b, sizeof b, "%02d ", f.meta.pista); s += b; }
        s += f.meta.titol;
        if (! f.analitzada) return s + "\n  (no analitzada" + (f.error.empty() ? std::string() : ": " + f.error) + ")";
        char b[96];
        std::snprintf (b, sizeof b, "\n  Tempo: %.1f bpm (o %.1f)", f.bpm, f.bpmAlternatiu);
        s += b;
        s += " \xC2\xB7 Tonalitat: " + f.nomTonalitat() + " (o " + lector::nomTonalitat (f.toAlternatiu, f.menorAlternatiu) + ")";
        std::snprintf (b, sizeof b, " \xC2\xB7 Seguretat: %d %%", (int) std::lround (f.seguretat() * 100.0f));
        s += b;
        if (f.bpmCorregit || f.tonCorregida) s += " \xC2\xB7 corregida a m\xC3\xA0";
        // 1.106: el compàs i quants temps fa cada compàs (per diagnosticar)
        std::snprintf (b, sizeof b, "\n  Comp\xC3\xA0s: %s (%d temps per comp\xC3\xA0s%s%s%s)", f.compas.c_str(), f.tempsPerCompas,
                       f.ternari ? ", ternari" : "", f.compasCorregit ? ", triat a m\xC3\xA0" : "", std::abs (f.factorTemps - 1.0) > 1e-9 ? ", tempo canviat" : "");
        s += b;
        if (f.compassos.size() >= 2) { std::snprintf (b, sizeof b, " \xC2\xB7 %d compassos", (int) f.compassos.size() - 1); s += b; }
        std::string est;
        for (auto& sc : f.seccions) { if (! est.empty()) est += " \xC2\xB7 "; est += sc.nom + " " + std::to_string (sc.compasFi - sc.compasIni); }
        s += "\n  Estructura: " + est;
        std::set<std::string> vistes;
        for (auto& sc : f.seccions)
        {
            if (! vistes.insert (sc.nom).second) continue;
            // la progressió en nom d'acord i en grau
            std::string noms, graus;
            for (auto& a : f.acords)
            {
                if (a.compas + a.durada <= sc.compasIni + 1e-6 || a.compas >= sc.compasFi - 1e-6) continue;
                const auto n = nomAcord (f, a);
                if (noms.size() > 0 && noms.substr (noms.find_last_of (' ') + 1) == n) continue;
                if (! noms.empty()) noms += " ";
                noms += n;
                if (std::count (noms.begin(), noms.end(), ' ') >= 7) break;
            }
            for (auto& g : sc.graus) { if (! graus.empty()) graus += " "; graus += g; }
            s += "\n  " + sc.nom + ": " + noms + "   [" + graus + "]";
            if (! f.bateria.empty())
            {
                const auto p = patroBateria (f, sc);
                if (! p.buit()) s += "\n    Bateria: " + lector::textPatro (p);
            }
            if (! f.baix.empty())
            {
                const auto p = patroBaix (f, sc);
                if (! p.empty()) s += "\n    Baix: " + p;
            }
            if (auto it = f.veu.find (sc.nom); it != f.veu.end() && ! it->second.buida())
                s += "\n    Veu: " + lector::textVeu (it->second, f.menor);
            if (const auto t = textSol (f, lector::SolGuitarra, sc.nom); ! t.empty()) s += "\n    Guitarra: " + t;   // 1.147
            if (auto ig = f.guitarraApresa.find (sc.nom); ig != f.guitarraApresa.end() && ig->second.estat != Fitxa::GuitarraApresa::Treta)   // 1.148
                s += std::string ("\n    Patr\xc3\xb3 de guitarra (") + (ig->second.arpegi ? "arpegi" : "rasgueig") + "): " + guitarra::textPassos (ig->second.patro.passos);
            if (const auto t = textSol (f, lector::SolPiano, sc.nom); ! t.empty()) s += "\n    Piano: " + t;
        }
        if (! f.estils.empty() || ! f.etiquetes.empty())
        {
            s += "\n  ";
            for (size_t i = 0; i < f.estils.size(); ++i) s += (i ? ", " : "") + f.estils[i];
            for (auto& e : f.etiquetes) s += " #" + e;
        }
        return s;
    }

    // =============================================================================================================
    EstadistiquesEstil estadistiques (const Biblioteca& b, const std::string& estil)
    {
        EstadistiquesEstil e;
        std::map<std::string, double> etiq, estr;
        std::map<std::string, std::map<std::string, double>> prog, bat, bx, llarg;
        std::map<std::string, double> tempos, tons;
        double pesTotal = 0.0, pesMenor = 0.0, bpmPes = 0.0;
        for (auto& f : b.cancons)
        {
            if (std::find (f.estils.begin(), f.estils.end(), estil) == f.estils.end()) continue;
            ++e.cancons;
            if (f.revisada) ++e.revisades;
            if (f.referencia) ++e.referencies;
            const double pes = (f.revisada ? 1.0 : 0.5) * (f.referencia ? 2.0 : 1.0);
            for (auto& t : f.etiquetes) etiq[t] += pes;
            if (! f.analitzada) continue;
            ++e.analitzades;
            if (e.analitzades == 1) { e.bpmMin = e.bpmMax = f.bpm; }
            e.bpmMin = std::min (e.bpmMin, f.bpm);
            e.bpmMax = std::max (e.bpmMax, f.bpm);
            bpmPes += f.bpm * pes;
            pesTotal += pes;
            if (f.menor) pesMenor += pes;
            {
                const int d = (int) std::floor (f.bpm / 10.0) * 10;
                tempos[std::to_string (d) + "\xE2\x80\x93" + std::to_string (d + 9)] += pes;
                tons[f.nomTonalitat()] += pes;
            }
            for (auto& sc : f.seccions)
                if (sc.compasFi - sc.compasIni > 2) llarg[sc.nom][std::to_string (sc.compasFi - sc.compasIni)] += pes;
            std::string s;
            for (auto& sc : f.seccions)
            {
                if (sc.compasFi - sc.compasIni <= 2) continue;   // 1.47: els trossets de 2 compassos o menys no compten (soroll de l'anàlisi)
                // les parts seguides amb el mateix nom compten com una
                if (! s.empty() && s.size() >= sc.nom.size() && s.compare (s.size() - sc.nom.size(), sc.nom.size(), sc.nom) == 0) continue;
                if (! s.empty()) s += " \xC2\xB7 ";
                s += sc.nom;
            }
            if (! s.empty()) estr[s] += pes;
            std::set<std::string> vistes;
            for (auto& sc : f.seccions)
            {
                if (sc.graus.empty() || ! vistes.insert (sc.nom).second) continue;
                std::string g;
                for (auto& x : sc.graus) { if (! g.empty()) g += " "; g += x; }
                prog[sc.nom][g] += pes;
            }
            if (! f.bateria.empty() && casellesRitme (f) == 16)   // 1.108: els grooves de l'estil, només de 4/4 a setzenes
            {
                ++e.ambBateria;
                std::set<std::string> vistesB;
                for (auto& sc : f.seccions)
                {
                    if (! vistesB.insert (sc.nom).second) continue;
                    const auto p = patroBateria (f, sc);
                    if (p.buit()) continue;
                    // sense el redoble: el que compta és el groove
                    auto net = p;
                    net.teRedoble = false;
                    const auto t = lector::textPatro (net);
                    if (! t.empty()) bat[sc.nom][t] += pes;
                }
            }
            if (! f.veu.empty())
            {
                ++e.ambVeu;
                for (auto& [part, v] : f.veu) e.veu[part].suma (v);
            }
            if (! f.baix.empty() && casellesRitme (f) == 16)
            {
                std::set<std::string> vistesBx;
                for (auto& sc : f.seccions)
                {
                    if (! vistesBx.insert (sc.nom).second) continue;
                    const auto t = patroBaix (f, sc);
                    if (! t.empty()) bx[sc.nom][t] += pes;
                }
            }
        }
        if (pesTotal > 0.0) { e.bpmMitja = bpmPes / pesTotal; e.menors = pesMenor / pesTotal; }
        auto ordena = [] (const std::map<std::string, double>& m, size_t maxim)
        {
            std::vector<std::pair<std::string, double>> v (m.begin(), m.end());
            std::stable_sort (v.begin(), v.end(), [] (auto& p, auto& q) { return p.second > q.second; });
            if (v.size() > maxim) v.resize (maxim);
            return v;
        };
        e.etiquetes = ordena (etiq, 8);
        e.estructures = ordena (estr, 5);
        for (auto& [nom, m] : prog) e.progressions[nom] = ordena (m, 6);
        for (auto& [nom, m] : bat) e.bateria[nom] = ordena (m, 4);
        for (auto& [nom, m] : bx) e.baix[nom] = ordena (m, 4);
        e.tempos = ordena (tempos, 6);
        e.tonalitats = ordena (tons, 6);
        for (auto& [nom, m] : llarg) e.llargades[nom] = ordena (m, 3);
        return e;
    }

    std::vector<ElementEstil> elementsEstil (const Biblioteca& b, const std::string& estil)
    {
        std::vector<ElementEstil> r;
        const auto e = estadistiques (b, estil);
        const std::map<std::string, int>* pref = nullptr;
        if (auto it = b.preferencies.find (estil); it != b.preferencies.end()) pref = &it->second;
        auto afegeix = [&] (const std::string& cat, const std::string& part, const std::string& text, double pes, bool marcable = true)
        {
            ElementEstil x;
            x.categoria = cat; x.part = part; x.text = text; x.pes = pes; x.marcable = marcable;
            x.clau = cat + "|" + part + "|" + text;
            if (pref) if (auto it = pref->find (x.clau); it != pref->end()) x.preferencia = it->second;
            r.push_back (std::move (x));
        };
        for (auto& [t, p] : e.tempos) afegeix ("Tempo", "", t, p);
        for (auto& [t, p] : e.tonalitats) afegeix ("Tonalitat", "", t, p);
        for (auto& [t, p] : e.estructures) afegeix ("Estructura", "", t, p);
        for (const char* part : { "Intro", "Estrofa", "Pont", "Tornada", "C", "Interludi", "Final" })
        {
            const std::string pt = part;
            if (auto it = e.llargades.find (pt); it != e.llargades.end()) for (auto& [t, p] : it->second) afegeix ("Llargada", pt, t, p);
            if (auto it = e.progressions.find (pt); it != e.progressions.end()) for (auto& [t, p] : it->second) afegeix ("Progressi\xC3\xB3", pt, t, p);
            if (auto it = e.bateria.find (pt); it != e.bateria.end()) for (auto& [t, p] : it->second) afegeix ("Bateria", pt, t, p);
            if (auto it = e.baix.find (pt); it != e.baix.end()) for (auto& [t, p] : it->second) afegeix ("Baix", pt, t, p);
            if (auto it = e.veu.find (pt); it != e.veu.end() && ! it->second.buida()) afegeix ("Veu", pt, lector::textVeu (it->second, false), 0.0, false);
        }
        return r;
    }

    void marcaPreferencia (Biblioteca& b, const std::string& estil, const std::string& clau, int valor)
    {
        auto& m = b.preferencies[estil];
        if (valor == 0) m.erase (clau); else m[clau] = valor > 0 ? 1 : -1;
        if (m.empty()) b.preferencies.erase (estil);
    }

    void reanomenaEstil (Biblioteca& b, const std::string& vell, const std::string& nou)
    {
        if (vell == nou || nou.empty()) return;
        for (auto& x : b.estils) if (x == vell) x = nou;
        for (auto& f : b.cancons) for (auto& x : f.estils) if (x == vell) x = nou;
        for (auto& [g, v] : b.estilsDeGrup) for (auto& x : v) if (x == vell) x = nou;
        if (auto it = b.preferencies.find (vell); it != b.preferencies.end())
        {
            auto m = it->second;
            b.preferencies.erase (it);
            for (auto& [k, v] : m) b.preferencies[nou][k] = v;
        }
    }

    // ---- 1.50 -------------------------------------------------------------------------------------------------------
    int corregeixAcord (Fitxa& f, const std::string& part, const std::string& nomVell, int arrel, bool menor)
    {
        int n = 0;
        for (auto& s : f.seccions)
        {
            if (s.nom != part) continue;
            for (auto& a : f.acords)
            {
                if (a.compas < s.compasIni - 1e-6 || a.compas >= s.compasFi - 1e-6 || nomAcord (f, a) != nomVell) continue;
                a.arrel = ((arrel % 12) + 12) % 12;
                a.menor = menor;
                a.baix = -1;
                a.seguretat = 1.0f;
                ++n;
            }
        }
        if (n > 0) { f.acordsCorregits = true; reescriuGraus (f); }
        return n;
    }

    namespace
    {
        // minúscules i sense accents (UTF-8), per comparar etiquetes
        std::string plaEtiqueta (const std::string& t)
        {
            std::string s = netejaEtiqueta (t);
            static const std::pair<const char*, const char*> subs[] = {
                { "\xC3\xA0", "a" }, { "\xC3\xA1", "a" }, { "\xC3\xA8", "e" }, { "\xC3\xA9", "e" }, { "\xC3\xAD", "i" }, { "\xC3\xAF", "i" },
                { "\xC3\xB2", "o" }, { "\xC3\xB3", "o" }, { "\xC3\xBA", "u" }, { "\xC3\xBC", "u" }, { "\xC3\xA7", "c" }, { "\xC3\xB1", "n" },
                { "\xC3\x80", "a" }, { "\xC3\x81", "a" }, { "\xC3\x88", "e" }, { "\xC3\x89", "e" }, { "\xC3\x8D", "i" }, { "\xC3\x92", "o" },
                { "\xC3\x93", "o" }, { "\xC3\x9A", "u" }, { "\xC3\x87", "c" }, { "\xC3\x91", "n" }, { "\xC2\xB7", "" } };
            for (auto& [de, a] : subs)
                for (size_t p = s.find (de); p != std::string::npos; p = s.find (de, p)) { s.replace (p, std::strlen (de), a); p += std::strlen (a); }
            return s;
        }
    }

    std::vector<std::string> completaEtiqueta (const Biblioteca& b, const std::string& inici, const std::vector<std::string>& jaHiSon, size_t maxim)
    {
        const auto ini = plaEtiqueta (inici);
        std::set<std::string> ja;
        for (auto& e : jaHiSon) ja.insert (plaEtiqueta (e));
        std::map<std::string, int> compte;
        for (auto& f : b.cancons) for (auto& e : f.etiquetes) ++compte[e];
        std::vector<std::pair<int, std::string>> v;
        for (auto& [e, n] : compte)
        {
            const auto p = plaEtiqueta (e);
            if (p.rfind (ini, 0) != 0 || ja.count (p) > 0) continue;
            v.push_back ({ -n, e });
        }
        std::sort (v.begin(), v.end());
        std::vector<std::string> r;
        for (auto& [n, e] : v) { if (r.size() >= maxim) break; r.push_back (e); }
        return r;
    }

    int importa (Biblioteca& b, const Biblioteca& altra, const std::string& origen)
    {
        if (origen.empty()) return 0;
        int n = 0;
        for (auto f : altra.cancons)
        {
            if (! f.analitzada) continue;
            if (f.origen.empty())
            {
                f.origen = origen;
                f.fitxer = "[" + origen + "] " + f.fitxer;
                f.meta.disc += " \xC2\xB7 " + origen;   // als discs del Lector, separat dels teus
            }
            if (auto* ja = b.busca (f.fitxer)) *ja = std::move (f);
            else b.cancons.push_back (std::move (f));
            ++n;
        }
        for (auto& f : b.cancons)
            for (auto& e : f.estils)
                if (std::find (b.estils.begin(), b.estils.end(), e) == b.estils.end()) b.estils.push_back (e);
        for (auto& [k, v] : altra.preferencies) if (b.preferencies.count (k) == 0) b.preferencies[k] = v;
        return n;
    }

    int treuOrigen (Biblioteca& b, const std::string& origen)
    {
        const auto abans = b.cancons.size();
        b.cancons.erase (std::remove_if (b.cancons.begin(), b.cancons.end(), [&] (const Fitxa& f) { return ! origen.empty() && f.origen == origen; }),
                         b.cancons.end());
        return (int) (abans - b.cancons.size());
    }

    std::map<std::string, int> origens (const Biblioteca& b)
    {
        std::map<std::string, int> r;
        for (auto& f : b.cancons) if (! f.origen.empty()) ++r[f.origen];
        return r;
    }

    Biblioteca nomesEstil (const Biblioteca& b, const std::string& estil)
    {
        Biblioteca r;
        r.estils = { estil };
        for (auto& f : b.cancons)
            if (f.analitzada && std::find (f.estils.begin(), f.estils.end(), estil) != f.estils.end()) r.cancons.push_back (f);
        if (auto it = b.preferencies.find (estil); it != b.preferencies.end()) r.preferencies[estil] = it->second;
        return r;
    }

    int reanomenaGrup (Biblioteca& b, const std::string& vell, const std::string& nou)
    {
        if (vell == nou || nou.empty()) return 0;
        int n = 0;
        for (auto& f : b.cancons) if (f.meta.grup == vell) { f.meta.grup = nou; ++n; }
        if (auto it = b.estilsDeGrup.find (vell); it != b.estilsDeGrup.end())
        {
            auto v = it->second;
            b.estilsDeGrup.erase (it);
            auto& desti = b.estilsDeGrup[nou];
            for (auto& e : v) if (std::find (desti.begin(), desti.end(), e) == desti.end()) desti.push_back (e);
        }
        return n;
    }

    int reanomenaDisc (Biblioteca& b, const std::string& grup, const std::string& disc, const std::string& grupNou, const std::string& discNou)
    {
        if (discNou.empty() || grupNou.empty() || (grup == grupNou && disc == discNou)) return 0;
        int n = 0;
        for (auto& f : b.cancons) if (f.meta.grup == grup && f.meta.disc == disc) { f.meta.grup = grupNou; f.meta.disc = discNou; ++n; }
        return n;
    }

    std::string desa (const Biblioteca& b)
    {
        nlohmann::json j;
        j["versio"] = 2;   // 1.43: compacte (sense sagnat), compassos repetits com a «@n» i la veu
        j["estils"] = b.estils;
        j["estilsDeGrup"] = b.estilsDeGrup;
        if (! b.preferencies.empty()) j["preferencies"] = b.preferencies;
        auto& cs = j["cancons"] = nlohmann::json::array();
        for (auto& f : b.cancons)
        {
            nlohmann::json c;
            c["fitxer"] = f.fitxer;
            c["mida"] = f.mida;
            c["data"] = f.data;
            c["grup"] = f.meta.grup;
            c["disc"] = f.meta.disc;
            c["titol"] = f.meta.titol;
            c["pista"] = f.meta.pista;
            c["any"] = f.meta.any;
            c["estils"] = f.estils;
            c["etiquetes"] = f.etiquetes;
            if (! f.etiquetesSuggerides.empty()) c["etiquetesSuggerides"] = f.etiquetesSuggerides;   // 1.61
            if (! f.estilSuggerit.empty()) c["estilSuggerit"] = f.estilSuggerit;
            if (f.cercadaInternet) c["cercadaInternet"] = true;
            if (! f.generesInternet.empty()) c["generesInternet"] = f.generesInternet;
            if (f.desplacamentCompas != 0) c["desplacamentCompas"] = f.desplacamentCompas;
            if (std::abs (f.factorTemps - 1.0) > 1e-9) c["factorTemps"] = f.factorTemps;   // 1.102
            if (f.bateriaDeSeparada) c["bateriaDeSeparada"] = true;   // 1.105
            if (f.perTempsRitme != 4) c["perTempsRitme"] = f.perTempsRitme;   // 1.108
            if (f.compas != "4/4" || f.compasCorregit || f.ternari)   // 1.99
            {
                c["compas"] = f.compas;
                c["tempsPerCompas"] = f.tempsPerCompas;
                c["segCompas"] = std::round (f.seguretatCompas * 100.0f) / 100.0f;
                if (f.compasCorregit) c["compasCorregit"] = true;
                if (f.ternari) c["ternari"] = true;
            }
            if (! f.ajustosU.empty())
            {
                auto v = nlohmann::json::array();
                for (auto& [t, d] : f.ajustosU) v.push_back (nlohmann::json::array ({ t, d }));
                c["ajustosU"] = v;
            }
            if (! f.ancoresU.empty())   // 1.88
            {
                auto v = nlohmann::json::array();
                for (auto& [t, cap] : f.ancoresU) v.push_back (nlohmann::json::array ({ t, cap }));
                c["ancoresU"] = v;
            }
            if (! f.tempsTap.empty()) c["tempsTap"] = f.tempsTap;   // 1.145
            if (! f.tallsU.empty()) c["tallsU"] = f.tallsU;   // 1.146
            if (! f.banderetesU.empty()) c["banderetesU"] = f.banderetesU;   // 1.89
            if (f.bpmGraella > 0.0) c["bpmGraella"] = f.bpmGraella;
            if (! f.etiquetesEscoltades.empty()) c["etiquetesEscoltades"] = f.etiquetesEscoltades;
            c["referencia"] = f.referencia;
            c["revisada"] = f.revisada;
            if (f.analitzadaEl > 0) c["analitzadaEl"] = f.analitzadaEl;   // 1.101
            if (! f.origen.empty()) c["origen"] = f.origen;
            c["analitzada"] = f.analitzada;
            if (! f.error.empty()) c["error"] = f.error;
            // 1.98.1: també si està a la cua per tornar-la a analitzar (abans es perdien les parts i les correccions)
            if (f.analitzada || ! f.seccions.empty() || f.durada > 0.0)
            {
                c["durada"] = f.durada;
                c["bpm"] = f.bpm;
                c["bpmAlt"] = f.bpmAlternatiu;
                c["segBpm"] = f.seguretatBpm;
                c["to"] = f.to;
                c["menor"] = f.menor;
                c["segTon"] = f.seguretatTon;
                c["toAlt"] = f.toAlternatiu;
                c["menorAlt"] = f.menorAlternatiu;
                {
                    std::vector<float> en;   // amb 3 decimals n'hi ha prou (el fitxer és molt més petit)
                    for (float v : f.energia) en.push_back (std::round (v * 1000.0f) / 1000.0f);
                    c["energia"] = en;
                }
                auto& ac = c["acords"] = nlohmann::json::array();
                for (auto& a : f.acords) ac.push_back ({ a.compas, a.durada, a.arrel, a.menor, std::round (a.seguretat * 100.0f) / 100.0f, a.baix });
                auto& sc = c["seccions"] = nlohmann::json::array();
                for (auto& s : f.seccions)
                    sc.push_back ({ { "lletra", std::string (1, s.lletra) }, { "nom", s.nom }, { "ini", s.compasIni }, { "fi", s.compasFi }, { "energia", s.energia } });
                if (! f.compassos.empty())
                {
                    std::vector<long long> ms;   // en mil·lisegons
                    for (double t : f.compassos) ms.push_back (std::llround (t * 1000.0));
                    c["compassos"] = ms;
                }
                if (! f.baix.empty())
                {
                    auto& bx = c["baix"] = nlohmann::json::array();
                    for (auto& t : ambReferencies (f.baix, codificaBaix)) bx.push_back (t);
                }
                if (! f.bateria.empty())
                {
                    auto& bt = c["bateria"] = nlohmann::json::array();
                    for (auto& t : ambReferencies (f.bateria, codifica)) bt.push_back (t);
                }
                if (! f.bateriaAMa.empty())   // 1.122
                {
                    auto& am = c["bateriaAMa"] = nlohmann::json::object();
                    for (auto& [k, cc] : f.bateriaAMa) am[std::to_string (k)] = nlohmann::json::array ({ codifica (cc.lector), codifica (cc.aMa) });
                }
                if (! f.veu.empty())
                {
                    auto& v = c["veu"] = nlohmann::json::object();
                    for (auto& [part, e] : f.veu)
                        v[part] = nlohmann::json::array ({ e.notes, e.frases, e.setzenesFrases, e.compassos, e.notaMin, e.notaMax,
                                                           e.intervals, e.graus, e.posicio, e.registre });
                }
                if (! f.acomp.empty())   // 1.92
                {
                    auto& v = c["acomp"] = nlohmann::json::object();
                    for (auto& [part, e] : f.acomp)
                    {
                        auto at = nlohmann::json::array();
                        for (double x : e.atac) at.push_back (std::round (x * 100.0) / 100.0);
                        v[part] = nlohmann::json::array ({ e.compassos, e.ambSo, std::round (e.sostingut * 100.0) / 100.0, std::round (e.nivell * 100.0) / 100.0, at });
                    }
                }
                if (f.versioClars > 0) c["versioClars"] = f.versioClars;   // 1.135
                if (! f.clars.empty())
                {
                    auto& v = c["clars"] = nlohmann::json::object();
                    for (auto& [part, x] : f.clars)
                    {
                        auto at = nlohmann::json::array();
                        for (double y : x.e.atac) at.push_back (std::round (y * 100.0) / 100.0);
                        v[part] = nlohmann::json::array ({ std::string (1, x.instrument), x.e.compassos, x.e.ambSo, std::round (x.e.sostingut * 100.0) / 100.0,
                                                           std::round (x.e.nivell * 100.0) / 100.0, at });
                    }
                }
                if (! f.separador.empty()) c["separador"] = f.separador;   // 1.147
                for (size_t q = 0; q < lector::numSols; ++q)
                {
                    if (f.sols[q].acomp.empty()) continue;
                    auto& v = c[q == lector::SolGuitarra ? "guitarra" : "piano"] = nlohmann::json::object();
                    for (auto& [part, e] : f.sols[q].acomp)
                    {
                        auto at = nlohmann::json::array();
                        for (double x : e.atac) at.push_back (std::round (x * 100.0) / 100.0);
                        lector::PapersPart pp;
                        if (auto it = f.sols[q].papers.find (part); it != f.sols[q].papers.end()) pp = it->second;
                        v[part] = nlohmann::json::array ({ e.compassos, e.ambSo, std::round (e.sostingut * 100.0) / 100.0, std::round (e.nivell * 100.0) / 100.0, at,
                                                           nlohmann::json::array ({ pp.compassos, pp.calla, pp.rasgueig, pp.sostingut, pp.arpegi, pp.riff, pp.power, pp.lead }) });
                    }
                }
                if (f.versioGuitarra > 0) { c["versioGuitarra"] = f.versioGuitarra; c["clauGuitarra"] = f.clauGuitarra; }   // 1.148
                if (! f.guitarraApresa.empty())
                {
                    auto& v = c["guitarraApresa"] = nlohmann::json::object();
                    for (auto& [part, x] : f.guitarraApresa)
                        v[part] = nlohmann::json::array ({ guitarra::textPassos (x.patro.passos), x.patro.pasTicks, guitarra::textForma (x.patro.forma), x.arpegi,
                                                           x.compassos, x.iguals, x.estat });
                }
                if (! f.clarsPiano.empty())
                {
                    auto& v = c["clarsPiano"] = nlohmann::json::object();
                    for (auto& [part, x] : f.clarsPiano)
                    {
                        auto at = nlohmann::json::array();
                        for (double y : x.e.atac) at.push_back (std::round (y * 100.0) / 100.0);
                        v[part] = nlohmann::json::array ({ std::string (1, x.instrument), x.e.compassos, x.e.ambSo, std::round (x.e.sostingut * 100.0) / 100.0,
                                                           std::round (x.e.nivell * 100.0) / 100.0, at });
                    }
                }
                if (! f.presencia.empty())   // 1.97
                {
                    auto& v = c["presencia"] = nlohmann::json::array();
                    for (auto& x : f.presencia) v.push_back (lector::codificaPresencia (x));
                }
                c["bpmCorregit"] = f.bpmCorregit;
                c["tonCorregida"] = f.tonCorregida;
                c["seccionsCorregides"] = f.seccionsCorregides;
                if (f.acordsCorregits) c["acordsCorregits"] = true;
            }
            cs.push_back (c);
        }
        return j.dump (-1, ' ', false, nlohmann::json::error_handler_t::replace);   // un text mal codificat no impedeix desar
    }

    namespace
    {
        // 1.47: lectura tolerant. Un valor que no és del tipus esperat (per exemple un «null», que és com es desa un
        // número que no és un número) ja no fa perdre tota la biblioteca: es fa servir el valor per defecte.
        double nombre (const nlohmann::json& o, const char* k, double d)
        {
            auto it = o.find (k);
            return (it != o.end() && it->is_number()) ? it->get<double>() : d;
        }
        long long enter (const nlohmann::json& o, const char* k, long long d)
        {
            auto it = o.find (k);
            return (it != o.end() && it->is_number()) ? it->get<long long>() : d;
        }
        bool boolea (const nlohmann::json& o, const char* k, bool d)
        {
            auto it = o.find (k);
            return (it != o.end() && it->is_boolean()) ? it->get<bool>() : d;
        }
        std::string text (const nlohmann::json& o, const char* k)
        {
            auto it = o.find (k);
            return (it != o.end() && it->is_string()) ? it->get<std::string>() : std::string();
        }
        std::vector<std::string> textos (const nlohmann::json& o, const char* k)
        {
            std::vector<std::string> r;
            auto it = o.find (k);
            if (it != o.end() && it->is_array()) for (auto& x : *it) if (x.is_string()) r.push_back (x.get<std::string>());
            return r;
        }
        double num (const nlohmann::json& x, double d = 0.0) { return x.is_number() ? x.get<double>() : d; }
    }

    std::optional<Biblioteca> llegeix (const std::string& text_)
    {
        nlohmann::json j;
        try
        {
            j = nlohmann::json::parse (text_);
        }
        catch (...)
        {
            return std::nullopt;   // no és JSON (el fitxer està tallat o no és la biblioteca)
        }
        if (! j.is_object()) return std::nullopt;
        Biblioteca b;
        b.estils = textos (j, "estils");
        try
        {
            if (j.contains ("estilsDeGrup") && j["estilsDeGrup"].is_object())
                for (auto& [g, v] : j["estilsDeGrup"].items())
                    if (v.is_array()) for (auto& x : v) if (x.is_string()) b.estilsDeGrup[g].push_back (x.get<std::string>());
            if (j.contains ("preferencies") && j["preferencies"].is_object())
                for (auto& [e, m] : j["preferencies"].items())
                    if (m.is_object()) for (auto& [k, v] : m.items()) if (v.is_number()) b.preferencies[e][k] = v.get<int>();
        }
        catch (...) {}
        if (! j.contains ("cancons") || ! j["cancons"].is_array()) return b;
        for (auto& c : j["cancons"])
        {
            if (! c.is_object()) continue;
            Fitxa f;
            f.fitxer = text (c, "fitxer");
            if (f.fitxer.empty()) continue;
            f.mida = enter (c, "mida", 0);
            f.data = enter (c, "data", 0);
            f.meta.grup = text (c, "grup");
            f.meta.disc = text (c, "disc");
            f.meta.titol = text (c, "titol");
            f.meta.pista = (int) enter (c, "pista", 0);
            f.meta.any = (int) enter (c, "any", 0);
            f.estils = textos (c, "estils");
            f.etiquetes = textos (c, "etiquetes");
            f.etiquetesSuggerides = textos (c, "etiquetesSuggerides");
            f.estilSuggerit = text (c, "estilSuggerit");
            f.cercadaInternet = boolea (c, "cercadaInternet", false);
            f.generesInternet = textos (c, "generesInternet");
            f.desplacamentCompas = (int) nombre (c, "desplacamentCompas", 0.0);
            f.factorTemps = std::clamp (nombre (c, "factorTemps", 1.0), 0.25, 4.0);   // 1.102
            f.bateriaDeSeparada = boolea (c, "bateriaDeSeparada", false);   // 1.105
            f.perTempsRitme = (int) nombre (c, "perTempsRitme", 4.0) == 3 ? 3 : 4;   // 1.108
            f.compas = text (c, "compas");   // 1.99
            if (f.compas.empty()) f.compas = "4/4";
            f.tempsPerCompas = std::clamp ((int) nombre (c, "tempsPerCompas", 4.0), 2, 4);
            f.seguretatCompas = (float) nombre (c, "segCompas", 0.0);
            f.compasCorregit = boolea (c, "compasCorregit", false);
            f.ternari = boolea (c, "ternari", false);
            if (c.contains ("ajustosU") && c["ajustosU"].is_array())
                for (auto& x : c["ajustosU"])
                    if (x.is_array() && x.size() == 2 && x[0].is_number() && x[1].is_number()) f.ajustosU.push_back ({ x[0].get<double>(), x[1].get<int>() });
            if (c.contains ("ancoresU") && c["ancoresU"].is_array())   // 1.88
                for (auto& x : c["ancoresU"])
                    if (x.is_array() && x.size() == 2 && x[0].is_number() && x[1].is_number()) f.ancoresU.push_back ({ x[0].get<double>(), x[1].get<double>() });
            if (c.contains ("banderetesU") && c["banderetesU"].is_array())   // 1.89
                for (auto& x : c["banderetesU"]) if (x.is_number()) f.banderetesU.push_back (x.get<double>());
            f.bpmGraella = nombre (c, "bpmGraella", 0.0);
            if (c.contains ("tallsU") && c["tallsU"].is_array())   // 1.146
                for (auto& x : c["tallsU"]) if (x.is_number()) f.tallsU.push_back (x.get<double>());
            if (c.contains ("tempsTap") && c["tempsTap"].is_array())   // 1.145
                for (auto& x : c["tempsTap"])
                    if (x.is_array() && x.size() == 2 && x[0].is_number() && x[1].is_number()) f.tempsTap.push_back ({ x[0].get<double>(), x[1].get<double>() });
            f.etiquetesEscoltades = textos (c, "etiquetesEscoltades");
            f.referencia = boolea (c, "referencia", false);
            f.revisada = boolea (c, "revisada", false);
            f.analitzadaEl = (long long) nombre (c, "analitzadaEl", 0.0);   // 1.101
            f.origen = text (c, "origen");
            f.analitzada = boolea (c, "analitzada", false);
            f.error = text (c, "error");
            if (f.analitzada || c.contains ("seccions") || c.contains ("durada"))   // 1.98.1
            {
                try
                {
                    f.durada = nombre (c, "durada", 0.0);
                    f.bpm = nombre (c, "bpm", 0.0);
                    f.bpmAlternatiu = nombre (c, "bpmAlt", 0.0);
                    f.seguretatBpm = (float) nombre (c, "segBpm", 0.0);
                    f.to = (int) enter (c, "to", 0);
                    f.menor = boolea (c, "menor", false);
                    f.seguretatTon = (float) nombre (c, "segTon", 0.0);
                    f.toAlternatiu = (int) enter (c, "toAlt", 0);
                    f.menorAlternatiu = boolea (c, "menorAlt", false);
                    if (c.contains ("energia") && c["energia"].is_array())
                        for (auto& x : c["energia"]) f.energia.push_back ((float) num (x));
                    if (c.contains ("compassos") && c["compassos"].is_array())
                        for (auto& x : c["compassos"]) f.compassos.push_back (num (x) / 1000.0);
                    if (c.contains ("acords") && c["acords"].is_array())
                        for (auto& a : c["acords"])
                            if (a.is_array() && a.size() >= 5)
                                f.acords.push_back ({ num (a[0]), num (a[1]), (int) num (a[2]), a[3].is_boolean() && a[3].get<bool>(), (float) num (a[4]),
                                                      a.size() >= 6 ? (int) num (a[5], -1) : -1 });
                    if (c.contains ("seccions") && c["seccions"].is_array())
                        for (auto& s : c["seccions"])
                        {
                            if (! s.is_object()) continue;
                            lector::Seccio sc;
                            const auto l = text (s, "lletra");
                            sc.lletra = l.empty() ? 'A' : l[0];
                            sc.nom = text (s, "nom");
                            sc.compasIni = (int) enter (s, "ini", 0);
                            sc.compasFi = (int) enter (s, "fi", 0);
                            sc.energia = (float) nombre (s, "energia", 0.0);
                            f.seccions.push_back (sc);
                        }
                    if (c.contains ("baix") && c["baix"].is_array())
                        for (auto& t : c["baix"])
                        {
                            lector::CompasBaix bx;
                            if (t.is_string() && llegeixAmbReferencia (t.get<std::string>(), f.baix, bx, descodificaBaix)) f.baix.push_back (bx);
                            else { f.baix.clear(); break; }
                        }
                    if (c.contains ("bateria") && c["bateria"].is_array())
                        for (auto& t : c["bateria"])
                        {
                            lector::Graella g {};
                            if (t.is_string() && llegeixAmbReferencia (t.get<std::string>(), f.bateria, g, descodifica)) f.bateria.push_back (g);
                            else { f.bateria.clear(); break; }
                        }
                    if (c.contains ("bateriaAMa") && c["bateriaAMa"].is_object())   // 1.122
                        for (auto& [k, v] : c["bateriaAMa"].items())
                        {
                            if (! v.is_array() || v.size() != 2 || ! v[0].is_string() || ! v[1].is_string()) continue;
                            Fitxa::CompasCorregit cc;
                            int n = -1;
                            try { n = std::stoi (k); } catch (...) {}
                            if (n >= 0 && descodifica (v[0].get<std::string>(), cc.lector) && descodifica (v[1].get<std::string>(), cc.aMa)) f.bateriaAMa[n] = cc;
                        }
                    if (c.contains ("veu") && c["veu"].is_object())
                        for (auto& [part, v] : c["veu"].items())
                        {
                            if (! v.is_array() || v.size() < 10) continue;
                            lector::EstadistiquesVeu e;
                            e.notes = (int) num (v[0]); e.frases = (int) num (v[1]); e.setzenesFrases = (int) num (v[2]); e.compassos = (int) num (v[3]);
                            e.notaMin = (int) num (v[4], 127); e.notaMax = (int) num (v[5]);
                            auto copia = [] (const nlohmann::json& a, auto& dest)
                            {
                                if (! a.is_array()) return;
                                for (size_t i = 0; i < dest.size() && i < a.size(); ++i) dest[i] = (int) num (a[i]);
                            };
                            copia (v[6], e.intervals); copia (v[7], e.graus); copia (v[8], e.posicio); copia (v[9], e.registre);
                            f.veu[part] = e;
                        }
                    if (auto ia = c.find ("acomp"); ia != c.end() && ia->is_object())   // 1.92
                        for (auto& [part, v] : ia->items())
                        {
                            if (! v.is_array() || v.size() < 5) continue;
                            lector::EstadistiquesAcomp e;
                            e.compassos = (int) num (v[0]); e.ambSo = (int) num (v[1]); e.sostingut = num (v[2]); e.nivell = num (v[3]);
                            if (v[4].is_array()) for (size_t i = 0; i < 16 && i < v[4].size(); ++i) e.atac[i] = num (v[4][i]);
                            f.acomp[part] = e;
                        }
                    if (auto iv = c.find ("versioClars"); iv != c.end() && iv->is_number_integer()) f.versioClars = iv->get<int>();   // 1.135
                    if (auto ia = c.find ("clars"); ia != c.end() && ia->is_object())
                        for (auto& [part, v] : ia->items())
                        {
                            if (! v.is_array() || v.size() < 6 || ! v[0].is_string() || v[0].get<std::string>().empty()) continue;
                            lector::RitmeClar x;
                            x.instrument = v[0].get<std::string>()[0];
                            x.e.compassos = (int) num (v[1]); x.e.ambSo = (int) num (v[2]); x.e.sostingut = num (v[3]); x.e.nivell = num (v[4]);
                            if (v[5].is_array()) for (size_t i = 0; i < 16 && i < v[5].size(); ++i) x.e.atac[i] = num (v[5][i]);
                            f.clars[part] = x;
                        }
                    if (auto is = c.find ("separador"); is != c.end() && is->is_string()) f.separador = is->get<std::string>();   // 1.147
                    for (size_t q = 0; q < lector::numSols; ++q)
                        if (auto ia = c.find (q == lector::SolGuitarra ? "guitarra" : "piano"); ia != c.end() && ia->is_object())
                            for (auto& [part, v] : ia->items())
                            {
                                if (! v.is_array() || v.size() < 6 || ! v[5].is_array() || v[5].size() < 8) continue;
                                lector::EstadistiquesAcomp e;
                                e.compassos = (int) num (v[0]); e.ambSo = (int) num (v[1]); e.sostingut = num (v[2]); e.nivell = num (v[3]);
                                if (v[4].is_array()) for (size_t i = 0; i < 16 && i < v[4].size(); ++i) e.atac[i] = num (v[4][i]);
                                lector::PapersPart pp;
                                int* camps[8] = { &pp.compassos, &pp.calla, &pp.rasgueig, &pp.sostingut, &pp.arpegi, &pp.riff, &pp.power, &pp.lead };
                                for (size_t i = 0; i < 8; ++i) *camps[i] = (int) num (v[5][i]);
                                f.sols[q].acomp[part] = e;
                                f.sols[q].papers[part] = pp;
                            }
                    f.versioGuitarra = c.value ("versioGuitarra", 0);   // 1.148
                    f.clauGuitarra = c.value ("clauGuitarra", std::string());
                    if (auto ia = c.find ("guitarraApresa"); ia != c.end() && ia->is_object())
                        for (auto& [part, v] : ia->items())
                        {
                            if (! v.is_array() || v.size() < 7 || ! v[0].is_string() || ! v[2].is_string() || ! v[3].is_boolean()) continue;
                            const auto passos = guitarra::llegeixPassos (v[0].get<std::string>());
                            if (passos.empty()) continue;
                            Fitxa::GuitarraApresa x;
                            x.patro = guitarra::fesPropi ({}, "4/4", std::clamp ((long long) num (v[1], 480), 60LL, 1920LL), passos, guitarra::llegeixForma (v[2].get<std::string>()));
                            x.arpegi = v[3].get<bool>();
                            x.compassos = (int) num (v[4]); x.iguals = (int) num (v[5]); x.estat = std::clamp ((int) num (v[6]), 0, 2);
                            f.guitarraApresa[part] = std::move (x);
                        }
                    if (auto ia = c.find ("clarsPiano"); ia != c.end() && ia->is_object())
                        for (auto& [part, v] : ia->items())
                        {
                            if (! v.is_array() || v.size() < 6 || ! v[0].is_string() || v[0].get<std::string>().empty()) continue;
                            lector::RitmeClar x;
                            x.instrument = v[0].get<std::string>()[0];
                            x.e.compassos = (int) num (v[1]); x.e.ambSo = (int) num (v[2]); x.e.sostingut = num (v[3]); x.e.nivell = num (v[4]);
                            if (v[5].is_array()) for (size_t i = 0; i < 16 && i < v[5].size(); ++i) x.e.atac[i] = num (v[5][i]);
                            f.clarsPiano[part] = x;
                        }
                    if (auto ip = c.find ("presencia"); ip != c.end() && ip->is_array())   // 1.97
                        for (auto& t : *ip)
                        {
                            lector::CompasPresencia cp;
                            if (t.is_string() && lector::descodificaPresencia (t.get<std::string>(), cp)) f.presencia.push_back (cp);
                            else { f.presencia.clear(); break; }
                        }
                    f.bpmCorregit = boolea (c, "bpmCorregit", false);
                    f.tonCorregida = boolea (c, "tonCorregida", false);
                    f.seccionsCorregides = boolea (c, "seccionsCorregides", false);
                    f.acordsCorregits = boolea (c, "acordsCorregits", false);
                    reescriuGraus (f);
                }
                catch (...)
                {
                    // l'anàlisi d'aquesta cançó no s'entén: es manté la fitxa (estils, etiquetes, revisada) i es torna a analitzar
                    const auto fitxer = f.fitxer; const auto meta = f.meta; const auto estils = f.estils; const auto etiq = f.etiquetes;
                    const bool rev = f.revisada, ref = f.referencia;
                    f = Fitxa {};
                    f.fitxer = fitxer; f.meta = meta; f.estils = estils; f.etiquetes = etiq; f.revisada = rev; f.referencia = ref;
                    f.analitzada = false;
                }
            }
            b.cancons.push_back (std::move (f));
        }
        return b;
    }
}
