#include "mibase/Musics.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <mutex>
#include <sstream>

namespace mibase::musics
{
    const char* nomRol (Rol r)
    {
        switch (r)
        {
            case Rol::Bateria:  return "Bateria";
            case Rol::Peca:     return "Peces de bateria";
            case Rol::Redobles: return "Redobles";
            case Rol::Baix:     return "Baix";
            case Rol::Ritme:    return "Ritme";
            case Rol::Melodia:  return "Melodia";
            default:            return "?";
        }
    }

    namespace
    {
        std::string minuscules (std::string s)
        {
            for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
            return s;
        }
        uint32_t u32 (const uint8_t* p) { return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24); }
        int modul (int a, int m) { return ((a % m) + m) % m; }
        bool alEscala (int pc, int to, bool menor)
        {
            static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, men[7] = { 0, 2, 3, 5, 7, 8, 10 };
            const int r = modul (pc - to, 12);
            for (int k = 0; k < 7; ++k) if ((menor ? men[k] : maj[k]) == r) return true;
            return false;
        }
    }

    bool llegeixNom (const std::string& nomFitxer, Music& m)
    {
        std::string n = nomFitxer;
        if (auto s = n.find_last_of ("/\\"); s != std::string::npos) n = n.substr (s + 1);
        if (minuscules (n).size() > 5 && minuscules (n).substr (n.size() - 5) == ".msty") n = n.substr (0, n.size() - 5);
        if (n.empty() || n[0] == '-') return false;
        std::vector<std::string> p;
        std::string tros;
        for (char c : n) { if (c == '.') { p.push_back (tros); tros.clear(); } else tros.push_back (c); }
        p.push_back (tros);
        if (p.size() < 4) return false;   // estil.variant.part.instrument.número (alguns no tenen variant)
        // el número és l'últim; l'instrument, el penúltim; la part, l'anterior; l'estil, el primer; la variant, el que queda
        const auto& num = p.back();
        if (num.empty() || ! std::all_of (num.begin(), num.end(), [] (char c) { return std::isdigit ((unsigned char) c); })) return false;
        m.numero = std::stoi (num);
        m.instrument = p[p.size() - 2];
        m.part = p[p.size() - 3];
        m.estil = p[0];
        m.variant.clear();
        for (size_t k = 1; k + 3 < p.size(); ++k) m.variant += (m.variant.empty() ? "" : ".") + p[k];
        return ! m.estil.empty() && ! m.part.empty() && ! m.instrument.empty();
    }

    bool rolDeCarpeta (const std::string& carpeta, Rol& r)
    {
        const auto c = minuscules (carpeta);
        if (c == "drum beats") r = Rol::Bateria;
        else if (c == "individual drums") r = Rol::Peca;
        else if (c == "drum fills") r = Rol::Redobles;
        else if (c == "bass players") r = Rol::Baix;
        else if (c == "rhythm players") r = Rol::Ritme;
        else if (c == "melody players") r = Rol::Melodia;
        else return false;
        return true;
    }

    bool llegeixMsty (const uint8_t* d, size_t n, Music& m, bool rolConegut)
    {
        // Format: blocs «y» + etiqueta (2 bytes) + «y» + llargada (4 bytes) + dades. Els patrons comencen a l'etiqueta
        // 2502 (nom); 2503 = pes, 2505 = llargada en ticks, 2512 = arrel de l'acord, 2560 = notes (16 bytes cadascuna).
        m.patrons.clear();
        std::string nomSo;
        size_t i = 0;
        while (i + 8 <= n)
        {
            if (d[i] != 0x79 || d[i + 3] != 0x79) { ++i; continue; }
            const int tag = d[i + 1] | (d[i + 2] << 8);
            const uint32_t len = u32 (d + i + 4);
            if (len > n - i - 8) { ++i; continue; }
            const uint8_t* v = d + i + 8;
            if (tag == 1504 && nomSo.empty()) nomSo.assign ((const char*) v, len);
            else if (tag == 1531 && m.veus.empty()) { m.veus.assign ((const char*) v, len); while (! m.veus.empty() && (m.veus.back() == '\0' || m.veus.back() == ' ')) m.veus.pop_back(); }
            else if (tag == 2502) m.patrons.emplace_back();
            else if (! m.patrons.empty())
            {
                auto& p = m.patrons.back();
                if (tag == 2503 && len >= 1) p.pes = v[0];
                else if (tag == 2505 && len >= 4) p.llargada = (int) std::min<uint32_t> (u32 (v), 64u * ticksCompas);
                else if (tag == 2512 && len >= 1) p.arrel = v[0] % 12;
                else if (tag == 2560)
                    for (uint32_t k = 0; k + 16 <= len; k += 16)
                    {
                        const uint8_t* e = v + k;
                        if ((e[4] & 0xF0) != 0x90 || e[6] == 0 || e[5] > 127) continue;
                        Nota nt;
                        nt.tick = (int32_t) u32 (e);
                        nt.nota = e[5];
                        nt.vel = (uint8_t) std::min<int> (127, e[6]);
                        nt.durada = (uint16_t) std::max (1, e[7] | (e[8] << 8));
                        const int f = e[9], alt = f >> 4, baix = f & 0x0F;
                        if (alt == 4) nt.tipus = Tipus::Fixa;
                        else if ((alt == 7 || alt == 0xA) && baix == 0) nt.tipus = Tipus::Grau;
                        else if (alt == 7 || alt == 0xA) nt.tipus = Tipus::Cromatica;
                        else if (alt == 0xB || alt == 0xF) nt.tipus = Tipus::Lliure;
                        else if (alt == 5 || alt == 6 || alt == 9) nt.tipus = Tipus::VeuAcord;
                        else nt.tipus = Tipus::Cromatica;
                        p.notes.push_back (nt);
                    }
            }
            i += 8 + len;
        }
        for (auto& p : m.patrons)
        {
            if (p.llargada <= 0) p.llargada = ticksCompas;
            p.notes.erase (std::remove_if (p.notes.begin(), p.notes.end(), [&] (const Nota& x) { return x.tick < 0 || x.tick >= p.llargada; }), p.notes.end());
            std::stable_sort (p.notes.begin(), p.notes.end(), [] (const Nota& a, const Nota& b) { return a.tick < b.tick; });
        }
        m.patrons.erase (std::remove_if (m.patrons.begin(), m.patrons.end(), [] (const Patro& p) { return p.notes.empty(); }), m.patrons.end());
        if (! rolConegut)
        {
            bool totesFixes = true;
            for (auto& p : m.patrons) for (auto& x : p.notes) totesFixes = totesFixes && x.tipus == Tipus::Fixa;
            const auto so = minuscules (nomSo + " " + m.instrument);
            m.rol = totesFixes ? Rol::Bateria : so.find ("bass") != std::string::npos ? Rol::Baix : Rol::Ritme;
        }
        return ! m.patrons.empty();
    }

    // ---- 1.76: formes d'acord i transicions ----
    bool llegeixVt (const uint8_t* d, size_t n, const std::string& nom, JocVeus& j)
    {
        // Blocs «Bvb» (4002: el tipus d'acord; el 1r és el major i el 2n el menor) amb posicions «Bvo»:
        // 4502 prioritat, 4503 marge, 4504 quantes notes, 4505 intervals, 4507 nota greu mínima de l'arrel.
        j = {};
        j.nom = nom;
        int bloc = 0;
        Veu v;
        int quantes = 0;
        size_t i = 0;
        while (i + 8 <= n)
        {
            if (d[i] != 0x79 || d[i + 3] != 0x79) { ++i; continue; }
            const int tag = d[i + 1] | (d[i + 2] << 8);
            const uint32_t len = u32 (d + i + 4);
            if (len > n - i - 8) { ++i; continue; }
            const uint8_t* x = d + i + 8;
            if (tag == 4002) ++bloc;
            else if (tag == 3504 && len >= 1) j.minima = x[0];
            else if (tag == 4500) { v = {}; quantes = 0; }
            else if (len >= 1 && tag == 4502) v.prioritat = x[0];
            else if (len >= 1 && tag == 4503) v.marge = std::max<int> (1, x[0]);
            else if (len >= 1 && tag == 4504) quantes = x[0];
            else if (len >= 1 && tag == 4507) v.base = x[0];
            else if (tag == 4505) { v.intervals.clear(); for (uint32_t k = 0; k < len && (int) k < quantes; ++k) v.intervals.push_back (x[k]); }
            else if (tag == 4501 && (bloc == 1 || bloc == 2) && ! v.intervals.empty())
                (bloc == 1 ? j.major : j.menor).push_back (v);
            i += 8 + len;
        }
        return ! j.major.empty() && ! j.menor.empty();
    }

    std::vector<int> notesAcord (const Biblioteca& b, const std::string& nom, int arrel, bool menor)
    {
        const JocVeus* j = nullptr;
        for (auto& x : b.veus) if (minuscules (x.nom) == minuscules (nom)) j = &x;
        if (j == nullptr) for (auto& x : b.veus) if (minuscules (x.nom) == "default") j = &x;
        if (j == nullptr) return {};
        const Veu* millor = nullptr;
        int nota = 0;
        // una guitarra no baixa del Mi2 (encara que el joc ho permeti)
        const int minima = minuscules (j->nom).find ("guitar") != std::string::npos ? std::max (j->minima, 40) : j->minima;
        for (int passada = 0; passada < 2 && millor == nullptr; ++passada)   // la 2a, sense el marge (cap posició hi cabia)
            for (auto& v : menor ? j->menor : j->major)
            {
                int n0 = v.base + modul (arrel - v.base, 12);   // l'arrel, a partir de la nota mínima
                if (n0 < minima) n0 += 12;
                if ((passada == 0 && (n0 >= v.base + v.marge || n0 < j->minima)) || n0 < minima) continue;
                if (millor == nullptr || v.prioritat > millor->prioritat) { millor = &v; nota = n0; }
            }
        std::vector<int> r;
        if (millor != nullptr) for (int iv : millor->intervals) r.push_back (std::clamp (nota + iv, 0, 127));
        return r;
    }

    bool esTransicio (const std::string& nomFitxer, std::string& velocitat, bool& swing)
    {
        std::string n = nomFitxer;
        if (auto s = n.find_last_of ("/\\"); s != std::string::npos) n = n.substr (s + 1);
        const auto l = minuscules (n);
        if (l.rfind ("-- bass ", 0) != 0 || l.find (" transitions") == std::string::npos) return false;
        if (l.find ("6-8") != std::string::npos) return false;   // de moment, només 4/4
        swing = l.find (".swing") != std::string::npos;
        velocitat = n.substr (8, l.find (" transitions") - 8);   // «Medium», «Fast», «Slow Sync»...
        return ! velocitat.empty();
    }

    bool importa (const std::string& nomFitxer, const std::string& carpeta, const uint8_t* d, size_t n, Biblioteca& b)
    {
        const auto l = minuscules (nomFitxer);
        auto acaba = [&] (const char* e) { const std::string x (e); return l.size() > x.size() && l.compare (l.size() - x.size(), x.size(), x) == 0; };
        if (acaba (".vt"))
        {
            JocVeus j;
            if (! llegeixVt (d, n, nomFitxer.substr (0, nomFitxer.size() - 3), j)) return false;
            b.veus.push_back (j);
            return true;
        }
        if (acaba (".jsty"))
        {
            std::string vel;
            bool sw = false;
            if (! esTransicio (nomFitxer, vel, sw)) return false;
            Music m;
            m.estil = "--"; m.variant = vel; m.part = "Transicio"; m.instrument = sw ? "swing" : "recte"; m.rol = Rol::Baix;
            if (! llegeixMsty (d, n, m, true)) return false;
            b.musics.push_back (std::move (m));
            return true;
        }
        if (! acaba (".msty")) return false;
        Music m;
        if (! llegeixNom (nomFitxer, m)) return false;
        Rol rol;
        const bool coneix = rolDeCarpeta (carpeta, rol);
        if (coneix) m.rol = rol;
        if (! llegeixMsty (d, n, m, coneix)) return false;
        b.musics.push_back (std::move (m));
        return true;
    }

    // ---- format propi ----
    std::string desa (const Biblioteca& b)
    {
        std::ostringstream o;
        o << "MIBASE-MUSICS 2\n";
        for (auto& j : b.veus)
        {
            o << "V\t" << j.nom << '\t' << j.minima << '\n';
            for (int t = 0; t < 2; ++t)
                for (auto& v : (t == 0 ? j.major : j.menor))
                {
                    o << "J " << t << ' ' << v.prioritat << ' ' << v.base << ' ' << v.marge;
                    for (int iv : v.intervals) o << ' ' << iv;
                    o << '\n';
                }
        }
        for (auto& m : b.musics)
        {
            o << "M\t" << (int) m.rol << '\t' << m.numero << '\t' << m.estil << '\t' << m.variant << '\t' << m.part << '\t' << m.instrument << '\t' << m.veus << '\n';
            for (auto& p : m.patrons)
            {
                o << "P " << p.llargada << ' ' << p.pes << ' ' << p.arrel << '\n';
                for (auto& x : p.notes)
                    o << x.tick << ' ' << (int) x.nota << ' ' << (int) x.vel << ' ' << x.durada << ' ' << (int) x.tipus << '\n';
            }
        }
        return o.str();
    }

    bool llegeix (const std::string& text, Biblioteca& b)
    {
        b.musics.clear();
        std::istringstream in (text);
        std::string linia;
        if (! std::getline (in, linia) || linia.rfind ("MIBASE-MUSICS", 0) != 0) return false;
        while (std::getline (in, linia))
        {
            if (! linia.empty() && linia.back() == '\r') linia.pop_back();
            if (linia.empty()) continue;
            if (linia[0] == 'V' && linia.size() > 2)
            {
                JocVeus j;
                j.nom = linia.substr (2);
                if (auto t = j.nom.find ('\t'); t != std::string::npos) { j.minima = std::atoi (j.nom.c_str() + t + 1); j.nom.resize (t); }
                b.veus.push_back (j);
            }
            else if (linia[0] == 'J')
            {
                if (b.veus.empty()) return false;
                std::istringstream l (linia.substr (1));
                int t = 0;
                Veu v;
                l >> t >> v.prioritat >> v.base >> v.marge;
                for (int iv; l >> iv;) v.intervals.push_back (iv);
                if (v.intervals.empty()) continue;
                (t == 0 ? b.veus.back().major : b.veus.back().menor).push_back (v);
            }
            else if (linia[0] == 'M')
            {
                std::vector<std::string> c;
                std::string tros;
                for (char ch : linia) { if (ch == '\t') { c.push_back (tros); tros.clear(); } else tros.push_back (ch); }
                c.push_back (tros);
                if (c.size() < 7) return false;
                Music m;
                m.rol = (Rol) std::clamp (std::atoi (c[1].c_str()), 0, (int) Rol::numRols - 1);
                m.numero = std::atoi (c[2].c_str());
                m.estil = c[3]; m.variant = c[4]; m.part = c[5]; m.instrument = c[6];
                if (c.size() >= 8) m.veus = c[7];   // 1.76
                b.musics.push_back (std::move (m));
            }
            else if (linia[0] == 'P')
            {
                if (b.musics.empty()) return false;
                Patro p;
                std::istringstream l (linia.substr (1));
                l >> p.llargada >> p.pes >> p.arrel;
                if (p.llargada <= 0) p.llargada = ticksCompas;
                b.musics.back().patrons.push_back (p);
            }
            else
            {
                if (b.musics.empty() || b.musics.back().patrons.empty()) return false;
                std::istringstream l (linia);
                int t = 0, nota = 0, vel = 0, dur = 0, tip = 0;
                if (! (l >> t >> nota >> vel >> dur >> tip)) return false;
                Nota x;
                x.tick = t; x.nota = (uint8_t) std::clamp (nota, 0, 127); x.vel = (uint8_t) std::clamp (vel, 1, 127);
                x.durada = (uint16_t) std::clamp (dur, 1, 65535); x.tipus = (Tipus) std::clamp (tip, 0, 4);
                b.musics.back().patrons.back().notes.push_back (x);
            }
        }
        return true;
    }

    namespace
    {
        std::mutex mutexActual;
        std::shared_ptr<const Biblioteca> bibActual;
    }
    std::shared_ptr<const Biblioteca> actual() { std::lock_guard<std::mutex> l (mutexActual); return bibActual; }
    void posaActual (std::shared_ptr<const Biblioteca> b) { std::lock_guard<std::mutex> l (mutexActual); bibActual = std::move (b); }

    // ---- bandes ----
    std::string Banda::nom() const { return variant.empty() ? estil : estil + " \xC2\xB7 " + variant; }

    bool Banda::te (const Biblioteca& b, Rol r) const
    {
        for (auto i : musics) if (b.musics[i].rol == r) return true;
        return false;
    }

    bool esGuitarra (const Music& m)
    {
        if (m.rol != Rol::Ritme) return false;
        std::string s;
        for (char c : m.instrument) s.push_back ((char) std::tolower ((unsigned char) c));
        return s.find ("guitar") != std::string::npos || s.find ("gtr") != std::string::npos || s.find ("guit") != std::string::npos;
    }

    std::vector<Banda> bandes (const Biblioteca& b)
    {
        std::map<std::string, Banda> m;
        for (size_t i = 0; i < b.musics.size(); ++i)
        {
            const auto& x = b.musics[i];
            if (x.estil == "--") continue;   // 1.76: les transicions no són cap banda
            if (esGuitarra (x)) continue;     // 1.92: les guitarres les fa Mibase (els seus patrons), no Jammer
            auto& bd = m[x.estil + "|" + x.variant];
            bd.estil = x.estil;
            bd.variant = x.variant;
            bd.musics.push_back (i);
        }
        std::vector<Banda> res;
        for (auto& [k, bd] : m)
        {
            // el compàs: pels patrons de bateria i de baix (3/4 si fan múltiples de 3 temps i no de 4)
            int de4 = 0, de3 = 0;
            for (auto i : bd.musics)
            {
                const auto& x = b.musics[i];
                if (x.rol != Rol::Bateria && x.rol != Rol::Peca && x.rol != Rol::Baix) continue;
                for (auto& p : x.patrons)
                {
                    if (p.llargada % ticksCompas == 0 || ticksCompas % p.llargada == 0) ++de4;
                    else if (p.llargada % (3 * ticksTemps) == 0) ++de3;
                }
            }
            bd.tempsPerCompas = de3 > de4 ? 3 : 4;
            res.push_back (bd);
        }
        return res;
    }

    bool esDominant (const std::string& estil)
    {
        const auto e = minuscules (estil);
        for (const char* p : { "blues", "shuffle", "funk", "r&b", "jazz", "swing", "boogie" })
            if (e.find (p) != std::string::npos) return true;
        return false;
    }

    // ---- tocar ----
    int alAcord (int iv, int tercera)
    {
        const int r = modul (iv, 12);
        if (r == 0 || r == tercera || r == 7) return iv;
        int millor = 0;
        for (int x : { 0, tercera, 7, 12 }) if (std::abs (x - r) < std::abs (millor - r)) millor = x;
        return iv - r + millor;
    }

    void completaAcord (std::vector<int>& notes, int arrel, int tercera)
    {
        std::sort (notes.begin(), notes.end());
        notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
        if (notes.empty()) return;
        auto te = [&] (int iv) { for (int x : notes) if (modul (x - arrel, 12) == iv) return true; return false; };
        // una nota que sobra (repetida en una altra octava, o la 5a) passa a ser la que falta, al més a prop possible
        auto posa = [&] (int iv)
        {
            if (te (iv)) return;
            int quin = -1;
            for (int i = (int) notes.size() - 1; i >= 0 && quin < 0; --i)
            {
                const int r = modul (notes[(size_t) i] - arrel, 12);
                int iguals = 0;
                for (int x : notes) if (modul (x - arrel, 12) == r) ++iguals;
                if (iguals > 1) quin = i;
            }
            for (int i = (int) notes.size() - 1; i >= 0 && quin < 0; --i)
                if (modul (notes[(size_t) i] - arrel, 12) == 7 && notes.size() >= 3) quin = i;
            const int ref = quin >= 0 ? notes[(size_t) quin] : notes.back();
            int millor = ref, dist = 99;
            for (int x = ref - 11; x <= ref + 11; ++x)
                if (modul (x - arrel, 12) == iv && std::abs (x - ref) < dist) { millor = x; dist = std::abs (x - ref); }
            if (quin >= 0) notes[(size_t) quin] = millor; else notes.push_back (millor);
            std::sort (notes.begin(), notes.end());
        };
        posa (0);
        posa (tercera);
        notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    }

    void adapta (const Nota& n, int arrelPatro, Rol rol, const AcordCompas& a, const Context& c, std::vector<int>& notes,
                 const std::string& veus)
    {
        notes.clear();
        if (n.tipus == Tipus::Fixa || rol == Rol::Bateria || rol == Rol::Peca || rol == Rol::Redobles) { notes.push_back (n.nota); return; }
        const int arrel = modul (a.arrel, 12);
        // on cau l'arrel nova: el més a prop de l'escrita (de -6 a +5 semitons), perquè el registre no salti
        const int despl = modul (arrel - arrelPatro + 6, 12) - 6;
        const int pc = modul ((int) n.nota - arrelPatro, 12);
        const int base = (int) n.nota - pc + despl;   // l'arrel nova a l'octava de la nota
        auto limita = [&] (int x)
        {
            if (rol == Rol::Baix) { while (x < 28) x += 12; while (x > 64) x -= 12; }
            return std::clamp (x, 0, 127);
        };
        const bool menor = a.menor;
        auto tercera = menor ? 3 : 4;
        // 1.93.1: una veu de l'acord amb una tensió que no és de la tonalitat (la 6a major damunt de C#m a C# menor, de les
        // formes «6/9» de Jammer): una nota llarga que xoca amb la resta. Va a la nota de l'acord més propera.
        auto dinsTonalitat = [&] (int iv0)
        {
            const int r = modul (iv0, 12);
            if (r == 0 || r == tercera || r == 7 || alEscala (arrel + r, c.to, c.tonMenor)) return iv0;
            int millor = 0;
            for (int x : { 0, tercera, 7, 12 }) if (std::abs (x - r) < std::abs (millor - r)) millor = x;
            return iv0 - r + millor;
        };
        auto setena = [&]
        {
            if (menor || c.dominant) return 10;
            return alEscala (arrel + 11, c.to, c.tonMenor) ? 11 : 10;
        };
        if (n.tipus == Tipus::Lliure)
        {
            // el músic tria: el baix (o una melodia) fa l'arrel; un instrument d'acords hi fa l'acord sencer
            if (rol != Rol::Ritme) { notes.push_back (limita (base)); return; }
            if (c.bib != nullptr)   // 1.76: les formes d'acord de Jammer (la guitarra sona com una guitarra)
            {
                notes = notesAcord (*c.bib, veus, arrel, menor);
                if (! notes.empty())
                {
                    const int n0 = notes.front() - modul (notes.front() - arrel, 12);   // l'arrel sota la nota més greu
                    // 1.94.1: només notes de l'acord (les formes sus2 o 6/9 de Jammer, sense arrel ni 3a, sonaven a un
                    // altre acord: A-E-B damunt de D), i sempre amb l'arrel i la 3a
                    for (auto& x : notes) x = std::clamp (n0 + alAcord (x - n0, tercera), 0, 127);
                    completaAcord (notes, arrel, tercera);
                    return;
                }
            }
            const int b = 52 + modul (arrel - 4, 12);   // l'acord sencer, al mig del teclat (de Mi3 a Re#4)
            for (int iv : { 0, tercera, 7, 12 }) notes.push_back (limita (b + iv));
            return;
        }
        int iv = pc;
        if (n.tipus == Tipus::Cromatica)
        {
            if (pc == 4 && menor) iv = 3;   // una tercera major damunt d'un acord menor sonaria malament
        }
        else
        {
            // pel grau (o una veu de l'acord): la tercera i la setena segons l'acord; la resta, la de l'escala
            if (pc == 3 || pc == 4) iv = tercera;
            else if (pc == 10 || pc == 11) iv = setena();
            else if (n.tipus == Tipus::Grau)
            {
                for (auto [x, y] : { std::pair<int, int> { 1, 2 }, { 5, 6 }, { 8, 9 } })
                    if (pc == x || pc == y)
                    {
                        const bool okPc = alEscala (arrel + pc, c.to, c.tonMenor);
                        const int altre = pc == x ? y : x;
                        if (! okPc && alEscala (arrel + altre, c.to, c.tonMenor)) iv = altre;
                    }
            }
            else if (n.tipus == Tipus::VeuAcord) iv = rol == Rol::Ritme ? alAcord (pc, tercera) : dinsTonalitat (pc);   // 1.94.1
        }
        notes.push_back (limita (base + iv));
    }

    int triaPatro (const Music& m, std::mt19937& atzar)
    {
        if (m.patrons.empty()) return -1;
        std::vector<double> w;
        for (auto& p : m.patrons) w.push_back (std::max (1, p.pes));
        return (int) std::discrete_distribution<size_t> (w.begin(), w.end()) (atzar);
    }

    void toca (const Music& m, int p, int64_t ini, int64_t fi, int64_t origen, const std::function<AcordCompas (int64_t)>& acord,
               const Context& c, float guany, std::vector<NotaSona>& out, int desDe)
    {
        if (p < 0 || p >= (int) m.patrons.size() || fi <= ini) return;
        const auto& pt = m.patrons[(size_t) p];
        const int L = std::max (1, pt.llargada - desDe);
        std::vector<int> nn;
        int64_t k0 = std::max<int64_t> (0, (ini - origen) / L - 1);
        for (int64_t k = k0;; ++k)
        {
            const int64_t inici = origen + k * L;
            if (inici >= fi) break;
            for (auto& x : pt.notes)
            {
                if (x.tick < desDe) continue;
                const int64_t t = inici + (x.tick - desDe);
                if (t < ini) continue;
                if (t >= fi) break;
                adapta (x, pt.arrel, m.rol, acord (t), c, nn, m.veus);
                const int vel = std::clamp ((int) std::lround (x.vel * guany), 1, 127);
                // la nota no passa del final del tros (si no és bateria, que sona sencera)
                int dur = x.durada;
                if (m.rol != Rol::Bateria && m.rol != Rol::Peca && m.rol != Rol::Redobles) dur = (int) std::max<int64_t> (10, std::min<int64_t> (dur, fi - t));
                for (int nota : nn) out.push_back ({ t, nota, vel, dur, m.rol });
            }
        }
    }
}
